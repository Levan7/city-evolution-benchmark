"""Inspect actual bgfx diagnostic screenshots; hosted software runners aren't physical GPU tests."""
from pathlib import Path
import struct
import sys
from collections import Counter

root = Path(sys.argv[1])
for path in sorted(root.glob("*.tga")):
    b = path.read_bytes()
    if len(b) < 18:
        print(f"{path.name}: invalid TGA")
        continue
    width, height, bits = *struct.unpack_from("<HH", b, 12), b[16]
    stride = bits // 8
    start = 18 + b[0]
    if b[2] != 2 or stride not in (3, 4) or len(b) < start + width * height * stride:
        print(f"{path.name}: unsupported TGA format; inspect manually")
        continue
    # Quantized color histogram outside the text overlay; detects empty/uniform clear frames.
    colors = Counter()
    for y in range(height // 4, height, 4):
        for x in range(0, width, 4):
            idx = start + (y * width + x) * stride
            blue, green, red = b[idx:idx+3]
            colors[(red//16, green//16, blue//16)] += 1
    dominant = colors.most_common(1)[0][1] / sum(colors.values()) if colors else 1
    print(f"{path.name}: {width}x{height}, {len(colors)} color bins, dominant {dominant:.1%}")
    if len(colors) < 4 or dominant > .97:
        print("WARNING: near-uniform frame; inspect before using score")
if not list(root.glob("*.tga")):
    print("WARNING: no GPU readback available from hosted runner; visual validation remains unverified")
