extends RefCounted
## Content-independent campaign progression. A scene loader must report success
## before a transition is committed. Never infer completion from a scene load.

const SAVE_VERSION := 1
var _campaign_id := ""
var _stages: Array[String] = []
var _index := 0
var _checkpoint := ""
var _completed := false
var _pending: Dictionary = {}
var _serial := 0

func configure(campaign_id: String, stage_ids: Array[String]) -> bool:
	if not _campaign_id.is_empty() or campaign_id.is_empty() or stage_ids.is_empty():
		return false
	var seen := {}
	for id in stage_ids:
		if id.is_empty() or seen.has(id):
			return false
		seen[id] = true
	_campaign_id = campaign_id
	_stages.assign(stage_ids)
	return true

func current_stage() -> String:
	return "" if _stages.is_empty() else _stages[_index]

func is_completed() -> bool:
	return _completed

func checkpoint() -> String:
	return _checkpoint

func record_checkpoint(id: String) -> bool:
	if current_stage().is_empty() or _completed or not _pending.is_empty() or id.is_empty():
		return false
	_checkpoint = id
	return true

## Called only by gameplay after its explicit stage-clear conditions are met.
## The returned ticket is a copy; callers cannot mutate the pending transition.
func begin_completion(stage_id: String) -> Dictionary:
	if stage_id.is_empty() or stage_id != current_stage() or _completed or not _pending.is_empty():
		return {}
	_serial += 1
	var next := "" if _index + 1 == _stages.size() else _stages[_index + 1]
	_pending = {"serial": _serial, "from": stage_id, "next": next}
	return _pending.duplicate()

## Pass loaded=true only after successfully staging the next scene (or ending).
## Failures leave the current stage/checkpoint untouched and allow retry.
func finish_completion(ticket: Dictionary, loaded: bool) -> bool:
	if _pending.is_empty() or ticket != _pending:
		return false
	var destination: String = _pending["next"]
	_pending.clear()
	if not loaded:
		return false
	if destination.is_empty():
		_completed = true
	else:
		_index += 1
	_checkpoint = ""
	return true

## Only committed state is persisted; a pending load never unlocks a stage.
func snapshot() -> Dictionary:
	if current_stage().is_empty():
		return {}
	return {
		"version": SAVE_VERSION,
		"campaign": _campaign_id,
		"stage": current_stage(),
		"checkpoint": _checkpoint,
		"completed": _completed,
	}

## Validate against the configured campaign. Rejected snapshots change nothing.
## The caller must stage the saved scene and validate its checkpoint before
## replacing the active session; this method performs no scene or disk I/O.
func restore(data: Dictionary) -> bool:
	if _stages.is_empty() or not _pending.is_empty() or data.size() != 5:
		return false
	var version = data.get("version")
	if not (version is int or version is float) or version != SAVE_VERSION:
		return false
	if not data.get("campaign") is String or data["campaign"] != _campaign_id:
		return false
	if not data.get("stage") is String or not data.get("checkpoint") is String or not data.get("completed") is bool:
		return false
	var index := _stages.find(data["stage"])
	if index < 0:
		return false
	if data["completed"] and (index != _stages.size() - 1 or not data["checkpoint"].is_empty()):
		return false
	_index = index
	_checkpoint = data["checkpoint"]
	_completed = data["completed"]
	return true
