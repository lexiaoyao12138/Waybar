#!/usr/bin/env python3
"""Validate actual module ink gaps and square workspace targets from self-render."""
from pathlib import Path
import json
import sys
from PIL import Image
path=Path(sys.argv[1] if len(sys.argv)>1 else 'artifacts/bar-0.png')
image=Image.open(path).convert('RGBA')
report=json.loads(path.with_suffix('.json').read_text())
scale=report['scale']
pixels=image.load()
threshold=max(pixels[image.width//3,image.height//2][:3])+10
regions=[]
for module in report['right']:
    x=module['x']*scale
    width=module['width']*scale
    columns=[column for column in range(x,x+width)
             if any(max(pixels[column,y][:3])>threshold for y in range(4,image.height-4))]
    if columns:regions.append((min(columns),max(columns)))
regions.sort()
gaps=[b[0]-a[1]-1 for a,b in zip(regions,regions[1:])]
assert gaps and all(gap==8*scale for gap in gaps),gaps
if 'tasks' in report:
    targets = report['tasks']
    assert all(w['width'] == 28 and w['height'] == 24 for w in targets), targets
    assert all(b['x'] - a['x'] == 28 for a, b in zip(targets, targets[1:])), targets
    for target in targets:
        x = (target['x'] + 2) * scale
        y = target['y'] * scale
        side = 24 * scale
        assert 2 * y + side == image.height, target
        ink = [(i, j) for i in range(side) for j in range(side)
               if max(pixels[x+i, y+j][:3]) > 120]
        assert ink, target
        for axis in zip(*ink):
            assert min(axis) >= 3 * scale and max(axis) < side - 3 * scale, target
            assert abs(min(axis) + max(axis) + 1 - side) <= 1, target
else:
    targets = report['workspaces']
    assert targets and all(w['width'] == 24 and w['height'] == 24 for w in targets), targets
print(f'Live {scale}x: module ink gaps {gaps}; {len(targets)} left targets checked.')
