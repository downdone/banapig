import hashlib
import json
import re
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1]/"scripts"))
from qualification_summary import sha256, summarize
from release_gate import REQUIRED, evaluate
from package_payload import load_plan, stage_payload, verify_payload
from ci_release_check import version_tag
from prepare_inno import amd64, compiler_inputs


class FrozenCoreInputTests(unittest.TestCase):
    def fixture(self, root):
        core = {"version": "v1.19.32-test", "origin": "pinned", "source_commit": "a"*40,
                "executable_sha256": "b"*64, "asset_url": "https://example.invalid/core.exe"}
        reported = ["Mihomo Meta v1.19.32-test windows amd64", "Use tags: fixture"]
        manifest = {key: core[key] for key in ("version", "origin", "source_commit", "executable_sha256")}
        manifest.update(source=core["asset_url"], reported_version=reported)
        path=root/"manifest.json";path.write_bytes((json.dumps(manifest,indent=2)+"\n").encode())
        return path,core,reported

    def test_frozen_manifest_validation_never_reserializes_checkout(self):
        from ci_prepare import validate_core_manifest
        with tempfile.TemporaryDirectory() as directory:
            path,core,reported=self.fixture(Path(directory));before=path.read_bytes()
            validate_core_manifest(path,core,reported)
            self.assertEqual(path.read_bytes(),before)

    def test_changed_provenance_is_rejected_without_repairing_source(self):
        from ci_prepare import validate_core_manifest
        with tempfile.TemporaryDirectory() as directory:
            path,core,reported=self.fixture(Path(directory));value=json.loads(path.read_text())
            value['executable_sha256']='c'*64;path.write_text(json.dumps(value));before=path.read_bytes()
            with self.assertRaises(ValueError): validate_core_manifest(path,core,reported)
            self.assertEqual(path.read_bytes(),before)

    def test_reported_binary_version_must_match_frozen_metadata(self):
        from ci_prepare import validate_core_manifest
        with tempfile.TemporaryDirectory() as directory:
            path,core,reported=self.fixture(Path(directory))
            with self.assertRaises(ValueError): validate_core_manifest(path,core,["another executable"])


class NativeInstallerArchitectureTests(unittest.TestCase):
    def test_native_metrics_follow_the_global_tokens_and_reject_unknown_shape(self):
        from installer_ui_tokens import installer_tokens
        source=(Path(__file__).resolve().parents[1]/'src/ui/design/ShadowrocketStyle.h').read_text(encoding='utf-8')
        baseline=installer_tokens(source)
        changed=installer_tokens(source.replace('Geometry geometry{32,','Geometry geometry{40,',1))
        self.assertEqual(changed['UiRow'],40)
        self.assertEqual(changed['UiRowU']-baseline['UiRowU'],4)
        self.assertEqual(changed['UiHeadingPoints'],baseline['UiHeadingPoints'])
        with self.assertRaises(ValueError): installer_tokens(source.replace('Typography typography{','Typography removed{',1))
        with self.assertRaises(ValueError): installer_tokens(source.replace('Geometry geometry{32,','Geometry geometry{',1))

    def test_compiler_cache_tracks_stubs_and_ignores_its_own_receipt(self):
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root/"ISCC.exe").write_bytes(b"compiler")
            stub = root/"Setup.e64"
            stub.write_bytes(b"original stub")
            expected = compiler_inputs(root)
            (root/"banapig-toolchain.json").write_text("receipt", encoding="utf-8")
            self.assertEqual(expected, compiler_inputs(root))
            stub.write_bytes(b"changed stub")
            self.assertNotEqual(expected, compiler_inputs(root))

    def test_pe_machine_rejects_x86_truncation_and_invalid_offsets(self):
        import struct
        with tempfile.TemporaryDirectory() as temporary:
            path = Path(temporary)/"tool.exe"
            image = bytearray(134)
            image[:2] = b"MZ"
            struct.pack_into("<I", image, 60, 128)
            image[128:132] = b"PE\0\0"
            struct.pack_into("<H", image, 132, 0x8664)
            path.write_bytes(image)
            self.assertTrue(amd64(path))
            struct.pack_into("<H", image, 132, 0x14c)
            path.write_bytes(image)
            self.assertFalse(amd64(path))
            for invalid in (image[:63], image[:132], b"not a PE"):
                path.write_bytes(invalid)
                self.assertFalse(amd64(path))
            struct.pack_into("<I", image, 60, 0xffffffff)
            path.write_bytes(image)
            self.assertFalse(amd64(path))


