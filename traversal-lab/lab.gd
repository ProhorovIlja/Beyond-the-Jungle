extends Node3D
## Standalone, asset-free original physics and gameplay sandbox.

class Runner extends CharacterBody3D:
	const SPEED := 6.0
	const ACCEL := 32.0
	const GRAVITY := 22.0
	const JUMP := 8.5
	const COYOTE := 0.12
	const BUFFER := 0.14
	var coyote := 0.0
	var buffered := 0.0

	func tick(delta: float, movement: Vector2, jump_pressed: bool) -> void:
		coyote = COYOTE if is_on_floor() else maxf(0.0, coyote - delta)
		buffered = BUFFER if jump_pressed else maxf(0.0, buffered - delta)
		var desired := Vector3(movement.x, 0, movement.y) * SPEED
		velocity.x = move_toward(velocity.x, desired.x, ACCEL * delta)
		velocity.z = move_toward(velocity.z, desired.z, ACCEL * delta)
		velocity.y -= GRAVITY * delta
		if buffered > 0.0 and coyote > 0.0:
			velocity.y = JUMP
			buffered = 0.0
			coyote = 0.0
		move_and_slide()

	func warp(point: Vector3) -> void:
		global_position = point
		velocity = Vector3.ZERO
		coyote = 0.0
		buffered = 0.0

const START := Vector3(0, 1.1, 0)
const CHECKPOINT := Vector3(0, 1.1, -8)
var player: Runner
var camera: Camera3D
var status: Label
var course_start := START
var checkpoint_point := CHECKPOINT
var respawn := START
var collected: Dictionary = {}
var finished := false
var falls := 0
var tokens: Array[Area3D] = []
var gate: Area3D
var marker: Area3D
var testing := false
var test_failed := false
var hazard_hits := 0
var pending_hazard := false
var pause_overlay: CanvasLayer
var elapsed_seconds := 0.0
var displayed_second := 0

func _ready() -> void:
	testing = "--self-test" in OS.get_cmdline_user_args()
	build_course()
	var saved := AppState.consume_resume(scene_file_path)
	if not saved.is_empty():
		restore_snapshot(saved)
	if testing:
		run_tests()
	elif "--route-test" in OS.get_cmdline_user_args():
		run_route_test()

func visual(parent: Node3D, size: Vector3, color: Color) -> void:
	var mesh := MeshInstance3D.new()
	var box := BoxMesh.new()
	box.size = size
	mesh.mesh = box
	var material := StandardMaterial3D.new()
	material.albedo_color = color
	mesh.material_override = material
	parent.add_child(mesh)

func shape(parent: CollisionObject3D, size: Vector3) -> CollisionShape3D:
	var collider := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = size
	collider.shape = box
	parent.add_child(collider)
	return collider

func platform(point: Vector3, size: Vector3) -> void:
	var body := StaticBody3D.new()
	body.position = point
	add_child(body)
	shape(body, size)
	visual(body, size, Color("#42757d"))

func trigger(point: Vector3, size: Vector3, tint: Color, callback: Callable) -> Area3D:
	var area := Area3D.new()
	area.collision_layer = 0
	area.collision_mask = 2
	area.position = point
	add_child(area)
	shape(area, size)
	visual(area, size, tint)
	area.body_entered.connect(callback)
	return area

func build_course() -> void:
	var env := WorldEnvironment.new()
	env.environment = Environment.new()
	env.environment.background_mode = Environment.BG_COLOR
	env.environment.background_color = Color("#192734")
	env.environment.ambient_light_source = Environment.AMBIENT_SOURCE_COLOR
	env.environment.ambient_light_color = Color("#d4e5ef")
	env.environment.ambient_light_energy = 0.65
	add_child(env)
	var sun := DirectionalLight3D.new()
	sun.rotation_degrees = Vector3(-55, -35, 0)
	sun.shadow_enabled = true
	add_child(sun)
	create_layout()
	respawn = course_start
	player = Runner.new()
	player.collision_layer = 2
	player.collision_mask = 1
	player.position = course_start
	add_child(player)
	shape(player, Vector3(0.65, 1.5, 0.65))
	visual(player, Vector3(0.65, 1.5, 0.65), Color("#e7bd77"))
	create_objectives()
	camera = Camera3D.new()
	add_child(camera)
	camera.current = true
	camera.position = player.position + Vector3(0, 6.5, 9.5)
	camera.look_at(player.position + Vector3(0, 0, -3))
	var overlay := CanvasLayer.new()
	add_child(overlay)
	status = Label.new()
	status.position = Vector2(18, 14)
	status.add_theme_font_size_override("font_size", 19)
	overlay.add_child(status)
	pause_overlay = preload("res://pause_overlay.gd").new()
	add_child(pause_overlay)
	update_hud()

