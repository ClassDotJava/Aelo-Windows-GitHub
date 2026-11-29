#!/usr/bin/env python3
"""Reproducible Windows build of the Aelo native inventory alpha.
Downloads the pinned official viewer, then applies the included Aelo source.
Does not modify an installed Second Life/Firestorm viewer or store credentials.
"""
from __future__ import annotations
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import venv
import contextlib
import datetime

ROOT = Path(__file__).resolve().parent
MANIFEST = json.loads((ROOT / 'source-lock.json').read_text(encoding='utf-8'))
_BUILD_LOG = None


@contextlib.contextmanager
def exclusive_build_folder(root, lock_name='.aelo-build.lock'):
    """Hold an OS lease, including across crashes, without trusting stale files."""
    root = Path(root)
    root.mkdir(parents=True, exist_ok=True)
    descriptor = os.open(root / lock_name, os.O_RDWR | os.O_CREAT, 0o600)
    locked = False
    try:
        # Python descriptors are non-inheritable: compiler children must not keep
        # the lease after the launcher exits. Never unlink this shared lock file.
        if os.name == 'nt':
            import msvcrt
            acquire = lambda: msvcrt.locking(descriptor, msvcrt.LK_NBLCK, 1)
            release = lambda: msvcrt.locking(descriptor, msvcrt.LK_UNLCK, 1)
        else:
            import fcntl
            acquire = lambda: fcntl.flock(descriptor, fcntl.LOCK_EX | fcntl.LOCK_NB)
            release = lambda: fcntl.flock(descriptor, fcntl.LOCK_UN)
        try:
            acquire()
        except OSError as exc:
            raise RuntimeError(f'Another Aelo build is already using {root}. '
                               'Let that build finish before starting another.') from exc
        locked = True
        os.write(descriptor, (str(os.getpid()) + '\n').encode('ascii'))
        os.ftruncate(descriptor, os.lseek(descriptor, 0, os.SEEK_CUR))
        yield
    finally:
        try:
            if locked:
                os.lseek(descriptor, 0, os.SEEK_SET)
                release()
        finally:
            os.close(descriptor)


def windows_file_users(paths):
    """Ask Restart Manager for owners; do not stop or restart any processes."""
    if os.name != 'nt' or not paths:
        return []
    import ctypes
    from ctypes import wintypes

    class UniqueProcess(ctypes.Structure):
        _fields_ = [('pid', wintypes.DWORD), ('started', wintypes.FILETIME)]

    class ProcessInfo(ctypes.Structure):
        _fields_ = [('process', UniqueProcess), ('app', wintypes.WCHAR * 256),
                    ('service', wintypes.WCHAR * 64), ('kind', ctypes.c_int),
                    ('status', wintypes.ULONG), ('session', wintypes.DWORD),
                    ('restartable', wintypes.BOOL)]

    rm = ctypes.WinDLL('rstrtmgr', use_last_error=True)
    rm.RmStartSession.argtypes = [ctypes.POINTER(wintypes.DWORD), wintypes.DWORD, wintypes.LPWSTR]
    rm.RmRegisterResources.argtypes = [wintypes.DWORD, wintypes.UINT,
        ctypes.POINTER(wintypes.LPCWSTR), wintypes.UINT, ctypes.POINTER(UniqueProcess),
        wintypes.UINT, ctypes.POINTER(wintypes.LPCWSTR)]
    rm.RmGetList.argtypes = [wintypes.DWORD, ctypes.POINTER(wintypes.UINT),
        ctypes.POINTER(wintypes.UINT), ctypes.POINTER(ProcessInfo), ctypes.POINTER(wintypes.DWORD)]
    rm.RmEndSession.argtypes = [wintypes.DWORD]
    for name in ('RmStartSession', 'RmRegisterResources', 'RmGetList', 'RmEndSession'):
        getattr(rm, name).restype = wintypes.DWORD
    kernel = ctypes.WinDLL('kernel32', use_last_error=True)
    kernel.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    kernel.OpenProcess.restype = wintypes.HANDLE
    kernel.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD,
        wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
    kernel.QueryFullProcessImageNameW.restype = wintypes.BOOL
    kernel.CloseHandle.argtypes = [wintypes.HANDLE]
    kernel.CloseHandle.restype = wintypes.BOOL

    def checked(code):
        if code:
            raise OSError(code, 'Unable to check compiler PDB ownership: ' + ctypes.FormatError(code))

    session = wintypes.DWORD()
    checked(rm.RmStartSession(ctypes.byref(session), 0, ctypes.create_unicode_buffer(33)))
    try:
        resources = (wintypes.LPCWSTR * len(paths))(*(str(Path(p).resolve()) for p in paths))
        checked(rm.RmRegisterResources(session, len(paths), resources, 0, None, 0, None))
        capacity = 0
        for _ in range(5):
            needed, count, reason = wintypes.UINT(), wintypes.UINT(capacity), wintypes.DWORD()
            entries = (ProcessInfo * capacity)() if capacity else None
            code = rm.RmGetList(session, ctypes.byref(needed), ctypes.byref(count), entries, ctypes.byref(reason))
            if code == 234:  # ERROR_MORE_DATA: the process list may grow while querying.
                capacity = max(needed.value, capacity + 1)
                continue
            checked(code)
            users = []
            for entry in list(entries or [])[:count.value]:
                executable = ''
                handle = kernel.OpenProcess(0x1000, False, entry.process.pid)
                if handle:
                    try:
                        name, size = ctypes.create_unicode_buffer(32768), wintypes.DWORD(32768)
                        if kernel.QueryFullProcessImageNameW(handle, 0, name, ctypes.byref(size)):
                            executable = name.value
                    finally:
                        kernel.CloseHandle(handle)
                users.append({'pid': entry.process.pid, 'app': entry.app, 'executable': executable})
            return users
        raise RuntimeError('Compiler PDB owners kept changing. Wait for the other build to finish and retry.')
    finally:
        rm.RmEndSession(session)


def check_compiler_pdb_available(source):
    """Catch orphan CL children before patching source or spending time building."""
    folder = source / 'build-vc170-64/newview/secondlife-bin.dir/Release'
    paths = sorted(folder.glob('vc*.pdb'))
    for user in windows_file_users(paths):
        executable = user['executable'].replace('\\', '/').rsplit('/', 1)[-1].casefold()
        compiler = executable == 'cl.exe' or (not executable and
            'compiler' in user['app'].casefold() and 'c++' in user['app'].casefold())
        # An idle MSPDBSRV is legitimate; /FS uses it to serialize PDB writes.
        if compiler:
            raise RuntimeError(f'A C++ compiler (PID {user["pid"]}) still owns the viewer PDB in {folder}. '
                               'Finish or close that build before retrying. Keep the build cache; '
                               'no compiler processes have been stopped automatically.')


class _BuildTee:
    def __init__(self, console, log): self.console,self.log=console,log
    def write(self, value):
        self.log.write(value)
        try: self.console.write(value)
        except UnicodeEncodeError: self.console.write(value.encode(self.console.encoding or 'utf-8',errors='replace').decode(self.console.encoding or 'utf-8'))
        return len(value)
    def flush(self): self.console.flush();self.log.flush()
    def __getattr__(self,name): return getattr(self.console,name)

@contextlib.contextmanager
def build_log(root=ROOT):
    """Keep full child/compiler output, including errors before a terminal closes."""
    global _BUILD_LOG
    root=Path(root);path=root/'aelo-latest-build.log'
    if path.is_file():
        history=root/'build-logs';history.mkdir(exist_ok=True)
        stamp=datetime.datetime.now().strftime('%Y%m%d-%H%M%S-%f')
        shutil.copy2(path,history/('aelo-build-'+stamp+'.log'))
    stdout,stderr=sys.stdout,sys.stderr
    with path.open('w',encoding='utf-8',buffering=1) as stream:
        _BUILD_LOG=stream;sys.stdout=_BuildTee(stdout,stream);sys.stderr=_BuildTee(stderr,stream)
        try:
            print('Full build log: '+str(path),flush=True)
            yield path
        finally:
            sys.stdout.flush();sys.stderr.flush();sys.stdout,sys.stderr=stdout,stderr;_BUILD_LOG=None

def ui_build_fingerprint(source):
    """Track shared UI layouts, including LLButton::Params and LLInitParam.

    A source patch alone cannot prove that every linked object was compiled
    against the same structure definitions. Missing stamps trigger one clean
    build for existing installations; subsequent unchanged builds stay incremental.
    """
    paths = sorted((source / 'indra/llui').glob('*.h'))
    paths.append(source / 'indra/llcommon/llinitparam.h')
    # Audio virtual methods and session/AO state also change shared class layouts.
    for name in ('indra/llaudio/llaudioengine.h', 'indra/llaudio/llaudioengine_openal.h', 'indra/newview/llvoicewebrtc.h', 'indra/newview/llaurexaao.h'):
        path = source / name
        if path.is_file(): paths.append(path)
    # Camera state is shared across viewer objects; do not mix old layouts.
    for name in ('llagentcamera.h', 'llfloatercamera.h', 'llaurexaworkspace.h', 'pipeline.h', 'llaurexacameramotion.h', 'llaurexapose.h', 'llaurexalivepreview.h', 'llaurexatools.h', 'llfloateraurexa.h', 'llaurexashop.h', 'llaelophotostudio.h', 'llfloatermodelpreview.h', 'llaelobulkmesh.h'):
        path = source / 'indra/newview' / name
        if path.is_file(): paths.append(path)
    if not paths or not (source / 'indra/llui/llbutton.h').is_file():
        raise RuntimeError('UI headers are missing; refusing to reuse compiled viewer files.')
    checksum = hashlib.sha256(b'aurexa-ui-build-layout-v1\0')
    for path in paths:
        checksum.update(path.relative_to(source).as_posix().encode('utf-8') + b'\0')
        checksum.update(path.read_bytes().replace(b'\r\n', b'\n') + b'\0')
    return checksum.hexdigest()

def needs_ui_rebuild(stamp, fingerprint, force=False, incremental=False):
    if force:
        return True
    try:
        saved = json.loads(stamp.read_text(encoding='utf-8'))
        if not isinstance(saved, dict) or not isinstance(saved.get('fingerprint'), str) or not saved['fingerprint']:
            return True
        # A compile failure does not invalidate correctly compiled objects. Only
        # resume attempts that reached compilation after any required clean.
        reusable = saved.get('complete') is True or saved.get('stage') == 'compiling'
        return not reusable or (saved['fingerprint'] != fingerprint and not incremental)
    except (OSError, ValueError):
        return True

def build_with_ui_guard(source, environment, cmake, autobuild, force=False, incremental=False):
    build = source / 'build-vc170-64'
    stamp = build / 'aurexa-ui-build.json'
    fingerprint = ui_build_fingerprint(source)
    clean = needs_ui_rebuild(stamp, fingerprint, force, incremental)
    # A failed or interrupted rebuild must never produce a trusted layout stamp.
    # Mark every attempt incomplete before invoking the build tools.
    stamp.write_text(json.dumps({'complete': False, 'fingerprint': fingerprint, 'stage': 'cleaning' if clean else 'compiling'}) + '\n', encoding='utf-8')
    if clean:
        print('\nREPAIR BUILD: recompiling all viewer targets with consistent UI headers.', flush=True)
        print('Keeping source, downloaded dependencies and Python setup. This build will take longer.', flush=True)
        run([cmake, '--build', build, '--config', 'Release', '--target', 'clean'], source, environment)
    else:
        print('\nUsing incremental compilation; MSBuild will rebuild changed files and their dependents.', flush=True)
    stamp.write_text(json.dumps({'complete': False, 'fingerprint': fingerprint, 'stage': 'compiling'}) + '\n', encoding='utf-8')
    run([autobuild, 'build', '--no-configure', '-A', '64', '-c', 'ReleaseOS'], source, environment)
    exe = build / 'newview/Release/secondlife-bin.exe'
    if not exe.is_file():
        raise RuntimeError(f'The build returned success but the expected executable was not found: {exe}')
    stamp.write_text(json.dumps({'complete': True, 'fingerprint': fingerprint}, indent=2) + '\n', encoding='utf-8')
    return exe

