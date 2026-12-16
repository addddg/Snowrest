"""Build the current Windows archives and local handoff folders without publishing.
Run from a Windows checkout after build-windows.ps1 and tools/build-preview.ps1.
The source archive and the uploadable tree are produced by one allow-list.
"""
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import zipfile

ROOT = Path(__file__).resolve().parents[1]
VERSION = "1.1.0"
PREFIX = f"Snowrest-{VERSION}-Windows-"
DIST = ROOT / "dist" / VERSION
RELEASE = ROOT / "release"
HANDOFF = ROOT / "交付"
USER = HANDOFF / "01-发给用户"
GITHUB = HANDOFF / "02-GitHub"
REPO = GITHUB / "Snowrest"
UPLOAD = GITHUB / "Release"
MACHINES = ("x64", "x86", "arm64")
NOTICES = ("MinGW-w64", "Zig", "gdtoa", "libcxx", "libcxxabi", "libunwind", "winpthreads")
POSES = ("idle", "step", "cheer", "sleep", "float")
SOURCE_FILES = (
    "README.md", ".gitattributes", ".gitignore", "build-windows.ps1",
    "src/core/paint.hpp", "src/core/layout.hpp", "src/core/drifts.hpp", "src/core/snow.hpp",
    "src/win/app.rc", "src/win/app.manifest", "src/win/companions.hpp", "src/win/desktop.hpp",
    "src/win/main.cpp", "src/win/overlay.hpp", "src/win/panel.hpp", "src/win/pet_window.hpp",
    "src/win/ui.hpp", "assets/winter.png", "assets/snowrest.ico", "assets/pets/manifest.json",
    "tools/build-preview.ps1", "tools/preview.py", "tools/package_windows.py",
    "tools/quickstart.cs", "tools/art.py",
    "tests/verify_windows.py", "tests/verify_delivery.py", "tests/packaged.ps1", "tests/core.cpp",
    "tests/layout.cpp", "tests/interaction.cpp", "tests/render_cost.cpp",
    "tests/showcase.cpp", "tests/windows.cpp",
    "docs/Windows-1.1.0.txt", "docs/Windows-EN-1.1.0.txt", "docs/详细使用说明.md",
    "docs/Guide.en.md", "docs/Release-1.1.0.md", "docs/转发短句.txt",
    "docs/选择版本-1.1.0.txt", "docs/验证记录-1.1.0.md", "docs/Windows开发说明-1.1.0.md",
    "docs/images/quickstart.png", "docs/images/panel.png", "docs/images/broom.png",
    "docs/images/pets.png",
    *(f"assets/pets/{prefix}{name}.png" for prefix in ("", "raw/") for name in POSES),
    *(f"licenses/{name}.txt" for name in NOTICES),
)


def digest(data):
    return hashlib.sha256(data).hexdigest()


def sums(items):
    return "".join(f"{digest(data)}  {name}\n" for name, data in items.items()).encode("utf-8")


def export(path, data):
    """Only touch named products. Do not walk or delete existing output folders."""
    path.parent.mkdir(parents=True, exist_ok=True)
    if not path.resolve().is_relative_to(ROOT):
        raise ValueError("Output path outside the project")
    if not path.is_file() or path.read_bytes() != data:
        path.write_bytes(data)


def windows_text(name):
    text = (ROOT / "docs" / name).read_text(encoding="utf-8-sig")
    return text.replace("\n", "\r\n").encode("utf-8-sig")


