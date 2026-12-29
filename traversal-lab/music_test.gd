extends SceneTree
## On-demand transport, playlist and local import smoke test.
## Fixtures are silent PCM, not music or retail assets.

var failed := false

func _initialize() -> void:
	call_deferred("run")

func frames(count: int) -> void:
	for i in count:
		await physics_frame

func ensure(ok: bool, detail: String) -> void:
	if not ok:
		failed = true
		push_error("MUSIC TEST FAILED: " + detail)

func silence(path: String, seconds: float) -> void:
	var wav := AudioStreamWAV.new()
	wav.format = AudioStreamWAV.FORMAT_16_BITS
	wav.mix_rate = 8000
	var data := PackedByteArray()
	data.resize(int(8000 * seconds) * 2)
	wav.data = data
	ensure(wav.save_to_wav(path) == OK, "create silent fixture")

func clean_files(directory: String) -> void:
	var dir := DirAccess.open(directory)
	if dir != null:
		for file in dir.get_files():
			dir.remove(file)

func run() -> void:
	if not "--music-test" in OS.get_cmdline_user_args():
		push_error("Pass -- --music-test for isolated music files")
		quit(1)
		return
	var sources := "user://traversal_music_test_sources"
	var library := "user://traversal_music_test"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(sources))
	clean_files(sources)
	clean_files(library)
	var settings := "user://traversal_music_test.cfg"
	if FileAccess.file_exists(settings):
		DirAccess.remove_absolute(ProjectSettings.globalize_path(settings))
	for name in ["01", "02", "03"]:
		silence(sources.path_join(name + ".wav"), 8.0)
	silence(sources.path_join("99.wav"), 0.25)
	change_scene_to_file("res://menu.tscn")
	await frames(8)
	var menu = current_scene
	menu.show_music()
	var service = menu.music_service
	var panel = menu.music_panel
	ensure(panel.visible and panel.play_button.disabled and service.tracks.is_empty(), "empty library UI")
	var paths := PackedStringArray()
	for name in ["01", "02", "03", "99"]:
		paths.append(sources.path_join(name + ".wav"))
	paths.append(sources.path_join("unsupported.txt"))
	panel.import_files(paths)
	ensure(service.tracks.size() == 4 and panel.tracks.item_count == 4 and not panel.play_button.disabled, "import and playlist refresh")
	var result: Dictionary = service.import_paths(PackedStringArray([service.tracks[0], sources.path_join("unsupported.txt")]))
	ensure(result["skipped"] == 2 and result["imported"] == 0, "avoid self import and unsupported type")
	ensure(service.select_track(0), "play selected wave")
	await frames(6)
	ensure(service.player.playing and panel.play_button.text == "Pause" and service.duration() > 7.9, "play state and duration")
	service.play_pause()
	ensure(service.player.stream_paused and panel.play_button.text == "Play", "pause")
	service.seek(2.0)
	await frames(5)
	ensure(service.player.stream_paused, "seeking preserves pause")
	service.play_pause()
	ensure(not service.player.stream_paused, "resume")
	service.seek(3.0)
	await frames(12)
	ensure(service.playback_position() > 2.5 and service.playback_position() < 4.5, "seek to selected time")
	ensure(service.advance() and service.current_index == 1, "next")
	ensure(service.previous() and service.current_index == 0, "previous")
	service.set_repeat(service.Repeat.ONE)
	service.on_finished()
	ensure(service.current_index == 0 and service.player.playing, "repeat current on finish")
	ensure(service.advance() and service.current_index == 1, "manual next ignores repeat one")
	service.set_repeat(service.Repeat.ALL)
	service.select_track(3)
	service.on_finished()
	ensure(service.current_index == 0 and service.player.playing, "repeat all wraps")
	service.set_repeat(service.Repeat.NONE)
	service.select_track(3)
	service.on_finished()
	ensure(not service.player.playing and service.current_index == 3, "repeat off stops at end")
	# Real decoder-end signal, not only direct calls to the handler.
	service.select_track(3)
	await frames(70)
	ensure(not service.player.playing, "natural audio completion")
	service.set_repeat(service.Repeat.ONE)
	service.select_track(3)
	await frames(70)
	ensure(service.player.playing and service.current_index == 3, "natural repeat current")
	service.stop()
	service.set_repeat(service.Repeat.NONE)
	service.set_shuffle(true)
	service.select_track(0)
	var visited := {0: true}
	for i in 3:
		ensure(service.advance(), "shuffle has remaining track")
		ensure(not visited.has(service.current_index), "shuffle avoids repetition")
		visited[service.current_index] = true
	ensure(visited.size() == 4 and not service.advance(), "shuffle cycle ends")
	service.set_repeat(service.Repeat.ALL)
	ensure(service.advance(), "shuffle repeat all starts next cycle")
	var last: int = service.current_index
	ensure(service.previous() and service.current_index != last, "shuffle previous follows history")
	service.set_volume(0.35)
	ensure(is_equal_approx(service.player.volume_linear, 0.35), "live volume")
	service.scan()
	ensure(service.tracks.size() == 4 and service.current_index >= 0, "rescan retains current")
	# Duplicate source names are imported under unique local filenames.
	var duplicate: Dictionary = service.import_paths(PackedStringArray([sources.path_join("01.wav")]))
	ensure(duplicate["imported"] == 1 and FileAccess.file_exists(library.path_join("01 (2).wav")), "name collision retains both files")
	var broken := FileAccess.open(library.path_join("broken.wav"), FileAccess.WRITE)
	broken.close()
	service.scan()
	var broken_index: int = service.tracks.find(library.path_join("broken.wav"))
	ensure(not service.select_track(broken_index) and not service.last_error.is_empty(), "empty audio rejected")
	DirAccess.remove_absolute(ProjectSettings.globalize_path(library.path_join("broken.wav")))
	service.scan()
	ensure(service.last_error.is_empty(), "rescan clears decoder error")
	# Optional real codec fixtures supplied by the test runner (silent only).
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--codec-test-dir="):
			var fixture_dir := arg.trim_prefix("--codec-test-dir=")
			var codec_result: Dictionary = service.import_paths(PackedStringArray([fixture_dir.path_join("silent.ogg"), fixture_dir.path_join("silent.mp3")]))
			ensure(codec_result["imported"] == 2, "import OGG and MP3")
			for extension in ["ogg", "mp3"]:
				var index: int = service.tracks.find(library.path_join("silent." + extension))
				ensure(service.select_track(index) and service.duration() > 1.0, "decode " + extension)
	menu.show_menu()
	ensure(not panel.visible and service.player.playing, "back retains title playback")
	menu.show_music()
	ensure(panel.visible, "return to music page")
	menu.course_buttons[0].pressed.emit()
	await frames(20)
	ensure(current_scene.scene_file_path == "res://lab.tscn" and not is_instance_valid(service), "course transition disposes title player")
	change_scene_to_file("res://menu.tscn")
	await frames(8)
	service = current_scene.music_service
	ensure(service.shuffle_enabled and service.repeat_mode == service.Repeat.ALL and is_equal_approx(service.volume, 0.35), "music preferences persisted")
	service.stop()
	clean_files(sources)
	clean_files(library)
	DirAccess.remove_absolute(ProjectSettings.globalize_path(settings))
	if failed:
		quit(1)
	else:
		print("TRAVERSAL_MUSIC_TEST_OK")
		quit(0)
