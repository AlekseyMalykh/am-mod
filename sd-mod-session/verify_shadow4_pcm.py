from pathlib import Path
import subprocess
import hashlib
import json
import os
import shutil

R = Path.cwd()
O = R / "build/shadow4-pcm"
B = R / "build/shadow4-baseline"

O.mkdir(parents=True, exist_ok=True)

def sha(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()

def compile_run(cmd):
    subprocess.run(cmd, cwd=R, check=True)

def execute(cmd):
    p = subprocess.run(
        cmd, cwd=R, text=True,
        capture_output=True, timeout=300
    )
    if p.returncode:
        print(p.stdout, p.stderr, flush=True)
    p.check_returncode()
    return p.stdout

flags = [
    "-std=c11", "-O2",
    "-Wall", "-Wextra", "-Werror",
    "-Isrc",
    "-DMPC_PAD_MIDI_RECORDING_TRIAL=1",
    "-DMPC_MULTI_INPUT_STAGE1=1",
    "-DMPC_MULTI_INPUT_STAGE2=1"
]

modes = [
    ("host", "gcc", [], []),
    ("arm", "aarch64-linux-gnu-gcc",
     ["-mbranch-protection=standard"],
     ["qemu-aarch64", "-L", os.environ.get(
         "MPC_QEMU_SYSROOT",
         "/home/user/mpc-rootfs-user-20260808"
     )])
]

sources = {
    "shadow3_synth": B / "synth.c",
    "shadow4_synth": R / "src/synth.c",
    "shadow3_fx": B / "fx_advanced.inc",
    "shadow4_fx": R / "src/fx_advanced.inc",
    "fx_owner": R / "src/fx_own.c"
}

before = {k: sha(v) for k,v in sources.items()}

report = {
    "hardware_tested": False,
    "sources_sha256": before,
    "synth": [],
    "fx": []
}

# Preserve the original test and add idle/restart phases
# only to a private fixture.
fixture = (R / "check_synth_dsp_extended.c").read_text()

old = """        for(unsigned v=0;v<VOICES;++v)
            assert(am_synth_instance_owned_on(
                s,36+v*5,100,&notes[s][v]));"""

assert fixture.count(old) == 1
fixture = fixture.replace(old, "")

anchor = "    for(unsigned b=0;b<BLOCKS;++b){"
assert fixture.count(anchor) == 1

fixture = fixture.replace(anchor, anchor + """

        if(b==8 || b==BLOCKS/2)
            for(unsigned s=0;s<slots;++s)
                for(unsigned v=0;v<VOICES;++v)
                    assert(am_synth_instance_owned_on(
                        s,36+v*5,100,&notes[s][v]));

        if(b==BLOCKS/4)
            for(unsigned s=0;s<slots;++s)
                for(unsigned v=0;v<VOICES;++v)
                    assert(am_synth_instance_owned_off(
                        s,notes[s][v]));
""")

sf = O / "check_shadow4_synth.c"
sf.write_text(fixture)

for mode,cc,extra,runner in modes:

    for revision in ("shadow3","shadow4"):
        compile_run([
            cc,*flags,*extra,"-I.",
            str(sf),
            str(sources[revision+"_synth"]),
            "-lm","-pthread",
            "-o",str(O/f"{mode}-{revision}-synth")
        ])

    for slots,profile in (
        (1,0),(1,5),(1,17),(8,5)
    ):
        hashes = {}

        for revision in ("shadow3","shadow4"):
            pcm = O/f"{mode}-{revision}-synth.pcm"

            result = execute([
                *runner,
                str(O/f"{mode}-{revision}-synth"),
                str(slots),str(profile),str(pcm)
            ])

            hashes[revision] = sha(pcm)
            print(revision,result.strip(),flush=True)

        assert hashes["shadow3"] == hashes["shadow4"], (
            f"SYNTH PCM mismatch: {mode} "
            f"slots={slots} profile={profile}"
        )

        report["synth"].append({
            "mode":mode,
            "slots":slots,
            "profile":profile,
            "pcm_identical":True,
            "sha256":hashes["shadow4"]
        })

        print(
            f"PASS SYNTH {mode} slots={slots} "
            f"profile={profile} PCM identical",
            flush=True
        )

        for revision in ("shadow3","shadow4"):
            (O/f"{mode}-{revision}-synth.pcm").unlink()

# Compile the unchanged FX owner against separate
# Shadow3 and Shadow4 advanced DSP implementations.
core = [
    "src/fx_catalog.c",
    "src/fx_chain.c",
    "src/fx_eq.c",
    "src/compressor_dsp.c",
    "src/mixer_buses.c",
    "src/mixer_model.c",
    "src/mixer_meters.c"
]

fx_fixture = r"""
#include "src/fx_advanced.h"
#include "src/fx_catalog.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <math.h>

static const struct fx_catalog_entry *entry(uint32_t id){
 for(unsigned i=0;i<fx_mixer_catalog_count();++i){
  const struct fx_catalog_entry *e=fx_mixer_catalog_at(i);
  if(e->id==id)return e;
 }
 assert(0);
 return NULL;
}

int main(int argc,char **argv){
 assert(argc==2);
 FILE *out=fopen(argv[1],"wb");
 assert(out);

 const unsigned rates[]={44100,48000};
 const unsigned sizes[]={63,128,256,129};

 for(unsigned rate_index=0;rate_index<2;++rate_index){
  unsigned rate=rates[rate_index];

  for(unsigned test=0;test<4;++test){
   uint32_t id=test==3?
       FX_OWN_MULTIBAND:FX_OWN_SPACE_VERB;

   float p[32];
   memcpy(p,entry(id)->defaults,sizeof p);

   if(test!=3){
    p[6]=(float)test*.5f;
    p[2]=.75f;
    p[5]=0;
   }

   void *fx=fx_own_create(id,rate,p);
   assert(fx);

   unsigned position=0;

   for(unsigned block=0;block<512;++block){
    unsigned n=sizes[block%4];
    float x[512];

    if(block==64||block==192||block==320){
     if(test==3){
      p[18]=block==192?.2f:.7f;
      p[19]=block==192?.8f:.4f;
      p[0]=.25f;
      p[1]=.5f;
     }else{
      p[5]=block==192?0:.8f;
      p[3]=block==192?.3f:0;
      p[1]=.6f;
     }
     fx_own_update(fx,p);
    }

    for(unsigned i=0;i<n;++i){
     double t=(double)(position+i)/rate;
     float v=block<256?
       .2f*sinf((float)(6.283185307179586*80*t))+
       .1f*sinf((float)(6.283185307179586*1500*t)):
       0;

     x[2*i]=v;
     x[2*i+1]=-.7f*v;
    }

    position+=n;

    float g=fx_own_process(fx,x,n);
    float bands[3]={0};
    uint32_t meter=fx_own_meter(bands);

    for(unsigned i=0;i<n*2;++i)
     assert(isfinite(x[i]));

    assert(isfinite(g));
    assert(fwrite(x,sizeof(float),n*2,out)==n*2);

    if(test==3){
     assert(fwrite(&g,sizeof g,1,out)==1);
     assert(fwrite(bands,sizeof bands,1,out)==1);
     assert(fwrite(&meter,sizeof meter,1,out)==1);
    }
   }

   fx_own_destroy(fx);
  }
 }

 assert(!fclose(out));
 return 0;
}
"""

ff = O / "check_shadow4_fx.c"
ff.write_text(fx_fixture)

for revision in ("shadow3","shadow4"):
    folder = O / revision
    folder.mkdir(exist_ok=True)

    shutil.copyfile(
        sources["fx_owner"],folder/"fx_own.c"
    )

    shutil.copyfile(
        sources[revision+"_fx"],
        folder/"fx_advanced.inc"
    )

for mode,cc,extra,runner in modes:
    hashes = {}

    for revision in ("shadow3","shadow4"):
        binary = O/f"{mode}-{revision}-fx"
        pcm = O/f"{mode}-{revision}-fx.pcm"

        compile_run([
            cc,*flags,*extra,"-I.",
            str(ff),
            str(O/revision/"fx_own.c"),
            *core,"-lm","-pthread",
            "-o",str(binary)
        ])

        execute([*runner,str(binary),str(pcm)])
        hashes[revision]=sha(pcm)

    assert hashes["shadow3"] == hashes["shadow4"], (
        f"ADVANCED FX PCM/meter mismatch: {mode}"
    )

    report["fx"].append({
        "mode":mode,
        "pcm_and_meters_identical":True,
        "sha256":hashes["shadow4"]
    })

    print(
        f"PASS ADVANCED FX {mode} "
        "PCM and meters identical",
        flush=True
    )

    for revision in ("shadow3","shadow4"):
        (O/f"{mode}-{revision}-fx.pcm").unlink()

assert before == {k:sha(v) for k,v in sources.items()}

report["passed"]=True

(O/"verification.json").write_text(
    json.dumps(report,indent=2)+"\n"
)

print("PASS SHADOW4 PCM COMPARISON",flush=True)
