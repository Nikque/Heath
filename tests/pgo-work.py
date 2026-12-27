"""学習に成功しても失敗しても、作業場所の book を残す。"""
from pathlib import Path
import os
import subprocess
import tempfile

src = Path(__file__).resolve().parents[1] / "src"
make = (src / "Makefile").read_text(encoding="utf8")
nmake = (src / "NMakefile").read_text(encoding="utf8")
assert nmake.count("pgo-play.cmd") == 7 and "book.pgo" not in nmake
with tempfile.TemporaryDirectory(dir=Path.cwd()) as work:
    folder = Path(work)
    files = [folder / name for name in ("book.pgo", "book.pgo.store")]
    for path in files:
        path.write_bytes(b"keep")
    if os.name == "nt":
        fake = folder / "play.cmd"
        fake.write_text('@echo off\nif not "%1"=="-book-file" exit /b 99\necho test>"%~2"\necho test>"%~2.store"\nexit /b %result%\n', newline="\n")
        command = ["cmd", "/d", "/c", "call", str(src / "pgo-play.cmd"), "call", "play.cmd"]
    else:
        fake = folder / "play"
        fake.write_text('#!/bin/sh\nfor last do :; done\necho test >"$last"\necho test >"$last.store"\nexit "$result"\n', newline="\n")
        fake.chmod(0o700)
        recipe = make[make.index("dir=$$(mktemp"):make.index("\n\t$(PGO)", make.index("dir=$$(mktemp"))]
        command = ["sh", "-c", recipe.replace("$$", "$").replace("$(EXE)", "play")]
    for status in (0, 7):
        run = subprocess.run(command, cwd=folder, env=dict(os.environ, result=str(status)))
        assert run.returncode == status
        assert all(path.read_bytes() == b"keep" for path in files)
        assert set(folder.iterdir()) == {*files, fake}