def find_git_bash(environment):
    """Find a working Git/MSYS Bash without changing the user's Windows PATH."""
    roots = []
    git = shutil.which('git', path=environment.get('PATH', ''))
    if git:
        # Covers Git/cmd/git.exe, Git/bin/git.exe and portable Git layouts.
        roots.extend(list(Path(git).resolve().parents)[:3])
    for key in ('ProgramFiles', 'ProgramFiles(x86)', 'ProgramW6432'):
        if environment.get(key):
            roots.append(Path(environment[key]) / 'Git')
    if environment.get('LOCALAPPDATA'):
        roots.append(Path(environment['LOCALAPPDATA']) / 'Programs/Git')
    if os.name == 'nt':
        import winreg
        for hive in (winreg.HKEY_CURRENT_USER, winreg.HKEY_LOCAL_MACHINE):
            for view in (0, winreg.KEY_WOW64_64KEY, winreg.KEY_WOW64_32KEY):
                try:
                    with winreg.OpenKey(hive, r'Software\GitForWindows', 0,
                                        winreg.KEY_READ | view) as key:
                        value, _ = winreg.QueryValueEx(key, 'InstallPath')
                        roots.append(Path(value))
                except OSError:
                    pass
    candidates = [root / sub for root in roots for sub in ('bin/bash.exe', 'usr/bin/bash.exe')]
    existing = shutil.which('bash', path=environment.get('PATH', ''))
    if existing:
        candidates.append(Path(existing))
    seen = set()
    for candidate in candidates:
        candidate = candidate.resolve()
        key = str(candidate).casefold()
        if key in seen or not candidate.is_file():
            continue
        seen.add(key)
        try:
            # A Windows/WSL bash.exe is not the shell required by autobuild.
            probe = subprocess.run(
                [str(candidate), '--noprofile', '--norc', '-c',
                 'case "$OSTYPE" in msys*|cygwin*) exit 0;; *) exit 1;; esac'],
                env=environment, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                timeout=10, check=False)
        except (OSError, subprocess.TimeoutExpired):
            continue
        if probe.returncode == 0:
            return candidate
    raise RuntimeError('Git Bash could not be found. Install the full Git for Windows package '
                       'from https://git-scm.com/download/win, then rerun BUILD_AUREXA.cmd. '
                       'No manual PATH change is required.')

def add_git_bash_to_environment(environment, bash):
    """Return a build-only environment; leave global/user settings untouched."""
    result = dict(environment)
    result['PATH'] = str(bash.parent) + os.pathsep + result.get('PATH', '')
    return result

def python_cmake_flags(python):
    # Set both names: viewer_manifest uses the legacy cached variable, while
    # FindPython3 can otherwise select a different Python from the registry.
    # Preserve the virtual-environment path even if its executable is a symlink.
    executable = python.absolute().as_posix()
    return [f'-DPython3_EXECUTABLE:FILEPATH={executable}',
            f'-DPYTHON_EXECUTABLE:FILEPATH={executable}']

def run(args, cwd=None, env=None, capture=False):
    if _BUILD_LOG is not None and not capture:
        with subprocess.Popen([str(x) for x in args],cwd=cwd,env=env,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                              text=True,encoding='utf-8',errors='replace',bufsize=1) as process:
            for line in process.stdout: print(line,end='',flush=True)
            code=process.wait()
        result=subprocess.CompletedProcess(args,code)
    else:
        result = subprocess.run([str(x) for x in args], cwd=cwd, env=env,
                            text=True, stdout=subprocess.PIPE if capture else None,
                            stderr=subprocess.PIPE if capture else None)
    if result.returncode:
        if capture:
            print(result.stdout or '', file=sys.stderr)
            print(result.stderr or '', file=sys.stderr)
        raise RuntimeError(f'Command failed ({result.returncode}): {args[0]}')
    return result.stdout.strip() if capture else ''

def checkout(url, revision, folder):
    if folder.exists():
        if not (folder / '.git').is_dir():
            raise RuntimeError(f'{folder} already exists and is not a Git checkout. Choose another --work-dir.')
        remote = run(['git', 'remote', 'get-url', 'origin'], folder, capture=True)
        if remote != url:
            raise RuntimeError(f'{folder} has a different origin. It has not been changed.')
        head = run(['git', 'rev-parse', 'HEAD'], folder, capture=True)
        if head != revision:
            raise RuntimeError(f'{folder} is on another revision. It has not been changed. Choose a new --work-dir.')
        return
    folder.mkdir(parents=True)
    run(['git', 'init', str(folder)])
    run(['git', 'remote', 'add', 'origin', url], folder)
    run(['git', 'fetch', '--depth', '1', 'origin', revision], folder)
    run(['git', 'checkout', '--detach', 'FETCH_HEAD'], folder)
    if run(['git', 'rev-parse', 'HEAD'], folder, capture=True) != revision:
        raise RuntimeError('Source revision did not match source-lock.json.')


def default_work_dir(name):
    work = ROOT / name
    release = MANIFEST.get('viewer_release')
    if not release or not (work / 'viewer' / '.git').is_dir():
        return work
    head = run(['git', 'rev-parse', 'HEAD'], work / 'viewer', capture=True)
    if head == MANIFEST['viewer_commit']:
        return work
    return work.with_name(f'{work.name}-{release}')


def _recover_067_case_collisions(source):
    """Recover only the exact shipped 0.67/0.67.1 filename collision states."""
    spec = MANIFEST['legacy_067_case_recovery']
    renames = spec['renames']
    aliases = {old: old.replace('/Card_0.png', '/card_0.png') for old in renames}
    def digest(path):
        if path.is_symlink() or not path.is_file():
            return None
        data = path.read_bytes()
        if b'\0' not in data:
            data = data.replace(b'\r\n', b'\n')
        return hashlib.sha256(data).hexdigest()
    for baseline in spec['snapshots']:
        allowed = {}
        for old, lower in aliases.items():
            allowed[old] = allowed[lower] = {baseline[old], baseline[lower]}
        def accepts(name, expected):
            path = source / name
            if name in allowed:
                other = aliases.get(name)
                if other is None:
                    other = next(old for old, lower in aliases.items() if lower == name)
                if not path.exists() and not path.is_symlink():
                    path = source / other
                return digest(path) in allowed[name]
            return digest(path) == expected
        if not all(name.endswith('/aurexa_audio/soft-pop.wav') or accepts(name, expected)
                   for name, expected in baseline.items()):
            continue
        # Validate every replacement and destination before writing any file.
        target = MANIFEST['prepared_0671_sha256']
        names = [spec['texture_xml']]
        for old, new in renames.items():
            names.extend([new, aliases[old]])
            dest = source / new
            if dest.is_symlink() or (dest.exists() and digest(dest) != target[new]):
                raise RuntimeError('Conflicting repaired theme texture: ' + str(dest) + '. Keep build-work.')
        for name in names:
            if digest(ROOT / 'repair-assets' / '0.67' / name) != target[name]:
                raise RuntimeError('Theme repair payload checksum mismatch: ' + name + '. Re-extract the repair ZIP.')
        # Remove ambiguous names before restoring separate panel and decoration assets.
        for old, lower in aliases.items():
            for name in (old, lower):
                path = source / name
                if path.exists():
                    path.unlink()
        for name in names:
            dest = source / name
            dest.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT / 'repair-assets' / '0.67' / name, dest)
        print('Recovered 0.67 theme filename collisions; continuing the existing build.', flush=True)
        return

def apply_viewer_patch(source):
    from aelo_theme_update import apply
    apply(source, ROOT, MANIFEST, _apply_viewer_patch_083)

def _apply_viewer_patch_083(source):
    patch = ROOT / 'upgrade-from-alpha-0.82.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0830_patch_sha256']:
        raise RuntimeError('Aelo 0.83 update checksum mismatch. Re-extract the update.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0830_sha256']):
        print('Aelo 0.83 Acoustics, AO and Lighting source already prepared.', flush=True)
        return
    # Check newly tracked upstream files before modifying any existing checkout.
    if not matches(MANIFEST['upstream_0830_sha256']):
        raise RuntimeError('Aelo 0.83 audio/lighting source differs from the pinned viewer. Keep build-work; no files were reset.')
    if not matches(MANIFEST['prepared_0820_sha256']):
        _apply_viewer_patch_082(source)
    if not matches(MANIFEST['prepared_0820_sha256']):
        raise RuntimeError('Aelo 0.83 requires supported 0.82 source. Keep build-work.')
    run(['git', 'apply', '--ignore-space-change', '--check', str(patch)], source)
    run(['git', 'apply', '--ignore-space-change', str(patch)], source)
    if not matches(MANIFEST['prepared_0830_sha256']):
        raise RuntimeError('Aelo 0.83 source verification failed. Keep build-work.')
    print('Aelo 0.83 Acoustics, AO and Lighting source prepared.', flush=True)

def _apply_viewer_patch_082(source):
    patch = ROOT / 'upgrade-from-alpha-0.81.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0820_patch_sha256']:
        raise RuntimeError('Aelo 0.82 update checksum mismatch. Re-extract the update.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0820_sha256']):
        print('Aelo 0.82 Text Effects and Flycam source already prepared.', flush=True)
        return
    original = MANIFEST['prepared_0810_sha256']
    repaired = dict(original)
    repaired['indra/newview/llvoavatar.cpp'] = MANIFEST['upgrade_0820_avatar_fixed_sha256']
    # The earlier compile-fix package also removed the following blank line.
    # Accept only that exact, reconstructed source hash; other edits still stop.
    repaired_compact = dict(original)
    repaired_compact['indra/newview/llvoavatar.cpp'] = '0e13d1c6b9e9e604db18b6696ad80a66b395783d26834a2537433081aaba7dea'
    def supported_081():
        return matches(original) or matches(repaired) or matches(repaired_compact)
    if not supported_081():
        _apply_viewer_patch_081(source)
    if not supported_081():
        raise RuntimeError('Source differs from supported 0.81. Keep build-work; no custom edits were reset.')
    avatar = source / 'indra/newview/llvoavatar.cpp'
    avatar_bytes = avatar.read_bytes()
    normalized = avatar_bytes.replace(b'\r\n', b'\n')
    if hashlib.sha256(normalized).hexdigest() == repaired_compact['indra/newview/llvoavatar.cpp']:
        anchor = b'        static LLUICachedControl<bool> show_rez_status("NameTagDebugAVRezState", false);\n        if (show_rez_status)'
        if normalized.count(anchor) != 1:
            raise RuntimeError('Avatar compile-fix layout is unrecognized. Keep build-work.')
        normalized = normalized.replace(anchor, anchor.replace(b';\n', b';\n\n'), 1)
        if hashlib.sha256(normalized).hexdigest() != MANIFEST['upgrade_0820_avatar_fixed_sha256']:
            raise RuntimeError('Avatar whitespace normalization failed. Keep build-work.')
    if hashlib.sha256(normalized).hexdigest() != MANIFEST['upgrade_0820_avatar_fixed_sha256']:
        bad = b'        if (!aelo_music.empty()) addNameTagLine(aelo_music,name_tag_color,LLFontGL::NORMAL,LLFontGL::getFontSansSerifSmall());\n'
        if normalized.count(bad) != 2:
            raise RuntimeError('Unrecognized avatar source. Keep build-work.')
        index = normalized.rfind(bad)
        normalized = normalized[:index] + normalized[index + len(bad):]
        if hashlib.sha256(normalized).hexdigest() != MANIFEST['upgrade_0820_avatar_fixed_sha256']:
            raise RuntimeError('Avatar compile-fix verification failed. Keep build-work.')
    run(['git', 'apply', '--ignore-space-change', '--check', str(patch)], source)
    run(['git', 'apply', '--ignore-space-change', str(patch)], source)
    avatar.write_bytes(normalized.replace(b'\n', b'\r\n') if b'\r\n' in avatar_bytes else normalized)
    if not matches(MANIFEST['prepared_0820_sha256']):
        raise RuntimeError('Aelo 0.82 source verification failed. Keep build-work.')
    print('Aelo 0.82 Text Effects and Flycam source prepared.', flush=True)

