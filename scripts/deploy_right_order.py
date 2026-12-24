#!/usr/bin/env python3
"""Preview/apply the fixed right-side order while preserving other widgets."""
from copy import deepcopy
from pathlib import Path
import argparse
import datetime
import json
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parent.parent
CONFIG = Path.home() / '.config/waybar/config.jsonc'
IDS = ['Cachy-Update', 'Fcitx']


def reorder(config):
    config = deepcopy(config)
    modules = config['modules-right']
    bluetooth = [
        name for name in modules if name.partition('#')[0] in ('bluetooth', 'custom/bluetooth')
    ]
    fixed = [
        'lexiaoyao/net-down', 'lexiaoyao/net-up', 'lexiaoyao/cpu',
        'lexiaoyao/memory', 'lexiaoyao/disk', 'tray#system',
        'custom/audio', *bluetooth, 'custom/network', 'custom/power',
    ]
    config['modules-right'] = ['niri/recording'] + [
        module for module in modules if module not in fixed and module != 'niri/recording'
    ] + fixed
    tray = config.setdefault('tray', {})
    system_tray = deepcopy(tray)
    system_tray.pop('ignore-list', None)
    system_tray.update({'include-list': IDS, 'orders': dict(zip(IDS, [1, 2])),
                        'reverse-direction': False})
    config['tray#system'] = system_tray
    tray['ignore-list'] = list(dict.fromkeys(tray.get('ignore-list', []) + IDS))
    return config


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true')
    parser.add_argument('--output', type=Path, default=ROOT / 'artifacts/right-order/config.jsonc')
    args = parser.parse_args()
    original = CONFIG.read_text()
    desired = json.dumps(reorder(json.loads(original)), ensure_ascii=False, indent=2) + '\n'
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(desired)
    print('Prepared:', args.output, flush=True)
    if args.apply:
        backup = CONFIG.with_name(CONFIG.name + '.bak-order-' +
                                  datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f'))
        shutil.copy2(CONFIG, backup)
        try:
            CONFIG.write_text(desired)
            subprocess.run([sys.executable, str(ROOT / 'scripts/deploy.py')], check=True)
        except BaseException:
            CONFIG.write_text(original)
            subprocess.run(['systemctl', '--user', 'restart', 'omarchy-waybar-niri.service'],
                           check=False)
            raise
        print('Configuration backup:', backup)
