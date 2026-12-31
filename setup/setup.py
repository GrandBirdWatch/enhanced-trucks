# Adapted for Enhanced Trucks from SirReborn/leonida-outfitters @ 597b7e9f407794fe20122b2c9b797ff09f474658
# Copyright (c) 2026 SirReborn. See THIRD_PARTY.md.
import os, sys, json, subprocess, re
HERE = os.path.dirname(os.path.abspath(__file__))
EXE = 'game_scarlett_master.exe'
TEQUILA = 'tequila.exe'
VODKA_FORK = ('vodka-continued.exe', 'vodka-continued-znver5.exe')
VODKA_EXES = ('vodka.exe', 'vodka-znver5.exe') + VODKA_FORK
RUNNERS = (TEQUILA, 'larp.exe', 'larp-znver5.exe') + VODKA_EXES

class Fail(Exception):
    advice = ''      # what the player can do about it; easy.py shows it below the message
    guess = False


class Log:
    def __init__(s):
        s.lines, s.subst, s.f = [], [], None
        s.echo = lambda t: print(t, flush=True)      # easy.py shows only its own progress lines

    def redact(s, t):
        t = str(t)
        low = t.lower() if t.isascii() else None     # some tools write 12 MB: a plain search first, the slow one only if it finds something
        for a, b in s.subst:
            for v in {a, a.replace('\\', '/'), a.replace('/', '\\')}:
                if low is not None and v.isascii() and v.lower() not in low: continue
                t = re.sub(re.escape(v), b.replace('\\', '\\\\'), t, flags=re.I)
        return t

    def __call__(s, *a):
        t = s.redact(' '.join(str(x) for x in a))
        s.echo(t)
        s.lines.append(t)
        if s.f: s.f.write(t + '\n'); s.f.flush()

    def open(s, path, append=False):
        s.f = open(path, 'a' if append else 'w', encoding='utf-8', newline='\n')
        for l in s.lines: s.f.write(l + '\n')


log = Log()

def setup_subst(**dirs):
    pairs = [(os.path.abspath(v), f'<{k}>') for k, v in dirs.items() if v]
    pairs += [(HERE, '<setup>')]
    for env, tag in (('USERPROFILE', '<user>'), ('LOCALAPPDATA', '<localappdata>'), ('TEMP', '<temp>')):
        if os.environ.get(env): pairs.append((os.environ[env], tag))
    log.subst = sorted(pairs, key=lambda p: -len(p[0]))


def running_paths(names):
    """Full paths of running processes with these exe names (PowerShell Get-Process; empty if not available)."""
    stems = ','.join(os.path.splitext(n)[0] for n in names)
    try:
        r = subprocess.run([os.path.join(os.environ['SystemRoot'], 'System32', 'WindowsPowerShell', 'v1.0', 'powershell.exe'), '-NoProfile', '-NonInteractive', '-Command',
                            '[Console]::OutputEncoding=[Text.UTF8Encoding]::new($false); '
                            f'Get-Process -Name {stems} -ErrorAction SilentlyContinue | ForEach-Object {{ $_.Path }}'],
                           capture_output=True, text=True, encoding="utf8", errors="replace", timeout=30)
        return [l.strip() for l in r.stdout.splitlines() if l.strip()]
    except (OSError, subprocess.SubprocessError):
        return []


def vodka_config(part='paths'):
    """One part of VODKA's launcher-config.json (%APPDATA%\\app.skuza.vodka, or beside the launcher; on Linux ~/.config/vodka,
    with Linux paths in it)."""
    linux = wine()
    places = [os.path.join(h, '.config', n, 'launcher-config.json') for h in linux_homes() for n in ('vodka', 'app.skuza.vodka')] if linux else []
    if os.environ.get('APPDATA'): places.append(os.path.join(os.environ['APPDATA'], 'app.skuza.vodka', 'launcher-config.json'))
    for d in vodka_dirs(): places.append(os.path.join(d, 'launcher-config.json'))
    for p in places:
        try:
            with open(p, encoding='utf-8-sig') as f: d = json.load(f).get(part, {})
            if not isinstance(d, dict): return {}
            return {k: typed_path(v) if linux and isinstance(v, str) else v for k, v in d.items()} if part == 'paths' else d
        except (OSError, ValueError, AttributeError):
            continue
    return {}


def vodka_dirs():
    out = []
    try:
        import winreg
        with winreg.OpenKey(winreg.HKEY_CURRENT_USER, r'Software\VODKA') as k:
            out.append(winreg.QueryValueEx(k, 'InstallDir')[0])
    except (OSError, ImportError):
        pass
    return out


