extends "res://lab.gd"
## Original second course: a moving crossing, hazards and checkpoint recovery.

const NEAR := Vector3(0, -0.5, -4.8)
const FAR := Vector3(0, -0.5, -11.2)
const HALF_CYCLE := 3.0
const DWELL := 1.25
var shuttle: AnimatableBody3D
var phase := 0.0
var hazard: Area3D

func _ready() -> void:
	super._ready()
	if "--mechanics-test" in OS.get_cmdline_user_args():
		run_mechanics_test()

func create_layout() -> void:
	course_start = Vector3(0, 1.1, 0)
	checkpoint_point = Vector3(0, 1.1, -15)
	platform(Vector3(0, -0.5, 0), Vector3(6, 1, 6))
	platform(Vector3(0, -0.5, -15), Vector3(6, 1, 5))
	platform(Vector3(0, -0.5, -23), Vector3(6, 1, 8))
	shuttle = AnimatableBody3D.new()
	shuttle.position = NEAR
	shuttle.sync_to_physics = false
	add_child(shuttle)
	shape(shuttle, Vector3(3.2, 1, 3.2))
	visual(shuttle, Vector3(3.2, 1, 3.2), Color("#d39e67"))

func create_objectives() -> void:
	marker = trigger(checkpoint_point, Vector3(2.5, 1.5, 0.4), Color("#6fe9b6"), on_checkpoint)
	add_tokens([Vector3(1, 1, -1), Vector3(2, 1, -16), Vector3(-2, 1, -24)])
	hazard = trigger(Vector3(0.8, 0.45, -23), Vector3(2.8, 0.9, 3), Color("#cc514e"), on_hazard)
	gate = trigger(Vector3(0, 1, -26), Vector3(2, 2, 0.4), Color("#8297ed"), on_gate)

func shuttle_position(t: float) -> Vector3:
	var cycle := 2.0 * (DWELL + HALF_CYCLE)
	t = fposmod(t, cycle)
	if t < DWELL:
		return NEAR
	t -= DWELL
	if t < HALF_CYCLE:
		return NEAR.lerp(FAR, t / HALF_CYCLE)
	t -= HALF_CYCLE
	if t < DWELL:
		return FAR
	return FAR.lerp(NEAR, (t - DWELL) / HALF_CYCLE)

func _physics_process(delta: float) -> void:
	phase = fposmod(phase + delta, 2.0 * (DWELL + HALF_CYCLE))
	shuttle.position = shuttle_position(phase)
	super._physics_process(delta)

func restart() -> void:
	phase = 0.0
	shuttle.position = NEAR
	super.restart()

func next_course() -> void:
	get_tree().change_scene_to_file("res://switchyard.tscn")

func run_mechanics_test() -> void:
	await frames(24)
	check(shuttle_position(0).is_equal_approx(NEAR), "near dwell")
	check(shuttle_position(DWELL + HALF_CYCLE).is_equal_approx(FAR), "far dwell")
	check(shuttle_position(2 * (DWELL + HALF_CYCLE)).is_equal_approx(NEAR), "cycle wrap")
	# Input-only boarding, riding and disembarkation.
	await drive_to(Vector2(1, -1))
	await drive_to(Vector2(0, -2.6))
	# Wait until the shuttle returns and begins its near dwell.
	for i in 650:
		if phase < 0.15:
			break
		await frames(1)
	check(phase < 0.15, "shuttle returned")
	await drive_to(Vector2(0, -4.65), true)
	check(player.is_on_floor() and player.get_platform_velocity().length() < 3.0, "boarded shuttle")
	var before := player.position.z
	await frames(100)
	check(player.position.z < before - 1.0 and player.is_on_floor(), "platform carries player")
	for i in 250:
		if phase >= DWELL + HALF_CYCLE and phase < DWELL + HALF_CYCLE + 0.2:
			break
		await frames(1)
	check(phase >= DWELL + HALF_CYCLE and phase < DWELL + HALF_CYCLE + 0.2, "far stop")
	await drive_to(Vector2(0, -14.2), true)
	await drive_to(Vector2(0, -15))
	check(respawn == checkpoint_point and falls == 0, "reached checkpoint by riding")
	await drive_to(Vector2(2, -16))
	check(collected.size() == 2, "landing token")
	# Hazard and checkpoint integration are exercised separately from the crossing.
	player.warp(hazard.position + Vector3(0, 0.65, 0))
	await frames(12)
	check(falls == 1 and hazard_hits == 1 and player.position.distance_to(checkpoint_point) < 1.0, "hazard recovery")
	check(collected.size() == 2, "retained pickups")
	await drive_to(Vector2(-2, -17.1))
	await drive_to(Vector2(-2, -20.2), true)
	await drive_to(Vector2(-2, -24))
	await drive_to(Vector2(0, -26))
	check(finished and falls == 1, "second course exit")
	finish_test("TRAVERSAL_MECHANICS_TEST_OK")