class SmokeUnitsManifestTests(unittest.TestCase):
    """冒烟清单只能有一份来源。

    C++ 的 `SmokeRunner::units()` 与 `scripts/smoke-units.json` 必须逐项相同，
    否则打包冒烟会按过期清单断言。
    """

    def test_manifest_matches_the_cpp_table(self):
        import re

        repo = Path(__file__).resolve().parents[1]
        source = (repo/"src"/"ui"/"SmokeRunner.cpp").read_text(encoding="utf-8")
        start = source.index("const QVector<SmokeRunner::Unit>& SmokeRunner::units()")
        end = source.index("int SmokeRunner::expectedUnitCount()")
        keys = re.findall(r', "([a-z]+:[a-z@:]+)"\},', source[start:end])
        manifest = json.loads((repo/"scripts"/"smoke-units.json").read_text(encoding="utf-8"))["units"]
        self.assertEqual(keys, manifest)


class SmokeCoverageTests(unittest.TestCase):
    def test_duplicate_page_and_stale_image_are_rejected(self):
        from smoke_coverage import validate
        repo = Path(__file__).resolve().parents[1]
        manifest = json.loads((repo/"scripts/smoke-units.json").read_text())
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            records = []
            for index, unit in enumerate(manifest["units"]):
                target = next((d for d in manifest["destinations"] + manifest["compatibility"] if d["unit"] == unit),
                              manifest["destinations"][0])
                payload = unit.encode()
                (root/f"page-{index}.png").write_bytes(payload)
                records.append(dict(page=index, unit=unit, view=target["view"], area=target["area"],
                                    screenshot_sha256=hashlib.sha256(payload).hexdigest()))
            validate(records, manifest, root)
            records[-1]["view"] = 13
            records[-1]["area"] = 2
            with self.assertRaisesRegex(ValueError, "legacy:two"):
                validate(records, manifest, root)
            records[-1]["view"] = 0
            records[-1]["area"] = 1
            (root/"page-0.png").write_bytes(b"stale")
            with self.assertRaisesRegex(ValueError, "hash"):
                validate(records, manifest, root)


class SmokeScriptSyntaxTests(unittest.TestCase):
    """脚本必须能通过 PowerShell 语法解析。

    `ci_smoke.ps1` 曾在改造中留下一条位于循环体内、恒真的 `throw`：
    脚本能加载，但每次运行都会失败，而没有任何门禁读过它。
    """

    def test_ci_smoke_parses(self):
        import shutil
        import subprocess

        script = (Path(__file__).resolve().parents[1]/"scripts"/"ci_smoke.ps1").resolve()
        pwsh = shutil.which("pwsh") or shutil.which("powershell")
        if not pwsh:
            self.skipTest("PowerShell 不可用，无法校验脚本语法")
        quoted = str(script).replace("'", "''")
        command = ("$e=$null; $t=$null; "
                   f"[System.Management.Automation.Language.Parser]::ParseFile('{quoted}',[ref]$t,[ref]$e) | Out-Null; "
                   "if ($e.Count -gt 0) { Write-Output $e[0].Message; exit 1 } else { exit 0 }")
        result = subprocess.run([pwsh, "-NoProfile", "-Command", command],
                                capture_output=True, text=True)
        self.assertEqual(result.returncode, 0, result.stdout + result.stderr)


