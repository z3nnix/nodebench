import "nodebench" for Node3D, Vector3, Log

class PhysicsPlayer is Node3D {
	construct new(id) {
		super(id)
		_mesh = null
		_flash = 0.0
		_log_t = 0.0
	}

	init() {
		_mesh = find_child("PlayerMesh")
		if (_mesh != null) { _mesh.tint = Vector3.new(0.25, 0.9, 1.0) }
	}

	update(dt) {
		if (_flash > 0.0) {
			_flash = _flash - dt
			if (_flash <= 0.0 && _mesh != null) { _mesh.tint = Vector3.new(0.25, 0.9, 1.0) }
		}

		if (_log_t > 0.0) { _log_t = _log_t - dt }
	}

	on_collision(other) {
		if (_mesh != null) { _mesh.tint = Vector3.new(1.0, 0.8, 0.2) }
		_flash = 0.18

		if (_log_t <= 0.0) {
			Log.info("physics demo: player hit %(other.name)")
			_log_t = 0.6
		}
	}
}
