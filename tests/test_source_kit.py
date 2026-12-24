"""Check the current-source build and distribution format without compilation."""
import build_test_support
import ast
import hashlib
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import zipfile

import build_aurexa as build
import aelo_theme_update as update
import package_aurexa as package
import PREPARE_WINDOWS_REPOSITORY as windows_export

ROOT = Path(__file__).resolve().parents[1]


class SourceKitTests(unittest.TestCase):
    def test_build_tools_use_the_repository_data_root(self):
        self.assertEqual(build.ROOT.resolve(), ROOT.resolve())
        self.assertEqual(Path(build.__file__).resolve().parent, ROOT / 'developer')
        self.assertFalse(list(ROOT.glob('*.py')))

    def test_builder_uses_the_verified_source_update(self):
        tree = ast.parse((ROOT / 'developer/build_aurexa.py').read_text(encoding='utf-8'))
        names = {node.name for node in tree.body if isinstance(node, ast.FunctionDef)}
        self.assertFalse(any(name.startswith('_apply_viewer_patch_') for name in names))
        with patch.object(update, 'apply_upstream_overlay') as apply:
            build.apply_viewer_patch(Path('viewer'))
            apply.assert_called_once_with(
                Path('viewer'), build.ROOT, build.MANIFEST,
                build.MANIFEST['prepared_083_themes_sha256'])

    def test_windows_export_includes_relocated_tools_and_workflow_checks(self):
        exported = set(windows_export.BUILD_FILES)
        self.assertLessEqual({
            'developer/build_aurexa.py', 'developer/package_aurexa.py',
            'developer/aelo_theme_update.py', 'developer/PREPARE_WINDOWS_REPOSITORY.py',
            'developer/README.md', 'tests/build_test_support.py',
            'tests/test_build_guard.py', 'tests/test_source_kit.py',
        }, exported)
        for name in exported:
            self.assertTrue((ROOT / name).is_file(), name)

    def test_lock_describes_only_the_current_source_revision(self):
        manifest = json.loads((ROOT / 'source-lock.json').read_text(encoding='utf-8'))
        self.assertEqual(set(manifest), {
            'aurexa_version', 'viewer_url', 'viewer_commit', 'viewer_release',
            'variables_url', 'variables_commit', 'viewer_upstream_sha256',
            'prepared_083_themes_sha256',
        })
        self.assertLessEqual(set(manifest['viewer_upstream_sha256']),
                             set(manifest['prepared_083_themes_sha256']))

    def test_matching_source_archive_excludes_local_and_legacy_files(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            viewer, kit = root / 'viewer', root / 'kit'
            viewer.mkdir()
            (kit / 'source').mkdir(parents=True)
            (kit / 'docs').mkdir()
            (viewer / 'tracked.cpp').write_text('upstream')
            (viewer / 'current.cpp').write_text('current')
            (viewer / 'private.cpp').write_text('local edit')
            (kit / 'source/current.cpp').write_text('current')
            digest = hashlib.sha256(b'current').hexdigest()
            (kit / 'source-lock.json').write_text(json.dumps({
                'prepared_083_themes_sha256': {'current.cpp': digest},
            }))
            for name in ('developer/build_aurexa.py', 'developer/package_aurexa.py', 'README.md', 'LICENSE'):
                destination_file = kit / name
                destination_file.parent.mkdir(parents=True, exist_ok=True)
                destination_file.write_text('fixture')
            (kit / 'docs/BUILDING.md').write_text('build instructions')
            (kit / '.env').write_text('local configuration')
            (kit / 'private-notes.md').write_text('local notes')
            (kit / 'unused.patch').write_text('retired migration')
            (kit / 'BUILD_INSTALLER.cmd').write_text('retired command shortcut')
            (kit / 'BUILD_MACOS.command').write_text('retired command shortcut')
            destination = root / 'source.zip'
            # retired.cpp is an upstream file this update removed, so it isn't in the folder.
            def listing(command, **_):
                return b'retired.cpp\0' if '--deleted' in command else b'tracked.cpp\0retired.cpp\0'
            with patch.object(package.subprocess, 'check_output', side_effect=listing):
                package.export_source(viewer, kit, destination)
            with zipfile.ZipFile(destination) as archive:
                names = set(archive.namelist())
                self.assertIn('viewer/tracked.cpp', names)
                self.assertIn('viewer/current.cpp', names)
                self.assertIn('build-kit/source/current.cpp', names)
                self.assertIn('build-kit/developer/build_aurexa.py', names)
                self.assertIn('build-kit/developer/package_aurexa.py', names)
                self.assertIn('build-kit/docs/BUILDING.md', names)
                self.assertIn('build-kit/LICENSE', names)
                self.assertNotIn('viewer/private.cpp', names)
                self.assertNotIn('viewer/retired.cpp', names)
                self.assertNotIn('build-kit/.env', names)
                self.assertNotIn('build-kit/private-notes.md', names)
                self.assertFalse(any(name.endswith('.patch') for name in names))
                self.assertFalse(any(name.startswith('build-kit/') and name.endswith(('.cmd', '.command')) for name in names))
                self.assertEqual(len(archive.namelist()), len(names))


if __name__ == '__main__':
    unittest.main()
