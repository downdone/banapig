import json
import os
import sys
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
