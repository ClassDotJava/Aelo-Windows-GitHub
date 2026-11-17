"""Guarded Aelo source overlays on the pinned viewer checkout."""
import hashlib
import json
import os
import tempfile
from functools import cache
from pathlib import Path

def digest(path):
    if path.is_symlink():return 'symlink'
    if not path.is_file():return None
    data=path.read_bytes()
    return hashlib.sha256(data if b'\0' in data else data.replace(b'\r\n',b'\n')).hexdigest()


def replace_file(path, data, mode=None):
    path.parent.mkdir(parents=True, exist_ok=True)
    if path.is_file():
        mode = path.stat().st_mode
    with tempfile.NamedTemporaryFile(dir=path.parent, prefix='.aelo-overlay-', delete=False) as stream:
        temporary = Path(stream.name)
    try:
        temporary.write_bytes(data)
        if mode is not None:
            temporary.chmod(mode)
        os.replace(temporary, path)
    finally:
        temporary.unlink(missing_ok=True)


def apply_upstream_overlay(source, root, manifest, target):
    upstream = manifest['viewer_upstream_sha256']
    if not upstream.keys() <= target.keys():
        raise RuntimeError('Aelo source lock contains an upstream path without a payload.')

    # Remember the exact files previously delivered to allow incremental updates
    # on the same upstream revision while protecting local edits.
    revision = manifest['viewer_commit']
    stamp = source / '.git' / 'aelo-source-overlay.json'
    previous = {}
    if stamp.is_file():
        saved = json.loads(stamp.read_text(encoding='utf-8'))
        if saved['viewer_commit'] == revision:
            previous = saved['files']

    @cache
    def is_blocked(parent):
        return parent.is_symlink() or (parent.exists() and not parent.is_dir())

    pending = []
    for name, expected in target.items():
        payload = root / 'source' / name
        if any(is_blocked(parent) for parent in payload.parents) or digest(payload) != expected:
            raise RuntimeError('Aelo source payload checksum mismatch: ' + name)
        path = source / name
        current = digest(path)
        allowed = (upstream.get(name), previous.get(name, upstream.get(name)), expected)
        if (any(is_blocked(parent) for parent in path.parents)
                or (path.exists() and not path.is_file()) or current not in allowed):
            raise RuntimeError('Conflicting Aelo source: ' + name + '. Keep build-work; no files overwritten.')
        if current != expected:
            pending.append((path, payload, expected))

    for path, payload, expected in pending:
        replace_file(path, payload.read_bytes(), payload.stat().st_mode)
        if digest(path) != expected:
            raise RuntimeError('Aelo source verification failed: ' + str(path))
    if previous != target:
        updated = {'viewer_commit': revision, 'files': target}
        replace_file(stamp, (json.dumps(updated, sort_keys=True) + '\n').encode('utf-8'))
    print(f"Aelo source prepared on Second Life {manifest['viewer_release']} ({len(pending)} files updated).")


def apply(source,root,manifest,prepare_base):
    source=Path(source).resolve();root=Path(root).resolve()
    target=manifest['prepared_083_themes_sha256']
    if 'viewer_upstream_sha256' in manifest:
        return apply_upstream_overlay(source, root, manifest, target)
    changes=manifest['theme_083_overlay']
    # Validate all delivered payload before touching the build checkout.
    for name in changes:
        if digest(root/'source'/name)!=target[name]:
            raise RuntimeError('Theme payload checksum mismatch: '+name)
    if all(name.endswith('/aurexa_audio/soft-pop.wav') or digest(source/name)==value for name,value in target.items()):
        print('Aelo 0.83 theme source already prepared.');return
    base=manifest['prepared_0830_sha256']
    unchanged={name:value for name,value in base.items() if name not in changes}
    if not all(name.endswith('/aurexa_audio/soft-pop.wav') or digest(source/name)==value for name,value in unchanged.items()):
        prepare_base(source)
    # Permit restart after interrupted copying, but reject every conflicting edit.
    previous=manifest.get('theme_083_previous_sha256',{})
    for name,old in changes.items():
        path=source/name
        allowed=(old,target[name],*previous.get(name,[]))
        if any(parent.is_symlink() for parent in path.parents) or digest(path) not in allowed:
            raise RuntimeError('Conflicting theme source: '+name+'. Keep build-work; no theme files overwritten.')
    for name,value in unchanged.items():
        if not name.endswith('/aurexa_audio/soft-pop.wav') and digest(source/name)!=value:
            raise RuntimeError('Unexpected 0.83 baseline file: '+name)
    for name in changes:
        path=source/name
        if digest(path)==target[name]:continue
        replace_file(path, (root/'source'/name).read_bytes())
    if not all(name.endswith('/aurexa_audio/soft-pop.wav') or digest(source/name)==value for name,value in target.items()):
        raise RuntimeError('Theme source verification failed; keep build-work.')
    print('Aelo 0.83 Modern, Cozy Breeze and Dreem source prepared.')
