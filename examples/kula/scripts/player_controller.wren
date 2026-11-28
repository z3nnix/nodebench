import "nodebench" for Input, Audio
import "scripts/util" for KulaUtil

class KulaPlayerController {
	construct new(player, grid, game) {
		_player = player
		_grid = grid
		_game = game
		_gx = 0
		_gz = 0
		_tx = 0
		_tz = 0
		_move_t = 1.0
		_move_dur = 0.16
		_jump_t = 1.0
		_jump_dur = 0.24
		_dir = 0
		_turn_t = 1.0
		_turn_dur = 0.12
		_turn_from = 0.0
		_turn_to = 0.0
		_cam_yaw = 0.0
		_roll_x = 0.0
		_roll_z = 0.0
	}

	dir { _dir }
	cam_yaw { _cam_yaw }

	init() {
		if (_player == null) {
			return
		}

		var p = _player.position
		_gx = (p.x + 0.5).floor
		_gz = (p.z + 0.5).floor
		_tx = _gx
		_tz = _gz
		_cam_yaw = KulaUtil.yaw_for_dir(_dir)
		_turn_from = _cam_yaw
		_turn_to = _cam_yaw
		sync_player()
	}

	is_busy() {
		return _move_t < 1.0 || _jump_t < 1.0 || _turn_t < 1.0
	}

	update(dt) {
		if (Input.was_pressed("left")) {
			turn_left()
		}

		if (Input.was_pressed("right")) {
			turn_right()
		}

		if (_move_t >= 1.0 && _jump_t >= 1.0 && _turn_t >= 1.0) {
			var jump = Input.is_pressed("jump")
			if (Input.is_pressed("forward")) {
				try_move(1, jump)
			} else if (Input.is_pressed("backward")) {
				try_move(-1, jump)
			}
		}

		update_turn(dt)
		update_move(dt)
		update_jump(dt)
		sync_player()
	}

	turn_left() {
		if (is_busy() || !_game.can_control()) {
			return
		}

		start_turn((_dir + 3) % 4)
	}

	turn_right() {
		if (is_busy() || !_game.can_control()) {
			return
		}

		start_turn((_dir + 1) % 4)
	}

	start_turn(ndir) {
		if (ndir == _dir) {
			return
		}

		_turn_from = _cam_yaw
		_dir = ndir
		_turn_to = KulaUtil.lerp_angle(_turn_from, KulaUtil.yaw_for_dir(_dir), 1.0)
		_turn_t = 0.0
	}

	try_move(forward_sign, jump) {
		if (is_busy() || !_game.can_control()) {
			return
		}

		var v = KulaUtil.dir_vec(_dir)
		var dx = v[0] * forward_sign
		var dz = v[1] * forward_sign
		var steps = 1
		if (jump) {
			steps = 2
		}

		var nx = _tx + dx * steps
		var nz = _tz + dz * steps
		if (!_grid.can_enter(nx, nz)) {
			if (jump) {
				Audio.play("jump")
			}

			return
		}

		_gx = _tx
		_gz = _tz
		_tx = nx
		_tz = nz
		_move_t = 0.0
		if (jump) {
			_jump_t = 0.0
			Audio.play("jump")
		} else {
			_jump_t = 1.0
		}
	}

	update_turn(dt) {
		if (_turn_t < 1.0) {
			_turn_t = _turn_t + dt / _turn_dur
			if (_turn_t >= 1.0) {
				_turn_t = 1.0
				_cam_yaw = KulaUtil.yaw_for_dir(_dir)
			} else {
				_cam_yaw = KulaUtil.lerp_angle(_turn_from, _turn_to, _turn_t)
			}

			return
		}

		_cam_yaw = KulaUtil.yaw_for_dir(_dir)
	}

	update_move(dt) {
		if (_move_t >= 1.0) {
			return
		}

		_move_t = _move_t + dt / _move_dur
		var step = dt / _move_dur
		var dx = _tx - _gx
		var dz = _tz - _gz
		_roll_x = _roll_x + dz * step * Num.pi / 2
		_roll_z = _roll_z - dx * step * Num.pi / 2
		if (_move_t >= 1.0) {
			_move_t = 1.0
			_gx = _tx
			_gz = _tz
			_game.on_player_step(_gx, _gz)
		}
	}

	update_jump(dt) {
		if (_jump_t >= 1.0) {
			return
		}

		_jump_t = _jump_t + dt / _jump_dur
		if (_jump_t >= 1.0) {
			_jump_t = 1.0
		}
	}

	sync_player() {
		if (_player == null) {
			return
		}

		var p = _player.position
		var t = _move_t
		if (t > 1.0) {
			t = 1.0
		}

		p.x = _gx + (_tx - _gx) * t
		p.z = _gz + (_tz - _gz) * t
		if (_jump_t < 1.0) {
			var jt = _jump_t
			p.y = 0.75 + (1.0 - (jt * 2 - 1) * (jt * 2 - 1)) * 0.9
		} else {
			p.y = 0.75
		}

		_player.position = p

		var r = _player.rotation
		r.x = _roll_x
		r.z = _roll_z
		_player.rotation = r
		_grid.collect_at(p.x, p.z, _game)
	}
}
