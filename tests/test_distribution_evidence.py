import importlib.util
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch
import contextlib
import io
import json
import subprocess

spec = importlib.util.spec_from_file_location("evidence", Path(__file__).parents[1] / "scripts/distribution_evidence.py")
evidence = importlib.util.module_from_spec(spec)
spec.loader.exec_module(evidence)


class DistributionEvidenceTests(unittest.TestCase):
    def selected_fixture(self, root):
        build = root / 'build/test'
        (build / 'bin').mkdir(parents=True)
        (build / 'CTestTestfile.cmake').write_text('# fixture')
        binary = build / 'bin/selected.exe'
        binary.write_bytes(b'first')
        metadata = {'tests': [{'name': 'selected', 'command': [str(binary), '--isolated'],
                               'properties': [{'name': 'ENVIRONMENT', 'value': ['MODE=safe']}]}]}
        return binary, metadata

    def test_selected_test_binary_and_command_changes_invalidate(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary, metadata = self.selected_fixture(root)
            with patch('subprocess.run', side_effect=lambda *a, **k: subprocess.CompletedProcess(a, 0, json.dumps(metadata), '')):
                first = evidence.identity(root, 'test', '^selected$')
                binary.write_bytes(b'replacement')
                second = evidence.identity(root, 'test', '^selected$')
                self.assertNotEqual(first, second)
                (binary.parent / 'unselected.exe').write_bytes(b'unrelated')
                self.assertEqual(second, evidence.identity(root, 'test', '^selected$'))
                metadata['tests'][0]['properties'][0]['value'] = ['MODE=other']
                self.assertNotEqual(second, evidence.identity(root, 'test', '^selected$'))

    def test_qt_plugin_changes_invalidate(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build = root / 'build/test'
            build.mkdir(parents=True)
            qt = root / 'qt'
            (qt / 'lib/cmake/Qt6').mkdir(parents=True)
            plugin = qt / 'plugins/platforms/qwindows.dll'
            plugin.parent.mkdir(parents=True)
            plugin.write_bytes(b'first')
            (build / 'CMakeCache.txt').write_text(f'Qt6_DIR:PATH={qt / "lib/cmake/Qt6"}\n')
            first = evidence.identity(root, 'test', 'unit')
            plugin.write_bytes(b'replaced')
            self.assertNotEqual(first, evidence.identity(root, 'test', 'unit'))

    def test_missing_test_binary_cannot_grant_a_receipt(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            binary, metadata = self.selected_fixture(root)
            binary.unlink()
            with patch('subprocess.run', side_effect=lambda *a, **k: subprocess.CompletedProcess(a, 0, json.dumps(metadata), '')):
                key = evidence.identity(root, 'test', '^selected$')
                with patch.object(evidence, 'ROOT', root), patch('sys.argv', ['evidence', 'record', '--preset', 'test', '--selection', '^selected$', '--expected-identity', key]):
                    with self.assertRaises(ValueError):
                        evidence.main()

    def test_receipt_round_trip_and_legacy_schema_rejection(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            _, metadata = self.selected_fixture(root)
            with patch('subprocess.run', side_effect=lambda *a, **k: subprocess.CompletedProcess(a, 0, json.dumps(metadata), '')), patch.object(evidence, 'ROOT', root):
                key = evidence.identity(root, 'test', '^selected$')
                arguments = ['evidence', 'record', '--preset', 'test', '--selection', '^selected$', '--expected-identity', key]
                with patch('sys.argv', arguments):
                    evidence.main()
                for legacy in (False, True):
                    if legacy:
                        path = root / f'build/distribution-evidence/{key}.json'
                        receipt = json.loads(path.read_text())
                        receipt['schema'] = 1
                        path.write_text(json.dumps(receipt))
                    output = io.StringIO()
                    with patch('sys.argv', ['evidence', 'query', '--preset', 'test', '--selection', '^selected$']), contextlib.redirect_stdout(output):
                        evidence.main()
                    self.assertEqual(output.getvalue().strip(), 'missing' if legacy else 'verified')

    def test_discovery_failure_cannot_be_recorded(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            self.selected_fixture(root)
            for response in ('{', '{"tests": []}', '{"tests": [{"name": "broken"}]}'):
                with patch('subprocess.run', return_value=subprocess.CompletedProcess([], 0, response, '')), patch.object(evidence, 'ROOT', root):
                    key = evidence.identity(root, 'test', '^selected$')
                    with patch('sys.argv', ['evidence', 'record', '--preset', 'test', '--selection', '^selected$', '--expected-identity', key]):
                        with self.assertRaises(ValueError):
                            evidence.main()

    def test_changed_inputs_cannot_be_recorded_as_verified(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src").mkdir()
            source = root / "src/unit.cpp"
            source.write_text("before")
            before = evidence.identity(root, "test", "unit")
            source.write_text("after")
            with patch.object(evidence, "ROOT", root), patch("sys.argv", ["evidence", "record", "--preset", "test", "--selection", "unit", "--expected-identity", before]):
                with self.assertRaises(ValueError):
                    evidence.main()
            self.assertFalse((root / "build/distribution-evidence").exists())

    def test_foreign_or_damaged_receipts_never_grant_reuse(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            key = evidence.identity(root, "test", "unit")
            receipt = root / f"build/distribution-evidence/{key}.json"
            receipt.parent.mkdir(parents=True)
            for contents in ["{", "[]", "null", json.dumps({"passed": True}), json.dumps({"schema": 1, "identity": key, "selection": "other", "passed": True})]:
                receipt.write_text(contents)
                output = io.StringIO()
                with patch.object(evidence, "ROOT", root), patch("sys.argv", ["evidence", "query", "--preset", "test", "--selection", "unit"]), contextlib.redirect_stdout(output):
                    evidence.main()
                self.assertEqual(output.getvalue().strip(), "missing")

    def test_docs_do_not_invalidate_but_source_and_selection_do(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "src").mkdir()
            source = root / "src/unit.cpp"
            source.write_text("first")
            initial = evidence.identity(root, "test", "unit")
            (root / "docs").mkdir()
            (root / "docs/readme.md").write_text("explanation")
            self.assertEqual(initial, evidence.identity(root, "test", "unit"))
            self.assertNotEqual(initial, evidence.identity(root, "test", "integration"))
            source.write_text("changed")
            self.assertNotEqual(initial, evidence.identity(root, "test", "unit"))

    def test_workflow_changes_invalidate_release_tool_evidence(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            workflow = root / '.github/workflows/windows.yml'
            workflow.parent.mkdir(parents=True)
            workflow.write_text('before')
            first = evidence.identity(root, 'test', '^release_tools$')
            workflow.write_text('after')
            self.assertNotEqual(first, evidence.identity(root, 'test', '^release_tools$'))

    def test_replaced_compiler_and_runtime_invalidate_same_cache_paths(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            build = root / "build/test"
            build.mkdir(parents=True)
            compiler = root / "compiler.exe"
            compiler.write_bytes(b"compiler-one")
            qt = root / "qt"
            (qt / "lib/cmake/Qt6").mkdir(parents=True)
            (qt / "bin").mkdir()
            runtime = qt / "bin/Qt6Core.dll"
            runtime.write_bytes(b"qt-one")
            (build / "CMakeCache.txt").write_text(f"CMAKE_CXX_COMPILER:FILEPATH={compiler}\nQt6_DIR:PATH={qt / 'lib/cmake/Qt6'}\n")
            first = evidence.identity(root, "test", "unit")
            compiler.write_bytes(b"compiler-two")
            second = evidence.identity(root, "test", "unit")
            self.assertNotEqual(first, second)
            runtime.write_bytes(b"qt-two")
            self.assertNotEqual(second, evidence.identity(root, "test", "unit"))

    def test_binary_and_core_replacements_invalidate(self):
        with tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            (root / "build/test/bin").mkdir(parents=True)
            (root / "cores").mkdir()
            gui = root / "build/test/bin/Banapig.exe"
            gui.write_bytes(b"gui")
            first = evidence.identity(root, "test", "unit")
            gui.write_bytes(b"replacement")
            second = evidence.identity(root, "test", "unit")
            self.assertNotEqual(first, second)
            (root / "cores/mihomo.exe").write_bytes(b"core")
            self.assertNotEqual(second, evidence.identity(root, "test", "unit"))
            third = evidence.identity(root, "test", "unit")
            (root / "build/test/bin/BanapigUpdater.exe").write_bytes(b"updater")
            self.assertNotEqual(third, evidence.identity(root, "test", "unit"))


if __name__ == "__main__":
    unittest.main()
