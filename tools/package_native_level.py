"""Package existing diagnostic GLBs into a private, checksum-verified level."""
import argparse
import hashlib
import json
import shutil
import tempfile
from pathlib import Path


def digest(path):
    with path.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def package(manifest, models, terrain, output):
    data = json.loads(manifest.read_text(encoding="utf-8"))
    if data.get("version") != 1 or data.get("coordinate_convention") != "raw_unverified":
        raise ValueError("Unsupported manifest contract")
    if output.exists():
        raise FileExistsError(output)
    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=output.parent) as temp:
        stage = Path(temp) / "level"
        stage.mkdir()
        ids = set()
        for asset in data["assets"]:
            ident = asset["id"]
            if type(ident) is not int or ident < 0 or ident in ids:
                raise ValueError("Invalid or duplicate asset ID")
            ids.add(ident)
            name = f"mesh_{ident}.glb"
            if asset["file"] != name:
                raise ValueError("Unexpected asset filename")
            target = stage / name
            shutil.copyfile(models / name, target)
            if digest(target) != asset["sha256"]:
                raise ValueError(f"Checksum mismatch: {name}")
        slots = set()
        for placement in data["placements"]:
            slot = (placement["group"], placement["slot"])
            if slot in slots or placement["mesh"] not in ids:
                raise ValueError("Duplicate slot or unresolved model")
            slots.add(slot)
        if terrain is not None:
            target = stage / "terrain.glb"
            shutil.copyfile(terrain, target)
            data["terrain"] = {"file": target.name, "sha256": digest(target)}
        else:
            data.pop("terrain", None)
        (stage / "scene.json").write_text(json.dumps(data, indent=2, allow_nan=False) + "\n", encoding="utf-8")
        if output.exists():
            raise FileExistsError(output)
        stage.rename(output)
    print(f"Packaged {len(ids)} models, {len(slots)} placements; terrain={terrain is not None}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--manifest", type=Path, required=True)
    parser.add_argument("--models", type=Path, required=True)
    parser.add_argument("--terrain", type=Path)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()
    package(args.manifest, args.models, args.terrain, args.output)


if __name__ == "__main__":
    main()
