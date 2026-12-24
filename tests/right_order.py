import json
import os
from pathlib import Path
import subprocess
import sys
from tempfile import TemporaryDirectory


root = Path(__file__).resolve().parents[1]
default = json.loads((root / 'resources/lexiaoyao/config.json').read_text())
order = default['modules-right']
network = order.index('custom/network')
assert order[network - 2:network] == ['custom/audio', 'bluetooth']

with TemporaryDirectory() as directory:
    home = Path(directory)
    source = home / '.config/waybar/config.jsonc'
    source.parent.mkdir(parents=True)
    output = home / 'preview.jsonc'
    for name in ('bluetooth', 'custom/bluetooth', 'bluetooth#adapter', None):
        config = default.copy()
        config['modules-right'] = [m for m in order if m != 'bluetooth']
        config.pop('bluetooth')
        if name:
            config['modules-right'].insert(2, name)
            config[name] = default['bluetooth']
        source.write_text(json.dumps(config))
        subprocess.run([sys.executable, root / 'scripts/deploy_right_order.py', '--output', output],
                       env={**os.environ, 'HOME': directory}, check=True)
        result = json.loads(output.read_text())
        expected = [name if m == 'bluetooth' else m for m in order]
        assert result['modules-right'] == [m for m in expected if m]
        assert not name or result[name] == config[name]
        assert json.loads(source.read_text()) == config
