extends SceneTree
func _initialize():
	call_deferred("run")
func run():
	var args = OS.get_cmdline_user_args()
	if args.size() != 3 or not ClassDB.class_exists("BtjSession"):
		quit(1)
		return
	var data = JSON.parse_string(FileAccess.get_file_as_string(args[0]))
	var rig = Node3D.new()
	root.add_child(rig)
	var joints = {}
	for part in data.parts:
		var id = int(part.id)
		var joint = Node3D.new()
		joints[id] = joint
		var doc = GLTFDocument.new()
		var state = GLTFState.new()
		if doc.append_from_file(args[1].path_join("mesh_%d.glb" % id), state) != OK:
			quit(2)
			return
		joint.add_child(doc.generate_scene(state))
	for part in data.parts:
		var joint = joints[int(part.id)]
		if part.parent == null:
			rig.add_child(joint)
		else:
			joints[int(part.parent)].add_child(joint)
			var a = part.attachment_raw
			joint.position = Vector3(a[0], a[1], a[2])
	var s = ClassDB.instantiate("BtjSession")
	if joints.size() != 15 or not s.load_animation_archive(FileAccess.get_file_as_bytes(args[2])):
		quit(3)
		return
	var frames = 0
	var changed = 0
	for clip in range(s.animation_clip_count()):
		if not s.select_animation(clip):
			quit(4)
			return
		var previous = joints[11].global_position
		while true:
			var angles = s.animation_rotations()
			if angles.size() != 45:
				quit(5)
				return
			for id in range(15):
				joints[id].rotation = Vector3(angles[id*3], angles[id*3+1], angles[id*3+2]) * TAU / 4096.0
			var now = joints[11].global_position
			if not now.is_finite():
				quit(6)
				return
			if now.distance_to(previous) > 0.01:
				changed += 1
			previous = now
			frames += 1
			if not s.advance_animation(1) or frames > 100000:
				quit(7)
				return
			if s.animation_frame_index() == 0:
				break
	print("BTJ_NATIVE_RIG_OK clips=", s.animation_clip_count(), " frames=", frames, " changed=", changed, " meshes=", rig.find_children("*", "MeshInstance3D", true, false).size())
	quit()
