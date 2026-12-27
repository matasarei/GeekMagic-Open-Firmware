"""Test photos for photo_test: make_photos.py FOLDER. Drawn here, so no private pictures are needed."""
import sys,os
from PIL import Image,ImageDraw,ImageFilter
out=sys.argv[1]; os.makedirs(out,exist_ok=True)
def scene(k):
    im=Image.new('RGB',(960,960)); d=ImageDraw.Draw(im)
    for y in range(960): d.line((0,y,960,y),fill=(20+y*(200 if k%2 else 60)//960,40+y*120//960,200-y*150//960) if k!=3 else (0,0,0))
    for i in range(40): x=(i*337+k*91)%960; y=(i*211+k*57)%960; r=20+(i*53)%120; d.ellipse((x-r,y-r,x+r,y+r),fill=((i*70+k*30)%256,(i*110)%256,(i*160+k*80)%256))
    return im.filter(ImageFilter.GaussianBlur(3)).resize((240,240),Image.LANCZOS)
names=[]
def save(name,im,**o):
    p=f'{out}/{name}'; im.save(p+'.jpg','JPEG',**o); Image.open(p+'.jpg').convert('RGB').save(p+'.ppm'); open(p+'.rgb','wb').write(Image.open(p+'.ppm').tobytes()); names.append(p)
for k in range(5):
    save(f'a{k}',scene(k),quality=85,subsampling=2); save(f'b{k}',scene(k),quality=60,subsampling=0,optimize=True); save(f'c{k}',scene(k),quality=92,subsampling=1)
save('bad1',scene(1),progressive=True); save('bad2',scene(1).resize((241,240))); save('bad3',scene(1).convert('L')); [save(f'r{n}',scene(n%5),quality=80,restart_marker_blocks=n) for n in (1,5,15,16)]
open(f'{out}/bad5.jpg','wb').write(b'GIF89a'+bytes(500)); names.append(out+'/bad5')
print(' '.join(names))
