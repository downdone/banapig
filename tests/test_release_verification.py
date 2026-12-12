import base64
import hashlib
import json
import os
import shutil
import subprocess
import sys
import tempfile
import unittest
import zipfile
from pathlib import Path

from cryptography.hazmat.primitives import hashes
from cryptography.hazmat.primitives.asymmetric import ec
from cryptography.hazmat.primitives.asymmetric.utils import decode_dss_signature
from cryptography.hazmat.primitives.serialization import Encoding, NoEncryption, PrivateFormat

ROOT = Path(__file__).resolve().parents[1]
SCRIPT = ROOT / "scripts" / "release_verification.py"
SIGN_SCRIPT = ROOT / "scripts" / "sign-verification.ps1"
sys.path.insert(0, str(ROOT / "scripts"))
import release_verification as rv


def sha256(data):
    return hashlib.sha256(data).hexdigest()


def write_json(path, value):
    path = Path(path)
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_text(json.dumps(value, ensure_ascii=False, indent=2) + "\n", encoding="utf-8")


def p1363_signature(private_key, payload, domain=rv.DOMAIN):
    der = private_key.sign(domain + payload, ec.ECDSA(hashes.SHA256()))
    r, s = decode_dss_signature(der)
    return r.to_bytes(32, "big") + s.to_bytes(32, "big")


def trust_root(private_key, key_id="test-key"):
    numbers = private_key.public_key().public_numbers()
    return {"keys": [{"key_id": key_id, "x": f"{numbers.x:064x}", "y": f"{numbers.y:064x}"}]}


def expected_assets(version):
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


