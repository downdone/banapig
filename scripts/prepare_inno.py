"""Prepare the pinned official compiler in portable mode under build/_deps only."""
import hashlib
import json
import struct
import subprocess
from pathlib import Path
from prepare_open_qt import ROOT, download


def amd64(path):
    data = path.read_bytes()
    if len(data) < 64 or data[:2] != b"MZ":
        return False
    offset = struct.unpack_from("<I", data, 60)[0]
    return (offset <= len(data)-6 and data[offset:offset+4] == b"PE\0\0"
            and struct.unpack_from("<H", data, offset+4)[0] == 0x8664)


def compiler_inputs(directory):
    # Compiler DLLs, templates and stubs are inputs too; ISCC alone is insufficient.
    return {p.relative_to(directory).as_posix(): hashlib.sha256(p.read_bytes()).hexdigest()
            for p in sorted(directory.rglob("*"))
            if p.is_file() and p.name != "banapig-toolchain.json"}


def main():
    lock = json.loads((ROOT/"dependencies.lock.json").read_text(encoding="utf-8"))["inno-setup"]
    cache = ROOT/"build/_deps/inno-setup"
    cache.mkdir(parents=True, exist_ok=True)
    archive = cache/("innosetup-"+lock["version"]+"-x64.exe")
    download(lock["archive_url"], archive, lock["archive_sha256"])
    if not amd64(archive):
        raise ValueError("Pinned Inno toolchain installer is not AMD64")
    destination = cache/lock["version"]
    compiler = destination/"ISCC.exe"
    provenance = destination/"banapig-toolchain.json"
    # Reuse requires all extracted inputs to remain identical, including the x64 stubs.
    recorded = json.loads(provenance.read_text(encoding="utf-8")) if provenance.is_file() else {}
    valid = (compiler.is_file() and recorded.get("archive_sha256") == lock["archive_sha256"]
             and recorded.get("files") == compiler_inputs(destination))
    if not valid:
        subprocess.run([str(archive), "/PORTABLE=1", "/VERYSILENT", "/SUPPRESSMSGBOXES",
                        "/CURRENTUSER", "/NORESTART", "/DIR="+str(destination)],
                       check=True, timeout=180, creationflags=subprocess.CREATE_NO_WINDOW)
        if not compiler.is_file() or not amd64(compiler):
            raise ValueError("Official portable toolchain has no AMD64 compiler")
        provenance.write_text(json.dumps({"schema": 1, "version": lock["version"],
            "archive_sha256": lock["archive_sha256"],
            "files": compiler_inputs(destination)}, indent=2), encoding="utf-8")
    print(compiler)
    return compiler


if __name__ == "__main__":
    main()
