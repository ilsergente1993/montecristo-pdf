#!/usr/bin/env python3
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
PDFENGINE_VERSION = "1.28.7"
PDFENGINE_SHA256 = "4052527c5064dc15033f8c2d842665afd409be520c9f52945ef703e5dec9d3ea"
PDFENGINE_URL = f"https://mupdf.com/downloads/archive/mupdf-{PDFENGINE_VERSION}-source.tar.gz"
REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ENGINE_DIR = os.path.join(REPO, "engine")
DEST_DIR = os.path.join(ENGINE_DIR, "mupdf")
PATCH_DIR = os.path.join(ENGINE_DIR, "mupdf-patches")
CACHE = os.path.join(ENGINE_DIR, f"mupdf-{PDFENGINE_VERSION}-source.tar.gz")
ICC_DIR = os.path.join(ENGINE_DIR, "icc")
def sha256(path):
    h = hashlib.sha256()
    with open(path, "rb") as fh:
        for chunk in iter(lambda: fh.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()
def download():
    print(f"downloading {PDFENGINE_URL}")
    os.makedirs(ENGINE_DIR, exist_ok=True)
    tmp = CACHE + ".part"
    with urllib.request.urlopen(PDFENGINE_URL) as resp, open(tmp, "wb") as out:
        total = int(resp.headers.get("Content-Length") or 0)
        done = 0
        while True:
            chunk = resp.read(1 << 20)
            if not chunk:
                break
            out.write(chunk)
            done += len(chunk)
            if total:
                print(f"\r  {done / 1048576:.0f}/{total / 1048576:.0f} MB", end="")
        print()
    os.replace(tmp, CACHE)
def verify():
    got = sha256(CACHE)
    if got != PDFENGINE_SHA256:
        print(f"SHA256 MISMATCH\n  expected: {PDFENGINE_SHA256}\n  got:      {got}",
              file=sys.stderr)
        print(f"Remove {CACHE} and try again.", file=sys.stderr)
        return False
    print(f"SHA256 verified: {got}")
    return True
def extract_to(target):
    with tarfile.open(CACHE, "r:gz") as tf:
        root = tf.getnames()[0].split("/")[0]
        tmp_extract = target + ".tmp"
        if os.path.exists(tmp_extract):
            shutil.rmtree(tmp_extract)
        try:
            tf.extractall(tmp_extract, filter="data")
        except TypeError:
            tf.extractall(tmp_extract)
        shutil.move(os.path.join(tmp_extract, root), target)
        shutil.rmtree(tmp_extract, ignore_errors=True)
    touch_tree(target)
def touch_tree(target):
    for dirpath, _, files in os.walk(target):
        for f in files:
            os.utime(os.path.join(dirpath, f), None)
def patch_files():
    if not os.path.isdir(PATCH_DIR):
        return []
    return sorted(os.path.join(PATCH_DIR, f)
                  for f in os.listdir(PATCH_DIR) if f.endswith(".patch"))
BUILD_PRODUCTS = re.compile(
    r"(build|generated)/"
    r"|thirdparty/extract/src/(template\.(docx|odt)\.dir/|(docx|odt)_template\.[ch]$)")
def is_build_product(rel):
    return BUILD_PRODUCTS.match(rel) is not None
def apply_patch(path, target):
    pr = subprocess.run(["git", "rev-parse", "--show-prefix"],
                        cwd=target, capture_output=True, text=True)
    prefix = pr.stdout.strip() if pr.returncode == 0 else ""
    cmd = ["git", "apply", "-p1", path]
    if prefix:
        cmd.insert(2, f"--directory={prefix}")
    return subprocess.run(cmd, cwd=target, capture_output=True, text=True)
def apply_patches():
    patches = patch_files()
    if not patches:
        print("no patches in engine/mupdf-patches/")
        return True
    for path in patches:
        name = os.path.basename(path)
        r = apply_patch(path, DEST_DIR)
        if r.returncode != 0:
            print(f"PATCH FAILED: {name}\n{r.stderr}", file=sys.stderr)
            return False
        print(f"  applied {name}")
    return True
def install_icc(dest, verbose=True):
    if not os.path.isdir(ICC_DIR):
        return
    res_dir = os.path.join(dest, "resources", "icc")
    hdr_dir = os.path.join(dest, "source", "fitz", "icc")
    os.makedirs(res_dir, exist_ok=True)
    os.makedirs(hdr_dir, exist_ok=True)
    for name in sorted(os.listdir(ICC_DIR)):
        if not name.endswith(".icc"):
            continue
        with open(os.path.join(ICC_DIR, name), "rb") as fh:
            data = fh.read()
        with open(os.path.join(res_dir, name), "wb") as fh:
            fh.write(data)
        var = "resources_icc_" + name.replace(".", "_")
        lines = ["// This is an automatically generated file. Do not edit.",
                 f"static const unsigned char {var}[] = {{"]
        for i in range(0, len(data), 12):
            chunk = ", ".join(f"0x{b:02x}" for b in data[i:i + 12])
            lines.append("  " + chunk + ("," if i + 12 < len(data) else ""))
        lines.append("};")
        lines.append(f"static const unsigned int {var}_len = {len(data)};")
        with open(os.path.join(hdr_dir, name + ".h"), "w", newline="\n") as fh:
            fh.write("\n".join(lines) + "\n")
        if verbose:
            print(f"  colour profile {name} ({len(data)} bytes)")
def pristine_copy():
    tmp = tempfile.mkdtemp(prefix="pdfengine_pristine_")
    dest = os.path.join(tmp, "mupdf")
    extract_to(dest)
    install_icc(dest, verbose=False)
    return tmp, dest
def diff_against_pristine():
    tmp, pristine = pristine_copy()
    try:
        r = subprocess.run(
            ["git", "diff", "--no-index", "--no-color", "--src-prefix=a/",
             "--dst-prefix=b/", pristine.replace("\\", "/"), DEST_DIR.replace("\\", "/")],
            capture_output=True, encoding="utf-8",
            errors="surrogateescape")
        text = r.stdout
        for root in (pristine, DEST_DIR):
            text = text.replace("/" + root.replace("\\", "/").strip("/") + "/", "/")
        blocks = re.split(r"(?m)^(?=diff --git )", text)
        text = "".join(b for b in blocks if not is_build_product(
            b.split("\n", 1)[0].removeprefix("diff --git a/").split(" b/")[0]))
        return text, r.returncode
    finally:
        shutil.rmtree(tmp, ignore_errors=True)
def main():
    ap = argparse.ArgumentParser(description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--force", action="store_true",
                    help="download and extract again, discarding unpackaged local changes")
    ap.add_argument("--yes", action="store_true",
                    help="with --force: confirm discarding unpackaged local changes")
    ap.add_argument("--check", action="store_true", help="only verify the SHA256")
    ap.add_argument("--diff", action="store_true",
                    help="show local changes against upstream")
    ap.add_argument("--make-patch", metavar="NAME",
                    help="package local changes as engine/mupdf-patches/NAME.patch")
    args = ap.parse_args()
    if args.force and os.path.exists(CACHE):
        os.remove(CACHE)
    if not os.path.exists(CACHE):
        download()
    if not verify():
        return 1
    if args.check:
        return 0
    if args.diff or args.make_patch:
        if not os.path.isdir(DEST_DIR):
            print(f"{DEST_DIR} does not exist: run the script without options first",
                  file=sys.stderr)
            return 1
        text, _ = diff_against_pristine()
        if not text.strip():
            print("no local changes against upstream")
            return 0
        if args.diff:
            print(text)
            return 0
        os.makedirs(PATCH_DIR, exist_ok=True)
        name = args.make_patch
        if not name.endswith(".patch"):
            name += ".patch"
        out = os.path.join(PATCH_DIR, name)
        header = ""
        if os.path.exists(out):
            with open(out, encoding="utf-8") as fh:
                old_text = fh.read()
            cut = old_text.find("diff --git ")
            header = old_text[:cut] if cut > 0 else ""
        with open(out, "w", encoding="utf-8", errors="surrogateescape", newline="\n") as fh:
            fh.write(header + text)
        changed = text.count("\ndiff --git ") + text.startswith("diff --git ")
        print(f"wrote {out} ({changed} files changed)")
        print("Remember to commit it: it is the only place where the change survives.")
        return 0
    if os.path.exists(DEST_DIR):
        if not args.force:
            print(f"{DEST_DIR} already exists, nothing to do (--force to redo)")
            return 0
        text, _ = diff_against_pristine()
        if text.strip():
            print("WARNING: there are unpackaged local changes that are about "
                  "to be lost.\nSave them first with --make-patch, or "
                  "confirm by running again with --force --yes", file=sys.stderr)
            if "--yes" not in sys.argv:
                return 1
        shutil.rmtree(DEST_DIR)
    print(f"extracting to {DEST_DIR}")
    extract_to(DEST_DIR)
    if not apply_patches():
        shutil.rmtree(DEST_DIR, ignore_errors=True)
        return 1
    install_icc(DEST_DIR)
    print(f"MuPDF {PDFENGINE_VERSION} ready in {DEST_DIR}")
    return 0
if __name__ == "__main__":
    sys.exit(main())
