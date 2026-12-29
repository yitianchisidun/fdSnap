"""Offline equivalence check. Requires numpy, onnxruntime and Pillow on test host only."""
import ctypes as c
from pathlib import Path
import argparse
import hashlib
from time import perf_counter
import numpy as np
import onnxruntime as ort
from PIL import Image, ImageDraw, ImageFont

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser()
parser.add_argument("dll",type=Path)
parser.add_argument("--font",type=Path,default=Path("C:/Windows/Fonts/msyh.ttc"))
args=parser.parse_args()
model=root/"optional/lines/lines.onnx"
blob=model.read_bytes()
assert hashlib.sha256(blob).hexdigest()=="81f1d266b266b64f31462a62a975f611fa1d1c9332c24344f8e50cfe39cef188"
core=c.CDLL(str(args.dll.resolve()))
run=core.fdLine
run.argtypes=[c.c_char_p,c.c_int,c.c_void_p,c.c_int,c.c_void_p,c.c_void_p,c.c_int]
run.restype=c.c_int
opt=ort.SessionOptions()
opt.intra_op_num_threads=1
ref=ort.InferenceSession(str(model),opt,providers=['CPUExecutionProvider'])
offset=c.c_int()
count=core.fdAlphabet(c.byref(offset))
assert blob[offset.value:offset.value+count].decode()==ref.get_modelmeta().custom_metadata_map['character']
ids=np.zeros(385,dtype=np.int32)
confidence=np.zeros(385,dtype=np.float32)
def execute(pixels,limit=384,size=len(blob)):
    return run(blob,size,pixels.ctypes.data,pixels.size,ids.ctypes.data,confidence.ctypes.data,limit)
assert not execute(np.ones((48,11),np.float32))
assert not execute(np.ones((48,3073),np.float32))
assert not execute(np.ones((48,19),np.float32),size=17)
assert not execute(np.ones((48,403),np.float32),limit=15)
rng=np.random.default_rng(14758)
timings=[]
errors=0
worst=0
total=0
for i,w in enumerate([12,13,14,15,16,17,18,19,30,61,112,235,319,320,321,333,480,601,712,915,1024,1535,2049,3071,3072]):
    text=["(42.073541) 0qO-1Il", "文档 处理完成 © 12.3", "x = (3.5 + 5) / 4", "CODE Δ1.0 Ø 0120", "明暗切换，B58Sα"][i%5]
    image=Image.new("L",(w,48),252)
    draw=ImageDraw.Draw(image)
    draw.text((3,-2),text,font=ImageFont.truetype(str(args.font),30+i%9),fill=6)
    x=np.asarray(image,dtype=np.float32)/127.5-1
    if i%4==1:x=rng.uniform(-1,1,x.shape).astype(np.float32)
    inp=np.stack([x,x,x])[None]
    expected=ref.run(None,{"x":inp})[0][0]
    ids.fill(-1); confidence.fill(-1)
    start=perf_counter()
    n=execute(x)
    elapsed=(perf_counter()-start)*1000
    timings.append(elapsed)
    assert n==len(expected) and n>0 and ids[n]==-1 and confidence[n]==-1,(w,n,len(expected))
    bad=np.count_nonzero(expected.argmax(axis=1)!=ids[:n])
    err=float(np.max(np.abs(expected.max(axis=1)-confidence[:n])))
    errors+=bad
    worst=max(worst,err)
    total+=n
    print(f"w={w:4d} steps={n:3d} mismatches={bad} error={err:.7f} cpu_wall={elapsed:.1f} ms")
print(f"frames {total}, mismatches {errors}, max error {worst:.7f}")
if errors or worst>0.001:
    raise SystemExit(1)
