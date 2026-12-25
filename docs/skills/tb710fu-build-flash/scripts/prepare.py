"""TB710FU RC2 kernel-only update. Runs offline in WSL. Never opens a device."""
import argparse
import hashlib
import json
import lzma
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys
import tempfile
import uuid
import zipfile

sys.path.insert(0, str(Path(__file__).resolve().parents[4] / "tools"))
from check_payload_fat import geometry
from verify_kernel import LOCK, require, verify_image

KERNEL = "::/EFI/UniXNU/Payloads/kernel.macho"
NAMES = ("boot", "vendor_boot", "vbmeta")
PARTITION = 96 << 20


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path):
    return json.loads(path.read_text(encoding="utf-8-sig"))


def commands(data, start):
    count, length = struct.unpack_from("<II", data, start + 16)
    pos = start + 32
    end = pos + length
    for _ in range(count):
        kind, size = struct.unpack_from("<II", data, pos)
        require(8 <= size <= end - pos, "Bad Mach-O command")
        yield kind, data[pos:pos + size]
        pos += size
    require(pos == end, "Bad Mach-O command table")


def kernel_uuid(data):
    for kind, entry in commands(data, 0):
        if kind != 0x80000035:
            continue
        offset, name = struct.unpack_from("<QI", entry, 16)
        if entry[name:].split(b"\0")[0] == b"com.apple.kernel":
            for cmd, raw in commands(data, offset):
                if cmd == 0x1b:
                    return str(uuid.UUID(bytes=raw[8:24])).upper()
    raise ValueError("Missing embedded kernel UUID")


def artifact(args):
    run = read(args.ci / "run.json")
    item = read(args.ci / "artifact.json")
    require(run["head_sha"] == args.commit and re.fullmatch("[0-9a-f]{40}", args.commit)
            and run["id"] == args.run and run["path"] == ".github/workflows/macos-kernel.yml"
            and run["status"] == "completed" and run["conclusion"] == "success"
            and run["repository"]["full_name"].lower() == args.repo.lower(), "Wrong CI run")
    require(item["workflow_run"]["id"] == args.run and item["workflow_run"]["head_sha"] == args.commit
            and item["name"] == f"tb710fu-prelink-{args.run}", "Wrong artifact")
    path = args.ci / "artifact.zip"
    with path.open("rb") as stream:
        require("sha256:" + hashlib.file_digest(stream, "sha256").hexdigest() == item["digest"],
                "ZIP digest mismatch")
    with zipfile.ZipFile(path) as z:
        require(len(z.namelist()) == len(set(z.namelist())), "Duplicate artifact paths")
        result = json.loads(z.read("build-result.json"))
        require(result["source_commit"] == LOCK["unixnu"]["commit"]
                and result["profile"] == LOCK["os_profile"]
                and json.loads(z.read("xnu-inputs.json"))["commit"] == LOCK["xnu_commit"],
                "Source lock mismatch")
        require(result["stage"] == "prelinked" and result["prelink_skipped"] is False
                and result["usb_cdc_transport_linked"] and result["source_storage_linked"],
                "Missing prelink, CDC or storage")
        require(b"PASS: actual kernel" in z.read("loader-parser.log")
                and json.loads(z.read("l2-gpu-verify.json"))["status"] == "PASS", "Parser/GPU gate")
        data = z.read("kernel/kernel.macho")
        report = json.loads(z.read("kernel/kernel.json"))
        verify_image(data, "prelinked", report)
        require(sha(data) == result["sha256"] and len(data) == result["bytes"], "Wrong fileset")
        mapping = json.loads(z.read("kernel/kernel.map.json"))
        require(mapping["inputs"] == report["inputs"] and mapping["method"] == "symbol-names"
                and mapping["conflicts"] == [] and mapping["stats"]["conflicts"] == {}, "Map conflicts")
        return data, item["digest"]


def fat_hashes(path):
    def run(tool, *args):
        return subprocess.check_output([tool, "-i", path, *args])
    require(geometry(path.read_bytes())["mountable"], "FAT geometry")
    names = [n for n in run("mdir", "-b", "-s", "::/").decode().splitlines() if not n.endswith("/")]
    require(len(names) == len(set(names)) and KERNEL in names, "Unexpected FAT paths")
    config = run("mtype", "::/EFI/UniXNU/unixnu.toml")
    require(b"data-reset" not in config and b"data-persist=2" in config and
            b"tb710fu-root-partition=unixnu" in config, "Unexpected boot policy")
    return {n: sha(run("mtype", n)) for n in names}


