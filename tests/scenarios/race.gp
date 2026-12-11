# a race from power-on (CLASSIC race 1: three laps): READY, the countdown, the laps, her keys, the final lap, the
# finish and the cup
wav race.wav
wait 1500
shot ready.png
expect playing 1
expect state 0
expect count 4
expect style 0
expect laps 3
wait 2400
shot count.png
expect state 0
wait 3500
expect state 1
expect lap 1
shot lap1.png
key w7 down
wait 60
key w7 up
tapkey w9
tapkey b3
wait 150
shot keys.png
expect keyglow12 >50
wait 36000
expect lap 2
shot lap2.png
tap HOME
wait 200
shot help.png
wait 6000
# KNOB 1: from AUTO (144 BPM), on from the fixed tempo nearest it (145), not from 70; all the way down, AUTO again
spin K1 2
wait 100
expect tempo 18
expect bpm 155
shot knob.png
spin K1 -18
wait 100
expect tempo 0
expect bpm 144
spin K1 -1
wait 100
expect tempo 15
expect bpm 140
spin K1 -15
wait 100
expect tempo 0
expect bpm 144
wait 36000
shot lap3.png
expect lap 3
wait 26000
expect state >1
shot finish.png
wait 1000
expect state 4
shot cup.png
wavstop
expect peak_db_max -0.2
expect peak_db_min -20
tap PLAY
wait 300
expect playing 0
shot paused.png
tap PLAY
wait 200
expect playing 1
