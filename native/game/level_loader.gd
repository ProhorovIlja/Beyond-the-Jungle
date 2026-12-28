extends Node3D
## Diagnostic raw coordinate convention, not certified original transforms.
const UNITS := 256.0

func load_level(directory: String, terrain_collision: bool = false) -> bool:
	var manifest = JSON.parse_string(FileAccess.get_file_as_string(directory.path_join("scene.json")))
	if not manifest is Dictionary or manifest.get("version") != 1:
		return false
	if manifest.get("coordinate_convention") != "raw_unverified":
		return false
	var models := {}
	var staged := Node3D.new()
	for asset in manifest.get("assets", []):
		var id := int(asset["id"])
		var filename := "mesh_%d.glb" % id
		if models.has(id) or asset["file"] != filename:
			staged.free()
			return false
		var path := directory.path_join(filename)
		if FileAccess.get_sha256(path) != asset["sha256"]:
			staged.free()
			return false
		var doc := GLTFDocument.new()
		var state := GLTFState.new()
		if doc.append_from_file(path, state) != OK:
			staged.free()
			return false
		var model := doc.generate_scene(state)
		if model == null:
			staged.free()
			return false
		var packed := PackedScene.new()
		var result := packed.pack(model)
		model.free()
		if result != OK:
			staged.free()
			return false
		models[id] = packed
	for placement in manifest.get("placements", []):
		var id := int(placement["mesh"])
		if not models.has(id):
			staged.free()
			return false
		var p = placement["position_raw"]
		var r = placement["rotation_raw"]
		var anchor := Node3D.new()
		anchor.name = "object_%d_%d" % [int(placement["group"]), int(placement["slot"])]
		anchor.position = Vector3(p[0], p[1], p[2]) / UNITS
		anchor.rotation = Vector3(r[0], r[1], r[2]) * TAU / 4096.0
		anchor.scale = Vector3.ONE / UNITS
		anchor.set_meta("asset_id", id)
		anchor.add_child(models[id].instantiate())
		staged.add_child(anchor)
	# Optional terrain uses the same experimental raw-unit convention.
	if manifest.has("terrain"):
		var terrain = manifest["terrain"]
		if not terrain is Dictionary or terrain.get("file") != "terrain.glb":
			staged.free()
			return false
		var terrain_path := directory.path_join("terrain.glb")
		var expected := str(terrain.get("sha256", ""))
		if expected.length() != 64 or FileAccess.get_sha256(terrain_path) != expected:
			staged.free()
			return false
		var terrain_doc := GLTFDocument.new()
		var terrain_state := GLTFState.new()
		if terrain_doc.append_from_file(terrain_path, terrain_state) != OK:
			staged.free()
			return false
		var terrain_scene := terrain_doc.generate_scene(terrain_state)
		if terrain_scene == null:
			staged.free()
			return false
		var terrain_anchor := Node3D.new()
		terrain_anchor.name = "DiagnosticTerrain"
		terrain_anchor.scale = Vector3.ONE / UNITS
		terrain_anchor.add_child(terrain_scene)
		if terrain_collision:
			for mesh in terrain_anchor.find_children("*", "MeshInstance3D", true, false):
				if mesh.mesh != null:
					mesh.create_trimesh_collision()
		staged.add_child(terrain_anchor)
		staged.set_meta("terrain_loaded", true)
	else:
		staged.set_meta("terrain_loaded", false)
	add_child(staged)
	return true
