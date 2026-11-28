# Scripting

## Script setup

A `.tscn` node stores one `WrenScript` resource. Add the resource as an ext resource, then set `script = ExtResource("<id>")` on the node.

The script file defines a class that inherits `Node3D`. The engine uses the first `class <Name> is Node3D` in the file. It creates one instance with `new(id)`, where `id` is the node id.

The engine attaches scripts while it loads the scene. After all attachments, it calls `init()` on every instance. A scene reset calls `init()` again on the existing instances.

```wren
import "nodebench" for Node3D, Vector3, Camera, Input, Log

class Player is Node3D {
	construct new(id) {
		super(id)
		_mesh = null
	}

	init() {
		_mesh = find_child("PlayerMesh")
		if (_mesh != null) { _mesh.tint = Vector3.new(1.0, 0.8, 0.2) }
	}

	update(dt) {
		if (Input.was_pressed("jump")) { Log.info("jump") }
	}

	on_collision(other) {
		Log.info("hit %(other.name)")
	}
}
```

## Callbacks

All callbacks are optional. `Node3D` defines each callback as an empty method.

| Callback | Call condition |
| --- | --- |
| `init()` | After the engine attaches all scripts. Also after a scene reset. |
| `update(dt)` | Every frame in game mode while the engine is not paused. `dt` is seconds. |
| `on_input(action)` | In game mode, once for each action pressed in that frame. The engine calls this callback while paused. Every script instance receives it. |
| `on_collision(other)` | In game mode while the engine is not paused, once for each collision event. Only the two nodes in the event receive it. `other` is a `Node3D` wrapper of the other node. |

## API

Import the builtin classes from `nodebench`:

```wren
import "nodebench" for Node3D, Vector3, Camera, Input, Log, Audio, World, Physics, Events
```

### Node3D

| Member | Result | Effect |
| --- | --- | --- |
| `id` | Number | Node id. |
| `name` | String | Node name. |
| `position` | Vector3 | Local position. Writes update the node. |
| `rotation` | Vector3 | Local rotation. Writes update the node. |
| `scale` | Vector3 | Local scale. Writes update the node. |
| `world_position` | Vector3 | New vector with the current world position. |
| `visible` | Bool | Visibility. Writes update the node. |
| `tint` | Vector3 | Color multiplier. Writes update the node. |
| `look_at(x, y, z)` | none | Turn the node toward a world point. |
| `parent` | Node3D or null | Parent node. |
| `children` | List | Direct child nodes. |
| `add_child(child)` | Bool | Make this node the parent of `child`. |
| `remove_child(child)` | Bool | Clear the parent of `child` when this node is its parent. |
| `find_child(name)` | Node3D or null | Find a direct child by name. |
| `find_node(path)` | Node3D or null | Find a node by scene path. |
| `find_parent(name)` | Node3D or null | Find an ancestor by name. |

The getters for `position`, `rotation`, `scale`, and `tint` return vectors bound to the node. Their `x`, `y`, and `z` setters update the node. `world_position` returns a detached vector.

### Vector3

| Member | Result | Effect |
| --- | --- | --- |
| `Vector3.new(x, y, z)` | Vector3 | Create a detached vector. |
| `x`, `y`, `z` | Number | Component value. Writes update a bound vector. |

### Camera

Camera methods are static and take a node id.

| Method | Result | Effect |
| --- | --- | --- |
| `Camera.target(id)` | Vector3 | Camera target. |
| `Camera.set_target(id, value)` | none | Set the camera target. |
| `Camera.set_up(id, value)` | none | Set the camera up vector. |
| `Camera.set_fov(id, value)` | none | Set the field of view. |
| `Camera.set_near(id, value)` | none | Set the near plane. |
| `Camera.set_far(id, value)` | none | Set the far plane. |
| `Camera.use(id)` | none | Make this camera active. |

### Input

Input methods are static.

