# Promo cut list, sourced by edit.sh: the order and timing of every shot in the montage.
# seg <name> <clip> <start> <dur> <zoom-from> <zoom-to> [speed] [caption]; times come from the .marks files.
card 0.9 "TYMPANICZ" "audiobooks  ·  music  ·  podcasts  ·  ebooks"
seg home     desktop     "$(at desktop home)"              1.1 1.00 1.12 1   "Your whole library."
seg scroll   desktop     "$(at desktop scroll)"            0.7 1.18 1.05 1.4
seg music    desktop     "$(at desktop music)"             0.6 1.05 1.15 1   "Books. Music. Podcasts."
seg pods     desktop     "$(at desktop podcasts)"          0.45 1.15 1.05 1
seg ember    home-ember  0.6                               0.45 1.10 1.16 1  "Theme"
seg sakura   home-sakura 0.6                               0.45 1.16 1.10 1  "everything."
seg lagoon   home-lagoon "$(at home-lagoon library)"       0.4 1.05 1.12 1
seg amoled   home-amoled "$(at home-amoled library)"       0.4 1.12 1.05 1
seg light    home-default-light 0.6                        0.4 1.05 1.12 1
seg switch   themes      "$(at themes settings)"           2.0 1.00 1.08 4.5 "Colors from your wallpaper."
seg item     desktop     "$(at desktop item)"              0.9 1.25 1.05 1.6
seg now      desktop     "$(at desktop nowplaying)"        1.3 1.00 1.15 1   "Made to be looked at."
seg stats    desktop     "$(at desktop stats)"             0.8 1.15 1.00 1   "Every minute, counted."
phone mobile "$(at mobile scroll)" 1.8 "And on your phone."
card 1.6 "Tympanicz" "Linux  ·  Windows  ·  macOS  ·  Android"
