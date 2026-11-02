function onUpdate(elapsed)
	songPos = getSongPosition()
	local currentBeat = (songPos/4000)*(curBpm/30)
	
	-- Apply circle motion when curBeat >= 628
	if curBeat >= 628 then
		started = true
		noteTweenX(defaultPlayerStrumX0, 4, ((screenWidth / 2)) + (math.sin((currentBeat) + 0) * 375), 0.001)
		noteTweenX(defaultPlayerStrumX1, 5, ((screenWidth / 2)) + (math.sin((currentBeat) + 1) * 375), 0.001)
		noteTweenX(defaultPlayerStrumX2, 6, ((screenWidth / 2)) + (math.sin((currentBeat) + 2) * 375), 0.001)
		noteTweenX(defaultPlayerStrumX3, 7, ((screenWidth / 2)) + (math.sin((currentBeat) + 3) * 375), 0.001)
		noteTweenY('defaultPlayerStrumY0', 4, ((screenHeight / 2)) + (math.cos((currentBeat) + 0) * 375), 0.001)
		noteTweenY('defaultPlayerStrumY1', 5, ((screenHeight / 2)) + (math.cos((currentBeat) + 1) * 375), 0.001)
		noteTweenY('defaultPlayerStrumY2', 6, ((screenHeight / 2)) + (math.cos((currentBeat) + 2) * 375), 0.001)
		noteTweenY('defaultPlayerStrumY3', 7, ((screenHeight / 2)) + (math.cos((currentBeat) + 3) * 375), 0.001)		
		noteTweenX(defaultOpponentStrumX0, 0, ((screenWidth / 2)) + (math.sin((currentBeat) + 4) * 375), 0.001)
		noteTweenX(defaultOpponentStrumX1, 1, ((screenWidth / 2)) + (math.sin((currentBeat) + 5) * 375), 0.001)
		noteTweenX(defaultOpponentStrumX2, 2, ((screenWidth / 2)) + (math.sin((currentBeat) + 6) * 375), 0.001)
		noteTweenX(defaultOpponentStrumX3, 3, ((screenWidth / 2)) + (math.sin((currentBeat) + 7) * 375), 0.001)
		noteTweenY('defaultOpponentStrumY0', 0, ((screenHeight / 2)) + (math.cos((currentBeat) + 4) * 375), 0.001)
		noteTweenY('defaultOpponentStrumY1', 1, ((screenHeight / 2)) + (math.cos((currentBeat) + 5) * 375), 0.001)
		noteTweenY('defaultOpponentStrumY2', 2, ((screenHeight / 2)) + (math.cos((currentBeat) + 6) * 375), 0.001)
		noteTweenY('defaultOpponentStrumY3', 3, ((screenHeight / 2)) + (math.cos((currentBeat) + 7) * 375), 0.001)
	else
		-- Return notes to default positions when not in circle motion
		-- This prevents freezing and ensures smooth transitions
		noteTweenX(defaultPlayerStrumX0, 4, defaultPlayerStrumX0, 0.5)
		noteTweenX(defaultPlayerStrumX1, 5, defaultPlayerStrumX1, 0.5)
		noteTweenX(defaultPlayerStrumX2, 6, defaultPlayerStrumX2, 0.5)
		noteTweenX(defaultPlayerStrumX3, 7, defaultPlayerStrumX3, 0.5)
		noteTweenY('defaultPlayerStrumY0', 4, defaultPlayerStrumY0, 0.5)
		noteTweenY('defaultPlayerStrumY1', 5, defaultPlayerStrumY1, 0.5)
		noteTweenY('defaultPlayerStrumY2', 6, defaultPlayerStrumY2, 0.5)
		noteTweenY('defaultPlayerStrumY3', 7, defaultPlayerStrumY3, 0.5)
		noteTweenX(defaultOpponentStrumX0, 0, defaultOpponentStrumX0, 0.5)
		noteTweenX(defaultOpponentStrumX1, 1, defaultOpponentStrumX1, 0.5)
		noteTweenX(defaultOpponentStrumX2, 2, defaultOpponentStrumX2, 0.5)
		noteTweenX(defaultOpponentStrumX3, 3, defaultOpponentStrumX3, 0.5)
		noteTweenY('defaultOpponentStrumY0', 0, defaultOpponentStrumY0, 0.5)
		noteTweenY('defaultOpponentStrumY1', 1, defaultOpponentStrumY1, 0.5)
		noteTweenY('defaultOpponentStrumY2', 2, defaultOpponentStrumY2, 0.5)
		noteTweenY('defaultOpponentStrumY3', 3, defaultOpponentStrumY3, 0.5)
	end
end