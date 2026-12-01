"""Fail closed: candidate artifacts alone never qualify a release."""
import argparse
import json
from datetime import datetime
import xml.etree.ElementTree as ET
from pathlib import Path
from qualification_summary import sha256, summarize

REQUIRED = ("automated", "native_ui", "package", "win10_clean", "win11_clean", "system_proxy", "autostart_login",
            "explorer_restart", "sleep_wake", "stability72h", "performance", "comparison", "licenses",
            "wireguard_split", "wireguard_dns", "wireguard_coexistence", "wireguard_recovery")


def validate_wireguard_report(key, data, fingerprint, package_files, snapshot_documents):
    if not fingerprint or data.get("runtime_fingerprint") != fingerprint:
        raise ValueError("WG evidence belongs to another runtime")
    if data.get("controlled_vm") is not True or not data.get("vm_id"):
        raise ValueError("WG evidence requires an identified controlled VM")
    assets = data.get("assets", {})
    required_assets = ("Banapig.exe", "BanapigTunService.exe", "BanapigWireGuard.exe", "mihomo.exe", "wintun.dll")
    for name in required_assets:
        if not package_files.get(name) or assets.get(name) != package_files[name]:
            raise ValueError(f"WG asset differs from qualified package: {name}")
    snapshots = data.get("network_snapshots", {})
    names = [snapshots.get(stage) for stage in ("before", "during", "after")]
    if len(set(names)) != 3 or any(name not in snapshot_documents for name in names):
        raise ValueError("WG requires three distinct before/during/after snapshots")
    times = []
    for stage, name in zip(("before", "during", "after"), names):
        observed = snapshot_documents[name]
        if (observed.get("stage") != stage or observed.get("vm_id") != data["vm_id"]
                or observed.get("runtime_fingerprint") != fingerprint):
            raise ValueError("WG snapshot stage, VM or runtime differs")
        timestamp = datetime.fromisoformat(observed.get("observed_at", ""))
        if timestamp.tzinfo is None:
            raise ValueError("WG snapshot timestamp requires timezone")
        times.append(timestamp)
        if any(not isinstance(observed.get(field), list) for field in ("interfaces", "routes", "dns")):
            raise ValueError("WG snapshot lacks network observations")
    if not times[0] < times[1] < times[2]:
        raise ValueError("WG snapshot chronology is invalid")
    before, during, after = [snapshot_documents[name] for name in names]
    interface_ids = {item.get("id") for item in during["interfaces"] if isinstance(item, dict)}
    route_interfaces = {item.get("interface_id") for item in during["routes"] if isinstance(item, dict)}
    if key == "wireguard_coexistence":
        requests = data.get("requests", [])
        if {r.get("path") for r in requests} != {"proxy", "wireguard", "direct"}:
            raise ValueError("WG requires all three actual traffic paths")
        ids = [r.get("request_id") for r in requests]
        if any(not isinstance(item, str) or not item for item in ids) or len(set(ids)) != len(ids):
            raise ValueError("WG traffic requires distinct request IDs")
        actual = snapshot_documents[names[1]].get("request_observations", [])
        for request in requests:
            match = [r for r in actual if r.get("request_id") == request["request_id"]]
            if len(match) != 1:
                raise ValueError("WG request lacks a unique destination observation")
            observed = match[0]
            if (request.get("destination_observed") is not True
                    or observed.get("destination_received") is not True
                    or observed.get("path") != request["path"]
                    or not request.get("expected_exit")
                    or observed.get("observed_exit") != request["expected_exit"]
                    or observed.get("interface_id") not in interface_ids
                    or observed.get("interface_id") not in route_interfaces):
                raise ValueError("WG destination, exit or interface evidence does not match")
            if request["path"] == "wireguard":
                peer_id = observed.get("peer_id")
                previous = [peer for peer in before.get("peers", []) if peer.get("id") == peer_id]
                current = [peer for peer in during.get("peers", []) if peer.get("id") == peer_id]
                if not peer_id or len(previous) != 1 or len(current) != 1:
                    raise ValueError("WG request lacks paired peer observations")
                for field in ("rx_bytes", "tx_bytes"):
                    if (not str(previous[0].get(field, "")).isdigit()
                            or not str(current[0].get(field, "")).isdigit()
                            or int(current[0][field]) <= int(previous[0][field])):
                        raise ValueError("WG request lacks positive peer counter deltas")
    elif key == "wireguard_dns":
        expected = data.get("expected_dns", [])
        target_interface = data.get("interface_id")
        if (not expected or target_interface not in interface_ids
                or any(not isinstance(value, str) or not value for value in expected)):
            raise ValueError("WG DNS target interface and expected resolvers are missing")
        applied = [row for row in during["dns"] if row.get("interface_id") == target_interface]
        if len(applied) != 1 or applied[0].get("servers") != expected:
            raise ValueError("WG DNS actual resolver configuration differs")
        if before["dns"] != after["dns"]:
            raise ValueError("WG DNS before/after restoration differs")
        if data.get("resolver_observed") is not True or data.get("restore_confirmed") is not True:
            raise ValueError("WG DNS application and restoration are unverified")
    elif key == "wireguard_split":
        interface_id = data.get("interface_id")
        if not interface_id or interface_id not in interface_ids:
            raise ValueError("WG split interface observation missing")
        families = {route.get("family") for route in during["routes"]
                    if route.get("interface_id") == interface_id}
        if not {"ipv4", "ipv6"}.issubset(families):
            raise ValueError("WG split dual-stack route observations missing")
        peer_id = data.get("peer_id")
        if not peer_id or not any(peer.get("id") == peer_id and peer.get("interface_id") == interface_id
                                  and peer.get("handshake_observed") is True
                                  for peer in during.get("peers", [])):
            raise ValueError("WG split peer handshake observation missing")
        if set(data.get("address_families", [])) != {"ipv4", "ipv6"} or data.get("peer_observed") is not True:
            raise ValueError("WG split routes require both families and real peer observations")
    elif key == "wireguard_recovery":
        fault_reports = data.get("fault_reports", [])
        required_faults = {"disconnect", "service_crash", "network_change", "external_modification"}
        if {record.get("fault") for record in fault_reports} != required_faults:
            raise ValueError("WG recovery lacks individual fault reports")
        for record in fault_reports:
            stages = record.get("snapshots", {})
            selected = [snapshot_documents.get(stages.get(stage), {}) for stage in ("before", "during", "after")]
            if any(not item for item in selected):
                raise ValueError("WG fault is missing network snapshots")
            for stage, item in zip(("before", "during", "after"), selected):
                if (item.get("stage") != stage or item.get("vm_id") != data["vm_id"]
                        or item.get("runtime_fingerprint") != fingerprint):
                    raise ValueError("WG fault snapshot belongs to another context")
            original, changed, restored = selected
            if not changed.get("interfaces") or not changed.get("routes"):
                raise ValueError("WG recovery lacks observed network resources")
            journal = snapshot_documents.get(record.get("journal"), {})
            if (journal.get("vm_id") != data["vm_id"] or journal.get("runtime_fingerprint") != fingerprint
                    or journal.get("fault") != record["fault"] or not journal.get("entries")):
                raise ValueError("WG recovery journal missing or mismatched")
            if record["fault"] == "external_modification":
                if (not changed.get("external_resources")
                        or changed["external_resources"] != restored.get("external_resources")
                        or journal.get("foreign_writes_skipped") is not True):
                    raise ValueError("WG external resources were not preserved")
            elif any(original.get(field) != restored.get(field) for field in ("interfaces", "routes", "dns")):
                raise ValueError("WG network resources were not restored")
        if not {"disconnect", "service_crash", "network_change", "external_modification"}.issubset(data.get("faults", [])):
            raise ValueError("WG fault recovery coverage is incomplete")
        if data.get("ownership_preserved") is not True or data.get("recovery_journal_verified") is not True:
            raise ValueError("WG recovery ownership or journal is unverified")


