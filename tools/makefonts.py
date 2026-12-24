# Makes fonts.h: letters as small pictures, from Montserrat Light (Open Font License, see licenses/).
from PIL import Image, ImageDraw, ImageFont
P="/usr/share/fonts/truetype/google-fonts/ofl/montserrat/Montserrat[wght].ttf"
F=[("F_BIG",40,300),("F_MID",27,400),("F_SMALL",20,500)]
out=["/* made by tools/makefonts.py from Montserrat (Open Font License, see licenses/) */",
"typedef struct { unsigned short w; short ox; unsigned short adv; unsigned int at; } Glyph;",
"typedef struct { int h, base; const Glyph *g; const unsigned char *px; } Font;","enum { "+", ".join(f[0] for f in F)+", F_COUNT };"]
M={}
for n,s,wt in F:
    f=ImageFont.truetype(P,s); f.set_variation_by_axes([wt]); asc,desc=f.getmetrics(); h=asc+desc; px=bytearray(); gl=[]
    for i in range(32,127):
        c=chr(i); x0,_,x1,_=f.getbbox(c); x0=min(0,x0)-1; w=max(1,int(x1-x0+2))
        im=Image.new("L",(w,h),0); ImageDraw.Draw(im).text((-x0,0),c,font=f,fill=255)
        gl.append((w,int(x0),round(f.getlength(c)+s*.03),len(px))); px+=im.tobytes()
    out.append("static const Glyph %s_G[95]={%s};"%(n,",".join("{%d,%d,%d,%d}"%g for g in gl)))
    out.append("static const unsigned char %s_P[%d]={"%(n,len(px)))
    for i in range(0,len(px),48): out.append(",".join(map(str,px[i:i+48]))+",")
    out.append("};"); M[n]=(h,asc)
out.append("static const Font FONTS[F_COUNT]={"+",".join("{%d,%d,%s_G,%s_P}"%(M[n][0],M[n][1],n,n) for n,_,_ in F)+"};")
open("fonts.h","w").write("\n".join(out)+"\n")
