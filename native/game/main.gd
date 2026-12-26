extends Node3D
## Development harness, not recovered gameplay.
var session: RefCounted
var status: Label

func _ready() -> void:
	var layer := CanvasLayer.new()
	add_child(layer)
	status = Label.new()
	layer.add_child(status)
	status.position = Vector2(16, 16)
	if not ClassDB.class_exists("BtjSession"):
		status.text = "Native extension missing; simulation disabled."
		set_physics_process(false)
		return
	session = ClassDB.instantiate("BtjSession") as RefCounted
	if session == null:
		status.text = "Native session creation failed."
		set_physics_process(false)
		return
	status.text = "Native session ready"

func _physics_process(_delta: float) -> void:
	session.call("step")

func _process(_delta: float) -> void:
	if session != null:
		status.text = "Native simulation tick: %d" % int(session.call("tick"))

func _unhandled_key_input(event: InputEvent) -> void:
	if session != null and event is InputEventKey and event.pressed and not event.echo and event.physical_keycode == KEY_F8:
		session.call("set_remastered", not bool(session.call("is_remastered")))
