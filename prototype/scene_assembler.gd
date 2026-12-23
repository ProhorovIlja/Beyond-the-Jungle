extends Node3D
## Diagnostic only: raw axes and Euler order are not verified.
@export var units_per_meter: float = 256.0
@export var manifest_path: String = "res://assets/scene.json"

func assemble() -> Dictionary:
	if units_per_meter <= 0.0:
		return {"error": "Invalid scale"}
	var file := FileAccess.open(manifest_path, FileAccess.READ)
	if file == null:
		return {"error": "Missing scene manifest"}
	var data = JSON.parse_string(file.get_as_text())
	if not data is Dictionary or data.get("version") != 1:
		return {"error": "Unsupported manifest"}
	var placements = data.get("placements")
	if not placements is Array:
		return {"error": "Missing placements"}
	var root := Node3D.new()
	root.name = "DiagnosticScene"
	var terrain_loaded := false
	var terrain_path := manifest_path.get_base_dir().path_join("ground.obj")
	if ResourceLoader.exists(terrain_path):
		var terrain_mesh := load(terrain_path) as Mesh
		if terrain_mesh != null:
			var terrain := MeshInstance3D.new()
			terrain.name = "DiagnosticTerrain"
			terrain.mesh = terrain_mesh
			terrain.scale = Vector3.ONE / units_per_meter
			var material := StandardMaterial3D.new()
			material.cull_mode = BaseMaterial3D.CULL_DISABLED
			terrain.material_override = material
			root.add_child(terrain)
			terrain_loaded = true
	var cache := {}
	var missing := 0
	var placed := 0
	for p in placements:
		if not p is Dictionary:
			missing += 1
			continue
		var pos = p.get("position_raw")
		var rot = p.get("rotation_raw")
		if not pos is Array or not rot is Array or pos.size() != 4 or rot.size() != 4:
			missing += 1
			continue
		var ident := int(p.get("mesh", -1))
		if ident < 0 or not p.get("geometry_available", false):
			missing += 1
			continue
		if not cache.has(ident):
			var path := manifest_path.get_base_dir().path_join("meshes/mesh_%d.obj" % ident)
			cache[ident] = load(path) as Mesh if ResourceLoader.exists(path) else null
		var mesh = cache[ident]
		if mesh == null:
			missing += 1
			continue
		var instance := MeshInstance3D.new()
		instance.mesh = mesh
		instance.position = Vector3(pos[0], pos[1], pos[2]) / units_per_meter
		instance.rotation = Vector3(rot[0], rot[1], rot[2]) * (TAU / 4096.0)
		instance.scale = Vector3.ONE / units_per_meter
		root.add_child(instance)
		placed += 1
	var old := get_node_or_null("DiagnosticScene")
	if old != null:
		remove_child(old)
		old.queue_free()
	add_child(root)
	return {"placed": placed, "missing": missing, "cached_ids": cache.size(), "terrain_loaded": terrain_loaded}