def _apply_viewer_patch_081(source):
    patch = ROOT / 'upgrade-from-alpha-0.80.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0810_patch_sha256']:
        raise RuntimeError('Photo Studio and Identity update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0810_sha256']):
        print('Aelo 0.81 Photo Studio and Identity source already prepared.', flush=True)
        return
    _apply_viewer_patch_080(source)
    if not matches(MANIFEST['prepared_080_sha256']):
        raise RuntimeError('Source differs from supported 0.80. Keep build-work; Photo Studio and Identity update not applied.')
    if not matches(MANIFEST['upgrade_0810_upstream_sha256']):
        raise RuntimeError('Joystick source differs from the pinned upstream. Keep build-work; no joystick edits were overwritten.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0810_sha256']):
        raise RuntimeError('Photo Studio and Identity source verification failed. Keep build-work.')
    print('Aelo 0.81 Photo Studio and Identity source prepared.', flush=True)

def _apply_viewer_patch_080(source):
    patch = ROOT / 'upgrade-from-alpha-0.79.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_080_patch_sha256']:
        raise RuntimeError('Theme Repair, Flycam and Roles update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_080_sha256']):
        print('Aelo 0.80 Theme Repair, Flycam and Roles source already prepared.', flush=True)
        return
    _apply_viewer_patch_079(source)
    if not matches(MANIFEST['prepared_079_sha256']):
        raise RuntimeError('Source differs from supported 0.79. Keep build-work; Theme Repair, Flycam and Roles update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_080_sha256']):
        raise RuntimeError('Theme Repair, Flycam and Roles source verification failed. Keep build-work.')
    print('Aelo 0.80 Theme Repair, Flycam and Roles source prepared.', flush=True)

def _apply_viewer_patch_079(source):
    patch = ROOT / 'upgrade-from-alpha-0.78.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_079_patch_sha256']:
        raise RuntimeError('Aelo Radiating Text update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_079_sha256']):
        print('Aelo 0.79 Radiating Text source already prepared.', flush=True)
        return
    _apply_viewer_patch_078(source)
    if not matches(MANIFEST['prepared_078_sha256']):
        raise RuntimeError('Source differs from supported 0.78. Keep build-work; Aelo Radiating Text update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_079_sha256']):
        raise RuntimeError('Aelo Radiating Text source verification failed. Keep build-work.')
    print('Aelo 0.79 Radiating Text source prepared.', flush=True)

def _apply_viewer_patch_078(source):
    patch = ROOT / 'upgrade-from-alpha-0.77.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_078_patch_sha256']:
        raise RuntimeError('Shop Deletion and Atlas Borders update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_078_sha256']):
        print('Aelo 0.78 Shop Deletion and Atlas Borders source already prepared.', flush=True)
        return
    _apply_viewer_patch_077(source)
    if not matches(MANIFEST['prepared_077_sha256']):
        raise RuntimeError('Source differs from supported 0.77. Keep build-work; Shop Deletion and Atlas Borders update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_078_sha256']):
        raise RuntimeError('Shop Deletion and Atlas Borders source verification failed. Keep build-work.')
    print('Aelo 0.78 Shop Deletion and Atlas Borders source prepared.', flush=True)

def _apply_viewer_patch_077(source):
    patch = ROOT / 'upgrade-from-alpha-0.76.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_077_patch_sha256']:
        raise RuntimeError('Per-person Text Decorations update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_077_sha256']):
        print('Aelo 0.77 Per-person Text Decorations source already prepared.', flush=True)
        return
    _apply_viewer_patch_076(source)
    if not matches(MANIFEST['prepared_076_sha256']):
        raise RuntimeError('Source differs from supported 0.76. Keep build-work; Per-person Text Decorations update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_077_sha256']):
        raise RuntimeError('Per-person Text Decorations source verification failed. Keep build-work.')
    print('Aelo 0.77 Per-person Text Decorations source prepared.', flush=True)

def _apply_viewer_patch_076(source):
    patch = ROOT / 'upgrade-from-alpha-0.75.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_076_patch_sha256']:
        raise RuntimeError('Animated Letter Ink update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_076_sha256']):
        print('Aelo 0.76 Animated Letter Ink source already prepared.', flush=True)
        return
    _apply_viewer_patch_075(source)
    if not matches(MANIFEST['prepared_075_sha256']):
        raise RuntimeError('Source differs from supported 0.75. Keep build-work; Animated Letter Ink update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_076_sha256']):
        raise RuntimeError('Animated Letter Ink source verification failed. Keep build-work.')
    print('Aelo 0.76 Animated Letter Ink source prepared.', flush=True)

def _apply_viewer_patch_075(source):
    patch = ROOT / 'upgrade-from-alpha-0.74.3.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_075_patch_sha256']:
        raise RuntimeError('Workspace and Events update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_075_sha256']):
        print('Aelo 0.75 Workspace and Events source already prepared.', flush=True)
        return
    _apply_viewer_patch_0743(source)
    if not matches(MANIFEST['prepared_0743_sha256']):
        raise RuntimeError('Source differs from supported 0.74.3. Keep build-work; Workspace and Events update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_075_sha256']):
        raise RuntimeError('Workspace and Events source verification failed. Keep build-work.')
    print('Aelo 0.75 Workspace and Events source prepared.', flush=True)

def _apply_viewer_patch_0743(source):
    patch = ROOT / 'upgrade-from-alpha-0.74.2.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0743_patch_sha256']:
        raise RuntimeError('Theme Texture Repair update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0743_sha256']):
        print('Aelo 0.74.3 Theme Texture Repair source already prepared.', flush=True)
        return
    _apply_viewer_patch_0742(source)
    if not matches(MANIFEST['prepared_0742_sha256']):
        raise RuntimeError('Source differs from supported 0.74.2. Keep build-work; Theme Texture Repair update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0743_sha256']):
        raise RuntimeError('Theme Texture Repair source verification failed. Keep build-work.')
    print('Aelo 0.74.3 Theme Texture Repair source prepared.', flush=True)

def _apply_viewer_patch_0742(source):
    patch = ROOT / 'upgrade-from-alpha-0.74.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0742_patch_sha256']:
        raise RuntimeError('Tools Window Fix update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0742_sha256']):
        print('Aelo 0.74.2 Tools Window Fix source already prepared.', flush=True)
        return
    _apply_viewer_patch_0741(source)
    if not matches(MANIFEST['prepared_0741_sha256']):
        raise RuntimeError('Source differs from supported 0.74.1. Keep build-work; Tools Window Fix update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0742_sha256']):
        raise RuntimeError('Tools Window Fix source verification failed. Keep build-work.')
    print('Aelo 0.74.2 Tools Window Fix source prepared.', flush=True)

def _apply_viewer_patch_0741(source):
    patch = ROOT / 'upgrade-from-alpha-0.74.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0741_patch_sha256']:
        raise RuntimeError('Tools Compile Fix update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0741_sha256']):
        print('Aelo 0.74.1 Tools Compile Fix source already prepared.', flush=True)
        return
    _apply_viewer_patch_074(source)
    if not matches(MANIFEST['prepared_074_sha256']):
        raise RuntimeError('Source differs from supported 0.74. Keep build-work; Tools Compile Fix update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0741_sha256']):
        raise RuntimeError('Tools Compile Fix source verification failed. Keep build-work.')
    print('Aelo 0.74.1 Tools Compile Fix source prepared.', flush=True)

def _apply_viewer_patch_074(source):
    patch = ROOT / 'upgrade-from-alpha-0.73.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_074_patch_sha256']:
        raise RuntimeError('Illustrated Themes update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_074_sha256']):
        print('Aelo 0.74 Illustrated Themes source already prepared.', flush=True)
        return
    _apply_viewer_patch_073(source)
    if not matches(MANIFEST['prepared_073_sha256']):
        raise RuntimeError('Source differs from supported 0.73. Keep build-work; Illustrated Themes update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_074_sha256']):
        raise RuntimeError('Illustrated Themes source verification failed. Keep build-work.')
    print('Aelo 0.74 Illustrated Themes source prepared.', flush=True)

def _apply_viewer_patch_073(source):
    patch = ROOT / 'upgrade-from-alpha-0.72.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_073_patch_sha256']:
        raise RuntimeError('Premium Identities update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_073_sha256']):
        print('Aelo 0.73 Premium Identities source already prepared.', flush=True)
        return
    _apply_viewer_patch_072(source)
    if not matches(MANIFEST['prepared_072_sha256']):
        raise RuntimeError('Source differs from supported 0.72. Keep build-work; Premium Identities update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_073_sha256']):
        raise RuntimeError('Premium Identities source verification failed. Keep build-work.')
    print('Aelo 0.73 Premium Identities source prepared.', flush=True)

def _apply_viewer_patch_072(source):
    patch = ROOT / 'upgrade-from-alpha-0.71.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_072_patch_sha256']:
        raise RuntimeError('Everyday Tools update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_072_sha256']):
        print('Aelo 0.72 Everyday Tools source already prepared.', flush=True)
        return
    _apply_viewer_patch_0711(source)
    if not matches(MANIFEST['prepared_0711_sha256']):
        raise RuntimeError('Source differs from supported 0.71.1. Keep build-work; Everyday Tools update not applied.')
    if not matches(MANIFEST['upgrade_072_baseline_sha256']):
        raise RuntimeError('Upstream tool source has conflicting edits. Keep build-work.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_072_sha256']):
        raise RuntimeError('Everyday Tools source verification failed. Keep build-work.')
    print('Aelo 0.72 Everyday Tools source prepared.', flush=True)

def _apply_viewer_patch_0711(source):
    patch = ROOT / 'upgrade-from-alpha-0.71.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0711_patch_sha256']:
        raise RuntimeError('Alpha Login Repair update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0711_sha256']):
        print('Aelo 0.71.1 Alpha Login Repair source already prepared.', flush=True)
        return
    _apply_viewer_patch_071(source)
    if not matches(MANIFEST['prepared_071_sha256']):
        raise RuntimeError('Source differs from supported 0.71. Keep build-work; Alpha Login Repair update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0711_sha256']):
        raise RuntimeError('Alpha Login Repair source verification failed. Keep build-work.')
    print('Aelo 0.71.1 Alpha Login Repair source prepared.', flush=True)

def _apply_viewer_patch_071(source):
    patch = ROOT / 'upgrade-from-alpha-0.70.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_071_patch_sha256']:
        raise RuntimeError('Motion and Alpha Access update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_071_sha256']):
        print('Aelo 0.71 Motion and Alpha Access source already prepared.', flush=True)
        return
    _apply_viewer_patch_0701(source)
    if not matches(MANIFEST['prepared_0701_sha256']):
        raise RuntimeError('Source differs from supported 0.70.1. Keep build-work; Motion and Alpha Access update not applied.')
    if not matches(MANIFEST['upgrade_071_baseline_sha256']):
        raise RuntimeError('Startup source differs from the pinned viewer. Keep build-work; no 0.71 changes applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_071_sha256']):
        raise RuntimeError('Motion and Alpha Access source verification failed. Keep build-work.')
    print('Aelo 0.71 Motion and Alpha Access source prepared.', flush=True)

