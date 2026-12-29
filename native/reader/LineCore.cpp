// CPU reader for the exact model validated by line-options.ps1. No OS,
// graphics or managed runtime APIs. All offsets refer to immutable data.
// Compile with Clang or GCC, targeting the platform's baseline SIMD.
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "LineCore.h"

namespace {
struct Layer { int channels,k,dy,dx,weight,bias,scale,shift,gain,offset; };
struct NormConv { int weight,gamma,beta,mean,variance; };
struct Pair { int weight,bias; };
struct Block { Pair first,qkv,project,second,expand,contract; };
#include "Layout.h"

using Byte = unsigned char;
using Four = float __attribute__((vector_size(16)));
static_assert(sizeof(float)==4 && sizeof(Four)==16);

inline Four get(const void* p){
    Four x; memcpy(&x,p,sizeof x); return x;
}
inline void put(float* p,Four x){ memcpy(p,&x,sizeof x); }
inline float number(const Byte* p,int i=0){
    float x; memcpy(&x,p+4*i,sizeof x); return x;
}
inline Four splat(float f){return Four{f,f,f,f};}
inline Four relu6(Four x){
    Four z={},s=splat(6);
    x=x<z?z:x;
    return x>s?s:x;
}
inline float silu(float x){return x/(1.f+expf(-x));}

// Pack only eight columns at a time. A full prepacked copy of the weights
// would cost as much as the entire file. The inner loop computes 32 MACs
// per input channel with only two vector loads and four broadcasts.
template<int rows>
inline void tile(const float* a,float* dst,int k,int stride,const Four* panel,Four bias0,Four bias1){
    Four x[rows],y[rows];
    for(int i=0;i<rows;i++){x[i]=bias0;y[i]=bias1;}
    for(int c=0;c<k;c++){
        Four l=panel[2*c],r=panel[2*c+1];
        for(int i=0;i<rows;i++){
            Four f=splat(a[i*k+c]);
            x[i]+=l*f;y[i]+=r*f;
        }
    }
    for(int i=0;i<rows;i++){
        put(dst+i*stride,x[i]);put(dst+i*stride+4,y[i]);
    }
}

// Input [positions, channels], output [positions, filters]. Last output
// panel may be short. The classifier uses the same kernel in small chunks.
template<bool conv>
void project(const float* src,float* dst,int n,int k,int filters,
             const Byte* weights,const Byte* bias,int stride,int rowWidth){
    alignas(16) Four panel[2*960];
    for(int j=0;j<filters;j+=8){
        int take=filters-j<8?filters-j:8;
        for(int c=0;c<k;c++){
            if(!conv&&take==8){
                const Byte* row=weights+4*(c*rowWidth+j);
                panel[2*c]=get(row);panel[2*c+1]=get(row+16);
            }else{
                float col[8]={};
                for(int z=0;z<take;z++)col[z]=number(weights,conv?(j+z)*k+c:c*rowWidth+j+z);
                panel[2*c]=get(col);panel[2*c+1]=get(col+4);
            }
        }
        float b[8]={};
        if(bias)memcpy(b,bias+j*4,take*4);
        auto p=get(b),q=get(b+4);
        int i=0;
        if(take==8){
            for(;i+4<=n;i+=4)tile<4>(src+i*k,dst+i*stride+j,k,stride,panel,p,q);
        }
        for(;i<n;i++){
            float last[8];
            tile<1>(src+i*k,last,k,8,panel,p,q);
            memcpy(dst+i*stride+j,last,take*4);
        }
    }
}
void linear(const Byte* m,const float* x,float* y,int n,int in,int out,Pair params){
    project<false>(x,y,n,in,out,m+params.weight,m+params.bias,out,out);
}
void channelGate(const Byte* m,float* src,int n,int channels,const Pair* gate){
    float acc[4][480]={},average[480],hidden[120],scale[480];
    for(int i=0;i<n;i++)for(int c=0;c<channels;c++)acc[i%4][c]+=src[i*channels+c];
    for(int c=0;c<channels;c++)average[c]=(acc[0][c]+acc[1][c]+acc[2][c]+acc[3][c])/n;
    int mid=channels/4;
    project<true>(average,hidden,1,channels,mid,m+gate[0].weight,m+gate[0].bias,mid,mid);
    for(int c=0;c<mid;c++)hidden[c]=fmaxf(0.f,hidden[c]);
    project<true>(hidden,scale,1,mid,channels,m+gate[1].weight,m+gate[1].bias,channels,channels);
    for(int c=0;c<channels;c++)scale[c]=fminf(1.f,fmaxf(0.f,scale[c]*.166666701436f+.5f));
    for(int i=0;i<n;i++)for(int c=0;c<channels;c++)src[i*channels+c]*=scale[c];
}
void activate(const Byte* m,float* p,int count,const Layer& layer){
    Four a=splat(number(m+layer.scale)),b=splat(number(m+layer.shift));
    Four gain=splat(number(m+layer.gain)/6.f),offset=splat(number(m+layer.offset));
    for(int i=0;i<count;i+=4){
        Four x=get(p+i)*a+b;
        put(p+i,x*relu6(x+splat(3))*gain+offset);
    }
}
void depthwise(const Byte* m,const float* src,float* dst,int w,int h,int ow,int oh,const Layer& l){
    const int k=l.k,c=l.channels;
    // OIHW -> tap-major, only for one depthwise kernel.
    alignas(16) float wt[25*480];
    for(int i=0;i<c;i++)for(int j=0;j<k*k;j++)wt[j*c+i]=number(m+l.weight,i*k*k+j);
    for(int y=0;y<oh;y++)for(int x=0;x<ow;x++){
        int left=x*l.dx-k/2,top=y*l.dy-k/2;
        int x0=left<0?-left:0, x1=w-left<k?w-left:k;
        int y0=top<0?-top:0, y1=h-top<k?h-top:k;
        for(int i=0;i<c;i+=16){
            const Byte* b=m+l.bias+i*4;
            Four a0=get(b),a1=get(b+16),a2=get(b+32),a3=get(b+48);
            for(int r=y0;r<y1;r++)for(int t=x0;t<x1;t++){
                const float* u=src+((top+r)*w+left+t)*c+i;
                const float* v=wt+(r*k+t)*c+i;
                a0+=get(u)*get(v);a1+=get(u+4)*get(v+4);
                a2+=get(u+8)*get(v+8);a3+=get(u+12)*get(v+12);
            }
            float* o=dst+(y*ow+x)*c+i;
            put(o,a0);put(o+4,a1);put(o+8,a2);put(o+12,a3);
        }
    }
}

void normalize(const Byte* m,float* x,int n,int c,const NormConv& p,bool act){
    float scale[480],bias[480];
    for(int i=0;i<c;i++){
        scale[i]=number(m+p.gamma,i)/sqrtf(number(m+p.variance,i)+1.e-5f);
        bias[i]=number(m+p.beta,i)-number(m+p.mean,i)*scale[i];
    }
    for(int j=0;j<n;j++)for(int i=0;i<c;i++){
        float z=x[j*c+i]*scale[i]+bias[i];
        x[j*c+i]=act?silu(z):z;
    }
}
void firstConv(const Byte* m,const float* line,int width,float* dst,int w){
    // The caller normalizes a single grayscale plane. The model's three
    // planes are identical. Sum the three kernel weights for each tap.
    Four kernels[9][4];
    for(int t=0;t<9;t++)for(int f=0;f<16;f++){
        const Byte* weight=m+stem.weight+4*(f*27+t);
        kernels[t][f/4][f%4]=number(weight)+number(weight,9)+number(weight,18);
    }
    for(int y=0;y<24;y++)for(int x=0;x<w;x++){
        Four sum[4]={};
        for(int k=0;k<9;k++){
            int u=x*2-1+k%3,v=y*2-1+k/3;
            if(u<0||u>=width||v<0)continue;
            Four value=splat(line[v*width+u]);
            for(int j=0;j<4;j++)sum[j]+=kernels[k][j]*value;
        }
        for(int j=0;j<4;j++)put(dst+(y*w+x)*16+j*4,sum[j]);
    }
    normalize(m,dst,w*24,16,stem,false);
}
void convolution(const Byte* m,const float* x,float* y,int n,int in,int out,int kernel,const NormConv& p){
    if(kernel==1)project<true>(x,y,n,in,out,m+p.weight,nullptr,out,out);
    else{
        // Only the neck has 1x3 dense convolutions. Accumulate in channel
        // order, splitting at the padded ends without materializing im2col.
        for(int i=0;i<n;i++)for(int j=0;j<out;j++){
            Four sum={};
            for(int t=0;t<3;t++){
                int u=i+t-1;
                if(u<0||u>=n)continue;
                const float* a=x+u*in;
                const Byte* row=m+p.weight+4*(j*in*3+t);
                for(int k=0;k<in;k+=4){
                    const Byte* r=row+12*k;
                    Four weights={number(r),number(r,3),number(r,6),number(r,9)};
                    sum+=get(a+k)*weights;
                }
            }
            y[i*out+j]=(sum[0]+sum[1])+(sum[2]+sum[3]);
        }
    }
    normalize(m,y,n,out,p,true);
}

void layerNorm(const Byte* m,const float* x,float* y,int n,Pair factors,float epsilon){
    for(int j=0;j<n;j++){
        const float* p=x+120*j;
        float mean=0,variance=0;
        for(int c=0;c<120;c++)mean+=p[c];
        mean/=120;
        for(int c=0;c<120;c++){float d=p[c]-mean;variance+=d*d;}
        float inv=1/sqrtf(variance/120+epsilon);
        for(int c=0;c<120;c++)y[j*120+c]=(p[c]-mean)*inv*number(m+factors.weight,c)+number(m+factors.bias,c);
    }
}
// Compute one head and one query at a time. No N x N attention map.
void attention(const float* qkv,float* out,int n){
    float score[384];
    for(int i=0;i<n;i++)for(int headIndex=0;headIndex<8;headIndex++){
        const float* q=qkv+360*i+15*headIndex;
        float top=-INFINITY;
        for(int j=0;j<n;j++){
            const float* k=qkv+360*j+120+15*headIndex;
            float dot=0;
            for(int c=0;c<15;c++)dot+=q[c]*k[c];
            score[j]=dot*.25819888710975647f;
            if(score[j]>top)top=score[j];
        }
        float sum=0,weighted[15]={};
        for(int j=0;j<n;j++){
            float f=expf(score[j]-top);
            const float* v=qkv+360*j+240+15*headIndex;
            sum+=f;
            for(int c=0;c<15;c++)weighted[c]+=f*v[c];
        }
        float* dst=out+120*i+headIndex*15;
        for(int c=0;c<15;c++)dst[c]=weighted[c]/sum;
    }
}
void transformer(const Byte* m,float* x,float* a,float* b,int n,const Block& block){
    layerNorm(m,x,a,n,block.first,1.e-5f);
    linear(m,a,b,n,120,360,block.qkv);
    attention(b,a,n);
    linear(m,a,b,n,120,120,block.project);
    for(int i=0;i<120*n;i++)x[i]+=b[i];
    layerNorm(m,x,a,n,block.second,1.e-5f);
    linear(m,a,b,n,120,240,block.expand);
    for(int i=0;i<240*n;i++)b[i]=silu(b[i]);
    linear(m,b,a,n,240,120,block.contract);
    for(int i=0;i<120*n;i++)x[i]+=a[i];
}

// Keep a running maximum and normalizer for each position instead of
// allocating one probability per class for the full image.
bool classify(const Byte* m,const float* x,float* panel,int n,int* labels,float* confidence){
    constexpr int classes=6625, chunk=128;
    float maxima[384],sums[384]={};
    for(int i=0;i<n;i++)maxima[i]=-INFINITY;
    for(int j=0;j<classes;j+=chunk){
        int take=classes-j<chunk?classes-j:chunk;
        project<false>(x,panel,n,120,take,m+classifier.weight+4*j,m+classifier.bias+4*j,chunk,classes);
        for(int i=0;i<n;i++){
            float high=maxima[i];
            const float* p=panel+i*chunk;
            for(int k=0;k<take;k++)if(p[k]>high){high=p[k];labels[i]=j+k;}
            float total=high>maxima[i]?sums[i]*expf(maxima[i]-high):sums[i];
            for(int k=0;k<take;k++)total+=expf(p[k]-high);
            maxima[i]=high;sums[i]=total;
        }
    }
    for(int i=0;i<n;i++){
        if(!isfinite(sums[i])||sums[i]<1)return false;
        confidence[i]=1/sums[i];
    }
    return true;
}
int forward(const Byte* m,const float* x,int width,int* labels,float* confidence,float* a,float* b){
    int w=(width+1)/2,h=24,c=16;
    firstConv(m,x,width,a,w);
    int index=0;
    for(const auto& l:trunk){
        int ow=(w+l.dx-1)/l.dx,oh=(h+l.dy-1)/l.dy;
        if(l.k==1)project<true>(a,b,w*h,c,l.channels,m+l.weight,m+l.bias,l.channels,l.channels);
        else depthwise(m,a,b,w,h,ow,oh,l);
        w=ow;h=oh;c=l.channels;
        activate(m,b,w*h*c,l);
        if(index==20||index==22)channelGate(m,b,w*h,c,gates+(index==20?0:2));
        float* swap=a;a=b;b=swap;
        index++;
    }
    const int n=w/2;
    // a is now [3,w,480]. b is pooled and stays live through the skip.
    for(int j=0;j<n;j++)for(int d=0;d<480;d++){
        float v=0;
        for(int y=0;y<3;y++)for(int t=0;t<2;t++)v+=a[(y*w+j*2+t)*480+d];
        b[j*480+d]=v/6;
    }
    float* state=a+n*120;
    float* work=b+n*480;
    convolution(m,b,a,n,480,60,3,neck1);
    convolution(m,a,state,n,60,120,1,neck2);
    for(const auto& block:blocks)transformer(m,state,a,work,n,block);
    layerNorm(m,state,a,n,finalNorm,1.e-6f);
    convolution(m,a,work,n,120,480,1,fusion);
    for(int i=0;i<n;i++){
        memcpy(a+i*960,b+i*480,480*sizeof(float));
        memcpy(a+i*960+480,work+i*480,480*sizeof(float));
    }
    convolution(m,a,b,n,960,60,3,merge);
    convolution(m,b,a,n,60,120,1,head);
    return classify(m,a,b,n,labels,confidence)?n:0;
}
} // namespace

int fdLine(const unsigned char* model,int size,const float* pixels,int count,int* labels,float* scores,int capacity){
    if(!model||size!=bytes||!pixels||!labels||!scores||count<48*12||count>48*3072||count%48)return 0;
    int width=count/48,w=(width+1)/2;
    int n=((w+1)/2)/2;
    if(capacity<n||n>384)return 0;
    // Peak feature volume is shared across layers. At odd widths the
    // 12-high, 240-channel stage needs explicit round-up.
    int capacityFloats=24*w*64;
    int middle=12*((w+1)/2)*240;
    if(middle>capacityFloats)capacityFloats=middle;
    float* scratch=(float*)malloc(2*capacityFloats*sizeof(float));
    if(!scratch)return 0;
    int result=forward(model,pixels,width,labels,scores,scratch,scratch+capacityFloats);
    free(scratch);
    return result;
}

int fdAlphabet(int* offset){
    if(!offset)return 0;
    *offset=alphabetAt;
    return alphabetBytes;
}
