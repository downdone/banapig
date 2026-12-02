import json
import os
import sys
import subprocess
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"scripts"))
from collect_test_failures import collect


class FailureCollectionTests(unittest.TestCase):
    def test_only_this_run_selected_outputs_and_malformed_xml(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            old = root / "old.xml"
            old.write_text("<broken>")
            os.utime(old, (10, 10))
            current = root / "current.xml"
            current.write_text('<TestCase><TestFunction name="save"><Incident type="fail"><Description>expected B</Description></Incident></TestFunction></TestCase>')
            broken = root / "broken.xml"
            broken.write_text("<broken>")
            unrelated = root / "unselected.xml"
            unrelated.write_text("<broken>")
            selection = {"tests": [
                {"name": p.stem, "command": ["test", "-o", str(p)+",xml"]}
                for p in (old, current, broken)]}
            messages = collect(selection, root, 100, root/"evidence")
            self.assertEqual(len(messages), 2)
            self.assertIn("current :: save :: expected B", messages)
            self.assertTrue(any("broken :: malformed XML" in item for item in messages))
            self.assertFalse((root/"evidence/old.xml").exists())
            self.assertFalse((root/"evidence/unselected.xml").exists())

    def test_cli_emits_unicode_under_legacy_stdout_encoding(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            xml = root / "current.xml"
            xml.write_text('<TestCase><TestFunction name="页面"><Incident type="fail"><Description>设置 › 启动</Description></Incident></TestFunction></TestCase>', encoding="utf-8")
            selection = root / "selection.json"
            selection.write_text(json.dumps({"tests": [{"name": "UI", "command": ["test", "-o", str(xml)+",xml"]}]}), encoding="utf-8")
            process = subprocess.run([sys.executable, str(Path(__file__).resolve().parents[1]/"scripts/collect_test_failures.py"), str(selection), str(root), "0", str(root/"evidence")], capture_output=True, env={**os.environ, "PYTHONIOENCODING": "gbk"})
            self.assertEqual(process.returncode, 0, process.stderr)
            self.assertIn("设置 › 启动", process.stdout.decode("utf-8"))
            self.assertTrue((root/"evidence/current.xml").exists())
