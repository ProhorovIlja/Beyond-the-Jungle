extends SceneTree
const Campaign = preload("res://campaign_session.gd")
const Store = preload("res://campaign_save_store.gd")
var checks := 0
var failures := 0

func check(condition: bool, description: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		push_error(description)

func overwrite(path: String, content: String) -> void:
	var file := FileAccess.open(path, FileAccess.WRITE)
	if file == null:
		check(false, "Could not write fixture")
		return
	file.store_string(content)
	file.close()

func _initialize() -> void:
	var directory := "user://campaign_store_test_%d_%d" % [OS.get_process_id(), Time.get_ticks_usec()]
	if DirAccess.make_dir_absolute(directory) != OK:
		push_error("Could not create fixture directory")
		quit(1)
		return
	var stages: Array[String] = ["fixture_harbor", "fixture_tower", "fixture_peak"]
	var run := Campaign.new()
	check(run.configure("synthetic-v1", stages), "Configure source session")
	var store := Store.new()
	check(not store.configure(directory, "../outside", "synthetic-v1", stages), "Reject traversal profile")
	check(store.configure(directory, "slot_a", "synthetic-v1", stages), "Configure store")
	check(store.load_latest()["status"] == "missing", "Fresh profile is missing")
	check(store.restore_latest() == null, "Missing save cannot restore")
	check(run.record_checkpoint("gate"), "Record checkpoint")
	check(store.save(run.snapshot()), "Write generation one")
	check(store.load_latest().get("generation") == 1, "Read first generation")
	var pending := run.begin_completion(stages[0])
	check(store.save(run.snapshot()), "Save committed state during transition")
	var restored = store.restore_latest()
	check(restored != null and restored.current_stage() == stages[0] and restored.checkpoint() == "gate", "Pending stage not persisted")
	check(run.finish_completion(pending, true), "Advance stage")
	check(run.record_checkpoint("stairs"), "Second checkpoint")
	check(store.save(run.snapshot()), "Write third generation")
	check(store.load_latest().get("generation") == 3, "Select newest generation")
	var reopen := Store.new()
	check(reopen.configure(directory, "slot_a", "synthetic-v1", stages), "Reopen store")
	restored = reopen.restore_latest()
	check(restored != null and restored.current_stage() == stages[1] and restored.checkpoint() == "stairs", "Restore from new store")
	var wrong := run.snapshot()
	wrong["campaign"] = "foreign"
	check(not store.save(wrong), "Reject foreign snapshot")
	check(store.load_latest().get("generation") == 3, "Invalid write leaves save intact")
	overwrite(directory.path_join("slot_a.0.json"), "{truncated")
	check(store.load_latest().get("generation") == 2, "Fallback to older generation after corruption")
	restored = store.restore_latest()
	check(restored != null and restored.current_stage() == stages[0], "Recovered earlier checkpoint")
	check(store.save(run.snapshot()), "Repair invalid slot with next valid generation")
	check(store.load_latest().get("generation") == 3, "Generation resumes after recovery")
	var second := run.begin_completion(stages[1])
	check(run.finish_completion(second, true), "Advance to final stage")
	var ending := run.begin_completion(stages[2])
	check(run.finish_completion(ending, true), "Complete campaign")
	check(store.save(run.snapshot()), "Persist ending")
	restored = store.restore_latest()
	check(restored != null and restored.is_completed(), "Restore completed campaign")
	var slot0 := directory.path_join("slot_a.0.json")
	var slot1 := directory.path_join("slot_a.1.json")
	var latest_content := FileAccess.get_file_as_string(slot1)
	var envelope: Dictionary = JSON.parse_string(latest_content)
	envelope["sha256"] = "0".repeat(64)
	overwrite(slot1, JSON.stringify(envelope))
	check(store.load_latest().get("generation") == 3, "Detect checksum mismatch")
	overwrite(slot1, "x".repeat(Store.MAX_BYTES + 1))
	check(store.load_latest().get("generation") == 3, "Reject oversized slot")
	overwrite(slot1, latest_content)
	check(store.load_latest().get("generation") == 4, "Restored valid slot becomes latest")
	overwrite(slot0, FileAccess.get_file_as_string(slot1))
	check(store.load_latest()["status"] == "conflict", "Reject duplicate generation")
	check(not store.save(run.snapshot()), "Preserve conflicting copies")
	overwrite(slot0, "bad")
	overwrite(slot1, "bad")
	check(store.load_latest()["status"] == "corrupt", "Report both slots corrupt")
	check(not store.save(run.snapshot()), "Do not overwrite corrupt profile automatically")
	var other := Store.new()
	check(other.configure(directory, "slot_b", "synthetic-v1", stages), "Second profile")
	check(other.load_latest()["status"] == "missing", "Profile isolation")
	check(other.save(run.snapshot()), "Independent profile save")
	check(store.load_latest()["status"] == "corrupt", "Other profile leaves original unchanged")
	for path in [slot0, slot1, directory.path_join("slot_b.0.json")]:
		if FileAccess.file_exists(path):
			DirAccess.remove_absolute(path)
	DirAccess.remove_absolute(directory)
	print("CAMPAIGN_SAVE_CHECKS=%d FAILURES=%d" % [checks, failures])
	quit(0 if failures == 0 else 1)
