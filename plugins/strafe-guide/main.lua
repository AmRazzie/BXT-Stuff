-- Shows whether you turn too slow or too fast while strafing, and how well your jumps are timed.
--
-- The game moves the player once per frame. After each move this script reads the player from the server, and
-- compares the speed that the move could gain with the speed that the best angle would have gained.

local strafe_enabled = bxt.cvar("bxt_hud_strafe_guide", "1")
local strafe_offset = bxt.cvar("bxt_hud_strafe_guide_offset", "")
local strafe_anchor = bxt.cvar("bxt_hud_strafe_guide_anchor", "0.5 0.5")
local strafe_good = bxt.cvar("bxt_hud_strafe_guide_good", "70")

local jump_enabled = bxt.cvar("bxt_hud_jump_guide", "1")
local jump_offset = bxt.cvar("bxt_hud_jump_guide_offset", "")
local jump_anchor = bxt.cvar("bxt_hud_jump_guide_anchor", "0.5 0.5")

-- From in_buttons.h and const.h.
local IN_JUMP, IN_DUCK, IN_FORWARD, IN_BACK = 2, 4, 8, 16
local IN_MOVELEFT, IN_MOVERIGHT, IN_RUN = 512, 1024, 4096
local FL_ONGROUND, FL_DUCKING = 512, 16384
local MOVETYPE_WALK = 3

local AIR_SPEED_CAP = 30 -- The limit of the speed that a move in the air can add in one direction.
local DUCK_SPEED = 0.333

local MIN_SPEED = 50 -- Slower than this isn't strafing.
local AVERAGE_TIME = 0.15 -- One frame is too noisy to show, so the strafe is averaged over about this many seconds.
local MIN_STRAFE_TIME = 0.05 -- Seconds of a new strafe before its result is shown.
local STRAFE_SHOW_TIME = 0.5

local EARLY_TIME = 0.25 -- A jump press longer than this before the landing wasn't meant for it.
local MAX_GROUND_TIME = 0.5 -- After this long on the ground, a jump isn't a part of a bunnyhop.
local JUMP_SHOW_TIME = 2

local GREEN, YELLOW, RED = { 80, 255, 80 }, { 255, 210, 0 }, { 255, 80, 80 }

local last -- The player after the previous move.
local frame = 0
local frame_time
local settings, settings_frame

local strafe -- The averages of the current strafe.
local strafe_result

local ground_frames, ground_time -- Not set until the script has seen the landing.
local early_frame, early_time -- The last jump press in the air.
local early_by
local jump_result

local function has(flags, flag)
	return bit32.band(flags, flag) ~= 0
end

local function number(name, default)
	return tonumber(bxt.getcvar(name) or "") or default
end

local function read_settings()
	-- Looking up variables is slow, and these rarely change.
	if not settings or frame - settings_frame >= 100 then
		settings_frame = frame
		settings = {
			airaccelerate = number("sv_airaccelerate", 10),
			maxspeed = number("sv_maxspeed", 320),
			forward = number("cl_forwardspeed", 400),
			back = number("cl_backspeed", 400),
			side = number("cl_sidespeed", 400),
			run = number("cl_movespeedkey", 0.3),
		}
	end
	return settings
end

-- The direction and speed that the player asks for with the movement keys, or nil without them.
local function wish(now)
	local s = read_settings()
	local forward, side = 0, 0
	if has(now.buttons, IN_FORWARD) then forward += s.forward end
	if has(now.buttons, IN_BACK) then forward -= s.back end
	if has(now.buttons, IN_MOVERIGHT) then side += s.side end
	if has(now.buttons, IN_MOVELEFT) then side -= s.side end
	if forward == 0 and side == 0 then
		return nil
	end

	local speed = math.sqrt(forward ^ 2 + side ^ 2)
	if has(now.buttons, IN_RUN) then
		speed *= s.run
	end
	local maxspeed = s.maxspeed
	if now.maxspeed > 0 then
		maxspeed = math.min(maxspeed, now.maxspeed)
	end
	speed = math.min(speed, maxspeed)
	if last.ducking then
		speed *= DUCK_SPEED
	end
	return now.yaw + math.atan2(-side, forward), speed, side ~= 0
end

