import "nodebench" for Node3D, Camera, Audio, Log, World
import "scripts/level_grid" for KulaLevelGrid
import "scripts/player_controller" for KulaPlayerController
import "scripts/camera_rig" for KulaCameraRig

class KulaGame is Node3D {
	construct new(id) {
		super(id)
		_player = null
		_grid = KulaLevelGrid.new()
		_controller = null
		_camera = null
		_score = 0
		_keys = 0
		_dead = false
		_won = false
		_time = 90.0
		_ambient = false
	}

	keys { _keys }

	init() {
		_player = find_node("Player")
		_camera = KulaCameraRig.new(find_node("Camera"))
		_controller = KulaPlayerController.new(_player, _grid, this)
		_camera.init()

		World.set_fog(6.0, 35.0, 20, 30, 55)
		World.set_sky(30, 50, 90, 80, 130, 180)
		World.set_light(0.4, 0.8, 0.5, 1.0, 0.95, 0.9)
		World.set_affine(1.0)
		World.set_dither(true)
		World.set_fog_enabled(true)

		_grid.rebuild(this)
		_controller.init()
		_camera.update(_player, _controller.cam_yaw)

		if (!_ambient) {
			Audio.loop("ambient", 0.18)
			_ambient = true
		}

		Log.info("kula: ready keys=%(_grid.keys_needed)")
	}

	can_control() {
		return !_dead && !_won
	}

	collect_key() {
		_keys = _keys + 1
		_score = _score + 1000
		Audio.play("pickup")
	}

	collect_coin() {
		_score = _score + 250
		Audio.play("pickup")
	}

	on_player_step(x, z) {
		_grid.collect_at(x, z, this)
		var kind = _grid.tile_kind(x, z)
		if (kind == "spike") {
			_dead = true
			Audio.play("death")
			Log.warn("kula: died")
			return
		}

		if (kind == "exit") {
			if (_keys >= _grid.keys_needed) {
				_won = true
				Audio.play("win")
				Log.info("kula: complete score=%(_score)")
			} else {
				Log.info("kula: exit locked %(_keys)/%(_grid.keys_needed)")
			}
		}
	}

	update(dt) {
		if (_dead || _won) {
			_camera.update(_player, _controller.cam_yaw)
			if (_won) {
				World.set_light(0.3, 0.9, 0.4, 0.8, 1.0, 0.8)
			}

			return
		}

		_time = _time - dt
		if (_time <= 0) {
			_time = 0
			_dead = true
			Log.warn("kula: time out")
			Audio.play("death")
			return
		}

		_controller.update(dt)
		_camera.update(_player, _controller.cam_yaw)
	}
}
