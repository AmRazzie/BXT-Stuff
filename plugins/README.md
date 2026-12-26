# Plugins for Bunnymod XT

## Using plugins

1. Make a folder called `bxt_plugins` next to `BunnymodXT-Plugin.dll` (or `libBunnymodXT.so` on Linux).
2. Copy the plugin's folder into it, for example `bxt_plugins/tankfird/main.lua`.
3. Run `bxt_plugins_enable 1` in the console. You only need to do this once.

| Command | What it does |
| --- | --- |
| `bxt_plugins_enable 1` | Turns plugins on and loads the plugins in the folder, except for the ones you have unloaded. They are off by default. |
| `bxt_plugins_enable 0` | Unloads everything and turns plugins off. |
| `bxt_plugin_load <name>` | Loads one plugin, or reloads it after a change to its files. It stays loaded until you unload it. |
| `bxt_plugin_unload <name>` | Unloads one plugin. It stays unloaded until you load it again. |
| `bxt_plugin_reset <name>` | Sets all variables of one plugin to their default values. |
| `bxt_plugin_load all`, `bxt_plugin_unload all`, `bxt_plugin_reset all` | Do the same for all plugins in the folder. Loading also brings back the ones you have unloaded. |
| `bxt_plugin_list` | Shows the plugins, whether they are loaded, and their errors. |

All of this is remembered after restarting the game, in `bxt_plugins/settings.json`. New plugins in the folder are loaded the next time the game starts. If a plugin crashes the game at startup and you can't turn it off, delete its folder or `settings.json`.

The variables of the plugins are remembered too. The ones that aren't at their default values are in `settings.json` in the folder of each plugin, so keep that file when you update a plugin. Values from your config files are applied after it.

Plugins work with `sv_cheats 0`. Demos record which plugins were loaded. **Only use plugins from people you trust**, especially native ones, which can do anything on your computer.

If two plugins use the same command or variable, only one of them can be loaded. The console then asks which one to disable, and you answer by typing `1` or `2`:

```
PLUGIN CONFLICT: first and second both use bxt_something, so only one of them can be loaded.
Type a number to choose which plugin to disable:
  1 - disable first (loaded now)
  2 - disable second (not loaded now)
```

The question is repeated when a map loads and in `bxt_plugin_list`. `bxt_plugin_load` brings back a disabled plugin.

Included here:

- `speed-meter`: a small example to start from.
- `tankfird`: the features from Tankfird's version of Bunnymod XT.
- `hlinspect`: shows monster schedules, routes, sounds, scripted sequences and nodes. A port of HLInspect, under the GNU GPL version 3.
- `strafe-guide`: shows whether you strafe too slow or too fast, the timing of your jumps and scrolling, and the time you lose.
- `native-example`: the speed meter as a native plugin, which has to be compiled first.

## Writing a script

