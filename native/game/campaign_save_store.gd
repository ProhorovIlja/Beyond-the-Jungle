extends RefCounted
## Two-slot recoverable save storage for an original, content-independent
## campaign. Single writer per profile; not a network synchronization system.
const Campaign = preload("res://campaign_session.gd")
const FORMAT := 1
const MAX_BYTES := 65536
const MAX_GENERATION := 2147483647

var _directory := ""
var _profile := ""
var _campaign_id := ""
var _stages: Array[String] = []

func configure(directory: String, profile: String, campaign_id: String, stages: Array[String]) -> bool:
	if not _directory.is_empty() or profile.is_empty() or profile.length() > 64:
		return false
	for character in profile:
		if not character in "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-":
			return false
	if not DirAccess.dir_exists_absolute(directory):
		return false
	var candidate := Campaign.new()
	if not candidate.configure(campaign_id, stages):
		return false
	_directory = directory
	_profile = profile
	_campaign_id = campaign_id
	_stages.assign(stages)
	return true

func _path(slot: int) -> String:
	return _directory.path_join("%s.%d.json" % [_profile, slot])

func _session(snapshot: Dictionary):
	var candidate := Campaign.new()
	if not candidate.configure(_campaign_id, _stages) or not candidate.restore(snapshot):
		return null
	return candidate

func _parse_json(text: String):
	var parser := JSON.new()
	if parser.parse(text) != OK:
		return null
	return parser.data

func _read(slot: int) -> Dictionary:
	var file := FileAccess.open(_path(slot), FileAccess.READ)
	if file == null or file.get_length() > MAX_BYTES or file.get_length() == 0:
		return {}
	var envelope = _parse_json(file.get_as_text())
	if not envelope is Dictionary or envelope.size() != 2:
		return {}
	var payload = envelope.get("payload")
	var checksum = envelope.get("sha256")
	if not payload is String or not checksum is String or payload.sha256_text() != checksum:
		return {}
	var record = _parse_json(payload)
	if not record is Dictionary or record.size() != 3:
		return {}
	var format = record.get("format")
	if not (format is int or format is float) or format != FORMAT:
		return {}
	var generation = record.get("generation")
	if not (generation is int or generation is float) or generation < 1 or generation > MAX_GENERATION or floor(generation) != generation:
		return {}
	var snapshot = record.get("snapshot")
	if not snapshot is Dictionary or _session(snapshot) == null:
		return {}
	return {"slot": slot, "generation": int(generation), "snapshot": snapshot}

func _inspect() -> Dictionary:
	var first := _read(0)
	var second := _read(1)
	if first.is_empty() and second.is_empty():
		return {"status": "corrupt" if FileAccess.file_exists(_path(0)) or FileAccess.file_exists(_path(1)) else "missing"}
	if first.is_empty():
		return {"status": "valid", "record": second}
	if second.is_empty():
		return {"status": "valid", "record": first}
	if first["generation"] == second["generation"]:
		# No unique latest state: refuse to guess or overwrite either copy.
		return {"status": "conflict"}
	return {"status": "valid", "record": first if first["generation"] > second["generation"] else second}

func load_latest() -> Dictionary:
	if _directory.is_empty():
		return {"status": "unconfigured"}
	var result := _inspect()
	if result["status"] != "valid":
		return result
	return {
		"status": "valid",
		"generation": result["record"]["generation"],
		"snapshot": result["record"]["snapshot"].duplicate(true),
	}

## Returns a new independent validated session. Scene staging and checkpoint
## existence validation are still the responsibility of the gameplay layer.
func restore_latest():
	var result := load_latest()
	return _session(result["snapshot"]) if result["status"] == "valid" else null

func save(snapshot: Dictionary) -> bool:
	if _directory.is_empty() or _session(snapshot) == null:
		return false
	var current := _inspect()
	var slot := 0
	var generation := 1
	if current["status"] == "valid":
		slot = 1 - int(current["record"]["slot"])
		generation = int(current["record"]["generation"]) + 1
	elif current["status"] != "missing":
		return false
	if generation > MAX_GENERATION:
		return false
	var payload := JSON.stringify({"format": FORMAT, "generation": generation, "snapshot": snapshot})
	var encoded := JSON.stringify({"payload": payload, "sha256": payload.sha256_text()})
	if encoded.to_utf8_buffer().size() > MAX_BYTES:
		return false
	# Only overwrite the older/invalid slot, leaving the latest known-good
	# generation intact until the replacement has been written and verified.
	var file := FileAccess.open(_path(slot), FileAccess.WRITE)
	if file == null:
		return false
	file.store_string(encoded)
	file.flush()
	var error := file.get_error()
	file.close()
	if error != OK:
		return false
	var written := _read(slot)
	if written.is_empty() or written["generation"] != generation:
		return false
	var expected = _session(snapshot)
	var actual = _session(written["snapshot"])
	return actual.snapshot() == expected.snapshot()
