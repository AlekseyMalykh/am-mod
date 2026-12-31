from PIL import Image,ImageFont,ImageDraw
from pathlib import Path
import sys
root=Path(__file__).parent
def read_ui(dir,k):
 im=Image.frombytes("RGBA",(320,240),(dir/f"{k:02}.argb").read_bytes(),"raw","BGRA").convert("RGB")
 dr=ImageDraw.Draw(im)
 for line in (dir/f"{k:02}.labels").read_text(encoding="utf-8").splitlines():
  a=line.split(' ',7)
  if len(a)<8:continue
  x,y,w,h,z=map(int,a[:5]);s=a[7]
  while True:
   font=ImageFont.truetype("C:/Windows/Fonts/seguisb.ttf",z)
   l,t,r,b=dr.textbbox((0,0),s,font=font)
   if r-l<=w or z<=6:break
   z-=1
  dr.text((x+((w-r+l)//2 if int(a[6]) else 0)-l,y+(h-b+t)//2-t),s,font=font,fill="#"+a[5][2:])
 return im
if __name__=="__main__":
 d=root/'build'/sys.argv[1]
 names=(d/'names').read_text().splitlines()
 sheet=Image.new("RGB",(4*324,((len(names)+3)//4)*117),"#ddd")
 for k,name in enumerate(names):
  im=read_ui(d,k);im.save(d/f"{k:02}.png")
  x,y=k%4*324,k//4*117
  ImageDraw.Draw(sheet).text((x+3,y),str(k)+' '+name,font=ImageFont.truetype("C:/Windows/Fonts/seguisb.ttf",13),fill="#132432")
  sheet.paste(im.crop((0,72,320,170)),(x,y+18))
 sheet.save(d/'sheet.png')

