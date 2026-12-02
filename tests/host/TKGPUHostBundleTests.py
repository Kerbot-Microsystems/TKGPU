"""Exercise the development inventory without loading any native library."""
import pathlib
import sys
import tempfile
sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[2] / "tools"))
from TKGPUHostBundle import build, verify, MODULES, NOTICES

with tempfile.TemporaryDirectory() as directory:
    root = pathlib.Path(directory)
    source = root / "TKGPU"
    for name in MODULES:
        path = source / "bindings/python/tkgpu" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("# test\n")
    for name in ("include/TKGPUHost.H", "docs/legal/DEVELOPMENT_AND_DISTRIBUTION.md", *NOTICES):
        path = source / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("test\n")
    (root / "LICENSE").write_text("unrelated parent license\n")
    (source / "LICENSE").write_text("framework test license\n")
    binary = root / "dummy.dll"
    binary.write_bytes(b"test binary")
    bundle = root / "bundle"
    build(source, binary, bundle, "tkgp.dll")
    assert verify(bundle)["release_authorized"] is False
    assert (bundle / "LICENSE.repository.txt").read_text() == "framework test license\n"
    accelerator = root / "_accelerator.test.pyd"
    accelerator.write_bytes(b"test accelerator")
    accelerated_bundle = root / "accelerated-bundle"
    build(source, binary, accelerated_bundle, "tkgp.dll", accelerator)
    assert verify(accelerated_bundle)["accelerator"] == accelerator.name
    (accelerated_bundle / "python/tkgpu" / accelerator.name).write_bytes(b"changed")
    try:
        verify(accelerated_bundle)
    except ValueError:
        pass
    else:
        raise AssertionError("changed Python accelerator accepted")
    (bundle / "third_party/unicode/LICENSE.txt").unlink()
    try:
        verify(bundle)
    except ValueError:
        pass
    else:
        raise AssertionError("missing Unicode license accepted")
    build(source, binary, bundle, "tkgp.dll")
    (bundle / "tkgp.dll").write_bytes(b"changed")
    try:
        verify(bundle)
    except ValueError:
        pass
    else:
        raise AssertionError("changed binary accepted")
    build(source, binary, bundle, "tkgp.dll")
    (bundle / "unexpected.dll").write_bytes(b"test")
    try:
        build(source, binary, bundle, "tkgp.dll")
    except ValueError:
        pass
    else:
        raise AssertionError("unexpected binary accepted")
    for name in MODULES:
        (source / "bindings/python/tkgpu" / name).unlink()
    native_bundle = root / "native-bundle"
    build(source, binary, native_bundle, "tkgp.dll")
    assert verify(native_bundle)["python_bindings"] is False
    assert (native_bundle / "third_party/unicode/LICENSE.txt").is_file()
    (source / "bindings/python/tkgpu" / MODULES[0]).write_text("# incomplete\n")
    try:
        build(source, binary, root / "incomplete", "tkgp.dll")
    except ValueError:
        pass
    else:
        raise AssertionError("incomplete Python bindings accepted")
print("Development bundle inventory checks passed")
