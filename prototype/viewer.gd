extends Node3D

var camera: Camera3D
var yaw := 0.0
var pitch := 0.3
var distance := 4.0
var status: Label
var target := Vector3.ZERO
var scene_mode := false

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
	if FileAccess.file_exists("res://assets/scene.json"):
		var assembler = preload("res://scene_assembler.gd").new()
		add_child(assembler)
		var result: Dictionary = assembler.assemble()
		if result.has("error"):
			status.text = str(result["error"])
		else:
			scene_mode = true
			distance = 180.0
			camera.far = 4000.0
			status.text = "Experimental scene: %s placed, %s missing | WASD pan | drag orbit | wheel zoom" % [result["placed"], result["missing"]]
		update_camera()
		return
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
	camera.position = target + Vector3(cos(pitch)*sin(yaw), sin(pitch), cos(pitch)*cos(yaw))*distance
	camera.look_at(target)

func _unhandled_input(event: InputEvent) -> void:
	if event is InputEventMouseMotion and Input.is_mouse_button_pressed(MOUSE_BUTTON_LEFT):
		yaw -= event.relative.x * 0.008
		pitch = clampf(pitch + event.relative.y * 0.008, -1.5, 1.5)
	elif event is InputEventMouseButton and event.pressed:
		if event.button_index == MOUSE_BUTTON_WHEEL_UP:
			distance = maxf(0.3, distance * 0.9)
		elif event.button_index == MOUSE_BUTTON_WHEEL_DOWN:
			distance = minf(2000.0 if scene_mode else 30.0, distance * 1.1)
	update_camera()

func _process(delta: float) -> void:
	if not scene_mode:
		return
	var movement := Vector3.ZERO
	var forward := Vector3(-sin(yaw), 0, -cos(yaw))
	var right := Vector3(cos(yaw), 0, -sin(yaw))
	if Input.is_physical_key_pressed(KEY_W):
		movement += forward
	if Input.is_physical_key_pressed(KEY_S):
		movement -= forward
	if Input.is_physical_key_pressed(KEY_D):
		movement += right
	if Input.is_physical_key_pressed(KEY_A):
		movement -= right
	if movement.length_squared() > 0.0:
		target += movement.normalized() * distance * delta
		update_camera()
