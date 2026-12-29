extends Node
## Plays only locally provided audio. No bundled music or network access.

signal changed
signal library_changed
enum Repeat { NONE, ALL, ONE }
const EXTENSIONS := ["wav", "ogg", "mp3"]
const MAX_BYTES := 128 * 1024 * 1024
var music_dir := "user://music"
var preferences_path := "user://traversal_music.cfg"
var tracks: Array[String] = []
var current_index := -1
var shuffle_enabled := false
var repeat_mode := Repeat.NONE
var volume := 0.75
var player: AudioStreamPlayer
var history: Array[int] = []
var remaining: Array[int] = []
var last_error := ""

func _ready() -> void:
	player = AudioStreamPlayer.new()
	add_child(player)
	player.finished.connect(on_finished)
	load_preferences()
	scan()

func load_preferences() -> void:
	var cfg := ConfigFile.new()
	if cfg.load(preferences_path) == OK:
		var sh: Variant = cfg.get_value("music", "shuffle", false)
		var rep: Variant = cfg.get_value("music", "repeat", Repeat.NONE)
		var vol: Variant = cfg.get_value("music", "volume", 0.75)
		if typeof(sh) == TYPE_BOOL:
			shuffle_enabled = sh
		if typeof(rep) == TYPE_INT and rep in [Repeat.NONE, Repeat.ALL, Repeat.ONE]:
			repeat_mode = rep
		if typeof(vol) in [TYPE_INT, TYPE_FLOAT] and is_finite(float(vol)):
			volume = clampf(float(vol), 0.0, 1.0)
	player.volume_linear = volume

func save_preferences() -> Error:
	var cfg := ConfigFile.new()
	cfg.set_value("music", "shuffle", shuffle_enabled)
	cfg.set_value("music", "repeat", repeat_mode)
	cfg.set_value("music", "volume", volume)
	return cfg.save(preferences_path)

func persist_preferences() -> void:
	if save_preferences() != OK:
		last_error = "Music preferences could not be saved"

func set_shuffle(enabled: bool) -> void:
	shuffle_enabled = enabled
	refill_shuffle()
	persist_preferences()
	changed.emit()

func set_repeat(mode: int) -> void:
	if mode not in [Repeat.NONE, Repeat.ALL, Repeat.ONE]:
		return
	repeat_mode = mode
	persist_preferences()
	changed.emit()

func set_volume(value: float) -> void:
	if not is_finite(value):
		return
	volume = clampf(value, 0.0, 1.0)
	player.volume_linear = volume
	persist_preferences()
	changed.emit()

func track_name(index: int) -> String:
	return tracks[index].get_file().get_basename() if index >= 0 and index < tracks.size() else "No track selected"

func scan() -> void:
	var old_path := tracks[current_index] if current_index >= 0 and current_index < tracks.size() else ""
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(music_dir))
	tracks.clear()
	var directory := DirAccess.open(music_dir)
	if directory != null:
		for file in directory.get_files():
			if file.get_extension().to_lower() in EXTENSIONS:
				tracks.append(music_dir.path_join(file))
	tracks.sort_custom(func(a, b): return a.naturalnocasecmp_to(b) < 0)
	current_index = tracks.find(old_path) if not old_path.is_empty() else -1
	if current_index < 0:
		player.stop()
		player.stream = null
		player.stream_paused = false
	history.clear()
	last_error = ""
	refill_shuffle()
	library_changed.emit()
	changed.emit()

func import_paths(paths: PackedStringArray) -> Dictionary:
	var imported := 0
	var skipped := 0
	var failed := 0
	var directory := ProjectSettings.globalize_path(music_dir)
	if DirAccess.make_dir_recursive_absolute(directory) != OK:
		return {"imported": 0, "skipped": 0, "failed": paths.size()}
	for path in paths:
		var source := ProjectSettings.globalize_path(path)
		var extension := source.get_extension().to_lower()
		if extension not in EXTENSIONS:
			skipped += 1
			continue
		if source.get_base_dir().simplify_path() == directory.simplify_path():
			skipped += 1
			continue
		var file := FileAccess.open(source, FileAccess.READ)
		if file == null or file.get_length() <= 0 or file.get_length() > MAX_BYTES:
			failed += 1
			continue
		file.close()
		var base := source.get_file().get_basename()
		var target := directory.path_join(source.get_file())
		var suffix := 2
		while FileAccess.file_exists(target):
			target = directory.path_join("%s (%d).%s" % [base, suffix, extension])
			suffix += 1
		var temporary := target + ".importing"
		var error := DirAccess.copy_absolute(source, temporary)
		if error == OK:
			error = DirAccess.rename_absolute(temporary, target)
		if error == OK:
			imported += 1
		else:
			if FileAccess.file_exists(temporary):
				DirAccess.remove_absolute(temporary)
			failed += 1
	scan()
	return {"imported": imported, "skipped": skipped, "failed": failed}

