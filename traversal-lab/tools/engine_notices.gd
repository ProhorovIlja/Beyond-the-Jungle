extends SceneTree
## Generate notices from the exact installed engine; no external assets.

func _initialize() -> void:
	var output := ""
	for arg in OS.get_cmdline_user_args():
		if arg.begins_with("--notice-output="):
			output = arg.trim_prefix("--notice-output=")
	if output.is_empty():
		push_error("Missing --notice-output")
		quit(1)
		return
	var file := FileAccess.open(output, FileAccess.WRITE)
	if file == null:
		push_error("Cannot write engine notices")
		quit(1)
		return
	file.store_string("Traversal Lab — Godot Engine notices\nEngine version: " + Engine.get_version_info()["string"] + "\n\n")
	file.store_string(Engine.get_license_text() + "\n\n")
	for component in Engine.get_copyright_info():
		file.store_string(str(component.get("name", "")) + "\n")
		for part in component.get("parts", []):
			for copyright in part.get("copyright", []):
				file.store_string("  " + str(copyright) + "\n")
			file.store_string("  License: " + str(part.get("license", "")) + "\n")
			for source in part.get("files", []):
				file.store_string("  " + str(source) + "\n")
		file.store_string("\n")
	var licenses := Engine.get_license_info()
	var names := licenses.keys()
	names.sort()
	for name in names:
		file.store_string("\n===== " + str(name) + " =====\n" + str(licenses[name]) + "\n")
	file.close()
	print("TRAVERSAL_ENGINE_NOTICES_OK")
	quit(0)