func create_layout() -> void:
	platform(Vector3(0, -0.5, 0), Vector3(6, 1, 6))
	platform(Vector3(0, -0.5, -8), Vector3(5, 1, 5))
	platform(Vector3(2, 0, -14), Vector3(4, 1, 4))
	platform(Vector3(-1, 0.5, -20), Vector3(5, 1, 5))
	platform(Vector3(-1, 0.5, -26), Vector3(5, 1, 5))

func create_objectives() -> void:
	marker = trigger(checkpoint_point, Vector3(1.8, 1.5, 0.4), Color("#6fe9b6"), on_checkpoint)
	add_tokens([Vector3(1.1, 1, -1), Vector3(2, 1.5, -14), Vector3(-2, 2, -20)])
	gate = trigger(Vector3(-1, 2, -26), Vector3(2, 2, 0.4), Color("#8297ed"), on_gate)

func add_tokens(points: Array) -> void:
	for point in points:
		var id := tokens.size()
		tokens.append(trigger(point, Vector3(0.6, 0.6, 0.6), Color("#f7d15c"), on_token.bind(id)))

func on_hazard(body: Node3D) -> void:
	if body == player and not finished:
		pending_hazard = true

func next_course() -> void:
	get_tree().change_scene_to_file("res://mechanics.tscn")

func on_checkpoint(body: Node3D) -> void:
	if body == player and not finished:
		respawn = checkpoint_point
		marker.hide()
		update_hud()

func on_token(body: Node3D, id: int) -> void:
	if body != player or finished or collected.has(id):
		return
	collected[id] = true
	tokens[id].hide()
	tokens[id].set_deferred("monitoring", false)
	update_hud()
	if collected.size() == tokens.size() and gate.overlaps_body(player):
		on_gate(player)

func on_gate(body: Node3D) -> void:
	if body == player and collected.size() == tokens.size() and not finished:
		finished = true
		player.velocity = Vector3.ZERO
		update_hud()

func update_hud() -> void:
	status.text = "Tokens %d/%d  |  Falls %d  |  Hits %d  |  %02d:%02d  |  %s\nWASD / stick: move   %s / A: jump   R / Y: retry   Esc / Back: pause" % [
		collected.size(), tokens.size(), falls, hazard_hits, int(elapsed_seconds) / 60, int(elapsed_seconds) % 60, "Complete! N / Start: next course" if finished else ("Checkpoint saved" if respawn == checkpoint_point else "Reach the blue gate"), AppState.jump_label()]

func snapshot() -> Dictionary:
	var ids := collected.keys()
	ids.sort()
	return {"version": AppState.save_store.VERSION, "course": AppState.COURSE_PATHS.find(scene_file_path),
		"checkpoint": respawn == checkpoint_point, "tokens": ids, "falls": falls,
		"hazard_hits": hazard_hits, "elapsed_ms": roundi(elapsed_seconds * 1000),
		"switch_open": snapshot_switch(), "finished": finished}

func snapshot_switch() -> bool:
	return false

func restore_switch(_opened: bool) -> void:
	pass

func restore_snapshot(saved: Dictionary) -> void:
	respawn = checkpoint_point if saved["checkpoint"] else course_start
	if saved["checkpoint"]:
		marker.hide()
	collected.clear()
	for id in saved["tokens"]:
		collected[id] = true
		tokens[id].hide()
		tokens[id].set_deferred("monitoring", false)
	falls = saved["falls"]
	hazard_hits = saved["hazard_hits"]
	elapsed_seconds = float(saved["elapsed_ms"]) / 1000.0
	displayed_second = int(elapsed_seconds)
	finished = saved["finished"]
	pending_hazard = false
	restore_switch(saved["switch_open"])
	player.warp(respawn)
	camera.position = player.position + Vector3(0, 6.5, 9.5)
	camera.look_at(player.position + Vector3(0, 0, -3))
	update_hud()

func retry() -> void:
	falls += 1
	pending_hazard = false
	player.warp(respawn)
	update_hud()

func restart() -> void:
	finished = false
	falls = 0
	hazard_hits = 0
	elapsed_seconds = 0.0
	displayed_second = 0
	pending_hazard = false
	respawn = course_start
	collected.clear()
	marker.show()
	for token in tokens:
		token.show()
		token.set_deferred("monitoring", true)
	player.warp(course_start)
	update_hud()

