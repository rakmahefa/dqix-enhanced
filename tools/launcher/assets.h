// The launcher's artwork and fonts, compiled into the executable.
// The arrays themselves are generated at build time by embed_assets.py.
#pragma once

namespace assets {

extern const int kBackgroundWidth;
extern const int kBackgroundHeight;
extern const unsigned char kBackgroundRgb[]; // width * height, 3 bytes per pixel

extern const unsigned char kHeadingFont[];
extern const unsigned int kHeadingFontSize;
extern const unsigned char kBodyFont[];
extern const unsigned int kBodyFontSize;

} // namespace assets
