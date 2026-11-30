# Promo scenes, sourced by record.sh: what to click in each recorded session.
# Coordinates are screen pixels for the sizes given to start_session (UI scaled 1.5x);
# each step is marked in <session>.marks for the editor (edit.sh).
NAV_X=90; HOME_Y=120; STATS_Y=324; SETTINGS_Y=459; BOOKS_Y=576; MUSIC_Y=645; PODS_Y=711

# Throwaway first run: the very first recording of a fresh X display came out black for ~10 s.
start_session warmup "$THEMES/aurora.json" 1440 900; pause 3; end_session

# Desktop tour on an image theme: home shelves, library grid, item, playback, now playing.
start_session desktop "$THEMES/aurora.json" 1440 900
mark home; shot home; pause 1.2
hover 516 315; pause 0.8; shot hover
click $NAV_X $BOOKS_Y; mark library; pause 1.2; shot library
scroll 900 8 5; mark scroll; pause 1; shot scrolled
scroll 900 8 4; pause 0.6
click 516 315; mark item; pause 1.5; shot item
click 369 500; mark play; pause 1.5; shot playing
click $NAV_X $MUSIC_Y; mark music; pause 1.2; shot music
click $NAV_X $PODS_Y; mark podcasts; pause 1.2; shot podcasts
click $NAV_X $STATS_Y; mark stats; pause 1.5; shot stats
click 72 830; mark nowplaying; pause 2.5; shot nowplaying
end_session

# Live theme switching from the Settings page.
start_session themes "$THEMES/lagoon.json" 1440 900
click $NAV_X $SETTINGS_Y; pause 1.2; mark settings; shot settings
for xy in "831 237" "1081 237" "462 165" "831 165" "711 237" "955 237"; do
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
click 261 588; mark play; pause 1.5; shot playing
click 285 1060; mark nowplaying; pause 2; shot nowplaying
end_session
