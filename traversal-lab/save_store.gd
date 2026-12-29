extends RefCounted
## Versioned, per-course checkpoint slots. Never writes until an explicit save.

const VERSION := 1
const TOKEN_COUNT := 3
const COURSE_COUNT := 3
const MAX_COUNTER := 1000000000
var prefix := "user://traversal_save_"

func path_for(course: int) -> String:
	return prefix + str(course) + ".cfg"

func valid(data: Dictionary, course: int) -> bool:
	if course < 0 or course >= COURSE_COUNT:
		return false
	if typeof(data.get("version")) != TYPE_INT or data["version"] != VERSION:
		return false
	if typeof(data.get("course")) != TYPE_INT or data["course"] != course:
		return false
	for field in ["checkpoint", "switch_open", "finished"]:
		if typeof(data.get(field)) != TYPE_BOOL:
			return false
	for field in ["falls", "hazard_hits", "elapsed_ms"]:
		var value: Variant = data.get(field)
		if typeof(value) != TYPE_INT or value < 0 or value > MAX_COUNTER:
			return false
	if data["hazard_hits"] > data["falls"]:
		return false
	if data["switch_open"] and course != 2:
		return false
	if typeof(data.get("tokens")) != TYPE_ARRAY:
		return false
	var seen := {}
	for id in data["tokens"]:
		if typeof(id) != TYPE_INT or id < 0 or id >= TOKEN_COUNT or seen.has(id):
			return false
		seen[id] = true
	if data["finished"] and (seen.size() != TOKEN_COUNT or (course == 2 and not data["switch_open"])):
		return false
	return true

func read_file(path: String, course: int) -> Dictionary:
	if not FileAccess.file_exists(path):
		return {}
	var cfg := ConfigFile.new()
	if cfg.load(path) != OK:
		return {}
	var raw: Variant = cfg.get_value("save", "state", {})
	if typeof(raw) != TYPE_DICTIONARY or not valid(raw, course):
		return {}
	return raw

func read_slot(course: int) -> Dictionary:
	if course < 0 or course >= COURSE_COUNT:
		return {}
	return read_file(path_for(course), course)

func write_slot(course: int, data: Dictionary) -> Error:
	if not valid(data, course):
		return ERR_INVALID_DATA
	var path := path_for(course)
	var temporary := path + ".tmp"
	var cfg := ConfigFile.new()
	cfg.set_value("save", "state", data)
	var error := cfg.save(temporary)
	if error != OK:
		return error
	# Validate what was actually written before replacing the previous save.
	if read_file(temporary, course) != data:
		DirAccess.remove_absolute(ProjectSettings.globalize_path(temporary))
		return ERR_FILE_CORRUPT
	error = DirAccess.rename_absolute(ProjectSettings.globalize_path(temporary), ProjectSettings.globalize_path(path))
	if error != OK:
		DirAccess.remove_absolute(ProjectSettings.globalize_path(temporary))
	return error