class ReleaseVerificationTests(unittest.TestCase):
    version = "0.1.19"
    tag = "v0.1.19"
    commit = "a" * 40

    def setUp(self):
        self.temporary = tempfile.TemporaryDirectory()
        self.addCleanup(self.temporary.cleanup)
        self.root = Path(self.temporary.name)
        self.dist = self.root / "dist"
        self.stage = self.dist / f"Banapig-{self.version}-windows-x64-portable"
        self.output = self.dist / "package-verification.json"
        self.final_output = self.dist / "final-verification.json"
        self.payloads = {
            "Banapig.exe": b"fixture-gui-binary",
            "BanapigTunService.exe": b"fixture-service-binary",
            "BanapigWireGuard.exe": b"fixture-wireguard-binary",
            "cores/mihomo.exe": b"fixture-core-binary",
            "licenses/LICENSE.txt": b"fixture-license",
            "README.txt": b"fixture-readme",
        }
        for relative, data in self.payloads.items():
            target = self.stage / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
        manifest_files = [
            {"path": path, "sha256": sha256(data), "bytes": len(data)}
            for path, data in sorted(self.payloads.items())
        ]
        self.manifest = {
            "schema": 1,
            "version": self.version,
            "release_qualified": False,
            "executable_sha256": sha256(self.payloads["Banapig.exe"]),
            "core_sha256": sha256(self.payloads["cores/mihomo.exe"]),
            "runtime_fingerprint": "b" * 64,
            "files": manifest_files,
        }
        write_json(self.stage / "package-manifest.json", self.manifest)
        self.zip_path = self.dist / f"Banapig-{self.version}-windows-x64-portable.zip"
        self.dist.mkdir(parents=True, exist_ok=True)
        self.rebuild_zip()
        for name, data in (
            (f"Banapig-{self.version}-windows-x64-managed.zip", b"fixture-managed"),
            (f"Banapig-{self.version}-windows-x64-update.zip", b"fixture-update-payload"),
            (f"Banapig-{self.version}-windows-x64-installer.exe", b"fixture-installer"),
            (f"Banapig-{self.version}-source.zip", b"fixture-source"),
            (f"Banapig-{self.version}-source-mihomo.zip", b"fixture-source-mihomo"),
        ):
            (self.dist / name).write_bytes(data)
        for name in expected_assets(self.version)[:6]:
            target = self.dist / name
            (self.dist / (name + ".sha256")).write_text(f"{sha256(target.read_bytes())}  {name}\n", encoding="utf-8")
        (self.dist / f"Banapig-{self.version}-source.json").write_bytes(b'{"version":"0.1.19"}\n')
        (self.dist / f"Banapig-{self.version}-update.json").write_bytes(b'{"version":"0.1.19"}\n')
        (self.dist / f"Banapig-{self.version}-update.json.sig").write_bytes(b'{"format":1}\n')

    def rebuild_zip(self):
        with zipfile.ZipFile(self.zip_path, "w", zipfile.ZIP_DEFLATED) as archive:
            for path in sorted(self.stage.rglob("*"), key=lambda item: item.as_posix()):
                if path.is_file():
                    archive.write(path, path.relative_to(self.stage).as_posix())
        portable = expected_assets(self.version)[0]
        (self.dist / (portable + ".sha256")).write_text(
            f"{sha256(self.zip_path.read_bytes())}  {portable}\n", encoding="utf-8")

    def rewrite_manifest(self, **changes):
        self.manifest.update(changes)
        write_json(self.stage / "package-manifest.json", self.manifest)
        self.rebuild_zip()

    def corrupt_first_deflate_entry(self):
        import struct
        data = bytearray(self.zip_path.read_bytes())
        self.assertEqual(data[:4], b"PK\x03\x04")
        fields = struct.unpack_from("<4sHHHHHIIIHH", data, 0)
        compression, compressed_size = fields[3], fields[7]
        name_length, extra_length = fields[9], fields[10]
        self.assertEqual(compression, zipfile.ZIP_DEFLATED)
        self.assertGreater(compressed_size, 0)
        start = 30 + name_length + extra_length
        for offset in range(min(5, compressed_size)):
            data[start + offset] ^= 0xFF
        self.zip_path.write_bytes(data)

    def generate(self, **overrides):
        options = {
            "version": self.version,
            "tag": self.tag,
            "commit": self.commit,
            "channel": "preview",
            "package_dir": self.stage,
            "assets_dir": self.dist,
            "output": self.output,
            "now": "2026-12-11T00:00:00Z",
            "run_id": "run-1",
            "actor": "tester",
            "event": "workflow_dispatch",
        }
        options.update(overrides)
        return rv.generate(**options)

    def generate_args(self):
        return [
            "generate",
            "--version", self.version,
            "--tag", self.tag,
            "--commit", self.commit,
            "--channel", "preview",
            "--package-dir", str(self.stage),
            "--assets-dir", str(self.dist),
            "--output", str(self.output),
            "--now", "2026-12-11T00:00:00Z",
            "--run-id", "run-1",
            "--actor", "tester",
            "--event", "workflow_dispatch",
        ]

    def finalize(self, base=None, output=None, assets_dir=None):
        return rv.finalize(
            base or self.output,
            assets_dir or self.dist,
            output or self.final_output,
        )

    def finalize_args(self, base=None, output=None, assets_dir=None):
        return [
            "finalize",
            "--base", str(base or self.output),
            "--assets-dir", str(assets_dir or self.dist),
            "--output", str(output or self.final_output),
        ]

    def run_cli(self, *arguments, env=None):
        environment = {**os.environ, "PYTHONUTF8": "1"}
        if env:
            environment.update(env)
        return subprocess.run(
            [sys.executable, str(SCRIPT), *map(str, arguments)],
            cwd=str(ROOT),
            capture_output=True,
            text=True,
            encoding="utf-8",
            errors="replace",
            env=environment,
            timeout=180,
        )

    def verify_content(self, file=None):
        return self.run_cli(
            "verify-content",
            "--file", str(file or self.output),
            "--package-dir", str(self.stage),
            "--assets-dir", str(self.dist),
        )

    def verify_signature(self, trust):
        return self.run_cli(
            "verify",
            "--file", str(self.output),
            "--sig", str(self.output) + ".sig",
            "--trust-root", str(trust),
        )

    def assert_exit(self, result, code, prefix):
        output = result.stdout + result.stderr
        self.assertEqual(result.returncode, code, output)
        self.assertTrue(result.stderr.startswith(prefix), output)

    def test_generate_records_complete_schema_and_ignores_self_and_extra_assets(self):
        record = self.generate()
        self.assertEqual(record["schema"], 2)
        self.assertEqual(record["version"], self.version)
        self.assertEqual(record["tag"], self.tag)
        self.assertEqual(record["commit"], self.commit)
        self.assertEqual(record["channel"], "preview")
        self.assertFalse(record["release_qualified"])
        self.assertTrue(record["finalized"])
        self.assertEqual(record["generated_at"], "2026-12-11T00:00:00Z")
        self.assertEqual(record["generator"], {
            "run_id": "run-1", "actor": "tester", "event": "workflow_dispatch",
        })

        staged = sorted(
            path.relative_to(self.stage).as_posix()
            for path in self.stage.rglob("*") if path.is_file()
        )
        self.assertEqual([item["path"] for item in record["files"]], staged)
        self.assertIn("package-manifest.json", staged)
        for item in record["files"]:
            data = (self.stage / item["path"]).read_bytes()
            self.assertEqual(item["sha256"], sha256(data))
            self.assertEqual(item["bytes"], len(data))

        expected = expected_assets(self.version)
        self.assertEqual(len(expected), 15)
        self.assertEqual([item["name"] for item in record["assets"]], expected)
        self.assertNotIn("package-verification.json", [item["name"] for item in record["assets"]])
        self.assertNotIn("package-verification.json.sig", [item["name"] for item in record["assets"]])
        for item in record["assets"]:
            data = (self.dist / item["name"]).read_bytes()
            self.assertEqual(item["sha256"], sha256(data))
            self.assertEqual(item["bytes"], len(data))

        zip_data = self.zip_path.read_bytes()
        self.assertEqual(record["package"]["zip_sha256"], sha256(zip_data))
        self.assertEqual(record["package"]["bytes"], len(zip_data))
        self.assertEqual(record["package"]["file_count"], len(staged))
        self.assertEqual(record["executable_sha256"], sha256(self.payloads["Banapig.exe"]))
        self.assertEqual(record["core_sha256"], sha256(self.payloads["cores/mihomo.exe"]))
        self.assertEqual(record["runtime_fingerprint"], "b" * 64)

        (self.dist / "unrelated-previous-release.bin").write_bytes(b"ignored")
        (self.output.parent / (self.output.name + ".sig")).write_bytes(b"detached marker")
        result = self.verify_content()
        self.assert_exit(result, 0, "")
        self.assertTrue(json.loads(result.stdout)["verified"])

    def test_generate_is_reproducible_and_normalizes_now_to_utc(self):
        first = self.generate(now="2026-12-11T08:00:00+08:00")
        first_bytes = self.output.read_bytes()
        second = self.generate(now="2026-12-11T08:00:00+08:00")
        self.assertEqual(first["generated_at"], "2026-12-11T00:00:00Z")
        self.assertEqual(second["generated_at"], "2026-12-11T00:00:00Z")
        self.assertEqual(first_bytes, self.output.read_bytes())

    def test_generator_reads_ci_environment_when_flags_are_absent(self):
        environment = {
            "GITHUB_RUN_ID": "42",
            "GITHUB_ACTOR": "ci-runner",
            "GITHUB_EVENT_NAME": "workflow_dispatch",
        }
        previous = {key: os.environ.get(key) for key in environment}
        try:
            os.environ.update(environment)
            record = self.generate(run_id=None, actor=None, event=None)
        finally:
            for key, value in previous.items():
                if value is None:
                    os.environ.pop(key, None)
                else:
                    os.environ[key] = value
        self.assertEqual(record["generator"], {
            "run_id": "42", "actor": "ci-runner", "event": "workflow_dispatch",
        })

    def test_package_only_generate_finalize_and_verify(self):
        record = self.generate(assets_dir=None)
        self.assertFalse(record["finalized"])
        self.assertEqual(record["assets"], [])
        self.assertEqual(len(record["files"]), 7)
        self.assertEqual(record["package"]["file_count"], len(record["files"]))
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("verification not finalized", result.stderr)

        final = self.finalize()
        self.assertTrue(final["finalized"])
        self.assertEqual(len(final["assets"]), 15)
        self.assertEqual(final["package"], record["package"])
        self.assertEqual(final["files"], record["files"])
        for field in ("version", "tag", "commit", "channel"):
            self.assertEqual(final[field], record[field])
        result = self.verify_content(self.final_output)
        self.assert_exit(result, 0, "")
        self.assertTrue(json.loads(result.stdout)["verified"])

    def test_corrupt_deflate_zip_is_verification_mismatch(self):
        arguments = self.generate_args()
        index = arguments.index("--assets-dir")
        del arguments[index:index + 2]
        self.corrupt_first_deflate_entry()
        result = self.run_cli(*arguments)
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("zip", result.stderr)
        self.assertFalse(self.output.exists())

        self.rebuild_zip()
        self.generate()
        self.corrupt_first_deflate_entry()
        record = json.loads(self.output.read_text(encoding="utf-8"))
        portable = expected_assets(self.version)[0]
        new_hash = sha256(self.zip_path.read_bytes())
        new_size = self.zip_path.stat().st_size
        for item in record["assets"]:
            if item["name"] == portable:
                item["sha256"] = new_hash
                item["bytes"] = new_size
        record["package"]["zip_sha256"] = new_hash
        record["package"]["bytes"] = new_size
        write_json(self.output, record)
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("zip", result.stderr)

    def test_missing_finalized_field_is_treated_as_finalized(self):
        self.generate()
        record = json.loads(self.output.read_text(encoding="utf-8"))
        record.pop("finalized")
        write_json(self.output, record)
        result = self.verify_content()
        self.assert_exit(result, 0, "")
        self.assertTrue(json.loads(result.stdout)["verified"])

    def test_finalize_rejects_tampered_base_record(self):
        self.generate(assets_dir=None)
        record = json.loads(self.output.read_text(encoding="utf-8"))
        record["package"]["file_count"] += 1
        write_json(self.output, record)
        result = self.run_cli(*self.finalize_args())
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertFalse(self.final_output.exists())

    def test_generate_cli_without_assets_dir_and_finalize_cli(self):
        arguments = self.generate_args()
        index = arguments.index("--assets-dir")
        del arguments[index:index + 2]
        result = self.run_cli(*arguments)
        self.assert_exit(result, 0, "")
        record = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertFalse(record["finalized"])
        self.assertEqual(record["assets"], [])
        result = self.run_cli(*self.finalize_args())
        self.assert_exit(result, 0, "")
        self.assertEqual(json.loads(result.stdout)["assets"], 15)
        result = self.verify_content(self.final_output)
        self.assert_exit(result, 0, "")

    def test_finalize_rejects_changed_package(self):
        self.generate(assets_dir=None)
        with self.zip_path.open("ab") as stream:
            stream.write(b"changed after package record")
        result = self.run_cli(*self.finalize_args())
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("package", result.stderr)
        self.assertFalse(self.final_output.exists())

    def test_finalize_rejects_missing_asset(self):
        self.generate(assets_dir=None)
        (self.dist / f"Banapig-{self.version}-source.json").unlink()
        result = self.run_cli(*self.finalize_args())
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("source.json", result.stderr)
        self.assertFalse(self.final_output.exists())

    def test_finalize_rejects_repeat_and_existing_output(self):
        self.generate(assets_dir=None)
        self.finalize()
        repeated = self.run_cli(*self.finalize_args(
            base=self.final_output, output=self.root / "again.json"))
        self.assert_exit(repeated, 3, "verification mismatch:")
        self.assertIn("already finalized", repeated.stderr)

        existing = self.run_cli(*self.finalize_args(
            base=self.output, output=self.final_output))
        self.assert_exit(existing, 3, "verification mismatch:")
        self.assertIn("already exists", existing.stderr)

    def test_legacy_schema_one_record_is_rejected(self):
        write_json(self.output, {
            "passed": True, "files": 39, "zip_sha256": "0" * 64,
            "executable_sha256": "1" * 64, "core_sha256": "2" * 64,
            "runtime_fingerprint": "3" * 64,
        })
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("schema", result.stderr)

    def test_content_rejects_tampered_staged_file(self):
        self.generate()
        (self.stage / "README.txt").write_bytes(b"changed after verification")
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("README.txt", result.stderr)

    def test_content_rejects_tampered_asset(self):
        self.generate()
        (self.dist / f"Banapig-{self.version}-source.json").write_bytes(b'{"version":"changed"}\n')
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("source.json", result.stderr)

    def test_content_rejects_missing_asset(self):
        self.generate()
        (self.dist / f"Banapig-{self.version}-update.json").unlink()
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("update.json", result.stderr)

    def test_content_rejects_zip_that_disagrees_with_staging_even_when_rehashed(self):
        self.generate()
        replacement = self.root / "replacement.zip"
        with zipfile.ZipFile(replacement, "w", zipfile.ZIP_DEFLATED) as archive:
            for path in sorted(self.stage.rglob("*"), key=lambda item: item.as_posix()):
                if not path.is_file():
                    continue
                relative = path.relative_to(self.stage).as_posix()
                data = b"different inside zip" if relative == "README.txt" else path.read_bytes()
                archive.writestr(relative, data)
        self.zip_path.write_bytes(replacement.read_bytes())
        new_hash = sha256(self.zip_path.read_bytes())
        new_size = self.zip_path.stat().st_size
        record = json.loads(self.output.read_text(encoding="utf-8"))
        portable = expected_assets(self.version)[0]
        for item in record["assets"]:
            if item["name"] == portable:
                item["sha256"] = new_hash
                item["bytes"] = new_size
        record["package"]["zip_sha256"] = new_hash
        record["package"]["bytes"] = new_size
        write_json(self.output, record)
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("zip", result.stderr)

    def test_generate_rejects_tag_and_staging_version_mismatch(self):
        arguments = self.generate_args()
        arguments[arguments.index("--tag") + 1] = "v0.1.20"
        result = self.run_cli(*arguments)
        self.assert_exit(result, 2, "verification argument error:")
        self.assertFalse(self.output.exists())

        changed = dict(self.manifest)
        changed["version"] = "0.1.18"
        write_json(self.stage / "package-manifest.json", changed)
        result = self.run_cli(*self.generate_args())
        self.assert_exit(result, 3, "verification generation failed:")
        self.assertIn("version", result.stderr)
        self.assertFalse(self.output.exists())

    def test_release_qualified_requires_manifest_and_channel_agreement(self):
        self.rewrite_manifest(release_qualified=True)
        preview = self.run_cli(*self.generate_args())
        self.assert_exit(preview, 3, "verification generation failed:")
        self.assertFalse(self.output.exists())

        arguments = self.generate_args()
        arguments[arguments.index("--channel") + 1] = "qualified"
        result = self.run_cli(*arguments)
        self.assert_exit(result, 0, "")
        record = json.loads(self.output.read_text(encoding="utf-8"))
        self.assertEqual(record["channel"], "qualified")
        self.assertTrue(record["release_qualified"])
        verified = self.verify_content()
        self.assert_exit(verified, 0, "")
        self.assertTrue(json.loads(verified.stdout)["release_qualified"])

    def test_content_rejects_version_or_tag_mismatch(self):
        self.generate()
        record = json.loads(self.output.read_text(encoding="utf-8"))
        record["tag"] = "v0.1.18"
        write_json(self.output, record)
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("tag", result.stderr)

        self.generate()
        record = json.loads(self.output.read_text(encoding="utf-8"))
        record["version"] = "0.1.18"
        record["tag"] = "v0.1.18"
        write_json(self.output, record)
        result = self.verify_content()
        self.assert_exit(result, 3, "verification mismatch:")
        self.assertIn("assets", result.stderr)

    def test_generate_refuses_to_replace_signed_or_staged_verification(self):
        self.generate()
        original = self.output.read_bytes()
        (self.output.parent / (self.output.name + ".sig")).write_bytes(b"existing signature")
        result = self.run_cli(*self.generate_args())
        self.assert_exit(result, 3, "verification generation failed:")
        self.assertEqual(self.output.read_bytes(), original)
        self.assertTrue((self.output.parent / (self.output.name + ".sig")).exists())

        inside = self.stage / "package-verification.json"
        arguments = self.generate_args()
        arguments[arguments.index("--output") + 1] = str(inside)
        result = self.run_cli(*arguments)
        self.assert_exit(result, 2, "verification argument error:")

    def set_up_signing(self):
        self.private_key = ec.generate_private_key(ec.SECP256R1())
        self.trust_path = self.root / "trust.json"
        write_json(self.trust_path, trust_root(self.private_key))
        self.signing_file = ROOT / "scripts" / "sign-verification.ps1"
        self.assertTrue(self.signing_file.is_file())

    def sign(self, private_key=None, domain=rv.DOMAIN, key_id="test-key"):
        private_key = private_key or self.private_key
        signature = p1363_signature(private_key, self.output.read_bytes(), domain)
        write_json(self.output.parent / (self.output.name + ".sig"), {
            "format": 1,
            "algorithm": "ecdsa-p256-sha256-p1363",
            "key_id": key_id,
            "signature": base64.b64encode(signature).decode("ascii"),
        })

    def test_signature_verification_roundtrip_and_tamper(self):
        self.generate()
        self.set_up_signing()
        self.sign()
        result = self.verify_signature(self.trust_path)
        self.assert_exit(result, 0, "")
        self.assertTrue(json.loads(result.stdout)["valid"])

        original = self.output.read_bytes()
        self.output.write_bytes(original + b" ")
        result = self.verify_signature(self.trust_path)
        self.assert_exit(result, 3, "verification signature invalid:")

        self.output.write_bytes(original)
        envelope = json.loads((self.output.parent / (self.output.name + ".sig")).read_text(encoding="utf-8"))
        signature = bytearray(base64.b64decode(envelope["signature"]))
        signature[0] ^= 0xFF
        envelope["signature"] = base64.b64encode(signature).decode("ascii")
        write_json(self.output.parent / (self.output.name + ".sig"), envelope)
        result = self.verify_signature(self.trust_path)
        self.assert_exit(result, 3, "verification signature invalid:")

        self.sign(domain=b"Banapig.UpdateManifest.v1\0")
        result = self.verify_signature(self.trust_path)
        self.assert_exit(result, 3, "verification signature invalid:")

        self.sign(key_id="unknown-key")
        result = self.verify_signature(self.trust_path)
        self.assert_exit(result, 3, "verification signature invalid:")

        (self.output.parent / (self.output.name + ".sig")).unlink()
        result = self.verify_signature(self.trust_path)
        self.assert_exit(result, 3, "verification signature missing:")

    def test_reuse_requires_exact_signed_release_identity(self):
        self.generate()
        self.set_up_signing()
        self.sign()
        signature = self.output.with_suffix(self.output.suffix + ".sig")
        record = json.loads(self.output.read_bytes())
        metadata = self.root / "release.json"
        assets = [
            {"name": asset["name"], "digest": "sha256:" + asset["sha256"], "size": asset["bytes"]}
            for asset in record["assets"]
        ]
        for path in (self.output, signature):
            assets.append({"name": path.name, "digest": "sha256:" + hashlib.sha256(path.read_bytes()).hexdigest(),
                           "size": path.stat().st_size})
        release = {"tag_name": record["tag"], "prerelease": True, "assets": assets}

        def verify(version=record["version"]):
            write_json(metadata, release)
            return self.run_cli("verify-release", "--file", str(self.output), "--sig", str(signature),
                                "--trust-root", str(self.trust_path), "--version", version,
                                "--commit", record["commit"], "--github-release", str(metadata))

        self.assert_exit(verify(), 0, "")
        self.assert_exit(verify("99.0.0"), 3, "verification mismatch: signed release version or commit differs")
        entry = assets.pop()
        self.assert_exit(verify(), 3, "verification mismatch: release assets differ")
        assets.append(entry)
        entry["digest"] = "sha256:" + "0" * 64
        self.assert_exit(verify(), 3, "verification mismatch: release asset sha256 differs")
        self.sign(domain=b"wrong-domain")
        self.assert_exit(verify(), 3, "verification signature invalid:")

    def test_powershell_signer_uses_environment_key_and_refuses_overwrite(self):
        pwsh = shutil.which("pwsh")
        if not pwsh:
            self.skipTest("pwsh 7 is required for the P-256 PKCS#8 signing test")
        self.generate()
        self.set_up_signing()
        key = self.private_key.private_bytes(Encoding.DER, PrivateFormat.PKCS8, NoEncryption())
        environment = {**os.environ, "BANAPIG_UPDATE_SIGNING_KEY": base64.b64encode(key).decode("ascii")}
        command = [pwsh, "-NoProfile", "-File", str(self.signing_file),
                   "-File", str(self.output), "-TrustRoot", str(self.trust_path)]
        result = subprocess.run(command, capture_output=True, text=True, encoding="utf-8",
                                errors="replace", env=environment, timeout=120)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)
        signature_path = self.output.parent / (self.output.name + ".sig")
        self.assertTrue(signature_path.is_file())
        envelope = json.loads(signature_path.read_text(encoding="utf-8"))
        self.assertEqual(envelope["format"], 1)
        self.assertEqual(envelope["algorithm"], "ecdsa-p256-sha256-p1363")
        self.assertEqual(envelope["key_id"], "test-key")
        verified = self.verify_signature(self.trust_path)
        self.assert_exit(verified, 0, "")

        signature_bytes = signature_path.read_bytes()
        repeated = subprocess.run(command, capture_output=True, text=True, encoding="utf-8",
                                  errors="replace", env=environment, timeout=120)
        self.assertNotEqual(repeated.returncode, 0)
        self.assertEqual(signature_path.read_bytes(), signature_bytes)

        signature_path.unlink()
        other_key = ec.generate_private_key(ec.SECP256R1())
        other = other_key.private_bytes(Encoding.DER, PrivateFormat.PKCS8, NoEncryption())
        environment["BANAPIG_UPDATE_SIGNING_KEY"] = base64.b64encode(other).decode("ascii")
        untrusted = subprocess.run(command, capture_output=True, text=True, encoding="utf-8",
                                   errors="replace", env=environment, timeout=120)
        self.assertNotEqual(untrusted.returncode, 0)
        self.assertFalse(signature_path.exists())


if __name__ == "__main__":
    unittest.main()
