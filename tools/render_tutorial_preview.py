"""Generate a static SVG composition reference, without building/running the game.

This is an illustrative snapshot of the tutorial's starting layout, not a game capture.
"""
from pathlib import Path
from math import sin, cos, pi
from html import escape

ROOT = Path(__file__).resolve().parents[1]
out = ['<svg xmlns="http://www.w3.org/2000/svg" width="1280" height="800" viewBox="0 0 1280 800">',
       '<title>Refuge Seven — static composition reference, not a game capture</title>',
       '<defs><radialGradient id="fire"><stop stop-color="#ee923b" stop-opacity=".3"/><stop offset="1" stop-color="#ee923b" stop-opacity="0"/></radialGradient></defs>']

def color(c, shade=1):
    return '#' + ''.join(f'{max(0,min(255,int(v*shade*255))):02x}' for v in c)

def polygon(points, fill, opacity=1):
    out.append(f'<polygon points="{" ".join(f"{x:.2f},{y:.2f}" for x,y in points)}" fill="{fill}" opacity="{opacity}"/>')

def rect(x,y,w,h,fill,opacity=1):
    out.append(f'<rect x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" fill="{fill}" opacity="{opacity}"/>')

def ellipse(x,y,rx,ry,fill,opacity=1):
    out.append(f'<ellipse cx="{x:.2f}" cy="{y:.2f}" rx="{rx:.2f}" ry="{ry:.2f}" fill="{fill}" opacity="{opacity}"/>')

def line(a,b,fill,width=1,opacity=1):
    out.append(f'<path d="M{a[0]:.2f},{a[1]:.2f} L{b[0]:.2f},{b[1]:.2f}" stroke="{fill}" stroke-width="{width}" opacity="{opacity}"/>')

def text(x,y,s,fill='#dbdbca',size=12):
    out.append(f'<text x="{x}" y="{y}" fill="{fill}" font-family="Arial,sans-serif" font-size="{size}">{escape(s)}</text>')

def project(x,y,z=0):
    x-=1.5; y-=3.5
    return ((x-y)*40+640,(x+y)*20+425-z)

def noise(x,y):
    h=(int(x)*374761393+int(y)*668265263)&0xffffffff
    h=((h^(h>>13))*1274126177)&0xffffffff
    return (h&65535)/65535

def prism(x,y,w,d,h,c):
    a,b,cc,dd=[project(x+dx,y+dy) for dx,dy in [(-w/2,-d/2),(w/2,-d/2),(w/2,d/2),(-w/2,d/2)]]
    lift=lambda p:(p[0],p[1]-h)
    polygon([dd,cc,lift(cc),lift(dd)],color(c,.61))
    polygon([cc,b,lift(b),lift(cc)],color(c,.79))
    polygon([lift(p) for p in [a,b,cc,dd]],color(c))
    line(lift(dd),lift(cc),color(c,1.2))

rect(0,0,1280,800,'#101519')
for total in range(-24,25):
    for x in range(-12,13):
        y=total-x
        if not -12<=y<=12: continue
        sx,sy=project(x,y)
        if not (-80<sx<1360 and -40<sy<850): continue
        n=noise(x,y)
        c=(.24+n*.035,.25+n*.035,.23+n*.035) if abs(x-y)<2 or abs(x+y)<2 else (.17+n*.05,.20+n*.04,.20+n*.04)
        polygon([project(x+dx,y+dy) for dx,dy in [(-.49,-.49),(.49,-.49),(.49,.49),(-.49,.49)]],color(c))
        if n>.65: line((sx-8,sy-3),(sx+12,sy+4),color(c,.62))
        if n<.15: ellipse(sx+7,sy+2,7,2,'#191e1e',.4)

fx,fy=project(-2,1.7)
ellipse(fx,fy,130,62,'url(#fire)')
objects=[]
def add(kind,x,y,w,d,h,c): objects.append((x+y,len(objects),kind,x,y,w,d,h,c))
for ax,ay in [(-9,-7),(-4,-10),(3,-10),(8,-6),(-10,1),(-7,7),(1,9),(9,8)]:
    for i in range(4):
        n=noise(ax+i,ay)
        add('wall',ax+i*.8,ay,.68,.42,42+n*64,(.27+n*.06,.29+n*.04,.29+n*.04))
    for i in range(1,4): add('wall',ax,ay+i*.8,.42,.68,30+noise(i,ax)*64,(.26,.28,.28))
    for i in range(5): add('rubble',ax+.6+noise(i,7)*2,ay+.7+noise(i,17)*1.6,.35,.35,8+noise(i,27)*12,(.30,.29,.26))
