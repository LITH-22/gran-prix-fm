# the styles: PRESETS turns through them, each with its own sky; SELECT the next tune in the style; SAVE skips a lap
wait 7000
expect style 0
shot classic.png
spin PRESET 1
wait 400
expect style 1
expect setstyle 1
expect race 1
wait 10000
expect state 1
shot night.png
spin PRESET 1
wait 400
expect style 2
wait 9000
shot beach.png
spin SELECT 1
wait 400
expect race 2
expect style 2
# in lap 1's tune (past the countdown and the intro): SAVE taps on to the next lap (or the final lap's call)
wait 20000
expect lap 1
expect state 1
tap SAVE
wait 800
expect lap >1
shot skip.png
spin PRESET -1
wait 200
spin PRESET -1
wait 400
expect style 0
expect race 2
# back from CLASSIC round to the new styles, each with its own sky
spin PRESET -1
wait 400
expect style 6
expect race 2
wait 10000
expect state 1
shot desert.png
spin PRESET -1
wait 10400
expect style 5
shot space.png
spin PRESET -1
wait 10400
expect style 4
shot snow.png
spin PRESET -1
wait 10400
expect style 3
expect state 1
shot mountain.png
