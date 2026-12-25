#pragma once

#include "interprocess.hpp"

namespace CustomHud
{
	typedef struct
	{
		float origin[3];
		float velocity[3];
		float viewangles[3];
		float health;
		float armorvalue;
		int waterlevel;
		float stamina;
	} playerinfo;

	void Init();
	void InitIfNecessary();
	void VidInit();
	void Draw(float flTime);

	void UpdatePlayerInfo(float vel[3], float org[3]);
	void UpdatePlayerInfoInaccurate(float vel[3], float org[3]);

	void TimePassed(double time);
	void SetTime(int hours, int minutes, int seconds, double remainder);
	void ResetTime();
	void SetCountingTime(bool counting);
	void SetInvalidRun(bool invalidated);
	void SendTimeUpdate();
	void SaveTimeToDemo();
	Interprocess::Time GetTime();
	bool GetCountingTime();
	bool GetInvalidRun();

	const SCREENINFO& GetScreenInfo();

	// [Plugins] Added from here: functions for the plugins.
	// Returns whether the info is accurate, which is when it comes from the server.
	bool GetPlayerInfo(playerinfo& info);

	// For the plugins, which work even when bxt_hud is 0.
	void PrepareForPlugins();
	// Uses the console color if color is null. Returns the x coordinate where the text ends.
	int DrawPluginString(int x, int y, const char* s, const float* color);
	// [Plugins] End of added code.

	void UpdateTASEditorStatus(const HLTAS::Frame& frame_bulk, const float& player_vel, const float& player_zvel, const float player_pos[3], const float& player_realyaw, const float& player_health, const float& player_armor, const float& player_stamina);
};
