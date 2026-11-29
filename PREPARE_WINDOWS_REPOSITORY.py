#!/usr/bin/env python3
"""Export the pinned Aelo Windows source and build workflow to a new repository folder."""

import argparse
import hashlib
import json
import re
import shutil
from pathlib import Path

from aelo_theme_update import digest


ROOT = Path(__file__).resolve().parent
BUILD_FILES = (
    'source-lock.json', 'build_aurexa.py', 'aelo_theme_update.py', 'package_aurexa.py',
    'BUILD_AELO.cmd', 'BUILD_AELO_INCREMENTAL.cmd', 'BUILD_AUREXA.cmd', 'BUILD_INSTALLER.cmd',
    'DISTRIBUTE_AUREXA_0_25.txt', 'LICENSE', '.gitignore', '.gitattributes',
    # export_source() includes these instructions in every matching source ZIP.
    'LOGIN_ASSETS_FIX_0_26.txt', 'BEGINNER_HELP_0_27.txt', 'INSTALLER_UI_FIX_0_28.txt',
    'UI_SPACING_FIX_0_29.txt', 'LIFE_AND_DESKTOP_0_30.txt', 'RADIAL_TOOLS_0_32.txt',
    'CAMERA_AND_SPARKLES_0_33.txt',
    'CHANGELOG.md', 'AELO_FEATURE_HISTORY.md', 'AELO_VIEWER_DIRECTORY.md',
    'tests/test_build_guard.py',
)
WORKFLOW = '.github/workflows/build-windows.yml'
TEMPLATE = 'design/windows-github/build-windows.yml'


def checked_file(root, name):
    relative = Path(name)
    if relative.is_absolute() or relative.drive or '..' in relative.parts or ':' in name:
        raise RuntimeError(f'Invalid kit path: {name}')
    path = root / relative
    if not path.is_file() or path.is_symlink() or any(parent.is_symlink() for parent in path.parents):
        raise RuntimeError(f'Missing or linked kit file: {name}')
    if path.stat().st_size >= 100 * 1024**2:
        raise RuntimeError(f'File is too large for a normal GitHub commit: {name}')
    return path


def validate(root, workflow):
    for name in (*BUILD_FILES, workflow, Path(__file__).name):
        checked_file(root, name)
    manifest = json.loads((root / 'source-lock.json').read_text(encoding='utf-8'))
    payload = manifest['prepared_083_themes_sha256']
    if len({name.casefold() for name in payload}) != len(payload):
        raise RuntimeError('The locked source has Windows filename collisions.')
    source_files = []
    for name, expected in payload.items():
        relative = f'source/{name}'
        if digest(checked_file(root, relative)) != expected:
            raise RuntimeError(f'Aelo source payload checksum mismatch: {name}')
        source_files.append(relative)

    patch_hashes = {value for key, value in manifest.items()
                    if key.endswith('patch_sha256') and isinstance(value, str)}
    builder = (root / 'build_aurexa.py').read_text(encoding='utf-8')
    patches = sorted(set(re.findall(r'''['"]([^'"\n]+\.patch)['"]''', builder)))
    for name in patches:
        with checked_file(root, name).open('rb') as patch:
            actual = hashlib.file_digest(patch, 'sha256').hexdigest()
        if actual not in patch_hashes:
            raise RuntimeError(f'Missing or changed build patch: {name}')
    print(f'Validated {len(source_files)} locked files and {len(patches)} build patches.', flush=True)
    return (*BUILD_FILES, Path(__file__).name, *source_files, *patches)


def prepare(destination):
    destination = destination.resolve()
    if destination == ROOT or destination.is_relative_to(ROOT) or destination.exists():
        raise RuntimeError('Choose a new folder outside this kit.')
    files = validate(ROOT, TEMPLATE)
    readme = checked_file(ROOT, 'design/windows-github/README.md')
    destination.mkdir(parents=True)
    for name in files:
        target = destination / name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(ROOT / name, target)
    workflow = destination / WORKFLOW
    workflow.parent.mkdir(parents=True)
    shutil.copy2(ROOT / TEMPLATE, workflow)
    shutil.copy2(readme, destination / 'README.md')
    print(f'Windows repository ready at {destination}')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    operation = parser.add_mutually_exclusive_group(required=True)
    operation.add_argument('--destination', type=Path)
    operation.add_argument('--validate-only', action='store_true')
    args = parser.parse_args()
    try:
        if args.validate_only:
            validate(ROOT, WORKFLOW if (ROOT / WORKFLOW).is_file() else TEMPLATE)
        else:
            prepare(args.destination)
    except (OSError, ValueError, KeyError, RuntimeError) as error:
        parser.exit(1, f'Stopped: {error}\n')