def prepare(args, work):
    kernel, digest = artifact(args)
    base = read(args.base / "build-receipt.json")
    require(base["avb_verified"] is True, "Missing signed baseline")
    for name in NAMES:
        image = name + ".img"
        shutil.copyfile(args.base / image, work / image)
        require(sha((work / image).read_bytes()) == base[name + "_sha256"], "Wrong baseline " + name)
    boot = (work / "boot.img").read_bytes()
    vendor = (work / "vendor_boot.img").read_bytes()
    meta = (work / "vbmeta.img").read_bytes()
    require(len(boot) == len(vendor) == PARTITION and b"data-reset" not in boot
            and 256 <= len(meta) <= 4096 and meta[:4] == b"AVB0", "Unsupported B images")
    require(struct.unpack_from("<8sII", vendor) == (b"VNDRBOOT", 4, 4096)
            and vendor[-64:-60] == b"AVBf", "Not a signed v4 vendor boot")
    size = struct.unpack_from("<I", vendor, 24)[0]
    end = struct.unpack_from(">Q", vendor, len(vendor) - 52)[0]
    require(size > 0 and size % 4096 == 0 and 4096 + size < end < PARTITION, "Bad payload extent")
    payload = work / "fat.img"
    payload.write_bytes(vendor[4096:4096 + size])
    before = fat_hashes(payload)
    packed = bytearray(lzma.compress(kernel, format=lzma.FORMAT_ALONE, preset=4))
    struct.pack_into("<Q", packed, 5, len(kernel))
    (work / "kernel.macho").write_bytes(packed)
    subprocess.run(["mcopy", "-o", "-i", payload, work / "kernel.macho", KERNEL], check=True)
    after = fat_hashes(payload)
    require(payload.stat().st_size == size and after == before | {KERNEL: sha(packed)}, "FAT changed")
    require(lzma.decompress(subprocess.check_output(["mtype", "-i", payload, KERNEL]),
                            format=lzma.FORMAT_ALONE) == kernel, "Kernel readback failed")
    receipt = dict(source_commit=args.commit, repository=args.repo, ci_run=args.run, artifact_digest=digest,
                   kernel_inner_uuid=kernel_uuid(kernel), kernel_raw_sha256=sha(kernel),
                   fat_entries_sha256=after, boot_sha256=sha(boot),
                   source_vendor_boot_sha256=sha(vendor), source_vbmeta_sector_sha256=sha(meta.ljust(4096, b"\0")),
                   hardware_verified=False, avb_verified=False)
    if not args.sign:
        print("OFFLINE ONLY: ZIP, fileset and FAT round trip passed", receipt["kernel_inner_uuid"])
        return

    # A standalone avbtool uses the Linux openssl on PATH, not a bundled Windows executable.
    tool = work / "avbtool.py"
    shutil.copyfile(args.avbtool, tool)

    def avb(*argv):
        return subprocess.check_output([sys.executable, tool, *argv], cwd=work, text=True)

    def verify():
        info = avb("info_image", "--image", "vbmeta.img")
        require(re.findall(r"Partition Name:\s+(\S+)", info) == ["boot", "vendor_boot"]
                and len(re.findall(r"(?m)^\s+.*descriptor:\s*$", info)) == 2
                and re.search(r"(?m)^Flags:\s+2\s*$", info)
                and re.search(r"(?m)^Algorithm:\s+SHA256_RSA4096\s*$", info)
                and re.search(r"(?m)^Rollback Index:\s+0\s*$", info), "Unsupported AVB profile")
        for n in NAMES:
            avb("verify_image", "--image", n + ".img", "--key", args.key.resolve())

    verify()
    body = vendor[:4096] + payload.read_bytes() + vendor[4096 + size:end]
    (work / "vendor_boot.img").write_bytes(body)
    options = ("--algorithm", "SHA256_RSA4096", "--key", args.key.resolve())
    avb("add_hash_footer", "--image", "vendor_boot.img", "--partition_name", "vendor_boot",
        "--partition_size", str(PARTITION), "--salt", "00112233445566778899aabbccddeeff", *options)
    avb("make_vbmeta_image", "--output", "vbmeta.img", "--flags", "2",
        "--include_descriptors_from_image", "boot.img", "--include_descriptors_from_image", "vendor_boot.img",
        *options)
    verify()
    signed = (work / "vendor_boot.img").read_bytes()
    vbmeta = (work / "vbmeta.img").read_bytes()
    require(len(signed) == PARTITION and signed.startswith(body) and len(vbmeta) <= 4096, "Bad signed pair")
    receipt.update(avb_verified=True, vendor_boot_sha256=sha(signed), vbmeta_sha256=sha(vbmeta),
                   vbmeta_sector_sha256=sha(vbmeta.ljust(4096, b"\0")))
    args.sign.mkdir(parents=True, exist_ok=False)
    for name in NAMES:
        shutil.copyfile(work / (name + ".img"), args.sign / (name + ".img"))
    (args.sign / "build-receipt.json").write_text(json.dumps(receipt, indent=2) + "\n")
    print("AVB PASS", args.sign, receipt["kernel_inner_uuid"])


if __name__ == "__main__":
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("--repo", required=True)
    p.add_argument("--run", type=int, required=True)
    p.add_argument("--commit", required=True)
    p.add_argument("--ci", type=Path, required=True)
    p.add_argument("--base", type=Path, required=True)
    p.add_argument("--sign", type=Path, help="Explicit new output directory. Omit for offline validation.")
    p.add_argument("--avbtool", type=Path)
    p.add_argument("--key", type=Path)
    args = p.parse_args()
    if args.sign and (args.sign.exists() or not args.avbtool or not args.key):
        p.error("Signing requires a new directory, avbtool.py and a local key")
    with tempfile.TemporaryDirectory(prefix="tb710fu-") as tmp:
        prepare(args, Path(tmp))
