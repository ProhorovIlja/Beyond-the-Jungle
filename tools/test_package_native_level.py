"""Synthetic packaging regression tests; no original game assets required."""
import hashlib
import json
import tempfile
import unittest
from pathlib import Path
from package_native_level import package


class PackageTests(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.models = self.root / "models"
        self.models.mkdir()
        payload = b"synthetic model"
        (self.models / "mesh_1.glb").write_bytes(payload)
        self.manifest = self.root / "input.json"
        self.output = self.root / "output"
        self.data = {"version": 1, "coordinate_convention": "raw_unverified",
                     "assets": [{"id": 1, "file": "mesh_1.glb",
                                 "sha256": hashlib.sha256(payload).hexdigest()}],
                     "placements": [{"group": 0, "slot": 0, "mesh": 1}]}

    def run_package(self, terrain=None):
        self.manifest.write_text(json.dumps(self.data), encoding="utf-8")
        package(self.manifest, self.models, terrain, self.output)

    def reject(self):
        with self.assertRaises(ValueError):
            self.run_package()
        self.assertFalse(self.output.exists())

    def test_objects(self):
        self.run_package()
        self.assertEqual((self.output / "mesh_1.glb").read_bytes(), b"synthetic model")
        self.assertEqual(json.loads((self.output / "scene.json").read_text()), self.data)

    def test_terrain(self):
        terrain = self.root / "ground.glb"
        terrain.write_bytes(b"synthetic terrain")
        self.run_package(terrain)
        result = json.loads((self.output / "scene.json").read_text())
        self.assertEqual(result["terrain"]["sha256"], hashlib.sha256(terrain.read_bytes()).hexdigest())

    def test_bad_hash(self):
        self.data["assets"][0]["sha256"] = "0" * 64
        self.reject()

    def test_duplicate_asset(self):
        self.data["assets"].append(self.data["assets"][0].copy())
        self.reject()

    def test_duplicate_slot(self):
        self.data["placements"].append(self.data["placements"][0].copy())
        self.reject()

    def test_missing_model(self):
        self.data["placements"][0]["mesh"] = 2
        self.reject()

    def test_path_traversal(self):
        self.data["assets"][0]["file"] = "../mesh_1.glb"
        self.reject()

    def test_existing_output(self):
        self.output.mkdir()
        marker = self.output / "keep"
        marker.write_text("unchanged")
        with self.assertRaises(FileExistsError):
            self.run_package()
        self.assertEqual(marker.read_text(), "unchanged")


if __name__ == "__main__":
    unittest.main()
