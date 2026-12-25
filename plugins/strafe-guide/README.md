# Strafe guide

Copy this folder to `bxt_plugins` next to the Bunnymod XT library and run `bxt_plugins_enable 1`, or `bxt_plugin_load strafe-guide` if plugins are already on. It works with `sv_cheats 0`.

It needs the server's player, so it shows nothing in demos and on other servers.

## Strafes

While you strafe in the air:

- **Too slow**: turn the mouse faster. The mark is left of the line.
- **Too fast**: turn the mouse slower. The mark is right of the line.
- **Good**: you gain most of the speed that is possible.

The percentage is how much of the possible speed you gain, averaged over about 0.15 seconds. The ends of the bar are 10 degrees from the best angle. The best angle is calculated from your speed, movement keys, frame rate, ducking, `sv_airaccelerate` and `sv_maxspeed`. Walls aren't taken into account.

## Jumps

After each jump, for 2 seconds:

- **FOG**: the frames on ground. 1 is the best, because the ground doesn't slow you down.
- **Too early**: you pressed `+jump` before you landed. The game ignores a jump which is already held at the landing.
- **Too late**: you pressed `+jump` after the first possible frame.

With the mouse wheel there are often presses on both sides of the landing. Then the closer one is shown. Ducktaps only show their FOG, and 2 is the best for them. Jumps after more than half a second on the ground aren't shown.

## Variables

| Variable | |
| --- | --- |
| `bxt_hud_strafe_guide 0` | Hides the strafes. |
| `bxt_hud_strafe_guide_good 70` | The percentage from which a strafe is good. |
| `bxt_hud_jump_guide 0` | Hides the jumps. |

Both can be moved with their `_offset` and `_anchor` variables, like the rest of the Bunnymod XT HUD.
