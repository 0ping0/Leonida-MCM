"""Build the OFL-derived MCM-only font for VISE 1.2.0's limited glyph range.
Usage: python make_condensed_font.py input-Oswald-Bold.ttf output-LeonidaCondensed-Bold.ttf
Requires fontTools. Original Unicode codepoints are preserved. Latin-1 aliases
are used only by the narrow font renderer; ordinary text uses original UTF-8.
"""
import sys
from fontTools.ttLib import TTFont
font=TTFont(sys.argv[1])
base=font.getBestCmap().copy()
letters=list(range(0x410,0x430))+[0x401]+list(range(0x430,0x450))+[0x451,0x2026]
assert len(letters)==67 and all(c in base for c in letters)
for t in font['cmap'].tables:
    if t.isUnicode():
        for i,cp in enumerate(letters):
            t.cmap[0xa1+i]=base[cp]
for n in font['name'].names:
    vals={1:'Leonida Condensed',2:'Bold',3:'Leonida Condensed Bold 1.0',4:'Leonida Condensed Bold',6:'LeonidaCondensed-Bold',16:'Leonida Condensed',17:'Bold'}
    if n.nameID in vals:
        n.string=vals[n.nameID].encode(n.getEncoding(),errors='replace')
font.save(sys.argv[2])
verified=TTFont(sys.argv[2]).getBestCmap()
assert all(verified[0xa1+i]==base[cp] and verified[cp]==base[cp] for i,cp in enumerate(letters))
