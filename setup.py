"""Build a platform-specific binary wheel bundling TKGPUCompat + Python _accelerator."""
import os
from pathlib import Path
import shutil
import subprocess
import sys

from setuptools import Extension, setup
from setuptools.command.build_ext import build_ext


ROOT = Path(__file__).resolve().parent


class CMakeExtension(Extension):
    def __init__(self, name):
        super().__init__(name, sources=[])


class CMakeBuild(build_ext):
    def run(self):
        for ext in self.extensions:
            self.build_extension(ext)

    def _find_artifacts(self, search_dirs):
        lib_names = ("tkgp.dll", "TKGPUCompat.dll", "libTKGPUCompat.dll",
                     "libTKGPUCompat.so", "libTKGPUCompat.dylib")
        found_lib = None
        found_acc = None
        for d in search_dirs:
            if not d.is_dir():
                continue
            if found_lib is None:
                for name in lib_names:
                    cand = d / name
                    if cand.is_file():
                        found_lib = cand
                        break
            if found_acc is None:
                for cand in sorted(d.glob("_accelerator.*")):
                    if cand.is_file() and cand.suffix in (".pyd", ".so"):
                        found_acc = cand
                        break
        return found_lib, found_acc

    def build_extension(self, ext):
        ext_fullpath = Path(self.get_ext_fullpath(ext.name)).resolve()
        pkg_out = ext_fullpath.parent
        pkg_out.mkdir(parents=True, exist_ok=True)

        prebuilt = os.environ.get("TKGPU_PREBUILT_DIR")
        if prebuilt:
            p = Path(prebuilt)
            search = [
                p,
                p / "Release",
                p / "python-accelerator",
                p / "python-accelerator" / "Release",
                p / "tkgpu-host",
                p / "tkgpu-host" / "python" / "tkgpu",
            ]
            lib, acc = self._find_artifacts(search)
            if lib is None:
                raise RuntimeError(f"TKGPU_PREBUILT_DIR={prebuilt} does not contain TKGPUCompat shared library")
        else:
            build_temp = Path(self.build_temp).resolve() / "cmake"
            build_temp.mkdir(parents=True, exist_ok=True)
            cfg = "Debug" if self.debug else "Release"
            cmake_args = [
                f"-DCMAKE_BUILD_TYPE={cfg}",
                f"-DPython3_EXECUTABLE={sys.executable}",
                "-DTKGPU_NATIVE_TEXT=ON",
            ]
            if sys.platform == "darwin":
                cmake_args.append("-DTKGPU_COCOA=ON")
            extra = os.environ.get("TKGPU_CMAKE_ARGS", "")
            if extra:
                cmake_args.extend(extra.split())
            subprocess.check_call(["cmake", "-S", str(ROOT), "-B", str(build_temp), *cmake_args])
            subprocess.check_call([
                "cmake", "--build", str(build_temp), "--config", cfg,
                "--target", "tkgpu_compat", "--parallel", "2",
            ])
            # Accelerator is optional when Python dev headers are absent.
            subprocess.call([
                "cmake", "--build", str(build_temp), "--config", cfg,
                "--target", "tkgpu_python_accelerator", "--parallel", "2",
            ])
            lib, acc = self._find_artifacts([
                build_temp,
                build_temp / cfg,
                build_temp / "python-accelerator",
                build_temp / "python-accelerator" / cfg,
            ])
            if lib is None:
                raise RuntimeError(f"Built TKGPUCompat shared library not found in {build_temp}")

        dest_lib_name = "tkgp.dll" if sys.platform == "win32" else lib.name
        shutil.copy2(lib, pkg_out / dest_lib_name)
        if acc is not None:
            shutil.copy2(acc, pkg_out / acc.name)
        # The embedded outline font and rasterizer keep their own licenses.
        for name in ("THIRD_PARTY_NOTICES.md", "third_party/stb/LICENSE",
                     "third_party/noto/LICENSE", "third_party/font-sources.json"):
            target = pkg_out / "licenses" / name
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(ROOT / name, target)

    def copy_extensions_to_source(self):
        pass


setup(
    package_dir={"": "bindings/python"},
    packages=["tkgpu"],
    ext_modules=[CMakeExtension("tkgpu._accelerator")],
    cmdclass={"build_ext": CMakeBuild},
    zip_safe=False,
)
