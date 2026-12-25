# Gera icons.h: desenhos proprios para a aba de acessorios, brancos com contorno preto (o mod pinta com a cor da peca)
from PIL import Image, ImageDraw, ImageFilter, ImageChops
S=96;K=6;U=S*K/64
def new():i=Image.new('L',(S*K,S*K),0);return i,ImageDraw.Draw(i)
def P(d,p,f=255):d.polygon([(x*U,y*U) for x,y in p],fill=f)
def E(d,a,b,c,e,f=255):d.ellipse((a*U,b*U,c*U,e*U),fill=f)
def R(d,a,b,c,e,r=0,f=255):d.rounded_rectangle((a*U,b*U,c*U,e*U),r*U,fill=f)
def A(d,a,b,c,e,s,t,f=255):d.pieslice((a*U,b*U,c*U,e*U),s,t,fill=f)
def L(d,p,w,f=0):d.line([(x*U,y*U) for x,y in p],fill=f,width=int(w*U),joint='curve')
def cap():
    i,d=new();A(d,8,12,48,64,180,360);P(d,[(8,37),(48,37),(48,42),(8,42)]);P(d,[(44,34),(58,37),(63,43),(60,46),(44,42)]);L(d,[(28,12),(28,36)],1.3);L(d,[(9,36.5),(48,36.5)],1.5);E(d,26,9,30,13);return i
def head(d):E(d,18,8,46,46);R(d,26,40,38,54,3)
def bandhead():
    i,d=new();A(d,12,8,50,56,180,360);R(d,12,30,50,38,2);L(d,[(13,30),(49,26)],1.5);P(d,[(12,33),(2,28),(4,38)]);P(d,[(12,34),(3,42),(9,47)]);
    for x,y in((22,20),(32,15),(41,21),(30,24)):E(d,x-1.6,y-1.6,x+1.6,y+1.6,0)
    return i
def bandface():
    i,d=new();P(d,[(8,22),(20,18),(32,24),(44,18),(56,22),(51,40),(32,58),(13,40)]);P(d,[(9,22),(1,16),(2,28)]);P(d,[(55,22),(63,16),(62,28)]);L(d,[(10,27),(21,23),(32,29),(43,23),(54,27)],1.5)
    for x,y in((23,37),(32,42),(41,37),(32,51)):E(d,x-1.6,y-1.6,x+1.6,y+1.6,0)
    return i
def glasses():
    i,d=new();R(d,5,22,29,42,8);R(d,35,22,59,42,8);R(d,27,25,37,29,1);L(d,[(10,30),(15,26)],2);L(d,[(40,30),(45,26)],2);return i
def off():
    i,d=new();L(d,[(14,14),(50,50)],9,255);L(d,[(50,14),(14,50)],9,255);return i
def beanie():
    i,d=new();A(d,12,8,52,62,180,360);R(d,9,34,55,46,4);L(d,[(10,33.5),(54,33.5)],1.5);[L(d,[(x,36),(x,44)],1.2) for x in range(15,52,6)];return i
def hat():
    i,d=new();P(d,[(18,38),(20,16),(27,13),(32,17),(37,13),(44,16),(46,38)]);E(d,3,33,61,48);P(d,[(18,31),(46,31),(46.5,36),(17.5,36)],0);return i
def helmet():
    i,d=new();E(d,10,8,54,54);R(d,10,30,42,54,6);P(d,[(24,24),(56,24),(56,38),(28,38)],0);P(d,[(28,27),(53,27),(52,35),(31,35)]);return i
def burger():
    i,d=new();A(d,8,10,56,52,180,360);R(d,6,33,58,38,2);R(d,8,41,56,46,2);P(d,[(8,49),(56,49),(54,56),(50,58),(14,58),(10,56)])
    for x,y in((22,21),(32,16),(42,21),(30,25)):E(d,x-1.6,y-1.2,x+1.6,y+1.2,0)
    return i
def drumstick():
    i,d=new();E(d,24,6,58,40);P(d,[(27,14),(48,37),(26,44),(20,38)]);L(d,[(24,40),(12,52)],6,255);E(d,5,46,14,55);E(d,9,50,18,59);L(d,[(20,37),(27,44)],1.6);return i
def pizza():
    i,d=new();P(d,[(6,18),(58,18),(32,60)]);R(d,3,8,61,17,4);L(d,[(6,18),(58,18)],1.6)
    for x,y in((22,27),(41,26),(32,41)):E(d,x-4,y-4,x+4,y+4,0)
    return i
def salad():
    i,d=new();A(d,6,10,58,60,0,180);P(d,[(4,33),(60,33),(60,37),(4,37)]);E(d,8,16,28,36);E(d,22,8,44,34);E(d,38,17,57,36);L(d,[(5,32.5),(59,32.5)],1.8);L(d,[(33,12),(33,30)],1.4);L(d,[(18,20),(20,31)],1.4);L(d,[(47,21),(45,31)],1.4);return i
out=[]
for f in(cap,bandhead,bandface,glasses,off,beanie,hat,helmet,burger,drumstick,pizza,salad):
    g=f();g=g.crop(g.getbbox());q=(S-10)/max(g.size);m=g.resize((round(g.width*q),round(g.height*q)),Image.LANCZOS);c=Image.new('L',(S,S),0);c.paste(m,((S-m.width)//2,(S-m.height)//2))
    a=ImageChops.lighter(c,c.filter(ImageFilter.MaxFilter(5)).filter(ImageFilter.GaussianBlur(.8)))
    lum=Image.new('L',(S,S));lum.putdata([min(255,x*255//y) if y else 0 for x,y in zip(c.getdata(),a.getdata())]);out.append((lum,a))
with open('icons.h','w') as h:
    h.write('// Gerado por icons.py: {brilho, opacidade}\n#pragma once\n#include <cstdint>\nenum { ICON_SIZE = %d, ICONS = %d };\nstatic const uint8_t ICON_DATA[ICONS][ICON_SIZE * ICON_SIZE][2] = {\n'%(S,len(out)))
    for l,a in out:h.write('{'+','.join('{%d,%d}'%p for p in zip(l.getdata(),a.getdata()))+'},\n')
    h.write('};\n')
W=Image.new('RGB',(12*110,120),(54,104,44))
for j,(l,a) in enumerate(out):
    col=(230,230,230) if j in(3,4,6,7,8,9,10,11) else(200,40,40) if j%2 else(60,150,60);W.paste(Image.merge('RGB',[l.point(lambda v,c=c:v*c//255) for c in col]),(j*110+7,12),a)
W.save('previa.png')