def _apply_viewer_patch_0701(source):
    patch = ROOT / 'upgrade-from-alpha-0.70.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0701_patch_sha256']:
        raise RuntimeError('Pose Attachments and Windows Loader update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0701_sha256']):
        print('Aelo 0.70.1 Pose Attachments and Windows Loader source already prepared.', flush=True)
        return
    _apply_viewer_patch_070(source)
    if not matches(MANIFEST['prepared_070_sha256']):
        raise RuntimeError('Source differs from supported 0.70. Keep build-work; Pose Attachments and Windows Loader update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0701_sha256']):
        raise RuntimeError('Pose Attachments and Windows Loader source verification failed. Keep build-work.')
    print('Aelo 0.70.1 Pose Attachments and Windows Loader source prepared.', flush=True)

def _apply_viewer_patch_070(source):
    patch = ROOT / 'upgrade-from-alpha-0.69.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_070_patch_sha256']:
        raise RuntimeError('Launch and Studio update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_070_sha256']):
        print('Aelo 0.70 Launch and Studio source already prepared.', flush=True)
        return
    _apply_viewer_patch_069(source)
    if not matches(MANIFEST['prepared_069_sha256']):
        raise RuntimeError('Source differs from supported 0.69. Keep build-work; Launch and Studio update not applied.')
    if not matches(MANIFEST['upgrade_070_baseline_sha256']):
        raise RuntimeError('Native window source differs from the pinned viewer. Keep build-work; no 0.70 changes applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_070_sha256']):
        raise RuntimeError('Launch and Studio source verification failed. Keep build-work.')
    print('Aelo 0.70 Launch and Studio source prepared.', flush=True)

def _apply_viewer_patch_069(source):
    patch = ROOT / 'upgrade-from-alpha-0.68.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_069_patch_sha256']:
        raise RuntimeError('Premium Refinement update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_069_sha256']):
        print('Aelo 0.69 Premium Refinement source already prepared.', flush=True)
        return
    _apply_viewer_patch_068(source)
    if not matches(MANIFEST['prepared_068_sha256']):
        raise RuntimeError('Source differs from supported 0.68. Keep build-work; Premium Refinement update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_069_sha256']):
        raise RuntimeError('Premium Refinement source verification failed. Keep build-work.')
    print('Aelo 0.69 Premium Refinement source prepared.', flush=True)

def _apply_viewer_patch_068(source):
    patch = ROOT / 'upgrade-from-alpha-0.67.4.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_068_patch_sha256']:
        raise RuntimeError('Shop Studio and Chat update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_068_sha256']):
        print('Aelo 0.68 Shop Studio and Chat source already prepared.', flush=True)
        return
    _apply_viewer_patch_0674(source)
    if not matches(MANIFEST['prepared_0674_sha256']):
        raise RuntimeError('Source differs from supported 0.67.4. Keep build-work; Shop Studio and Chat update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_068_sha256']):
        raise RuntimeError('Shop Studio and Chat source verification failed. Keep build-work.')
    print('Aelo 0.68 Shop Studio and Chat source prepared.', flush=True)

def _apply_viewer_patch_0674(source):
    patch = ROOT / 'upgrade-from-alpha-0.67.3.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0674_patch_sha256']:
        raise RuntimeError('Profile Compile Fix update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0674_sha256']):
        print('Aelo 0.67.4 Profile Compile Fix source already prepared.', flush=True)
        return
    _apply_viewer_patch_0673(source)
    if not matches(MANIFEST['prepared_0673_sha256']):
        raise RuntimeError('Source differs from supported 0.67.3. Keep build-work; Profile Compile Fix update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0674_sha256']):
        raise RuntimeError('Profile Compile Fix source verification failed. Keep build-work.')
    print('Aelo 0.67.4 Profile Compile Fix source prepared.', flush=True)

def _apply_viewer_patch_0673(source):
    patch = ROOT / 'upgrade-from-alpha-0.67.2.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0673_patch_sha256']:
        raise RuntimeError('Smart Pointer Fix update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0673_sha256']):
        print('Aelo 0.67.3 Smart Pointer Fix source already prepared.', flush=True)
        return
    _apply_viewer_patch_0672(source)
    if not matches(MANIFEST['prepared_0671_sha256']):
        raise RuntimeError('Source differs from supported 0.67.2. Keep build-work; Smart Pointer Fix update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0673_sha256']):
        raise RuntimeError('Smart Pointer Fix source verification failed. Keep build-work.')
    print('Aelo 0.67.3 Smart Pointer Fix source prepared.', flush=True)

def _apply_viewer_patch_0672(source):
    _recover_067_case_collisions(source)
    patch = ROOT / 'upgrade-from-alpha-0.67.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0671_patch_sha256']:
        raise RuntimeError('Experience Completion update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0671_sha256']):
        print('Aelo 0.67.1 Experience Completion source already prepared.', flush=True)
        return
    _apply_viewer_patch_067(source)
    if not matches(MANIFEST['prepared_067_sha256']):
        raise RuntimeError('Source differs from supported 0.67. Keep build-work; Experience Completion update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0671_sha256']):
        raise RuntimeError('Experience Completion source verification failed. Keep build-work.')
    print('Aelo 0.67.1 Experience Completion source prepared.', flush=True)

def _apply_viewer_patch_067(source):
    patch = ROOT / 'upgrade-from-alpha-0.66.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_067_patch_sha256']:
        raise RuntimeError('Experience and Collections update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_067_sha256']):
        print('Aelo 0.67 Experience and Collections source already prepared.', flush=True)
        return
    _apply_viewer_patch_066(source)
    if not matches(MANIFEST['prepared_066_sha256']):
        raise RuntimeError('Source differs from supported 0.66. Keep build-work; Experience and Collections update not applied.')
    if not matches(MANIFEST['upgrade_067_base_extra_sha256']):
        raise RuntimeError('Upstream chat, parcel or Marketplace sources have conflicting edits. Keep build-work; the 0.67 update has not been applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_067_sha256']):
        bad = [name for name, expected in MANIFEST['prepared_067_sha256'].items() if not matches({name: expected})]
        raise RuntimeError('Experience and Collections source verification failed. Keep build-work. Mismatched files: ' + ', '.join(bad))
    print('Aelo 0.67 Experience and Collections source prepared.', flush=True)

def _apply_viewer_patch_066(source):
    patch = ROOT / 'upgrade-from-alpha-0.65.2.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_066_patch_sha256']:
        raise RuntimeError('Conversations and Glass update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_066_sha256']):
        print('Aelo 0.66 Conversations and Glass source already prepared.', flush=True)
        return
    _apply_viewer_patch_0652(source)
    if not matches(MANIFEST['prepared_0652_sha256']):
        raise RuntimeError('Source differs from supported 0.65.2. Keep build-work; Conversations and Glass update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_066_sha256']):
        raise RuntimeError('Conversations and Glass source verification failed. Keep build-work.')
    print('Aelo 0.66 Conversations and Glass source prepared.', flush=True)

def _apply_viewer_patch_0652(source):
    patch = ROOT / 'upgrade-from-alpha-0.65.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0652_patch_sha256']:
        raise RuntimeError('Mac Live Preview Compile Fix update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0652_sha256']):
        print('Aelo 0.65.2 Mac Live Preview Compile Fix source already prepared.', flush=True)
        return
    _apply_viewer_patch_0651(source)
    if not matches(MANIFEST['prepared_0651_sha256']):
        raise RuntimeError('Source differs from supported 0.65.1. Keep build-work; Mac Live Preview Compile Fix update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0652_sha256']):
        raise RuntimeError('Mac Live Preview Compile Fix source verification failed. Keep build-work.')
    print('Aelo 0.65.2 Mac Live Preview Compile Fix source prepared.', flush=True)

def _apply_viewer_patch_0651(source):
    patch = ROOT / 'upgrade-from-alpha-0.65.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0651_patch_sha256']:
        raise RuntimeError('Mac Toolbar Compile Fix update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0651_sha256']):
        print('Aelo 0.65.1 Mac Toolbar Compile Fix source already prepared.', flush=True)
        return
    _apply_viewer_patch_065(source)
    if not matches(MANIFEST['prepared_065_sha256']):
        raise RuntimeError('Source differs from supported 0.65. Keep build-work; Mac Toolbar Compile Fix update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0651_sha256']):
        raise RuntimeError('Mac Toolbar Compile Fix source verification failed. Keep build-work.')
    print('Aelo 0.65.1 Mac Toolbar Compile Fix source prepared.', flush=True)

def _apply_viewer_patch_065(source):
    patch = ROOT / 'upgrade-from-alpha-0.64.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_065_patch_sha256']:
        raise RuntimeError('Shop Previews and Mac Build update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_065_sha256']):
        print('Aelo 0.65 Shop Previews and Mac Build source already prepared.', flush=True)
        return
    _apply_viewer_patch_064(source)
    if not matches(MANIFEST['prepared_064_sha256']):
        raise RuntimeError('Source differs from supported 0.64. Keep build-work; Shop Previews and Mac Build update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_065_sha256']):
        raise RuntimeError('Shop Previews and Mac Build source verification failed. Keep build-work.')
    print('Aelo 0.65 Shop Previews and Mac Build source prepared.', flush=True)

def _apply_viewer_patch_064(source):
    patch = ROOT / 'upgrade-from-alpha-0.63.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_064_patch_sha256']:
        raise RuntimeError('Uploads and Name Tags update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_064_sha256']):
        print('Aelo 0.64 Uploads and Name Tags source already prepared.', flush=True)
        return
    _apply_viewer_patch_063(source)
    if not matches(MANIFEST['prepared_063_sha256']):
        raise RuntimeError('Source differs from supported 0.63. Keep build-work; Uploads and Name Tags update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_064_sha256']):
        raise RuntimeError('Uploads and Name Tags source verification failed. Keep build-work.')
    print('Aelo 0.64 Uploads and Name Tags source prepared.', flush=True)

def _apply_viewer_patch_063(source):
    patch = ROOT / 'upgrade-from-alpha-0.62.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_063_patch_sha256']:
        raise RuntimeError('Profile Collections update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_063_sha256']):
        print('Aelo 0.63 Profile Collections source already prepared.', flush=True)
        return
    _apply_viewer_patch_062(source)
    if not matches(MANIFEST['prepared_062_sha256']):
        raise RuntimeError('Source differs from supported 0.62. Keep build-work; Profile Collections update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_063_sha256']):
        raise RuntimeError('Profile Collections source verification failed. Keep build-work.')
    print('Aelo 0.63 Profile Collections source prepared.', flush=True)

def _apply_viewer_patch_062(source):
    patch = ROOT / 'upgrade-from-alpha-0.61.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_062_patch_sha256']:
        raise RuntimeError('Received Items and Shop update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_062_sha256']):
        print('Aelo 0.62 Received Items and Shop source already prepared.', flush=True)
        return
    _apply_viewer_patch_061(source)
    if not matches(MANIFEST['prepared_061_sha256']):
        raise RuntimeError('Source differs from supported 0.61. Keep build-work; Received Items and Shop update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_062_sha256']):
        raise RuntimeError('Received Items and Shop source verification failed. Keep build-work.')
    print('Aelo 0.62 Received Items and Shop source prepared.', flush=True)

def _apply_viewer_patch_061(source):
    patch = ROOT / 'upgrade-from-alpha-0.60.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_061_patch_sha256']:
        raise RuntimeError('Live Preview and Inventory update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_061_sha256']):
        print('Aelo 0.61 Live Preview and Inventory source already prepared.', flush=True)
        return
    _apply_viewer_patch_060(source)
    if not matches(MANIFEST['prepared_060_sha256']):
        raise RuntimeError('Source differs from supported 0.60. Keep build-work; Live Preview and Inventory update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_061_sha256']):
        raise RuntimeError('Live Preview and Inventory source verification failed. Keep build-work.')
    print('Aelo 0.61 Live Preview and Inventory source prepared.', flush=True)

