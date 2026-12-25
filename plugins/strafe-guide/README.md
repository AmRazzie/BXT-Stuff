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

## Scrolling

After each scroll with `+jump` on the mouse wheel, for 2 seconds:

- **Scroll too fast**: more than a quarter of the presses were ignored. The game checks once per frame whether jump is pressed, and only jumps if it wasn't pressed in the frame before. So at most every second frame can have a press that works: 50 per second at 100 FPS. Presses closer together count as one long press.
- **Scroll too slow**: fewer than 25 presses per second. The longer the time between presses, the more FOG you get on average.

Several presses in the same frame can't be told apart from one, so the real number of ignored presses can be higher. If the wheel is so fast that every frame has a press, it looks the same as holding the key, and nothing is shown.

## Stats and time lost

| Command | |
| --- | --- |
| `bxt_strafe_guide_stats` | Prints the time lost, jumps and strafes for each map. |
| `bxt_strafe_guide_stats_save` | Adds the same to `stats.txt` in this folder, with the date and the BXT timer. Needs a version of Bunnymod XT with plugin API 2. |
| `bxt_strafe_guide_stats_reset` | Starts over. `bxt_timer_reset` does this too. |

With `bxt_strafe_guide_stats_auto 1` the stats are printed when the BXT timer stops, and with `2` they are also saved.

The time lost is an estimate. It compares you with a player who follows the same path but always has 1 FOG, and with another who always strafes at the best angle. Walls and other things that slow you down slow them too. They start from your speed again when you stop bunnyhopping: after half a second on the ground, in water or on a ladder. Strafes are only counted while you hold the movement keys. If you load a save and play a part again, both tries are counted.

## Variables

| Variable | |
| --- | --- |
| `bxt_hud_strafe_guide 0` | Hides the strafes. |
| `bxt_hud_strafe_guide_good 70` | The percentage from which a strafe is good. |
| `bxt_hud_jump_guide 0` | Hides the jumps. |
| `bxt_hud_scroll_guide 0` | Hides the scrolling. |
| `bxt_hud_scroll_guide_slow 25` | Fewer presses per second than this are too slow. |

All three can be moved with their `_offset` and `_anchor` variables, like the rest of the Bunnymod XT HUD.
