# Design-language screenshots, sourced by record.sh with SCENES=scenes-forest.sh and SCALE=1.15:
# the Forest theme with the vertical taskbar (docked left and right) on desktop, and the phone layout.
# Taskbar entry centers in screen pixels for a 1600x1000 window at scale 1.15.
BAR_X=52; HOME_Y=220; LIBRARY_Y=301; PLAYLISTS_Y=400; DOWNLOADS_Y=515; STATS_Y=706; SETTINGS_Y=866

start_session warmup "$BUILTIN/forest.json" 1600 1000; pause 3; end_session

start_session forest-desktop "$BUILTIN/forest.json" 1600 1000
mark home; pause 2; shot home
click $BAR_X $LIBRARY_Y; mark library; pause 1.5; shot library
click 230 420; mark item; pause 1.5; shot item
click 534 507; mark play; pause 2; shot playing
click 158 935; mark nowplaying; pause 2.5; shot nowplaying
xdotool key Escape; pause 1
click $BAR_X $STATS_Y; mark stats; pause 1.5; shot stats
click $BAR_X $SETTINGS_Y; mark settings; pause 1.5; shot settings
end_session

CONF_EXTRA=$'[ui]\ntaskbarRight=true'
start_session forest-right "$BUILTIN/forest.json" 1600 1000
mark home; pause 2; shot home
click $((1600 - BAR_X)) $LIBRARY_Y; mark library; pause 1.5; shot library
end_session
CONF_EXTRA=""

SCALE_SAVED=$QT_SCALE_FACTOR; export QT_SCALE_FACTOR=1.5
start_session forest-mobile "$BUILTIN/forest.json" 570 1200 --mobile
mark home; pause 2; shot home
click 188 45; mark library; pause 1.5; shot library
click 300 45; mark playlists; pause 1.5; shot playlists
end_session
export QT_SCALE_FACTOR=$SCALE_SAVED