class BuildScriptTests(unittest.TestCase):
    """Exercise argument passing and failure propagation without invoking a compiler."""

    def run_driver(self, mode):
        import shutil
        import subprocess

        pwsh = shutil.which("pwsh") or shutil.which("powershell")
        if not pwsh:
            self.skipTest("PowerShell 不可用")
        with tempfile.TemporaryDirectory() as temporary:
            root = Path(temporary)
            (root / "bin").mkdir()
            (root / "bin" / "g++.exe").write_bytes(b"")
            trace = root / "trace.json"
            driver = root / "driver.ps1"
            driver.write_text(r'''
param($BuildScript,$Trace,$CompilerRoot,$Mode)
$env:BANAPIG_MINGW=$CompilerRoot
$global:BuildTrace=@()
$global:FailureMode=$Mode
function global:cmake {
    $global:BuildTrace+=,@($args)
    $global:LASTEXITCODE=0
    if($global:FailureMode -eq 'fail' -and $args[0] -eq '--build'){$global:LASTEXITCODE=17}
}
try {
    if($Mode -eq 'default'){& $BuildScript -Preset windows-mingw-open}
    elseif($Mode -eq 'invalid'){& $BuildScript -Preset windows-mingw-open -Targets '--clean-first'}
    else{& $BuildScript -Preset windows-mingw-open -Targets Banapig,banapig_flat_workspace_tests}
    ConvertTo-Json -InputObject @($global:BuildTrace) -Depth 5 | Set-Content -LiteralPath $Trace -Encoding utf8
    exit 0
} catch {
    ConvertTo-Json -InputObject @($global:BuildTrace) -Depth 5 | Set-Content -LiteralPath $Trace -Encoding utf8
    exit 9
}
''', encoding="utf-8")
            script = Path(__file__).resolve().parents[1] / "scripts" / "build.ps1"
            result = subprocess.run([pwsh, "-NoProfile", "-File", str(driver),
                                     "-BuildScript", str(script), "-Trace", str(trace),
                                     "-CompilerRoot", str(root), "-Mode", mode],
                                    capture_output=True, text=True, timeout=30)
            return result.returncode, json.loads(trace.read_text(encoding="utf-8-sig"))

    def test_default_remains_full_build(self):
        code, calls = self.run_driver("default")
        self.assertEqual(code, 0)
        self.assertEqual(len(calls), 2)
        self.assertEqual(calls[1], ["--build", "--preset", "windows-mingw-open", "--parallel", "4"])

    def test_selected_targets_are_distinct_arguments(self):
        code, calls = self.run_driver("selected")
        self.assertEqual(code, 0)
        self.assertEqual(calls[1][-3:], ["--target", "Banapig", "banapig_flat_workspace_tests"])

    def test_failed_target_does_not_fall_back_to_full_build(self):
        code, calls = self.run_driver("fail")
        self.assertEqual(code, 9)
        self.assertEqual(len(calls), 2)
        self.assertEqual(calls[1][-3:], ["--target", "Banapig", "banapig_flat_workspace_tests"])

    def test_flags_cannot_be_passed_as_targets(self):
        code, calls = self.run_driver("invalid")
        self.assertEqual(code, 9)
        self.assertEqual(calls, [])


class PortablePayloadTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.stage = Path(self.temp.name)/"portable"
        self.stage.mkdir()
        self.repo = Path(__file__).resolve().parents[1]
        self.plan_path = self.repo/"scripts/package-files.json"
        self.plan = load_plan(self.plan_path)
        # Deliberately fake only deployment bytes; copy real license/user assets.
        for name in self.plan["deployed_files"]:
            target = self.stage/name
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(b"isolated deployed dependency")

    def tearDown(self):
        self.temp.cleanup()

    def manifest(self):
        records = [{"path": p.relative_to(self.stage).as_posix(), "bytes": p.stat().st_size, "sha256": sha256(p)}
                   for p in self.stage.rglob("*") if p.is_file() and p.name != "package-manifest.json"]
        (self.stage/"package-manifest.json").write_text(json.dumps({"files": records}))

    def test_curated_payload_keeps_runtime_licenses_and_sanitizes_provenance(self):
        stage_payload(self.repo, self.stage, self.plan)
        self.manifest()
        self.assertGreater(verify_payload(self.stage, self.plan), 20)
        self.assertFalse((self.stage/"docs").exists())
        self.assertFalse((self.stage/"scripts").exists())
        self.assertFalse((self.stage/"dependencies.lock.json").exists())
        self.assertTrue((self.stage/"licenses/LGPL-3.0.txt").is_file())
        self.assertTrue((self.stage/"licenses/twemoji-NOTICE.md").is_file())
        for license_file in (self.repo/"licenses").glob("*.txt"):
            self.assertEqual(license_file.read_bytes(), (self.stage/"licenses"/license_file.name).read_bytes())
        provenance = json.loads((self.stage/"cores/manifest.json").read_text(encoding="utf-8"))
        self.assertNotIn("source", provenance)
        self.assertIn("source_commit", provenance)
        for name in ("README.txt", "licenses/README.md", "cores/manifest.json"):
            text = (self.stage/name).read_text(encoding="utf-8")
            self.assertNotIn("@CORE_VERSION@", text)
            self.assertNotIn("E:/Code", text)
            self.assertNotRegex(text, r"(?<![A-Za-z])[A-Za-z]:[/\\]")

    def test_unknown_deployed_dependency_and_missing_tls_are_rejected(self):
        extra = self.stage/"unexpected.dll"
        extra.write_bytes(b"unreviewed dependency")
        with self.assertRaisesRegex(ValueError, "extra"):
            stage_payload(self.repo, self.stage, self.plan)
        extra.unlink()
        (self.stage/"tls/qschannelbackend.dll").unlink()
        with self.assertRaisesRegex(ValueError, "missing"):
            stage_payload(self.repo, self.stage, self.plan)

    def test_injected_user_data_tampering_and_missing_license_are_rejected(self):
        stage_payload(self.repo, self.stage, self.plan)
        self.manifest()
        extra = self.stage/"subscription.yaml"
        extra.write_bytes(b"must never ship user data")
        with self.assertRaisesRegex(ValueError, "extra"):
            verify_payload(self.stage, self.plan)
        extra.unlink()
        (self.stage/"README.txt").write_bytes(b"changed after manifest")
        with self.assertRaisesRegex(ValueError, "integrity"):
            verify_payload(self.stage, self.plan)
        self.manifest()
        (self.stage/"licenses/yaml-cpp-MIT.txt").unlink()
        with self.assertRaisesRegex(ValueError, "missing"):
            verify_payload(self.stage, self.plan)

    def test_plan_rejects_unsafe_paths_and_case_collisions(self):
        for target in ("../private", "C:/private", "licenses/../private", "\\private"):
            changed = json.loads(self.plan_path.read_text(encoding="utf-8"))
            changed["assets"][0]["target"] = target
            path = Path(self.temp.name)/"bad-plan.json"
            path.write_text(json.dumps(changed))
            with self.assertRaises(ValueError):
                load_plan(path)
        changed["assets"][0]["target"] = "banapig.EXE"
        path.write_text(json.dumps(changed))
        with self.assertRaisesRegex(ValueError, "duplicate"):
            load_plan(path)

    def test_changed_manifest_cannot_hide_missing_payload(self):
        stage_payload(self.repo, self.stage, self.plan)
        (self.stage/"tls/qschannelbackend.dll").unlink()
        self.manifest()
        with self.assertRaisesRegex(ValueError, "missing"):
            verify_payload(self.stage, self.plan)


