"""Shared GTA VI player setup. Edit gta6mod/installer/launcher.py, then run sync.py."""
import ctypes
from contextlib import contextmanager
import stat
import tempfile
from ctypes import wintypes as win
import json
import os
from pathlib import Path
import re
import sys

IMAGES = {
    'Tequila Native PC': ('tequila.exe',),
    'LMB': ('larp.exe', 'larp-znver5.exe'),
    'VODKA': ('vodka.exe', 'vodka-znver5.exe'),
    'VODKA Continued': ('vodka-continued.exe', 'vodka-continued-znver5.exe'),
}
EXES = {name for variants in IMAGES.values() for name in variants}
SKIP = {'windows', 'appdata', 'node_modules', 'system volume information', 'plugins',
        'build', 'dist', 'programdata', 'dosdevices', 'winsxs', 'windowsapps'}


class Cancelled(ValueError):
    """No target was confirmed."""


def _processes():
    """Identify game executables by full path and creation time. Launcher UIs are separate."""
    if sys.platform != 'win32':
        return ()
    class Entry(ctypes.Structure):
        _fields_ = [('size', win.DWORD), ('usage', win.DWORD), ('pid', win.DWORD),
                    ('heap', ctypes.c_size_t), ('module', win.DWORD), ('threads', win.DWORD),
                    ('parent', win.DWORD), ('priority', win.LONG), ('flags', win.DWORD),
                    ('name', win.WCHAR * 260)]
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    def api(name, result, *args):
        fn = getattr(kernel, name)
        fn.restype, fn.argtypes = result, args
        return fn
    ptr = ctypes.POINTER
    open_pid = api('OpenProcess', win.HANDLE, win.DWORD, win.BOOL, win.DWORD)
    close = api('CloseHandle', win.BOOL, win.HANDLE)
    query = api('QueryFullProcessImageNameW', win.BOOL, win.HANDLE, win.DWORD, win.LPWSTR, ptr(win.DWORD))
    times = api('GetProcessTimes', win.BOOL, win.HANDLE, *([ptr(win.FILETIME)] * 4))
    first = api('Process32FirstW', win.BOOL, win.HANDLE, ptr(Entry))
    next_row = api('Process32NextW', win.BOOL, win.HANDLE, ptr(Entry))
    snap = api('CreateToolhelp32Snapshot', win.HANDLE, win.DWORD, win.DWORD)(2, 0)
    if snap == win.HANDLE(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    rows = []
    try:
        row = Entry(ctypes.sizeof(Entry))
        ok = first(snap, row)
        while ok:
            if row.name.lower() in EXES | {'tequila-native.exe', 'vodka-native.exe', 'game_scarlett_master.exe', 'gta6.exe'}:
                handle = open_pid(0x1000, False, row.pid)
                if not handle:
                    raise OSError(f'Cannot identify {row.name} (PID {row.pid}). Check permissions.')
                try:
                    buf = ctypes.create_unicode_buffer(32768)
                    stamp, out, cpu, user = (win.FILETIME() for _ in range(4))
                    if not query(handle, 0, buf, win.DWORD(len(buf))) or not times(handle, stamp, out, cpu, user):
                        raise OSError('Game process changed or access was denied. Scan again.')
                    rows.append((row.pid, Path(buf.value), stamp.dwHighDateTime << 32 | stamp.dwLowDateTime))
                finally:
                    close(handle)
            ok = next_row(snap, row)
        if ctypes.get_last_error() != 18:  # ERROR_NO_MORE_FILES
            raise ctypes.WinError(ctypes.get_last_error())
    finally:
        close(snap)
    return tuple(sorted(rows))


def _linked(p):
    return p.is_symlink() or (hasattr(p, 'is_junction') and p.is_junction())


def _config_dirs():
    folders = []
    app = os.getenv('APPDATA')
    if app:
        folders += [Path(app) / name for name in ('app.tequila.launcher', 'app.skuza.vodka',
                                                  'app.skuza.vodka-continued', 'app.larp.launcher')]
    try:
        import winreg
        for key in ('VODKA', 'VODKA Continued', 'Tequila', 'LarpMoreBetter'):
            try:
                with winreg.OpenKey(winreg.HKEY_CURRENT_USER, 'Software\\' + key) as h:
                    root = Path(winreg.QueryValueEx(h, 'InstallDir')[0])
                    if root.is_absolute():
                        yield root
                        folders.append(root)
            except (OSError, TypeError):
                continue
    except ImportError:
        pass
    for folder in folders:
        try:
            file = folder / 'launcher-config.json'
            if any(_linked(p) for p in (file, *file.parents)):
                continue
            config = json.loads(file.read_text('utf-8-sig'))['paths']
            for name in ('larpExe', 'modsDir', 'pluginsDir', 'launcherDir'):
                value = config.get(name)
                if isinstance(value, str) and Path(value).is_absolute():
                    path = Path(value)
                    if name != 'larpExe':
                        yield path
                    yield path.parent
        except (OSError, ValueError, KeyError, AttributeError, TypeError):
            continue


def _locations():
    for env in ('USERPROFILE', 'OneDrive'):
        if os.getenv(env):
            for child in ('Downloads', 'Games', 'Desktop', 'Documents'):
                yield Path(os.environ[env]) / child, 4
    for env in ('LOCALAPPDATA', 'ProgramFiles', 'ProgramFiles(x86)'):
        if os.getenv(env):
            yield Path(os.environ[env]), 2
    if sys.platform == 'win32':
        for drive in 'CDEFGHIJKLMNOPQRSTUVWXYZ':
            root = drive + ':\\'
            if ctypes.windll.kernel32.GetDriveTypeW(root) == 3:
                yield Path(root), 2
                yield Path(root) / 'Games', 4


def _search():
    visited = {}
    for base, depth in _locations():
        stack = [(base, depth)]
        while stack:
            folder, level = stack.pop()
            if visited.get(folder, -1) >= level:
                continue
            visited[folder] = level
            try:
                if _linked(folder):
                    continue
                with os.scandir(folder) as entries:
                    for entry in entries:
                        name = entry.name.lower()
                        if name == 'vise_core.dll':
                            yield folder
                        elif (level and name not in SKIP and name[:1] not in '.$' and
                              not re.search(r'backup|[.]bak$', name) and entry.is_dir(follow_symlinks=False)
                              and not (hasattr(entry, 'is_junction') and entry.is_junction())):
                            stack.append((Path(entry.path), level - 1))
            except OSError:
                continue


def _root(path):
    if path.name.lower() in ('native', 'bin') and any((path.parent / n).is_file() for n in EXES):
        return path.parent
    return path


def _describe(root, processes):
    if not root.is_absolute() or not all((root / n).is_file() for n in ('vise_core.dll', 'vise-bundle.json')):
        return None
    if _root(root) != root:
        return None
    for p in (root, *root.parents):
        game = (p / 'game_scarlett_master.exe').is_file()
        common, data = (p / 'common.rpf').is_file(), (p / 'data.rpf').is_file()
        if (_linked(p) or (p / 'audio.rpf').is_file() or (common and data)
                or (game and (p == root or common or data or (p / 'data/ttdb').is_dir()))):
            return None
    names = [label for label, exes in IMAGES.items() if any((root / n).is_file() for n in exes)]
    if not names or any(_linked(root / n) for n in ('plugins', 'vise_core.dll', 'vise-bundle.json', *EXES)):
        return None
    try:
        version = json.loads((root / 'vise-bundle.json').read_text('utf-8-sig')).get('version')
    except (OSError, ValueError, AttributeError):
        version = None
    label = ' / '.join(names)
    if isinstance(version, str) and re.fullmatch(r'[0-9.a-zA-Z+-]+', version):
        label += '   VISE ' + version
    states = set()
    for _, exe, _ in processes:
        if _root(exe.parent) != root:
            continue
        if exe.name.lower() in IMAGES['Tequila Native PC'] + ('tequila-native.exe',) and exe != root / 'native/tequila.exe':
            states.add('wrapper')
        elif exe.name.lower() in EXES:
            states.add('running')
    return label + ('   [running]' if 'running' in states else '   [starting]' if states else '')


def discover(search=True, *, processes=None, runner=None):
    """Union of live, configured, registered and portable installations, grouped by root."""
    if processes is None:
        processes = _processes()
    paths = [_root(exe.parent) for _, exe, _ in processes]
    paths.extend(_root(p) for p in _config_dirs())
    if runner:
        paths.append(Path(runner).absolute())
    if search:
        paths.extend(_search())
    found = []
    for path in dict.fromkeys(paths):
        label = _describe(path, processes)
        if label:
            found.append((label, str(path)))
    return sorted(found, key=lambda item: (item[0].casefold(), item[1].casefold()))


def _identity(path):
    st = path.stat()
    return st.st_dev, st.st_ino


def _read(prompt):
    try:
        return input(prompt).strip()
    except (KeyboardInterrupt, EOFError):
        raise Cancelled('Cancelled. No changes made.') from None


def _choose(count, plain):
    if plain or sys.platform != 'win32' or not (sys.stdin.isatty() and sys.stdout.isatty()):
        return _read('Choose a launcher [number / M / 0]: ').lower()
    import msvcrt
    options = [str(i + 1) for i in range(count)] + ['M', '0']
    value = ''
    print('Type a number or use Up / Down, then Enter. Esc cancels.')
    while True:
        print(f'\r  Choice: {value:<10}', end='', flush=True)
        key = msvcrt.getwch()
        if key in ('\r', '\x1b', '\x03'):
            print()
            return value.lower() if key == '\r' else ''
        if key in ('\x00', '\xe0'):
            key = msvcrt.getwch()
            if key in ('H', 'P'):
                index = options.index(value) if value in options else (-1 if key == 'P' else 0)
                value = options[(index + (1 if key == 'P' else -1)) % len(options)]
        elif key in 'Mm':
            value = 'M'
        elif key == '\b':
            value = value[:-1]
        elif key in '0123456789':
            value = value + key if value + key in options else key


def select_launcher(product, action, runner=None, *, plain=False):
    """There is no default selection or silent approval, including with a path hint."""
    operation = {'install': 'Install / update', 'uninstall': 'Uninstall'}[action.lower()]
    print(f'\n{product}  |  {operation}\nScanning for GTA VI launchers...', flush=True)
    before = _processes()
    choices = discover(processes=before, runner=runner)
    ids = []
    for i, (label, path) in enumerate(choices, 1):
        ids.append(_identity(Path(path)))
        print(f'  {i}. {label}\n     {path}')
    if not choices:
        print('No launcher found automatically. Choose the external folder containing vise_core.dll.')
    print('  M. Enter another folder\n  0. Cancel')
    answer = _choose(len(choices), plain)
    if answer == 'm':
        typed = _read('External launcher folder: ').strip('"')
        if not typed:
            raise Cancelled('Cancelled. No changes made.')
        root = Path(typed)
        if not root.is_absolute():
            raise Cancelled('Use a full path to the external launcher folder.')
        root = Path(os.path.abspath(root))
        label = _describe(root, before)
        if not label:
            raise Cancelled('Choose a valid external VISE root. Game folders and linked paths are not allowed.')
        identity = _identity(root)
    elif answer.isdecimal() and 1 <= int(answer) <= len(choices):
        index = int(answer) - 1
        label, folder = choices[index]
        root, identity = Path(folder), ids[index]
    else:
        raise Cancelled('Cancelled. No launcher selected.')
    print(f'\n  Action    {operation}\n  Mod       {product}\n  Launcher  {label}\n  Folder    {root}')
    if _read('Confirm [y/N]: ').casefold() not in ('y', 'yes'):
        raise Cancelled('Cancelled. No changes made.')
    now = _processes()
    if now != before or _describe(root, now) != label or _identity(root) != identity:
        raise Cancelled('Launcher or game session changed. Scan again.')
    if any(exe.name.lower() in ('game_scarlett_master.exe', 'gta6.exe') or
           (exe.name.lower() in ('vodka-native.exe', 'tequila-native.exe') and _root(exe.parent) == root)
           for _, exe, _ in now):
        raise Cancelled('The game process could not be matched to an external VISE launcher.')
    return str(root)


def _plain(path, directory=True):
    info = path.lstat()
    expected = stat.S_ISDIR(info.st_mode) if directory else stat.S_ISREG(info.st_mode) and info.st_nlink == 1
    if not expected or getattr(info, 'st_file_attributes', 0) & stat.FILE_ATTRIBUTE_REPARSE_POINT:
        raise OSError(f'Linked or unexpected path. Extract the mod to a fresh folder: {path}')


def _package(root):
    root = Path(os.path.abspath(root))
    for folder in (*reversed(root.parents), root):
        _plain(folder)
        game_exe = (folder / 'game_scarlett_master.exe').is_file()
        common, data = (folder / 'common.rpf').is_file(), (folder / 'data.rpf').is_file()
        if ((folder / 'vise_core.dll').is_file() or (folder / 'audio.rpf').is_file() or
                (common and data) or (game_exe and (folder == root or common or data or
                 (folder / 'data/ttdb').is_dir()))):
            raise OSError('Extract the mod outside the game and launcher folders.')
    for name in ('VISE_GAME_DIR', 'LARP_GAME_DIR'):
        game = os.getenv(name)
        if game and Path(game).is_absolute() and root.is_relative_to(Path(game).resolve()):
            raise OSError('Extract the mod outside the configured game folder.')
    return root


def local_directory(root, name):
    if name != 'Backups':
        raise ValueError('Unexpected package folder')
    path = _package(root) / name
    path.mkdir(exist_ok=True)
    _plain(path)
    return path


def _clean_work(root, work, identity):
    if work.parent != root or not work.name.startswith('Work-') or _package(root) != root:
        raise OSError('Unexpected work folder')
    _plain(work)
    if _identity(work) != identity:
        raise OSError('Work folder changed')
    def clean(folder):
        _plain(folder)
        for item in folder.iterdir():
            directory = stat.S_ISDIR(item.lstat().st_mode)
            _plain(item, directory)
            if directory:
                clean(item)
            else:
                item.unlink()
        folder.rmdir()
    clean(work)


@contextmanager
def local_workspace(package, mods):
    """After consent, confine scratch data and child processes to this extracted mod."""
    root = _package(package)
    if root.is_relative_to(Path(mods).resolve()):
        raise OSError('Extract the mod outside the launcher folder.')
    log = root / 'Install.log'
    if os.path.lexists(log):
        _plain(log, False)
    previous, cwd = tempfile.tempdir, Path.cwd()
    try:
        work = Path(tempfile.mkdtemp(prefix='Work-', dir=root))
    except OSError as exc:
        raise OSError(f'Extract the mod to a writable folder. Cannot create work files in {root}') from exc
    identity = _identity(work)
    env = dict.fromkeys(('TEMP', 'TMP', 'TMPDIR'), str(work))
    env['PSModuleAnalysisCachePath'] = str(work / 'ModuleAnalysisCache')
    env['PYTHONDONTWRITEBYTECODE'] = '1'
    saved = {key: os.getenv(key) for key in env}
    try:
        _plain(work)
        tempfile.tempdir = str(work)
        os.environ.update(env)
        os.chdir(work)
        yield work
    finally:
        os.chdir(cwd)
        tempfile.tempdir = previous
        for key, value in saved.items():
            if value is None:
                os.environ.pop(key, None)
            else:
                os.environ[key] = value
        try:
            _clean_work(root, work, identity)
        except OSError as exc:
            print(f'Could not finish local cleanup. Check {work}: {exc}', file=sys.stderr)
