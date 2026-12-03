#!/usr/bin/env python3
"""Offline integration and path-safety tests for Niv (uses a local Git repo)."""
import os
from pathlib import Path
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parent.parent
NOVA = ROOT / "nova"


def invoke(cwd, *args, ok=True):
    p = subprocess.run([str(NOVA), "niv", *args], cwd=cwd, text=True,
                       stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    assert (p.returncode == 0) == ok, (args, p.returncode, p.stdout, p.stderr)
    return p.stdout + p.stderr


with tempfile.TemporaryDirectory(prefix="nova-niv-") as temp:
    root = Path(temp)
    project = root / "project"
    project.mkdir()
    source = root / "source $(touch INJECTED) with spaces" / "demo.git"
    source.mkdir(parents=True)
    subprocess.run(["git", "init", "-q", str(source)], check=True)
    (source / "demo.nv").write_text('print("installed")\n')
    subprocess.run(["git", "-C", str(source), "add", "demo.nv"], check=True)
    subprocess.run(["git", "-C", str(source), "-c", "user.name=Test", "-c", "user.email=test@example.invalid", "commit", "-qm", "initial"], check=True)
    invoke(project, "init")
    invoke(project, "init")
    assert (project / "nova.json").exists()
    invoke(project, "install", "file://" + str(source))
    assert (project / "nova_pkg" / "demo" / "demo.nv").exists()
    assert "demo" in invoke(project, "list")
    invoke(project, "install", "file://" + str(source))  # existing package is not replaced
    sentinel = root / "sentinel"
    sentinel.mkdir()
    (sentinel / "keep").write_text("safe")
    for bad in ("..", "../sentinel", "demo/../../sentinel", ".", "-rf", "demo;touch INJECTED", ""):
        invoke(project, "remove", bad, ok=False)
    for bad in ("owner/repo;touch INJECTED", "owner/repo/extra", "ext::sh -c evil", "owner/../x", "-option"):
        invoke(project, "install", bad, ok=False)
    assert not (project / "INJECTED").exists()
    assert (sentinel / "keep").read_text() == "safe"
    # Removing a symlink removes the link, not the external directory.
    (project / "nova_pkg" / "link").symlink_to(sentinel, target_is_directory=True)
    invoke(project, "remove", "link")
    assert (sentinel / "keep").read_text() == "safe"
    invoke(project, "remove", "demo")
    assert not (project / "nova_pkg" / "demo").exists()
    invoke(project, "remove", "missing", ok=False)
    # The package root itself may not be a symlink to an unrelated directory.
    elsewhere = root / "symlink-project"
    elsewhere.mkdir()
    (elsewhere / "nova_pkg").symlink_to(sentinel, target_is_directory=True)
    invoke(elsewhere, "remove", "keep", ok=False)
    invoke(elsewhere, "install", source.as_uri(), ok=False)
    assert (sentinel / "keep").exists()
    # make clean must not remove packages or unrelated project files.
    (project / "Makefile").write_text((ROOT / "Makefile").read_text())
    (project / "nova_pkg" / "keep").mkdir()
    (project / "nova_pkg" / "keep" / "keep.nv").write_text("keep")
    subprocess.run(["make", "clean"], cwd=project, check=True, stdout=subprocess.PIPE)
    assert (project / "nova_pkg" / "keep" / "keep.nv").read_text() == "keep"
print("niv integration and make clean: ok")
