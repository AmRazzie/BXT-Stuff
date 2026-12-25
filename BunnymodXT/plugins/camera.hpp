// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#pragma once

#include <bitset>
#include <vector>

#include "engine.hpp"

struct cl_entity_s;
struct ref_params_s;

namespace Plugins
{
	// Draws a second view of the level in a part of the screen.
	//
	// The engine can draw many views in a frame: it calls V_CalcRefdef() again as long as nextView is set there. The
	// game uses that for the small window of HLTV spectators. While there's a camera, every frame has three views:
	// 1. The player's view, as usual.
	// 2. The camera's view, in its rectangle.
	// 3. The player's view again with nothing drawn, so that what comes after it (the HUD, sounds) is calculated
	//    from the player's position and not from the camera's.
	class Camera
	{
	public:
		// What it needs from the game. The tests have their own version of this.
		class Game
		{
		public:
			virtual ~Game() = default;

			virtual cl_entity_s* ViewModel() = 0;
			virtual cl_entity_s* LocalPlayer() = 0;
			virtual void AddVisibleEntity(int type, cl_entity_s* entity) = 0;
			// Whether the server runs in this game, so it's not a demo or another server.
			virtual bool LocalServer() = 0;
			// Finds what can be seen from the origin. player_set is the engine's buffer for the player, which has to stay
			// the same. Returns false if it's not possible.
			virtual bool VisibleSet(const Vec3& origin, unsigned char* player_set, std::vector<unsigned char>& out) = 0;

			// How many entities the player will get at most with this set.
			virtual int CountVisible(unsigned char* player_set) = 0;

			// In OpenGL coordinates: x, y from the bottom, width, height.
			virtual void GetViewport(int viewport[4]) = 0;
			// Limits drawing to a rectangle. nullptr for no limit.
			virtual void SetScissor(const int* rectangle) = 0;
			virtual void ClearToBlack() = 0;
		};

		explicit Camera(Game& game);

		// nullptr removes the camera. Returns false if the camera belongs to another plugin.
		bool Set(const void* owner, const CameraView* view);

		// Called when the engine asks for the next view. Returns true if it's not the player's view, and then everything
		// is already filled in.
		bool BeginView(ref_params_s& params, bool third_person);
		// Called when the player's view is ready.
		void EndPlayerView(ref_params_s& params);
		// Called after the last thing that is drawn in the world.
		void EndTriangles();
		// Called when all views are drawn, and can be called more than once.
		void EndFrame();

		bool DrawingPlayer() const { return pass == Pass::PLAYER; }
		bool DrawingCamera() const { return pass == Pass::CAMERA; }
		// Called when the engine is about to use its field of view. The engine first uses it to skip what's outside of the
		// view and then again for drawing, so it stays changed until the camera's view is over.
		void SetFov(float& engine_fov);
		// Called when the engine gets the strength of the screen fade. Returns true if this view shouldn't have it.
		bool SkipFade();

		// The server sends the entities near the player. These add the ones near the camera to them.
		// Called for every entity in order, added tells if the player gets it anyway. If this returns a set, try again
		// with that one, and call AddedEntity() if the entity was added.
		unsigned char* CheckEntity(int index, bool added, unsigned char* player_set);
		void AddedEntity(int index);

		// Whether the client got this entity only for the camera. The player's view shouldn't have it, because walls
		// don't always hide it, for example behind the sky.
		bool IsOnlyForCamera(int type, const cl_entity_s* entity) const;
		void KeepForCamera(int type, cl_entity_s* entity);
		// Effects such as explosions exist only in the client, which removes them when the player can't see them. Keeping
		// one makes it stay for the camera. Returns false if it can't be drawn.
		bool WantsEffects() const { return active && view.far_effects; }
		bool KeepEffect(cl_entity_s* entity);
		// The entities of the last map don't exist anymore.
		void ForgetEntities();

	private:
		enum class Pass
		{
			PLAYER,
			CAMERA,
			RESTORE,
		};

		void BeginCamera(ref_params_s& params, bool third_person);
		void BeginRestore(ref_params_s& params);
		void RestoreFov();

		static constexpr int MAX_ENTITIES = 4096;

		Game& game;
		const void* owner = nullptr;
		bool active = false;
		CameraView view;

		Pass pass = Pass::PLAYER;
		bool requested = false; // The views after the player's one were asked for in this frame.
		bool fade_in_views = false; // The screen fade is drawn in every view, and not once after them.
		bool scissor = false;
		bool restored = false;
		CameraView drawn; // Doesn't change in the middle of a frame.
		struct
		{
			float origin[3], angles[3], forward[3], right[3], up[3];
			int viewport[4];
		} player = {};
		cl_entity_s* viewmodel = nullptr;
		void* viewmodel_model = nullptr;
		float* changed_fov = nullptr;
		float player_fov = 0;

		int last_index = INT32_MAX;
		int own_count = 0, extra_count = 0;
		bool has_set = false;
		std::vector<unsigned char> set;
		std::bitset<MAX_ENTITIES> extra;
		std::vector<std::pair<int, cl_entity_s*>> kept;
	};
}
// [Plugins] Added end.
