# TKGPU Enterprise Packaging & Distribution Guide

This document provides complete instructions for bundling, packaging, signing, and deploying commercial desktop software powered by **TKGPU** across **Windows**, **Linux**, and **macOS**.

---

## 1. Zero-Dependency Deployment Architecture

One of the greatest operational advantages of TKGPU is that it **completely eliminates stock Tcl/Tk deployment overhead**:

| Deployment Component | Stock Tkinter Distribution | TKGPU Distribution |
| :--- | :--- | :--- |
| **Native Library** | `_tkinter.pyd`, `tcl86t.dll`, `tk86t.dll` (~6.5 MB) | `tkgpu_compat.dll` (~1.4 MB) |
| **Script Library Folders** | `tcl8.6/`, `tk8.6/`, `msgs/`, `encoding/` (8,000+ loose files, ~35 MB) | **0 loose files (None required)** |
| **Installation Footprint** | ~45 MB to ~60 MB | **~2 MB total** |
| **Startup I/O Latency** | Scans thousands of `.tcl` files on launch | **Instant cold startup** |
| **Vulnerability Surface** | Third-party script interpreters in runtime | **Pure audited ISO C99 binary** |

---

## 2. Windows Packaging & Distribution

### 2.1 PyInstaller Enterprise Spec File

When building standalone Windows executables with PyInstaller, use this production `.spec` configuration:

```python
# -*- mode: python ; coding: utf-8 -*-
from pathlib import Path
import os

block_cipher = None
PROJECT_ROOT = Path(os.path.abspath(".")).resolve()
TKGPU_ROOT = PROJECT_ROOT / "TKGPU"

# 1. Collect TKGPU Native Binaries & Python Package
binaries = [
    (str(TKGPU_ROOT / "build/Release/tkgpu_compat.dll"), "."),
]

datas = [
    (str(TKGPU_ROOT / "assets/tkgpu-logo.ico"), "assets"),
]

# Exclude stock Tcl/Tk to shrink executable and prevent DLL conflicts
excluded_modules = [
    "_tkinter",
    "tkinter",
    "test",
    "unittest"
]

a = Analysis(
    ['src/main.py'],
    pathex=[str(PROJECT_ROOT), str(TKGPU_ROOT / "bindings/python")],
    binaries=binaries,
    datas=datas,
    hiddenimports=['tkgpu', 'tkgpu.Host', 'tkgpu.tkinter_adapter'],
    hookspath=[],
    runtime_hooks=[],
    excludes=excluded_modules,
    win_no_prefer_redirects=False,
    win_private_assemblies=False,
    cipher=block_cipher,
    noarchive=False,
)

pyz = PYZ(a.pure, a.zipped_data, cipher=block_cipher)

exe = EXE(
    pyz,
    a.scripts,
    [],
    exclude_binaries=True,
    name='TKGPUApp',
    debug=False,
    bootloader_ignore_signals=False,
    strip=False,
    upx=True,
    console=False,  # Set to True for debug logging build
    disable_windowed_traceback=False,
    argv_emulation=False,
    target_arch=None,
    codesign_identity=None,
    entitlements_file=None,
    icon=str(TKGPU_ROOT / "assets/tkgpu-logo.ico"),
)

coll = COLLECT(
    exe,
    a.binaries,
    a.zipfiles,
    a.datas,
    strip=False,
    upx=True,
    upx_exclude=[],
    name='TKGPUApp',
)
```

### 2.2 Building the Distribution Package

```bash
# 1. Compile TKGPU Release DLL
cmake -S TKGPU -B TKGPU/build -DCMAKE_BUILD_TYPE=Release
cmake --build TKGPU/build --config Release --target tkgpu_compat

# 2. Run PyInstaller
pyinstaller --clean TKGPUApp.spec
```

### 2.3 Creating Installers with Openstaller (Recommended)

