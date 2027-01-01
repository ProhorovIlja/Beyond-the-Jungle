"""Explicit one-shot test; supply the user's existing exact recomp-ui checkout."""
import argparse
from pathlib import Path
import tempfile
import sys
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from prepare_settings_provider import PINS, git_blob, prepare

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("--ui-root", type=Path, required=True)
args = p.parse_args()
src = args.ui_root.resolve()
with tempfile.TemporaryDirectory() as d:
    d = Path(d)
    root = d / "ui"
    folder = root / "src/consoles/psx"
    folder.mkdir(parents=True)
    assert prepare(src, d / "exact") == 2
    for name, sha in PINS.items():
        b = (src / "src/consoles/psx" / name).read_bytes().replace(b"\r\n", b"\n")
        assert git_blob(b) == sha
        (folder / name).write_bytes(b.replace(b"\n", b"\r\n"))
    assert prepare(root, d / "crlf") == 2
    assert all((d / "exact" / n).read_bytes() == (d / "crlf" / n).read_bytes() for n in PINS)
    f = folder / "psx_menu_provider.cpp"
    f.write_bytes(f.read_bytes() + b"\nchanged")
    try:
        prepare(root, d / "bad")
    except ValueError:
        pass
    else:
        raise AssertionError("dirty upstream pin accepted")
    assert not (d / "bad").exists()
    try:
        prepare(root, root / "out")
    except ValueError:
        pass
    else:
        raise AssertionError("in-tree output accepted")
    assert not (root / "out").exists()
print("E21_PIN_PASS exact, CRLF, changed-source rejection, in-tree output rejection")