def xml_pass(path):
    root = ET.parse(path).getroot()
    incidents = root.findall(".//Incident")
    return len(incidents) >= 3 and all(i.get("type") == "pass" for i in incidents)


def evaluate(evidence_path, app_path, core_path):
    path = Path(evidence_path)
    evidence = json.loads(path.read_text(encoding="utf-8-sig"))
    app_hash, core_hash = sha256(app_path), sha256(core_path)
    blocks = []
    if evidence.get("schema") != 1 or evidence.get("executable_sha256") != app_hash or evidence.get("core_sha256") != core_hash:
        return {"release_qualified": False, "blockers": ["证据未绑定当前 EXE/内核"], "checks": {}}
    results = {}
    for key in REQUIRED:
        check = evidence.get("checks", {}).get(key, {})
        if check.get("status") != "pass":
            blocks.append(f"{key}: {check.get('status', 'not_run')}"); results[key] = False; continue
        try:
            files = check.get("artifacts", [])
            if not files:
                raise ValueError("缺少证据文件")
            artifacts = []
            for file in files:
                artifact = Path(file["path"])
                if not artifact.is_absolute():
                    artifact = path.parent / artifact
                if sha256(artifact) != file["sha256"]:
                    raise ValueError("证据文件已变化")
                artifacts.append(artifact)
            if key in ("automated", "native_ui"):
                xmls = [a for a in artifacts if a.suffix == ".xml"]
                if not xmls or not all(xml_pass(a) for a in xmls):
                    raise ValueError("测试 XML 包含失败/跳过或缺少实际案例")
            elif key == "stability72h":
                summary = summarize(artifacts[0])
                if not summary["stability_72h_evidence"] or summary["executable_sha256"] != app_hash or summary["core_sha256"] != core_hash:
                    raise ValueError("不足真实连续 72h，或二进制不一致/采样中断/持续增长")
            elif key == "performance":
                summaries = [summarize(a) for a in artifacts]
                if {s["scope"] for s in summaries} != {"GUI idle", "lightweight tray idle"}:
                    raise ValueError("须分别测量 GUI 与托盘")
                for s in summaries:
                    if not s["ten_minute_idle_evidence"] or s["executable_sha256"] != app_hash or s["core_sha256"] != core_hash:
                        raise ValueError("须为同版完整十分钟实际测量")
                    if s["client"]["private_mib_p95"] > 55 or (s["scope"] == "lightweight tray idle" and s["client"]["cpu_average_percent"] > .5) or s["core_ready_ms"] > 5000:
                        raise ValueError("超过当前内存/CPU/内核就绪预算")
            elif key == "package":
                data = json.loads(artifacts[0].read_text(encoding="utf-8-sig"))
                if data.get("executable_sha256") != app_hash or data.get("core_sha256") != core_hash or not data.get("files"):
                    raise ValueError("包清单未绑定当前二进制")
                for file in data["files"]:
                    relative = file["path"].replace("\\", "/")
                    if Path(relative).is_absolute() or ".." in Path(relative).parts or ":" in relative:
                        raise ValueError("包清单含不安全路径")
                    if sha256(artifacts[0].parent/relative) != file["sha256"]:
                        raise ValueError("包中文件不匹配清单")
                if len(artifacts)<2 or not json.loads(artifacts[1].read_text(encoding="utf-8-sig")).get("tls_available"):
                    raise ValueError("缺少当前包 TLS 实际运行证据")
                if evidence.get("runtime_fingerprint") != data.get("runtime_fingerprint"):
                    raise ValueError("运行依赖未绑定当前包")
            else:
                data = json.loads(artifacts[0].read_text(encoding="utf-8-sig"))
                if data.get("executable_sha256") != app_hash or data.get("core_sha256") != core_hash or data.get("result") != "pass":
                    raise ValueError("验收结果未绑定当前包")
                if key.startswith("wireguard_"):
                    package_check = evidence.get("checks", {}).get("package", {})
                    package_artifacts = package_check.get("artifacts", [])
                    if not package_artifacts:
                        raise ValueError("WG requires qualified package manifest")
                    package_path = Path(package_artifacts[0]["path"])
                    if not package_path.is_absolute():
                        package_path = path.parent / package_path
                    package_data = json.loads(package_path.read_text(encoding="utf-8-sig"))
                    package_files = {Path(f["path"]).name: f["sha256"] for f in package_data.get("files", [])}
                    validate_wireguard_report(key, data, evidence.get("runtime_fingerprint"),
                                              package_files, {a.name: json.loads(a.read_text(encoding="utf-8-sig")) for a in artifacts[1:]})
                if key.startswith("win") or key == "system_proxy":
                    if not data.get("controlled_vm"):
                        raise ValueError("要求受控 VM 实测")
                if key in ("win10_clean", "win11_clean"):
                    if not data.get("clean_machine") or data.get("windows_major") != (10 if key == "win10_clean" else 11):
                        raise ValueError("系统版本或干净部署证据不符")
                if key == "licenses" and (not data.get("owner_confirmed") or not data.get("banapig_license") or not data.get("qt_distribution_basis") or not data.get("corresponding_sources")):
                    raise ValueError("源码/Qt 分发依据/维护者确认不完整")
                if key == "comparison" and (not data.get("same_core_config_os") or not data.get("cold_start_measured") or data.get("tray_interaction_p95_ms", 1e9) > 100 or data.get("cold_tray_ready_p95_ms", 1e9) > 1500):
                    raise ValueError("同条件对照、实际冷启动/托盘交互证据不完整或超预算")
            results[key] = True
        except (OSError, ValueError, KeyError, TypeError, ET.ParseError) as error:
            blocks.append(f"{key}: {error}"); results[key] = False
    return {"release_qualified": not blocks, "executable_sha256": app_hash, "core_sha256": core_hash, "blockers": blocks, "checks": results}


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--app", required=True, type=Path)
    parser.add_argument("--core", required=True, type=Path)
    parser.add_argument("--output", type=Path)
    args = parser.parse_args()
    try:
        result = evaluate(args.evidence, args.app, args.core)
    except (OSError, ValueError) as error:
        result = {"release_qualified": False, "blockers": [str(error)]}
    output = json.dumps(result, ensure_ascii=False, indent=2)
    if args.output:
        args.output.write_text(output+"\n", encoding="utf-8")
    print(output)
    raise SystemExit(0 if result["release_qualified"] else 2)