def source_files():
    files = {name: (ROOT / name).read_bytes() for name in SOURCE_FILES}
    # Include the original art and prompts, leave machine-specific tool metadata out.
    key = "assets/pets/manifest.json"
    manifest = json.loads(files[key])
    for asset in manifest["assets"]:
        for field in ("target_path", "raw_path"):
            if asset[field] not in files:
                raise ValueError("Missing artwork: " + asset[field])
        asset["notes"] = ("Native alpha. The supplied 640 x 640 PNG is ready to build. "
                          "Each of the four characters is in a separate quadrant.")
    files[key] = (json.dumps(manifest, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    return files


def write_zip(path, files):
    import io
    buffer = io.BytesIO()
    with zipfile.ZipFile(buffer, "w") as archive:
        for name, data in files.items():
            if ".." in Path(name).parts or name.startswith(("/", "\\")) or ":" in name:
                raise ValueError("Unsafe archive entry")
            entry = zipfile.ZipInfo(name, (2026, 12, 16, 12, 0, 0))
            entry.create_system = 3
            entry.external_attr = (0o100755 if name.endswith(".exe") else 0o100644) << 16
            entry.compress_type = zipfile.ZIP_DEFLATED
            archive.writestr(entry, data, compresslevel=9)
    with zipfile.ZipFile(buffer) as archive:
        if archive.testzip() is not None or len(files) != len(archive.namelist()):
            raise ValueError("Archive did not verify")
    result = buffer.getvalue()
    export(path, result)
    print("OK   ", path.name, len(result), "bytes")
    return result


def guides():
    return {
        "先看我.txt": windows_text("Windows-1.1.0.txt"),
        "三步图解.png": (ROOT / "docs/images/quickstart.png").read_bytes(),
        "帮助 Help/Readme.txt": windows_text("Windows-EN-1.1.0.txt"),
        **{f"帮助 Help/Notices/{name}.txt": (ROOT / "licenses" / (name + ".txt")).read_bytes()
           for name in NOTICES},
    }


def build():
    subprocess.run([sys.executable, "tests/verify_windows.py"], cwd=ROOT, check=True)
    apps = {arch: (DIST / f"Windows-{arch}" / "Snowrest.exe").read_bytes()
            for arch in MACHINES}
    source = source_files()
    help_files = guides()
    media = {name: (DIST / "Preview" / name).read_bytes()
             for name in ("Snowrest.mp4", "Snowrest.png", "Pets.png", "Broom.png")}
    packages = {}
    for arch, data in apps.items():
        name = PREFIX + arch + ".zip"
        packages[name] = write_zip(RELEASE / name, {"Snowrest.exe": data, **help_files})
        export(UPLOAD / name, packages[name])
        # The native regression test reads copies from the actual compressed files.
        with zipfile.ZipFile(RELEASE / name) as z:
            for entry in z.namelist():
                export(ROOT / ".build" / VERSION / ("extracted-" + arch) / entry, z.read(entry))

    # Users receive precisely the same executable and zip as GitHub visitors.
    export(USER / "雪栖-Windows.zip", packages[PREFIX + "x64.zip"])
    export(USER / "三步图解.png", help_files["三步图解.png"])
    export(USER / "发给对方的话.txt", windows_text("转发短句.txt"))

    video = "Snowrest-1.1.0-Demo.mp4"
    export(UPLOAD / video, media["Snowrest.mp4"])
    export(UPLOAD / "SHA256SUMS.txt", sums({**packages, video: media["Snowrest.mp4"]}))
    export(GITHUB / "版本说明.md", source["docs/Release-1.1.0.md"])
    for name, data in source.items():
        export(REPO / name, data)

    # The combined bundle and source snapshot are for local archival use.
    binaries = {f"Windows-{a}/Snowrest.exe": data for a, data in apps.items()}
    combined = PREFIX + "All.zip"
    packages[combined] = write_zip(RELEASE / combined, {
        "先选版本.txt": windows_text("选择版本-1.1.0.txt"),
        **binaries, **help_files, "SHA256SUMS.txt": sums(binaries),
        **{"Preview/" + name: data for name, data in media.items()},
    })
    snapshot = PREFIX + "Source.zip"
    packages[snapshot] = write_zip(RELEASE / snapshot, {
        "Snowrest/" + name: data for name, data in source.items()
    })
    export(RELEASE / ("SHA256SUMS-" + VERSION + ".txt"), sums(packages))
    subprocess.run([sys.executable, "tests/verify_delivery.py"], cwd=ROOT, check=True)


if __name__ == "__main__":
    build()
