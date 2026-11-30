# Promo scenes, sourced by record.sh: what to click in each recorded session.
# Coordinates are for the window sizes given to start_session; each step is marked for the editor (edit.sh).

# Desktop tour on an image theme: home shelves, library grid, item, playback, now playing.
start_session desktop "$THEMES/aurora.json" 1280 800
mark home; shot home; pause 1.5
hover 400 260; pause 0.8; shot hover
click 120 404; mark library; pause 1.5; shot library
scroll 700 6 5; mark scroll; pause 1; shot scrolled
scroll 700 6 4; pause 0.5
click 360 260; mark item; pause 1.5; shot item
xdotool key Escape; pause 0.5
hover 360 260; pause 0.3; click 420 330; mark play; pause 2; shot playing
click 640 760; mark nowplaying; pause 2; shot nowplaying
xdotool key Escape; pause 0.5
click 120 210; mark stats; pause 1.5; shot stats
click 120 298; mark settings; pause 1.5; shot settings
end_session

# Live theme switching from the Settings page.
start_session themes "$THEMES/lagoon.json" 1280 800
click 120 298; pause 1.5; mark settings; shot settings
for x in 330 450 570 690 810 930; do click $x 120; mark "theme-$x"; pause 1.2; shot "theme-$x"; done
end_session

# One home screen per theme, for quick cuts.
for t in aurora lagoon ember sakura; do
  start_session "home-$t" "$THEMES/$t.json" 1280 800
  mark home; pause 1.5; shot home
  click 120 404; mark library; pause 1.5; shot library
  end_session
done
for t in default-light amoled; do
  start_session "home-$t" "$BUILTIN/$t.json" 1280 800
  mark home; pause 1.5; shot home
  click 120 404; mark library; pause 1.5; shot library
  end_session
done

# Phone layout.
start_session mobile "$THEMES/sakura.json" 420 860 --mobile
mark home; pause 1.5; shot home
scroll 210 5 5; pause 1; shot scrolled
click 210 300; mark item; pause 1.5; shot item
end_session