-- How much one move in the air changes the horizontal speed, like PM_AirAccelerate in the game.
-- The angle is between the velocity and the direction of the movement keys.
local function speed_gain(speed, angle, accel, cap)
	local add = cap - speed * math.cos(angle)
	if add <= 0 then
		return 0
	end
	local a = math.min(accel, add)
	return math.sqrt(speed ^ 2 + 2 * speed * a * math.cos(angle) + a ^ 2) - speed
end

local function reset_strafe()
	strafe = nil
end

local function update_strafe(now)
	local velocity = last.velocity
	local speed = math.sqrt(velocity.x ^ 2 + velocity.y ^ 2)
	local yaw, wish_speed, sideways = wish(now)
	if not yaw or speed < MIN_SPEED then
		return reset_strafe()
	end

	local angle = yaw - math.atan2(velocity.y, velocity.x)
	angle = math.atan2(math.sin(angle), math.cos(angle))
	local direction = if angle < 0 then -1 else 1
	angle = math.abs(angle)
	if not sideways and angle < math.pi / 4 then
		return reset_strafe() -- Only holding forward.
	end

	local cap = math.min(wish_speed, AIR_SPEED_CAP)
	local accel = read_settings().airaccelerate * wish_speed * frame_time * now.friction
	local best_angle = math.acos(math.clamp((cap - accel) / speed, 0, 1))
	local best = speed_gain(speed, best_angle, accel, cap)
	if best <= 0 then
		return reset_strafe()
	end
	-- Turning much too fast loses far more speed than a good strafe gains. Without a limit,
	-- one such frame would hide everything after it.
	local loss = math.min(best - speed_gain(speed, angle, accel, cap), best * 2)

	if not strafe or strafe.direction ~= direction then
		strafe = { direction = direction, time = 0, weight = 0, best = 0, slow = 0, fast = 0, angle = 0 }
	end
	local keep = math.exp(-frame_time / AVERAGE_TIME)
	strafe.time += frame_time
	strafe.weight = strafe.weight * keep + 1
	strafe.best = strafe.best * keep + best
	strafe.slow = strafe.slow * keep + (if angle < best_angle then loss else 0)
	strafe.fast = strafe.fast * keep + (if angle > best_angle then loss else 0)
	strafe.angle = strafe.angle * keep + math.deg(angle - best_angle)

	if strafe.time < MIN_STRAFE_TIME then
		return
	end
	local efficiency = 100 * (1 - (strafe.slow + strafe.fast) / strafe.best)
	local text, color = "Good", GREEN
	if efficiency < strafe_good:number() then
		if strafe.slow > strafe.fast then
			text, color = "Too slow", YELLOW
		else
			text, color = "Too fast", RED
		end
	end
	strafe_result = {
		time = now.time,
		text = string.format("%s %d%%", text, math.floor(math.max(efficiency, 0) + 0.5)),
		color = color,
		angle = strafe.angle / strafe.weight,
	}
end

local function frames(count)
	return if count == 1 then "1 frame" else `{count} frames`
end

local function show_jump(now, text, color)
	jump_result = { time = now.time, text = text, color = color }
end

local function show_timing(now, fog)
	local late_by = fog - 1
	local color = if fog <= 3 then YELLOW else RED
	if fog == 1 then
		show_jump(now, "1 FOG\nPerfect", GREEN)
	elseif early_by and early_by <= late_by then
		show_jump(now, `{fog} FOG\nToo early by {frames(early_by)}`, color)
	else
		show_jump(now, `{fog} FOG\nToo late by {frames(late_by)}`, color)
	end
end

