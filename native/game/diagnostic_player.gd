extends "res://retail_motion_body.gd"
## Diagnostic controller only; not original Pitfall movement.
@export var walk_speed: float = 6.0
@export var jump_speed: float = 5.0
@export var gravity: float = 18.0

func _ready() -> void:
	var collider := CollisionShape3D.new()
	var capsule := CapsuleShape3D.new()
	capsule.radius = 0.35
	capsule.height = 1.8
	collider.shape = capsule
	add_child(collider)

# Temporary diagnostic mapping, not recovered original controller bits.
const LEFT := 1
const RIGHT := 2
const FORWARD := 4
const BACK := 8
const JUMP := 16

static func sample_keyboard() -> int:
	var held := 0
	if Input.is_physical_key_pressed(KEY_A): held |= LEFT
	if Input.is_physical_key_pressed(KEY_D): held |= RIGHT
	if Input.is_physical_key_pressed(KEY_W): held |= FORWARD
	if Input.is_physical_key_pressed(KEY_S): held |= BACK
	if Input.is_physical_key_pressed(KEY_SPACE): held |= JUMP
	return held

func advance(delta: float, held: int, pressed: int, root_motion: bool = false) -> void:
	var direction := Vector3(
		float(bool(held & RIGHT)) - float(bool(held & LEFT)),
		0.0,
		float(bool(held & BACK)) - float(bool(held & FORWARD))
	).normalized()
	velocity.x = 0.0 if root_motion else direction.x * walk_speed
	velocity.z = 0.0 if root_motion else direction.z * walk_speed
	if not is_on_floor():
		velocity.y -= gravity * delta
	elif pressed & JUMP:
		velocity.y = jump_speed
	move_and_slide()
