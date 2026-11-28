class KulaUtil {
	static clamp(v, lo, hi) {
		if (v < lo) {
			return lo
		}

		if (v > hi) {
			return hi
		}

		return v
	}

	static lerp(a, b, t) {
		return a + (b - a) * t
	}

	static lerp_angle(a, b, t) {
		var d = b - a
		while (d > Num.pi) {
			d = d - Num.pi * 2
		}

		while (d < -Num.pi) {
			d = d + Num.pi * 2
		}

		return a + d * t
	}

	static key(x, z) {
		return "%(x.floor),%(z.floor)"
	}

	static dir_vec(dir) {
		if (dir == 0) {
			return [0, -1]
		}

		if (dir == 1) {
			return [1, 0]
		}

		if (dir == 2) {
			return [0, 1]
		}

		return [-1, 0]
	}

	static yaw_for_dir(dir) {
		return dir * Num.pi / 2
	}
}
