# Adapted for Enhanced Trucks from SirReborn/leonida-outfitters @ 597b7e9f407794fe20122b2c9b797ff09f474658
# Copyright (c) 2026 SirReborn. See THIRD_PARTY.md.
import datetime, os, subprocess, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE); sys.dont_write_bytecode = True
import setup as S
import launcher
import look
from look import say, yes

stages = []

class Refused(S.Fail):
    """The player answered no."""


def stage(name, title):
    look.page(name, None if name == 'Choose' else title[0].upper() + title[1:])
    if not look.styled: say(f'\n--- Stage {stages.index(name) + 1} of {len(stages)}: {title} ---')


def window(title, ps):
    """What the player chose in a Windows window, '' when they closed it. No window could open (always so on Linux): what they type."""
    if S.wine():
        say(f'{title}: type or paste the full path, then press Enter. A Linux path is fine.')
        return S.typed_path(input('Path: '))
    ps = ('Add-Type -AssemblyName System.Windows.Forms; [Console]::OutputEncoding=[Text.Encoding]::UTF8; '
          '$o=New-Object Windows.Forms.Form -Property @{TopMost=$true}; ' + ps)
    try:
        r = subprocess.run([os.path.join(os.environ['SystemRoot'], 'System32', 'WindowsPowerShell', 'v1.0', 'powershell.exe'), '-NoProfile', '-STA', '-Command', ps], env=dict(os.environ, USERPROFILE=os.getcwd()), capture_output=True, text=True, encoding='utf-8', errors='replace')
        for l in r.stdout.splitlines():                           # only this line proves that the window was there
            if l.startswith('CHOSEN:'): return l[7:].strip()
    except OSError:
        pass
    return S.typed_path(input(f'{title}\nPaste the full path here: '))


def pick(title):
    """A folder; when a file was typed, the folder it is in."""
    d = window(title, "$d=New-Object Windows.Forms.FolderBrowserDialog; "
               f"$d.Description='{title}'; $r=$d.ShowDialog($o); if($r -eq 'OK'){{'CHOSEN:'+$d.SelectedPath}}elseif($r){{'CHOSEN:'}}")
    return os.path.dirname(d) if os.path.isfile(d) else d


def choose(what, found, title, good, wrong, pick=None):
    """One folder out of `found` (where, path), or one the player picks. good(path) decides if it can be used."""
    pick = pick or globals()['pick']
    uniq = []
    for w, d in found:
        d = os.path.abspath(d)
        if good(d) and not any(S.same(d, x[1]) for x in uniq): uniq.append((w, d))
    if len(uniq) == 1:
        say(f'{what}:\n  {uniq[0][1]}')
        return uniq[0][1]
    elif uniq:
        i = look.ask(f'More than one {what.lower()} was found:', [(d, []) for _, d in uniq] + [('Another folder', [])])
        if i < len(uniq): return uniq[i][1]
    else:
        say(f'{what}: not found by itself.')
    if not S.wine(): say(f'In the window that opens: {title[0].lower() + title[1:]}.')
    while True:
        d = pick(title)
        if not d: raise S.Fail('no folder was chosen')
        d = os.path.abspath(d)
        if good(d): return d
        say(f'  {d}\n  {wrong}')
        if not yes('Choose another folder?'): raise S.Fail('no usable folder was chosen')


def done(t):
    look.page(done=True)
    if look.styled: say('DONE', 'good'); say(t)
    else: say(f'\nDONE. {t}')


def game_folder(mods):
    g = S.find_game(mods)
    found = [g] if g else [('installed', os.path.dirname(p)) for p in S.search_pc().get(S.EXE, [])]
    return choose('Game folder', found, 'Choose your GTA VI game folder',
                  S.is_game, f'This folder must contain {S.EXE} and audio.rpf.')


def run(kind):
    removing = kind == 'uninstall'
    action = 'Remove' if removing else 'Install'
    stages[:] = ['Folders', action]
    look.steps(*stages)
    stage('Folders', 'your folders')
    mods = launcher.select_launcher('Enhanced Trucks', kind, plain=not look.styled)
    with launcher.local_workspace(ROOT, mods) as work:
        apply(kind, removing, action, mods, work)


