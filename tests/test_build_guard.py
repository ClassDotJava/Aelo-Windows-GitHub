"""Run with Python's standard library; mocks compilation, not a Windows build."""
import build_test_support
import importlib.util
import json
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
SPEC = importlib.util.spec_from_file_location('aurexa_build', ROOT / 'developer/build_aurexa.py')
build = importlib.util.module_from_spec(SPEC)
SPEC.loader.exec_module(build)


class BuildGuardTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.source = Path(self.temp.name) / 'viewer'
        self.header = self.source / 'indra/llui/llbutton.h'
        self.header.parent.mkdir(parents=True)
        self.header.write_bytes(b'struct Params { bool floating; };\n')
        common = self.source / 'indra/llcommon/llinitparam.h'
        common.parent.mkdir(parents=True)
        common.write_text('struct Block {};\n')
        self.build_dir = self.source / 'build-vc170-64'
        self.exe = self.build_dir / 'newview/Release/secondlife-bin.exe'
        self.exe.parent.mkdir(parents=True)
        self.stamp = self.build_dir / 'aurexa-ui-build.json'
        self.package = self.build_dir / 'packages/preserved.dat'
        self.package.parent.mkdir()
        self.package.write_bytes(b'downloaded dependency')
        self.calls = []

    def fake_run(self, args, cwd, env):
        self.calls.append(args)
        self.assertEqual(cwd, self.source)
        # An incomplete stamp must already exist when either build tool runs.
        self.assertFalse(json.loads(self.stamp.read_text())['complete'])
        if args[0] == 'autobuild':
            self.exe.write_bytes(b'new viewer')

    def compile(self, force=False, incremental=False):
        with patch.object(build, 'run', side_effect=self.fake_run):
            return build.build_with_ui_guard(self.source, {}, 'cmake', 'autobuild', force, incremental)

    def test_missing_stamp_cleans_once_then_incremental(self):
        self.assertEqual(self.compile(), self.exe)
        self.assertEqual(len(self.calls), 2)
        self.assertEqual(self.calls[0][-2:], ['--target', 'clean'])
        self.assertTrue(json.loads(self.stamp.read_text())['complete'])
        self.calls.clear()
        self.compile()
        self.assertEqual([c[0] for c in self.calls], ['autobuild'])
        self.assertEqual(self.package.read_bytes(), b'downloaded dependency')

    def test_changed_header_requires_clean(self):
        self.compile()
        self.calls.clear()
        self.header.write_text('struct Params { bool floating; int color; };\n')
        self.compile()
        self.assertEqual([c[0] for c in self.calls], ['cmake', 'autobuild'])

    def test_camera_state_header_requires_consistent_rebuild(self):
        camera = self.source / 'indra/newview/llagentcamera.h'
        camera.parent.mkdir(parents=True)
        camera.write_text('struct Camera { float roll; };\n')
        self.compile()
        self.calls.clear()
        camera.write_text('struct Camera { float roll; int mode; };\n')
        self.compile()
        self.assertEqual([c[0] for c in self.calls], ['cmake', 'autobuild'])

    def test_explicit_repair_cleans_even_matching_headers(self):
        self.compile()
        self.calls.clear()
        self.compile(force=True)
        self.assertEqual([c[0] for c in self.calls], ['cmake', 'autobuild'])

    def test_photo_and_bulk_shared_layouts_invalidate_fingerprint(self):
        folder=self.source/'indra/newview';folder.mkdir(parents=True)
        for name in ('llaelophotostudio.h','llfloatermodelpreview.h','llaelobulkmesh.h'):
            with self.subTest(header=name):
                before=build.ui_build_fingerprint(self.source)
                (folder/name).write_text('struct Floater { int revision; };\n',encoding='utf-8')
                self.assertNotEqual(before,build.ui_build_fingerprint(self.source))
                (folder/name).unlink()
                self.assertEqual(before,build.ui_build_fingerprint(self.source))

    def test_line_endings_dont_trigger_clean(self):
        first = build.ui_build_fingerprint(self.source)
        self.header.write_bytes(self.header.read_bytes().replace(b'\n', b'\r\n'))
        self.assertEqual(first, build.ui_build_fingerprint(self.source))

    def test_added_removed_ui_header_changes_fingerprint(self):
        first = build.ui_build_fingerprint(self.source)
        extra = self.header.parent / 'llnewcontrol.h'
        extra.write_text('struct Control {};\n')
        self.assertNotEqual(first, build.ui_build_fingerprint(self.source))
        extra.unlink()
        self.assertEqual(first, build.ui_build_fingerprint(self.source))

    def test_invalid_stamp_requires_clean(self):
        fingerprint = build.ui_build_fingerprint(self.source)
        for content in ['broken json', 'null', '[]', '{}', '{"complete":false}']:
            self.stamp.write_text(content)
            self.assertTrue(build.needs_ui_rebuild(self.stamp, fingerprint))

    def test_build_failure_keeps_incomplete_stamp_and_retry_resumes(self):
        self.compile()
        with patch.object(build, 'run', side_effect=RuntimeError('build failed')):
            with self.assertRaisesRegex(RuntimeError, 'build failed'):
                build.build_with_ui_guard(self.source, {}, 'cmake', 'autobuild')
        self.assertFalse(json.loads(self.stamp.read_text())['complete'])
        self.calls.clear()
        self.compile()
        self.assertEqual([c[0] for c in self.calls], ['autobuild'])

    def test_incremental_header_edit_uses_dependency_build_without_clean(self):
        self.compile();self.calls.clear()
        self.header.write_text('struct Params { bool floating; int new_field; };\n')
        self.compile(incremental=True)
        self.assertEqual([c[0] for c in self.calls], ['autobuild'])

    def test_incremental_without_known_state_still_cleans_once(self):
        self.compile(incremental=True)
        self.assertEqual([c[0] for c in self.calls], ['cmake', 'autobuild'])

    def test_failed_clean_is_not_resumable_as_a_compile(self):
        with patch.object(build,'run',side_effect=RuntimeError('clean failed')):
            with self.assertRaises(RuntimeError):
                build.build_with_ui_guard(self.source,{},'cmake','autobuild',incremental=True)
        self.assertNotEqual(json.loads(self.stamp.read_text())['stage'],'compiling')
        self.assertTrue(build.needs_ui_rebuild(self.stamp,build.ui_build_fingerprint(self.source),incremental=True))

    def test_failed_clean_never_runs_build(self):
        with patch.object(build, 'run', side_effect=RuntimeError('clean failed')) as run:
            with self.assertRaisesRegex(RuntimeError, 'clean failed'):
                build.build_with_ui_guard(self.source, {}, 'cmake', 'autobuild')
        self.assertEqual(run.call_count, 1)
        self.assertFalse(json.loads(self.stamp.read_text())['complete'])

    def test_interruption_keeps_incomplete_stamp(self):
        with patch.object(build, 'run', side_effect=KeyboardInterrupt):
            with self.assertRaises(KeyboardInterrupt):
                build.build_with_ui_guard(self.source, {}, 'cmake', 'autobuild')
        self.assertFalse(json.loads(self.stamp.read_text())['complete'])
        self.assertTrue(build.needs_ui_rebuild(self.stamp, build.ui_build_fingerprint(self.source)))

    def test_missing_executable_not_marked_successful(self):
        with patch.object(build, 'run', return_value=''):
            with self.assertRaisesRegex(RuntimeError, 'executable was not found'):
                build.build_with_ui_guard(self.source, {}, 'cmake', 'autobuild')
        self.assertFalse(json.loads(self.stamp.read_text())['complete'])

    def test_missing_headers_stops_before_build(self):
        self.header.unlink()
        with patch.object(build, 'run') as run:
            with self.assertRaisesRegex(RuntimeError, 'headers are missing'):
                build.build_with_ui_guard(self.source, {}, 'cmake', 'autobuild')
        run.assert_not_called()


if __name__ == '__main__':
    unittest.main()
