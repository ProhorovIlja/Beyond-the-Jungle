extends "res://lab.gd"
## Third original course: explicit interaction, solid interlock, moving hazard.

const LEVER_POINT := Vector3(-2.6, 1, -5)
const DOOR_POINT := Vector3(0, 2, -11.5)
const PATROL_Z := -16.2
const PATROL_PERIOD := 4.0
var lever: Area3D
var door: StaticBody3D
var door_shape: CollisionShape3D
var patrol: Area3D
var patrol_time := 0.0
var near_lever := false
var unlocked := false

func _ready() -> void:
	super._ready()
	if "--switchyard-test" in OS.get_cmdline_user_args():
		run_switchyard_test()
	elif "--switchyard-route-test" in OS.get_cmdline_user_args():
		run_switchyard_route_test()

func create_layout() -> void:
	course_start = Vector3(0, 1.1, 0)
	checkpoint_point = Vector3(0, 1.1, -8)
	platform(Vector3(0, -0.5, -12), Vector3(8, 1, 32))
	# Short side walls prevent the tall interlock from being bypassed over an edge.
	platform(Vector3(-4.15, 1.75, -11.5), Vector3(0.5, 3.5, 5))
	platform(Vector3(4.15, 1.75, -11.5), Vector3(0.5, 3.5, 5))
	door = StaticBody3D.new()
	door.position = DOOR_POINT
	add_child(door)
	door_shape = shape(door, Vector3(8, 4, 0.6))
	visual(door, Vector3(8, 4, 0.6), Color("#8d745f"))

func create_objectives() -> void:
	marker = trigger(checkpoint_point, Vector3(2.4, 1.5, 0.4), Color("#6fe9b6"), on_checkpoint)
	add_tokens([Vector3(1, 1, -1), Vector3(-2, 1, -9), Vector3(-2.5, 1, -22)])
	lever = trigger(LEVER_POINT, Vector3(1.0, 1.5, 1.0), Color("#ffd978"), lever_entered)
	lever.body_exited.connect(lever_exited)
	patrol = trigger(patrol_position(0), Vector3(1.3, 0.95, 1.1), Color("#d95551"), on_hazard)
	gate = trigger(Vector3(0, 1, -25), Vector3(2, 2, 0.4), Color("#8297ed"), on_gate)

func lever_entered(body: Node3D) -> void:
	if body == player:
		near_lever = true
		update_hud()

func lever_exited(body: Node3D) -> void:
	if body == player:
		near_lever = false
		update_hud()

func interact() -> void:
	if unlocked or finished or pending_hazard or not near_lever:
		return
	# Signal state plus proximity avoid activating from stale overlap after a warp.
	if player.position.distance_to(LEVER_POINT) > 1.5:
		return
	unlocked = true
	door_shape.set_deferred("disabled", true)
	door.hide()
	lever.hide()
	update_hud()
	if gate.overlaps_body(player):
		on_gate(player)

func on_gate(body: Node3D) -> void:
	if unlocked:
		super.on_gate(body)

func patrol_position(t: float) -> Vector3:
	var x := lerpf(-2.7, 2.7, 1.0 - absf(2.0 * fposmod(t, PATROL_PERIOD) / PATROL_PERIOD - 1.0))
	return Vector3(x, 0.475, PATROL_Z)

func update_hud() -> void:
	super.update_hud()
	if not finished:
		status.text += "\n" + ("Interlock open — avoid the red patrol" if unlocked else ((AppState.interact_label() + " / X: activate switch") if near_lever else "Find the yellow switch to open the interlock"))

func _physics_process(delta: float) -> void:
	if not finished:
		patrol_time = fposmod(patrol_time + delta, PATROL_PERIOD)
		patrol.position = patrol_position(patrol_time)
		if Input.is_action_just_pressed(&"lab_interact"):
			interact()
	super._physics_process(delta)

func snapshot_switch() -> bool:
	return unlocked

func restore_switch(opened: bool) -> void:
	unlocked = opened
	near_lever = false
	door_shape.set_deferred("disabled", opened)
	door.visible = not opened
	lever.visible = not opened

func retry() -> void:
	near_lever = false
	super.retry()

func restart() -> void:
	near_lever = false
	unlocked = false
	patrol_time = 0.0
	patrol.position = patrol_position(0)
	door.show()
	door_shape.set_deferred("disabled", false)
	lever.show()
	super.restart()

func next_course() -> void:
	get_tree().change_scene_to_file("res://lab.tscn")

func press_interact() -> void:
	Input.action_press(&"lab_interact")
	await frames(2)
	Input.action_release(&"lab_interact")
	await frames(4)

func run_switchyard_test() -> void:
	await frames(24)
	await press_interact()
	check(not unlocked and not door_shape.disabled, "cannot activate distant switch")
	await drive_to(Vector2(1, -1))
	await drive_to(Vector2(0, -8))
	# Push into the solid door from the front using real movement input.
	Input.action_press(&"lab_forward")
	await frames(80)
	Input.action_release(&"lab_forward")
	await frames(6)
	check(player.position.z > -11.1 and player.position.z < -10.5, "closed interlock blocks movement")
	check(respawn == checkpoint_point, "checkpoint before interlock")
	await drive_to(Vector2(-2.6, -5))
	check(near_lever, "lever proximity")
	await press_interact()
	check(unlocked and door_shape.disabled and not door.visible, "switch opens interlock")
	await press_interact()
	check(unlocked and door_shape.disabled, "repeat interaction idempotent")
	await drive_to(Vector2(-2, -9))
	await drive_to(Vector2(0, -13.6))
	check(collected.size() == 2 and falls == 0, "walk through opened interlock")
	# Deliberate hazard contact while both patrol and player advance.
	player.warp(patrol.position + Vector3(0, 0.45, 0))
	await frames(12)
	check(falls == 1 and hazard_hits == 1 and player.position.distance_to(checkpoint_point) < 1.0, "patrol hazard respawn")
	check(unlocked and collected.size() == 2, "checkpoint preserves switch and pickups")
	# Complete the course through normal movement, jumping over the patrol lane.
	await drive_to(Vector2(-2.4, -13.9))
	await drive_to(Vector2(-2.4, -18.2), true)
	await drive_to(Vector2(-2.5, -22))
	await drive_to(Vector2(0, -25))
	check(finished and falls == 1, "switchyard completion")
	Input.action_press(&"lab_retry")
	await frames(2)
	Input.action_release(&"lab_retry")
	await frames(8)
	check(not unlocked and not door_shape.disabled and door.visible and lever.visible and not near_lever, "restart resets puzzle")
	check(not finished and collected.is_empty() and falls == 0 and hazard_hits == 0, "restart resets run")
	finish_test("TRAVERSAL_SWITCHYARD_TEST_OK")

func run_switchyard_route_test() -> void:
	await frames(24)
	await drive_to(Vector2(1, -1))
	await drive_to(Vector2(-2.6, -5))
	await press_interact()
	await drive_to(Vector2(0, -8))
	await drive_to(Vector2(-2, -9))
	await drive_to(Vector2(-2.4, -13.9))
	await drive_to(Vector2(-2.4, -18.2), true)
	await drive_to(Vector2(-2.5, -22))
	await drive_to(Vector2(0, -25))
	check(finished and falls == 0 and hazard_hits == 0 and unlocked, "input-only switchyard traversal")
	finish_test("TRAVERSAL_SWITCHYARD_ROUTE_OK")
