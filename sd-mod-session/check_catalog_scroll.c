#include "fx_catalog.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
static struct fx_catalog_entry ext[256];
static char labels[256][32];
static unsigned size,calls;
unsigned am_external_catalog_count(void){return size;}
const struct fx_catalog_entry*am_external_catalog_at(unsigned i){
    ++calls;assert(i<size);return &ext[i];
}
int main(void){
    for(unsigned i=0;i<256;++i){
        snprintf(labels[i],32,"%sUnit %03u",i%5?"":"HS ",i);
        ext[i].name=labels[i];ext[i].category=i%2?"EQ":"Guitar";
    }
    ext[0].name="Drum Color";
    for(unsigned pass=0;pass<3;++pass){
        size=pass==0?0:pass==1?12:256;
        const char*queries[]={"","uNiT 0","nothing here",""};
        for(unsigned q=0;q<4;++q){
            fx_mixer_search_set(queries[q]);
            for(unsigned f=0;f<fx_mixer_category_count();++f){
                unsigned n=fx_mixer_filtered_count(f);
                printf("%u %s %u",f,fx_mixer_category_name(f),n);
                for(unsigned j=0;j<n;++j)printf(" %u",fx_mixer_filtered_index(f,j));
                puts("");
                assert(!fx_mixer_filtered_index(f,n));
            }
        }
    }
    for(unsigned f=0;f<=1;++f){
        unsigned n=fx_mixer_filtered_count(f);assert(n>=6);
        calls=0;clock_t t=clock();unsigned sum=0;
        for(unsigned i=0;i<20;++i){
            n=fx_mixer_filtered_count(f);
            for(unsigned j=0;j<6;++j)sum+=fx_mixer_catalog_at(fx_mixer_filtered_index(f,n-6-j))->name[0];
        }
        fprintf(stderr,"filter=%u sum=%u reads=%u us/frame=%.2f\n",f,sum,calls,1e6*(clock()-t)/CLOCKS_PER_SEC/20);
    }
}