A plugin is a folder with `main.lua`, written in [Luau](https://luau.org). The name of the folder can have letters, digits, `-` and `_`. Edit the file, run `bxt_plugin_load <name>`, and the change is in the game.

```lua
local enabled = bxt.cvar("bxt_my_plugin_enabled", "1")

bxt.on("hud", function(hud)
	if enabled:bool() then
		local velocity = bxt.player().velocity
		hud:text(10, 200, string.format("%.1f", math.sqrt(velocity.x ^ 2 + velocity.y ^ 2)))
	end
end)
```

Commands and variables have the same name in the console as in the script, so features from other versions of Bunnymod XT can keep their names. A plugin can't use the names of the game's or Bunnymod XT's own commands and variables: it isn't loaded, and the console shows the name.

If a script has an error, it's unloaded, and the console shows the file and the line. The same happens if one call takes longer than 250 ms, or if the script uses more than 64 MB of memory. Scripts can't start programs, and the only files they can write are text files in their own folder.

The optional `plugin.json` has text for `bxt_plugin_list`. `api` is the lowest plugin API version the plugin needs, currently `4`:

```json
{ "version": "1.0", "author": "You", "description": "What it does.", "api": 1 }
```

### Basics

Positions, velocities and angles are Luau [vectors](https://luau.org/library#vector-library): `vector.create(x, y, z)`, `v.x`, `a + b`, `vector.magnitude(v)`.

| Function | |
| --- | --- |
| `bxt.print(...)`, `print(...)` | Prints to the console. |
| `bxt.run(text)` | Runs a console command after the current ones. |
| `bxt.command(name, function(...))` | Adds a command. The function gets its arguments as strings. `"+name"` and `"-name"` also work. |
| `bxt.cvar(name, default)` | Adds a variable, which is remembered after restarting the game, with `:bool()`, `:number()`, `:int()`, `:string()` and `:set(value)`. |
| `bxt.getcvar(name)` | The value of any variable in the game as a string, or `nil`. |
| `bxt.append_text(name, text)` | Adds text to the end of `name.txt` in the plugin's folder. Needs API 2. |
| `bxt.date()` | The date and time of the computer, such as `2026-01-31 18:30:00`. Needs API 2. |
| `bxt.clock()` | Seconds, for measuring how long something takes. Unlike `bxt.time()` it also changes during a frame. Needs API 4. |
| `bxt.share(text)` | Lets the other scripts read the text. `nil` takes it back, and so does unloading the plugin. Needs API 4. |
| `bxt.shared(plugin)` | The text that another script shares, or `nil`. The name is the one of its folder. Needs API 4. |
| `require("file")` | Runs `file.lua` from the plugin's folder once and returns what it returned. |
| `bxt.time()`, `bxt.map()`, `bxt.build()` | Game time, map name, and engine build such as `6153`. |
| `bxt.timer()` | The BXT timer in seconds, and whether it's running. |
| `bxt.player()` | A table with `origin`, `velocity`, `viewangles`, `health`, `armor`, `waterlevel` and `accurate`. |
| `bxt.view()` | Position and angles of the camera. |
| `bxt.angle_vectors(angles)` | The forward, right and up vectors. |
| `bxt.plugin`, `bxt.system`, `bxt.api` | Name of the plugin's folder, `"windows"` or `"linux"`, and the plugin API version. |

### Events

`bxt.on(event, function)` calls the function when something happens:

| Event | |
| --- | --- |
| `"hud"` | Drawing the HUD. Gets `hud`. |
| `"world"` | Drawing the world. Gets `world`. |
| `"frame"` | Every frame, also in the menu. |
| `"map"` | The server has loaded a map. Gets its name. The entities don't exist yet. |
| `"timer"` | The BXT timer has changed. Gets `"start"`, `"stop"` or `"reset"`. |
| `"stuck"` | The player is stuck. `bxt.set_ground_entity(number)` works only here. |
| `"unload"` | The plugin is about to be unloaded. |

### Drawing

Colors are from 0 to 255. In the `"hud"` event:

| Function | |
| --- | --- |
| `hud:text(x, y, text [, r, g, b])` | Draws text and returns where it ends. The default color is `con_color`. |
| `hud:list(x, y, lines)` | Draws a list of lines, continuing in the next column at the bottom of the screen. |
| `hud:text_width(text)` | |
| `hud:place(x, y, offset, anchor)` | The position with strings like the ones in `bxt_hud_*_offset` and `bxt_hud_*_anchor`. |
| `hud.width`, `hud.height`, `hud.line_height` | |
| `bxt.to_screen(point)` | Where a point in the world is on the screen, or `nil` if it's behind the camera. |

In the `"world"` event:

| Function | |
| --- | --- |
| `world:color(r, g, b [, a])`, `world:line_width(width)` | |
| `world:mode(name)` | `"add"` (default), `"color"`, `"alpha"` or `"normal"`. |
| `world:line(from, to)` | |
| `world:lines(points)` | Many lines at once from an array of vectors, two for each line. Much faster than separate lines. |
| `world:triangles(points)` | |
| `world:box(corner, corner)`, `world:wirebox(corner, corner)` | |
| `world:pyramid(base, width, height)`, `world:sphere(center, radius)` | |

### Entities

These need a running server, so they return `nil` or an empty list in demos and on other servers.

| Function | |
| --- | --- |
| `bxt.entities([filter])` | An array of entities. The filter is a class name, or a table with any of `classname` (`"monster_*"` matches a prefix), `min`, `max`, `movetype`, `solid`, `not_solid` and `rotating`. It's faster than checking them in the script. |
| `bxt.entity(number)`, `bxt.player_entity()` | |
| `bxt.trace(from, to [, options])` | Options: `hull` (`"point"`, `"stand"`, `"duck"`, `"large"`), `entity` (use its size instead of a hull), `ignore` (the player by default), `ignore_monsters`, and `only` (just this entity, even if it's a trigger that isn't solid, needs API 4). Returns `fraction`, `endpos`, `normal`, `entity`, `all_solid`, `start_solid`, `in_open`, `in_water`, `plane_distance` and `hitgroup`. |
| `bxt.in_pvs(entity)` | Whether the entity's eyes are in the area potentially visible from the camera. |
| `bxt.move()` | The player movement state: `on_ground`, `count`, and `physents` with `index`, `name`, `info`, `active` and `entity`. |

Entities have the fields of `entvars_t`, such as `entity.classname`, `entity.origin`, `entity.health` or `entity.groundentity`, and also `index`, `valid`, `private_data` and `entvars`. Fields that aren't set are `nil`, and so are all fields after the entity is removed. Entities can't be changed from scripts.

### Memory

For debugging tools. Addresses differ between game versions, so check `bxt.build()`. Reading a wrong address returns `nil` and doesn't crash the game.

| Function | |
| --- | --- |
| `bxt.memory.read(address, size)` | A Luau [buffer](https://luau.org/library#buffer-library). |
| `bxt.memory.string(address [, max])` | |
| `bxt.memory.module(name)` | Address and size of `"engine"`, `"client"`, `"server"` or a file name. |
| `bxt.memory.find(module, "8B 44 ?? 04")` | |
| `bxt.memory.symbol(module, name)` | |
| `bxt.memory.world_graph()` | Address of the node graph. |
| `bxt.entity_from_address(address)` | |

## Writing a native plugin

For things that scripts can't do, a plugin can be a 32-bit library: `plugin.dll` for Windows, `plugin.so` for Linux. The interface is in [`bxt_plugin.h`](../BunnymodXT/plugins/bxt_plugin.h), and [`native-example`](native-example/plugin.cpp) is a complete plugin. A mistake in a native plugin can crash the game.

Native plugins can add features to the game without a new version of Bunnymod XT:

- `hook_bxt` puts the plugin's function in front of any function that Bunnymod XT hooks, such as `client:V_CalcRefdef` or `server:AddToFullPack`. The names are the ones in `HOOK_DECL` in the [modules](../BunnymodXT/modules). Bunnymod XT has already found these functions in each version of the game.
- `game_function` gives the game's own function. It returns `NULL` if the function isn't found in this version of the game, so check it before relying on a hook, and tell the player what doesn't work.
- `hook` is for other functions, which the plugin has to find itself with `find_pattern` or `symbol`.

The first two need API 3.

Libraries written in Go can't be unloaded, so the game has to be restarted to update them.
