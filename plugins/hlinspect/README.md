# HLInspect as a plugin

Shows what the monsters are doing and why. It's a port of [HLInspect](https://github.com/hobokenn/hlinspect). Copy this folder to `bxt_plugins` next to the Bunnymod XT library and run `bxt_plugins_enable 1`. It works with `sv_cheats 0`, and only shows things, without changing the game.

It works on Windows with Half-Life, Opposing Force, Deleted Scenes, Gunman Chronicles and mods that didn't change the monster code much. `hli_status` shows what was found in your version of the game. On your own server only, not in demos.

| Variable | What it shows |
| --- | --- |
| `hli_nodes 1` | The node graph. `hli_node_links 0` hides the links between the nodes. |
| `hli_cine 1` | Scripted sequences as red pyramids, upside down if monsters can interrupt them, and red lines to the monsters they control. `hli_cine_possess 0` hides the lines. |
| `hli_routes 1` | Where the monsters are walking to, as green lines. |
| `hli_sounds 1` | Sounds that monsters can hear. |
| `hli_sound_links 1` | Blue lines from the monsters to the sound they hear. |
| `hli_bbox 1` | Boxes of the monsters. |
| `hli_bigmomma 1` | Nodes for Gonarch. |

| Command | What it does |
| --- | --- |
| `hli_npc_track_add` | Shows the state, schedule, task, position and more next to the monster you aim at. |
| `hli_npc_track_del` | Stops showing it for all monsters. |
| `hli_npc_track_list` | Lists these monsters. |
| `hli_cine_radius_nearest_add` | Shows the radius of the nearest scripted sequence. Needs `hli_cine 1`. |
| `hli_cine_radius_nearest_del` | Hides the nearest of the shown ones. |
| `hli_cine_radius_all`, `hli_cine_radius_clear` | Shows or hides all of them. |
| `hli_status` | Shows what the plugin found in the game's library. |

Differences from the original:

- Routes, sounds, sound lines, boxes and Gonarch's nodes are always on in the original. Here they have variables and are off at first.
- The boxes and the lines to scripted sequences are for all monsters, instead of only some.
- `hli_wallhack` and `hli_fade_remove` aren't here, because Bunnymod XT has `bxt_wallhack` and `bxt_fade_remove`.
- The web dashboard and controlling the game from other programs aren't here.

HLInspect is licensed under the GNU GPL version 3, and so is this folder. See [LICENSE.txt](LICENSE.txt). The rest of Bunnymod XT has its own license.
