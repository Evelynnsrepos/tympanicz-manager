# Promo scenes, sourced by record.sh: what to click in each recorded session.
# Coordinates are screen pixels for the sizes given to start_session (UI scaled 1.5x);
# each step is marked in <session>.marks for the editor (edit.sh).
NAV_X=90; HOME_Y=120; STATS_Y=324; SETTINGS_Y=459; BOOKS_Y=576; MUSIC_Y=645; PODS_Y=711

# Desktop tour on an image theme: home shelves, library grid, item, playback, now playing.
start_session desktop "$THEMES/aurora.json" 1440 900
mark home; shot home; pause 1.2
hover 516 315; pause 0.8; shot hover
click $NAV_X $BOOKS_Y; mark library; pause 1.2; shot library
scroll 900 8 5; mark scroll; pause 1; shot scrolled
scroll 900 8 4; pause 0.6
click 516 315; mark item; pause 1.5; shot item
xdotool key Escape; pause 0.6
hover 516 315; pause 0.4; click 624 420; mark play; pause 2; shot playing
click 72 830; mark nowplaying; pause 2.5; shot nowplaying
xdotool key Escape; pause 0.6
click $NAV_X $MUSIC_Y; mark music; pause 1.2; shot music
click $NAV_X $PODS_Y; mark podcasts; pause 1.2; shot podcasts
click $NAV_X $STATS_Y; mark stats; pause 1.5; shot stats
end_session

# Live theme switching from the Settings page.
start_session themes "$THEMES/lagoon.json" 1440 900
click $NAV_X $SETTINGS_Y; pause 1.2; mark settings; shot settings
for xy in "931 237" "1176 237" "462 165" "831 165" "1051 237" "813 237"; do
  click $xy; mark "theme-${xy% *}"; pause 1.2; shot "theme-${xy% *}"
done
end_session

# One home screen and library per theme, for quick cuts.
for t in "$THEMES/aurora" "$THEMES/lagoon" "$THEMES/ember" "$THEMES/sakura" "$BUILTIN/default-light" "$BUILTIN/amoled"; do
  start_session "home-${t##*/}" "$t.json" 1440 900
  mark home; pause 1.5; shot home
  click $NAV_X $BOOKS_Y; mark library; pause 1.5; shot library
  end_session
done

# Phone layout.
start_session mobile "$THEMES/sakura.json" 570 1200 --mobile
mark home; pause 1.5; shot home
scroll 285 5 5; mark scroll; pause 1; shot scrolled
scroll 285 5 4; pause 0.6
click 135 240; mark item; pause 1.5; shot item
click 258 632; mark play; pause 1.5; shot playing
click 285 1095; mark nowplaying; pause 2; shot nowplaying
end_session