def _apply_viewer_patch_060(source):
    patch = ROOT / 'upgrade-from-alpha-0.59.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_060_patch_sha256']:
        raise RuntimeError('Pose Studio usability update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_060_sha256']):
        print('Aelo 0.60 Pose Studio Controls source already prepared.', flush=True)
        return
    _apply_viewer_patch_0591(source)
    if not matches(MANIFEST['prepared_0591_sha256']):
        raise RuntimeError('Source differs from supported 0.59.1. Keep build-work; Pose Studio usability update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_060_sha256']):
        raise RuntimeError('Pose Studio usability source verification failed. Keep build-work.')
    print('Aelo 0.60 Pose Studio Controls source prepared.', flush=True)

def _apply_viewer_patch_0591(source):
    patch = ROOT / 'upgrade-from-alpha-0.59.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0591_patch_sha256']:
        raise RuntimeError('Pose text build repair update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0591_sha256']):
        print('Aelo 0.59.1 Pose Text Build Repair source already prepared.', flush=True)
        return
    _apply_viewer_patch_059(source)
    if not matches(MANIFEST['prepared_059_sha256']):
        raise RuntimeError('Source differs from supported 0.59. Keep build-work; pose text repair not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0591_sha256']):
        raise RuntimeError('Pose text build repair source verification failed. Keep build-work.')
    print('Aelo 0.59.1 Pose Text Build Repair source prepared.', flush=True)

def _apply_viewer_patch_059(source):
    patch = ROOT / 'upgrade-from-alpha-0.58.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_059_patch_sha256']:
        raise RuntimeError('Legacy Reflections update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_059_sha256']):
        print('Aelo 0.59 Local Pose Studio source already prepared.', flush=True)
        return
    _apply_viewer_patch_0581(source)
    if not matches(MANIFEST['prepared_0581_sha256']):
        raise RuntimeError('Source differs from supported 0.58.1. Keep build-work; legacy reflections update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_059_sha256']):
        raise RuntimeError('Legacy Reflections source verification failed. Keep build-work.')
    print('Aelo 0.59 Local Pose Studio source prepared.', flush=True)

def _apply_viewer_patch_0581(source):
    patch = ROOT / 'upgrade-from-alpha-0.58.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0581_patch_sha256']:
        raise RuntimeError('Legacy Reflections update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0581_sha256']):
        print('Aelo 0.58.1 Shader Cache Repair source already prepared.', flush=True)
        return
    _apply_viewer_patch_058(source)
    if not matches(MANIFEST['prepared_058_sha256']):
        raise RuntimeError('Source differs from supported 0.58. Keep build-work; legacy reflections update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0581_sha256']):
        raise RuntimeError('Legacy Reflections source verification failed. Keep build-work.')
    print('Aelo 0.58.1 Shader Cache Repair source prepared.', flush=True)

def _apply_viewer_patch_058(source):
    patch = ROOT / 'upgrade-from-alpha-0.57.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_058_patch_sha256']:
        raise RuntimeError('Legacy Reflections update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_058_sha256']):
        print('Aelo 0.58 Facet Glints source already prepared.', flush=True)
        return
    _apply_viewer_patch_057(source)
    if not matches(MANIFEST['prepared_057_sha256']):
        raise RuntimeError('Source differs from supported 0.57. Keep build-work; legacy reflections update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_058_sha256']):
        raise RuntimeError('Legacy Reflections source verification failed. Keep build-work.')
    print('Aelo 0.58 Facet Glints source prepared.', flush=True)

def _apply_viewer_patch_057(source):
    patch = ROOT / 'upgrade-from-alpha-0.56.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_057_patch_sha256']:
        raise RuntimeError('Legacy Reflections update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_057_sha256']):
        print('Aelo 0.57 Low-Environment Specular source already prepared.', flush=True)
        return
    _apply_viewer_patch_056(source)
    if not matches(MANIFEST['prepared_056_sha256']):
        raise RuntimeError('Source differs from supported 0.56. Keep build-work; legacy reflections update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_057_sha256']):
        raise RuntimeError('Legacy Reflections source verification failed. Keep build-work.')
    print('Aelo 0.57 Low-Environment Specular source prepared.', flush=True)

def _apply_viewer_patch_056(source):
    patch = ROOT / 'upgrade-from-alpha-0.55.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_056_patch_sha256']:
        raise RuntimeError('Legacy Reflections update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_056_sha256']):
        print('Aelo 0.56 Profile and Specular Repair source already prepared.', flush=True)
        return
    _apply_viewer_patch_055(source)
    if not matches(MANIFEST['prepared_055_sha256']):
        raise RuntimeError('Source differs from supported 0.55. Keep build-work; legacy reflections update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_056_sha256']):
        raise RuntimeError('Legacy Reflections source verification failed. Keep build-work.')
    print('Aelo 0.56 Profile and Specular Repair source prepared.', flush=True)

def _apply_viewer_patch_055(source):
    patch = ROOT / 'upgrade-from-alpha-0.54.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_055_patch_sha256']:
        raise RuntimeError('Legacy Reflections update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_055_sha256']):
        print('Aelo 0.55 Legacy Reflections source already prepared.', flush=True)
        return
    _apply_viewer_patch_0541(source)
    if not matches(MANIFEST['prepared_0541_sha256']):
        raise RuntimeError('Source differs from supported 0.54.1. Keep build-work; legacy reflections update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_055_sha256']):
        raise RuntimeError('Legacy Reflections source verification failed. Keep build-work.')
    print('Aelo 0.55 Legacy Reflections source prepared.', flush=True)

def _apply_viewer_patch_0541(source):
    patch = ROOT / 'upgrade-from-alpha-0.54.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0541_patch_sha256']:
        raise RuntimeError('Startup Registration Repair update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0541_sha256']):
        print('Aelo 0.54.1 Startup Registration Repair source already prepared.', flush=True)
        return
    _apply_viewer_patch_054(source)
    if not matches(MANIFEST['prepared_054_sha256']):
        raise RuntimeError('Source differs from supported 0.54. Keep build-work; startup repair not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0541_sha256']):
        raise RuntimeError('Startup Registration Repair source verification failed. Keep build-work.')
    print('Aelo 0.54.1 Startup Registration Repair source prepared.', flush=True)

def _apply_viewer_patch_054(source):
    patch = ROOT / 'upgrade-from-alpha-0.53.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_054_patch_sha256']:
        raise RuntimeError('Selected Gem Lighting update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_054_sha256']):
        print('Aelo 0.54 Selected Gem Lighting source already prepared.', flush=True)
        return
    _apply_viewer_patch_053(source)
    if not matches(MANIFEST['prepared_053_sha256']):
        raise RuntimeError('Source differs from supported 0.53. Keep build-work; gem lighting update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_054_sha256']):
        raise RuntimeError('Selected Gem Lighting source verification failed. Keep build-work.')
    print('Aelo 0.54 Selected Gem Lighting source prepared.', flush=True)

def _apply_viewer_patch_053(source):
    patch = ROOT / 'upgrade-from-alpha-0.52.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_053_patch_sha256']:
        raise RuntimeError('Profile Polish update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_053_sha256']):
        print('Aelo 0.53 Profile Polish source already prepared.', flush=True)
        return
    _apply_viewer_patch_052(source)
    if not matches(MANIFEST['prepared_052_sha256']):
        raise RuntimeError('Source differs from supported 0.52. Keep build-work; profile update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_053_sha256']):
        raise RuntimeError('Profile Polish source verification failed. Keep build-work.')
    print('Aelo 0.53 Profile Polish source prepared.', flush=True)

def _apply_viewer_patch_052(source):
    patch = ROOT / 'upgrade-from-alpha-0.51.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_052_patch_sha256']:
        raise RuntimeError('Beginner Tour update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_052_sha256']):
        print('Aelo 0.52 Beginner Tour source already prepared.', flush=True)
        return
    _apply_viewer_patch_051(source)
    if not matches(MANIFEST['prepared_051_sha256']):
        raise RuntimeError('Source differs from supported 0.51. Keep build-work; shop update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_052_sha256']):
        raise RuntimeError('Beginner Tour source verification failed. Keep build-work.')
    print('Aelo 0.52 Beginner Tour source prepared.', flush=True)

def _apply_viewer_patch_051(source):
    patch = ROOT / 'upgrade-from-alpha-0.50.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_051_patch_sha256']:
        raise RuntimeError('Profile Card update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_051_sha256']):
        print('Aelo 0.51 Profile Card source already prepared.', flush=True)
        return
    _apply_viewer_patch_050(source)
    if not matches(MANIFEST['prepared_050_sha256']):
        raise RuntimeError('Source differs from supported 0.50. Keep build-work; shop update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_051_sha256']):
        raise RuntimeError('Profile Card source verification failed. Keep build-work.')
    print('Aelo 0.51 Profile Card source prepared.', flush=True)

def _apply_viewer_patch_050(source):
    patch = ROOT / 'upgrade-from-alpha-0.49.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_050_patch_sha256']:
        raise RuntimeError('Vendor Shop update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_050_sha256']):
        print('Aelo 0.50 Vendor Shop source already prepared.', flush=True)
        return
    _apply_viewer_patch_049(source)
    if not matches(MANIFEST['prepared_049_sha256']):
        raise RuntimeError('Source differs from supported 0.49. Keep build-work; shop update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_050_sha256']):
        raise RuntimeError('Vendor Shop source verification failed. Keep build-work.')
    print('Aelo 0.50 Vendor Shop source prepared.', flush=True)

def _apply_viewer_patch_049(source):
    patch = ROOT / 'upgrade-from-alpha-0.48.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_049_patch_sha256']:
        raise RuntimeError('Chrome Overhaul and Theme Voice Marks update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_049_sha256']):
        print('Aelo 0.49 Chrome Overhaul and Theme Voice Marks source already prepared.', flush=True)
        return
    _apply_viewer_patch_048(source)
    if not matches(MANIFEST['prepared_048_sha256']):
        raise RuntimeError('Source differs from supported 0.48. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_049_sha256']):
        raise RuntimeError('Chrome Overhaul and Theme Voice Marks source verification failed. Keep build-work.')
    print('Aelo 0.49 Chrome Overhaul and Theme Voice Marks source prepared.', flush=True)

def _apply_viewer_patch_048(source):
    patch = ROOT / 'upgrade-from-alpha-0.47.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_048_patch_sha256']:
        raise RuntimeError('Resizable Windows and Product Packer update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_048_sha256']):
        print('Aelo 0.48 Resizable Windows and Product Packer source already prepared.', flush=True)
        return
    _apply_viewer_patch_047(source)
    if not matches(MANIFEST['prepared_047_sha256']):
        raise RuntimeError('Source differs from supported 0.47. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_048_sha256']):
        raise RuntimeError('Resizable Windows and Product Packer source verification failed. Keep build-work.')
    print('Aelo 0.48 Resizable Windows and Product Packer source prepared.', flush=True)

def _apply_viewer_patch_047(source):
    patch = ROOT / 'upgrade-from-alpha-0.46.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_047_patch_sha256']:
        raise RuntimeError('Themed Voice Indicator update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_047_sha256']):
        print('Aelo 0.47 Themed Voice Indicator source already prepared.', flush=True)
        return
    _apply_viewer_patch_046(source)
    if not matches(MANIFEST['prepared_046_sha256']):
        raise RuntimeError('Source differs from supported 0.46. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_047_sha256']):
        raise RuntimeError('Themed Voice Indicator source verification failed. Keep build-work.')
    print('Aelo 0.47 Themed Voice Indicator source prepared.', flush=True)

