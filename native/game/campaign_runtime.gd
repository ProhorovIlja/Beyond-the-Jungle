extends Node
## Coordinates a content-independent campaign and an injected scene factory.
## Factory(stage_id) returns a detached Node, or null on failure. An empty
## stage_id requests the ending. Stages implement has_checkpoint(id) and
## restore_checkpoint(id) when they support checkpoint saving.
const Session = preload("res://campaign_session.gd")
const Store = preload("res://campaign_save_store.gd")

var _campaign_id := ""
var _stages: Array[String] = []
var _factory: Callable
var _store: RefCounted
var _session: RefCounted
var _active: Node
var _busy := false
var _last_save_ok := false

func configure(campaign_id: String, stages: Array[String], factory: Callable, directory: String, profile: String) -> bool:
	if not _campaign_id.is_empty() or not factory.is_valid():
		return false
	var store := Store.new()
	if not store.configure(directory, profile, campaign_id, stages):
		return false
	_campaign_id = campaign_id
	_stages.assign(stages)
	_factory = factory
	_store = store
	return true

func active_scene() -> Node:
	return _active if is_instance_valid(_active) else null

func snapshot() -> Dictionary:
	return _session.snapshot() if _session != null else {}

func last_save_ok() -> bool:
	return _last_save_ok

func _prepare(stage_id: String, checkpoint: String) -> Node:
	if not _factory.is_valid():
		return null
	var candidate = _factory.call(stage_id)
	if not candidate is Node or not is_instance_valid(candidate):
		return null
	if candidate.get_parent() != null or candidate.is_inside_tree() or candidate == self or candidate.is_ancestor_of(self):
		return null
	if not checkpoint.is_empty():
		if not candidate.has_method("has_checkpoint") or not candidate.has_method("restore_checkpoint"):
			candidate.free()
			return null
		if candidate.call("has_checkpoint", checkpoint) != true or candidate.call("restore_checkpoint", checkpoint) != true:
			candidate.free()
			return null
	return candidate

func _install(candidate: Node) -> void:
	var previous := active_scene()
	_active = candidate
	add_child(candidate)
	if previous != null:
		remove_child(previous)
		previous.queue_free()

func _persist() -> bool:
	_last_save_ok = _store.save(_session.snapshot())
	return _last_save_ok

## New game is only allowed on a missing profile, avoiding silent save loss.
func start_new() -> bool:
	if _store == null or _busy or _session != null or not is_inside_tree():
		return false
	_busy = true
	if _store.load_latest()["status"] != "missing":
		_busy = false
		return false
	var next := Session.new()
	if not next.configure(_campaign_id, _stages):
		_busy = false
		return false
	var scene := _prepare(next.current_stage(), "")
	if scene == null:
		_busy = false
		return false
	_session = next
	_install(scene)
	_persist()
	_busy = false
	return true

## A resume stages a new scene before changing current state. If loading or
## checkpoint restoration fails, the current active scene is left untouched.
func resume() -> bool:
	if _store == null or _busy or not is_inside_tree():
		return false
	_busy = true
	var next = _store.restore_latest()
	if next == null:
		_busy = false
		return false
	var scene := _prepare("" if next.is_completed() else next.current_stage(), next.checkpoint())
	if scene == null:
		_busy = false
		return false
	_session = next
	_install(scene)
	_last_save_ok = true
	_busy = false
	return true

## The active gameplay scene calls this after its own explicit clear criteria.
## Reject callbacks from an old scene or while a transition is being prepared.
func complete_stage(source: Node) -> bool:
	if _session == null or _busy or source == null or source != active_scene():
		return false
	_busy = true
	var ticket: Dictionary = _session.begin_completion(_session.current_stage())
	if ticket.is_empty():
		_busy = false
		return false
	var scene := _prepare(ticket["next"], "")
	if scene == null:
		_session.finish_completion(ticket, false)
		_busy = false
		return false
	if not _session.finish_completion(ticket, true):
		scene.free()
		_busy = false
		return false
	_install(scene)
	_persist()
	_busy = false
	return true

func checkpoint_reached(source: Node, checkpoint: String) -> bool:
	if _session == null or _busy or source == null or source != active_scene() or checkpoint.is_empty():
		return false
	_busy = true
	if not source.has_method("has_checkpoint") or source.call("has_checkpoint", checkpoint) != true:
		_busy = false
		return false
	if not _session.record_checkpoint(checkpoint):
		_busy = false
		return false
	_persist()
	_busy = false
	return true

## Gameplay acceptance and persistence are distinct: a failed disk write does
## not silently undo a successful stage transition. The caller can report
## last_save_ok() and offer retry when storage is available.
func retry_save() -> bool:
	if _session == null or _busy:
		return false
	_busy = true
	var success := _persist()
	_busy = false
	return success
