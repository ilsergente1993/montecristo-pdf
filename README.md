# Montecristo

A native PDF viewer for Linux and Windows, written in C/C++ with GTK 4 and built on [MuPDF](https://mupdf.com/).
It shows 3D content (U3D and PRC), fills in forms, annotates, verifies digital signatures and protects documents with a password.

This repository holds the source code of each published version of Montecristo, one commit per release.
Ready-made packages are on the website: <https://montecristo-pdf.it/?from=github>.

## Licence

Montecristo is free software under the **GNU Affero General Public License, version 3 or later** ([`LICENSE`](LICENSE)).
Third-party components and their licences are listed in [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md), with the full texts in [`licenses/`](licenses/).
Notices for users (warranty, network functions) are in [`EULA.md`](EULA.md).
The Montecristo 3D Modules (the `prc_worker_helper` and `u3d_worker_helper` executables) are proprietary and not covered by the AGPL; their licence is in [`3D-MODULES-LICENSE.md`](3D-MODULES-LICENSE.md). This repository contains their entry points, the files they share with the viewer and the other parts of their own code (under the AGPL), but not the 3D decoders: in their place there are stubs that build but do not decode 3D content.
The name and logo are covered by [`TRADEMARKS.md`](TRADEMARKS.md): a modified version must use a different name and icon.

## Building

Dependencies:

```bash
# Linux (Debian/Ubuntu)
sudo apt install build-essential cmake ninja-build pkg-config python3 gettext \
                 libgtk-4-dev libepoxy-dev libgtksourceview-5-dev libzxcvbn-dev libssl-dev

# Windows (MSYS2 UCRT64 shell)
pacman -S --needed mingw-w64-ucrt-x86_64-{toolchain,cmake,ninja,pkgconf} \
                   mingw-w64-ucrt-x86_64-{gtk4,libepoxy,gtksourceview5,zxcvbn-c,gettext-tools,openssl} make
```

MuPDF is not taken from the system: `scripts/fetch_pdfengine.py` downloads the pinned version (checked by SHA256) into `engine/mupdf/`, the patches in `engine/mupdf-patches/` are applied, and it is compiled from source together with the viewer. The build scripts run it on their own.

```bash
# Linux: output in build/linux/out/
./build/linux/build.sh

# Windows (PowerShell): output in build-win/, then copy the DLLs next to the exe
.\scripts\build-win.ps1
cmake --build build-win --target dist
```

The first build also compiles MuPDF and takes several minutes.

## Contributing

Bug reports are welcome; code contributions are not accepted. See [`CONTRIBUTING.md`](CONTRIBUTING.md).
