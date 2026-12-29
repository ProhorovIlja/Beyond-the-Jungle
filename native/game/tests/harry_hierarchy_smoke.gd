extends SceneTree
func _initialize():
	call_deferred("run")

func run():
	var args = OS.get_cmdline_user_args()
	if args.size() != 2:
		push_error("Expected attachment JSON and mesh directory")
		quit(1)
		return
	var data = JSON.parse_string(FileAccess.get_file_as_string(args[0]))
	var nodes = {}
	var rig = Node3D.new()
	root.add_child(rig)
	for part in data.parts:
		var id = int(part.id)
		var joint = Node3D.new()
		joint.name = "Part_%d" % id
		nodes[id] = joint
		var doc = GLTFDocument.new()
		var state = GLTFState.new()
		if doc.append_from_file(args[1].path_join("mesh_%d.glb" % id), state) != OK:
			quit(1)
			return
		joint.add_child(doc.generate_scene(state))
	for part in data.parts:
		var joint = nodes[int(part.id)]
		if part.parent == null:
			rig.add_child(joint)
		else:
			nodes[int(part.parent)].add_child(joint)
			var a = part.attachment_raw
			joint.position = Vector3(a[0], a[1], a[2])
	var before = nodes[11].global_position
	nodes[9].rotation.z = 0.5
	if nodes.size() != 15 or nodes[11].global_position.distance_to(before) <= 1.0:
		quit(1)
		return
	nodes[9].rotation.z = 0
	if nodes[11].global_position.distance_to(before) >= 0.01:
		quit(1)
		return
	print("BTJ_HARRY_HIERARCHY_OK parts=", nodes.size(), " meshes=", rig.find_children("*", "MeshInstance3D", true, false).size())
	quit()
