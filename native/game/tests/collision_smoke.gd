extends SceneTree
const Loader = preload("res://level_loader.gd")
func _initialize():
	call_deferred("run")
func run():
	var paths := OS.get_cmdline_user_args()
	if paths.is_empty():
		quit(1)
		return
	for path in paths:
		var loader = Loader.new()
		root.add_child(loader)
		if not loader.load_level(path):
			quit(2)
			return
		var meshes = loader.find_children("*", "MeshInstance3D", true, false)
		for mesh in meshes:
			mesh.create_trimesh_collision()
		await physics_frame
		await physics_frame
		var hits = 0
		for x in [-120, -60, 0, 60, 120]:
			for z in [-120, -60, 0, 60, 120]:
				var q = PhysicsRayQueryParameters3D.create(Vector3(x,500,z),Vector3(x,-500,z))
				if not loader.get_world_3d().direct_space_state.intersect_ray(q).is_empty():
					hits += 1
		print(path.get_file(), " meshes=", meshes.size(), " hits=", hits, "/25")
		loader.free()
		if hits != 25:
			quit(3)
			return
	print("BTJ_COLLISION_OK")
	quit(0)
