#!/usr/bin/env python3
"""Single stdlib-only collector for four Waybar modules; no sudo or GPU tools."""
import html
import json
import os
import pathlib
import sys
import time

INTERVAL = 1.0
NETWORK_INTERFACE = "ens18"
NETWORK_PREVIOUS = None
ROOT = pathlib.Path(os.environ.get('XDG_RUNTIME_DIR', '/run/user/'+str(os.getuid()))) / 'waybar-hw-metrics'
ROOT.mkdir(mode=0o700, exist_ok=True)
ICONS = {'cpu': '\U000f061a', 'gpu': '\U000f08ae', 'memory': '\U000f035b', 'disk': '\U000f02ca'}
ERRORS = {}

def cpu_counters():
    fields = pathlib.Path('/proc/stat').read_text().splitlines()[0].split()
    assert fields[0] == 'cpu'
    values = list(map(int, fields[1:9]))  # guest/guest_nice already included in user/nice.
    return sum(values), values[3] + values[4]

def memory():
    values = {}
    for line in pathlib.Path('/proc/meminfo').read_text().splitlines():
        key, value = line.split(':', 1)
        values[key] = int(value.split()[0]) * 1024
    total, available = values['MemTotal'], values['MemAvailable']
    return 100 * (total - available) / total, total - available, total

def disk(path):
    s = os.statvfs(path)
    used, available = (s.f_blocks - s.f_bfree) * s.f_frsize, s.f_bavail * s.f_frsize
    return 100 * used / (used + available), used, available

def gpu_device():
    candidates = []
    for p in pathlib.Path('/sys/class/drm').glob('card[0-9]*'):
        if '-' in p.name:
            continue
        vendor = p / 'device/vendor'
        if vendor.exists() and vendor.read_text().strip() == '0x1002' and (p/'device/gpu_busy_percent').exists():
            candidates.append(p/'device')
    if len(candidates) != 1:
        raise RuntimeError('Expected one readable AMD GPU, found '+str(len(candidates)))
    return candidates[0]

def emit(name, value, tooltip):
    value = min(100.0, max(0.0, value))
    cls = 'critical' if value >= 90 else 'warning' if value >= 80 else 'normal'
    rounded = round(value)
    value_text = (f'{rounded:02d}' if name == 'cpu' else str(rounded)) + '%'
    label = '<span font_family="JetBrainsMono Nerd Font Propo" size="10500" weight="normal">'+ICONS[name]+'</span>\u2009<span font_family="SF Pro Display" size="10500" weight="semibold" font_features="tnum=1">'+value_text+'</span>'
    if rounded == 100:
        label = label.replace('size="10500" weight="semibold"', 'size="8000" weight="semibold"')
    doc = {'text': label,
           'tooltip': tooltip+'\nUpdated '+time.strftime('%H:%M:%S')+' / every 2 s',
           'percentage': round(value), 'class': cls}
    atomic_json(name, doc)

def atomic_json(name, doc):
    p = ROOT/(name+'.json')
    tmp = ROOT/(name+'.tmp')
    tmp.write_text(json.dumps(doc, ensure_ascii=False))
    tmp.replace(p)

def safe(name, action):
    try:
        action()
        ERRORS.pop(name, None)
    except Exception as e:
        error = type(e).__name__+': '+str(e)
        if ERRORS.get(name) != error:
            print(name+': '+error, file=sys.stderr, flush=True)
            ERRORS[name] = error
        atomic_json(name, {'text': ICONS[name]+' N/A', 'tooltip': html.escape(error), 'class': 'unavailable'})

def sample_gpu():
    device = gpu_device()
    value = float((device/'gpu_busy_percent').read_text().strip())
    info = ['AMD GPU busy: '+f'{value:.0f}%', 'Metric: amdgpu gpu_busy_percent (not VRAM usage)']
    for title, key in [('VRAM', 'vram'), ('GTT', 'gtt')]:
        used, total = device/('mem_info_'+key+'_used'), device/('mem_info_'+key+'_total')
        if used.exists() and total.exists():
            info.append(title+': '+f'{int(used.read_text())/2**20:.0f} / {int(total.read_text())/2**20:.0f} MiB')
    emit('gpu', value, '\n'.join(info))

