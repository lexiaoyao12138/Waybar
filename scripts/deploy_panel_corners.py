#!/usr/bin/env python3
"""Apply the reviewed QML corner patch to plugin sources and installed assets."""
from pathlib import Path
import datetime
import json
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
PATCH = ROOT / 'integrations/continuous-panel-corners.patch'
SERVICE = 'omarchy-waybar.service'
FILES = [line[6:] for line in PATCH.read_text().splitlines() if line.startswith('+++ b/')]


def ctl(*args, check=True):
    return subprocess.run(['systemctl', '--user', *args, SERVICE], check=check,
                          capture_output=True, text=True)


def restore(backup):
    for entry in json.loads((backup / 'files.json').read_text()):
        shutil.copy2(backup / entry['backup'], entry['target'])
    ctl('restart')
    print('Restored:', backup)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == '--rollback':
        restore(Path(sys.argv[2]))
        return
    targets = [Path.home() / 'Projects/waybar-plugins',
               Path.home() / '.local/share/omarchy-waybar']
    # Validate every change before writing either destination.
    with tempfile.TemporaryDirectory(prefix='panel-corners-deploy-') as temp:
        staged = []
        for index, target in enumerate(targets):
            stage = Path(temp) / str(index)
            for name in FILES:
                dest = stage / name
                dest.parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(target / name, dest)
            subprocess.run(['patch', '--batch', '--forward', '-p1', '-d', str(stage),
                            '-i', str(PATCH)], check=True)
            staged.append(stage)
        if ctl('is-active', check=False).returncode:
            raise SystemExit('The existing plugin service must be active before deployment.')
        backup = ROOT / 'artifacts/rounded-panels/backups' / datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')
        backup.mkdir(parents=True)
        entries = []
        for index, target in enumerate(targets):
            for name in FILES:
                saved = Path(str(index)) / name
                (backup / saved).parent.mkdir(parents=True, exist_ok=True)
                shutil.copy2(target / name, backup / saved)
                entries.append({'target': str(target / name), 'backup': str(saved)})
        (backup / 'files.json').write_text(json.dumps(entries, indent=2) + '\n')
        try:
            for target, stage in zip(targets, staged):
                for name in FILES:
                    shutil.copy2(stage / name, target / name)
            ctl('restart')
            time.sleep(2)
            ctl('is-active')
        except BaseException:
            restore(backup)
            raise
        print('Applied continuous corners to source and installed QML.')
        print('Backup:', backup)
        print('Rollback: python3', Path(__file__).resolve(), '--rollback', backup)


if __name__ == '__main__':
    main()
