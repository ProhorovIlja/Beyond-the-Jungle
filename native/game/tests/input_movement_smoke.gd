extends SceneTree
const Player = preload("res://diagnostic_player.gd")
func _initialize() -> void:
	call_deferred("run")
func run() -> void:
	var floor_body := StaticBody3D.new()
	var shape := CollisionShape3D.new()
	var box := BoxShape3D.new()
	box.size = Vector3(100, 1, 100)
	shape.shape = box
	floor_body.position.y = -0.5
	floor_body.add_child(shape)
	root.add_child(floor_body)
	var player := Player.new()
	player.position.y = 1.1
	root.add_child(player)
	var session = ClassDB.instantiate("BtjSession")
	var peak := 0.0
	var landed := false
	for i in range(240):
		await physics_frame
		var held := 0
		if i >= 60 and i < 120: held = Player.RIGHT
		if i >= 120: held = Player.JUMP
		if not session.step_with_input(held):
			quit(1)
			return
		player.advance(1.0 / 60.0, session.input_held(), session.input_pressed())
		if i >= 120:
			peak = maxf(peak, player.position.y)
			if i > 180 and player.is_on_floor(): landed = true
	print("MOVEMENT x=", player.position.x, " peak=", peak, " final_y=", player.position.y, " landed=", landed)
	var ok := absf(player.position.x - 6.0) < 0.15 and peak > 1.4 and landed and player.is_on_floor() and absf(player.position.y - 0.9) < 0.1
	print("BTJ_INPUT_MOVEMENT_OK=", ok)
	quit(0 if ok else 1)