def apply(kind, removing, action, mods, work):
    open_log(kind)
    if not S.valid_root(mods):
        raise S.Fail('Choose an external VISE launcher folder with a plugins directory.')
    legacy = any(os.path.isfile(os.path.join(mods, 'plugins', name))
                 for name in ('MuleRamp.asi', 'MuleRamp.tequila4.asi.bak'))
    game = None if removing or legacy else game_folder(mods)
    S.setup_subst(game=game, mods=mods, package=ROOT)
    stage(action, 'Enhanced Trucks')
    say('Launcher: ' + os.path.basename(mods))
    say(('Remove' if removing else 'Install') + ' Enhanced Trucks through VISE.')
    args = [os.path.join(os.environ['SystemRoot'], 'System32', 'WindowsPowerShell', 'v1.0', 'powershell.exe'), '-NoProfile', '-NonInteractive', '-ExecutionPolicy', 'Bypass', '-File',
            os.path.join(ROOT, 'installer', 'Install.ps1'), '-Runner', mods, '-Workspace', str(work)]
    if game: args += ['-Game', game]
    if removing: args.append('-Uninstall')
    with look.no_stop(), look.Bar([1, 3]) as bar:
        bar.step(1, 'Checking files and launcher')
        proc = subprocess.Popen(args, env=dict(os.environ, USERPROFILE=str(work)),
                                stdout=subprocess.PIPE, stderr=subprocess.STDOUT,
                                text=True, encoding='utf-8', errors='replace')
        lines = []
        S.log.echo = lambda t: None
        for line in proc.stdout:
            S.log(line.rstrip())
            if line.startswith('[VISE]'): bar.step(2, line[6:].strip())
            if line.strip(): lines.append(line.strip())
        code = proc.wait()
        S.log.echo = say
        if code:
            errors = [x for x in lines if not x.startswith(('[VISE]', 'WARNING:'))]
            message = ' '.join(errors).partition(' + CategoryInfo')[0]
            raise S.Fail(message or 'Setup could not finish. Check Install.log in this folder.')
    done(('Removed from ' if removing else 'Installed for ') + os.path.basename(mods) + '.')


def install(): run('install')
def uninstall(): run('uninstall')


def not_done(kind, word, tone, why, advice=''):
    """The end of a run that stopped: why, and what that means for the player's files."""
    if look.styled:
        look.closing(word, tone)
        if why: say(why[0].upper() + why[1:])
    else: say('\n' + ('STOPPED' if word != 'Error' else 'STOPPED by an error') + (f': {why}' if why else '.'))
    if advice: say(advice)


def open_log(kind):
    logpath = os.path.join(ROOT, "Install.log")
    S.log.open(logpath, append=True)
    S.log.echo = lambda t: None
    S.log(f"---- {kind} {datetime.datetime.now():%Y-%m-%d %H:%M}")
    S.log.echo = say


def main():
    kind = sys.argv[1]
    look.start(plain='--plain' in sys.argv[2:] or S.wine())
    if not look.styled: say('Enhanced Trucks\n==================')
    S.setup_subst()
    logpath = os.path.join(ROOT, 'Install.log')
    if os.path.realpath(logpath) != logpath or (os.path.exists(logpath) and os.stat(logpath).st_nlink != 1):
        say('Extract the ZIP into a new folder.')
        return 1
    from pathlib import Path
    if any((folder / 'vise_core.dll').exists() or (folder / 'audio.rpf').exists() or
           ((folder / S.EXE).exists() and (folder == Path(ROOT) or
            any((folder / name).exists() for name in ('common.rpf', 'data.rpf'))))
           for folder in Path(logpath).parents):
        say('Extract the ZIP outside the game and launcher folders.')
        return 1
    try:
        {'install': install, 'uninstall': uninstall}[kind]()
        return 0
    except (launcher.Cancelled, OSError) as e:
        S.log.echo = lambda t: None
        S.log(f'STOPPED: {e}')
        not_done(kind, 'Stopped.', 'title', str(e))
    except S.Fail as e:
        S.log.echo = lambda t: None
        S.log(f'STOPPED: {e}')
        not_done(kind, 'Stopped.' if isinstance(e, Refused) else 'Failed.', 'title' if isinstance(e, Refused) else 'warn', f'{e}.', e.advice)
    except (KeyboardInterrupt, EOFError):
        S.log.echo = lambda t: None
        S.log('STOPPED: window closed or Ctrl+C')
        not_done(kind, 'Stopped.', 'title', '')
    except Exception as e:
        import traceback
        S.log.echo = lambda t: None
        S.log(traceback.format_exc())
        not_done(kind, 'Error', 'warn', f'{type(e).__name__}: {e}')
    finally: look.end()
    if S.log.f: say('More detail is in Install.log, in this folder.')
    return 1


if __name__ == '__main__':
    sys.exit(main())
