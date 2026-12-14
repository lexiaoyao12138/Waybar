#!/usr/bin/env python3
"""Exercise the installer in a temporary home with a simulated user service."""
from contextlib import redirect_stdout
from io import StringIO
from pathlib import Path
from subprocess import CompletedProcess
from tempfile import TemporaryDirectory
from unittest.mock import patch


source = (Path(__file__).resolve().parents[1] / 'scripts/deploy.py').read_text()
for existing in (False, True):
    with TemporaryDirectory() as directory:
        root = Path(directory)
        home = root / 'home'
        repo = root / 'repo'
        binary = home / '.local/bin/waybar-lexiaoyao'
        dropin = home / '.config/systemd/user/omarchy-waybar-niri.service.d/90-lexiaoyao.conf'
        unit = dropin.parent.parent / 'omarchy-waybar-niri.service'
        unit.parent.mkdir(parents=True)
        unit.write_text('[Service]\nExecStart=/usr/bin/waybar\n')
        build = repo / 'build/waybar'
        build.parent.mkdir(parents=True)
        build.write_text('new binary')
        custom = '[Service]\nExecStart=\nExecStart=%h/.local/bin/waybar-lexiaoyao --config %h/.config/waybar/config.jsonc --style %h/.config/waybar/style.css\n'
        if existing:
            dropin.parent.mkdir()
            dropin.write_text(custom)

        def run(command, **kwargs):
            args = command[2:]
            status = 1 if args == ['is-active', 'waybar-hw-metrics.service'] else 0
            output = '123\n' if args[:1] == ['show'] else ''
            return CompletedProcess(command, status, output, '')

        resolve = Path.resolve

        def resolve_path(path, *args, **kwargs):
            return binary if str(path) == '/proc/123/exe' else resolve(path, *args, **kwargs)

        with patch.object(Path, 'home', return_value=home), \
             patch.object(Path, 'resolve', resolve_path), \
             patch('subprocess.run', side_effect=run), \
             patch('time.sleep'), \
             patch('sys.argv', ['deploy.py']), \
             redirect_stdout(StringIO()):
            exec(compile(source, 'scripts/deploy.py', 'exec'),
                 {'__file__': str(repo / 'scripts/deploy.py'), '__name__': '__main__'})

        assert binary.read_text() == 'new binary'
        if existing:
            assert dropin.read_text() == custom, 'Updating must preserve custom widget launch arguments'
            backup = Path((home / '.local/state/waybar-lexiaoyao/latest').read_text().strip())
            assert (backup / 'dropin.conf').read_text() == custom
        else:
            assert '--config builtin:lexiaoyao' in dropin.read_text()

print('Deployment preserves existing configuration; first install uses defaults')
