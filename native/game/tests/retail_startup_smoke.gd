extends SceneTree
# Requires locally imported retail terrain and Harry assets.
# Run with --level-dir=... --harry-dir=... --player-preview.
func _initialize():
	call_deferred("run")

func run():
	var game = load("res://main.tscn").instantiate()
	root.add_child(game)
	for i in range(120):
		await physics_frame
	if not is_instance_valid(game.player) or not is_instance_valid(game.harry_visual) or game.animation_session == null:
		printerr("STARTUP_FAIL ", game.preview_status)
		quit(1)
		return
	if not game.player.is_on_floor() or game.harry_visual.joints.size() != 15:
		printerr("STARTUP_FAIL ground or rig")
		quit(2)
		return
	var before = game.animation_session.animation_frame_index()
	for i in range(8):
		await physics_frame
	var after = game.animation_session.animation_frame_index()
	if before == after:
		printerr("STARTUP_FAIL animation did not advance")
		quit(3)
		return
	print("BTJ_STARTUP_OK parts=",game.harry_visual.joints.size()," floor=",game.player.is_on_floor()," frames=",before,"->",after)
	quit()
