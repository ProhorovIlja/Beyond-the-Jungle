extends SceneTree
const Loader = preload("res://level_loader.gd")
func _initialize():
	call_deferred("run")
func run():
	var args := OS.get_cmdline_user_args()
	if args.size() != 3:
		quit(2)
		return
	var loader = Loader.new()
	root.add_child(loader)
	if not loader.load_level(args[0]):
		quit(3)
		return
	var stage = loader.get_child(0)
	if stage.get_child_count() != 2 or not stage.get_meta("terrain_loaded") or stage.get_child(0).position != Vector3(1,0,0):
		quit(4)
		return
	for path in args.slice(1):
		if loader.load_level(path) or loader.get_child_count() != 1:
			quit(5)
			return
	print("BTJ_REGRESSION_OK")
	quit(0)
