import "nodebench" for Node3D, Vector3, Input, Log, Physics, Camera, Audio

class CarController is Node3D {
	construct new(id) {
		super(id)
		_speed = 0
		_steer = 0
		_yaw = 0
		_grounded = false
		_ground_normal = Vector3.new(0, 1, 0)
		_cam = null
		_cam_offset = Vector3.new(0, 3.5, -7.0)
		_cam_look = Vector3.new(0, 1.0, 6.0)
	}

	init() {
		// find camera child (optional)
		_cam = find_child("Camera")
	}

	update(dt) {
		// clamp dt to avoid physics blowups on long frames
		if (dt > 0.05) { dt = 0.05 }

		// input
		var throttle = 0
		if (Input.is_pressed("forward"))  { throttle = throttle + 1 }
		if (Input.is_pressed("backward")) { throttle = throttle - 1 }

		var steer_in = 0
		if (Input.is_pressed("left"))  { steer_in = steer_in - 1 }
		if (Input.is_pressed("right")) { steer_in = steer_in + 1 }

		// ground check via raycast straight down
		var wp = world_position
		var hit = Physics.raycast(wp.x, wp.y, wp.z, 0, -1, 0, 1.5)
		_grounded = (hit != null)
		if (_grounded) {
			_ground_normal = approxNormal(wp)
		}

		// longitudinal speed
		var accel = 18.0
		var brake = 30.0
		var drag  = 2.5
		var max_speed = 22.0
		var max_reverse = -8.0

		if (throttle > 0) {
			_speed = _speed + accel * dt
		} else if (throttle < 0) {
			// brake if moving forward, else reverse
			if (_speed > 0.1) {
				_speed = _speed - brake * dt
			} else {
				_speed = _speed - accel * 0.6 * dt
			}
		} else {
			// coast / drag
			if (_speed > 0) {
				_speed = _speed - drag * dt
				if (_speed < 0) { _speed = 0 }
			} else if (_speed < 0) {
				_speed = _speed + drag * dt
				if (_speed > 0) { _speed = 0 }
			}
		}

		if (_speed > max_speed)  { _speed = max_speed }
		if (_speed < max_reverse) { _speed = max_reverse }

		// steering (speed-dependent)
		var steer_rate = 2.2
		var speed_factor = 1.0
		var abs_speed = _speed
		if (abs_speed < 0) { abs_speed = -abs_speed }
		// less steering at high speed, more at low speed
		if (abs_speed > 1.0) {
			speed_factor = 1.0 / (1.0 + abs_speed * 0.06)
		}
		_steer = steer_in * steer_rate * speed_factor

		// only turn when moving
		if (abs_speed > 0.05) {
			_yaw = _yaw + _steer * dt
		}

		// apply rotation (yaw only)
		var rot = rotation
		rot.x = 0
		rot.y = _yaw
		rot.z = 0

		// sin/cos of yaw via polynomial approximation
		var c = cosApprox(_yaw)
		var s = sinApprox(_yaw)

		var vx = s * _speed
		var vz = c * _speed
		var vy = 0

		// gravity when airborne
		if (!_grounded) {
			vy = -20.0 * dt
		}

		// move
		Physics.move_and_slide(id, vx, vy, vz, dt)

		// camera follow
		if (_cam != null) {
			var cw = world_position
			var fwd_x = s
			var fwd_z = c
			var cam_x = cw.x - fwd_x * 7.0
			var cam_z = cw.z - fwd_z * 7.0
			var cam_y = cw.y + 3.5
			_cam.position = Vector3.new(cam_x, cam_y, cam_z)
			_cam.look_at(cw.x, cw.y + 1.0, cw.z)
			Camera.use(_cam.id)
		}
	}

	// sin approximation (range-reduced, Taylor 7th order)
	sinApprox(x) {
		var two_pi = 6.2831853
		var i = 0
		while (i < 64) {
			if (x > 3.14159265)  { x = x - two_pi }
			if (x < -3.14159265) { x = x + two_pi }
			i = i + 1
		}
		var x2 = x * x
		return x * (1.0 - x2 / 6.0 + x2 * x2 / 120.0 - x2 * x2 * x2 / 5040.0)
	}

	// cos approximation (range-reduced, Taylor 6th order)
	cosApprox(x) {
		var two_pi = 6.2831853
		var i = 0
		while (i < 64) {
			if (x > 3.14159265)  { x = x - two_pi }
			if (x < -3.14159265) { x = x + two_pi }
			i = i + 1
		}
		var x2 = x * x
		return 1.0 - x2 / 2.0 + x2 * x2 / 24.0 - x2 * x2 * x2 / 720.0
	}

	// approximate ground normal by sampling 4 downward rays
	approxNormal(wp) {
		var d = 0.6
		var h = 1.2
		var hit_l = Physics.raycast(wp.x - d, wp.y, wp.z, 0, -1, 0, h)
		var hit_r = Physics.raycast(wp.x + d, wp.y, wp.z, 0, -1, 0, h)
		var hit_f = Physics.raycast(wp.x, wp.y, wp.z + d, 0, -1, 0, h)
		var hit_b = Physics.raycast(wp.x, wp.y, wp.z - d, 0, -1, 0, h)

		// hit y value is at index 4
		var nl = 0
		var nr = 0
		var nf = 0
		var nb = 0
		if (hit_l != null) { nl = hit_l[4] }
		if (hit_r != null) { nr = hit_r[4] }
		if (hit_f != null) { nf = hit_f[4] }
		if (hit_b != null) { nb = hit_b[4] }

		var dx = (nr - nl) / (2.0 * d)
		var dz = (nf - nb) / (2.0 * d)
		var l2 = dx * dx + 1.0 + dz * dz
		var len = sqrtApprox(l2)
		return Vector3.new(-dx / len, 1.0 / len, -dz / len)
	}

	// sqrt via Newton iteration (fixed count)
	sqrtApprox(v) {
		if (v <= 0) {
			return 0
		}
		var g = v
		var i = 0
		while (i < 8) {
			g = 0.5 * (g + v / g)
			i = i + 1
		}
		return g
	}
}