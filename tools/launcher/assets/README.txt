Launcher artwork and fonts
==========================

  launcher-bg.png   Original key-art painted for this launcher: a celestial
                    observatory above the sea, in the Dragon Quest IX palette.
                    Made for the project, not taken from the game.

  fonts/Marcellus-Regular.ttf   headings (SIL Open Font License 1.1)

The body face is the game's shared Nunito SemiBold at fonts/small.ttf
(SIL Open Font License 1.1, notice in fonts/LICENSE-nunito.txt).

embed_assets.py turns these files into the C++ arrays compiled into
dqix-launcher, so the release archive never needs to carry them separately.
