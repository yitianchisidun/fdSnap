"""Isolated, on-demand formula recognizer. All models are local."""
import os
import sys
import struct
from pathlib import Path

root = Path(__file__).resolve().parent
sys.path.insert(0, str(root / 'lib'))
sys.path.insert(0, str(root / "compat"))
os.environ.update(OMP_NUM_THREADS="2", HF_HUB_OFFLINE="1", TOKENIZERS_PARALLELISM="false")
import numpy as np
from rapid_latex_ocr import LaTeXOCR

def main():
    stream=sys.stdin.buffer
    w,h=struct.unpack('<ii',stream.read(8))
    if not (0<w<=4096 and 0<h<=4096 and w*h<=9000000):
        return 2
    raw=stream.read(w*h*4)
    if len(raw)!=w*h*4:
        return 2
    img=np.frombuffer(raw,dtype=np.uint8).reshape(h,w,4)[:,:,:3].copy()
    models=root/'models'
    worker=LaTeXOCR(image_resizer_path=models/'image_resizer.onnx',
                    encoder_path=models/'encoder.onnx',
                    decoder_path=models/'decoder.onnx',
                    tokenizer_json=models/'tokenizer.json')
    latex,_=worker(img)
    latex=latex.strip()
    if not latex or len(latex)>2048:
        return 3
    for pos in range(0,len(latex),240):
        data=latex[pos:pos+240].encode('utf-16-le')
        sys.stdout.buffer.write(struct.pack('<6i',0,0,w,h,0,len(data)//2)+data)
    return 0

if __name__=='__main__':
    try:
        sys.exit(main())
    except Exception:
        if '--test' in sys.argv:
            raise
        sys.exit(5)
