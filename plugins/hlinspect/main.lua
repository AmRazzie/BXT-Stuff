-- [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
-- HLInspect as a plugin: shows what the monsters are doing and why.
-- Original: https://github.com/hobokenn/hlinspect
--
-- HLInspect is licensed under the GNU GPL version 3, and so is this port. See LICENSE.txt.

local game = require("game")
local TASKS = require("tasks")

local STATE_NONE, STATE_COMBAT, STATE_PRONE, STATE_DEAD = 0, 2, 5, 8

local SOUND_NAMES = {
	{ 1, "Combat" }, { 2, "World" }, { 4, "Player" }, { 8, "Carcass" }, { 16, "Meat" }, { 32, "Danger" }, { 64, "Garbage" },
}

local nodes = bxt.cvar("hli_nodes", "0")
local node_links = bxt.cvar("hli_node_links", "1")
local cine = bxt.cvar("hli_cine", "0")
local cine_possess = bxt.cvar("hli_cine_possess", "1")
-- These don't have a variable in the original, where they are always on.
local routes = bxt.cvar("hli_routes", "0")
local bbox = bxt.cvar("hli_bbox", "0")
local sounds = bxt.cvar("hli_sounds", "0")
local sound_links = bxt.cvar("hli_sound_links", "0")
local bigmomma = bxt.cvar("hli_bigmomma", "0")

local tracked = {} -- Monsters with the text next to them.
local radius_all = false
local radius_shown = {} -- Scripted sequences with their radius.

local function number_or_none(value)
	return if value then string.format("%g", value) else "?"
end

local function remove_missing(list)
	for i = #list, 1, -1 do
		if not list[i].valid then
			table.remove(list, i)
		end
	end
end

local function index_of(list, entity)
	for i, other in list do
		if other.index == entity.index then
			return i
		end
	end
	return nil
end

-- HUD.

local function draw_sounds(hud)
	for _, sound in game.sounds() do
		local x, y = bxt.to_screen(sound.origin)
		if x then
			local names = {}
			for _, entry in SOUND_NAMES do
				if bit32.btest(sound.kind, entry[1]) then
					table.insert(names, entry[2])
				end
			end
			hud:text(x, y, if #names > 0 then table.concat(names, " ") else tostring(sound.kind), 255, 180, 30)
		end
	end
end

local function draw_monster(hud, entity)
	local x, y = bxt.to_screen(entity.origin)
	local monster = game.monster(entity)
	if not x or not monster then
		return
	end

	local function line(text, r, g, b)
		hud:text(x, y, text, r or 255, g or 180, b or 30)
		y += hud.line_height
	end

	line("State: " .. (game.STATES[monster.state] or tostring(monster.state)), 0, 255, 0)
	local schedule, task, data = game.schedule(monster)
	if schedule then
		line("Schedule: " .. schedule)
	end
	if task then
		line(`Task: {TASKS[task + 1] or "#" .. task} ({number_or_none(data)})`)
	end

	local angles, origin = entity.angles, entity.origin
	line(string.format("%g %g", angles.x, angles.y))
	line(string.format("%g %g %g", origin.x, origin.y, origin.z))

	local interruptible = game.script(monster.cine)
	if interruptible ~= nil then
		line(if interruptible then "Interruptible" else "Uninterruptible")
	end
	line(if bxt.in_pvs(entity) then "In PVS" else "Not in PVS", 255, 255, 0)
end

bxt.on("hud", function(hud)
	remove_missing(tracked)
	for _, entity in tracked do
		draw_monster(hud, entity)
	end
	if sounds:bool() then
		draw_sounds(hud)
	end
end)

-- World.

local function draw_nodes(world)
	local graph = game.graph()
	world:color(255, 0, 255, 51)
	for _, origin in graph.nodes do
		world:pyramid(origin, 10, 20)
	end

	if node_links:bool() then
		world:lines(graph.links)
		for _, entity in graph.entities do
			if entity.valid then
				local origin = entity.origin
				world:box(origin + entity.mins, origin + entity.maxs)
			end
		end
	end
end

local function draw_scripts(world)
	world:color(255, 0, 0, 51)
	for _, entity in bxt.entities("scripted_sequence") do
		local origin = entity.origin
		local interruptible, radius = game.script(entity.private_data)
		if interruptible then
			-- Upside down.
			world:pyramid(origin + vector.create(0, 0, 20), 10, -20)
		else
			world:pyramid(origin, 10, 20)
		end
		if radius and (radius_all or index_of(radius_shown, entity)) then
			world:sphere(origin, radius)
		end
	end
end

local function draw_monsters(world)
	local route_lines, script_lines, sound_lines = {}, {}, {}
	local sound_position = if sound_links:bool() then game.sound_positions() else nil
	local show_scripts = cine:bool() and cine_possess:bool()

	for _, entity in bxt.entities("monster_*") do
		if bbox:bool() then
			-- These are more accurate than absmin and absmax, for example for alien grunts.
			local origin = entity.origin
			world:color(0, 255, 0)
			world:line_width(1)
			world:wirebox(origin + entity.mins, origin + entity.maxs)
		end
		if not (routes:bool() or show_scripts or sound_position) then
			continue
		end

		local monster = game.monster(entity)
		if not monster then
			continue
		end

		local route = if routes:bool() then game.route(monster) else nil
		if route then
			for i = 2, #route do
				table.insert(route_lines, route[i - 1])
				table.insert(route_lines, route[i])
			end
		end

		if show_scripts and monster.cine ~= 0 then
			local script = bxt.entity_from_address(monster.cine)
			if script then
				table.insert(script_lines, script.origin)
				table.insert(script_lines, entity.origin)
			end
		end

		local state = monster.state
		if sound_position and state ~= STATE_DEAD and state ~= STATE_NONE and state ~= STATE_PRONE then
			-- The other monsters don't listen, and the first sound in their list would be wrong.
			if state == STATE_COMBAT or bxt.in_pvs(entity) then
				local sound = sound_position(monster.audible)
				if sound then
					table.insert(sound_lines, entity.origin)
					table.insert(sound_lines, sound)
				end
			end
		end
	end

	world:line_width(4)
	world:color(0, 255, 0)
	world:lines(route_lines)
	world:color(255, 0, 0)
	world:lines(script_lines)
	world:line_width(3)
	world:color(128, 204, 255)
	world:lines(sound_lines)
	world:line_width(1)
end

bxt.on("world", function(world)
	if nodes:bool() then
		draw_nodes(world)
	end
	if cine:bool() then
		remove_missing(radius_shown)
		draw_scripts(world)
	end
	if routes:bool() or bbox:bool() or sound_links:bool() or (cine:bool() and cine_possess:bool()) then
		draw_monsters(world)
	end
	if bigmomma:bool() then
		world:color(204, 102, 179)
		for _, entity in bxt.entities("info_bigmomma*") do
			world:pyramid(entity.origin, 50, 100)
		end
	end
end)

bxt.on("map", game.forget_graph)

-- Commands.

local function describe(entity)
	local name = `{entity.index}: {entity.classname or ""}`
	return if entity.targetname then `{name} - {entity.targetname}` else name
end

bxt.command("hli_npc_track_add", function()
	local origin, angles = bxt.view()
	local trace = bxt.trace(origin, origin + bxt.angle_vectors(angles) * 8192)
	local entity = trace and trace.entity
	if not entity or string.sub(entity.classname or "", 1, 8) ~= "monster_" then
		bxt.print("Aim at a monster.")
		return
	end

	if not index_of(tracked, entity) then
		table.insert(tracked, entity)
	end
	bxt.print("Tracking " .. describe(entity))
end)

bxt.command("hli_npc_track_del", function()
	table.clear(tracked)
end)

bxt.command("hli_npc_track_list", function()
	remove_missing(tracked)
	for _, entity in tracked do
		bxt.print(describe(entity))
	end
	if #tracked == 0 then
		bxt.print("No monsters are tracked.")
	end
end)

local function nearest_script(list)
	local player = bxt.player_entity()
	if not player then
		return nil
	end

	local nearest, nearest_distance = nil, math.huge
	for _, entity in list do
		local offset = entity.origin - player.origin
		local distance = vector.magnitude(vector.create(offset.x, offset.y, 0))
		if distance < nearest_distance then
			nearest, nearest_distance = entity, distance
		end
	end
	return nearest
end

bxt.command("hli_cine_radius_all", function()
	radius_all = true
end)

bxt.command("hli_cine_radius_nearest_add", function()
	local script = nearest_script(bxt.entities("scripted_sequence"))
	if not script then
		bxt.print("There are no scripted sequences.")
		return
	end
	if not index_of(radius_shown, script) then
		table.insert(radius_shown, script)
	end
	bxt.print("Showing the radius of " .. describe(script))
end)

bxt.command("hli_cine_radius_nearest_del", function()
	remove_missing(radius_shown)
	local script = nearest_script(radius_shown)
	if script then
		table.remove(radius_shown, index_of(radius_shown, script))
	end
end)

bxt.command("hli_cine_radius_clear", function()
	radius_all = false
	table.clear(radius_shown)
end)

bxt.command("hli_status", function()
	local found = game.describe()
	bxt.print(`Game build: {bxt.build()}`)
	bxt.print("Monsters: " .. found.monsters)
	bxt.print("Routes: " .. found.routes)
	bxt.print("Sounds: " .. found.sounds)
	bxt.print("Nodes: " .. found.nodes)
end)
-- [Plugins] Added end.
