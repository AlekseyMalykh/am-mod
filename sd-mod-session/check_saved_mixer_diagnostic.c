#include "src/mixer_model.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char**argv){
 if(argc!=2)return 2;FILE*f=fopen(argv[1],"rb");if(!f)return 2;
 fseek(f,0,SEEK_END);long n=ftell(f);rewind(f);char*b=malloc(n);if(fread(b,1,n,f)!=(size_t)n)return 2;fclose(f);
 struct mixer_project p;int result=mixer_decode(b,n,&p);printf("decode=%d valid=%d\n",result,result==MIXER_OK?mixer_project_valid(&p):0);if(result!=MIXER_OK)return 1;
 printf("external instruments=%u\n",p.external_instrument_count);for(unsigned i=0;i<p.external_instrument_count;++i)printf(" instrument state=%llu\n",(unsigned long long)p.external_instrument[i].state);
 const struct mixer_channel*c[14];for(unsigned i=0;i<8;++i)c[i]=p.track+i;c[8]=&p.master;c[9]=&p.input;for(unsigned i=0;i<4;++i)c[10+i]=p.source+i;
 for(unsigned i=0;i<14;++i){printf("channel=%u bypass=%u count=%u valid=%d\n",i,c[i]->fx_bypass,c[i]->fx.count,fx_chain_valid(&c[i]->fx,44100));for(unsigned j=0;j<c[i]->fx.count;++j)printf(" slot=%u kind=%u id=%08x state=%llu p0=%.9g p1=%.9g p2=%.9g\n",j,c[i]->fx.stage[j].kind,c[i]->fx.stage[j].native_id,(unsigned long long)c[i]->fx.stage[j].external_state,c[i]->fx.stage[j].parameter[0],c[i]->fx.stage[j].parameter[1],c[i]->fx.stage[j].parameter[2]);}
 return 0;
}
