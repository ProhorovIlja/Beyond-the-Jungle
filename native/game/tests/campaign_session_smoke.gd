extends SceneTree
const Campaign = preload("res://campaign_session.gd")
var failures := 0
var checks := 0

func check(condition: bool, description: String) -> void:
	checks += 1
	if not condition:
		failures += 1
		push_error(description)

func _initialize() -> void:
	var stages: Array[String] = ["test_dock", "test_bridge", "test_observatory"]
	var invalid: Array[String] = ["duplicate", "duplicate"]
	var run := Campaign.new()
	check(not run.configure("synthetic-v1", invalid), "Reject duplicate stage IDs")
	check(run.configure("synthetic-v1", stages), "Configure")
	check(not run.configure("other", stages), "Reject reconfiguration")
	check(run.current_stage() == stages[0], "Start at first stage")
	check(run.record_checkpoint("gate"), "Record checkpoint")
	check(run.begin_completion(stages[1]).is_empty(), "Reject stage skipping")
	var first := run.begin_completion(stages[0])
	check(not first.is_empty() and first["next"] == stages[1], "Select next stage")
	check(run.begin_completion(stages[0]).is_empty(), "Reject concurrent completions")
	check(not run.record_checkpoint("wrong"), "Reject checkpoint changes during load")
	check(run.snapshot()["stage"] == stages[0] and run.checkpoint() == "gate", "Pending load preserves committed state")
	var tampered := first.duplicate()
	tampered["next"] = stages[2]
	check(not run.finish_completion(tampered, true), "Reject modified ticket")
	check(not run.finish_completion(first, false), "Failed load reports failure")
	check(run.current_stage() == stages[0] and run.checkpoint() == "gate", "Failed load preserves session")
	var retry := run.begin_completion(stages[0])
	check(not run.finish_completion(first, true), "Reject stale ticket")
	check(run.finish_completion(retry, true), "Commit successful load")
	check(run.current_stage() == stages[1] and run.checkpoint().is_empty(), "New stage clears checkpoint")
	check(run.record_checkpoint("middle"), "Checkpoint on second stage")
	var committed := run.snapshot()
	var saved: Dictionary = JSON.parse_string(JSON.stringify(committed))
	var restored := Campaign.new()
	check(restored.configure("synthetic-v1", stages), "Configure resumed session")
	check(restored.restore(saved) and restored.snapshot() == committed, "JSON roundtrip")
	var wrong := saved.duplicate()
	wrong["campaign"] = "different"
	check(not restored.restore(wrong) and restored.snapshot() == committed, "Reject foreign save without mutation")
	wrong = saved.duplicate()
	wrong["completed"] = true
	check(not restored.restore(wrong), "Reject premature ending")
	wrong = saved.duplicate()
	wrong["stage"] = "unknown"
	check(not restored.restore(wrong), "Reject missing stage")
	wrong = saved.duplicate()
	wrong["version"] = true
	check(not restored.restore(wrong), "Reject boolean save version")
	wrong = saved.duplicate()
	wrong["checkpoint"] = []
	check(not restored.restore(wrong), "Reject invalid checkpoint type")
	var second := restored.begin_completion(stages[1])
	check(not restored.restore(saved), "Reject restore during pending transition")
	check(restored.finish_completion(second, true), "Advance to last stage")
	var ending := restored.begin_completion(stages[2])
	check(ending["next"] == "", "Final stage requests ending")
	check(not restored.finish_completion(ending, false) and not restored.is_completed(), "Failed ending stays incomplete")
	ending = restored.begin_completion(stages[2])
	check(restored.finish_completion(ending, true) and restored.is_completed(), "Finish campaign")
	check(restored.begin_completion(stages[2]).is_empty(), "Reject duplicate ending")
	check(not restored.record_checkpoint("after"), "Reject checkpoint after ending")
	check(run.restore(restored.snapshot()) and run.is_completed(), "Restore finished campaign")
	print("CAMPAIGN_SESSION_CHECKS=%d FAILURES=%d" % [checks, failures])
	quit(0 if failures == 0 else 1)