def sample_memory():
    value, used, total = memory()
    info = f'Memory: {used/2**30:.2f} / {total/2**30:.2f} GiB\nUsage = (MemTotal - MemAvailable) / MemTotal\nReclaimable page cache is not counted as unavailable.'
    emit('memory', value, info)

def sample_disk():
    value, used, available = disk('/')
    info = [f'/  {value:.1f}% used', f'Used {used/2**30:.2f} GiB / available {available/2**30:.2f} GiB']
    seen = {os.stat('/').st_dev}
    for path in ['/opt', '/var/lib/flatpak']:
        if os.path.exists(path) and os.stat(path).st_dev not in seen:
            seen.add(os.stat(path).st_dev)
            v, u, a = disk(path)
            info.append(f'{path}: {v:.1f}% used, {u/2**30:.2f} GiB used / {a/2**30:.2f} GiB available')
    info.append('/opt and /var/lib/flatpak share the same Btrfs backing device; do not add their usage together.')
    emit('disk', value, '\n'.join(info))

def network_rate_text(rate):
    if rate is None:
        return 'N/A'
    units = ('B/s', 'KB/s', 'MB/s', 'GB/s', 'TB/s')
    value = max(0.0, rate)
    index = 0
    while index < len(units)-1 and round(value) >= 1000:
        value /= 1000
        index += 1
    if round(value, 2) < 10:
        number = f'{value:.2f}'
    elif round(value, 1) < 100:
        number = f'{value:.1f}'
    else:
        number = str(min(999, round(value)))
    return f'{number} {units[index]}'

def emit_network(name, rate, online):
    icon = '\uf062' if name == 'net-up' else '\uf063'
    label = network_rate_text(rate)
    number, sep, unit = label.partition(' ')
    if sep and '.' not in number:
        # Tabular digits match the other formats; reserve only the decimal point's width.
        label = number + '<span alpha="1">.</span>' + sep + unit
    text = ('<span font_family="FontAwesome" size="10500" weight="normal">'
            + icon + '</span>\u2009'
            + '<span font_family="SF Pro Display" size="10500" weight="semibold" font_features="tnum=1">'
            + label + '</span>')
    atomic_json(name, {'text': text, 'class': 'normal' if online else 'unavailable',
                      'tooltip': NETWORK_INTERFACE + ' / bytes per second / decimal units'})

def sample_network():
    global NETWORK_PREVIOUS
    now = time.monotonic()
    try:
        base = pathlib.Path('/sys/class/net') / NETWORK_INTERFACE
        online = (base / 'operstate').read_text().strip() == 'up'
        counters = tuple(int((base / 'statistics' / key).read_text())
                         for key in ('tx_bytes', 'rx_bytes'))
        if not online:
            raise OSError('Interface down')
    except (OSError, ValueError):
        NETWORK_PREVIOUS = None
        for name in ('net-up', 'net-down'):
            emit_network(name, None, False)
        return
    rates = [0.0, 0.0]
    if NETWORK_PREVIOUS is not None:
        before, previous = NETWORK_PREVIOUS
        elapsed = now - before
        if elapsed > 0:
            rates = [max(0, current-old)/elapsed for current, old in zip(counters, previous)]
    NETWORK_PREVIOUS = (now, counters)
    for name, rate in zip(('net-up', 'net-down'), rates):
        emit_network(name, rate, True)

def main():
    previous = cpu_counters()
    sample_network()
    tick = 0
    while True:
        time.sleep(INTERVAL)
        sample_network()
        tick += 1
        if tick % 2:
            continue
        current = cpu_counters()
        total, idle = current[0]-previous[0], current[1]-previous[1]
        previous = current
        def sample_cpu():
            if total <= 0:
                raise RuntimeError('CPU counter delta unavailable')
            value = 100 * (total-idle) / total
            info = f'CPU total utilization: {value:.1f}% / {os.cpu_count()} logical CPUs'
            emit('cpu', value, info)
        safe('cpu', sample_cpu)
        safe('gpu', sample_gpu)
        safe('memory', sample_memory)
        safe('disk', sample_disk)

if __name__ == '__main__':
    main()