class WireGuardQualificationTests(unittest.TestCase):
    def test_missing_dns_old_runtime_and_changed_helper_are_rejected(self):
        from release_gate import validate_wireguard_report
        files = {name: hashlib.sha256(name.encode()).hexdigest() for name in
                 ("Banapig.exe", "BanapigTunService.exe", "BanapigWireGuard.exe", "mihomo.exe", "wintun.dll")}
        report = dict(runtime_fingerprint="current", controlled_vm=True, vm_id="synthetic",
                      assets=dict(files), resolver_observed=True, restore_confirmed=True,
                      network_snapshots=dict(before="before.json", during="during.json", after="after.json"))
        names = {stage+".json": dict(stage=stage, vm_id="synthetic", runtime_fingerprint="current",
                    observed_at=f"2026-11-30T00:00:0{index}+00:00", interfaces=[], routes=[], dns=[])
                 for index,stage in enumerate(("before", "during", "after"))}
        report.update(interface_id="wg", expected_dns=["10.42.0.53"])
        names["during.json"].update(interfaces=[{"id":"wg"}], routes=[{"interface_id":"wg"}],
                                   dns=[{"interface_id":"wg", "servers":["10.42.0.53"]}])
        names["before.json"]["peers"]=[dict(id="peer",rx_bytes="0",tx_bytes="0")]
        names["during.json"]["peers"]=[dict(id="peer",rx_bytes="123",tx_bytes="321")]
        validate_wireguard_report("wireguard_dns", report, "current", files, names)
        report["resolver_observed"] = False
        with self.assertRaisesRegex(ValueError, "DNS"):
            validate_wireguard_report("wireguard_dns", report, "current", files, names)
        report["resolver_observed"] = True
        with self.assertRaisesRegex(ValueError, "another runtime"):
            validate_wireguard_report("wireguard_dns", report, "next-runtime", files, names)
        report["network_snapshots"]["during"] = "before.json"
        with self.assertRaisesRegex(ValueError, "distinct"):
            validate_wireguard_report("wireguard_dns", report, "current", files, names)
        report["network_snapshots"]["during"] = "during.json"
        report["requests"] = [dict(path=path, request_id="same", destination_observed=True)
                              for path in ("proxy", "wireguard", "direct")]
        with self.assertRaisesRegex(ValueError, "distinct request"):
            validate_wireguard_report("wireguard_coexistence", report, "current", files, names)
        for index,request in enumerate(report["requests"]):
            request.update(request_id=str(index), expected_exit="expected")
        names["during.json"]["request_observations"] = [
            dict(request_id=r["request_id"], path=r["path"], destination_received=True,
                 observed_exit="expected", interface_id="wg", peer_id="peer")
            for r in report["requests"]]
        validate_wireguard_report("wireguard_coexistence", report, "current", files, names)
        names["during.json"]["request_observations"][0]["interface_id"]="missing"
        with self.assertRaisesRegex(ValueError, "interface"):
            validate_wireguard_report("wireguard_coexistence", report, "current", files, names)
        names["during.json"]["request_observations"][0]["interface_id"]="wg"
        names["during.json"]["peers"][0]["tx_bytes"]="0"
        with self.assertRaisesRegex(ValueError, "deltas"):
            validate_wireguard_report("wireguard_coexistence", report, "current", files, names)
        names["during.json"]["peers"][0]["tx_bytes"]="321"
        names["during.json"]["dns"]=[]
        with self.assertRaisesRegex(ValueError, "resolver"):
            validate_wireguard_report("wireguard_dns", report, "current", files, names)
        names["during.json"]["dns"]=[{"interface_id":"wg","servers":["10.42.0.53"]}]
        report.update(address_families=["ipv4","ipv6"], peer_observed=True,peer_id="peer")
        with self.assertRaisesRegex(ValueError, "dual-stack"):
            validate_wireguard_report("wireguard_split", report, "current", files, names)
        names["during.json"]["routes"]=[dict(interface_id="wg",family=family) for family in ("ipv4","ipv6")]
        names["during.json"]["peers"][0].update(handshake_observed=True,interface_id="wg")
        validate_wireguard_report("wireguard_split", report, "current", files, names)
        names["during.json"]["peers"][0]["interface_id"]="other"
        with self.assertRaisesRegex(ValueError, "handshake"):
            validate_wireguard_report("wireguard_split", report, "current", files, names)
        names["during.json"]["peers"][0]["interface_id"]="wg"
        report.update(faults=["disconnect","service_crash","network_change","external_modification"],
                      ownership_preserved=True,recovery_journal_verified=True)
        with self.assertRaisesRegex(ValueError, "individual"):
            validate_wireguard_report("wireguard_recovery", report, "current", files, names)
        report["requests"][0]["destination_observed"] = "false"
        with self.assertRaisesRegex(ValueError, "destination"):
            validate_wireguard_report("wireguard_coexistence", report, "current", files, names)
        report["assets"]["BanapigWireGuard.exe"] = "old-helper"
        with self.assertRaisesRegex(ValueError, "asset"):
            validate_wireguard_report("wireguard_dns", report, "current", files, names)


class ReleaseToolsTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = Path(self.temp.name)
        self.app = self.root/"Banapig.exe"; self.app.write_bytes(b"isolated-test-binary")
        self.core = self.root/"mihomo.exe"; self.core.write_bytes(b"isolated-test-core")
        self.evidence = {"schema": 1, "executable_sha256": sha256(self.app), "core_sha256": sha256(self.core), "checks": {}}
        self.path = self.root/"evidence.json"

    def tearDown(self):
        self.temp.cleanup()

    def gate(self):
        self.path.write_text(json.dumps(self.evidence))
        return evaluate(self.path,self.app,self.core)

    def report(self,seconds=30,completed=True,gap=15):
        path=self.root/"qa.json"; stream=self.root/"qa.samples.jsonl"
        times=list(range(0,seconds+1,gap))
        if times[-1]!=seconds: times.append(seconds)
        rows=[{"elapsed_seconds":t,"client":{"pid":1,"private_bytes":30*1024**2,"working_set":40*1024**2,"cpu_seconds":t*.001,"handles":40,"threads":4},
               "core":{"pid":2,"private_bytes":70*1024**2,"working_set":80*1024**2,"cpu_seconds":t*.002,"handles":50,"threads":7}} for t in times]
        stream.write_text("".join(json.dumps(row)+"\n" for row in rows))
        report={"status":"completed" if completed else "running","failure":"","samples_file":stream.name,"samples_sha256":sha256(stream),"sample_count":len(rows),"elapsed_seconds":seconds,
                "environment":{"logical_processors":8},"scope":"lightweight tray idle","executable_sha256":sha256(self.app),"core_sha256":sha256(self.core),"fixture_sha256":"fixture",
                "gui_released":True,"core_ready_ms":200,"menu_preparation_p95_ms":1,"node_sort_p95_ms":1,"system_writes_blocked":True}
        path.write_text(json.dumps(report)); return path,stream

    def test_pinned_release_core_manifest_and_service_agree(self):
        repo=Path(__file__).resolve().parents[1]
        locked=json.loads((repo/"dependencies.lock.json").read_text(encoding="utf-8"))["mihomo-release"]
        manifest=json.loads((repo/"cores/manifest.json").read_text(encoding="utf-8-sig"))
        pin=re.search(r'TunCoreSha256 = "([a-f0-9]{64})"', (repo/"src/domain/TunPolicy.h").read_text(encoding="utf-8")).group(1)
        self.assertEqual(locked["executable_sha256"],pin)
        self.assertEqual(manifest["executable_sha256"],pin)
        self.assertEqual(manifest["version"],locked["version"])
        self.assertEqual(manifest["origin"],locked["origin"])
        self.assertEqual(manifest["source_commit"],locked["source_commit"])
        self.assertIn(locked["version"],manifest["reported_version"][0])
        self.assertEqual(sha256(repo/"cores/mihomo.exe"),pin)

    def test_ci_tag_is_exact_version_not_arbitrary_input(self):
        source="project(Banapig VERSION 1.17.0 LANGUAGES C CXX)"
        self.assertEqual(version_tag(source,"v1.17.0"),"1.17.0")
        for bad in ("v1.16.0", "v1.17.0;echo injected", "../v1.17.0", "v1.17.0-rc1"):
            with self.assertRaises(ValueError): version_tag(source,bad)
        with self.assertRaises(ValueError): version_tag("project(invalid)")

    def test_missing_checks_never_qualify(self):
        result=self.gate(); self.assertFalse(result["release_qualified"]); self.assertEqual(len(result["blockers"]),len(REQUIRED))

    def test_changed_binary_invalidates_all_evidence(self):
        self.app.write_bytes(b"different-binary"); self.assertEqual(self.gate()["checks"],{})

    def test_pass_labels_without_artifacts_are_rejected(self):
        self.evidence["checks"]={key:{"status":"pass","artifacts":[]} for key in REQUIRED}; self.assertFalse(self.gate()["release_qualified"])

    def test_short_and_running_runs_do_not_become_72h(self):
        path,_=self.report(); summary=summarize(path); self.assertFalse(summary["ten_minute_idle_evidence"]); self.assertFalse(summary["stability_72h_evidence"])
        path,_=self.report(600,False); self.assertFalse(summarize(path)["ten_minute_idle_evidence"])

    def test_ten_minute_scope_and_cpu_denominator(self):
        path,_=self.report(600); summary=summarize(path); self.assertTrue(summary["ten_minute_idle_evidence"]); self.assertAlmostEqual(summary["client"]["cpu_average_percent"],.0125); self.assertFalse(summary["stability_72h_evidence"])

    def test_one_hour_observation_is_separate_from_72h(self):
        path,_=self.report(3599); self.assertFalse(summarize(path)["one_hour_observation_evidence"])
        path,_=self.report(3600); summary=summarize(path)
        self.assertTrue(summary["one_hour_observation_evidence"])
        self.assertFalse(summary["stability_72h_evidence"])
        path,_=self.report(3600,False); self.assertFalse(summarize(path)["one_hour_observation_evidence"])

    def test_sleep_gap_and_tampering_are_rejected(self):
        path,_=self.report(72*3600,gap=3600); self.assertFalse(summarize(path)["stability_72h_evidence"])
        path,stream=self.report(600); stream.write_text(stream.read_text().replace('"pid": 1','"pid": 3')); self.assertRaises(ValueError,summarize,path)

    def test_stability_requires_complete_stream(self):
        path,_=self.report(72*3600); self.assertTrue(summarize(path)["stability_72h_evidence"])
        report=json.loads(path.read_text()); report["sample_count"]+=1; path.write_text(json.dumps(report)); self.assertRaises(ValueError,summarize,path)

    def test_stream_path_traversal_is_rejected(self):
        path,_=self.report(); report=json.loads(path.read_text()); report["samples_file"]="../private.json"; path.write_text(json.dumps(report)); self.assertRaises(ValueError,summarize,path)

    def test_corrupt_xml_not_accepted(self):
        xml=self.root/"tests.xml"; xml.write_text('<TestCase><Incident type="pass"/><Incident type="fail"/><Incident type="pass"/></TestCase>')
        self.evidence["checks"]["automated"]={"status":"pass","artifacts":[{"path":str(xml),"sha256":sha256(xml)}]}; self.assertFalse(self.gate()["checks"]["automated"])