func _physics_process(delta: float) -> void:
	if finished and Input.is_action_just_pressed(&"lab_next"):
		next_course()
		return
	if finished and Input.is_action_just_pressed(&"lab_retry"):
		restart()
	elif not finished:
		elapsed_seconds += delta
		if int(elapsed_seconds) != displayed_second:
			displayed_second = int(elapsed_seconds)
			update_hud()
		if pending_hazard:
			hazard_hits += 1
			retry()
		elif Input.is_action_just_pressed(&"lab_retry") or player.position.y < -8:
			retry()
		else:
			player.tick(delta, Input.get_vector(&"lab_left", &"lab_right", &"lab_forward", &"lab_back"),
				Input.is_action_just_pressed(&"lab_jump"))
	var target := player.position + Vector3(0, 6.5, 9.5)
	camera.position = camera.position.lerp(target, 1.0 - exp(-AppState.camera_response * delta))
	camera.look_at(player.position + Vector3(0, 0, -3))

func frames(count: int) -> void:
	for i in count:
		await get_tree().physics_frame

func check(condition: bool, message: String) -> void:
	if not condition:
		test_failed = true
		push_error("LAB TEST FAILED: " + message)

func finish_test(marker_text: String) -> void:
	if test_failed:
		get_tree().quit(1)
	else:
		print(marker_text)
		get_tree().quit(0)

func run_tests() -> void:
	await frames(24)
	check(player.is_on_floor(), "ground collision")
	var start_x := player.position.x
	Input.action_press(&"lab_right")
	await frames(12)
	Input.action_release(&"lab_right")
	await frames(12)
	check(player.position.x > start_x + 0.4, "movement input")
	var ground_y := player.position.y
	Input.action_press(&"lab_jump")
	await frames(2)
	Input.action_release(&"lab_jump")
	await frames(10)
	check(player.position.y > ground_y + 0.5, "jump")
	await frames(60)
	check(player.is_on_floor(), "landing")
	player.warp(gate.position)
	await frames(5)
	check(not finished, "locked exit")
	player.warp(CHECKPOINT)
	await frames(5)
	check(respawn == CHECKPOINT, "checkpoint trigger")
	player.warp(Vector3(30, -10, 0))
	await frames(5)
	check(falls == 1 and player.position.distance_to(CHECKPOINT) < 1.0, "fall respawn")
	for token in tokens:
		player.warp(token.position)
		await frames(6)
	check(collected.size() == tokens.size(), "collectible triggers")
	player.warp(tokens[0].position)
	await frames(5)
	check(collected.size() == tokens.size(), "duplicate pickup ignored")
	player.warp(gate.position)
	await frames(5)
	check(finished, "exit completion")
	Input.action_press(&"lab_retry")
	await frames(2)
	Input.action_release(&"lab_retry")
	await frames(6)
	check(not finished and collected.is_empty() and falls == 0 and respawn == START, "restart")
	finish_test("TRAVERSAL_LAB_TEST_OK")

func drive_to(target: Vector2, jumping: bool = false) -> void:
	if jumping:
		Input.action_press(&"lab_jump")
	for tick in 150:
		var offset := target - Vector2(player.position.x, player.position.z)
		var direction := (offset * 2.5).limit_length()
		for spec in [[&"lab_right", direction.x], [&"lab_left", -direction.x],
				[&"lab_back", direction.y], [&"lab_forward", -direction.y]]:
			if spec[1] > 0.05:
				Input.action_press(spec[0], spec[1])
			else:
				Input.action_release(spec[0])
		await frames(1)
		if tick == 1:
			Input.action_release(&"lab_jump")
		if finished or (offset.length() < 0.15 and player.is_on_floor()):
			break
	for action in [&"lab_left", &"lab_right", &"lab_forward", &"lab_back", &"lab_jump"]:
		Input.action_release(action)
	await frames(10)
	var reached_gate := finished and Vector2(gate.position.x, gate.position.z).distance_to(target) < 0.4
	check(reached_gate or Vector2(player.position.x, player.position.z).distance_to(target) < 0.4, "route waypoint " + str(target))

func run_route_test() -> void:
	await frames(24)
	await drive_to(Vector2(1.1, -1))
	await drive_to(Vector2(0, -2.65))
	await drive_to(Vector2(0, -6.5), true)
	await drive_to(Vector2(0, -8))
	await drive_to(Vector2(0.9, -10.1))
	await drive_to(Vector2(2, -13), true)
	await drive_to(Vector2(2, -14))
	await drive_to(Vector2(0.6, -15.6))
	await drive_to(Vector2(-1, -18.4), true)
	await drive_to(Vector2(-2, -20))
	await drive_to(Vector2(-1, -22.1))
	await drive_to(Vector2(-1, -24.4), true)
	await drive_to(Vector2(-1, -26))
	check(finished and falls == 0, "complete course using movement and jump only")
	finish_test("TRAVERSAL_LAB_ROUTE_OK")
