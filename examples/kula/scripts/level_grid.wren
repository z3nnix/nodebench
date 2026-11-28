import "nodebench" for Log
import "scripts/util" for KulaUtil

class KulaLevelGrid {
	construct new() {
		_tiles = {}
		_pickups = {}
		_keys_needed = 0
	}

	tiles { _tiles }
	pickups { _pickups }
	keys_needed { _keys_needed }

	rebuild(root) {
		_tiles = {}
		_pickups = {}
		_keys_needed = 0

		for (child in root.children) {
			var n = child.name
			if (n.startsWith("T_")) {
				register_tile(child)
			}

			if (n.startsWith("K_") || n.startsWith("C_")) {
				register_pickup(child)
			}
		}
	}

	register_tile(child) {
		var p = child.position
		var gx = (p.x + 0.5).floor
		var gz = (p.z + 0.5).floor
		var kind = "tile"

		if (child.name.indexOf("_spike") >= 0) {
			kind = "spike"
		}

		if (child.name.indexOf("_exit") >= 0) {
			kind = "exit"
		}

		_tiles[KulaUtil.key(gx, gz)] = kind
	}

	register_pickup(child) {
		if (!child.visible) {
			return
		}

		var p = child.position
		var gx = (p.x + 0.5).floor
		var gz = (p.z + 0.5).floor
		if (child.name.startsWith("K_")) {
			_keys_needed = _keys_needed + 1
		}

		_pickups[KulaUtil.key(gx, gz)] = child
	}

	can_enter(x, z) {
		return _tiles.containsKey(KulaUtil.key(x, z))
	}

	tile_kind(x, z) {
		var k = KulaUtil.key(x, z)
		if (!_tiles.containsKey(k)) {
			return "void"
		}

		return _tiles[k]
	}

	collect_at(x, z, game) {
		var k = KulaUtil.key(x, z)
		if (!_pickups.containsKey(k)) {
			return
		}

		var node = _pickups[k]
		if (node == null || !node.visible) {
			_pickups.remove(k)
			return
		}

		node.visible = false
		if (node.name.startsWith("K_")) {
			game.collect_key()
			Log.info("kula: key %(game.keys)/%(_keys_needed)")
		} else {
			game.collect_coin()
		}

		_pickups.remove(k)
	}
}
