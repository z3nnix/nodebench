import "nodebench" for Camera, Vector3

class KulaCameraRig {
	construct new(camera) {
		_camera = camera
	}

	init() {
		if (_camera != null) {
			Camera.use(_camera.id)
		}
	}

	update(player, cam_yaw) {
		if (_camera == null || player == null) {
			return
		}

		var p = player.position
		var dist = 3.2
		var height = 2.1
		var look_ahead = 1.4
		var fx = cam_yaw.sin
		var fz = -cam_yaw.cos
		var cam = _camera.position
		cam.x = p.x - fx * dist
		cam.y = p.y + height
		cam.z = p.z - fz * dist
		_camera.position = cam
		Camera.set_target(_camera.id, Vector3.new(p.x + fx * look_ahead, p.y + 0.35, p.z + fz * look_ahead))
	}
}
