import contextlib
import hashlib
import io
import json
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import check_visual_manifest


VERSION = "0.1.19"
TAG = "v0.1.19"
COMMIT = "a" * 40
PORTABLE_SHA = "b" * 64
EXE_SHA = "c" * 64
SCREENSHOT = "docs/releases/visual/screenshots/0.1.19/home.png"


def manifest_data(root):
    screenshot = root / SCREENSHOT
    screenshot.parent.mkdir(parents=True, exist_ok=True)
    screenshot.write_bytes(b"fake png bytes for the visual sign-off fixture\n")
    return {
        "version": VERSION,
        "tag": TAG,
        "commit": COMMIT,
        "portable_sha256": PORTABLE_SHA,
        "exe_sha256": EXE_SHA,
        "generated_by": "build-run-20261211",
        "signed_by": "Human Reviewer",
        "role": "visual-reviewer",
        "date": "2026-12-11",
        "conclusion": "accept",
        "expires_at": "2027-02-01",
        "screenshots": [
            {
                "path": SCREENSHOT,
                "sha256": hashlib.sha256(screenshot.read_bytes()).hexdigest(),
            }
        ],
    }


class VisualManifestTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.visual = self.root / "docs" / "releases" / "visual"
        self.visual.mkdir(parents=True)
        self.manifest_path = self.visual / f"{VERSION}.json"
        self.data = manifest_data(self.root)
        self.manifest_path.write_text(json.dumps(self.data, indent=2), encoding="utf-8")

    def tearDown(self):
        self.temporary.cleanup()

    def check(self, **overrides):
        arguments = dict(
            version=VERSION,
            tag=TAG,
            commit=COMMIT,
            portable_sha256=PORTABLE_SHA,
            exe_sha256=EXE_SHA,
            root=self.root,
            now=check_visual_manifest.date(2026, 12, 12),
        )
        arguments.update(overrides)
        return check_visual_manifest.check_manifest(self.manifest_path, **arguments)

    def argv(self, **overrides):
        values = {
            "--version": VERSION,
            "--tag": TAG,
            "--commit": COMMIT,
            "--portable-sha256": PORTABLE_SHA,
            "--exe-sha256": EXE_SHA,
            "--root": str(self.root),
            "--now": "2026-12-12",
        }
        values.update(overrides)
        result = []
        for key, value in values.items():
            result.extend([key, value])
        return result

    def test_valid_manifest_is_accepted_and_counted(self):
        self.assertEqual(self.check(), "accept")
        count = check_visual_manifest.validate_manifest(
            self.data,
            version=VERSION,
            tag=TAG,
            commit=COMMIT,
            portable_sha256=PORTABLE_SHA,
            exe_sha256=EXE_SHA,
            root=self.root,
            now=check_visual_manifest.date(2026, 12, 12),
        )
        self.assertEqual(count, 1)
        with contextlib.redirect_stdout(io.StringIO()) as output:
            self.assertEqual(check_visual_manifest.main(self.argv()), 0)
        self.assertIn("verified", output.getvalue())
        self.assertIn("1 screenshots", output.getvalue())

    def test_signer_must_differ_from_producer(self):
        self.data["signed_by"] = self.data["generated_by"]
        self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(check_visual_manifest.main(self.argv()), 3)
        self.assertIn("signer equals producer", error.getvalue())

        self.data["signed_by"] = self.data["generated_by"].upper()
        self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")
        with self.assertRaisesRegex(check_visual_manifest.VisualError, "signer equals producer"):
            self.check()

    def test_expired_manifest_is_rejected(self):
        self.data["date"] = "2026-10-01"
        self.data["expires_at"] = "2026-12-01"
        self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(check_visual_manifest.main(self.argv()), 3)
        self.assertIn("expired", error.getvalue())

    def test_expiry_window_is_at_most_ninety_days(self):
        self.data["expires_at"] = "2027-03-20"
        self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")
        with self.assertRaisesRegex(check_visual_manifest.VisualError, "90 days"):
            self.check()

    def test_expiry_must_be_after_signing_date(self):
        self.data["expires_at"] = self.data["date"]
        self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")
        with self.assertRaisesRegex(check_visual_manifest.VisualError, "after date"):
            self.check()

    def test_artifact_hash_must_match_cli_arguments(self):
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(
                check_visual_manifest.main(self.argv(**{"--portable-sha256": "d" * 64})), 3
            )
        self.assertIn("portable_sha256 mismatch", error.getvalue())
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(
                check_visual_manifest.main(self.argv(**{"--exe-sha256": "e" * 64})), 3
            )
        self.assertIn("exe_sha256 mismatch", error.getvalue())

    def test_manifest_commit_version_and_tag_must_match(self):
        for field, value, message in (
            ("commit", "f" * 40, "commit mismatch"),
            ("version", "0.1.20", "version mismatch"),
            ("tag", "v0.1.20", "tag mismatch"),
        ):
            with self.subTest(field=field):
                original = self.data[field]
                self.data[field] = value
                self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")
                with self.assertRaisesRegex(check_visual_manifest.VisualError, message):
                    self.check()
                self.data[field] = original
                self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")

    def test_screenshot_hash_and_existence_are_checked(self):
        screenshot = self.root / SCREENSHOT
        screenshot.write_bytes(b"changed after signing\n")
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(check_visual_manifest.main(self.argv()), 3)
        self.assertIn("screenshot hash mismatch", error.getvalue())

        screenshot.unlink()
        with self.assertRaisesRegex(check_visual_manifest.VisualError, "screenshot missing"):
            self.check()

    def test_role_conclusion_and_required_fields_are_checked(self):
        cases = (
            ("role", "reviewer", "role must be visual-reviewer"),
            ("conclusion", "maybe", "conclusion must be accept or reject"),
            ("signed_by", "", "lacks signed_by"),
            ("screenshots", [], "no screenshots"),
            ("date", "not-a-date", "not an ISO date"),
        )
        for field, value, message in cases:
            with self.subTest(field=field):
                original = self.data[field]
                self.data[field] = value
                self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")
                with self.assertRaisesRegex(check_visual_manifest.VisualError, message):
                    self.check()
                self.data[field] = original
                self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")

    def test_reject_conclusion_blocks_release(self):
        self.data["conclusion"] = "reject"
        self.manifest_path.write_text(json.dumps(self.data), encoding="utf-8")
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(check_visual_manifest.main(self.argv()), 3)
        self.assertIn("conclusion is reject", error.getvalue())

    def test_template_is_skipped_but_never_satisfies_the_gate(self):
        template = self.visual / f"{VERSION}.template.json"
        template.write_text("{ this is deliberately not a signed manifest }", encoding="utf-8")
        self.assertEqual(
            check_visual_manifest.check_manifest(
                template,
                version=VERSION,
                tag=TAG,
                commit=COMMIT,
                portable_sha256=PORTABLE_SHA,
                exe_sha256=EXE_SHA,
                root=self.root,
                now=check_visual_manifest.date(2026, 12, 12),
            ),
            "template",
        )
        with contextlib.redirect_stdout(io.StringIO()) as output:
            self.assertEqual(
                check_visual_manifest.main(
                    self.argv(**{"--manifest": str(template)})
                ),
                0,
            )
        self.assertIn("template skipped", output.getvalue())

        # The default gate path is <version>.json; a template alone does not sign it.
        self.manifest_path.unlink()
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(check_visual_manifest.main(self.argv()), 3)
        self.assertIn("visual manifest missing", error.getvalue())

    def test_parameter_errors_exit_two(self):
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(
                check_visual_manifest.main(
                    self.argv(**{"--portable-sha256": "not-a-hash"})
                ),
                2,
            )
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(
                check_visual_manifest.main(self.argv(**{"--now": "not-a-date"})), 2
            )

    def test_missing_arguments_exit_two(self):
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as raised:
            check_visual_manifest.main([])
        self.assertEqual(raised.exception.code, 2)


if __name__ == "__main__":
    unittest.main()