local function update_jump(now)
	local jump_held = has(now.buttons, IN_JUMP)
	-- The game gives 268 from a jump and 299 from a long jump, minus the gravity of the frame.
	local jumping = jump_held and now.velocity.z > 200 and now.velocity.z < 300

	if not last.on_ground and jump_held and not has(last.buttons, IN_JUMP) then
		early_frame, early_time = frame, now.time
	end

	if now.on_ground then
		if not last.on_ground then
			ground_frames, ground_time = 1, now.time
			early_by = nil
			if early_frame and now.time - early_time <= EARLY_TIME then
				-- The best frame for the press is the next one.
				early_by = frame + 1 - early_frame
			end
		elseif ground_frames then
			ground_frames += 1
			if now.time - ground_time > MAX_GROUND_TIME then
				if early_by then
					show_jump(now, `No jump\nToo early by {frames(early_by)}`, RED)
				end
				ground_frames = nil
			end
		end
		return
	end

	if last.on_ground then
		if ground_frames then
			if jumping then
				show_timing(now, ground_frames)
			elseif has(last.buttons, IN_DUCK) and now.origin.z - last.origin.z > 10 then
				-- Letting go of duck before the player is fully ducked moves the player 18 units up.
				-- This needs a frame for pressing duck, so the best is 2 FOG.
				show_jump(now, `{ground_frames} FOG\nDucktap`, if ground_frames <= 2 then GREEN else YELLOW)
			end
		end
	elseif jumping and last.velocity.z <= 0 then
		-- Landed and jumped within the same move, which has no friction either.
		show_timing(now, 1)
	else
		return
	end
	ground_frames, early_frame, early_by = nil, nil, nil
end

local function forget_player()
	last = nil
	ground_frames, early_frame, early_by = nil, nil, nil
	reset_strafe()
end

local function forget_all()
	forget_player()
	strafe_result, jump_result, settings = nil, nil, nil
end

local function read_player()
	local player = bxt.player_entity()
	if not player or player.movetype ~= MOVETYPE_WALK or player.waterlevel >= 2 or player.health <= 0 then
		return nil
	end
	local flags = player.flags
	return {
		time = bxt.time(),
		origin = player.origin,
		velocity = player.velocity,
		yaw = math.rad(player.v_angle.y),
		buttons = player.button,
		on_ground = has(flags, FL_ONGROUND),
		ducking = has(flags, FL_DUCKING),
		friction = player.friction,
		maxspeed = player.maxspeed or 0, -- Some versions of the game don't have it.
	}
end

bxt.on("frame", function()
	if not strafe_enabled:bool() and not jump_enabled:bool() then
		return forget_all()
	end

	local now = read_player()
	if not now then
		return forget_player()
	end
	if not last then
		last = now
		return
	end

	local elapsed = now.time - last.time
	if elapsed < 0 or elapsed > 0.25 then
		-- A loaded save, or the game was stuck for a moment.
		forget_player()
		last = now
		return
	end
	if elapsed == 0 and now.origin == last.origin and now.velocity == last.velocity then
		return -- Paused.
	end

	frame += 1
	frame_time = if frame_time then frame_time + (elapsed - frame_time) * 0.2 else elapsed

	-- A move that starts and ends on the ground isn't air strafing.
	if not (last.on_ground and now.on_ground) then
		update_strafe(now)
	else
		reset_strafe()
	end
	update_jump(now)
	last = now
end)

bxt.on("map", forget_all)

local function draw_centered(hud, x, y, text, color)
	for line in string.gmatch(text, "[^\n]+") do
		hud:text(x - hud:text_width(line) // 2, y, line, color[1], color[2], color[3])
		y += hud.line_height
	end
end

local function visible(result, time, duration)
	return result and time >= result.time and time - result.time <= duration
end

bxt.on("hud", function(hud)
	local time = bxt.time()

	if strafe_enabled:bool() and visible(strafe_result, time, STRAFE_SHOW_TIME) then
		local x, y = hud:place(0, hud.line_height * 3, strafe_offset:string(), strafe_anchor:string())
		draw_centered(hud, x, y, strafe_result.text, strafe_result.color)

		-- The mark is left of the line when turning too slow and right of it when too fast. The ends are 10 degrees.
		local width = hud.width // 12
		y += hud.line_height
		draw_centered(hud, x - width, y, "[", GREEN)
		draw_centered(hud, x, y, "|", GREEN)
		draw_centered(hud, x + width, y, "]", GREEN)
		local mark = math.clamp(strafe_result.angle / 10, -1, 1)
		draw_centered(hud, x + math.floor(mark * width + 0.5), y, "o", strafe_result.color)
	end

	if jump_enabled:bool() and visible(jump_result, time, JUMP_SHOW_TIME) then
		local x, y = hud:place(0, hud.line_height * 6, jump_offset:string(), jump_anchor:string())
		draw_centered(hud, x, y, jump_result.text, jump_result.color)
	end
end)