def tequila_config(part='paths'):
    """One part of the launcher-config.json of Tequila's launcher; {} when it is not there or cannot be read."""
    try:
        with open(os.path.join(os.environ['APPDATA'], 'app.tequila.launcher', 'launcher-config.json'), encoding='utf-8-sig') as f: d = json.load(f).get(part, {})
        return d if isinstance(d, dict) else {}
    except (OSError, ValueError, KeyError, AttributeError):
        return {}


def tequila_native(d):
    """True when d is the folder of Tequila's native version: `native`, with Tequila's own program above it."""
    d = os.path.abspath(d)
    return os.path.basename(d).lower() == 'native' and os.path.isfile(os.path.join(os.path.dirname(d), TEQUILA))


def wine():
    """True on Linux (Wine or Proton). PowerShell is an empty stand-in there: it does nothing and reports success."""
    import ctypes
    try: return hasattr(ctypes.WinDLL('ntdll'), 'wine_get_version')
    except (OSError, AttributeError): return False


def typed_path(t):
    """A path as the player typed, pasted or dragged it in; a Linux one (/home/me/Games) as Wine names it (Z:\\home\\me\\Games)."""
    t = t.strip()
    if len(t) > 1 and t[0] == t[-1] and t[0] in '"\'': t = t[1:-1]
    elif t.startswith('/'): t = re.sub(r'\\(.)', r'\1', t)      # a terminal puts \ before a space
    if t.lower().startswith('file://'):
        import urllib.parse
        t = urllib.parse.unquote(t[7:])
    if t.startswith('~/') and linux_homes(): t = linux_homes()[0] + t[1:]
    if t.startswith('/'): t = 'Z:' + t
    return os.path.normpath(t) if t else ''


def linux_homes():
    """The Linux home folders, the player's own first. Wine shows the whole Linux disk as Z:."""
    import glob
    own = re.sub(r'^\\\?\?\\(unix(?=\\))?', lambda m: 'Z:' if m[1] else '', os.environ.get('WINEHOMEDIR', ''))
    out = []
    for d in [own] + sorted(glob.glob('Z:\\home\\*') + glob.glob('Z:\\var\\home\\*')):
        if d and os.path.isdir(d) and not any(same(d, x) for x in out): out.append(d)
    return out


def same(a, b):
    """The same folder; on Linux one folder can have two names (C:\\... and Z:\\home\\...\\drive_c\\...)."""
    if os.path.abspath(a).lower() == os.path.abspath(b).lower(): return True
    try: return wine() and os.path.samefile(a, b)
    except OSError: return False


def running_candidates():
    # Only the game child can switch this plugin. Its VISE root is one level up.
    for p in running_paths(RUNNERS):
        d, exe = os.path.split(p)
        if exe.lower() == TEQUILA:
            if not tequila_native(d): continue
            d = os.path.dirname(d)
        if os.path.isfile(os.path.join(d,'vise_core.dll')):
            yield exe, d


def find_game(mods):
    """Use the active launcher's own config, never a different installed launcher."""
    tries = []
    if os.path.isfile(os.path.join(mods, 'tequila.exe')):
        cfg = tequila_config()
    elif os.path.isfile(os.path.join(mods, 'larp.exe')) or os.path.isfile(os.path.join(mods, 'larp-znver5.exe')):
        cfg = {}
        for name in ('larp-game-dir.txt','game-dir.txt'):
            p = os.path.join(mods,name)
            if os.path.isfile(p):
                with open(p, encoding='utf-8-sig') as f: tries.append((name, f.readline().strip().strip('"')))
    else:
        cfg = vodka_config()
    gd = cfg.get('gameDir')
    if gd and (not cfg.get('larpExe') or same(os.path.dirname(cfg['larpExe']), mods)):
        tries.append(('launcher-config paths.gameDir', gd))
    for where, d in tries:
        if is_game(d): return where, os.path.abspath(d)
    return None


def is_game(d):
    return bool(d) and all(os.path.isfile(os.path.join(d,n)) for n in (EXE, 'audio.rpf'))


