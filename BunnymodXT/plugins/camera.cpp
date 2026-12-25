// [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
#include "../stdafx.hpp"

#include "camera.hpp"

namespace Plugins
{
	namespace
	{
		// The most entities the engine sends at once. It leaves out the rest.
		constexpr int MAX_PACKET_ENTITIES = 256;
		// Room for entities that weren't counted, for example hidden ones shown by a BXT variable.
		constexpr int PACKET_RESERVE = 32;
		constexpr int BORDER = 2;
		constexpr int MIN_SIZE = 16;

		template<typename T, size_t N>
		void Copy(const T (&from)[N], T (&to)[N])
		{
			std::copy(from, from + N, to);
		}

		// Same as in the engine.
		void AngleVectors(const float angles[3], float forward[3], float right[3], float up[3])
		{
			const double to_radians = M_PI / 180;
			const double sp = std::sin(angles[0] * to_radians), cp = std::cos(angles[0] * to_radians);
			const double sy = std::sin(angles[1] * to_radians), cy = std::cos(angles[1] * to_radians);
			const double sr = std::sin(angles[2] * to_radians), cr = std::cos(angles[2] * to_radians);
			const double vectors[3][3] = {
				{ cp * cy, cp * sy, -sp },
				{ -sr * sp * cy + cr * sy, -sr * sp * sy - cr * cy, -sr * cp },
				{ cr * sp * cy + sr * sy, cr * sp * sy - sr * cy, cr * cp },
			};
			for (int i = 0; i < 3; ++i) {
				forward[i] = static_cast<float>(vectors[0][i]);
				right[i] = static_cast<float>(vectors[1][i]);
				up[i] = static_cast<float>(vectors[2][i]);
			}
		}
	}

	Camera::Camera(Game& game)
		: game(game)
	{
	}

	bool Camera::Set(const void* new_owner, const CameraView* new_view)
	{
		if (active && owner != new_owner)
			return false;

		if (new_view && !active) {
			// Starts with the next packet.
			last_index = INT32_MAX;
			has_set = false;
		}
		active = new_view != nullptr;
		owner = active ? new_owner : nullptr;
		if (new_view)
			view = *new_view;
		else
			ForgetEntities();
		return true;
	}

	bool Camera::BeginView(ref_params_t& params, bool third_person)
	{
		if (!requested || !params.nextView) {
			EndFrame();
			// The engine can keep this from the last view.
			if (restored)
				params.onlyClientDraw = 0;
			restored = false;
			return false;
		}

		if (pass == Pass::PLAYER)
			BeginCamera(params, third_person);
		else
			BeginRestore(params);
		return true;
	}

	void Camera::EndPlayerView(ref_params_t& params)
	{
		// The game already has another view when spectating with the small window.
		if (!active || params.nextView || view.width < MIN_SIZE || view.height < MIN_SIZE)
			return;

		Copy(params.vieworg, player.origin);
		Copy(params.viewangles, player.angles);
		Copy(params.forward, player.forward);
		Copy(params.right, player.right);
		Copy(params.up, player.up);
		Copy(params.viewport, player.viewport);
		if (player.viewport[2] <= 0 || player.viewport[3] <= 0)
			return;

		drawn = view;
		requested = true;
		fade_in_views = false;
		params.nextView = 1;
	}

	void Camera::BeginCamera(ref_params_t& params, bool third_person)
	{
		pass = Pass::CAMERA;

		params.vieworg[0] = drawn.origin.x;
		params.vieworg[1] = drawn.origin.y;
		params.vieworg[2] = drawn.origin.z;
		params.viewangles[0] = drawn.angles.x;
		params.viewangles[1] = drawn.angles.y;
		params.viewangles[2] = drawn.angles.z;
		AngleVectors(params.viewangles, params.forward, params.right, params.up);
		params.viewport[0] = player.viewport[0] + drawn.x;
		params.viewport[1] = player.viewport[1] + drawn.y;
		params.viewport[2] = drawn.width;
		params.viewport[3] = drawn.height;
		params.onlyClientDraw = 0;
		params.nextView = 1;

		// The rectangle on the real screen, which can have another size. The viewport is still the player's one here.
		int screen[4];
		game.GetViewport(screen);
		const double scale_x = static_cast<double>(screen[2]) / player.viewport[2];
		const double scale_y = static_cast<double>(screen[3]) / player.viewport[3];
		const int left = screen[0] + static_cast<int>(std::lround(drawn.x * scale_x));
		const int right = screen[0] + static_cast<int>(std::lround((drawn.x + drawn.width) * scale_x));
		const int top = screen[1] + screen[3] - static_cast<int>(std::lround(drawn.y * scale_y));
		const int bottom = screen[1] + screen[3] - static_cast<int>(std::lround((drawn.y + drawn.height) * scale_y));

		// Without this, clearing the screen for the second view would also clear the first one.
		const int outside[] = { left - BORDER, bottom - BORDER, right - left + 2 * BORDER, top - bottom + 2 * BORDER };
		game.SetScissor(outside);
		game.ClearToBlack();
		const int inside[] = { left, bottom, right - left, top - bottom };
		game.SetScissor(inside);
		scissor = true;

		// The weapon is only for the player's view. The engine doesn't draw it without a model.
		viewmodel = game.ViewModel();
		if (viewmodel) {
			viewmodel_model = viewmodel->model;
			viewmodel->model = nullptr;
		}

		// The list of visible entities starts from the beginning in the next frame, so the player's view won't have these.
		for (const auto& entity : kept)
			game.AddVisibleEntity(entity.first, entity.second);
		kept.clear();
		if (drawn.player && !third_person) {
			const auto entity = game.LocalPlayer();
			if (entity && entity->model)
				game.AddVisibleEntity(ET_PLAYER, entity);
		}
	}

