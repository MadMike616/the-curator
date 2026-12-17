"""Compile the owned hammer artwork into native HD/lowend cursor sprites."""
from pathlib import Path
import argparse,struct
from PIL import Image
p=argparse.ArgumentParser();p.add_argument('output',type=Path);a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
source=Path(__file__).resolve().parents[1]/'resources/scrap-cursor-source.png'
image=Image.open(source).convert('RGBA')
assert image.getextrema()[3][0]==0,'Cursor must retain transparent pixels'
image=image.crop(image.getbbox())
for size,suffix in [(128,''),(64,'.lowend')]:
    frame=Image.new('RGBA',(size,size));art=image.copy()
    art.thumbnail((size-4,size-4),Image.Resampling.LANCZOS)
    frame.alpha_composite(art,(2,2));rgba=frame.tobytes()
    header=struct.pack('<4sHHIIIIIIII',b'SpA1',31,size,size,size,0,1,0,0,len(rgba),4)
    (a.output/f'scrap-cursor{suffix}.sprite').write_bytes(header+rgba)
    frame.save(a.output/f'scrap-cursor{suffix}.png')
print('Built textured gold/amethyst Scrap cursor at native 128/64 pixel sizes.')
