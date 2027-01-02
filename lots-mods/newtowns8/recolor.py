import os, sys, json, numpy as np
from PIL import Image
SRC='/mnt/user-data/uploads/vcmi-lots/Mods/heroes-memorial/Mods/h7/Content/Sprites/h7/sanctuary/'
OUT=sys.argv[1]
NAME=sys.argv[2] if len(sys.argv)>2 else 'KappaShoya'
NEWN=sys.argv[3] if len(sys.argv)>3 else 'KappaShoyaLeaper'
ICON=sys.argv[4] if len(sys.argv)>4 else 'kappaShoyaLeaper'
SHIFT=float(sys.argv[5]) if len(sys.argv)>5 else 0.42  # green (~0.33) -> purple/magenta (~0.8)
def hue(img):
    a=np.asarray(img.convert('RGBA')).astype(np.float32)/255
    rgb=a[...,:3]; al=a[...,3:]
    mx=rgb.max(-1); mn=rgb.min(-1); d=mx-mn
    h=np.zeros_like(mx)
    r,g,b=rgb[...,0],rgb[...,1],rgb[...,2]
    m=d>1e-6
    h=np.where(m&(mx==r),((g-b)/np.where(m,d,1))%6,h)
    h=np.where(m&(mx==g),(b-r)/np.where(m,d,1)+2,h)
    h=np.where(m&(mx==b),(r-g)/np.where(m,d,1)+4,h)
    h=h/6; s=np.where(mx>0,d/np.where(mx>0,mx,1),0); v=mx
    h=(h+SHIFT)%1
    i=np.floor(h*6); f=h*6-i; p=v*(1-s); q=v*(1-s*f); t=v*(1-s*(1-f)); i=i.astype(int)%6
    out=np.stack([np.choose(i,[v,q,p,p,t,v]),np.choose(i,[t,v,v,q,p,p]),np.choose(i,[p,p,t,v,v,q])],-1)
    res=np.concatenate([out,al],-1)
    return Image.fromarray((res*255+0.5).clip(0,255).astype(np.uint8),'RGBA')
base=OUT+'/content/sprites/lots/sanctuary/'+NEWN+'/'
for sub in ('battle','map'):
    os.makedirs(base+sub,exist_ok=True)
    for f in os.listdir(SRC+NAME+'/'+sub):
        im=Image.open(SRC+NAME+'/'+sub+'/'+f)
        (im if f.endswith('-overlay.png') else hue(im)).save(base+sub+'/'+f)
for j in ('battle','map'):
    d=json.load(open(SRC+f'{NAME}/{j}.json'))
    d['basepath']=f'lots/sanctuary/{NEWN}/{"battle" if j=="battle" else "map"}/'
    json.dump(d,open(base+f'{j}.json','w'),indent=1)
os.makedirs(OUT+'/content/sprites/lots/sanctuary/icons',exist_ok=True)
for s in ('large','small'):
    hue(Image.open(SRC+f'icons/h7Sanctuary{NAME}_{s}.png')).save(OUT+f'/content/sprites/lots/sanctuary/icons/{ICON}_{s}.png')
print('ok', len(os.listdir(base+'battle')), len(os.listdir(base+'map')))
