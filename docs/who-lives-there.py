# How docs/who-lives-there.png was drawn: the shapes, greys, grain and shadows of the hermit and the robots. A recipe to copy into C, not part of the app.
from PIL import Image,ImageDraw,ImageFilter,ImageChops
import numpy as np, random

K=8; rng=np.random.default_rng(3)
def finish(im,h,dot,ratio,rim=95,side=1,base=.55):
    # im: LA-ish RGBA big. shrink to the land's own dots, add grain in columns, a lit edge, darkness toward the feet
    H=max(8,round(h/dot)); W=max(6,round(h*ratio/dot)); s=im.resize((W,H),Image.BOX); a=np.asarray(s,float); al=a[...,3]; v=a[...,0]
    sh=np.zeros_like(al); 
    if side>0: sh[:,:-1]=al[:,1:]
    else: sh[:,1:]=al[:,:-1]
    top=np.zeros_like(al); top[1:]=al[:-1]
    e=np.clip(al-sh,0,255)/255*rim+np.clip(al-top,0,255)/255*rim*.7
    g=np.linspace(1.08,base,H)[:,None]; col=rng.uniform(.8,1.2,(1,W)); gr=rng.uniform(.88,1.12,(H,W))
    v=np.where(v>150,v*gr,v*g*col*gr)+e
    v=np.clip(v,8,235); o=np.stack([v,v*.965,v*.99,np.where(al>110,255,0)],-1).astype('u1')
    return Image.fromarray(o,"RGBA").resize((W*dot,H*dot),Image.NEAREST)
def hermit(h,dot=2,rim=60):
    im=Image.new("RGBA",(120*K,170*K),(46,46,46,0)); d=ImageDraw.Draw(im)
    S=lambda P:[(x*K,y*K) for x,y in P]
    P=lambda q,v:d.polygon(S(curve(q)),fill=(v,v,v,255))
    d.line(S([(97,30),(93,110),(95,163)]),fill=(30,)*3+(255,),width=int(3.4*K))
    P([(44,58),(62,52),(76,64),(82,95),(88,130),(94,160),(60,164),(22,161),(28,125),(34,85)],44)
    P([(52,74),(66,72),(84,86),(97,90),(97,97),(80,100),(60,94)],58)
    P([(54,38),(58,25),(70,20),(82,26),(86,36),(93,43),(85,48),(66,54),(56,50)],168)
    P([(54,40),(57,27),(66,21),(62,34),(64,50),(57,50)],118)
    P([(74,37),(80,35),(87,38),(81,42),(76,42)],52)
    P([(50,46),(56,36),(60,48),(62,62),(52,64)],40)
    P([(64,49),(74,51),(86,48),(90,56),(88,68),(85,80),(82,96),(77,88),(74,100),(69,84),(64,72),(60,58)],196)
    return finish(im,h,dot,120/170,rim)
def robot(h,kind=0,flip=0,load=0,dot=2,tone=52):
    im=Image.new("RGBA",(120*K,130*K),(40,40,40,0)); d=ImageDraw.Draw(im)
    R=lambda x,y,X,Y,v,r=2:d.rounded_rectangle([x*K,y*K,X*K,Y*K],r*K,fill=(v,)*3+(255,))
    for i,x in enumerate((30,50,72)):
        q=(-6,3,6)[(i+kind)%3]; d.line([(x*K,86*K),((x+q)*K,104*K),((x+q*.3)*K,123*K)],fill=(tone-10,)*3+(255,),width=int(5.5*K))
    y0={0:52,1:46,2:28}[kind%3]
    if kind%3==1: R(22,y0,84,92,tone,20)
    elif kind%3==2: R(34,y0,74,92,tone); R(28,y0+34,80,92,tone-6)
    else: R(18,y0,86,92,tone); R(28,y0-8,64,y0,tone-6)
    d.line([(44*K,y0*K),(40*K,(y0-20)*K)],fill=(tone,)*3+(255,),width=3*K)
    if load:
        for x,w,t in((56,4,24),(63,3,18),(69,7,27),(79,3,20)): R(x,y0-t,x+w,y0,150,0)
    s=finish(im,h,dot,120/130,42,1,.6)
    if flip: s=s.transpose(Image.FLIP_LEFT_RIGHT)
    # one small light: the only bright thing on it
    r=max(dot,round(h*.035/dot)*dot); x=round(s.width*(.36 if flip else .62)/dot)*dot; y=round(s.height*(y0+14)/130/dot)*dot
    g=Image.new("L",s.size); ImageDraw.Draw(g).ellipse([x-r*3,y-r*3,x+r*4,y+r*4],fill=70); g=g.filter(ImageFilter.GaussianBlur(r*1.3)); g=ImageChops.multiply(g,s.split()[3])
    al=s.split()[3]; s.paste(Image.new("RGBA",s.size,(236,232,226,255)),(0,0),g); s.putalpha(al)
    ImageDraw.Draw(s).rectangle([x,y,x+r*1.6,y+r],fill=(240,236,230,255)); return s
def put(bg,f,x,y,fog=None,k=0,sh=120,long=1.5):
    w,h=f.size; al=f.split()[3]; n=max(3,int(h*.2)); L=int(h*long)
    # its own shadow, laid down away from the light
    s=al.resize((w,n)); c=Image.new("L",(w+L,n)); 
    c=s.transform((w+L,n),Image.AFFINE,(1,-L/n,0,0,1,0),Image.BILINEAR) if 0 else s.transform((w+L,n),Image.AFFINE,(1,L/n,-L,0,1,0),Image.BILINEAR)
    c=c.transpose(Image.FLIP_LEFT_RIGHT) if 0 else c
    fade=Image.fromarray(np.tile((np.linspace(.15,1,n)*sh).astype('u1')[:,None],(1,w+L))); c=ImageChops.multiply(c,fade).filter(ImageFilter.GaussianBlur(max(.7,h/110)))
    c2=c.transpose(Image.FLIP_LEFT_RIGHT)
    bg.paste(Image.new("RGB",c2.size,(16,14,18)),(int(x+w/2-w-L),int(y-n+h*.015)),c2)
    if k: f=Image.blend(f.convert("RGB"),Image.new("RGB",f.size,fog),k).convert("RGBA"); f.putalpha(al)
    bg.paste(f,(int(x-w/2),int(y-h*.965)),f)

def curve(P,n=14):   # smooth closed outline through points
    o=[];m=len(P)
    for i in range(m):
        a,b,c,d=[P[(i+j)%m] for j in(-1,0,1,2)]
        for s in range(n):
            t=s/n;o.append(tuple(.5*(2*b[k]+(c[k]-a[k])*t+(2*a[k]-5*b[k]+4*c[k]-d[k])*t*t+(3*b[k]-a[k]-3*c[k]+d[k])*t**3) for k in(0,1)))
    return o
