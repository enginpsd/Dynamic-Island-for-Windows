from fontTools.ttLib import TTFont,newTable
from fontTools.pens.cu2quPen import Cu2QuPen
from fontTools.pens.ttGlyphPen import TTGlyphPen
from fontTools import subset
from fontTools.pens.basePen import decomposeQuadraticSegment
class Plain(TTGlyphPen): # her egri tek parca: ara nokta gizlenmez
    def qCurveTo(self,*p):
        if p[-1] is None: return super().qCurveTo(*p)
        for a,b in decomposeQuadraticSegment(p): super().qCurveTo((round(a[0]),round(a[1])),(round(b[0]),round(b[1])))
D="/usr/share/fonts/opentype/inter/"
U=list(range(0x20,0x7f))+list(range(0xa0,0x250))+[0x259]+list(range(0x400,0x460))+list(range(0x2010,0x2028))+[0x2030,0x2032,0x2033,0x2039,0x203a,0x20ac,0x20ba,0x2122,0x2212]
for src,fam,out in(("Inter-Regular","Island Text","inter-regular"),("Inter-SemiBold","Island Semi","inter-semibold"),("InterDisplay-SemiBold","Island Display","inter-display-semibold")):
    o=subset.Options();o.layout_features=["kern","ccmp","mark","locl"];o.name_IDs=["*"];o.notdef_outline=True;o.hinting=False
    f=TTFont(D+src+".otf");s=subset.Subsetter(o);s.populate(unicodes=U);s.subset(f)
    gs=f.getGlyphSet();order=f.getGlyphOrder();G={}
    for n in order:
        p=Plain(gs);gs[n].draw(Cu2QuPen(p,1,reverse_direction=True));G[n]=p.glyph(dropImpliedOnCurves=False)
    f["loca"]=newTable("loca");g=f["glyf"]=newTable("glyf");g.glyphOrder=order;g.glyphs=G
    for n in order:G[n].recalcBounds(g);a,_=f["hmtx"][n];f["hmtx"][n]=(a,getattr(G[n],"xMin",0))
    for t in("CFF ","VORG"):
        if t in f:del f[t]
    m=f["maxp"];m.tableVersion=0x10000
    for k in"maxZones maxTwilightPoints maxStorage maxFunctionDefs maxInstructionDefs maxStackElements maxSizeOfInstructions maxComponentElements".split():setattr(m,k,1 if k=="maxZones" else 0)
    f["post"].formatType=3;f.sfntVersion="\0\1\0\0";N=f["name"]
    for i in(16,17,21,22,25):N.removeNames(nameID=i)
    for i,v in((1,fam),(2,"Regular"),(4,fam),(6,fam.replace(" ","")+"-Regular")):N.setName(v,i,3,1,0x409)
    f["OS/2"].fsSelection=0x40|(f["OS/2"].fsSelection&0x80);f["head"].macStyle=0
    f.save("res/fonts/"+out+".ttf")
