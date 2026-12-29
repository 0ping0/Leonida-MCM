"""Private, local font conversion from a user-supplied Scaleform GFX.
Requires fontTools and VISE 1.2.0's MIT-licensed ui_kit_swf_font.py parser.
No source game file or generated font is bundled with the public MCM package.
"""
import argparse, importlib.util, pathlib
from fontTools.fontBuilder import FontBuilder
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools.pens.boundsPen import BoundsPen
from fontTools.ttLib import TTFont
def import_parser(path):
 spec=importlib.util.spec_from_file_location('vise_swf_font',str(path));m=importlib.util.module_from_spec(spec);spec.loader.exec_module(m);return m
def directed_segments(m,f,gi):
 d=f['d'];s,e=f['shapes'][gi];r=m._Bits(d,s,e);nf,nl=r.ub(4),r.ub(4);x=y=0;f0=f1=0;edges=[]
 while True:
  if not r.ub(1):
   flags=r.ub(5)
   if not flags:break
   if flags&1:
    n=r.ub(5);x,y=r.sb(n),r.sb(n)
   if flags&2:f0=r.ub(nf)
   if flags&4:f1=r.ub(nf)
   if flags&8:r.ub(nl)
   if flags&16:raise ValueError('unexpected new styles in glyph')
   continue
  start=(x,y)
  if r.ub(1):
   n=r.ub(4)+2
   if r.ub(1):dx,dy=r.sb(n),r.sb(n)
   elif r.ub(1):dx,dy=0,r.sb(n)
   else:dx,dy=r.sb(n),0
   x+=dx;y+=dy;ctrl=None
  else:
   n=r.ub(4)+2;cx,cy=x+r.sb(n),y+r.sb(n);x,y=cx+r.sb(n),cy+r.sb(n);ctrl=(cx,cy)
  end=(x,y);weight=bool(f1)-bool(f0)
  if weight>0:edges.append((start,ctrl,end))
  elif weight<0:edges.append((end,ctrl,start))
  if len(edges)>20000:raise ValueError('too many outline segments')
 return edges
def contours(edges):
 by={}
 for i,(a,c,b) in enumerate(edges):by.setdefault(a,[]).append(i)
 used=set()
 for i in range(len(edges)):
  if i in used:continue
  a,c,b=edges[i];cont=[edges[i]];used.add(i)
  while b!=a:
   candidates=[j for j in by.get(b,()) if j not in used]
   if not candidates:raise ValueError('unclosed native glyph contour')
   j=candidates[0];used.add(j);cont.append(edges[j]);b=edges[j][2]
  yield cont
def make(m,f,name,out):
 extras=[0x2014,0x2013,0xab,0xbb,0x201c,0x201d,0x2019,0xd7]
 cp=list(range(32,127))+list(range(0x410,0x450))+[0x401,0x451,0x2026]+extras
 index={c:i for i,c in enumerate(f['codes'])}
 assert set(cp)<=index.keys()
 glyphs={'.notdef':TTGlyphPen(None).glyph()};metrics={'.notdef':(1024,0)};cmap={}
 def pt(p):return (round(p[0]/10),round(-p[1]/10))
 for c in cp:
  j=index[c];g='uni%04X'%c;pen=TTGlyphPen(None)
  for cont in contours(directed_segments(m,f,j)):
   pen.moveTo(pt(cont[0][0]))
   for a,control,b in cont:
    if control is None:pen.lineTo(pt(b))
    else:pen.qCurveTo(pt(control),pt(b))
   pen.closePath()
  glyphs[g]=pen.glyph()
  bound=BoundsPen(None);glyphs[g].draw(bound,None)
  metrics[g]=(max(0,round(f['adv'][j]/10)),round(bound.bounds[0]) if bound.bounds else 0)
  cmap[c]=g
 # VISE custom fonts currently load a Latin-1 range. Preserve the true
 # Cyrillic cmap as well and add the same local-only aliases used by MCM.
 for j,c in enumerate(list(range(0x410,0x430))+[0x401]+list(range(0x430,0x450))+[0x451,0x2026]+extras):
  cmap[0xa1+j]=cmap[c]
 fb=FontBuilder(2048,isTTF=True);fb.setupGlyphOrder(list(glyphs));fb.setupCharacterMap(cmap)
 fb.setupGlyf(glyphs);fb.setupHorizontalMetrics(metrics)
 asc=round(f['ascent']/10);desc=-abs(round(f['descent']/10));lead=round(f['leading']/10)
 fb.setupHorizontalHeader(ascent=asc,descent=desc,lineGap=lead)
 fb.setupNameTable({'familyName':name,'styleName':'Regular','uniqueFontIdentifier':name+' local','fullName':name,'psName':name.replace(' ','-'),'version':'Version 1.0; local conversion'})
 fb.setupOS2(sTypoAscender=asc,sTypoDescender=desc,sTypoLineGap=lead,usWinAscent=asc,usWinDescent=-desc)
 fb.setupPost();fb.setupMaxp();fb.save(out)
 q=TTFont(out);assert all(q.getBestCmap().get(x) for x in cp) and all(q.getBestCmap().get(x) for x in range(0xa1,0xec))
 print(out,len(glyphs),'glyphs',out.stat().st_size)
def main():
 ap=argparse.ArgumentParser();ap.add_argument('gfx',type=pathlib.Path);ap.add_argument('vise_parser',type=pathlib.Path);ap.add_argument('out',type=pathlib.Path);a=ap.parse_args()
 assert a.gfx.stat().st_size<=4*1024*1024
 m=import_parser(a.vise_parser);fonts,_=m._load(str(a.gfx));a.out.mkdir(parents=True,exist_ok=True)
 for face,name,filename in [('gta_art_deco_regular','Leonida Local UI Regular','GameRegular.ttf'),('gta_art_deco_condensed_bold','Leonida Local UI Condensed','GameCondensed.ttf'),('gta_art_deco_condensed_heavy','Leonida Local UI Heavy','GameHeavy.ttf')]:
  make(m,fonts[face],name,a.out/filename)
if __name__=='__main__':main()
