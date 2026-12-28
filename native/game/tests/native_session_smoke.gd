extends SceneTree
func _initialize():
    if not ClassDB.class_exists("BtjSession"):
        push_error("BtjSession missing")
        quit(1)
        return
    var s = ClassDB.instantiate("BtjSession")
    var ok = s.tick() == 0
    ok = ok and s.step_with_input(3) and s.input_pressed() == 3 and s.tick() == 1
    ok = ok and s.step_with_input(1) and s.input_released() == 2 and s.input_held() == 1
    ok = ok and not s.step_with_input(-1) and s.tick() == 2
    s.set_remastered(true)
    ok = ok and s.is_remastered() and s.tick() == 2
    print("BTJ_NATIVE_SESSION_OK=", ok)
    quit(0 if ok else 1)
