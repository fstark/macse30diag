# font

`unscii-8.hex` holds the glyphs the ROM draws, copied unchanged from unscii-8 by viznut:

- source: [viznut/unscii](https://github.com/viznut/unscii), `fontfiles/unscii-8.hex`;
- commit `257b4dfeb50651510fe8b9cf4f151a148a4490e4`, "clarify license", 2021-02-24.

## Licence

The README of that commit:

> Licensing: You can consider it Public Domain (or CC-0) except for the files derived from or containing parts of Roman Czyborra's Unifont project (unifont.hex, hex2bdf.pl, unscii-16-full.*) which fall under GPL.

unscii-8 is not one of those files. `src/unscii.txt` of the same commit: "Everything made by me (viznut) is in the Public Domain."

## Characters

- U+0020 to U+007E: printable ASCII, 95 glyphs.
- The frame, 9 glyphs: `═` U+2550, `║` U+2551, `╔` U+2554, `╗` U+2557, `╚` U+255A, `╝` U+255D, `─` U+2500, `╟` U+255F, `╢` U+2562.
- The verdicts, 3 glyphs: `✓` U+2713 (passed), `×` U+00D7 (failed), `–` U+2013 (not tested).
- The RAM zone's bar, 2 glyphs: `█` U+2588 (done), `░` U+2591 (to do).

Each line is `CODEPOINT:16 hex digits`: eight bytes, the top row first, bit 7 the leftmost pixel. `tools/font.py` gives the frame's characters the codes 1 to 9, the verdicts 0x0E to 0x10, and the bar 0x11 and 0x12.