	void Camera::SetFov(float& engine_fov)
	{
		if (pass != Pass::CAMERA)
			return;
		if (!changed_fov) {
			changed_fov = &engine_fov;
			player_fov = engine_fov;
		}
		engine_fov = drawn.fov;
	}

	void Camera::RestoreFov()
	{
		if (changed_fov)
			*changed_fov = player_fov;
		changed_fov = nullptr;
	}

	void Camera::BeginRestore(ref_params_t& params)
	{
		RestoreFov();
		pass = Pass::RESTORE;
		restored = true;

		Copy(player.origin, params.vieworg);
		Copy(player.angles, params.viewangles);
		Copy(player.forward, params.forward);
		Copy(player.right, params.right);
		Copy(player.up, params.up);
		Copy(player.viewport, params.viewport);
		params.onlyClientDraw = 1;
		params.nextView = 0;

		// Nothing gets through this.
		const int nothing[] = { 0, 0, 0, 0 };
		game.SetScissor(nothing);
	}

	void Camera::EndTriangles()
	{
		// If the engine may still draw the screen fade in this view, wait until the HUD.
		if (pass == Pass::RESTORE && fade_in_views && scissor) {
			game.SetScissor(nullptr);
			scissor = false;
		}
	}

	void Camera::EndFrame()
	{
		RestoreFov();
		if (scissor)
			game.SetScissor(nullptr);
		scissor = false;
		if (viewmodel && !viewmodel->model)
			viewmodel->model = static_cast<model_t*>(viewmodel_model);
		viewmodel = nullptr;
		viewmodel_model = nullptr;
		pass = Pass::PLAYER;
		requested = false;
	}

	bool Camera::SkipFade()
	{
		if (pass != Pass::PLAYER)
			return fade_in_views;
		if (requested)
			fade_in_views = true;
		return false;
	}

	unsigned char* Camera::CheckEntity(int index, bool added, unsigned char* player_set)
	{
		if (!active && extra_count == 0)
			return nullptr;

		if (index <= last_index) {
			// The next packet.
			extra_count = 0;
			extra.reset();
			has_set = active && view.far_entities && player_set && game.VisibleSet(view.origin, player_set, set);
			own_count = has_set ? game.CountVisible(player_set) : 0;
		}
		last_index = index;

		if (added || !has_set || index <= 0 || index >= MAX_ENTITIES)
			return nullptr;
		// The player's own entities must never be left out because of the camera.
		if (own_count + extra_count + PACKET_RESERVE >= MAX_PACKET_ENTITIES)
			return nullptr;
		return set.data();
	}

	void Camera::AddedEntity(int index)
	{
		++extra_count;
		extra.set(index);
	}

	bool Camera::IsOnlyForCamera(int type, const cl_entity_t* entity) const
	{
		return active && type != ET_TEMPENTITY && entity->index > 0 && entity->index < MAX_ENTITIES
			&& extra[entity->index] && game.LocalServer();
	}

	void Camera::KeepForCamera(int type, cl_entity_t* entity)
	{
		const auto value = std::make_pair(type, entity);
		if (std::find(kept.begin(), kept.end(), value) == kept.end())
			kept.push_back(value);
	}

	bool Camera::KeepEffect(cl_entity_t* entity)
	{
		if (!WantsEffects() || !entity->model)
			return false;
		// The engine does this for the effects that it accepts.
		entity->curstate.angles = entity->angles;
		entity->latched.prevangles = entity->angles;
		KeepForCamera(ET_NORMAL, entity);
		return true;
	}

	void Camera::ForgetEntities()
	{
		kept.clear();
	}
}
// [Plugins] Added end.
