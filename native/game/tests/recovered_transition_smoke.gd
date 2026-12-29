extends SceneTree

func _initialize():
	var paths = OS.get_cmdline_user_args()
	if paths.size() != 1 or not ClassDB.class_exists("BtjSession"):
		quit(1)
		return
	var bytes = FileAccess.get_file_as_bytes(paths[0])
	for mode in [0, 1]:
		var s = ClassDB.instantiate("BtjSession")
		if not s.load_animation_archive(bytes) or s.animation_clip_count() <= 18:
			quit(2)
			return
		if not s.select_animation(0):
			quit(3)
			return
		if s.step_recovered_state_zero(-1, 1, 2, 4, mode) != -1 or s.tick() != 0:
			quit(4)
			return
		if s.step_recovered_state_zero(2, 1, 2, 4, mode) != 1:
			quit(5)
			return
		var expected = 18 if mode == 1 else 12
		if s.active_animation_index() != expected or s.animation_frame_index() != 0 or s.animation_rotations().size() != 45:
			quit(6)
			return
		if s.step_recovered_state_zero(2, 1, 2, 4, mode) != 2 or s.active_animation_index() != expected or s.tick() != 2:
			quit(7)
			return
	print("BTJ_RECOVERED_TRANSITION_OK")
	quit()