def _apply_viewer_patch_046(source):
    patch = ROOT / 'upgrade-from-alpha-0.45.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_046_patch_sha256']:
        raise RuntimeError('Cute Theme Redesign update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_046_sha256']):
        print('Aelo 0.46 Cute Theme Redesign source already prepared.', flush=True)
        return
    _apply_viewer_patch_045(source)
    if not matches(MANIFEST['prepared_045_sha256']):
        raise RuntimeError('Source differs from supported 0.45. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_046_sha256']):
        raise RuntimeError('Cute Theme Redesign source verification failed. Keep build-work.')
    print('Aelo 0.46 Cute Theme Redesign source prepared.', flush=True)

def _apply_viewer_patch_045(source):
    patch = ROOT / 'upgrade-from-alpha-0.44.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_045_patch_sha256']:
        raise RuntimeError('Shop and Cute Themes update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_045_sha256']):
        print('Aelo 0.45 Shop and Cute Themes source already prepared.', flush=True)
        return
    _apply_viewer_patch_044(source)
    if not matches(MANIFEST['prepared_044_sha256']):
        raise RuntimeError('Source differs from supported 0.44. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_045_sha256']):
        raise RuntimeError('Shop and Cute Themes source verification failed. Keep build-work.')
    print('Aelo 0.45 Shop and Cute Themes source prepared.', flush=True)

def _apply_viewer_patch_044(source):
    patch = ROOT / 'upgrade-from-alpha-0.43.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_044_patch_sha256']:
        raise RuntimeError('UI and Inventory update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_044_sha256']):
        print('Aelo 0.44 UI and Inventory Fixes source already prepared.', flush=True)
        return
    _apply_viewer_patch_043(source)
    if not matches(MANIFEST['prepared_043_sha256']):
        raise RuntimeError('Source differs from supported 0.43. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_044_sha256']):
        raise RuntimeError('UI and Inventory source verification failed. Keep build-work.')
    print('Aelo 0.44 UI and Inventory Fixes source prepared.', flush=True)

def _apply_viewer_patch_043(source):
    patch = ROOT / 'upgrade-from-alpha-0.42.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_043_patch_sha256']:
        raise RuntimeError('Inventory Workspace update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_043_sha256']):
        print('Aelo 0.43 Windows Theme and Audio source already prepared.', flush=True)
        return
    _apply_viewer_patch_042(source)
    if not matches(MANIFEST['prepared_042_sha256']):
        raise RuntimeError('Source differs from supported 0.42. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_043_sha256']):
        raise RuntimeError('Inventory Workspace source verification failed. Keep build-work.')
    print('Aelo 0.43 Windows Theme and Audio source prepared.', flush=True)

def _apply_viewer_patch_042(source):
    patch = ROOT / 'upgrade-from-alpha-0.41.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_042_patch_sha256']:
        raise RuntimeError('Inventory Workspace update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_042_sha256']):
        print('Aelo 0.42 Login Header source already prepared.', flush=True)
        return
    _apply_viewer_patch_041(source)
    if not matches(MANIFEST['prepared_041_sha256']):
        raise RuntimeError('Source differs from supported 0.41. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_042_sha256']):
        raise RuntimeError('Inventory Workspace source verification failed. Keep build-work.')
    print('Aelo 0.42 Login Header source prepared.', flush=True)

def _apply_viewer_patch_041(source):
    patch = ROOT / 'upgrade-from-alpha-0.40.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_041_patch_sha256']:
        raise RuntimeError('Inventory Workspace update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_041_sha256']):
        print('Aelo 0.41 Inventory Workspace source already prepared.', flush=True)
        return
    _apply_viewer_patch_040(source)
    if not matches(MANIFEST['prepared_040_sha256']):
        raise RuntimeError('Source differs from supported 0.40. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_041_sha256']):
        raise RuntimeError('Inventory Workspace source verification failed. Keep build-work.')
    print('Aelo 0.41 Inventory Workspace source prepared.', flush=True)

def _apply_viewer_patch_040(source):
    patch = ROOT / 'upgrade-from-alpha-0.39.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_040_patch_sha256']:
        raise RuntimeError('Lo-fi Cafe update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_040_sha256']):
        print('Aelo 0.40 In-game Workspace source already prepared.', flush=True)
        return
    _apply_viewer_patch_039(source)
    if not matches(MANIFEST['prepared_039_sha256']):
        raise RuntimeError('Source differs from supported 0.39. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_040_sha256']):
        raise RuntimeError('Lo-fi Cafe source verification failed. Keep build-work.')
    print('Aelo 0.40 In-game Workspace source prepared.', flush=True)

def _apply_viewer_patch_039(source):
    patch = ROOT / 'upgrade-from-alpha-0.38.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_039_patch_sha256']:
        raise RuntimeError('Lo-fi Cafe update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_039_sha256']):
        print('Aelo 0.39 Theme and Login Polish source already prepared.', flush=True)
        return
    _apply_viewer_patch_038(source)
    if not matches(MANIFEST['prepared_038_sha256']):
        raise RuntimeError('Source differs from supported 0.38. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_039_sha256']):
        raise RuntimeError('Lo-fi Cafe source verification failed. Keep build-work.')
    print('Aelo 0.39 Theme and Login Polish source prepared.', flush=True)

def _apply_viewer_patch_038(source):
    patch = ROOT / 'upgrade-from-alpha-0.37.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_038_patch_sha256']:
        raise RuntimeError('Lo-fi Cafe update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_038_sha256']):
        print('Aelo 0.38 Guided Creator Workspace source already prepared.', flush=True)
        return
    _apply_viewer_patch_0371(source)
    if not matches(MANIFEST['prepared_0371_sha256']):
        raise RuntimeError('Source differs from supported 0.37.1. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_038_sha256']):
        raise RuntimeError('Lo-fi Cafe source verification failed. Keep build-work.')
    print('Aelo 0.38 Guided Creator Workspace source prepared.', flush=True)

def _apply_viewer_patch_0371(source):
    patch = ROOT / 'upgrade-from-alpha-0.37.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_0371_patch_sha256']:
        raise RuntimeError('Lo-fi Cafe update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_0371_sha256']):
        print('Aelo 0.37.1 Creator linker fix source already prepared.', flush=True)
        return
    _apply_viewer_patch_037(source)
    if not matches(MANIFEST['prepared_037_sha256']):
        raise RuntimeError('Source differs from supported 0.37. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_0371_sha256']):
        raise RuntimeError('Lo-fi Cafe source verification failed. Keep build-work.')
    print('Aelo 0.37.1 Creator linker fix source prepared.', flush=True)

def _apply_viewer_patch_037(source):
    patch = ROOT / 'upgrade-from-alpha-0.36.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_037_patch_sha256']:
        raise RuntimeError('Lo-fi Cafe update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_037_sha256']):
        print('Aelo 0.37 Lo-fi Cafe source already prepared.', flush=True)
        return
    _apply_viewer_patch_036(source)
    if not matches(MANIFEST['prepared_036_sha256']):
        raise RuntimeError('Source differs from supported 0.36. Keep build-work; theme update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_037_sha256']):
        raise RuntimeError('Lo-fi Cafe source verification failed. Keep build-work.')
    print('Aelo 0.37 Lo-fi Cafe source prepared.', flush=True)

def _apply_viewer_patch_036(source):
    patch = ROOT / 'upgrade-from-alpha-0.35.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_036_patch_sha256']:
        raise RuntimeError('Login background update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_036_sha256']):
        print('Aelo 0.36 login background source already prepared.', flush=True)
        return
    _apply_viewer_patch_035(source)
    if not matches(MANIFEST['prepared_035_sha256']):
        raise RuntimeError('Source differs from supported 0.35. Keep build-work; login update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_036_sha256']):
        raise RuntimeError('Login background source verification failed. Keep build-work.')
    print('Aelo 0.36 login background source prepared.', flush=True)

def _apply_viewer_patch_035(source):
    patch = ROOT / 'upgrade-from-alpha-0.34.2.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_035_patch_sha256']:
        raise RuntimeError('Creator update checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_035_sha256']):
        print('Aelo 0.35 creator source already prepared.', flush=True)
        return
    _apply_viewer_patch_342(source)
    if not matches(MANIFEST['prepared_342_sha256']):
        raise RuntimeError('Source differs from supported 0.34.2. Keep build-work; creator update not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_035_sha256']):
        raise RuntimeError('Creator source verification failed. Keep build-work.')
    print('Aelo 0.35 creator source prepared.', flush=True)

def _apply_viewer_patch_342(source):
    patch = ROOT / 'upgrade-from-alpha-0.34.1.patch'
    if hashlib.sha256(patch.read_bytes()).hexdigest() != MANIFEST['upgrade_342_patch_sha256']:
        raise RuntimeError('Diagnostic patch checksum mismatch. Re-extract the complete kit.')
    def matches(hashes):
        for name, expected in hashes.items():
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            if name == 'indra/newview/app_settings/aurexa_audio/soft-pop.wav':
                continue
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_342_sha256']):
        print('Aelo 0.34.2 source already prepared.', flush=True)
        return
    _apply_viewer_patch_341(source)
    if not matches(MANIFEST['prepared_34_sha256']):
        raise RuntimeError('Source differs from supported 0.34.1. Keep build-work; diagnostics not applied.')
    run(['git', 'apply', '--check', str(patch)], source)
    run(['git', 'apply', str(patch)], source)
    if not matches(MANIFEST['prepared_342_sha256']):
        raise RuntimeError('Diagnostic source verification failed. Keep build-work.')
    print('Aelo 0.34.2 diagnostic source prepared.', flush=True)

def _apply_viewer_patch_341(source):
    """Retain verified historical migrations, then apply the small 0.34 delta."""
    delta = ROOT / 'upgrade-from-alpha-0.33.1.patch'
    if hashlib.sha256(delta.read_bytes()).hexdigest() != MANIFEST['upgrade_34_patch_sha256']:
        raise RuntimeError('0.34 patch checksum mismatch. Re-extract the complete update kit.')
    click_name = 'indra/newview/app_settings/aurexa_audio/soft-pop.wav'
    if (source / click_name).is_symlink():
        raise RuntimeError('Use a regular file for the custom click sound, not a symbolic link.')
    def matches(hashes):
        for name, expected in hashes.items():
            if name == click_name and (source / name).is_file():
                continue
            path = source / name
            if path.is_symlink() or not path.is_file():
                return False
            data = path.read_bytes()
            if b'\0' not in data:
                data = data.replace(b'\r\n', b'\n')
            if hashlib.sha256(data).hexdigest() != expected:
                return False
        return True
    if matches(MANIFEST['prepared_34_sha256']):
        print('Aelo 0.34.1 source is already prepared.', flush=True)
        return
    if matches(MANIFEST['upgrade_341_baseline_sha256']):
        fix = ROOT / 'upgrade-from-alpha-0.34.patch'
        if hashlib.sha256(fix.read_bytes()).hexdigest() != MANIFEST['upgrade_341_patch_sha256']:
            raise RuntimeError('Sparkle binding patch checksum mismatch. Re-extract the complete kit.')
        run(['git', 'apply', '--check', str(fix)], source)
        run(['git', 'apply', str(fix)], source)
        if not matches(MANIFEST['prepared_34_sha256']):
            raise RuntimeError('Sparkle binding source verification failed. Keep build-work.')
        print('Aelo 0.34.1 prepared: sparkle texture binding fixed.', flush=True)
        return
    _apply_viewer_patch_331(source)
    if not matches(MANIFEST['upgrade_34_baseline_sha256']):
        raise RuntimeError('Source has edits outside the supported 0.33.1 baseline. Keep build-work; no 0.34 edits applied.')
    run(['git', 'apply', '--check', str(delta)], source)
    run(['git', 'apply', str(delta)], source)
    if not matches(MANIFEST['prepared_34_sha256']):
        raise RuntimeError('0.34 source verification failed. Keep build-work and share this error.')
    print('Aelo 0.34.1 prepared: diamond glints and matte dock backgrounds.', flush=True)