def linux_roots(homes=None, disk='Z:\\'):
    """(folder, how deep) to search on Linux: the Windows disks of Steam, Lutris, Bottles, Heroic, PortProton and plain Wine (many
    are in folders that start with a dot, which the search skips), then the home folders and other drives."""
    import glob
    look = lambda base, *pats: [p for q in pats for p in sorted(glob.glob(os.path.join(glob.escape(base), *q.split('/'))))]
    disks, near = [], []
    for h in linux_homes() if homes is None else homes:
        steam = [f'{s}/steamapps/compatdata/*/pfx/drive_c' for s in ('.local/share/Steam', '.steam/steam', '.var/app/com.valvesoftware.Steam/.local/share/Steam')]
        disks += look(h, '.wine/drive_c', '.local/share/vodka/*/drive_c', '.local/share/vodka/*/pfx/drive_c', 'Games/*/drive_c', 'Games/umu/*/drive_c', 'Games/Heroic/Prefixes/*/drive_c', 'Games/Heroic/Prefixes/default/*/drive_c',
                      '.local/share/bottles/bottles/*/drive_c', '.var/app/com.usebottles.bottles/data/bottles/bottles/*/drive_c',
                      'PortProton/data/prefixes/*/drive_c', '.local/share/PortProton/data/prefixes/*/drive_c', *steam)
        near += [(h, 4), (os.path.join(h, '.local', 'share'), 2)]
    near += [(d, 4) for d in look(disk, 'run/media/*/*', 'media/*/*', 'mnt/*')]
    # the disks come before the homes: a folder is read once, and from the home a disk in Games would not be read deep enough
    return [(d, 2) for c in disks for d in look(c, 'users/*/AppData/Local', 'Program Files', 'Program Files (x86)')] + [(c, 3) for c in disks] + near

_seen = None
SKIP_DIRS = {'dosdevices', 'windows', 'program files', 'program files (x86)', 'programdata', 'node_modules', 'system volume information', 'appdata'}


def search_pc(seconds=None):
    """{exe name: [full paths]} of a layer or the game unzipped in a usual place (no launcher, nothing registered):
    Desktop, Downloads, Documents, Games, Program Files and every fixed drive, a few folders deep, for at most `seconds`
    (15, on Linux 30). Reads folder names only."""
    global _seen
    if _seen is not None: return _seen
    import ctypes, time
    want = {*RUNNERS, EXE.lower()}
    _seen = {w: [] for w in want}
    linux = wine()
    end, home, done = time.time() + (seconds or (30 if linux else 15)), os.path.expanduser('~'), set()
    roots = linux_roots() if linux else []
    roots += [(os.path.join(home, n), 4) for n in ('Desktop', 'Downloads', 'Documents', 'Games')]
    if os.environ.get('OneDrive'): roots += [(os.path.join(os.environ['OneDrive'], n), 4) for n in ('Desktop', 'Documents')]
    roots += [(os.environ[k], 3) for k in ('LOCALAPPDATA', 'ProgramFiles', 'ProgramFiles(x86)') if os.environ.get(k)]
    roots += [(f'{c}:\\', 4) for c in 'CDEFGHIJKLMNOPQRSTUVWXY' + ('' if linux else 'Z') if ctypes.windll.kernel32.GetDriveTypeW(f'{c}:\\') == 3]
    for root, depth in roots:
        level = [root]
        for _ in range(depth + 1):
            below = []
            for d in level:
                if time.time() > end: return _seen
                if d.lower() in done: continue
                done.add(d.lower())
                try:
                    with os.scandir(d) as it:
                        for e in it:
                            n = e.name.lower()
                            if n in want:
                                if e.path not in _seen[n]: _seen[n].append(e.path)
                            elif n not in SKIP_DIRS and n[:1] not in '.$' and not e.is_junction() and e.is_dir(follow_symlinks=False): below.append(e.path)
                except OSError:
                    continue
            level = below
    return _seen



def valid_root(d):
    return (os.path.isfile(os.path.join(d, 'vise_core.dll')) and
            os.path.isfile(os.path.join(d, 'vise-bundle.json')) and
            os.path.isdir(os.path.join(d,'plugins')) and
            any(os.path.isfile(os.path.join(d, n)) for n in RUNNERS))


def mods_candidates(search=True):
    """Prefer the running game. With no game, find installed runners from config and disk."""
    running = list(running_candidates())
    if running:
        return running
    found = []
    def add(d):
        if not d: return
        d = os.path.abspath(d)
        if tequila_native(d): d = os.path.dirname(d)
        if valid_root(d) and not any(same(d, x[1]) for x in found):
            found.append(('installed',d))
    for cfg in (tequila_config(), vodka_config()):
        exe = cfg.get('larpExe')
        if isinstance(exe, str) and exe: add(os.path.dirname(exe))
        mods = cfg.get('modsDir')
        if isinstance(mods, str) and mods: add(os.path.dirname(mods))
    for d in vodka_dirs(): add(d)
    la = os.environ.get('LOCALAPPDATA')
    if la:
        for layer in ('Tequila', 'VODKA', 'larp'): add(os.path.join(la,layer))
    if search:
        paths = search_pc(seconds=3)
        for name in RUNNERS:
            for exe in paths.get(name, []):
                d = os.path.dirname(exe)
                if any(x.lower().startswith(('backup','vodka-backup','.vise-hot')) for x in os.path.normpath(d).split(os.sep)): continue
                add(d)
    return found
