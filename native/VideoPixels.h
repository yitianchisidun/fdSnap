#pragma once
#include <emmintrin.h>
// Convert the bottom-up capture directly into a top-down, limited-range
// NV12 sample. SSE2 is part of the Windows x64 baseline. Keep 14 bits of
// precision until the final rounding, including the 2x2 chroma average.
namespace VideoPixels {
struct Matrix {
    int blue,green,red,ub,ug,ur,vb,vg,vr;
};
constexpr Matrix sd{1604,8260,4207,7196,-4768,-2428,-1170,-6026,7196};
constexpr Matrix hd{1016,10064,2991,7196,-5547,-1649,-660,-6536,7196};

inline __m128i coeff(int low,int high){
    return _mm_set1_epi32(int(unsigned(low&65535)|(unsigned(high)<<16)));
}
inline __m128i dot(__m128i br,__m128i g,__m128i brWeight,__m128i gWeight){
    return _mm_add_epi32(_mm_madd_epi16(br,brWeight),_mm_madd_epi16(g,gWeight));
}
inline __m128i pairs(__m128i a,__m128i b){
    // Four horizontal sums, after vertical addition.
    __m128i even=_mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(a),_mm_castsi128_ps(b),_MM_SHUFFLE(2,0,2,0)));
    __m128i odd=_mm_castps_si128(_mm_shuffle_ps(_mm_castsi128_ps(a),_mm_castsi128_ps(b),_MM_SHUFFLE(3,1,3,1)));
    return _mm_add_epi16(even,odd);
}
// Four BGR triples become four lanes. The unused high byte is ignored.
inline __m128i unpack(__m128i a){
    auto lo=_mm_unpacklo_epi32(a,_mm_srli_si128(a,3));
    auto hi=_mm_unpacklo_epi32(_mm_srli_si128(a,6),_mm_srli_si128(a,9));
    return _mm_unpacklo_epi64(lo,hi);
}
template<int bytes=4>
void convert(BYTE* out,const BYTE* pixels,int w,int h,const Matrix& m){
    const auto yBR=coeff(m.blue,m.red),yG=coeff(m.green,0);
    const auto uBR=coeff(m.ub,m.ur),uG=coeff(m.ug,0);
    const auto vBR=coeff(m.vb,m.vr),vG=coeff(m.vg,0);
    const auto mask=_mm_set1_epi32(0xff00ff);
    auto uv=out+w*h;
    int pitch=(w*bytes+3)&~3;
    for(int row=0;row<h;row+=2){
        auto top=pixels+(h-1-row)*pitch,bottom=top-pitch;
        int x=0;
        for(;x+8<=w;x+=8){
            __m128i br0{},br1{},green0{},green1{};
            for(int i=0;i<2;i++){
                auto src=(i?bottom:top)+bytes*x;
                auto a=_mm_loadu_si128((const __m128i*)src);
                auto b=_mm_loadu_si128((const __m128i*)(src+8*bytes-16));
                if constexpr(bytes==3){
                    a=unpack(a);b=unpack(_mm_srli_si128(b,4));
                }
                auto first=_mm_and_si128(a,mask),last=_mm_and_si128(b,mask);
                auto g0=_mm_and_si128(_mm_srli_epi32(a,8),mask),g1=_mm_and_si128(_mm_srli_epi32(b,8),mask);
                auto luma=[&](__m128i rb,__m128i g){
                    auto y=dot(rb,g,yBR,yG);
                    return _mm_srli_epi32(_mm_add_epi32(y,_mm_set1_epi32((16<<14)+8192)),14);
                };
                auto y=_mm_packs_epi32(luma(first,g0),luma(last,g1));
                _mm_storel_epi64((__m128i*)(out+i*w+x),_mm_packus_epi16(y,y));
                // Add vertically first so both rows share one horizontal
                // reduction per channel. All sums fit in unsigned ten bits.
                br0=_mm_add_epi16(br0,first);br1=_mm_add_epi16(br1,last);
                green0=_mm_add_epi16(green0,g0);green1=_mm_add_epi16(green1,g1);
            }
            auto colors=pairs(br0,br1),g=pairs(green0,green1);
            auto chroma=[&](__m128i rbWeight,__m128i gWeight){
                auto c=dot(colors,g,rbWeight,gWeight);
                return _mm_srli_epi32(_mm_add_epi32(c,_mm_set1_epi32((128<<16)+32768)),16);
            };
            auto c=_mm_packs_epi32(chroma(uBR,uG),chroma(vBR,vG));
            auto mixed=_mm_unpacklo_epi16(c,_mm_srli_si128(c,8));
            _mm_storel_epi64((__m128i*)(uv+x),_mm_packus_epi16(mixed,mixed));
        }
        // Even widths need not be multiples of eight. Never overread a row.
        for(;x<w;x+=2){
            int b=0,g=0,r=0;
            for(int i=0;i<4;i++){
                auto p=(i<2?top:bottom)+(x+(i&1))*bytes;
                b+=p[0];g+=p[1];r+=p[2];
                out[(i<2?0:w)+x+(i&1)]=BYTE(16+((m.blue*p[0]+m.green*p[1]+m.red*p[2]+8192)>>14));
            }
            uv[x]=BYTE(((128<<16)+32768+m.ub*b+m.ug*g+m.ur*r)>>16);
            uv[x+1]=BYTE(((128<<16)+32768+m.vb*b+m.vg*g+m.vr*r)>>16);
        }
        out+=w*2;uv+=w;
    }
}
}
