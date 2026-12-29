extends VBoxContainer

signal back_requested
const Style = preload("res://menu_style.gd")
var service
var tracks: ItemList
var now_playing: Label
var seek_bar: HSlider
var time_label: Label
var play_button: Button
var prev_button: Button
var next_button: Button
var stop_button: Button
var shuffle_button: CheckButton
var repeat_select: OptionButton
var volume_slider: HSlider
var message: Label
var dialog: FileDialog
var dragging := false
var refreshing := false

func _ready() -> void:
	custom_minimum_size.x = 560
	add_theme_constant_override("separation", 6)
	tracks = ItemList.new()
	tracks.custom_minimum_size.y = 115
	tracks.max_columns = 1
	add_child(tracks)
	tracks.item_activated.connect(func(index): service.select_track(index))
	tracks.item_selected.connect(func(index): service.select_track(index))
	now_playing = Label.new()
	now_playing.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	add_child(now_playing)
	var seek_row := HBoxContainer.new()
	add_child(seek_row)
	seek_bar = HSlider.new()
	seek_bar.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	seek_bar.step = 0.1
	seek_row.add_child(seek_bar)
	time_label = Label.new()
	time_label.text = "0:00 / 0:00"
	seek_row.add_child(time_label)
	seek_bar.drag_started.connect(func(): dragging = true)
	seek_bar.drag_ended.connect(func(_changed): dragging = false)
	seek_bar.value_changed.connect(func(value): service.seek(value) if not refreshing else null)
	var transport := HBoxContainer.new()
	add_child(transport)
	prev_button = Style.button(transport, "Previous", func(): service.previous())
	play_button = Style.button(transport, "Play", func(): service.play_pause())
	stop_button = Style.button(transport, "Stop", func(): service.stop())
	next_button = Style.button(transport, "Next", func(): service.advance())
	for button in [prev_button, play_button, stop_button, next_button]:
		button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var modes := HBoxContainer.new()
	add_child(modes)
	shuffle_button = CheckButton.new()
	shuffle_button.text = "Shuffle"
	modes.add_child(shuffle_button)
	repeat_select = OptionButton.new()
	for caption in ["Repeat off", "Repeat all", "Repeat one"]:
		repeat_select.add_item(caption)
	modes.add_child(repeat_select)
	var volume_label := Label.new()
	volume_label.text = "Volume"
	modes.add_child(volume_label)
	volume_slider = HSlider.new()
	volume_slider.max_value = 1.0
	volume_slider.step = 0.05
	volume_slider.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	modes.add_child(volume_slider)
	shuffle_button.toggled.connect(func(value): service.set_shuffle(value) if not refreshing else null)
	repeat_select.item_selected.connect(func(value): service.set_repeat(value) if not refreshing else null)
	volume_slider.value_changed.connect(func(value): service.set_volume(value) if not refreshing else null)
	var files := HBoxContainer.new()
	add_child(files)
	var import_button := Style.button(files, "Import audio files", open_dialog)
	import_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	var scan_button := Style.button(files, "Rescan", rescan)
	scan_button.size_flags_horizontal = Control.SIZE_EXPAND_FILL
	message = Label.new()
	message.add_theme_font_size_override("font_size", 15)
	message.text_overrun_behavior = TextServer.OVERRUN_TRIM_ELLIPSIS
	add_child(message)
	Style.button(self, "Back", func(): back_requested.emit())
	dialog = FileDialog.new()
	dialog.access = FileDialog.ACCESS_FILESYSTEM
	dialog.file_mode = FileDialog.FILE_MODE_OPEN_FILES
	dialog.filters = PackedStringArray(["*.wav, *.ogg, *.mp3 ; Audio files"])
	add_child(dialog)
	dialog.files_selected.connect(import_files)
	service.library_changed.connect(refresh_library)
	service.changed.connect(refresh)
	refresh_library()

func open_dialog() -> void:
	dialog.popup_centered_ratio(0.8)

func import_files(paths: PackedStringArray) -> void:
	var result: Dictionary = service.import_paths(paths)
	message.text = "Imported %d · Skipped %d · Failed %d" % [result["imported"], result["skipped"], result["failed"]]

func rescan() -> void:
	service.scan()

func refresh_library() -> void:
	tracks.clear()
	for i in service.tracks.size():
		tracks.add_item(service.track_name(i))
	message.text = "Import WAV, OGG or MP3 files to begin." if service.tracks.is_empty() else "%d local tracks" % service.tracks.size()
	refresh()

func refresh() -> void:
	refreshing = true
	var available: bool = not service.tracks.is_empty()
	prev_button.disabled = not available
	next_button.disabled = not available
	play_button.disabled = not available
	stop_button.disabled = not service.player.playing
	play_button.text = "Pause" if service.player.playing and not service.player.stream_paused else "Play"
	now_playing.text = service.track_name(service.current_index)
	if service.current_index >= 0:
		tracks.select(service.current_index)
	else:
		tracks.deselect_all()
	shuffle_button.set_pressed_no_signal(service.shuffle_enabled)
	repeat_select.select(service.repeat_mode)
	volume_slider.set_value_no_signal(service.volume)
	if not service.last_error.is_empty():
		message.text = service.last_error
	refresh_time()
	refreshing = false

func stamp(seconds: float) -> String:
	var whole := maxi(0, int(seconds))
	return "%d:%02d" % [whole / 60, whole % 60]

func refresh_time() -> void:
	var duration: float = service.duration()
	var position: float = service.playback_position()
	seek_bar.editable = service.player.playing and duration > 0.0
	seek_bar.max_value = maxf(0.1, duration)
	if not dragging:
		seek_bar.set_value_no_signal(position)
	time_label.text = "%s / %s" % [stamp(position), stamp(duration)]

func _process(_delta: float) -> void:
	if is_visible_in_tree() and is_instance_valid(service):
		refresh_time()

func focus_first() -> void:
	tracks.grab_focus()
