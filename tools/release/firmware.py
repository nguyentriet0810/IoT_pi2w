#!/usr/bin/env python3
"""Validate Box 1 release inputs and assemble an immutable production bundle."""
import argparse
import bz2
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[2]
MACHINE = "raspberrypi0-2w-64"
TARGET = "box1-production-image"
EXTENSIONS = ("wic.bz2", "wic.bmap", "manifest", "spdx.json")
ROLES = "auth collector controller display input modem mqtt network qr rfid status storage".split()
FORBIDDEN = {"packagegroup-box1-debug", "packagegroup-box1-bringup", "gdb", "gdbserver",
             "strace", "dropbear", "openssh-sshd"}


def require(condition, reason):
    if not condition:
        raise ValueError(reason)


def version():
    value = (ROOT / "VERSION").read_text(encoding="ascii").strip()
    require(re.fullmatch(r"(0|[1-9]\d*)(\.(0|[1-9]\d*)){2}", value), "Invalid VERSION")
    return value


def notes(value):
    sections = (ROOT / "CHANGELOG.md").read_text().split("\n## ")
    entries = [s.partition("\n")[2].strip() for s in sections if s.partition("\n")[0] == value]
    require(len(entries) == 1 and entries[0], "Expected one non-empty changelog entry for " + value)
    return entries[0] + "\n"


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def revision(tag):
    require(tag == "v" + version(), "Tag must match VERSION")
    require(git("cat-file", "-t", "refs/tags/" + tag) == "tag", "Use an annotated tag")
    head = git("rev-parse", "HEAD")
    require(git("rev-parse", "refs/tags/" + tag + "^{commit}") == head, "Tag does not match HEAD")
    require(not git("status", "--porcelain"), "Release requires a clean working tree")
    return head


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def validate_image(files):
    packages = {line.split()[0] for line in files["manifest"].read_text().splitlines() if line.strip()}
    missing = {"box1-" + role for role in ROLES} - packages
    require(not missing, f"Missing services: {sorted(missing)}")
    require(not packages & FORBIDDEN, f"Unexpected packages: {sorted(packages & FORBIDDEN)}")
    sbom = json.loads(files["spdx.json"].read_bytes())
    require(isinstance(sbom, dict) and (sbom.get("@graph") or sbom.get("spdxVersion")),
            "Missing SPDX document")
    bmap = ET.parse(files["wic.bmap"]).getroot()
    size = int(bmap.findtext("ImageSize", "0"))
    require(bmap.tag == "bmap" and size > 0, "Invalid bmap")
    count = 0
    with bz2.open(files["wic.bz2"], "rb") as image:
        while chunk := image.read(1024 * 1024):
            count += len(chunk)
            require(count <= size, "Image larger than bmap")
    require(count == size, "Image size differs from bmap")


def identity(commit):
    require(re.fullmatch("[0-9a-f]{40}", commit), "Expected full Git SHA")
    return {"version": version(), "commit": commit, "machine": MACHINE, "target": TARGET}


def prefix():
    return f"box1-v{version()}-{MACHINE}"


def verify(directory, commit):
    files = {ext: directory / (prefix() + "." + ext) for ext in EXTENSIONS}
    names = {p.name for p in files.values()} | {"build-info.json", "release-notes.md"}
    require({p.name for p in directory.iterdir()} == names | {"SHA256SUMS"}, "Invalid file list")
    require(all(p.is_file() and not p.is_symlink() for p in directory.iterdir()), "Invalid file type")
    require((directory / "SHA256SUMS").read_text() == checksums(directory, names), "Checksum mismatch")
    require(json.loads((directory / "build-info.json").read_text()) == identity(commit),
            "Bundle identity mismatch")
    require((directory / "release-notes.md").read_text() == notes(version()), "Release notes differ")
    validate_image(files)


def checksums(directory, names):
    return "".join(f"{digest(directory / name)}  {name}\n" for name in sorted(names))


def package(deploy, dest, commit):
    info = identity(commit)
    stem = f"{TARGET}-{MACHINE}.rootfs-v{version()}-{commit}"
    require(not dest.exists(), "Output already exists, refusing to overwrite")
    dest.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=dest.parent) as tmp:
        stage = Path(tmp) / "bundle"
        stage.mkdir()
        for ext in EXTENSIONS:
            src = deploy / (stem + "." + ext)
            require(src.is_file() and not src.is_symlink(), f"Missing original artifact: {src}")
            shutil.copyfile(src, stage / (prefix() + "." + ext))
        (stage / "build-info.json").write_text(json.dumps(info, indent=2, sort_keys=True) + "\n")
        (stage / "release-notes.md").write_text(notes(version()))
        sums = checksums(stage, [p.name for p in stage.iterdir()])
        (stage / "SHA256SUMS").write_text(sums)
        verify(stage, commit)
        stage.rename(dest)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("action", choices=["check", "tag", "package", "verify"])
    parser.add_argument("--tag")
    parser.add_argument("--deploy", type=Path, default=ROOT / "build/tmp/deploy/images" / MACHINE)
    parser.add_argument("--bundle", type=Path, default=ROOT / "build/releases" / ("v" + version()))
    args = parser.parse_args()
    notes(version())
    if args.action != "check":
        commit = revision(args.tag)
        if args.action == "package":
            package(args.deploy, args.bundle, commit)
        elif args.action == "verify":
            verify(args.bundle, commit)
    print(f"Box 1 v{version()} {args.action} OK")


if __name__ == "__main__":
    try:
        main()
    except (ValueError, OSError, EOFError, ET.ParseError, subprocess.CalledProcessError) as exc:
        raise SystemExit(f"Release check failed: {exc}") from exc
