import "nodebench" for Node3D, Vector3, Camera, Input, Log, World, Physics

class PhysicsDemo is Node3D {
	construct new(id) {
		super(id)
		_camera = null
		_player = null
		_marker = null
		_balls = []
		_crates = []
		_started = false
		_launch_t = 2.2
		_jump_t = 0.0
		_log_t = 0.0
		_impulses = 0
	}

	init() {
		_camera = find_node("Camera")
		_player = find_node("Player")
		_marker = find_node("RayMarker")

		var ball = find_node("BallA")
		if (ball != null) { _balls.add(ball) }
		ball = find_node("BallB")
		if (ball != null) { _balls.add(ball) }
		ball = find_node("BallC")
		if (ball != null) { _balls.add(ball) }

		var crate = find_node("CrateA")
		if (crate != null) { _crates.add(crate) }
		crate = find_node("CrateB")
		if (crate != null) { _crates.add(crate) }

		if (_camera != null) { Camera.use(_camera.id) }
		World.set_sky(8, 14, 28, 22, 34, 54)
		World.set_fog(6.0, 28.0, 12, 20, 36)
		World.set_light(0.5, 0.8, 0.4, 1.0, 0.96, 0.88)
		World.set_fog_enabled(true)
		Log.info("physics demo: wasd move, space jump, f impulse")
	}

	update(dt) {
		if (!_started) {
			_started = true
			if (_balls.count > 0) { Physics.velocity(_balls[0].id, 2.2, 0.0, -0.6) }
			if (_balls.count > 1) { Physics.velocity(_balls[1].id, -1.8, 0.0, 0.4) }
			if (_crates.count > 0) { Physics.velocity(_crates[0].id, 0.8, 0.0, 1.0) }
		}

		var vx = 0.0
		var vz = 0.0
		if (Input.is_pressed("left")) { vx = vx - 4.5 }
		if (Input.is_pressed("right")) { vx = vx + 4.5 }
		if (Input.is_pressed("forward")) { vz = vz - 4.5 }
		if (Input.is_pressed("backward")) { vz = vz + 4.5 }

		if (Input.was_pressed("jump")) { _jump_t = 0.35 }
		var jump_v = 0.0
		if (_jump_t > 0.0) {
			jump_v = 6.0
			_jump_t = _jump_t - dt
		}

		if (_player != null) {
			Physics.move_and_slide(_player.id, vx, jump_v, vz, dt)

			var p = _player.position
			var hit = Physics.raycast(p.x + 1.5, p.y + 5.0, p.z, 0.0, -1.0, 0.0, 12.0)
			if (hit != null && _marker != null) {
				_marker.position = Vector3.new(hit[2], hit[3] + 0.08, hit[4])
			}
		}

		_launch_t = _launch_t + dt
		if (_launch_t >= 2.5 || Input.was_pressed("impulse")) {
			_launch_t = 0.0
			var side = _impulses % 2 == 0 ? 1.0 : -1.0
			for (ball in _balls) {
				Physics.impulse(ball.id, side * 0.8, 3.5, -side * 0.5)
			}
			for (crate in _crates) {
				Physics.impulse(crate.id, -side * 1.2, 2.5, side * 0.6)
			}
			_impulses = _impulses + 1
		}

		_log_t = _log_t - dt
		if (_log_t <= 0.0) {
			var character_count = 0
			if (_player != null) { character_count = 1 }
			Log.info("physics demo: rigid=%(_balls.count + _crates.count) character=%(character_count) impulses=%(_impulses)")
			_log_t = 5.0
		}
	}
}
