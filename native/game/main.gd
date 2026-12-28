extends Node3D
## Diagnostic preview; not recovered gameplay.
const LevelLoader = preload("res://level_loader.gd")
var session: RefCounted
var status: Label
var preview_status := "No level requested"
var camera: Camera3D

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
	for arg in args:
		if arg.begins_with("--level-dir="):
			var directory := arg.trim_prefix("--level-dir=")
			var loader := LevelLoader.new()
			add_child(loader)
			if not directory.is_empty() and loader.load_level(directory, args.has("--terrain-collision")):
				preview_status = "Diagnostic object preview loaded (transforms unverified)"
			else:
				preview_status = "Level load failed"
				push_error(preview_status)
				loader.queue_free()
			break
	if ClassDB.class_exists("BtjSession"):
		session = ClassDB.instantiate("BtjSession") as RefCounted
	set_physics_process(session != null)

func _physics_process(_delta: float) -> void:
	if session != null:
		session.call("step")

func _process(delta: float) -> void:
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
