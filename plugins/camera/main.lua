-- [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
-- A camera in the level, with its view in a corner of the screen.

local show = bxt.cvar("bxt_camera", "1")
local size = bxt.cvar("bxt_camera_size", "0.3")
local position = bxt.cvar("bxt_camera_position", "topleft")
local fov = bxt.cvar("bxt_camera_fov", "90")
local show_player = bxt.cvar("bxt_camera_player", "1")
local far_entities = bxt.cvar("bxt_camera_far_entities", "1")
local far_effects = bxt.cvar("bxt_camera_far_effects", "1")

local MARGIN = 10

-- One for each map, so the camera is still there after loading a save or coming back to the map.
local cameras = {}
local taken = false

-- Also replaces values that aren't numbers.
local function clamp(value, min, max)
	if value ~= value then
		return min
	end
	return math.clamp(value, min, max)
end

local function place(origin, angles)
	local map = bxt.map()
	if map == "" then
		print("Load a map first.")
		return
	end
	cameras[map] = { origin = origin, angles = angles }
	print(string.format("Placed the camera. To put it here again: bxt_camera_set %.2f %.2f %.2f %.2f %.2f",
		origin.x, origin.y, origin.z, angles.x, angles.y))
	if not show:bool() then
		print("Its view is hidden, bxt_camera 1 shows it.")
	end
end

bxt.command("bxt_camera_place", function()
	local origin, angles = bxt.view()
	place(origin, vector.create(angles.x, angles.y, 0))
end)

bxt.command("bxt_camera_set", function(...)
	local values = {}
	for i, text in { ... } do
		local value = tonumber(text)
		if not value or value ~= value or math.abs(value) > 100000 then
			values = {}
			break
		end
		values[i] = value
	end
	if #values ~= 5 then
		print("Usage: bxt_camera_set <x> <y> <z> <pitch> <yaw>")
		return
	end
	place(vector.create(values[1], values[2], values[3]), vector.create(values[4], values[5], 0))
end)

bxt.command("bxt_camera_remove", function()
	cameras[bxt.map()] = nil
end)

local function picture(hud)
	local scale = clamp(size:number(), 0.05, 1)
	local width = math.floor(hud.width * scale)
	local height = math.floor(hud.height * scale)
	-- A big picture has no room for the margin.
	local margin_x = math.min(MARGIN, hud.width - width)
	local margin_y = math.min(MARGIN, hud.height - height)

	local corner = string.lower(position:string())
	local x = if string.find(corner, "right", 1, true) then hud.width - width - margin_x else margin_x
	local y = if string.find(corner, "bottom", 1, true) then hud.height - height - margin_y else margin_y
	return x, y, width, height
end

bxt.on("hud", function(hud)
	local camera = show:bool() and cameras[bxt.map()]
	if not camera then
		bxt.camera(nil)
		taken = false
		return
	end

	local x, y, width, height = picture(hud)
	local ok = bxt.camera({
		origin = camera.origin,
		angles = camera.angles,
		x = x,
		y = y,
		width = width,
		height = height,
		fov = clamp(fov:number(), 10, 150),
		player = show_player:bool(),
		far_entities = far_entities:bool(),
		far_effects = far_effects:bool(),
	})
	if not ok and not taken then
		print("Another plugin is using the camera, so this one can't be shown.")
	end
	taken = not ok
end)
-- [Plugins] Added end.
