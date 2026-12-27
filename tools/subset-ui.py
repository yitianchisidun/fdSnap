"""Rebuild the application-local text faces. Pass the upstream variable TTF."""
from hashlib import sha256
from pathlib import Path
from io import BytesIO
from tempfile import NamedTemporaryFile
import sys

from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

source = Path(sys.argv[1])
digest = "a3041811a78c361b1de50f953c805e0244951c21c5bd412f7232ef0d899af0da"
if sha256(source.read_bytes()).hexdigest() != digest:
    raise SystemExit("Expected the font listed in THIRD_PARTY_NOTICES.txt")

root = Path(__file__).resolve().parents[1]
ui = sorted(p for p in (root / "native").iterdir() if p.suffix in {".cpp", ".h", ".rc"})
ui += [root / "tests" / "SurfaceChecks.h", root / "tests" / "MotionChecks.h"]
chars = set("".join(p.read_text(encoding="utf-8") for p in ui))
chars.update(map(chr, range(32, 127)))
chars.update("…−×·↑↓↔←→⏎⌫＋")
font = TTFont(source, recalcTimestamp=False)
charset = {ord(c) for c in chars if ord(c) >= 32}
missing = charset.difference(font.getBestCmap())
if any(0x4e00 <= c <= 0x9fff for c in missing):
    raise SystemExit("Missing Han glyphs")
opts = subset.Options()
opts.hinting = True
sub = subset.Subsetter(options=opts)
sub.populate(unicodes=charset)
sub.subset(font)
for weight, style in [(400, "Regular"), (600, "SemiBold")]:
    # Slight optical compensation for small horizontal and diagonal strokes.
    # Retain the regular face class so text format matching stays deterministic.
    face = instantiateVariableFont(font, {"wght": 445 if weight == 400 else weight})
    face["OS/2"].usWeightClass = weight
    face.recalcTimestamp = False
    family = "fd Sans"
    for idx, value in {1: family, 2: style, 3: "fd Sans UI 2.1 " + style,
                       4: family + " " + style, 6: "fdSans-" + style,
                       16: family, 17: style}.items():
        face["name"].removeNames(nameID=idx)
        face["name"].setName(value, idx, 3, 1, 0x409)
    path = root / "assets" / ("fdSans.ttf" if weight == 400 else "fdSans-SemiBold.ttf")
    buffer = BytesIO()
    face.save(buffer)
    data = buffer.getvalue()
    if not path.exists() or path.read_bytes() != data:
        with NamedTemporaryFile(dir=path.parent, delete=False) as staged:
            temp = Path(staged.name)
            staged.write(data)
        try:
            temp.replace(path)
        finally:
            temp.unlink(missing_ok=True)
    print(path.name, len(face.getBestCmap()), sha256(data).hexdigest())
