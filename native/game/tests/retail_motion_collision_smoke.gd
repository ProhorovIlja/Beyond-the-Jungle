extends SceneTree

const MotionBody = preload("res://retail_motion_body.gd")

class MotionFixture:
	extends RefCounted
	func animation_horizontal_motion(_heading: int, _scale: int, _relative: bool) -> PackedInt32Array:
		return PackedInt32Array([256, 0])

func _initialize():
	call_deferred("_run")

func _run():
	var body = MotionBody.new()
	var shape = CollisionShape3D.new()
	var sphere = SphereShape3D.new()
	sphere.radius = 0.25
	shape.shape = sphere
	body.add_child(shape)
	root.add_child(body)
	var wall = StaticBody3D.new()
	var wall_shape = CollisionShape3D.new()
	var box = BoxShape3D.new()
	box.size = Vector3(0.5, 4.0, 4.0)
	wall_shape.shape = box
	wall.add_child(wall_shape)
	wall.position = Vector3(2.0, 0.0, 0.0)
	root.add_child(wall)
	await physics_frame
	await physics_frame
	var fixture = MotionFixture.new()
	var x_axis = Vector3.RIGHT / 256.0
	var z_axis = Vector3.BACK / 256.0
	var rejected = body.apply_horizontal_frame(fixture, 0, 4096, false, x_axis, x_axis)
	if rejected.ok or body.position != Vector3.ZERO:
		quit(1)
		return
	var first = body.apply_horizontal_frame(fixture, 0, 4096, false, x_axis, z_axis)
	if not first.ok or first.blocked or not first.applied.is_equal_approx(Vector3.RIGHT):
		quit(2)
		return
	var second = body.apply_horizontal_frame(fixture, 0, 4096, false, x_axis, z_axis)
	if not second.ok or not second.blocked or second.applied.x <= 0.0 or second.applied.x >= 1.0:
		quit(3)
		return
	print("BTJ_ROOT_COLLISION_OK")
	quit()
