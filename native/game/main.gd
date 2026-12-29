extends Node3D
## Diagnostic preview; not recovered gameplay.
const LevelLoader = preload("res://level_loader.gd")
const Player = preload("res://diagnostic_player.gd")
var player: CharacterBody3D
var session: RefCounted
var status: Label
var preview_status := "No level requested"
var camera: Camera3D
var previous_held := 0
var harry_visual: Node3D
var animation_session: RefCounted
var animation_phase := 0.0
var root_motion_preview := false

func _ready() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	status = Label.new()
	layer.add_child(status)
	status.position = Vector2(16, 16)
	camera = Camera3D.new()
	add_child(camera)
	camera.position = Vector3(0, 100, 150)
	camera.look_at(Vector3.ZERO)
	camera.current = true
	camera.far = 4096.0
	var light := DirectionalLight3D.new()
	add_child(light)
	light.rotation_degrees = Vector3(-55, -30, 0)
	var args := OS.get_cmdline_user_args()
	root_motion_preview = args.has("--root-motion-preview")
	for arg in args:
		if arg.begins_with("--level-dir="):
			var directory := arg.trim_prefix("--level-dir=")
			var loader := LevelLoader.new()
			add_child(loader)
			if not directory.is_empty() and loader.load_level(directory, (args.has("--terrain-collision") or args.has("--player-preview"))):
				preview_status = "Diagnostic object preview loaded (transforms unverified)"
				if args.has("--player-preview"):
					spawn_player.call_deferred()
			else:
				preview_status = "Level load failed"
				push_error(preview_status)
				loader.queue_free()
			break
	if ClassDB.class_exists("BtjSession"):
		session = ClassDB.instantiate("BtjSession") as RefCounted
	set_physics_process(true)

func _physics_process(delta: float) -> void:
	var held := 0
	if is_instance_valid(player):
		held = Player.sample_keyboard()
	var pressed := held & ~previous_held
	previous_held = held
	if session != null:
		if not session.call("step_with_input", held):
			return
		pressed = int(session.call("input_pressed"))
		held = int(session.call("input_held"))
	if is_instance_valid(player):
		var use_root := root_motion_preview and is_instance_valid(harry_visual)
		player.advance(delta, held, pressed, use_root)
		if is_instance_valid(harry_visual):
			animation_phase += delta * 15.0 # Diagnostic cadence, not original timing.
			while animation_phase >= 1.0:
				animation_phase -= 1.0
				if use_root:
					var result: Dictionary = player.advance_retail_frame(animation_session, 0, 4096, false, Vector3.RIGHT / 256.0, Vector3.BACK / 256.0)
					if not result.ok:
						root_motion_preview = false
						push_warning("Root motion preview unavailable")
						break
				else:
					animation_session.call("advance_animation", 1)
			harry_visual.apply_pose(animation_session.call("animation_rotations"))

func _process(delta: float) -> void:
	if is_instance_valid(player):
		camera.global_position = player.global_position + Vector3(0, 5, 9)
		camera.look_at(player.global_position + Vector3.UP)
		status.text = preview_status + ("\nExperimental root motion / Space: jump" if root_motion_preview and is_instance_valid(harry_visual) else "\nWASD: walk / Space: jump (diagnostic)")
		return
	var motion := Vector3.ZERO
	if Input.is_physical_key_pressed(KEY_W):
		motion -= camera.global_basis.z
	if Input.is_physical_key_pressed(KEY_S):
		motion += camera.global_basis.z
	if Input.is_physical_key_pressed(KEY_A):
		motion -= camera.global_basis.x
	if Input.is_physical_key_pressed(KEY_D):
		motion += camera.global_basis.x
	if Input.is_physical_key_pressed(KEY_Q):
		motion -= Vector3.UP
	if Input.is_physical_key_pressed(KEY_E):
		motion += Vector3.UP
	camera.global_position += motion.normalized() * 60.0 * delta
	var simulation := "Native extension unavailable; simulation disabled"
	if session != null:
		simulation = "Native simulation tick: %d" % int(session.call("tick"))
	status.text = preview_status + "\n" + simulation + "\nWASD / Q E: move camera"

func _unhandled_key_input(event: InputEvent) -> void:
	if session != null and event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_F8:
		session.call("set_remastered", not bool(session.call("is_remastered")))

func spawn_player() -> void:
	await get_tree().physics_frame
	await get_tree().physics_frame
	var hit := preload("res://spawn_selector.gd").find_ground(get_world_3d().direct_space_state)
	if hit.is_empty():
		preview_status = "Player preview unavailable: no suitable diagnostic spawn"
		return
	player = Player.new()
	player.position = to_local(hit.position + Vector3.UP * 1.1)
	add_child(player)
	if attach_harry():
		return
	var visual := MeshInstance3D.new()
	var capsule := CapsuleMesh.new()
	capsule.radius = 0.35
	capsule.height = 1.8
	visual.mesh = capsule
	player.add_child(visual)

# Optional private assets; failure leaves the diagnostic capsule available.
func attach_harry() -> bool:
	var directory := ""
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--harry-dir="):
			directory = arg.trim_prefix("--harry-dir=")
	if directory.is_empty() or not ClassDB.class_exists("BtjSession"):
		return false
	var candidate = ClassDB.instantiate("BtjSession")
	if not candidate.load_animation_archive(FileAccess.get_file_as_bytes(directory.path_join("ANIMATIO.ANM"))) or not candidate.select_animation(0):
		push_warning("Harry animation unavailable; using capsule")
		return false
	var rig = preload("res://harry_rig.gd").new()
	if not rig.load_parts(directory.path_join("attachments.json"), directory) or not rig.apply_pose(candidate.animation_rotations()):
		rig.free()
		push_warning("Harry rig unavailable; using capsule")
		return false
	rig.scale = Vector3.ONE / 256.0
	rig.rotation.z = PI
	player.add_child(rig)
	harry_visual = rig
	animation_session = candidate
	preview_status += " / experimental Harry visual"
	return true
