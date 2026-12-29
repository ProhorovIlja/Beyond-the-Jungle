extends CharacterBody3D
## Experimental retail root motion consumer. Coordinate calibration is supplied
## explicitly by the caller; no retail timing or axis assumptions are implicit.

func apply_horizontal_frame(session: Object, heading: int, scale_raw: int,
		relative: bool, raw_x_axis: Vector3, raw_z_axis: Vector3) -> Dictionary:
	if not is_instance_valid(session) or not session.has_method("animation_horizontal_motion"):
		return {"ok": false}
	if not raw_x_axis.is_finite() or not raw_z_axis.is_finite():
		return {"ok": false}
	if raw_x_axis.y != 0.0 or raw_z_axis.y != 0.0:
		return {"ok": false}
	if raw_x_axis.length_squared() == 0.0 or raw_z_axis.length_squared() == 0.0:
		return {"ok": false}
	if absf(raw_x_axis.normalized().dot(raw_z_axis.normalized())) > 0.0001:
		return {"ok": false}
	var raw: PackedInt32Array = session.animation_horizontal_motion(heading, scale_raw, relative)
	if raw.size() != 2:
		return {"ok": false}
	var requested := raw_x_axis * float(raw[0]) + raw_z_axis * float(raw[1])
	if not requested.is_finite():
		return {"ok": false}
	var before := global_position
	var collision: KinematicCollision3D = null
	if not requested.is_zero_approx():
		collision = move_and_collide(requested)
	return {"ok": true, "requested": requested,
		"applied": global_position - before, "blocked": collision != null}

## Consume exactly one animation frame per caller-controlled animation tick.
## Collision does not prevent animation progression.
func advance_retail_frame(session: Object, heading: int, scale_raw: int,
		relative: bool, raw_x_axis: Vector3, raw_z_axis: Vector3) -> Dictionary:
	if not is_instance_valid(session) or not session.has_method("advance_animation") or not session.has_method("animation_frame_index"):
		return {"ok": false}
	var frame_before: int = session.animation_frame_index()
	if frame_before < 0:
		return {"ok": false}
	var result := apply_horizontal_frame(session, heading, scale_raw, relative, raw_x_axis, raw_z_axis)
	if not result.ok:
		return result
	result["frame_before"] = frame_before
	result["advanced"] = session.advance_animation(1)
	result["frame_after"] = session.animation_frame_index()
	return result
