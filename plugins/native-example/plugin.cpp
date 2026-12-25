// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
// The same speed meter as plugins/speed-meter/main.lua, but as a native plugin.
//
// Build it as a 32-bit library and put it into bxt_plugins/native-example/:
//   Windows: cl /LD /O2 /MT plugin.cpp /I ..\..\BunnymodXT\plugins /Fe:plugin.dll
//   Linux:   g++ -m32 -shared -fPIC -O2 -I ../../BunnymodXT/plugins plugin.cpp -o plugin.so

#include <bxt_plugin.h>

#include <math.h>
#include <stdio.h>

static const bxt_api* api;
static bxt_cvar* enabled;
static float best;

static void BXT_CALL reset(bxt_plugin* plugin, int argc, const char* const* argv, void* user)
{
	best = 0;
	api->print(plugin, "The best speed was reset.\n");
}

static void BXT_CALL draw(bxt_plugin* plugin, const char* text, void* user)
{
	if (api->cvar_float(plugin, enabled) == 0)
		return;

	bxt_player player;
	api->player(plugin, &player);
	const float speed = sqrtf(player.velocity[0] * player.velocity[0] + player.velocity[1] * player.velocity[1]);
	if (speed > best)
		best = speed;

	bxt_screen screen;
	api->screen(plugin, &screen);

	char line[64];
	snprintf(line, sizeof(line), "Speed: %.1f", speed);
	api->draw_text(plugin, 10, screen.height / 2, line, NULL);
	snprintf(line, sizeof(line), "Best: %.1f", best);
	api->draw_text(plugin, 10, screen.height / 2 + screen.line_height, line, NULL);
}

BXT_PLUGIN_EXPORT int BXT_CALL bxt_plugin_main(const bxt_api* bxt, bxt_plugin* plugin)
{
	if (bxt->version < 1)
		return 0;

	api = bxt;
	enabled = api->cvar(plugin, "bxt_native_example_enabled", "1");
	if (!enabled || !api->command(plugin, "bxt_native_example_reset", reset, NULL))
		return 0;
	api->on(plugin, BXT_EVENT_HUD, draw, NULL);
	return 1;
}
// [Plugins] Added end.
