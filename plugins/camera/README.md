# Camera

Place a camera anywhere in the level, and see what happens there in a corner of your screen while you play. It also shows monsters and objects that are too far away for the game to normally send them to you.

Copy this folder to `bxt_plugins` next to the Bunnymod XT library and run `bxt_plugins_enable 1`. It works with `sv_cheats 0`, and needs a Bunnymod XT library with plugin API 3.

## Commands

| Command | What it does |
| --- | --- |
| `bxt_camera_place` | Places the camera where you are, looking where you look. Use it again to move the camera. |
| `bxt_camera_set <x> <y> <z> <pitch> <yaw>` | Places the camera at an exact position. `bxt_camera_place` prints this command, so you can copy it to a config file. |
| `bxt_camera_remove` | Removes the camera. |

Every map has its own camera. It stays when you load a save or come back to the map, until you close the game or reload the plugin.

## Settings

| Variable | Default | What it does |
| --- | --- | --- |
| `bxt_camera` | `1` | `0` hides the picture but keeps the camera. |
| `bxt_camera_size` | `0.3` | Size of the picture, as a part of the screen from `0.05` to `1`. |
| `bxt_camera_position` | `topleft` | `topleft`, `topright`, `bottomleft` or `bottomright`. |
| `bxt_camera_fov` | `90` | Field of view of the camera, from `10` to `150`. |
| `bxt_camera_player` | `1` | Whether the camera shows you. |
| `bxt_camera_far_entities` | `1` | Whether the camera shows entities outside the area you could see from your position. |
| `bxt_camera_far_effects` | `1` | The same for effects, such as explosions, smoke and sparks. |

## Good to know

- The game draws the level twice, so the FPS is lower while the picture is shown. A smaller picture helps a little.
- Your own view doesn't get the far entities, and the server's monsters don't notice the camera. The game can only send 256 entities at once. Yours come first, so in places with very many the camera may miss some.
- Demos recorded with the camera also have the far entities in them, so they are bigger. While you play a demo, the camera can only show what's in it.
- On a multiplayer server, far effects may still be missing, because the server only sends them to players nearby.
- Particles can move faster while the picture is shown, because the game moves them each time it draws them. This only affects how they look.
- The camera doesn't show what Bunnymod XT and other plugins draw in the world, such as triggers.
- Drawing twice can use more of the game's random numbers, so don't use the camera while making or playing a TAS.
