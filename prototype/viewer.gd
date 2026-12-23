extends Node3D

var camera: Camera3D
var yaw := 0.0
var pitch := 0.3
var distance := 4.0
var status: Label

func _ready() -> void:
	camera = Camera3D.new()
	add_child(camera)
	camera.current = true
	var light := DirectionalLight3D.new()
	add_child(light)
	light.rotation_degrees = Vector3(-45, -35, 0)
	var layer := CanvasLayer.new()
	add_child(layer)
	status = Label.new()
	layer.add_child(status)
	status.position = Vector2(16, 16)
	var path := "res://assets/mesh.obj"
	if not ResourceLoader.exists(path):
		status.text = "Import assets/mesh.obj with its MTL and textures."
	else:
		var mesh := load(path) as Mesh
		if mesh != null:
			var instance := MeshInstance3D.new()
			instance.mesh = mesh
			add_child(instance)
			var bounds := mesh.get_aabb()
			var extent := maxf(bounds.size.x, maxf(bounds.size.y, bounds.size.z))
			var factor := 2.0 / maxf(extent, 0.001)
			instance.scale = Vector3.ONE * factor
			instance.position = -bounds.get_center() * factor
			status.text = "Diagnostic mesh | drag left mouse to orbit | wheel to zoom"
		else:
			status.text = "Mesh import failed."
	update_camera()

func update_camera() -> void:
	camera.position = Vector3(cos(pitch)*sin(yaw), sin(pitch), cos(pitch)*cos(yaw))*distance
	camera.look_at(Vector3.ZERO)

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseMotion and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT):
		yaw -= event.relative.x * 0.008
		pitch = clampf(pitch + event.relative.y * 0.008, -1.5, 1.5)
	elif event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP:
			distance = maxf(0.3, distance * 0.9)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			distance = minf(30.0, distance * 1.1)
	update_camera()
