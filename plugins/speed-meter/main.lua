-- Shows the current and the best horizontal speed. A small example to start your own plugin from.
--
-- The folder is called speed-meter, so the names below get bxt_speed_meter_ in front:
-- bxt_speed_meter_enabled, bxt_speed_meter_offset, bxt_speed_meter_anchor and bxt_speed_meter_reset.

local enabled = bxt.cvar("enabled", "1")
local offset = bxt.cvar("offset", "")
local anchor = bxt.cvar("anchor", "0 0.5")

local best = 0

bxt.command("reset", function()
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
