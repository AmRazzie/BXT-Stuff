# Tankfird's features as a plugin

Copy this folder to `bxt_plugins` next to the Bunnymod XT library and run `bxt_plugins_enable 1`. It works with `sv_cheats 0`.

The commands and variables have the same names as in [Tankfird's version](https://github.com/Tankfird/BunnymodXT/tree/testing), with one exception. Bunnymod XT already has `bxt_hud_entities`, which shows all entities, so the list with a range is `bxt_hud_entities_range`.

| Command or variable | What it does |
| --- | --- |
| `bxt_hud_entities_range 1` | Lists the entities from `bxt_hud_entities_min` to `bxt_hud_entities_max`. |
| `bxt_hud_entities_avel 1` | Lists the rotating entities. `2` also shows their think times. |
| `bxt_hud_physents 1` | Lists the entities that the player movement checks. `2` also draws their boxes, `3` fills them, and `4` only draws the boxes. |
| `bxt_ch_set_groundentity <number>` | Sets the ground entity when the player is stuck. |
| `bxt_ch_rot_pos`, `bxt_ch_rot_ang`, `bxt_ch_rot_avel` `<x> <y> <z>` | Position, angles and rotation speed of the rotating entity for the push trace. |
| `bxt_ch_rot_ft <seconds>` | Length of the frame for the push trace. |
| `bxt_ch_rot_ent` | Copies the values from the entity in front of the camera. |
| `bxt_show_rotate_trace 1` | Draws where the entity would push the player. `2` also draws the saved trace. |
| `bxt_ch_rot_trace` | Saves the current trace. |
| `bxt_hud_rotate_trace 1` | Shows the numbers of the trace. |

`bxt_hud_entities_avel` and `bxt_hud_rotate_trace` can be moved with their `_offset` and `_anchor` variables. The range and physents lists use the ones of `bxt_hud_entities`.
