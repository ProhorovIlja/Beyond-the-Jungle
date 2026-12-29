extends Node3D
## Experimental raw-coordinate rig; original Euler order is not verified.
var joints: Dictionary = {}

func load_parts(manifest_path: String, mesh_dir: String) -> bool:
	if not joints.is_empty():
		return false
	var data = JSON.parse_string(FileAccess.get_file_as_string(manifest_path))
	if not data is Dictionary or not data.get("parts") is Array or data.parts.size() != 15:
		return false
	var staged = Node3D.new()
	var pending = {}
	for part in data.parts:
		var id = int(part.id)
		if id < 0 or id >= 15 or pending.has(id):
			staged.free()
			return false
		var parent = part.parent
		if (id == 0 and parent != null) or (id != 0 and (parent == null or not pending.has(int(parent)))):
			staged.free()
			return false
		var doc = GLTFDocument.new()
		var state = GLTFState.new()
		if doc.append_from_file(mesh_dir.path_join("mesh_%d.glb" % id), state) != OK:
			staged.free()
			return false
		var model = doc.generate_scene(state)
		if model == null:
			staged.free()
			return false
		var joint = Node3D.new()
		joint.name = "Part_%d" % id
		if id == 0:
			staged.add_child(joint)
		else:
			pending[int(parent)].add_child(joint)
			var a = part.attachment_raw
			joint.position = Vector3(a[0], a[1], a[2])
		joint.add_child(model)
		pending[id] = joint
	add_child(staged)
	joints = pending
	return true

func apply_pose(angles: PackedInt32Array) -> bool:
	if joints.size() != 15 or angles.size() != 45:
		return false
	for id in range(15):
		joints[id].rotation = Vector3(angles[id*3], angles[id*3+1], angles[id*3+2]) * TAU / 4096.0
	return true
