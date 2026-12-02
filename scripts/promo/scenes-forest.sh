# Design-language screenshots, sourced by record.sh with SCENES=scenes-forest.sh: the Forest theme
# on phone and desktop (home, library, an item, playing with the disc mini player, now playing).
start_session warmup "$BUILTIN/forest.json" 1440 900; pause 3; end_session

start_session forest-mobile "$BUILTIN/forest.json" 570 1200 --mobile
mark home; pause 2; shot home
click 135 240; mark item; pause 1.5; shot item
click 261 588; mark play; pause 2; shot playing
xdotool key Escape; pause 1; shot miniplayer
click 285 1060; mark nowplaying; pause 2.5; shot nowplaying
end_session

start_session forest-desktop "$BUILTIN/forest.json" 1440 900
mark home; pause 2; shot home
click 90 576; mark library; pause 1.5; shot library
click 516 315; mark item; pause 1.5; shot item
click 369 500; mark play; pause 2; shot playing
click 72 830; mark nowplaying; pause 2.5; shot nowplaying
end_session
