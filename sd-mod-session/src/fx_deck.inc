/* UI thread, 296 x 94 ARGB. Shade the stationary parts only once. */
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
enum { DECK_W=296, DECK_H=94 };
static uint32_t deck_base[DECK_H][DECK_W],deck_frame[DECK_H][DECK_W];
static unsigned deck_byte(int n){return n<0?0:n>255?255:(unsigned)n;}
static uint32_t deck_rgb(int r,int g,int b){return 0xff000000u|(deck_byte(r)<<16)|(deck_byte(g)<<8)|deck_byte(b);}
static void deck_line(int x,int y,int u,int v,uint32_t color){
 int dx=u-x,dy=v-y,n=abs(dx)>abs(dy)?abs(dx):abs(dy);
 if(!n)n=1;
 for(int k=0;k<=n;k++){int i=y+k*dy/n,j=x+k*dx/n;if((unsigned)i<DECK_H&&(unsigned)j<DECK_W)deck_frame[i][j]=color;}
}
static void deck_metal(int cx,int cy,int r){
 for(int y=-r;y<=r;y++)for(int x=-r;x<=r;x++){
  int rr=x*x+y*y;if(rr>r*r)continue;
  int b=120+85*(x-y)/(r+1);
  if(rr>(r-1)*(r-1))b=32;
  else if(rr<r*r/6)b=44;
  deck_frame[cy+y][cx+x]=deck_rgb(b+6,b+3,b);
 }
}
static void deck_plate(void){
 for(int y=0;y<94;y++)for(int x=0;x<296;x++){
  int a=56-y/4+((x*13+y*397+(x*y)%97)%9)-4;
  if(x<7||x>288){int k=(x*5+y/18)%7;a=65+k*5;deck_frame[y][x]=deck_rgb(a,a/2,a/4);}
  else if(x==7||x==288||y==93)deck_frame[y][x]=0xff100f0du;
  else deck_frame[y][x]=deck_rgb(a-6,a+2,a+3);
 }
 deck_line(8,0,287,0,0xff939998u);
 for(int i=0;i<2;i++){
  int cx=i?181:114;
  for(int y=18;y<56;y++)for(int x=-31;x<=31;x++){
   int a=252-y/3-x*x/36-(y<24?(24-y)*8:0);
   deck_frame[y][cx+x]=abs(x)>29||y<20||y>53?0xff131819u:deck_rgb(a,a-19,a-63);
  }
  for(int k=0;k<=28;k++){
   double t=(k-14)*.055;int r=k%4?30:27;
   deck_line(cx+(int)round(33*sin(t)),58-(int)round(33*cos(t)),cx+(int)round(r*sin(t)),58-(int)round(r*cos(t)),k>=21?0xffbb311bu:0xff443722u);
  }
  for(int y=5;y<15;y+=3)deck_line(cx-27,y,cx+27,y,0xff131619u);
  deck_metal(i?215:80,75,7);deck_metal(i?282:13,7,4);deck_metal(i?282:13,86,4);
 }
 for(int y=60;y<87;y++)for(int x=99;x<=196;x++){
  int a=y<63?167:y>83?27:90-(y-63)*2;
  deck_frame[y][x]=deck_rgb(a+5,a+6,a+3);
 }
 for(int k=0;k<4;k++){
  int x=106+k*22;
  for(int i=0;i<17;i++){int a=i==0?25:199-7*i;deck_line(x+i,64,x+i,79,deck_rgb(a+8,a+5,a));}
  deck_line(x+8,68,x+8,80,0xff232527u);
 }
 deck_line(80,82,215,82,0xff100c09u);deck_line(80,83,215,83,0xff916144u);
 memcpy(deck_base,deck_frame,sizeof deck_frame);
}
static void deck_reel(int cx,double t,int pack){
 float c=cos(t),s=sin(t);
 for(int y=-37;y<=37;y++)for(int x=-37;x<=37;x++){
  int q=x*x+y*y;if(q>1369)continue;
  int v=180+(x-y)/2+(x*x-y*y)*56/(q+1)+((q%7)-3);
  uint32_t col=deck_rgb(v+9,v+4,v-6);
  float u=x*c+y*s,w=y*c-x*s;
  float axis=fmaxf(u,-.5f*u+.8660254f*fabsf(w));
  if(q>1296)col=0xff121618u;
  else if(q>1225)col=y<0?0xfff0e9d8u:0xff70716eu;
  else if(q>1089)col=0xff656561u;
  else if(q>225&&q<961&&axis*axis>.62f*q){
   int b=28+(q%5)*3;
   col=q<pack*pack?deck_rgb(b+17,b,b-8):0xff171c1eu;
   if(q<256||q>900||axis*axis<.66f*q)col=0xff74706au;
  }else if(q<145)col=0xff2b2b29u;
  deck_frame[y+40][cx+x]=col;
 }
 deck_metal(cx,40,9);
 deck_line(cx-(int)(6*c),40-(int)(6*s),cx+(int)(6*c),40+(int)(6*s),0xff171917u);
}
static const uint32_t*deck_render(double angle,float in,float out,unsigned leds){
 static int ready;
 if(!ready){deck_plate();ready=1;}
 memcpy(deck_frame,deck_base,sizeof deck_frame);
 for(int i=0;i<2;i++){
  int x=i?181:114;
  float a=((i?out:in)-.5f)*1.54f;
  deck_line(x+(int)(6*sinf(a)),53,x+(int)(32*sinf(a)),58-(int)(32*cosf(a)),0xff932412u);
  deck_line(i?273:22,48,i?215:80,82,0xff24160fu);
  deck_reel(i?249:46,angle*(i?1.27:1),i?22:29);
 }
 for(unsigned i=0;i<4;i++)deck_line(112+22*i,66,116+22*i,66,(leds>>i)&1?0xffff6424u:0xff51342cu);
 return &deck_frame[0][0];
}