func load_stream(path: String) -> AudioStream:
	var file := FileAccess.open(path, FileAccess.READ)
	if file == null or file.get_length() <= 0 or file.get_length() > MAX_BYTES:
		return null
	file.close()
	match path.get_extension().to_lower():
		"wav":
			var wav := AudioStreamWAV.load_from_file(path)
			if wav != null:
				wav.loop_mode = AudioStreamWAV.LOOP_DISABLED
			return wav
		"ogg":
			var ogg := AudioStreamOggVorbis.load_from_file(path)
			if ogg != null:
				ogg.loop = false
			return ogg
		"mp3":
			var mp3 := AudioStreamMP3.load_from_file(path)
			if mp3 != null:
				mp3.loop = false
			return mp3
	return null

func start_at(index: int) -> bool:
	if index < 0 or index >= tracks.size():
		return false
	var stream := load_stream(tracks[index])
	if stream == null or not is_finite(stream.get_length()) or stream.get_length() <= 0:
		last_error = "Could not decode " + track_name(index)
		return false
	player.stop()
	player.stream_paused = false
	player.stream = stream
	player.play()
	current_index = index
	last_error = ""
	changed.emit()
	return true

func remember(index: int) -> void:
	history.append(index)
	if history.size() > 256:
		history.pop_front()

func refill_shuffle() -> void:
	remaining.clear()
	for i in tracks.size():
		if i != current_index:
			remaining.append(i)
	remaining.shuffle()

func select_track(index: int) -> bool:
	var previous_index := current_index
	if not start_at(index):
		changed.emit()
		return false
	if previous_index >= 0 and previous_index != index:
		remember(previous_index)
	refill_shuffle()
	return true

func play_pause() -> void:
	if player.playing:
		player.stream_paused = not player.stream_paused
	else:
		if current_index >= 0:
			if not start_at(current_index):
				advance()
		else:
			advance()
	changed.emit()

func stop() -> void:
	player.stop()
	player.stream_paused = false
	changed.emit()

func seek(seconds: float) -> void:
	if player.playing and player.stream != null and is_finite(seconds):
		player.seek(clampf(seconds, 0.0, maxf(0.0, duration() - 0.01)))

func duration() -> float:
	return player.stream.get_length() if player.stream != null else 0.0

func playback_position() -> float:
	return player.get_playback_position() if player.playing else 0.0

func advance() -> bool:
	var candidates: Array[int] = []
	if shuffle_enabled:
		if remaining.is_empty() and repeat_mode == Repeat.ALL:
			refill_shuffle()
			if remaining.is_empty() and current_index >= 0:
				remaining.append(current_index)
		candidates = remaining.duplicate()
	else:
		for i in range(current_index + 1, tracks.size()):
			candidates.append(i)
		if repeat_mode == Repeat.ALL and current_index >= 0:
			for i in range(0, current_index + 1):
				candidates.append(i)
	var old := current_index
	for index in candidates:
		remaining.erase(index)
		if start_at(index):
			if old >= 0 and old != index:
				remember(old)
			return true
	stop()
	return false

func previous() -> bool:
	var old := current_index
	while not history.is_empty():
		var index: int = history.pop_back()
		if start_at(index):
			remaining.erase(index)
			if shuffle_enabled and old >= 0 and old != index and not remaining.has(old):
				remaining.push_front(old)
			return true
	if current_index > 0 and not shuffle_enabled:
		return start_at(current_index - 1)
	if current_index >= 0:
		return start_at(current_index)
	return false

func on_finished() -> void:
	if repeat_mode == Repeat.ONE and current_index >= 0 and start_at(current_index):
		return
	advance()
