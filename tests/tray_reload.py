import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time


def wait_for(predicate):
    deadline = time.monotonic() + 5
    while not predicate():
        if time.monotonic() > deadline:
            raise TimeoutError(log.read_text()[-1800:])
        time.sleep(0.025)


def property_value(name):
    return subprocess.check_output([
        'busctl', '--user', 'get-property', 'org.kde.StatusNotifierWatcher',
        '/StatusNotifierWatcher', 'org.kde.StatusNotifierWatcher', name
    ], text=True).strip()


def check_trays(offset):
    def ready():
        segment = log.read_text()[offset:]
        return (segment.count('Tray::onAdd') == 2 and
                segment.count("matched pattern 'Cachy-Update'") == 1)

    wait_for(ready)
    assert property_value('RegisteredStatusNotifierItems') == registered
    assert property_value('IsStatusNotifierHostRegistered') == 'b true'


if __name__ == '__main__':
    if len(sys.argv) == 1:
        os.execvp('dbus-run-session', ['dbus-run-session', '--', sys.executable, __file__, 'run'])

    config = {
        'modules-right': ['tray', 'tray#system'],
        'tray': {'ignore-list': ['Cachy-Update']},
        'tray#system': {'include-list': ['Cachy-Update']}
    }
    count = int(os.environ.get('TRAY_RELOAD_COUNT', '20'))
    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        cfg = root / 'config.json'
        cfg.write_text(json.dumps(config))
        log = root / 'waybar.log'
        state = Path(os.getenv('XDG_STATE_HOME', Path.home() / '.local/state')) / 'arch-update'
        local = root / 'state/arch-update'
        local.mkdir(parents=True)
        for file in [state / 'tray_icon', *state.glob('last_updates_check*')]:
            shutil.copyfile(file, local / file.name)
        events = root / 'owner.log'
        rule = ("type='signal',sender='org.freedesktop.DBus',member='NameOwnerChanged',"
                "arg0='org.kde.StatusNotifierWatcher'")
        host_rule = ("type='signal',interface='org.kde.StatusNotifierWatcher',"
                     "member='StatusNotifierHostUnregistered'")
        with events.open('w') as output:
            monitor = subprocess.Popen(['dbus-monitor', '--session', rule, host_rule], stdout=output)
        binary = os.environ.get('WAYBAR_BIN', 'build/waybar')
        with log.open('w') as output:
            wait_for(lambda: 'NameAcquired' in events.read_text())
            bar = subprocess.Popen([binary, '-c', cfg, '-s', 'resources/lexiaoyao/style.css'],
                                   stdout=output, stderr=subprocess.STDOUT)
        app = None
        try:
            wait_for(lambda: log.read_text().count('pre-registered SNI items') == 2)
            app = subprocess.Popen(['/usr/lib/arch-update/arch-update-tray'],
                                   env={**os.environ, 'XDG_STATE_HOME': str(local.parent)})
            wait_for(lambda: 'Tray::onAdd' in log.read_text())
            registered = property_value('RegisteredStatusNotifierItems')
            assert registered.startswith('as 1 '), registered
            check_trays(0)
            for _ in range(count):
                offset = len(log.read_text())
                bar.send_signal(signal.SIGUSR2)
                check_trays(offset)
            text = log.read_text()
            ownership_changes = events.read_text().count('member=NameOwnerChanged')
            assert ownership_changes == 1, ownership_changes
            assert 'member=StatusNotifierHostUnregistered' not in events.read_text()
            assert text.count('Tray::onAdd') == 2 * (count + 1)
            assert 'CRITICAL' not in text
            app.terminate()
            app.wait(timeout=5)
            wait_for(lambda: property_value('RegisteredStatusNotifierItems') == 'as 0')
            cfg.write_text('{"modules-right":["clock"]}')
            bar.send_signal(signal.SIGUSR2)
            wait_for(lambda: subprocess.run([
                'busctl', '--user', 'status', 'org.kde.StatusNotifierWatcher'
            ], capture_output=True).returncode != 0)
            wait_for(lambda: events.read_text().count('member=NameOwnerChanged') == 2)
            bar.send_signal(signal.SIGINT)
            assert bar.wait(timeout=5) == 0
            print(f'{count} reloads passed, no re-registration, watcher released')
        finally:
            for process in (app, bar, monitor):
                if process and process.poll() is None:
                    process.terminate()
                    process.wait(timeout=5)