| Method | Result | Effect |
| --- | --- | --- |
| `Input.is_pressed(name)` | Bool | True while the action is held. |
| `Input.was_pressed(name)` | Bool | True on the frame the action starts. |
| `Input.mouse_dx()` | Number | Horizontal mouse delta for the frame. |
| `Input.mouse_dy()` | Number | Vertical mouse delta for the frame. |
| `Input.mouse_captured()` | Bool | True when the engine captures the mouse. |
| `Input.set_mouse_captured(captured)` | none | Set mouse capture. |

### Audio

Audio methods are static.

| Method | Result | Effect |
| --- | --- | --- |
| `Audio.play(name)` | none | Play a sound. |
| `Audio.loop(name, volume)` | none | Play a sound in a loop. |
| `Audio.stop(name)` | none | Stop a sound. |
| `Audio.set_volume(name, volume)` | none | Set the volume of a sound. |
| `Audio.stop_all()` | none | Stop all sounds. |

### World

World methods are static.

| Method | Result | Effect |
| --- | --- | --- |
| `World.set_fog(near, far, r, g, b)` | none | Set the fog range and color. |
| `World.set_sky(top_r, top_g, top_b, bottom_r, bottom_g, bottom_b)` | none | Set the sky gradient colors. |
| `World.set_light(x, y, z, r, g, b)` | none | Set the light direction and color. |
| `World.set_affine(value)` | none | Set the affine strength from 0 to 1. |
| `World.set_dither(value)` | none | Set dithering. |
| `World.set_fog_enabled(value)` | none | Enable or disable fog. |
| `World.time()` | Number | Engine time in seconds. |

### Physics

Physics methods are static. Node methods take a node id.

| Method | Result | Effect |
| --- | --- | --- |
| `Physics.move(id, dx, dy, dz, radius)` | Bool | Move a node with sphere collision. |
| `Physics.impulse(id, x, y, z)` | Bool | Apply an impulse to a physics body. |
| `Physics.velocity(id, x, y, z)` | Bool | Set the velocity of a physics body. |
| `Physics.move_and_slide(id, x, y, z, dt)` | Bool | Move a character body with velocity and `dt`. |
| `Physics.raycast(ox, oy, oz, dx, dy, dz, max)` | List or null | Return `[entity, distance, x, y, z]`, or null on no hit. `entity` is a node id. |

### Log

Log methods are static.

| Method | Result | Effect |
| --- | --- | --- |
| `Log.info(message)` | none | Write an info message. |
| `Log.warn(message)` | none | Write a warning. |
| `Log.error(message)` | none | Write an error. |

### Events

Events is a minimal in-process script bus.

| Method | Result | Effect |
| --- | --- | --- |
| `Events.on(name, fn)` | none | Register handler for `name`. |
| `Events.off(name, fn)` | none | Remove matching handler. |
| `Events.emit(name, data)` | none | Call handlers with `data`. |
| `Events.clear()` | none | Clear all handlers. Engine also clears handlers during script init. |

## Imports

`import "nodebench"` loads the builtin module. The engine resolves other module names in this order:

- A name with `/` or `.` is read as given from the asset database. If that read fails, the engine appends `.wren` and reads again. A `res://` prefix is accepted.
- A name without `/` or `.` is read as `scene_dir/<name>.wren`, `scene_dir/scripts/<name>.wren`, `project_dir/scripts/<name>.wren`, `assets/<name>.wren`, then `<name>.wren`.

`scene_dir` is the directory part of the configured scene path. `project_dir` is its parent directory. Path-like imports also try `scene_dir/<name>` and `project_dir/<name>`. Imports do not resolve relative to the importing script.

## Constraints

- The engine stores one script per node.
- `Events` is a minimal process-local bus, not a full signal/object connection system.
- The engine reads Wren files when it loads a scene. It has no script hot reload.
- The engine has no scene groups, tags, or custom script properties.
