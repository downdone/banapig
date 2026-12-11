import contextlib
import hashlib
import io
import json
import shutil
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "scripts"))
import release_ledger


VERSION = "0.1.19"
TAG = "v0.1.19"
COMMIT = "a" * 40
KEY_ID = "test-key"


def expected_assets(version=VERSION):
    base = "Banapig-" + version
    payloads = [
        base + "-windows-x64-portable.zip",
        base + "-windows-x64-managed.zip",
        base + "-windows-x64-update.zip",
        base + "-windows-x64-installer.exe",
        base + "-source.zip",
        base + "-source-mihomo.zip",
    ]
    return payloads + [name + ".sha256" for name in payloads] + [
        base + "-source.json",
        base + "-update.json",
        base + "-update.json.sig",
    ]


def expected_verification(version=VERSION):
    return "package-verification.json"


def expected_ledger_assets(version=VERSION):
    verification = expected_verification(version)
    return expected_assets(version) + [verification, verification + ".sig"]


def json_bytes(value):
    return (json.dumps(value, ensure_ascii=False, indent=2) + "\n").encode("utf-8")


def build_fixture(root, *, version=VERSION, tag=TAG, commit=COMMIT):
    dist = root / "dist"
    dist.mkdir(parents=True)
    rows = []
    for index, name in enumerate(expected_assets(version)):
        payload = f"asset payload {index:02d} ({name})\n".encode("utf-8")
        (dist / name).write_bytes(payload)
        rows.append(
            {
                "name": name,
                "bytes": len(payload),
                "sha256": hashlib.sha256(payload).hexdigest(),
            }
        )
    verification = {
        "schema": 2,
        "version": version,
        "tag": tag,
        "commit": commit,
        "channel": "preview",
        "release_qualified": False,
        "assets": rows,
    }
    verification_path = dist / expected_verification(version)
    verification_path.write_bytes(json_bytes(verification))
    sig_path = Path(str(verification_path) + ".sig")
    sig_path.write_bytes(
        json_bytes(
            {
                "format": 1,
                "algorithm": "ecdsa-p256-sha256-p1363",
                "key_id": KEY_ID,
                "signature": "AA==",
            }
        )
    )
    return dist, verification_path, sig_path


