# Tankfird's features as a plugin

Copy this folder to `bxt_plugins` next to the Bunnymod XT library and run `bxt_plugins_enable 1`. It works with `sv_cheats 0`.

| In Tankfird's version | In the plugin |
| --- | --- |
| `bxt_hud_entities`, `_min`, `_max` | `bxt_tankfird_hud_entities`, `_min`, `_max` |
| `bxt_hud_entities_avel` (`2` also shows the think times) | `bxt_tankfird_hud_entities_avel` |
| `bxt_hud_physents` (`1` to `4`) | `bxt_tankfird_hud_physents` |
| `bxt_ch_set_groundentity` | `bxt_tankfird_set_groundentity` |
| `bxt_ch_rot_pos`, `bxt_ch_rot_ang`, `bxt_ch_rot_avel` | `bxt_tankfird_rot_pos`, `bxt_tankfird_rot_ang`, `bxt_tankfird_rot_avel` |
| `bxt_ch_rot_ft` | `bxt_tankfird_rot_ft` |
| `bxt_ch_rot_ent` | `bxt_tankfird_rot_ent` |
| `bxt_ch_rot_trace` | `bxt_tankfird_rot_trace` |
| `bxt_show_rotate_trace` (`1` or `2`) | `bxt_tankfird_show_rotate_trace` |
| `bxt_hud_rotate_trace` | `bxt_tankfird_hud_rotate_trace` |

The lists can be moved with the `_offset` and `_anchor` variables, which work the same way as in Bunnymod XT. The physents list uses the ones from `hud_entities`.