class BrandInputClosureTests(unittest.TestCase):
    def fixture(self,root):
        import shutil
        source=Path(__file__).resolve().parents[1]
        for name in ['resources/brand','docs/design/banapig-assets']:
            shutil.copytree(source/name,root/name)
        (root/'scripts').mkdir();shutil.copyfile(source/'scripts/banapig_brand_art.py',root/'scripts/banapig_brand_art.py')
        shutil.copyfile(source/'resources/brand.qrc',root/'resources/brand.qrc')
    def test_brand_closure_rejects_tampering_and_stale_master(self):
        from check_brand_assets import verify
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);self.fixture(root);self.assertEqual(verify(root),14)
            file=root/'resources/brand/banapig-icon-16.png';original=file.read_bytes();file.write_bytes(original+b'changed')
            with self.assertRaises(ValueError):verify(root)
            file.write_bytes(original);master=root/'scripts/banapig_brand_art.py';master.write_bytes(master.read_bytes()+b'\n# edited')
            with self.assertRaises(ValueError):verify(root)
    def test_wordmark_svg_must_match_the_approved_paths_even_with_rehashed_exports(self):
        from check_brand_assets import verify
        import hashlib
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);self.fixture(root)
            name='banapig-wordmark-dark.svg'
            changed=(root/'resources/brand'/name).read_bytes().replace(b'M10 10',b'M11 10',1)
            for folder in ['resources/brand','docs/design/banapig-assets']:
                (root/folder/name).write_bytes(changed)
            record=root/'resources/brand/manifest.json';data=json.loads(record.read_text())
            data['files'][name]=hashlib.sha256(changed).hexdigest();record.write_text(json.dumps(data))
            with self.assertRaisesRegex(ValueError,'SVG differs from approved'):
                verify(root)

    def test_brand_master_checkout_line_endings_preserve_identity(self):
        from check_brand_assets import verify,master_hashes
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);self.fixture(root);master=root/'scripts/banapig_brand_art.py'
            original=master.read_bytes().replace(b'\r\n',b'\n')
            for content in (original,original.replace(b'\n',b'\r\n'),original):
                master.write_bytes(content);self.assertEqual(verify(root),14)
            record=root/'resources/brand/manifest.json';data=json.loads(record.read_text());data['master_sha256']=master_hashes(master)[0];record.write_text(json.dumps(data))
            master.write_bytes(original.replace(b'\n',b'\r\n'));self.assertEqual(verify(root),14)
            master.write_bytes(original+b'\n# actual code change')
            with self.assertRaises(ValueError):verify(root)
    def test_production_assets_are_not_documentation_only_paths(self):
        import fnmatch,re
        source=Path(__file__).resolve().parents[1]
        ignored=re.findall(r"- '([^']+)'",(source/'.github/workflows/windows.yml').read_text(encoding='utf-8'))
        self.assertFalse(any(fnmatch.fnmatchcase('resources/brand/banapig-app-icon.ico',pattern) for pattern in ignored))


