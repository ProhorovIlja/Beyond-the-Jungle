extends RefCounted
## Diagnostic spawn search; not original level spawn data.
static func find_ground(space: PhysicsDirectSpaceState3D) -> Dictionary:
	var offsets: Array[Vector2] = [Vector2.ZERO, Vector2(2,0), Vector2(-2,0), Vector2(0,2), Vector2(0,-2), Vector2(4,0), Vector2(-4,0), Vector2(0,4), Vector2(0,-4)]
	for radius in [8, 16, 32, 64, 96, 128, 160]:
		for direction in [Vector2.RIGHT, Vector2.LEFT, Vector2.UP, Vector2.DOWN]:
			offsets.append(direction * radius)
	for offset in offsets:
		var query := PhysicsRayQueryParameters3D.create(Vector3(offset.x,500,offset.y), Vector3(offset.x,-500,offset.y))
		var hit := space.intersect_ray(query)
		if not hit.is_empty() and hit.normal.dot(Vector3.UP) >= cos(deg_to_rad(30.0)):
			if _stable_footprint(space, hit.position):
				return hit
	return {}

# Conservative diagnostic clearance, not a recovered original spawn rule.
static func _stable_footprint(space: PhysicsDirectSpaceState3D, center: Vector3) -> bool:
	for x in [-3.5, -2.0, -0.5, 0.0, 0.5, 2.0, 3.5]:
		for z in [-3.5, -2.0, -0.5, 0.0, 0.5, 2.0, 3.5]:
			var point := center + Vector3(x, 0, z)
			var query := PhysicsRayQueryParameters3D.create(point + Vector3.UP * 1.0, point - Vector3.UP * 1.0)
			var hit := space.intersect_ray(query)
			if hit.is_empty() or hit.normal.dot(Vector3.UP) < cos(deg_to_rad(30.0)):
				return false
	return true
