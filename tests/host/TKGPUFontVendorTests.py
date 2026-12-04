"""Verify the offline font/rasterizer inputs exactly match pinned upstream bytes."""
import hashlib
import json
from pathlib import Path
root=Path(__file__).resolve().parents[2]
records=json.loads((root/'third_party/font-sources.json').read_text(encoding='utf-8'))
assert len(records)==4
for record in records:
    path=(root/record['path']).resolve()
    assert path.is_relative_to(root/'third_party')
    assert hashlib.sha256(path.read_bytes()).hexdigest()==record['sha256'],record['path']
    assert record['url'].startswith('https://raw.githubusercontent.com/')
print('Pinned font/rasterizer sources and licenses verified offline')