for x,y,c in [(-1.5,.5,(.47,.48,.37)),(-3,2,(.50,.35,.27)),(-1,2.8,(.35,.42,.45))]: add('person',x,y,.4,.4,34,c)
add('marine',1.5,3.5,1,1,56,(.2,.34,.43))
add('fire',-2,1.7,.55,.55,9,(.16,.15,.13))
add('medicine',-7,-4,.65,.5,19,(.45,.48,.36))
add('cell',6,-7,.6,.5,22,(.28,.43,.46))
add('relay',8,3,.8,.6,43,(.26,.36,.38))
for _,_,kind,x,y,w,d,h,c in sorted(objects):
    sx,sy=project(x,y)
    if kind in ('person','marine'):
        ellipse(sx+4,sy+2,20 if kind=='marine' else 12,7,'#000',.3)
        if kind=='person':
            rect(sx-7,sy-14,5,13,'#292e2b');rect(sx+2,sy-14,5,13,'#292e2b')
            polygon([(sx-7,sy-30),(sx+7,sy-30),(sx+10,sy-9),(sx-10,sy-9)],color(c))
            rect(sx-6,sy-40,12,12,'#a58766');rect(sx-7,sy-41,14,5,color(c,.7));rect(sx-2,sy-27,4,10,'#9e652b')
        else:
            rect(sx-17,sy-43,34,26,'#192b38');rect(sx-13,sy-22,10,18,color(c,.65));rect(sx+3,sy-22,10,18,color(c,.8))
            rect(sx-16,sy-6,15,6,'#192126');rect(sx+2,sy-6,15,6,'#192126')
            rect(sx-14,sy-44,28,25,color(c));rect(sx-24,sy-44,13,16,color(c,1.2));rect(sx+11,sy-44,13,16,color(c,.8))
            rect(sx-24,sy-44,13,3,'#ab6d2e');rect(sx+11,sy-44,13,3,'#ab6d2e')
            rect(sx-9,sy-56,18,17,color(c,1.2));rect(sx-7,sy-48,14,3,'#f24c2d')
            line((sx-8,sy-32),(sx+8,sy-32),'#c18a4b',3);line((sx,sy-18),(sx,sy-8),'#131719',8)
        continue
    ellipse(sx+h*.2,sy+4,w*32+h*.18,d*15+5,'#000',.2)
    prism(x,y,w,d,h,c)
    if kind=='wall':
        line((sx,sy-h),(sx,sy-h+13),'#090d10',2);line((sx,sy-h+13),(sx+6,sy-h+22),'#090d10',2)
        if h>75: rect(sx-4,sy-h-15,2,17,'#382b21')
    if kind=='medicine': rect(sx-7,sy-17,14,4,'#dddcca');rect(sx-2,sy-22,4,14,'#dddcca')
    if kind=='cell': rect(sx-8,sy-20,16,6,'#5bccca')
    if kind=='relay':
        rect(sx-10,sy-37,20,12,'#794d21');line((sx+5,sy-43),(sx+5,sy-120),'#7a7f75',3)
        line((sx-15,sy-102),(sx+25,sy-102),'#7a7f75',2);ellipse(sx+5,sy-121,4,4,'#f29b42')
    if kind=='fire':
        polygon([(sx-10,sy-7),(sx+2,sy-38),(sx+12,sy-8)],'#e85919',.9)
        polygon([(sx-5,sy-9),(sx+1,sy-26),(sx+7,sy-9)],'#ffc44c')
        for i in range(7): ellipse(sx+i*4,sy-30-i*16,5+i*2,8+i*2,'#646a65',.08)

for i in range(54):
    x=i*97.1%1320-20;y=i*43.7%840-20
    line((x,y),(x+2,y-1),'#b2b5a5',1,.2)
rect(28,25,338,100,'#060a0e',.94);rect(28,25,3,100,'#f29b42')
text(47,49,'ASHES / REFUGE SEVEN',size=18)
text(47,72,'A distress signal in the ruins','#91a3a0')
text(47,105,'TUTORIAL     /     TARGET  02:00 - 04:00','#f29b42')
rect(866,25,386,102,'#060a0e',.94)
text(885,48,'A VOICE IN THE ASH','#f29b42',18)
text(885,72,'Find Mara beside the courtyard fire')
for i in range(5): rect(886+i*68,92,58,4,'#384447')
text(1080,117,'00:00 / FIELD TIME','#8c9b99')
mx,my=project(-1.5,.5);my-=60
polygon([(mx,my-7),(mx+7,my),(mx,my+7),(mx-7,my)],'#f29b42')
line((mx,my+12),(mx,my+22),'#f29b42')
rect(28,735,1224,40,'#060a0e',.96)
text(46,760,'W A S D   MOVE     /     E   INTERACT     /     ENTER   NEXT     /     H   HELP     /     ESC   PAUSE')
text(985,760,'COMMS  OFFLINE','#f29b42')
text(35,714,'STATIC COMPOSITION REFERENCE / NOT A GAME CAPTURE','#87958f',10)
out.append('</svg>')
target=ROOT/'docs/tutorial-level-preview.svg'
target.write_text('\n'.join(out),encoding='utf-8')
print(target)
