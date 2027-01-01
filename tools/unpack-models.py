#!/usr/bin/env python3
"""Reconstruct the exact frozen City Evolution benchmark model asset."""
from pathlib import Path
import hashlib
import gzip
root=Path(__file__).resolve().parents[1]
asset=root/'assets'/'models.cebm'
expected=(root/'ASSET-SHA256.txt').read_text().split()[0]
if asset.exists():
    if hashlib.sha256(asset.read_bytes()).hexdigest()==expected:
        print('Benchmark model asset already verified.')
        raise SystemExit(0)
    raise SystemExit('Existing models.cebm has incorrect checksum.')
parts=sorted((root/'assets'/'model-parts').glob('models.cebm.gz.*'))
if len(parts)!=10:
    raise SystemExit(f'Expected 10 compressed model parts; got {len(parts)}')
raw=gzip.decompress(b''.join(p.read_bytes() for p in parts))
if hashlib.sha256(raw).hexdigest()!=expected:
    raise SystemExit('Model checksum mismatch; aborting.')
tmp=asset.with_suffix('.tmp')
tmp.write_bytes(raw)
tmp.replace(asset)
print(f'Verified and restored {asset.name}: {len(raw):,} bytes; SHA256 {expected}')
