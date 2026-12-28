extends SceneTree
const Player = preload("res://diagnostic_player.gd")
const Spawn = preload("res://spawn_selector.gd")
func _initialize():
	call_deferred("run")
func run():
	var args = OS.get_cmdline_user_args()
	if args.size() != 1 or not ClassDB.class_exists("BtjSession"):
		quit(1)
		return
	var doc = GLTFDocument.new()
	var state = GLTFState.new()
	if doc.append_from_file(args[0], state) != OK:
		quit(2)
		return
	var terrain = doc.generate_scene(state)
	var anchor = Node3D.new()
	anchor.scale = Vector3.ONE / 256.0
	root.add_child(anchor)
	anchor.add_child(terrain)
	for mesh in terrain.find_children("*", "MeshInstance3D", true, false):
		mesh.create_trimesh_collision()
	await physics_frame
	await physics_frame
	var hit = Spawn.find_ground(anchor.get_world_3d().direct_space_state)
	if hit.is_empty():
		quit(3)
		return
	var player = Player.new()
	player.position = hit.position + Vector3.UP * 1.2
	root.add_child(player)
	var session = ClassDB.instantiate("BtjSession")
	for i in range(60):
		await physics_frame
		session.step_with_input(0)
		player.advance(1.0/60.0, session.input_held(), session.input_pressed())
	var start = player.position
	var grounded = player.is_on_floor()
	for i in range(30):
		await physics_frame
		session.step_with_input(Player.RIGHT)
		player.advance(1.0/60.0, session.input_held(), session.input_pressed())
	var distance = Vector2(player.position.x-start.x,player.position.z-start.z).length()
	var before_jump = player.position.y
	var peak = before_jump
	var airborne = false
	var landed = false
	var presses = 0
	for i in range(120):
		await physics_frame
		if not session.step_with_input(Player.JUMP):
			quit(5)
			return
		if session.input_pressed() & Player.JUMP:
			presses += 1
		player.advance(1.0/60.0, session.input_held(), session.input_pressed())
		peak = maxf(peak, player.position.y)
		if not player.is_on_floor(): airborne = true
		elif airborne: landed = true
	var ok = grounded and distance > 1.0 and airborne and landed and player.is_on_floor() and presses == 1 and peak-before_jump > 0.4 and absf(player.position.y-before_jump) < 0.1
	print("TERRAIN_JUMP rise=",peak-before_jump," landing_delta=",player.position.y-before_jump," presses=",presses," landed=",landed," ticks=",session.tick())
	print("BTJ_TERRAIN_JUMP_OK=",ok)
	quit(0 if ok else 4)
