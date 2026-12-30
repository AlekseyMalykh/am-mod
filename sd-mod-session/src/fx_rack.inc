/* Illustrated insert faces. UI owner only. One cached backplate for the visible unit. */
#include "fx_radio.h"
enum rack_type { RACK_NONE,RACK_VINYL,RACK_TAPE,RACK_RADIO,RACK_DRUM,RACK_SPRING,RACK_VERB,RACK_SHIMMER,RACK_SPACE,RACK_COMP,RACK_COIL,RACK_PHONE,RACK_WALKIE };
static enum rack_type rack_type_for(uint32_t id){
 switch(id){
 case 0x56456678:return RACK_VINYL;
 case 0x54456678:return RACK_TAPE;
 case FX_OWN_RADIO:return RACK_RADIO;
 case FX_OWN_DRUM_COLOR:return RACK_DRUM;
 case 0x61465370:return RACK_SPRING;
 case FX_OWN_GTR_COIL:return RACK_COIL;
 case 0x61465276:return RACK_VERB;
 case FX_OWN_SHIMMER:return RACK_SHIMMER;
 case FX_OWN_SPACE_VERB:return RACK_SPACE;
 case 0x4143564a:return RACK_COMP;
 default:return RACK_NONE;
 }
}
static void rack_box(int x,int y,int w,int h,uint32_t c){
 for(int i=y;i<y+h;i++)deck_line(x,i,x+w-1,i,c);
}
static void rack_disc(int cx,int cy,int r,uint32_t c){
 for(int i=-r;i<=r;i++){
  int w=(int)sqrt(r*r-i*i);deck_line(cx-w,cy+i,cx+w,cy+i,c);
 }
}
static void rack_knob(int x,int y,int r,float v){
 rack_disc(x+1,y+2,r+2,0xff10100fu);deck_metal(x,y,r);
 rack_disc(x,y,r-3,0xff252424u);
 for(int j=4-r;j<=r-4;j++)for(int i=4-r;i<=r-4;i++){
  if(i*i+j*j>(r-4)*(r-4))continue;
  int b=154+62*(i*i-j*j)/(i*i+j*j+1)-j*2;deck_frame[y+j][x+i]=deck_rgb(b+6,b+3,b-3);
 }
 float t=2.35f+4.72f*v;
 int u=(int)(cosf(t)*(r-1)),w=(int)(sinf(t)*(r-1));
 deck_line(x+u/3,y+w/3,x+u,y+w,0xff251a11u);
}
static void rack_meter(int cx,int y,float level){
 rack_box(cx-33,y-3,67,43,0xff111416u);
 for(int i=0;i<36;i++){int b=247-abs(i-16)*2;rack_box(cx-30,y+i,61,1,deck_rgb(b+9,b-11,b-53));}
 for(int i=-12;i<=12;i++){
  float t=i*.063f;int r=i%3?31:28;
  deck_line(cx+(int)(34*sinf(t)),y+38-(int)(34*cosf(t)),cx+(int)(r*sinf(t)),y+38-(int)(r*cosf(t)),i>6?0xffbe3520u:0xff443729u);
 }
 float t=1.5f*(level-.5f);
 deck_line(cx,y+35,cx+(int)(31*sinf(t)),y+38-(int)(31*cosf(t)),0xffaa371du);
}
static void rack_plate(enum rack_type kind){
 for(int y=0;y<94;y++)for(int x=0;x<296;x++){
  int n=((x*29+y*67+x*y*3)%11)-5,b=65-y/3+n;
  if(x<8||x>=288){int w=83+(x*7+y/13)%17+n;deck_frame[y][x]=deck_rgb(w,w/2,w/4);}
  else if(kind==RACK_VINYL)deck_frame[y][x]=deck_rgb(b+90,b+89,b+81);
  else if(kind==RACK_COMP)deck_frame[y][x]=deck_rgb(b-23,b-7,b+4);
  else deck_frame[y][x]=deck_rgb(b-6,b,b+1);
 }
 deck_line(8,0,287,0,0xffb3afa5u);deck_line(8,93,287,93,0xff090d10u);
 for(int j=0;j<4;j++)deck_metal(j&1?281:14,j&2?86:7,4);
 if(kind==RACK_VINYL){
  deck_metal(88,46,46);
  for(int y=-43;y<=43;y++)for(int x=-43;x<=43;x++){
   int q=x*x+y*y;if(q>1849)continue;
   int b=14+((int)(sqrt(q)*3)%7==0?13:0)+38*(x+y)*(x+y)/(2*q+1);
   deck_frame[46+y][88+x]=deck_rgb(b,b,b+3);
  }
  rack_disc(88,46,15,0xffc0542cu);deck_metal(88,46,4);
  deck_metal(165,21,15);rack_disc(165,21,9,0xff151615u);
  for(int i=0;i<5;i++){
   uint32_t c=deck_rgb(74+i*39,71+i*39,68+i*39);
   deck_line(165+i,18,151+i,64,c);deck_line(151+i,64,126+i,74,c);
  }
  deck_line(136,70,122,76,0xff211d18u);deck_line(136,71,122,77,0xffe9692cu);
  rack_box(20,68,17,16,0xff262626u);rack_box(21,69,15,12,0xffd5cbb8u);
  for(int i=0;i<9;i++)rack_box(188,17+7*i,i%2?7:11,1,0xff494943u);
  rack_box(201,13,3,68,0xff302f2du);
 }else if(kind==RACK_TAPE){
  rack_box(19,5,170,84,0xff111313u);rack_box(22,8,164,77,0xff4c4741u);
  rack_box(26,11,156,58,0xffe4d7b6u);rack_box(26,54,156,6,0xffb34826u);
  rack_box(26,60,156,4,0xffe68729u);rack_box(26,64,156,3,0xffedb547u);
  rack_box(47,25,114,28,0xff211d17u);rack_box(83,31,42,16,0xff86603fu);
  for(int i=0;i<4;i++){deck_metal(i&1?178:30,i&2?79:15,3);rack_disc(65+i*26,77,4,0xff121211u);}
 }else if(kind==RACK_RADIO){
  for(int x=19;x<93;x+=4)for(int y=12;y<84;y+=4)rack_disc(x,y+(x%8>4),1,0xff0f1314u);
  rack_box(98,9,174,42,0xff151211u);
  for(int j=0;j<36;j++){int b=240-abs(18-j)*4;rack_box(101,12+j,168,1,deck_rgb(b+15,b-21,b-91));}
  for(int j=0;j<=60;j++){int x=110+j*5/2;rack_box(x,33,1,j%10?j%5?5:8:12,0xff432719u);}
 }else if(kind==RACK_DRUM){
  rack_box(24,12,121,34,0xff070e0fu);rack_box(25,13,119,1,0xff0b0805u);
  static const uint32_t cap[]={0xffdd502fu,0xffec9129u,0xffedc84du,0xffe2d9beu};
  for(int i=0;i<16;i++){
   int x=20+16*i+2*(i/4);rack_box(x-1,57,16,27,0xff0f1011u);rack_box(x,58,14,22,cap[i/4]);
   rack_box(x,58,14,2,0xfff9deb5u);rack_box(x+4,62,6,4,0xff502c21u);
  }
 }else if(kind==RACK_SPRING){
  rack_box(27,10,242,55,0xff0c1012u);
  for(int j=0;j<3;j++)for(int i=0;i<2;i++){int x=i?254:29;deck_metal(x+6,21+16*j,6);}
 }else if(kind==RACK_PHONE){
  /* Curved bakelite handset, coiled lead and rotary finger wheel. */
  for(int x=40;x<=153;x++){
   int y=19+(x-96)*(x-96)/136;
   for(int j=0;j<20;j++){int b=25+63/(1+abs(j-4));deck_frame[y+j][x]=deck_rgb(b+6,b+1,b);}
  }
  for(int k=0;k<2;k++){
   int x=k?153:40;rack_disc(x,50,21,0xff121211u);deck_metal(x,49,20);
   rack_disc(x,50,17,0xff292321u);
   for(int i=-2;i<=2;i++)for(int j=-2;j<=2;j++)if(i*i+j*j<=5)rack_disc(x+i*5,50+j*5,1,0xff080808u);
  }
  for(int i=0;i<36;i++){int x=41+i*4;deck_line(x,81,x+3,73,0xff0a0a0au);deck_line(x+3,73,x+5,81,0xff938477u);}
  deck_metal(231,46,37);rack_disc(231,46,33,0xffc7b288u);
  for(int j=0;j<10;j++){float t=.85f+j*.52f;rack_disc(231+(int)(26*cosf(t)),46+(int)(26*sinf(t)),5,0xff211d1au);}
  rack_disc(231,46,17,0xff261e17u);rack_disc(231,46,14,0xfff0d7a2u);
 }else if(kind==RACK_WALKIE){
  /* Field transceiver laid on its side, antenna, PTT and backlit LCD. */
  rack_box(20,21,83,8,0xff111410u);rack_box(21,22,82,2,0xff625d50u);
  rack_box(84,17,19,17,0xff151614u);rack_box(100,9,175,76,0xff11130fu);
  for(int i=0;i<68;i++)rack_box(104,13+i,167,1,deck_rgb(90-i/2,99-i/2,73-i/2));
  rack_box(128,5,39,5,0xffd26b2du);rack_box(114,22,78,32,0xff191b12u);
  rack_box(117,25,72,26,0xffbbd986u);
  for(int i=0;i<10;i++){rack_box(207,21+i*5,52,3,0xff171c14u);rack_box(207,24+i*5,52,1,0xff77816du);}
  for(int i=0;i<4;i++)rack_box(115+i*20,61,15,11,0xff23251fu);
 }else if(kind==RACK_SHIMMER){
  for(int y=4;y<90;y++)for(int x=18;x<278;x++){
   int l=3700/(60+(x-142)*(x-142)/22+(y-44)*(y-44)/8);
   deck_frame[y][x]=deck_rgb(14+l,13+l/2,30+2*l);
  }
  for(int j=1;j<100;j++){int x=22+(j*331)%249,y=7+(j*j*17+j*31)%79;deck_frame[y][x]=0xff756b9du;}
  for(int j=0;j<=60;j++){
   int w=j*38/60;
   deck_line(136-w,13+j,136+w,13+j,deck_rgb(46+j,81+j,115+j*2));
   deck_line(136-w,13+j,136-w/3,13+j,deck_rgb(83+j,84+j,170+j));
  }
  deck_line(98,73,136,13,0xffc2fcffu);deck_line(136,13,174,73,0xffe6f4ffu);
  deck_line(98,73,174,73,0xffccc7ffu);deck_line(136,13,123,73,0xffccb9ffu);
 }else if(kind==RACK_SPACE){
  rack_box(19,5,258,84,0xff090e12u);
  for(int y=0;y<40;y++){int b=24+y/2;rack_box(21,8+y,254,1,deck_rgb(b-13,b,b+9));rack_box(21,86-y,254,1,deck_rgb(b,b,b+2));}
  for(int i=-4;i<=4;i++){
   deck_line(148,46,148+31*i,86,0xff756246u);
   deck_line(148,46,148+31*i,8,0xff35454au);
  }
 }else if(kind==RACK_COIL){
  rack_box(24,16,178,61,0xff221511u);
  for(int x=42;x<=183;x++)for(int j=-20;j<=20;j++){
   int b=154-abs(j+7)*4+(x%4==0?-54:x%4==1?71:0);
   deck_frame[46+j][x]=deck_rgb(b+33,b*6/10,b/4);
  }
  for(int j=0;j<2;j++){int x=j?185:31;rack_box(x,21,10,51,0xff655946u);rack_box(x+2,21,2,50,0xffdfd2bdu);}
 }else if(kind==RACK_VERB){
  rack_box(23,9,198,75,0xff080c0fu);rack_box(26,12,192,69,0xff0b191du);
  for(int i=0;i<10;i++)deck_line(33+i*20,15,33+i*20,76,0xff1d3235u);
  for(int j=0;j<6;j++)deck_line(29,20+10*j,215,20+10*j,0xff1d3235u);
 }else if(kind==RACK_COMP){
  for(int j=0;j<4;j++)rack_box(95,9+j*3,106,1,0xff0d1b25u);
 }
}
static void rack_render(enum rack_type kind,const float*v,float in,float out,double angle){
 static enum rack_type last;static uint32_t plate[DECK_H][DECK_W];
 if(last!=kind){rack_plate(kind);memcpy(plate,deck_frame,sizeof plate);last=kind;}
 memcpy(deck_frame,plate,sizeof plate);
 if(kind==RACK_VINYL){
  rack_disc(88+(int)(11*cos(angle)),46+(int)(11*sin(angle)),2,0xffffe0b1u);
  rack_box(194,13+(int)(59*v[2]),17,9,0xff292722u);rack_knob(248,61,19,v[0]);
  rack_disc(28,60,3,out>.05f?0xffff602au:0xff55261bu);
 }else if(kind==RACK_TAPE){
  for(int i=0;i<2;i++){
   int x=i?146:62;rack_disc(x,39,12,0xffefe3c4u);rack_disc(x,39,9,0xff161718u);
   for(int k=0;k<6;k++){double t=angle*(i?1.32:1)+k*1.0472;rack_disc(x+(int)(9*cos(t)),39+(int)(9*sin(t)),2,0xffeee6d0u);}
  }
  rack_meter(236,19,out);
 }else if(kind==RACK_RADIO){
  int x=110+(int)(150*v[1]);rack_box(x,13,2,33,0xffc53114u);
  for(int i=0;i<3;i++){rack_box(101+i*38,63,36,19,0xff131313u);rack_box(102+i*38,64,34,15,0xffd8cdb5u);
   rack_box(114+i*38,56,10,3,i==(int)fx_radio_mode(v[0])?0xffff7321u:0xff45231au);}
  rack_knob(249,70,17,v[1]);
 }else if(kind==RACK_DRUM){
  rack_knob(172,28,16,v[1]);rack_knob(213,28,16,v[4]);rack_knob(254,28,16,v[2]);
  for(int i=0;i<(int)(16*out);i++)rack_box(24+i*7,40,5,2,i>12?0xffff4817u:0xffffb557u);
 }else if(kind==RACK_SPRING){
  for(int j=0;j<3;j++)for(int k=0;k<104;k++){
   int x=42+k*2,y=21+j*16+(int)(out*2*sin(k*.18+angle+j));
   deck_line(x,y+5,x+4,y-5,0xff827769u);deck_line(x+1,y+4,x+4,y-3,0xffeddfbeu);
  }
 }else if(kind==RACK_COMP){
  rack_meter(108,28,in);rack_meter(187,28,out);rack_knob(42,47,19,v[0]);rack_knob(253,47,19,v[5]);
 }else if(kind==RACK_PHONE){
  rack_disc(96,65,3,in>.05f?0xffff682eu:0xff592016u);
 }else if(kind==RACK_WALKIE){
  for(int i=0;i<10;i++)rack_box(22+7*i,72-2*i,5,3+2*i,in*10>i?0xffb5da69u:0xff191d15u);
  rack_disc(199,31,3,in>.06f?0xfffa5421u:0xff48221fu);
 }else if(kind==RACK_SHIMMER){
  int cy=50-(int)(12*v[3]);deck_line(24,53,117,43,0xffc9e7ffu);
  deck_line(117,43,152,cy,0xffffffffu);
  static const uint32_t spectrum[]={0xffff746cu,0xffffb457u,0xffffde81u,0xff7bf3a2u,0xff6ae5ffu,0xff949dffu,0xffd68affu};
  for(int k=0;k<7;k++){
   int end=46+(k-3)*(4+(int)(8*v[2]));
   for(int j=0;j<=1+(int)(out*2);j++)deck_line(152,cy,271,end+j,spectrum[k]);
  }
  for(int i=0;i<9;i++){
   int x=175+i*11,y=44+(int)((12+out*20)*sin(i*37.+angle*.13));
   deck_line(x-1,y,x+1,y,0xfff0ceffu);deck_line(x,y-1,x,y+1,0xfff0ceffu);
  }
 }else if(kind==RACK_SPACE){
  int n=3+(int)(v[1]*9);
  for(int i=0;i<n;++i){
   int w=118*8/(8+i*3),h=37*8/(8+i*3);
   int light=195-10*i+(int)(out*48);
   for(int j=-1;j<=1;j+=2){
    int x=148+j*w;
    rack_box(x-2,46-h,5,h*2+1,0xff191413u);
    rack_box(x,46-h,2,h*2,deck_rgb(light+10,light*7/10,light/3));
    deck_line(148-w,46+j*h,148+w,46+j*h,0xff80725eu);
   }
  }
  rack_disc(148,46,3+(int)(out*4),0xfff7db9fu);
 }else if(kind==RACK_COIL){
  rack_knob(241,47,20,v[0]);rack_disc(213,20,3,out>.1f?0xffff8035u:0xff492413u);
 }else{
  int id=4;
  float decay=expf(-1.f/(9+v[id]*46)),amp=27;
  for(int i=0;i<91;i++){
   int h=1+(int)(amp*(.3f+.7f*((i*73+37)%101)/100.f));amp*=decay;
   rack_box(31+2*i,46-h,1,2*h+1,i<8?0xffffb15cu:0xff70e5b7u);
  }
  rack_knob(251,40,20,v[id]);
  for(int j=0;j<9;j++)rack_box(231+j*5,74,4,4,out*9>j?j>6?0xffff9543u:0xff75e5a5u:0xff101919u);
 }
}
