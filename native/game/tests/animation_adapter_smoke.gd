extends SceneTree
func _initialize():
	if not ClassDB.class_exists("BtjSession"):
		quit(1)
		return
	var s = ClassDB.instantiate("BtjSession")
	var clips = 0
	var paths = OS.get_cmdline_user_args()
	if paths.is_empty():
		quit(1)
		return
	for path in paths:
		if not s.load_animation_archive(FileAccess.get_file_as_bytes(path)):
			quit(2)
			return
		for i in range(s.animation_clip_count()):
			if not s.select_animation(i) or s.animation_rotations().size() != 45 or not s.advance_animation(1) or not s.advance_animation(0) or s.advance_animation(-1):
				quit(3)
				return
			clips += 1
		var index = s.animation_frame_index()
		if s.load_animation_archive(PackedByteArray([1])) or s.animation_frame_index() != index:
			quit(4)
			return
	print("BTJ_ANIMATION_ADAPTER_OK clips=", clips)
	quit()
