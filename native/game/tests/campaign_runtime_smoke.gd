extends SceneTree
const Runtime = preload("res://campaign_runtime.gd")

class FixtureStage extends Node:
	var id := ""
	var restored_checkpoint := ""
	var reject_restore := false
	func has_checkpoint(checkpoint: String) -> bool:
		return not id.is_empty() and checkpoint == "gate"
	func restore_checkpoint(checkpoint: String) -> bool:
		if reject_restore or not has_checkpoint(checkpoint):
			return false
		restored_checkpoint = checkpoint
		return true

var checks := 0
var failures := 0
var blocked := "none"
var block_restore := false
var factory_runtime: Node
var reentrant_rejected := false
var stages: Array[String] = ["fixture_cove", "fixture_tower", "fixture_peak"]

func check(condition: bool, description: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		push_error(description)

func factory(stage_id: String):
	if factory_runtime != null and factory_runtime.active_scene() != null:
		reentrant_rejected = not factory_runtime.complete_stage(factory_runtime.active_scene())
	if stage_id == blocked:
		return null
	var node := FixtureStage.new()
	node.id = stage_id
	node.reject_restore = block_restore
	return node

func runtime(directory: String):
	var runner := Runtime.new()
	root.add_child(runner)
	check(runner.configure("original-fixture-v1", stages, factory, directory, "profile"), "Configure runtime")
	return runner

func _initialize() -> void:
	call_deferred("_run")

func _run() -> void:
	var directory := "user://campaign_runtime_test_%d_%d" % [OS.get_process_id(), Time.get_ticks_usec()]
	if DirAccess.make_dir_absolute(directory) != OK:
		quit(1)
		return
	var first = runtime(directory)
	factory_runtime = first
	check(first.start_new(), "Start and attach initial scene")
	check(first.last_save_ok(), "Save initial scene")
	var original: Node = first.active_scene()
	check(original.id == stages[0] and original.get_parent() == first, "First scene attached")
	check(not first.start_new(), "Reject duplicate new run")
	check(not first.checkpoint_reached(original, "nonexistent"), "Reject unknown checkpoint")
	check(first.checkpoint_reached(original, "gate"), "Record checkpoint and autosave")
	check(first.last_save_ok(), "Checkpoint saved")
	var before: Dictionary = first.snapshot()
	blocked = stages[1]
	check(not first.complete_stage(original), "Next stage load fails")
	check(first.active_scene() == original and first.snapshot() == before and original.get_parent() == first, "Failed load preserves scene and checkpoint")
	check(reentrant_rejected, "Factory reentrant advancement blocked")
	blocked = "none"
	check(first.complete_stage(original), "Retry stage clear")
	var next: Node = first.active_scene()
	check(next.id == stages[1] and original.get_parent() == null, "Swap scene after successful load")
	check(not first.complete_stage(original), "Ignore stale scene callback")
	check(first.snapshot()["checkpoint"].is_empty() and first.last_save_ok(), "Clear checkpoint and save new stage")
	check(first.checkpoint_reached(next, "gate"), "Save second-stage checkpoint")
	var second = runtime(directory)
	factory_runtime = second
	check(not second.start_new(), "Existing save protected")
	block_restore = true
	check(not second.resume() and second.active_scene() == null, "Reject failed checkpoint restoration")
	block_restore = false
	check(second.resume(), "Resume valid saved scene")
	var resumed: Node = second.active_scene()
	check(resumed.id == stages[1] and resumed.restored_checkpoint == "gate", "Checkpoint restored before attachment")
	block_restore = true
	check(not second.resume() and second.active_scene() == resumed, "Failed reload preserves active scene")
	block_restore = false
	check(second.complete_stage(resumed), "Advance to final stage")
	var final_stage: Node = second.active_scene()
	blocked = ""
	check(not second.complete_stage(final_stage), "Ending load failure")
	check(not second.snapshot()["completed"] and second.active_scene() == final_stage, "Failed ending stays incomplete")
	blocked = "none"
	check(second.complete_stage(final_stage), "Complete campaign")
	check(second.snapshot()["completed"] and second.active_scene().id == "" and second.last_save_ok(), "Ending attached and saved")
	check(not second.complete_stage(second.active_scene()), "Reject duplicate ending")
	var third = runtime(directory)
	factory_runtime = third
	check(third.resume() and third.snapshot()["completed"] and third.active_scene().id == "", "Resume completed campaign")
	# Simulate inaccessible storage by deleting fixture saves and directory.
	for name in ["profile.0.json", "profile.1.json"]:
		DirAccess.remove_absolute(directory.path_join(name))
	DirAccess.remove_absolute(directory)
	check(not third.retry_save() and not third.last_save_ok(), "Expose failed save and preserve runtime")
	check(third.snapshot()["completed"], "Disk failure leaves campaign state intact")
	check(DirAccess.make_dir_absolute(directory) == OK, "Restore storage directory")
	check(third.retry_save() and third.last_save_ok(), "Explicit retry after storage recovery")
	factory_runtime = null
	for runner in [first, second, third]:
		runner.queue_free()
	await process_frame
	for name in ["profile.0.json", "profile.1.json"]:
		if FileAccess.file_exists(directory.path_join(name)):
			DirAccess.remove_absolute(directory.path_join(name))
	DirAccess.remove_absolute(directory)
	print("CAMPAIGN_RUNTIME_CHECKS=%d FAILURES=%d" % [checks, failures])
	quit(0 if failures == 0 else 1)
