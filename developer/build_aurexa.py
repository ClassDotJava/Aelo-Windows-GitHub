#!/usr/bin/env python3
"""Build and package Aelo Viewer against its pinned upstream revision."""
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

ROOT = Path(__file__).resolve().parents[1]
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
                       'from https://git-scm.com/download/win, then rerun python developer/build_aurexa.py. '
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


def apply_viewer_patch(source):
    """Apply the verified source files for the pinned viewer revision."""
    from aelo_theme_update import apply_upstream_overlay
    apply_upstream_overlay(source, ROOT, MANIFEST, MANIFEST['prepared_083_themes_sha256'])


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
    parser.add_argument('--rust-renderer', action='store_true', help='Include the experimental Rust geometry preview; requires Rust. OpenGL remains active.')
    rebuild = parser.add_mutually_exclusive_group()
    rebuild.add_argument('--clean-rebuild', action='store_true', help='Recompile all viewer targets while retaining downloaded dependencies.')
    rebuild.add_argument('--incremental', action='store_true', help='Reuse a known build and let MSBuild rebuild changed files and dependencies, including header edits.')
    parser.add_argument('--installer', action='store_true', help='Build an Aurexa-branded Windows setup and matching source archive.')
    parser.add_argument('--jobs', type=int, default=1, help='Concurrent build projects (default: 1 for lower memory use)')
    parser.add_argument('--compilers', type=int, default=0,
                        help='Files compiled at once (default: picked from this PC\'s memory, about 2 GB each)')
    parser.add_argument('--quick-installer', action='store_true',
                        help='Like --installer, with faster, lighter compression: for testing, not public releases')
    args = parser.parse_args()
    if args.installer and (args.prepare_only or args.configure_only):
        parser.error('--installer cannot be combined with prepare-only or configure-only')
    if args.quick_installer:
        args.installer = True
    if args.compilers < 0:
        parser.error('--compilers must be 0 (automatic) or more')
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


def rust_renderer_environment(environment, enabled=False):
    """Use an existing Rust toolchain only for explicitly opted-in builds."""
    result = dict(environment)
    if not enabled or shutil.which('cargo', path=result.get('PATH', '')):
        return result
    isolated = ROOT / 'build-work' / 'rust-renderer-validation'
    cargo = isolated / 'cargo' / 'bin' / ('cargo.exe' if os.name == 'nt' else 'cargo')
    if not cargo.is_file():
        raise RuntimeError('The optional Rust renderer needs Cargo on PATH. Install Rust, or build without --rust-renderer to use OpenGL.')
    result['CARGO_HOME'] = str(isolated / 'cargo')
    result['RUSTUP_HOME'] = str(isolated / 'rustup')
    result['PATH'] = str(cargo.parent) + os.pathsep + result.get('PATH', '')
    return result


def compiler_workers():
    """Files to compile at once: every core if memory allows, keeping ~3 GB for
    Windows and ~2 GB per compiler. Falls back to 1 when memory is unknown."""
    cores = os.cpu_count() or 1
    try:
        import ctypes
        class Status(ctypes.Structure):
            _fields_ = [('length', ctypes.c_ulong), ('load', ctypes.c_ulong), ('total', ctypes.c_ulonglong),
                        ('free', ctypes.c_ulonglong), ('page_total', ctypes.c_ulonglong), ('page_free', ctypes.c_ulonglong),
                        ('virtual_total', ctypes.c_ulonglong), ('virtual_free', ctypes.c_ulonglong), ('extended', ctypes.c_ulonglong)]
        status = Status(); status.length = ctypes.sizeof(Status)
        if not ctypes.windll.kernel32.GlobalMemoryStatusEx(ctypes.byref(status)):
            return 1
        gigabytes = status.total / (1 << 30)
    except (AttributeError, OSError):
        return 1
    return max(1, min(cores, int((gigabytes - 3) // 2)))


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
    environment = rust_renderer_environment(os.environ, args.rust_renderer)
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
    # Compile several files at once, bounded by memory (big viewer files need
    # about 2 GB each), and explicitly serialize shared compiler PDB writes.
    compilers = args.compilers or compiler_workers()
    environment['_CL_'] = (environment.get('_CL_', '') + ' /MP' + str(compilers) + ' /FS').strip()
    environment['CL_MPCOUNT'] = str(compilers)
    print(f'Build concurrency: {args.jobs} project(s), {compilers} file(s) compiled at once.', flush=True)
    # Fail before compilation if this interpreter cannot run the copy script.
    run([python, '-c',
         'import runpy, sys; import llsd; '
         'runpy.run_path(sys.argv[1], run_name="aurexa_build_probe"); '
         'print("Viewer Python dependency check passed:", sys.executable)',
         source / 'indra/newview/viewer_manifest.py'], source, environment)
    autobuild = envdir / 'Scripts/autobuild.exe'
    flags = ['-DVIEWER_CHANNEL:STRING=Aelo Viewer', '-DINSTALL_PROPRIETARY:BOOL=OFF',
             '-DAELO_RUST_RENDERER:BOOL=' + ('ON' if args.rust_renderer else 'OFF'),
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
        build_installer(ROOT, source, work, python, environment, run, nsis, quick=args.quick_installer)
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