def _apply_viewer_patch_331(source):
    """Apply supported upgrades while preserving a locally replaced click WAV."""
    # This is a user-replaceable asset, not source code. Exclude an existing
    # regular file from BOTH patch checks and application; do not temporarily
    # overwrite it or weaken checks for any C++, XML, or other asset.
    click_name = 'indra/newview/app_settings/aurexa_audio/soft-pop.wav'
    click_path = source / click_name
    if click_path.is_symlink():
        raise RuntimeError('The click sound is a symbolic link. Use a regular soft-pop.wav file before building.')
    preserved = {click_name} if click_path.is_file() else set()
    exclusions = ['--exclude=' + name for name in sorted(preserved)]
    patch = ROOT / 'aurexa-native.patch'
    migration = ROOT / 'upgrade-from-alpha-0.1.patch'
    recent_migration = ROOT / 'upgrade-from-alpha-0.2.patch'
    ao_migration = ROOT / 'upgrade-from-alpha-0.3.patch'
    floating_migration = ROOT / 'upgrade-from-alpha-0.4.patch'
    theme_migration = ROOT / 'upgrade-from-alpha-0.5.patch'
    folder_migration = ROOT / 'upgrade-from-alpha-0.6.patch'
    chat_migration = ROOT / 'upgrade-from-alpha-0.7.patch'
    glass_migration = ROOT / 'upgrade-from-alpha-0.8.patch'
    polish_migration = ROOT / 'upgrade-from-alpha-0.8.1.patch'
    login_migration = ROOT / 'upgrade-from-alpha-0.8.2.patch'
    dock_migration = ROOT / 'upgrade-from-alpha-0.9.patch'
    workspace_migration = ROOT / 'upgrade-from-alpha-0.10.patch'
    icon_migration = ROOT / 'upgrade-from-alpha-0.10.1.patch'
    collection_migration = ROOT / 'upgrade-from-alpha-0.11.patch'
    uniform_migration = ROOT / 'upgrade-from-alpha-0.33.patch'
    motion_migration = ROOT / 'upgrade-from-alpha-0.32.patch'
    radial_migration = ROOT / 'upgrade-from-alpha-0.31.patch'
    macos_migration = ROOT / 'upgrade-from-alpha-0.30.patch'
    workspace_theme_migration = ROOT / 'upgrade-from-alpha-0.29.patch'
    spacing_migration = ROOT / 'upgrade-from-alpha-0.28.patch'
    installer_ui_migration = ROOT / 'upgrade-from-alpha-0.27.patch'
    help_migration = ROOT / 'upgrade-from-alpha-0.26.patch'
    assets_migration = ROOT / 'upgrade-from-alpha-0.25.patch'
    installer_migration = ROOT / 'upgrade-from-alpha-0.24.patch'
    click_migration = ROOT / 'upgrade-from-alpha-0.23.patch'
    chrome_migration = ROOT / 'upgrade-from-alpha-0.22.patch'
    audio_migration = ROOT / 'upgrade-from-alpha-0.21.1.patch'
    compiler_migration = ROOT / 'upgrade-from-alpha-0.21.patch'
    identity_migration = ROOT / 'upgrade-from-alpha-0.20.patch'
    view_migration = ROOT / 'upgrade-from-alpha-0.19.patch'
    inventory_migration = ROOT / 'upgrade-from-alpha-0.18.patch'
    overhead_migration = ROOT / 'upgrade-from-alpha-0.17.patch'
    shaped_migration = ROOT / 'upgrade-from-alpha-0.16.patch'
    themes_migration = ROOT / 'upgrade-from-alpha-0.15.patch'
    cinematic_migration = ROOT / 'upgrade-from-alpha-0.14.patch'
    dashboard_migration = ROOT / 'upgrade-from-alpha-0.13.patch'
    mesh_migration = ROOT / 'upgrade-from-alpha-0.12.patch'
    for path, expected in ((patch, MANIFEST['patch_sha256']),
                           (migration, MANIFEST['upgrade_patch_sha256']),
                           (recent_migration, MANIFEST['upgrade_02_patch_sha256']),
                           (ao_migration, MANIFEST['upgrade_03_patch_sha256']),
                           (floating_migration, MANIFEST['upgrade_04_patch_sha256']),
                           (theme_migration, MANIFEST['upgrade_05_patch_sha256']),
                           (folder_migration, MANIFEST['upgrade_06_patch_sha256']),
                           (chat_migration, MANIFEST['upgrade_07_patch_sha256']),
                           (glass_migration, MANIFEST['upgrade_08_patch_sha256']),
                           (polish_migration, MANIFEST['upgrade_081_patch_sha256']),
                           (login_migration, MANIFEST['upgrade_082_patch_sha256']),
                           (dock_migration, MANIFEST['upgrade_09_patch_sha256']),
                           (workspace_migration, MANIFEST['upgrade_10_patch_sha256']),
                           (icon_migration, MANIFEST['upgrade_101_patch_sha256']),
                           (collection_migration, MANIFEST['upgrade_11_patch_sha256']),
                           (mesh_migration, MANIFEST['upgrade_12_patch_sha256']),
                           (dashboard_migration, MANIFEST['upgrade_13_patch_sha256']),
                           (cinematic_migration, MANIFEST['upgrade_14_patch_sha256']),
                           (themes_migration, MANIFEST['upgrade_15_patch_sha256']),
                           (shaped_migration, MANIFEST['upgrade_16_patch_sha256']),
                           (overhead_migration, MANIFEST['upgrade_17_patch_sha256']),
                           (inventory_migration, MANIFEST['upgrade_18_patch_sha256']),
                           (view_migration, MANIFEST['upgrade_19_patch_sha256']),
                           (identity_migration, MANIFEST['upgrade_20_patch_sha256']),
                           (compiler_migration, MANIFEST['upgrade_21_patch_sha256']),
                           (audio_migration, MANIFEST['upgrade_211_patch_sha256']),
                           (chrome_migration, MANIFEST['upgrade_22_patch_sha256']),
                           (click_migration, MANIFEST['upgrade_23_patch_sha256']),
                           (installer_migration, MANIFEST['upgrade_24_patch_sha256']),
                           (assets_migration, MANIFEST['upgrade_25_patch_sha256']),
                           (help_migration, MANIFEST['upgrade_26_patch_sha256']),
                           (installer_ui_migration, MANIFEST['upgrade_27_patch_sha256']),
                           (spacing_migration, MANIFEST['upgrade_28_patch_sha256']),
                           (workspace_theme_migration, MANIFEST['upgrade_29_patch_sha256']),
                           (macos_migration, MANIFEST['upgrade_30_patch_sha256']),
                           (radial_migration, MANIFEST['upgrade_31_patch_sha256']),
                           (motion_migration, MANIFEST['upgrade_32_patch_sha256']),
                           (uniform_migration, MANIFEST['upgrade_33_patch_sha256'])):
        if hashlib.sha256(path.read_bytes()).hexdigest() != expected:
            raise RuntimeError(f'Checksum mismatch: {path.name}. Re-extract the complete update kit.')
    def accepts(path, reverse=False):
        command = ['git', 'apply', '--check', *exclusions]
        if reverse:
            command.append('--reverse')
        result = subprocess.run([*command, str(path)], cwd=source,
                                stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        return result.returncode == 0
    if accepts(patch, reverse=True):
        print('Aelo 0.33.1 source is already prepared.', flush=True)
        return
    for candidate, message in ((patch, 'Applying Aelo 0.33.1 to clean source.'),
                               (uniform_migration, 'Upgrading Aelo 0.33 to 0.33.1; fixing Windows sparkle uniform conversions.'),
                               (motion_migration, 'Upgrading Aelo 0.32 to 0.33.1; adding camera motion, tracking and highlight sparkles.'),
                               (radial_migration, 'Upgrading Aelo 0.31 to 0.33.1; adding radial tools and fixing dock editing.'),
                               (macos_migration, 'Upgrading Aelo 0.30 to 0.33.1; adding native macOS packaging.'),
                               (workspace_theme_migration, 'Upgrading Aelo 0.29 to 0.33.1; build consistency checked before compilation.'),
                               (spacing_migration, 'Upgrading Aelo 0.28 to 0.33.1; build consistency checked before compilation.'),
                               (installer_ui_migration, 'Upgrading Aelo 0.27 to 0.33.1; build consistency checked before compilation.'),
                               (help_migration, 'Upgrading Aelo 0.26 to 0.33.1; build consistency checked before compilation.'),
                               (assets_migration, 'Upgrading Aelo 0.25 to 0.33.1; build consistency checked before compilation.'),
                               (installer_migration, 'Upgrading Aelo 0.24 to 0.33.1; build consistency checked before compilation.'),
                               (click_migration, 'Upgrading Aelo 0.23 to 0.33.1; build consistency checked before compilation.'),
                               (chrome_migration, 'Upgrading Aelo 0.22 to 0.33.1; build consistency checked before compilation.'),
                               (audio_migration, 'Upgrading Aelo 0.21.1 to 0.33.1; build consistency checked before compilation.'),
                               (compiler_migration, 'Upgrading Aelo 0.21 to 0.33.1; build consistency checked before compilation.'),
                               (identity_migration, 'Upgrading Aelo 0.20 to 0.33.1; build consistency checked before compilation.'),
                               (view_migration, 'Upgrading Aelo 0.19 to 0.33.1; build consistency checked before compilation.'),
                               (inventory_migration, 'Upgrading Aelo 0.18 to 0.33.1; build consistency checked before compilation.'),
                               (overhead_migration, 'Upgrading Aelo 0.17 to 0.33.1; build consistency checked before compilation.'),
                               (shaped_migration, 'Upgrading Aelo 0.16 to 0.33.1; build consistency checked before compilation.'),
                               (themes_migration, 'Upgrading Aelo 0.15 to 0.33.1; build consistency checked before compilation.'),
                               (cinematic_migration, 'Upgrading Aelo 0.14 to 0.33.1; build consistency checked before compilation.'),
                               (dashboard_migration, 'Upgrading Aelo 0.13 to 0.33.1; build consistency checked before compilation.'),
                               (mesh_migration, 'Upgrading Aelo 0.12 to 0.33.1; build consistency checked before compilation.'),
                               (collection_migration, 'Upgrading Aelo 0.11 to 0.33.1; build consistency checked before compilation.'),
                               (icon_migration, 'Upgrading Aelo 0.10.1 to 0.33.1; build consistency checked before compilation.'),
                               (workspace_migration, 'Upgrading Aelo 0.10 to 0.33.1; build consistency checked before compilation.'),
                               (dock_migration, 'Upgrading Aelo 0.9 to 0.33.1; build consistency checked before compilation.'),
                               (login_migration, 'Upgrading Aelo 0.8.2 to 0.33.1; build consistency checked before compilation.'),
                               (polish_migration, 'Upgrading Aelo 0.8.1 to 0.33.1; build consistency checked before compilation.'),
                               (glass_migration, 'Upgrading Aelo 0.8 to 0.33.1; build consistency checked before compilation.'),
                               (chat_migration, 'Upgrading Aelo 0.7/0.7.1 to 0.33.1; build consistency checked before compilation.'),
                               (folder_migration, 'Upgrading Aelo 0.6 to 0.33.1; build consistency checked before compilation.'),
                               (theme_migration, 'Upgrading Aelo 0.5 to 0.33.1; build consistency checked before compilation.'),
                               (floating_migration, 'Upgrading Aelo 0.4 to 0.33.1; build consistency checked before compilation.'),
                               (ao_migration, 'Upgrading Aelo 0.3 to 0.33.1; build consistency checked before compilation.'),
                               (recent_migration, 'Upgrading Aelo 0.2 to 0.33.1; build consistency checked before compilation.'),
                               (migration, 'Upgrading Aelo 0.1 to 0.33.1; build consistency checked before compilation.')):
        # Narrow migrations touch shared files. Verify their whole baseline so
        # an older source cannot silently retain old login/AO/chat/top-bar files.
        if candidate in (uniform_migration, motion_migration, radial_migration, macos_migration, polish_migration, login_migration, dock_migration, workspace_migration, icon_migration, collection_migration, mesh_migration, dashboard_migration, cinematic_migration, themes_migration, shaped_migration, overhead_migration, inventory_migration, view_migration, identity_migration, compiler_migration, audio_migration, chrome_migration, click_migration, installer_migration, assets_migration, help_migration, installer_ui_migration, spacing_migration, workspace_theme_migration):
            key = {uniform_migration: 'upgrade_33_baseline_sha256', motion_migration: 'upgrade_32_baseline_sha256', radial_migration: 'upgrade_31_baseline_sha256', macos_migration: 'upgrade_30_baseline_sha256', workspace_theme_migration: 'upgrade_29_baseline_sha256', spacing_migration: 'upgrade_28_baseline_sha256', installer_ui_migration: 'upgrade_27_baseline_sha256', help_migration: 'upgrade_26_baseline_sha256', assets_migration: 'upgrade_25_baseline_sha256', installer_migration: 'upgrade_24_baseline_sha256', click_migration: 'upgrade_23_baseline_sha256', chrome_migration: 'upgrade_22_baseline_sha256', audio_migration: 'upgrade_211_baseline_sha256', compiler_migration: 'upgrade_21_baseline_sha256', identity_migration: 'upgrade_20_baseline_sha256', view_migration: 'upgrade_19_baseline_sha256', inventory_migration: 'upgrade_18_baseline_sha256', overhead_migration: 'upgrade_17_baseline_sha256', shaped_migration: 'upgrade_16_baseline_sha256', themes_migration: 'upgrade_15_baseline_sha256', cinematic_migration: 'upgrade_14_baseline_sha256', dashboard_migration: 'upgrade_13_baseline_sha256', mesh_migration: 'upgrade_12_baseline_sha256', collection_migration: 'upgrade_11_baseline_sha256', icon_migration: 'upgrade_101_baseline_sha256', login_migration: 'upgrade_082_baseline_sha256', polish_migration: 'upgrade_081_baseline_sha256', dock_migration: 'upgrade_09_baseline_sha256', workspace_migration: 'upgrade_10_baseline_sha256'}[candidate]
            baseline = MANIFEST[key]
            def source_digest(name):
                path = source / name
                if not path.is_file():
                    return None
                data = path.read_bytes()
                if path.suffix in ('.cpp', '.h', '.xml', '.txt', '.py'):
                    data = data.replace(b'\r\n', b'\n')
                return hashlib.sha256(data).hexdigest()
            if any(source_digest(name) != digest for name, digest in baseline.items()
                   if name not in preserved):
                continue
        if accepts(candidate):
            print(message, flush=True)
            run(['git', 'apply', *exclusions, str(candidate)], source)
            return
    raise RuntimeError('Source differs from the supported alpha or has conflicting edits. '
                       'It has not been reset. Keep build-work and share this error, '
                       'or select a separate --work-dir for a clean build.')

def check_viewer_closed(source):
    if os.name != 'nt':
        return
    exe = source / 'build-vc170-64/newview/Release/secondlife-bin.exe'
    if exe.exists():
        try:
            # Probe write access without modifying bytes. Windows locks running images.
            with exe.open('r+b'):
                pass
        except OSError as exc:
            raise RuntimeError('The Aelo executable cannot be replaced. Close Aelo first; '
                               'if necessary, end secondlife-bin.exe in Task Manager, then retry. '
                               'If already closed, check the file permissions. Keep build-work.') from exc

def windows_launcher(source, exe):
    """Wait for the GUI process and keep failed launches visible."""
    workdir = str(source / 'indra/newview').replace('%', '%%')
    executable = str(exe).replace('%', '%%')
    return ('@echo off\nsetlocal\n'
            f'cd /d "{workdir}"\n'
            'if errorlevel 1 (\n  echo Viewer working folder is missing. Build Aelo first.\n  pause\n  exit /b 1\n)\n'
            f'if not exist "{executable}" (\n  echo Viewer executable is missing. Build Aelo first.\n  pause\n  exit /b 1\n)\n'
            f'start "" /wait "{executable}" --channel "Aelo Viewer" --settings settings_aurexa_alpha.xml > "%~dp0aurexa-launch-output.txt" 2>&1\n'
            'set "aurexa_exit=%errorlevel%"\n'
            'if not "%aurexa_exit%"=="0" (\n'
            '  echo Aelo exited with code %aurexa_exit%.\n'
            '  type "%~dp0aurexa-launch-output.txt"\n'
            '  echo Output saved beside this launcher as aurexa-launch-output.txt.\n'
            '  pause\n)\nexit /b %aurexa_exit%\n')

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--work-dir', type=Path)
    parser.add_argument('--prepare-only', action='store_true', help='Download and patch source without compiling.')
    parser.add_argument('--configure-only', action='store_true', help='Generate the Visual Studio build without compiling.')
    rebuild = parser.add_mutually_exclusive_group()
    rebuild.add_argument('--clean-rebuild', action='store_true', help='Recompile all viewer targets while retaining downloaded dependencies.')
    rebuild.add_argument('--incremental', action='store_true', help='Reuse a known build and let MSBuild rebuild changed files and dependencies, including header edits.')
    parser.add_argument('--installer', action='store_true', help='Build an Aurexa-branded Windows setup and matching source archive.')
    parser.add_argument('--jobs', type=int, default=1, help='Concurrent build projects (default: 1 for lower memory use)')
    args = parser.parse_args()
    if args.installer and (args.prepare_only or args.configure_only):
        parser.error('--installer cannot be combined with prepare-only or configure-only')
    if args.jobs < 1:
        parser.error('--jobs must be at least 1')
    if not shutil.which('git'):
        raise RuntimeError('Git is missing. Install Git for Windows, reopen this window, and retry.')
    if os.name != 'nt' and not args.prepare_only:
        raise RuntimeError('This build launcher targets Windows. Use --prepare-only to obtain the source on another OS.')
    nsis = None
    if args.installer:
        from package_aurexa import find_nsis
        nsis = find_nsis(os.environ)
    work = (args.work_dir or default_work_dir('build-work')).expanduser().resolve()
    # Also protect custom --work-dir checkouts shared by different launcher folders.
    with exclusive_build_folder(work):
        build_viewer(args, work, nsis)


def build_viewer(args, work, nsis):
    source, variables = work / 'viewer', work / 'build-variables'
    check_compiler_pdb_available(source)
    checkout(MANIFEST['viewer_url'], MANIFEST['viewer_commit'], source)
    checkout(MANIFEST['variables_url'], MANIFEST['variables_commit'], variables)
    check_viewer_closed(source)
    apply_viewer_patch(source)
    print(f'\nPrepared source: {source}', flush=True)
    if args.prepare_only:
        return
    vswhere = Path(os.environ.get('ProgramFiles(x86)', r'C:\Program Files (x86)')) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    if not vswhere.exists():
        raise RuntimeError('Visual Studio 2022 is missing. Install the Desktop development with C++ workload.')
    installation = run([vswhere, '-latest', '-version', '[17.0,18.0)', '-products', '*', '-requires',
                        'Microsoft.VisualStudio.Component.VC.Tools.x86.x64', '-property', 'installationPath'], capture=True)
    if not installation:
        raise RuntimeError('Visual Studio 2022 C++ tools were not found. Add Desktop development with C++ in Visual Studio Installer.')
    environment = dict(os.environ)
    bash = find_git_bash(environment)
    environment = add_git_bash_to_environment(environment, bash)
    print(f'Using Git Bash: {bash}', flush=True)
    envdir = work / 'python-env'
    python = envdir / 'Scripts/python.exe'
    if not python.exists():
        venv.EnvBuilder(with_pip=True).create(envdir)
    run([python, '-m', 'pip', 'install', 'autobuild==3.10.2', 'cmake==4.4.4', 'llsd==1.2.4'])
    environment.update(AUTOBUILD_VARIABLES_FILE=str(variables / 'variables'),
                       AUTOBUILD_VSVER='170', AUTOBUILD_ADDRSIZE='64',
                       AUTOBUILD_CPU_COUNT=str(args.jobs), AUTOBUILD_WIN_CMAKE_GEN='Visual Studio 17 2022',
                       AUTOBUILD_WIN_VSPLATFORM='x64')
    environment['PATH'] = str(envdir / 'Scripts') + os.pathsep + environment['PATH']
    environment['VIRTUAL_ENV'] = str(envdir)
    # Bound compiler workers and explicitly serialize shared compiler PDB writes.
    environment['_CL_'] = (environment.get('_CL_', '') + ' /MP1 /FS').strip()
    environment['CL_MPCOUNT'] = '1'
    print(f'Build concurrency: {args.jobs} project(s), one compiler worker per project.', flush=True)
    # Fail before compilation if this interpreter cannot run the copy script.
    run([python, '-c',
         'import runpy, sys; import llsd; '
         'runpy.run_path(sys.argv[1], run_name="aurexa_build_probe"); '
         'print("Viewer Python dependency check passed:", sys.executable)',
         source / 'indra/newview/viewer_manifest.py'], source, environment)
    autobuild = envdir / 'Scripts/autobuild.exe'
    flags = ['-DVIEWER_CHANNEL:STRING=Aelo Viewer', '-DINSTALL_PROPRIETARY:BOOL=OFF',
             '-DUSE_KDU:BOOL=OFF', '-DLL_TESTS:BOOL=OFF', '-DPACKAGE:BOOL=OFF',
             '-DUSE_VELOPACK:BOOL=OFF', '-DUNATTENDED:BOOL=OFF',
             *python_cmake_flags(python)]
    run([autobuild, 'configure', '-A', '64', '-c', 'ReleaseOS', '--', *flags], source, environment)
    if args.configure_only:
        print(f'\nOpen {source / "build-vc170-64/SecondLife.sln"} in Visual Studio 2022.')
        return
    exe = build_with_ui_guard(source, environment, envdir / 'Scripts/cmake.exe', autobuild, args.clean_rebuild, args.incremental)
    run([python, source / 'indra/newview/replay_encoder.py', '--platform', 'windows-x86_64',
         '--cache', source / 'build-vc170-64/packages/aelo-replay-cache',
         '--destination', exe.parent / 'aelo-replay'], source, environment)
    if args.installer:
        from package_aurexa import build_installer
        build_installer(ROOT, source, work, python, environment, run, nsis)
    launcher = ROOT / 'START_AUREXA.cmd'
    # The explicit settings filename keeps this alpha's settings separate.
    # PACKAGE=OFF keeps skin/assets in the source tree, like the upstream
    # Visual Studio debugger working directory.
    launcher.write_text(windows_launcher(source, exe), encoding='utf-8')
    print('\nBUILD COMPLETE. Double-click START_AUREXA.cmd.')
    print('After logging in: Inventory toolbar, or Ctrl+I. Folder view: Ctrl+Alt+I.')
    print('This is an unsigned development build. In-world acceptance checks remain required.')

def run_build(root=ROOT):
    try:
        # Acquire before rotating/truncating logs so a rejected second build
        # cannot overwrite the active build's diagnostics.
        with exclusive_build_folder(root, '.aelo-launcher.lock'):
            with build_log(root):
                try:
                    main()
                except (RuntimeError, OSError) as exc:
                    print(f'\nBUILD STOPPED: {exc}\nFull error details are saved in aelo-latest-build.log.\nYour existing viewer installation has not been changed.', file=sys.stderr)
                    return 1
    except (RuntimeError, OSError) as exc:
        print(f'\nBUILD STOPPED: {exc}\nThe existing build log has been preserved.', file=sys.stderr)
        return 1
    return 0


if __name__ == '__main__':
    sys.exit(run_build())
