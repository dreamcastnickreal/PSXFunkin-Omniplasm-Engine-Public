-- Deterministic strum jitter from GoldenInspicable.update.
-- The MCH format only stores strum transforms; character movement, camera,
-- stage effects, dodge input, and HUD behavior remain in the game runtime.
use_percent(false)

local function randomAt(beat, lane, salt)
	local x = math.sin(beat * 12.9898 + lane * 78.233 + salt * 33.17) * 43758.5453
	return (x - math.floor(x)) * 2 - 1
end

-- GoldenInspicable uses a zero-based global strum index. The first four
-- strums are the opponent side and the next four are the player side.
-- Shake the strums with increasing seeded noise for the intro. The random
-- seed advances once per engine step, matching the bake's sample interval.
for beat = 0, 30.75, 0.25 do
	local step = math.floor(beat * 4)
	local intensity = 100 * beat / 31
	for strum = 0, 7 do
		local lane = strum % 4
		local x = randomAt(step, strum, 0) * intensity * 0.25 / 100
		local y = randomAt(step, strum, 1) * intensity / 3 / 100
		if strum < 4 then
			set { beat, x, "movex"..lane, y, "movey"..lane, plr = 2 }
		else
			set { beat, x, "movex"..lane, y, "movey"..lane, plr = 1 }
		end
	end
end

-- From beat 31 onward, reproduce the source's beat-seeded jitter and
-- exponential decay within each beat at the one-engine-step interval.
for beat = 31, 570, 0.25 do
	local cycle = math.floor(beat)
	local jitter = 90 * math.exp(-(beat - cycle) * 4)
	local instant = beat == cycle
	for strum = 0, 7 do
		local lane = strum % 4
		local x = randomAt(cycle, strum, 0) * jitter * 0.25 / 100
		local y = randomAt(cycle, strum, 1) * jitter / 3 / 100
		if strum < 4 then
			if instant then
				set { beat, x, "movex"..lane, y, "movey"..lane, plr = 2 }
			else
				ease { beat, 0.25, linear, x, "movex"..lane, y, "movey"..lane, plr = 2 }
			end
		else
			if instant then
				set { beat, x, "movex"..lane, y, "movey"..lane, plr = 1 }
			else
				ease { beat, 0.25, linear, x, "movex"..lane, y, "movey"..lane, plr = 1 }
			end
		end
	end
end