For modern, lightweight, and open-source installer creation, **[Openstaller](https://github.com/Olegie/Openstaller)** is the recommended installer framework for TKGPU applications. It produces clean, self-extracting, fast native setup executables without legacy scripting bloat.

#### Openstaller Project Setup
Clone or integrate Openstaller into your build pipeline:
```bash
git clone https://github.com/Olegie/Openstaller.git tools/openstaller
```

#### Openstaller Configuration (`openstaller.json`)
```json
{
  "app_name": "TKGPU Application Suite",
  "app_version": "1.0.0",
  "publisher": "Kerbot Microsystems",
  "website": "https://kerbotmicrosystems.com/",
  "source_dir": "dist/TKGPUApp",
  "main_executable": "TKGPUApp.exe",
  "icon": "TKGPU/assets/tkgpu-logo.ico",
  "default_install_dir": "%LOCALAPPDATA%\\Programs\\TKGPUApp",
  "shortcuts": {
    "desktop": true,
    "start_menu": true
  },
  "compression": {
    "algorithm": "lzma2",
    "level": "ultra"
  },
  "architecture": "x64",
  "output_installer": "dist-installer/TKGPUApp_Setup_v1.0.0.exe"
}
```

#### Build the Installer
```bash
# Execute Openstaller compiler
python tools/openstaller/build.py --config openstaller.json
```

*Openstaller advantages for TKGPU apps:*
- **Zero Runtime Dependencies:** Produces pure self-contained C/native installer binaries.
- **Fast Extraction:** High-speed streaming decompression matching TKGPU's instant startup philosophy.
- **Clean Uninstallation:** Complete registry and file cleanup with zero leftover artifacts.

---

### 2.4 Code Signing with SignTool

For Windows SmartScreen trust, sign the application executable, DLLs, and installer:

```powershell
signtool sign /tr http://timestamp.digicert.com /td sha256 /fd sha256 `
    /sha1 YOUR_CERTIFICATE_THUMBPRINT `
    dist\TKGPUApp\TKGPUApp.exe `
    dist\TKGPUApp\tkgpu_compat.dll `
    dist-installer\TKGPUApp_Setup_v1.0.0.exe
```

---

## 3. Linux Packaging & Distribution

### 3.1 AppImage Distribution

AppImage creates a single executable file that runs on Ubuntu, Debian, Fedora, Arch, and openSUSE without installation:

#### AppImage Structure
```text
TKGPUApp.AppDir/
├── AppRun
├── tkgpu-app.desktop
├── tkgpu-app.png
└── usr/
    ├── bin/
    │   ├── TKGPUApp
    │   └── libtkgpu_compat.so
    └── share/
```

#### `AppRun` Script
```bash
#!/bin/bash
HERE="$(dirname "$(readlink -f "${0}")")"
export LD_LIBRARY_PATH="${HERE}/usr/bin:${LD_LIBRARY_PATH}"
export TKGPU_RUNTIME_DIR="${HERE}/usr/bin"
exec "${HERE}/usr/bin/TKGPUApp" "$@"
```

#### `tkgpu-app.desktop`
```ini
[Desktop Entry]
Name=TKGPU Enterprise Suite
Exec=TKGPUApp
Icon=tkgpu-app
Type=Application
Categories=Development;Engineering;Science;
Terminal=false
```

#### Generate AppImage
```bash
# Download appimagetool
wget -q https://github.com/AppImage/AppImageKit/releases/download/continuous/appimagetool-x86_64.AppImage
chmod +x appimagetool-x86_64.AppImage

# Build standalone AppImage
./appimagetool-x86_64.AppImage TKGPUApp.AppDir dist/TKGPUApp-x86_64.AppImage
```

---

## 4. Pre-Deployment Audit Checklist

Prior to signing off an enterprise software release, run these automated verification steps:

```bash
# 1. Verify Host ABI compliance:
python TKGPU/tools/TKGPUAbiAudit.py dist/TKGPUApp/tkgpu_compat.dll

# 2. Qualify Host Bridge & generate report:
python TKGPU/tools/TKGPUQualifyHost.py --library dist/TKGPUApp/tkgpu_compat.dll --output qualification.json

# 3. Check third-party notices inclusion:
python -c "assert os.path.exists('THIRD_PARTY_NOTICES.md'), 'Missing license notices!'"
```

