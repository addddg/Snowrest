"""Offline check of exactly what will be sent to users and to GitHub."""
import hashlib
from pathlib import Path, PurePosixPath
import re
import zipfile

ROOT = Path(__file__).resolve().parents[1]
DIST = ROOT / "dist" / "1.1.0"
RELEASE = ROOT / "release"
USER = ROOT / "交付" / "01-发给用户"
GITHUB = ROOT / "交付" / "02-GitHub"
REPO = GITHUB / "Snowrest"
UPLOAD = GITHUB / "Release"
PREFIX = "Snowrest-1.1.0-Windows-"
ARCHES = ("x64", "x86", "arm64")
PRIVATE = [str(p).replace("\\", "/") for p in (ROOT, Path.home())]


def sha(data):
    return hashlib.sha256(data).hexdigest()


def inventory(folder):
    return {p.relative_to(folder).as_posix() for p in folder.rglob("*")
            if p.is_file() and ".git" not in p.relative_to(folder).parts}


def public_copy(data):
    text = data.decode("utf-8-sig")
    assert text.strip() and "\ufffd" not in text and "\x00" not in text
    return text


def check_file(name, data):
    path = PurePosixPath(name)
    assert not path.is_absolute() and ":" not in name and "\\" not in name
    assert all(not part.startswith(".") for part in path.parts[:-1]), name
    assert "__pycache__" not in path.parts, name
    assert not name.endswith((".ini", ".env", ".pdb", ".log", ".tmp", ".key", ".pyc")), name
    for encoding in ("utf-8", "utf-16le"):
        lower = data.lower()
        for private in PRIVATE:
            for location in (private, private.replace("/", "\\")):
                assert location.encode(encoding).lower() not in lower, name
    if path.suffix in (".md", ".txt") and not {"licenses", "Notices"}.intersection(path.parts):
        public_copy(data)


def load_zip(path):
    with zipfile.ZipFile(path) as archive:
        assert archive.testzip() is None
        names = archive.namelist()
        assert len(names) == len(set(name.casefold() for name in names))
        files = {n: archive.read(n) for n in names}
        for name, data in files.items():
            check_file(name, data)
        return files


def verify_sums(text, get, expected):
    entries = {}
    for line in text.decode("utf-8").splitlines():
        expected_hash, name = line.split("  ", 1)
        assert name in expected and name not in entries, name
        entries[name] = expected_hash
        assert sha(get(name)) == expected_hash, name
    assert set(entries) == expected


def verify_repo():
    source = load_zip(RELEASE / (PREFIX + "Source.zip"))
    names = inventory(REPO)
    assert {"Snowrest/" + n for n in names} == set(source)
    assert {"README.md", ".gitignore", ".gitattributes", "src/win/main.cpp", "build-windows.ps1",
            "tools/package_windows.py", "tests/verify_delivery.py", "docs/images/quickstart.png"} <= names
    for name in names:
        data = (REPO / name).read_bytes()
        assert source["Snowrest/" + name] == data
        assert Path(name).suffix.lower() not in {".exe", ".msi", ".zip", ".mov", ".mp4", ".res", ".obj"}
        if name.endswith(".md"):
            doc = (REPO / name)
            for ref in re.findall(r'(?:\]\(|src=")([^")]+)', data.decode("utf-8-sig")):
                if "://" in ref or ref.startswith("#"):
                    continue
                target = (doc.parent / ref.split("#")[0]).resolve()
                assert target.is_relative_to(REPO) and target.exists(), (name, ref)
        if name.endswith((".cpp", ".hpp")):
            for rel in re.findall(rb'#include\s+"([^"]+)"', data):
                dep = ((REPO / name).parent / rel.decode()).resolve()
                assert dep.is_relative_to(REPO) and dep.is_file(), dep
    rc = (REPO / "src/win/app.rc").read_text(encoding="utf-8")
    for rel in re.findall(r'(?:RCDATA|ICON|RT_MANIFEST)\s+"([^"]+)"', rc):
        assert (REPO / "src/win" / rel).is_file(), rel
    assert (GITHUB / "版本说明.md").read_bytes() == (REPO / "docs/Release-1.1.0.md").read_bytes()
    print(f"OK    {len(names)} source files, local links, includes and Windows resources")


def main():
    verify_repo()
    names = {PREFIX + arch + ".zip" for arch in ARCHES}
    demo = "Snowrest-1.1.0-Demo.mp4"
    assert inventory(UPLOAD) == names | {demo, "SHA256SUMS.txt"}
    verify_sums((UPLOAD / "SHA256SUMS.txt").read_bytes(), lambda name: (UPLOAD / name).read_bytes(),
                names | {demo})
    verify_sums((RELEASE / "SHA256SUMS-1.1.0.txt").read_bytes(), lambda name: (RELEASE / name).read_bytes(),
                names | {PREFIX + tail for tail in ("All.zip", "Source.zip")})
    assert (UPLOAD / demo).read_bytes() == (DIST / "Preview/Snowrest.mp4").read_bytes()
    assert inventory(USER) == {"雪栖-Windows.zip", "三步图解.png", "发给对方的话.txt"}
    assert (USER / "雪栖-Windows.zip").read_bytes() == (UPLOAD / (PREFIX + "x64.zip")).read_bytes()
    chat = public_copy((USER / "发给对方的话.txt").read_bytes())
    assert len(chat.strip()) <= 155 and "Snowrest" in chat and "退出" in chat
    combined = load_zip(RELEASE / (PREFIX + "All.zip"))
    verify_sums(combined["SHA256SUMS.txt"], combined.__getitem__,
                {"Windows-" + a + "/Snowrest.exe" for a in ARCHES})
    notices = {"帮助 Help/Notices/" + p.name: p.read_bytes() for p in (ROOT / "licenses").glob("*.txt")}
    for arch in ARCHES:
        name = PREFIX + arch + ".zip"
        assert (UPLOAD / name).read_bytes() == (RELEASE / name).read_bytes()
        files = load_zip(UPLOAD / name)
        assert set(files) == {"Snowrest.exe", "先看我.txt", "三步图解.png", "帮助 Help/Readme.txt"} | set(notices)
        path = "Windows-" + arch + "/Snowrest.exe"
        assert files["Snowrest.exe"] == combined[path] == (DIST / path).read_bytes()
        assert files["三步图解.png"] == (USER / "三步图解.png").read_bytes()
        assert files["三步图解.png"] == (REPO / "docs/images/quickstart.png").read_bytes()
        assert files["先看我.txt"].startswith(b"\xef\xbb\xbf")
        quick = public_copy(files["先看我.txt"]).replace("\r\n", "\n")
        assert len(quick.strip()) < 230
        assert all(token in quick for token in ("全部解压缩", "双击", "Snowrest.exe", "Windows", "退出"))
        assert quick == (REPO / "docs/Windows-1.1.0.txt").read_text(encoding="utf-8-sig")
        for entry, data in notices.items():
            assert files[entry] == combined[entry] == data
        print(f"OK    {arch} single app, short guide, illustration, {len(notices)} notices, matching bytes")
    print("OK    local release, GitHub attachments, source tree and end-user copy verified")


if __name__ == "__main__":
    main()
