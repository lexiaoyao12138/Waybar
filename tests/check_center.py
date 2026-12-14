"""Compare Waybar layout snapshots with media visible and hidden."""
import json
import sys
from pathlib import Path

def center(path):
    report = json.loads(Path(path).read_text())
    widgets = report['center']
    clock = widgets['custom-clock']
    # An odd-width clock on an even-width bar rounds to the nearest pixel.
    assert abs(2 * clock['x'] + clock['width'] - report['width']) <= 1, clock
    return widgets

playing, idle = map(center, sys.argv[1:])
assert 'mpris' not in idle and 'mpris-title' not in idle
for name in idle:
    assert playing[name] == idle[name], name
previous = playing.get('custom-weather-temperature', playing['custom-clock'])
for key in ('mpris', 'mpris-title'):
    widget = playing[key]
    assert widget['x'] - previous['x'] - previous['width'] == 8, key
    previous = widget
print('Clock centered, neighbors stable, media gaps 8px')