class ReleasePreflightTests(unittest.TestCase):
    def release_event(self):
        base = 'Banapig-0.1.7'
        payloads = [base + suffix for suffix in ('-windows-x64-portable.zip', '-windows-x64-managed.zip',
                    '-windows-x64-update.zip', '-windows-x64-installer.exe', '-source.zip', '-source-mihomo.zip')]
        names = payloads + [name + '.sha256' for name in payloads] + [base + '-source.json', 'package-verification.json']
        return {'release': {'tag_name': 'v0.1.7', 'assets': [{'name': name, 'size': 1, 'digest': 'sha256:' + 'a' * 64} for name in names]}}

    def test_release_event_empty_builds_complete_reuses(self):
        from ci_release_check import release_event_requires_build
        event = self.release_event()
        self.assertFalse(release_event_requires_build(event, '0.1.7'))
        event['release']['assets'] = []
        self.assertTrue(release_event_requires_build(event, '0.1.7'))

    def test_new_releases_require_both_signed_metadata_assets(self):
        from ci_release_check import release_event_requires_build
        event=self.release_event()
        event['release']['tag_name']='v0.1.9'
        for asset in event['release']['assets']:
            asset['name']=asset['name'].replace('0.1.7','0.1.9')
        with self.assertRaises(ValueError): release_event_requires_build(event,'0.1.9')
        for name in ('Banapig-0.1.9-update.json','Banapig-0.1.9-update.json.sig'):
            event['release']['assets'].append(dict(name=name,size=123,digest='sha256:'+'b'*64))
        self.assertFalse(release_event_requires_build(event,'0.1.9'))
        event['release']['assets'].pop()
        with self.assertRaises(ValueError): release_event_requires_build(event,'0.1.9')

    def test_release_event_any_missing_or_duplicate_asset_fails(self):
        from ci_release_check import release_event_requires_build
        for index in range(14):
            event = self.release_event()
            del event['release']['assets'][index]
            with self.assertRaises(ValueError):
                release_event_requires_build(event, '0.1.7')
        event = self.release_event()
        event['release']['assets'].append(event['release']['assets'][0])
        with self.assertRaises(ValueError):
            release_event_requires_build(event, '0.1.7')

    def test_release_event_invalid_metadata_or_wrong_version_fails(self):
        from ci_release_check import release_event_requires_build
        for field, value in [('digest', None), ('digest', 'sha256:wrong'), ('size', 0), ('size', True)]:
            event = self.release_event()
            event['release']['assets'][0][field] = value
            with self.assertRaises(ValueError):
                release_event_requires_build(event, '0.1.7')
        for event in ({}, {'release': {'tag_name': 'v0.1.7'}}, {'release': {'tag_name': 'v9.0.0', 'assets': []}}):
            with self.assertRaises(ValueError):
                release_event_requires_build(event, '0.1.7')

    def test_workflow_uses_the_release_preflight_result(self):
        source = Path(__file__).resolve().parents[1]
        workflow = (source / '.github/workflows/windows.yml').read_text(encoding='utf-8')
        self.assertIn('needs: release_preflight', workflow)
        self.assertIn("needs.release_preflight.result == 'success'", workflow)
        self.assertIn("needs.release_preflight.outputs.build_required == 'true'", workflow)
        self.assertNotIn('github.event.release.assets[0]', workflow)

    def test_dispatch_checks_out_the_requested_tag_and_retains_diagnostics(self):
        workflow=(Path(__file__).resolve().parents[1]/'.github/workflows/windows.yml').read_text(encoding='utf-8')
        self.assertIn("github.event_name == 'workflow_dispatch' && format('refs/tags/{0}', inputs.release_tag)",workflow)
        self.assertIn('./scripts/test.ps1 -Preset windows-ci -StrictFlaky',workflow)
        self.assertIn('build/test-temp/ctest-*.log',workflow)
        self.assertIn('> published-assets.json',workflow)
        self.assertIn('all uploaded asset digests/sizes',workflow)

    def test_notes_missing_wrong_version_and_empty_body(self):
        from ci_release_check import release_inputs
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory);(root/"CMakeLists.txt").write_text("project(Banapig VERSION 0.1.2 LANGUAGES C CXX)")
            with self.assertRaises(ValueError): release_inputs(root)
            notes=root/"resources/releases/0.1.2.md";notes.parent.mkdir(parents=True)
            for invalid in ("# Banapig 0.1.1\nChanges", "# Banapig 0.1.2\n"):
                notes.write_text(invalid)
                with self.assertRaises(ValueError): release_inputs(root)
            notes.write_text("# Banapig 0.1.2\nActual changes")
            self.assertEqual(release_inputs(root,"v0.1.2"),"0.1.2")
            with self.assertRaises(ValueError): release_inputs(root,"v0.1.1")

    def test_source_identity_rejects_dirty_untracked_and_other_commit(self):
        import subprocess
        from ci_release_check import source_revision
        with tempfile.TemporaryDirectory() as directory:
            root=Path(directory)
            def git(*args):
                return subprocess.run(["git","-C",str(root),*args],check=True,capture_output=True,text=True).stdout.strip()
            git("init");git("config","user.name","Test");git("config","user.email","test@example.invalid")
            cmake=root/"CMakeLists.txt";cmake.write_text("project(Banapig VERSION 0.1.2 LANGUAGES C CXX)")
            notes=root/"resources/releases/0.1.2.md";notes.parent.mkdir(parents=True);notes.write_text("# Banapig 0.1.2\nChanges")
            git("add",".");git("commit","-m","fixture");first=git("rev-parse","HEAD")
            self.assertEqual(source_revision(root,"HEAD","Banapig-0.1.2-source"),first)
            cmake.write_text(cmake.read_text()+"\n# dirty")
            with self.assertRaises(ValueError): source_revision(root,"HEAD","Banapig-0.1.2-source")
            git("restore","CMakeLists.txt");extra=root/"src/untracked.cpp";extra.parent.mkdir();extra.write_text("// new")
            with self.assertRaises(ValueError): source_revision(root,"HEAD","Banapig-0.1.2-source")
            git("add",".");git("commit","-m","second")
            with self.assertRaises(ValueError): source_revision(root,first,"Banapig-0.1.2-source")
            with self.assertRaises(ValueError): source_revision(root,"HEAD","Banapig-0.1.1-source")

if __name__=="__main__": unittest.main()
