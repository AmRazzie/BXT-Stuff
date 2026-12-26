# Strafe guide

Shows how good your strafes, jumps and scrolling are while you play, and how much time you lose on each map.

## Getting started

1. Copy the `strafe-guide` folder to `bxt_plugins`, next to `BunnymodXT-Plugin.dll`.
2. Run `bxt_plugins_enable 1` in the console. If plugins are already on, run `bxt_plugin_load strafe-guide` instead.
3. Start a map and bunnyhop. The text appears under the crosshair.
4. Run `bxt_strafe_guide_stats` to see how you did.

It works with `sv_cheats 0`. It shows nothing in demos or on other people's servers.

When you update the plugin, keep `settings.json` and `stats.txt` in its folder. They have your settings and saved stats.

## What the text means

### Strafes, while you strafe in the air

| Text | Meaning |
| --- | --- |
| `Too slow 45%` | Turn the mouse faster. |
| `Too fast 45%` | Turn the mouse slower. |
| `Good 85%` | You gain most of the possible speed. |

The percentage is how much of the possible speed you gain. The bar below it shows how far you are from the best angle:

```
[    o    |         ]   too slow
[         o         ]   perfect
[         |    o    ]   too fast
```

The ends of the bar are 10 degrees from the best angle.

### Jumps, for 2 seconds after each jump

FOG means frames on ground. 1 is the best, because the ground doesn't slow you down.

| Text | Meaning |
| --- | --- |
| `1 FOG`, `Perfect` | You jumped on the first possible frame. |
| `3 FOG`, `Too early by 2 frames` | You pressed `+jump` before you landed. |
| `3 FOG`, `Too late by 2 frames` | You pressed `+jump` after the first possible frame. |
| `No jump`, `Too early by 1 frame` | You pressed `+jump` before you landed and didn't jump at all. |
| `2 FOG`, `Ducktap` | You ducktapped. 2 is the best for ducktaps. |

If you pressed `+jump` both before and after landing, the closer press is shown. Jumps after more than half a second on the ground aren't shown.

### Scrolling, for 2 seconds after each scroll

| Text | Meaning |
| --- | --- |
| `Scroll too slow` | Fewer than 25 presses per second. You get more FOG on average. |
| `Scroll too fast` | More than a quarter of the presses were ignored by the game. |
| `Scroll good` | Neither of these. |

Below it are the presses per second and how many were ignored, such as `76 per second, 20 of 30 ignored`.

**Why presses are ignored:** the game checks `+jump` once per frame, and only jumps if it wasn't pressed in the frame before. So at most every second frame can have a press that works, which is 50 per second at 100 FPS.

### The last map, for 10 seconds after a level change

The stats of the map you just left are on the left side of the screen:

```
Last map: c1a0
Time lost: 0.94 s
  FOG: 0.94 s
  Strafes: 0.00 s
Jumps: 6, 0% with 1 FOG
Average FOG: 4.0
Too early: 0, too late: 6
Strafes: 100%
```

`Strafes` at the end is the average percentage of your strafes. If you visit a map more than once, all visits are counted together. Nothing is shown if you didn't jump or strafe on the map.

## Commands

| Command | What it does |
| --- | --- |
| `bxt_strafe_guide_stats` | Prints the stats of each map. |
| `bxt_strafe_guide_stats_save` | Adds the stats to `stats.txt` in the plugin's folder. Needs a Bunnymod XT with plugin API 2. |
| `bxt_strafe_guide_stats_reset` | Clears the stats. `bxt_timer_reset` does this too. |

### Stats for a run

1. Run `bxt_strafe_guide_stats_auto 1` once, or `2` to also save the stats to the file.
2. Run `bxt_timer_reset` before the run, and use the BXT timer as usual.
3. The stats are printed when the timer stops.

They look like this:

```
c1a0: 0.94 s lost (FOG 0.94 s, strafes 0.00 s)
  6 jumps, 0% with 1 FOG, average 4.0 FOG, 0 too early, 6 too late, strafes 100%
```

## Variables

| Variable | Default | What it does |
| --- | --- | --- |
| `bxt_hud_strafe_guide` | `1` | `0` hides the strafes. |
| `bxt_hud_jump_guide` | `1` | `0` hides the jumps. |
| `bxt_hud_scroll_guide` | `1` | `0` hides the scrolling. |
| `bxt_hud_strafe_guide_good` | `70` | A strafe is good from this percentage. |
| `bxt_hud_scroll_guide_slow` | `25` | Fewer presses per second than this are too slow. |
| `bxt_hud_strafe_guide_map_stats` | `10` | How many seconds the last map is shown after a level change. `0` hides it. |
| `bxt_strafe_guide_stats_auto` | `0` | When the BXT timer stops: `1` prints the stats, `2` also saves them. |

### Moving the text

Each text has two variables, which work like the ones of the Bunnymod XT HUD:

| Text | Offset in pixels | Starting point on the screen |
| --- | --- | --- |
| Strafes | `bxt_hud_strafe_guide_offset` | `bxt_hud_strafe_guide_anchor` |
| Jumps | `bxt_hud_jump_guide_offset` | `bxt_hud_jump_guide_anchor` |
| Scrolling | `bxt_hud_scroll_guide_offset` | `bxt_hud_scroll_guide_anchor` |
| Last map | `bxt_hud_strafe_guide_map_stats_offset` | `bxt_hud_strafe_guide_map_stats_anchor` |

The starting point is `"0.5 0.5"` by default, which is the middle of the screen, and `"0 0.25"` for the last map. `"0 0"` is the top left corner and `"1 1"` is the bottom right. For example, this moves the jumps 200 pixels to the right of the middle and 100 down:

```
bxt_hud_jump_guide_offset "200 100"
```

## How exact is it?

- **FOG** is counted from the server's player after every frame.
- **The best strafe angle** is calculated from your speed, movement keys, frame rate, ducking, `sv_airaccelerate` and `sv_maxspeed`. The percentage is an average over about 0.15 seconds, and it ignores walls.
- **The time lost** is an estimate. It compares you with a player on the same path who always has 1 FOG, and with one who always strafes at the best angle. Walls slow them down too. They start again from your speed when you stop bunnyhopping: after half a second on the ground, in water or on a ladder.
- **Strafes** are only counted while you hold the movement keys.
- **Saves:** if you load a save and play a part again, both tries are in the stats.
- **Ignored presses** can be more than shown, because several presses in the same frame look like one. If every frame has a press, it looks the same as holding the key, and nothing is shown.
