-- [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
-- Counts the jumps, the strafes and the time lost for each map.
--
-- The time is an estimate. Two imaginary players start with your speed at the first jump of a bunnyhop and follow
-- your path: one never has more than 1 FOG, and the other always strafes at the best angle. The time lost is how much
-- earlier they would have got to where you are. Anything else that slows you down, such as a wall, slows them too.
-- They start again from your speed when you stop bunnyhopping, because the rest of the map would hide the difference.

local stats = {}

local maps, order = {}, {}
local current = bxt.map()

local hop -- The bunnyhop: the speeds of the two imaginary players.

local function map()
	local result = maps[current]
	if not result then
		result = {
			fog_time = 0, strafe_time = 0,
			jumps = 0, perfect = 0, fog = 0, early = 0, late = 0, ducktaps = 0,
			best = 0, loss = 0,
		}
		maps[current] = result
		table.insert(order, current)
	end
	return result
end

function stats.map()
	return current
end

function stats.set_map(name)
	current = name
	hop = nil
end

function stats.reset()
	maps, order, hop = {}, {}, nil
end

function stats.stop_hop()
	hop = nil
end

-- A jump or a ducktap which starts or continues a bunnyhop.
function stats.takeoff(speed, ducktap)
	if not hop then
		hop = { fog = speed, strafe = speed, fog_pending = 0, strafe_pending = 0 }
	elseif ducktap and hop.first_friction then
		-- A ducktap can't be done without one frame of friction.
		hop.fog = math.max(hop.fog * hop.first_friction, speed)
		if hop.friction_frames == 1 then
			hop.fog_pending = 0
		end
	end
end

function stats.count_jump(fog, timing)
	local m = map()
	m.jumps += 1
	m.fog += fog
	if timing == "perfect" then
		m.perfect += 1
	elseif timing == "early" then
		m.early += 1
	else
		m.late += 1
	end
end

function stats.count_ducktap()
	map().ducktaps += 1
end

function stats.count_strafe(best, loss)
	local m = map()
	m.best += best
	m.loss += loss
end

-- One move of the player. on_ground is whether the ground slowed the player down in it. strafe is nil without a strafe,
-- or has the speed it should have gained, and a function for the most that it could gain at some speed.
function stats.move(time, before, after, on_ground, strafe)
	if not hop or before <= 0 or after <= 0 then
		hop = nil
		return
	end

	-- The same gain is smaller at a higher speed, and a loss is a part of the speed.
	local function follow(speed)
		return if after > before then speed + (after - before) * before / speed else speed * after / before
	end

	if on_ground then
		hop.friction_frames = (hop.friction_frames or 0) + 1
		hop.first_friction = hop.first_friction or math.min(after / before, 1)
	else
		hop.fog = follow(hop.fog)
	end

	if strafe and not on_ground then
		hop.strafe += strafe.best_gain(hop.strafe)
		local expected = before + strafe.gain
		if after < expected - 1 then
			hop.strafe *= after / expected -- Hit something.
		end
	else
		hop.strafe = follow(hop.strafe)
	end

	hop.fog = math.max(hop.fog, after)
	hop.strafe = math.max(hop.strafe, after)
	hop.fog_pending += time * (1 - after / hop.fog)
	hop.strafe_pending += time * (1 - after / hop.strafe)
end

-- The time on the ground only counts if the player jumps after it, so that stopping isn't lost time.
function stats.in_air()
	if hop then
		local m = map()
		m.fog_time += hop.fog_pending
		m.strafe_time += hop.strafe_pending
		hop.fog_pending, hop.strafe_pending = 0, 0
		hop.friction_frames, hop.first_friction = nil, nil
	end
end

local function percent(part, whole)
	return math.floor(math.max(part / whole, 0) * 100 + 0.5)
end

-- The stats of the current map in short lines for the screen, or nil if there are none.
function stats.map_lines()
	local m = maps[current]
	if not m then
		return nil
	end

	local lines = {
		`Last map: {current}`,
		string.format("Time lost: %.2f s", m.fog_time + m.strafe_time),
		string.format("  FOG: %.2f s", m.fog_time),
		string.format("  Strafes: %.2f s", m.strafe_time),
	}
	if m.jumps > 0 then
		table.insert(lines, `Jumps: {m.jumps}, {percent(m.perfect, m.jumps)}% with 1 FOG`)
		table.insert(lines, string.format("Average FOG: %.1f", m.fog / m.jumps))
		table.insert(lines, `Too early: {m.early}, too late: {m.late}`)
	end
	if m.ducktaps > 0 then
		table.insert(lines, `Ducktaps: {m.ducktaps}`)
	end
	if m.best > 0 then
		table.insert(lines, `Strafes: {percent(m.best - m.loss, m.best)}%`)
	end
	return lines
end

-- Returns nil if there's nothing to show.
function stats.lines()
	local lines = {}
	local fog_time, strafe_time = 0, 0

	for _, name in order do
		local m = maps[name]
		fog_time += m.fog_time
		strafe_time += m.strafe_time
		table.insert(lines, string.format("%s: %.2f s lost (FOG %.2f s, strafes %.2f s)",
			name, m.fog_time + m.strafe_time, m.fog_time, m.strafe_time))

		local details = {}
		if m.jumps > 0 then
			table.insert(details, string.format("%d jumps, %d%% with 1 FOG, average %.1f FOG, %d too early, %d too late",
				m.jumps, percent(m.perfect, m.jumps), m.fog / m.jumps, m.early, m.late))
		end
		if m.ducktaps > 0 then
			table.insert(details, `{m.ducktaps} ducktaps`)
		end
		if m.best > 0 then
			table.insert(details, `strafes {percent(m.best - m.loss, m.best)}%`)
		end
		table.insert(lines, "  " .. table.concat(details, ", "))
	end

	if #order == 0 then
		return nil
	end
	if #order > 1 then
		table.insert(lines, string.format("All maps: %.2f s lost (FOG %.2f s, strafes %.2f s)",
			fog_time + strafe_time, fog_time, strafe_time))
	end
	return lines
end

return stats
-- [Plugins] Added end.
