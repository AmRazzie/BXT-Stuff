/* [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT. */
#ifndef BXT_PLUGIN_H
#define BXT_PLUGIN_H

/*
 * The interface for native Bunnymod XT plugins, usable from C, C++ and other languages that can make a 32-bit DLL.
 *
 * A native plugin is a folder in bxt_plugins with plugin.dll (Windows) or plugin.so (Linux). The library exports one
 * function, bxt_plugin_main, which is called when the plugin is loaded. It returns 1, or 0 if the plugin can't work.
 *
 * Everything is called on the game's main thread, and the functions below can only be used from there. The pointers
 * to the API and to the plugin stay valid until the plugin is unloaded. Before that happens the plugin gets the
 * BXT_EVENT_UNLOAD event, where it must stop its threads and undo the changes it made without using this API.
 *
 * Unlike scripts, native plugins have full access to the game and to the computer, and their mistakes can crash
 * the game.
 */

#include <stddef.h>

#ifdef _WIN32
#define BXT_CALL __cdecl
#else
#define BXT_CALL
#endif

#ifdef _WIN32
#define BXT_PLUGIN_EXPORT_ __declspec(dllexport)
#else
#define BXT_PLUGIN_EXPORT_ __attribute__((visibility("default")))
#endif
#ifdef __cplusplus
#define BXT_PLUGIN_EXPORT extern "C" BXT_PLUGIN_EXPORT_
extern "C" {
#else
#define BXT_PLUGIN_EXPORT BXT_PLUGIN_EXPORT_
#endif

/* Functions are only ever added to the end of bxt_api, and the version increases when that happens. */
#define BXT_PLUGIN_API_VERSION 4

typedef struct bxt_plugin bxt_plugin;
typedef struct bxt_cvar bxt_cvar;

typedef enum bxt_event
{
	BXT_EVENT_HUD,    /* Drawing the HUD. */
	BXT_EVENT_WORLD,  /* Drawing the transparent part of the world. */
	BXT_EVENT_FRAME,  /* Every client frame. */
	BXT_EVENT_MAP,    /* The server has loaded a map. The text is its name. */
	BXT_EVENT_TIMER,  /* The BXT timer has changed. The text is "start", "stop" or "reset". */
	BXT_EVENT_STUCK,  /* The player is stuck during the player movement. */
	BXT_EVENT_UNLOAD, /* The plugin is about to be unloaded. */
	BXT_EVENT_COUNT
} bxt_event;

typedef enum bxt_render_mode
{
	BXT_RENDER_NORMAL,
	BXT_RENDER_COLOR,
	BXT_RENDER_ADD,
	BXT_RENDER_ALPHA
} bxt_render_mode;

typedef enum bxt_primitive
{
	BXT_TRIANGLES,
	BXT_QUADS,
	BXT_LINES
} bxt_primitive;

typedef struct bxt_player
{
	float origin[3];
	float velocity[3];
	float viewangles[3];
	float health;
	float armor;
	int waterlevel;
	/* 0 if the values come from the client prediction, for example in demos or on other servers. */
	int accurate;
} bxt_player;

typedef struct bxt_screen
{
	int width, height, line_height;
} bxt_screen;

typedef void (BXT_CALL *bxt_event_fn)(bxt_plugin* plugin, const char* text, void* user);
typedef void (BXT_CALL *bxt_command_fn)(bxt_plugin* plugin, int argc, const char* const* argv, void* user);

typedef struct bxt_api
{
	int version;

	/* Prints to the console. */
	void (BXT_CALL *print)(bxt_plugin* plugin, const char* text);
	/* Puts a console command into the queue. */
	void (BXT_CALL *run)(bxt_plugin* plugin, const char* command);

	void (BXT_CALL *on)(bxt_plugin* plugin, bxt_event event, bxt_event_fn function, void* user);

	/*
	 * The names are the same in the console. These return 0 if the name isn't allowed or is taken. If it's taken by
	 * another plugin, this plugin is unloaded, and the player chooses which of the two to disable.
	 */
	int (BXT_CALL *command)(bxt_plugin* plugin, const char* name, bxt_command_fn function, void* user);
	bxt_cvar* (BXT_CALL *cvar)(bxt_plugin* plugin, const char* name, const char* default_value);
	/* Like strncpy, but always terminates the string. Returns the length of the full value. */
	size_t (BXT_CALL *cvar_string)(bxt_plugin* plugin, bxt_cvar* cvar, char* out, size_t size);
	float (BXT_CALL *cvar_float)(bxt_plugin* plugin, bxt_cvar* cvar);
	void (BXT_CALL *cvar_set)(bxt_plugin* plugin, bxt_cvar* cvar, const char* value);

	void (BXT_CALL *player)(bxt_plugin* plugin, bxt_player* out);
	void (BXT_CALL *screen)(bxt_plugin* plugin, bxt_screen* out);

	/* For BXT_EVENT_HUD. Color is three floats from 0 to 1, or NULL. Returns the x coordinate where the text ends. */
	int (BXT_CALL *draw_text)(bxt_plugin* plugin, int x, int y, const char* text, const float* color);
	/* For BXT_EVENT_HUD. Returns 0 if the point is behind the camera. */
	int (BXT_CALL *world_to_screen)(bxt_plugin* plugin, const float* point, int* x, int* y);

	/* For BXT_EVENT_WORLD. Color is four floats from 0 to 1. Vertices are three floats each. */
	void (BXT_CALL *draw_mode)(bxt_plugin* plugin, bxt_render_mode mode);
	void (BXT_CALL *draw_color)(bxt_plugin* plugin, const float* color);
	void (BXT_CALL *draw_line_width)(bxt_plugin* plugin, float width);
	void (BXT_CALL *draw_vertices)(bxt_plugin* plugin, bxt_primitive primitive, const float* vertices, size_t count);

	/*
	 * The game's own interfaces, for use with the Half-Life SDK. Returns NULL if it's not available at the moment.
	 * "enginefuncs": enginefuncs_t* of the server library.
	 * "cl_enginefuncs": cl_enginefunc_t* of the client library.
	 * "globals": globalvars_t*.
	 * "edicts": edict_t*, only while a server is running.
	 * "player": edict_t*, only while a server is running.
	 * "playermove": playermove_t* of the server library, only while a server is running.
	 * "world_graph": CGraph*, only after the server has loaded the node graph.
	 * Since version 3, also these variables of the engine. Some of them aren't found in every version of the game:
	 * "engine:studio": engine_studio_api_t*.
	 * "engine:movevars": movevars_t*.
	 * "engine:scr_fov_value": float*, the field of view.
	 * "engine:host_frametime": double*.
	 * "engine:demorecording", "engine:demoplayback": int*.
	 * "engine:cvar_vars": cvar_t**, the list of all variables.
	 * "engine:cls", "engine:cl", "engine:svs", "engine:sv": client_static_t*, client_state_t*, server_static_t* and
	 * server_t*. Their layout depends on the version of the game.
	 */
	void* (BXT_CALL *get_interface)(bxt_plugin* plugin, const char* name);

	/* Module is "engine", "client", "server" or a file name. These return NULL if nothing was found. */
	void* (BXT_CALL *module)(bxt_plugin* plugin, const char* module, size_t* size);
	void* (BXT_CALL *symbol)(bxt_plugin* plugin, const char* module, const char* name);
	/* Pattern is hexadecimal bytes, with ?? for any byte: "8B 44 ?? 04". */
	void* (BXT_CALL *find_pattern)(bxt_plugin* plugin, const char* module, const char* pattern);
	/* Returns 0 if the memory can't be read. */
	int (BXT_CALL *read_memory)(bxt_plugin* plugin, const void* address, void* out, size_t size);

	/*
	 * Makes calls to the target go to the detour, and writes a pointer for calling the original function. It's
	 * undone when the plugin is unloaded. Returns 0 if the hook wasn't made, which happens for the functions that are
	 * already hooked by Bunnymod XT or by another plugin. Only works on Windows for now.
	 */
	int (BXT_CALL *hook)(bxt_plugin* plugin, void* target, void* detour, void** original);
	int (BXT_CALL *unhook)(bxt_plugin* plugin, void* target);

	/* The build of the game's engine, for example 6153, or 0 if it's not known. */
	int (BXT_CALL *build_number)(bxt_plugin* plugin);

	/* The functions below were added in version 3. */

	/*
	 * Puts the detour in front of a function that Bunnymod XT hooks. This is the way to use those functions, because
	 * hook() can't. Bunnymod XT finds them in each version of the game, so the plugin doesn't need patterns.
	 *
	 * The name has the module and the function: "client:V_CalcRefdef", "engine:R_Clear", "server:PM_Move". The names
	 * are the ones in HOOK_DECL in BunnymodXT/modules. The detour needs the same parameters and calling convention as
	 * there: __cdecl, or __fastcall for the functions of game classes on Windows.
	 *
	 * Call next to run Bunnymod XT's code and the game's function, or don't call it to skip both. It's a variable of
	 * the plugin, and it changes when other plugins hook the same function, so don't copy its value.
	 *
	 * Can be used before the game's libraries are loaded, and stays after they are loaded again. It's undone when the
	 * plugin is unloaded. Don't unload the plugin from a detour. Returns 0 if Bunnymod XT has no such hook, or if the
	 * plugin already has a detour for it. A detour is never called if the function isn't found in this version of the
	 * game, see game_function().
	 */
	int (BXT_CALL *hook_bxt)(bxt_plugin* plugin, const char* name, void* detour, void** next);
	int (BXT_CALL *unhook_bxt)(bxt_plugin* plugin, const char* name);
	/*
	 * The game's own function, without Bunnymod XT's code and other plugins. Returns NULL if it wasn't found in this
	 * version of the game, or if the library with it isn't loaded yet. Get it again after every map load.
	 */
	void* (BXT_CALL *game_function)(bxt_plugin* plugin, const char* name);
} bxt_api;

typedef int (BXT_CALL *bxt_plugin_main_fn)(const bxt_api* api, bxt_plugin* plugin);

#ifdef __cplusplus
}
#endif

#endif
/* [Plugins] Added end. */
