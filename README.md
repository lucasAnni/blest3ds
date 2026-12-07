# Блестяшки 3DS ✨ (Blestyashki 3DS)

"Good morning!" glitter greeting cards — the kind your mom sends on WhatsApp — as a Nintendo 3DS homebrew app.

Pick one of 50 cards, flick it up with the stylus (or press SEND), type who it's for, and it flies away in a sealed
envelope. If the console is online, the card shows up on **https://candles3ds.github.io/#cards** under that name.

- 50 cards made from real Wikimedia Commons photos, with glitter, gold frames and gold script added
- The text on the cards is Russian (that's the vibe); English subtitles at the bottom, toggle with **X**
- Stereoscopic 3D: the text floats above the photo, the sparkles above the text
- Music-box waltz, toggle with **Y**
- Works on Old 3DS and New 3DS

## Install
Download `blest3ds.3dsx` from [Releases](../../releases) and put it in `/3ds/` on your SD card. Open it from the Homebrew Launcher.

## Controls
| | |
|---|---|
| D-pad / Circle Pad / touch | choose a card |
| L / R | previous / next page |
| flick the selected card up, A or SEND | send |
| X | English subtitles |
| Y | music |
| START | exit |

## Build
Needs devkitPro (libctru, citro2d, citro3d, 3ds-curl, 3ds-mbedtls) and Python with Pillow and NumPy.

```
python tools/make_cards.py <this folder> <website folder>   # cards, UI atlas, sounds (already generated in the repo)
make
```

The website lives in [candles3ds/candles3ds.github.io](https://github.com/candles3ds/candles3ds.github.io)
(`postcards.js`, `supabase_cards.sql`). The Supabase key in `source/config.h` is the public "publishable" key.

## Credits
Photos: Wikimedia Commons, see [assets/CREDITS.txt](assets/CREDITS.txt) for authors and licenses (CC0, public domain,
CC BY, CC BY-SA). The modified cards are shared under the same terms. Code: MIT.
