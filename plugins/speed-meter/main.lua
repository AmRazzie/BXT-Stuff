-- [Plugins] Added start: this whole file is new, it isn't in the original Bunnymod XT.
-- Shows the current and the best horizontal speed. A small example to start your own plugin from.

local enabled = bxt.cvar("bxt_speed_meter_enabled", "1")
local offset = bxt.cvar("bxt_speed_meter_offset", "")
local anchor = bxt.cvar("bxt_speed_meter_anchor", "0 0.5")

local best = 0

bxt.command("bxt_speed_meter_reset", function()
	best = 0
	bxt.print("The best speed was reset.")
end)

bxt.on("map", function()
	best = 0
end)

bxt.on("hud", function(hud)
	if not enabled:bool() then
		return
	end

	local velocity = bxt.player().velocity
	local speed = math.sqrt(velocity.x ^ 2 + velocity.y ^ 2)
	best = math.max(best, speed)

	local x, y = hud:place(10, 0, offset:string(), anchor:string())
	hud:text(x, y, string.format("Speed: %.1f\nBest: %.1f", speed, best))
end)
-- [Plugins] Added end.
