#!/usr/bin/env python3
"""Install/roll back the tested user build, leaving /usr/bin/waybar untouched."""
from pathlib import Path
import datetime
import json
import os
import shutil
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parent.parent
HOME_DIR=Path.home()
STATE=HOME_DIR/'.local/state/waybar-lexiaoyao'
BINARY=HOME_DIR/'.local/bin/waybar-lexiaoyao'
DROPIN=HOME_DIR/'.config/systemd/user/omarchy-waybar-niri.service.d/90-lexiaoyao.conf'
SAMPLER='waybar-hw-metrics.service'
BAR='omarchy-waybar-niri.service'

def ctl(*args,check=True):
    return subprocess.run(['systemctl','--user',*args],check=check,capture_output=True,text=True)

def save_file(path,backup,name):
    if path.exists():shutil.copy2(path,backup/name)

def restore(backup):
    info=json.loads((backup/'state.json').read_text())
    # Remove only files created by this installer, or restore their exact previous contents.
    for path,name in ((DROPIN,'dropin.conf'),(BINARY,'binary')):
        old=backup/name
        if old.exists():
            path.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(old,path)
        else:path.unlink(missing_ok=True)
    ctl('daemon-reload')
    for relative,target in info.get('sampler_links',{}).items():
        link=HOME_DIR/'.config/systemd/user'/relative
        link.parent.mkdir(parents=True,exist_ok=True)
        if not link.is_symlink():link.symlink_to(target)
    if info.get('sampler_links'):ctl('daemon-reload')
    if info['sampler_active']:ctl('start',SAMPLER)
    if info['bar_active']:ctl('restart',BAR)
    else:ctl('stop',BAR)
    print('Restored:',backup)

if len(sys.argv)>1 and sys.argv[1]=='rollback':
    backup=Path(sys.argv[2]) if len(sys.argv)>2 else Path((STATE/'latest').read_text().strip())
    restore(backup);sys.exit(0)

source=ROOT/'build/waybar'
if not source.is_file():raise SystemExit('Build first: ./scripts/build.sh')
if not ctl('is-active',BAR,check=False).returncode==0:
    raise SystemExit('The existing Niri Waybar service must be active before deployment.')
backup=STATE/datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')
backup.mkdir(parents=True)
unit_root=HOME_DIR/'.config/systemd/user'
links={str(link.relative_to(unit_root)):os.readlink(link)
       for link in unit_root.rglob(SAMPLER) if link.is_symlink()}
info={'sampler_links':links,
      'sampler_active':ctl('is-active',SAMPLER,check=False).returncode==0,
      'bar_active':True}
(backup/'state.json').write_text(json.dumps(info,indent=2)+'\n')
save_file(BINARY,backup,'binary');save_file(DROPIN,backup,'dropin.conf')
shutil.copy2(HOME_DIR/'.config/systemd/user'/BAR,backup/'original-service.conf')
try:
    BINARY.parent.mkdir(parents=True,exist_ok=True)
    temp=BINARY.with_suffix('.new');shutil.copy2(source,temp);os.chmod(temp,0o755);os.replace(temp,BINARY)
    # Existing installations may use an external config with custom widgets.
    # Updating the binary must not reset their launch arguments to the defaults.
    if not DROPIN.exists():
        DROPIN.parent.mkdir(parents=True,exist_ok=True)
        DROPIN.write_text('[Service]\nExecStart=\nExecStart=%h/.local/bin/waybar-lexiaoyao --config builtin:lexiaoyao --style builtin:lexiaoyao\n')
    ctl('daemon-reload');ctl('restart',BAR)
    # Wait beyond initial setup and the first CPU sampling window.
    time.sleep(4)
    ctl('is-active',BAR)
    pid=ctl('show',BAR,'--property=MainPID','--value').stdout.strip()
    if not pid or Path('/proc',pid,'exe').resolve()!=BINARY:
        raise RuntimeError('The service is not running the installed binary')
    ctl('disable','--now',SAMPLER)
    (STATE/'latest').write_text(str(backup)+'\n')
    print('Installed:',BINARY)
    print('Running PID:',pid)
    print('Backup:',backup)
    print('Rollback: python3',ROOT/'scripts/deploy.py','rollback',backup)
except BaseException:
    restore(backup)
    raise