class ReleaseLedgerTests(unittest.TestCase):
    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.root = Path(self.temporary.name)
        self.dist, self.verification, self.sig = build_fixture(self.root)
        self.output = self.root / "docs" / "releases" / "ledger" / f"{VERSION}.json"

    def tearDown(self):
        self.temporary.cleanup()

    def record(self, **overrides):
        arguments = dict(
            verification=self.verification,
            sig=self.sig,
            assets_dir=self.dist,
            version=VERSION,
            tag=TAG,
            commit=COMMIT,
            output=self.output,
        )
        arguments.update(overrides)
        return release_ledger.record_ledger(**arguments)

    def record_argv(self):
        return [
            "record",
            "--verification",
            str(self.verification),
            "--sig",
            str(self.sig),
            "--assets-dir",
            str(self.dist),
            "--version",
            VERSION,
            "--tag",
            TAG,
            "--commit",
            COMMIT,
            "--output",
            str(self.output),
        ]

    def verify_argv(self):
        return [
            "verify-public",
            "--ledger",
            str(self.output),
            "--download-root",
            str(self.dist),
        ]

    def rewrite_ledger(self, mutate):
        ledger = json.loads(self.output.read_text(encoding="utf-8"))
        mutate(ledger)
        self.output.write_text(json.dumps(ledger), encoding="utf-8")
        return ledger

    def test_canonical_names_match_the_release_contract(self):
        self.assertEqual(release_ledger.canonical_verification_assets(VERSION), expected_assets())
        self.assertEqual(release_ledger.canonical_verification_name(VERSION), expected_verification())
        self.assertEqual(release_ledger.canonical_ledger_assets(VERSION), expected_ledger_assets())
        self.assertEqual(len(release_ledger.canonical_ledger_assets(VERSION)), 17)

    def test_record_binds_all_seventeen_unique_assets(self):
        ledger = self.record()

        self.assertEqual(ledger["schema"], 1)
        self.assertEqual(ledger["version"], VERSION)
        self.assertEqual(ledger["tag"], TAG)
        self.assertEqual(ledger["commit"], COMMIT)
        self.assertEqual(ledger["channel"], "preview")
        self.assertIsNone(ledger["release_id"])
        self.assertIsNone(ledger["published_at"])
        self.assertIsNone(ledger["immutable"])
        self.assertEqual(ledger["qualified"], {"state": "preview"})
        self.assertEqual(ledger["byte_recheck"], {"mismatches": []})

        assets = ledger["assets"]
        self.assertEqual(len(assets), 17)
        self.assertEqual({item["name"] for item in assets}, set(expected_ledger_assets()))
        self.assertEqual(assets, sorted(assets, key=lambda item: item["name"]))
        by_name = {item["name"]: item for item in assets}
        self.assertIn(expected_verification(), by_name)
        self.assertIn(expected_verification() + ".sig", by_name)
        for item in assets:
            self.assertEqual(item["bytes"], (self.dist / item["name"]).stat().st_size)
            self.assertEqual(
                item["sha256"], hashlib.sha256((self.dist / item["name"]).read_bytes()).hexdigest()
            )
        self.assertEqual(
            ledger["verification"],
            {
                "sha256": hashlib.sha256(self.verification.read_bytes()).hexdigest(),
                "key_id": KEY_ID,
            },
        )
        self.assertTrue(self.output.is_file())
        self.assertEqual(json.loads(self.output.read_text(encoding="utf-8")), ledger)

    def test_record_requires_the_current_fifteen_asset_set(self):
        verification = json.loads(self.verification.read_text(encoding="utf-8"))
        verification["assets"].pop()
        self.verification.write_bytes(json_bytes(verification))
        with self.assertRaisesRegex(release_ledger.IntegrityError, "canonical 15"):
            self.record()

    def test_record_rejects_noncanonical_asset_name(self):
        verification = json.loads(self.verification.read_text(encoding="utf-8"))
        verification["assets"][0]["name"] = "asset-00.bin"
        self.verification.write_bytes(json_bytes(verification))
        with self.assertRaisesRegex(release_ledger.IntegrityError, "canonical 15"):
            self.record()

    def test_record_rejects_an_extra_verification_asset(self):
        verification = json.loads(self.verification.read_text(encoding="utf-8"))
        verification["assets"].append(
            {"name": "extra.txt", "bytes": 1, "sha256": "0" * 64}
        )
        self.verification.write_bytes(json_bytes(verification))
        with self.assertRaisesRegex(release_ledger.IntegrityError, "canonical 15"):
            self.record()

    def test_record_rejects_case_insensitive_duplicate_asset(self):
        verification = json.loads(self.verification.read_text(encoding="utf-8"))
        verification["assets"][1]["name"] = verification["assets"][0]["name"].upper()
        self.verification.write_bytes(json_bytes(verification))
        with self.assertRaisesRegex(release_ledger.IntegrityError, "case-insensitive"):
            self.record()

    def test_record_requires_canonical_verification_and_signature_names(self):
        alternate = self.dist / "Banapig-0.1.19-verification.json"
        alternate.write_bytes(self.verification.read_bytes())
        with self.assertRaisesRegex(release_ledger.IntegrityError, "verification must be named"):
            self.record(verification=alternate)

        alternate_sig = self.dist / "Banapig-0.1.19-verification.json.sig"
        alternate_sig.write_bytes(self.sig.read_bytes())
        with self.assertRaisesRegex(release_ledger.IntegrityError, "signature must be named"):
            self.record(sig=alternate_sig)

    def test_record_refuses_to_overwrite_a_banked_ledger(self):
        self.record()
        before = self.output.read_bytes()
        with self.assertRaisesRegex(release_ledger.IntegrityError, "already exists"):
            self.record()
        self.assertEqual(self.output.read_bytes(), before)

    def test_record_fails_closed_when_an_asset_is_missing(self):
        missing = expected_assets()[3]
        (self.dist / missing).unlink()
        with contextlib.redirect_stderr(io.StringIO()) as error:
            code = release_ledger.main(self.record_argv())
        self.assertEqual(code, 3)
        self.assertIn(f"asset missing: {missing}", error.getvalue())
        self.assertFalse(self.output.exists())

    def test_record_fails_closed_when_asset_bytes_are_tampered(self):
        tampered = expected_assets()[4]
        (self.dist / tampered).write_bytes(b"changed public bytes\n")
        with self.assertRaisesRegex(release_ledger.IntegrityError, "asset bytes differ"):
            self.record()

    def test_record_cli_uses_release_metadata(self):
        with contextlib.redirect_stdout(io.StringIO()) as output:
            code = release_ledger.main(
                self.record_argv()
                + [
                    "--release-id",
                    "12345",
                    "--published-at",
                    "2026-12-11T12:00:00Z",
                    "--immutable",
                    "false",
                ]
            )
        self.assertEqual(code, 0)
        self.assertIn("17 assets", output.getvalue())
        ledger = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(ledger["channel"], "preview")
        self.assertEqual(ledger["release_id"], 12345)
        self.assertEqual(ledger["published_at"], "2026-12-11T12:00:00Z")
        self.assertIs(ledger["immutable"], False)
        self.assertEqual(ledger["qualified"], {"state": "preview"})

    def test_key_id_cannot_be_overridden_on_the_cli(self):
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as raised:
            release_ledger.main(self.record_argv() + ["--key-id", "override"])
        self.assertEqual(raised.exception.code, 2)

    def test_record_requires_key_id_in_the_signature_envelope(self):
        envelope = json.loads(self.sig.read_text(encoding="utf-8"))
        envelope.pop("key_id")
        self.sig.write_bytes(json_bytes(envelope))
        with self.assertRaisesRegex(release_ledger.IntegrityError, "lacks key_id"):
            self.record()

    def test_key_id_is_read_from_the_signature_envelope(self):
        envelope = json.loads(self.sig.read_text(encoding="utf-8"))
        envelope["key_id"] = "other-key"
        self.sig.write_bytes(json_bytes(envelope))
        second = self.root / "other-ledger.json"
        ledger = self.record(output=second)
        self.assertEqual(ledger["verification"]["key_id"], "other-key")

    def test_verify_public_succeeds_on_identical_downloads(self):
        self.record()
        with contextlib.redirect_stdout(io.StringIO()) as output:
            code = release_ledger.main(self.verify_argv())
        self.assertEqual(code, 0)
        self.assertIn("17 assets", output.getvalue())

    def test_verify_public_reports_tampered_bytes(self):
        self.record()
        tampered = expected_assets()[0]
        (self.dist / tampered).write_bytes(b"tampered public bytes\n")

        mismatches, total = release_ledger.verify_public(self.output, self.dist)
        self.assertEqual(mismatches, [tampered])
        self.assertEqual(total, 17)

        with contextlib.redirect_stderr(io.StringIO()) as error:
            code = release_ledger.main(self.verify_argv())
        self.assertEqual(code, 3)
        self.assertIn(f"public bytes differ: {tampered}", error.getvalue())

    def test_verify_public_reports_missing_assets(self):
        self.record()
        missing = expected_assets()[1]
        (self.dist / missing).unlink()
        with contextlib.redirect_stderr(io.StringIO()) as error:
            code = release_ledger.main(self.verify_argv())
        self.assertEqual(code, 3)
        self.assertIn(f"public bytes differ: {missing}", error.getvalue())

    def test_verify_public_rejects_a_trimmed_ledger(self):
        self.record()
        self.rewrite_ledger(lambda ledger: ledger.__setitem__("assets", ledger["assets"][:1]))
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(release_ledger.main(self.verify_argv()), 3)
        self.assertIn("incomplete or unexpected", error.getvalue())

    def test_verify_public_rejects_an_empty_ledger(self):
        self.record()
        self.rewrite_ledger(lambda ledger: ledger.__setitem__("assets", []))
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(release_ledger.main(self.verify_argv()), 3)
        self.assertIn("no assets", error.getvalue())

    def test_verify_public_rejects_case_insensitive_ledger_duplicate(self):
        self.record()

        def mutate(ledger):
            ledger["assets"][1]["name"] = ledger["assets"][0]["name"].upper()

        self.rewrite_ledger(mutate)
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(release_ledger.main(self.verify_argv()), 3)
        self.assertIn("case-insensitive", error.getvalue())

    def test_verify_public_rejects_noncanonical_ledger_asset_name(self):
        self.record()

        def mutate(ledger):
            ledger["assets"][0]["name"] = ledger["assets"][0]["name"].upper()

        self.rewrite_ledger(mutate)
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(release_ledger.main(self.verify_argv()), 3)
        self.assertIn("incomplete or unexpected", error.getvalue())

    def test_verify_public_checks_verification_digest_and_key_id(self):
        self.record()
        self.rewrite_ledger(
            lambda ledger: ledger["verification"].__setitem__("sha256", "0" * 64)
        )
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(release_ledger.main(self.verify_argv()), 3)
        self.assertIn("does not match the verification asset", error.getvalue())

        self.output.write_text(
            json.dumps(
                {
                    **json.loads(self.output.read_text(encoding="utf-8")),
                    "verification": {
                        "sha256": hashlib.sha256(self.verification.read_bytes()).hexdigest(),
                        "key_id": "",
                    },
                }
            ),
            encoding="utf-8",
        )
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(release_ledger.main(self.verify_argv()), 3)
        self.assertIn("key_id", error.getvalue())

    def test_verify_public_checks_key_id_against_signature_envelope(self):
        self.record()
        self.rewrite_ledger(
            lambda ledger: ledger["verification"].__setitem__("key_id", "other-key")
        )
        with contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(release_ledger.main(self.verify_argv()), 3)
        self.assertIn("does not match the signature envelope", error.getvalue())

    def test_verify_public_reports_ledger_byte_recheck_mismatches(self):
        self.record()
        tampered = expected_assets()[2]
        self.rewrite_ledger(
            lambda ledger: ledger["byte_recheck"].__setitem__("mismatches", [tampered])
        )
        mismatches, _ = release_ledger.verify_public(self.output, self.dist)
        self.assertIn(tampered, mismatches)

    def test_verify_public_treats_missing_ledger_as_parameter_error(self):
        with contextlib.redirect_stderr(io.StringIO()):
            code = release_ledger.main(
                [
                    "verify-public",
                    "--ledger",
                    str(self.root / "missing.json"),
                    "--download-root",
                    str(self.dist),
                ]
            )
        self.assertEqual(code, 2)

    def make_name_root(self):
        root = self.root / "name-root"
        (root / "docs" / "releases" / "ledger").mkdir(parents=True)
        return root

    def test_check_name_allows_absent_tag_and_matching_tag(self):
        root = self.make_name_root()
        detail = release_ledger.check_name(
            root, VERSION, TAG, COMMIT, resolver=lambda repository, tag: None
        )
        self.assertIn("absent", detail)
        self.assertIn("local git", detail)
        detail = release_ledger.check_name(
            root, VERSION, TAG, COMMIT, resolver=lambda repository, tag: COMMIT
        )
        self.assertIn("requested commit", detail)
        self.assertIn("local git", detail)

    def test_check_name_rejects_tag_at_another_commit(self):
        root = self.make_name_root()
        with self.assertRaisesRegex(release_ledger.IntegrityError, "points to"):
            release_ledger.check_name(
                root, VERSION, TAG, COMMIT, resolver=lambda repository, tag: "b" * 40
            )

    def test_check_name_rejects_an_existing_ledger(self):
        root = self.make_name_root()
        (root / "docs" / "releases" / "ledger" / f"{VERSION}.json").write_text(
            "{}", encoding="utf-8"
        )
        with self.assertRaisesRegex(release_ledger.IntegrityError, "already exists"):
            release_ledger.check_name(
                root, VERSION, TAG, COMMIT, resolver=lambda repository, tag: None
            )

    def test_check_name_cli_exit_codes(self):
        root = self.make_name_root()
        arguments = [
            "check-name",
            "--version",
            VERSION,
            "--tag",
            TAG,
            "--commit",
            COMMIT,
            "--root",
            str(root),
        ]
        with mock.patch.object(
            release_ledger, "resolve_tag_commit", return_value=None
        ), contextlib.redirect_stdout(io.StringIO()):
            self.assertEqual(release_ledger.main(arguments), 0)
        with mock.patch.object(
            release_ledger, "resolve_tag_commit", return_value="c" * 40
        ), contextlib.redirect_stderr(io.StringIO()) as error:
            self.assertEqual(release_ledger.main(arguments), 3)
            self.assertIn("points to", error.getvalue())
        with contextlib.redirect_stderr(io.StringIO()):
            self.assertEqual(
                release_ledger.main(
                    [
                        "check-name",
                        "--version",
                        "not-a-version",
                        "--tag",
                        TAG,
                        "--commit",
                        COMMIT,
                    ]
                ),
                2,
            )

    @unittest.skipUnless(shutil.which("git"), "git is not available")
    def test_check_name_uses_real_local_git_tags(self):
        repo = self.root / "git-repo"
        repo.mkdir()

        def git(*arguments):
            return subprocess.run(
                [
                    "git",
                    "-C",
                    str(repo),
                    "-c",
                    "user.name=Release Test",
                    "-c",
                    "user.email=release-test@example.invalid",
                    *arguments,
                ],
                check=True,
                capture_output=True,
                text=True,
            )

        git("init", "-q")
        git("commit", "--allow-empty", "-q", "-m", "initial")
        commit = git("rev-parse", "HEAD").stdout.strip()
        git("tag", TAG)

        self.assertEqual(release_ledger.resolve_tag_commit(repo, TAG), commit)
        self.assertIsNone(release_ledger.resolve_tag_commit(repo, "v9.9.9"))
        detail = release_ledger.check_name(repo, VERSION, TAG, commit)
        self.assertIn("local git", detail)
        absent = release_ledger.check_name(repo, VERSION, "v9.9.9", commit)
        self.assertIn("absent", absent)
        with self.assertRaisesRegex(release_ledger.IntegrityError, "points to"):
            release_ledger.check_name(repo, VERSION, TAG, "b" * 40)

        not_repo = self.root / "not-a-repo"
        not_repo.mkdir()
        with self.assertRaisesRegex(release_ledger.ParameterError, "local git"):
            release_ledger.resolve_tag_commit(not_repo, TAG)

    def test_missing_arguments_exit_two(self):
        with contextlib.redirect_stderr(io.StringIO()), self.assertRaises(SystemExit) as raised:
            release_ledger.main(["record"])
        self.assertEqual(raised.exception.code, 2)


if __name__ == "__main__":
    unittest.main()
