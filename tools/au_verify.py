"""Render the built AU through AudioUnitRender without opening an audio device."""
from pathlib import Path
import json, os, re, subprocess, time
import numpy as np

root=Path(__file__).resolve().parents[1]
work=root/'build/au-043'
host=work/'au_host'
component=root/'build/VolanteStudy_artefacts/Release/AU/Volante.component'
rows=[]
ranges={name:(float(low),float(high)) for name,low,high in
        re.findall(r'\{"[^"]+","([^"]+)",(-?[\d.]+),(-?[\d.]+),', (root/'src/Controls.h').read_text())}
ranges['Host sync']=(0,1)
def render(x, params, rate=48000, block=512, channels=2, **flags):
    env=os.environ.copy()
    env.update(VOLANTE_COMPONENT=str(component),VOLANTE_HOST_RATE=str(rate),
               VOLANTE_HOST_BLOCK=str(block),VOLANTE_CHANNELS=str(channels))
    env.update({f'VOLANTE_{k}':str(v) for k,v in flags.items()})
    args=[str(host)]
    for key,value in params.items():
        low,high=ranges[key]
        args.extend([key,str((value-low)/(high-low))])
    start=time.monotonic()
    run=subprocess.run(args,input=x.astype('<f4').tobytes(),capture_output=True,env=env,check=True,timeout=45)
    y=np.frombuffer(run.stdout,'<f4').reshape(-1,2).copy()
    assert len(y)==len(x) and np.isfinite(y).all() and np.max(np.abs(y))<=1.001
    return y,time.monotonic()-start,run.stderr.decode()
for rate,block in [(44100,32),(48000,127),(48000,512),(96000,2048)]:
    for channels in [1,2]:
        x=np.zeros(3*rate);t=np.arange(rate//2)/rate
        x[:len(t)]=.1*np.sin(2*np.pi*220*t)*np.sin(np.pi*np.arange(len(t))/len(t))**2
        for medium in [0,1,2]:
            y,seconds,_=render(x,{'Type':medium,'Time':0,'Mechanics':193,'Wear':128,
                       'Repeats':194,'Spring':142,'Spring decay':198},rate,block,2,INPUT_CHANNELS=channels)
            late=float(np.max(np.abs(y[rate:])))
            assert late>1e-6,('missing feedback/spring tail',rate,block,channels,medium)
            rows.append(dict(rate=rate,block=block,input_channels=channels,output_channels=2,medium=medium,tail_peak=late,wall_s=seconds))
            print(rows[-1],flush=True)
r=48000
x=.05*np.sin(2*np.pi*733*np.arange(r)/r)
for ch in [1,2]:
    y,_,_=render(x,{'Wet mix':0},channels=2,INPUT_CHANNELS=ch,**({'RIGHT_ONLY':1} if ch==2 else {}))
    expected=np.stack((x,x),axis=1) if ch==1 else np.stack((np.zeros_like(x),x),axis=1)
    assert np.max(abs(y-expected))<1e-7,'AU dry stereo or default gain'
y,_,state=render(x,{'Wet mix':45},VERIFY_STATE=1,PC_CHECK=1)
assert 'independent mutation and state reload passed' in state and 'recalled successfully' in state
bypass,_,_=render(x,{'Wet mix':100},BYPASS=1)
assert np.max(abs(bypass-x[:,None]))<1e-7,'host bypass'
# Host tempo must override 200 ms Time, then track 120 -> 150 BPM.
x=np.zeros(3*r);x[int(.1*r)]=.1;x[int(1.2*r)]=.1
p={'Type':0,'Time':0,'Wet mix':100,'Echo level':255,'Repeats':0,
   'Head 1 playback':0,'Head 2 playback':0,'Head 3 playback':0,'Head 4 playback':2,
   'Head 4 return':0,'Host sync':1,'Spring':0}
y,_,_=render(x,p,BEAT_CHECK=1,TEMPO_CHANGE=1)
arrivals=[]
for center in [.6,1.6]:
    begin=int((center-.01)*r);end=int((center+.01)*r)
    k=begin+int(np.argmax(abs(y[begin:end,0])))
    assert abs(k/r-center)<.002,(center,k/r)
    arrivals.append(k/r)
# Verify native AU mono-in/stereo-out and stereo-in/stereo-out panning.
x=np.zeros(2*r);x[int(.1*r)]=.1
p={'Type':0,'Time':0,'Wet mix':100,'Echo level':255,'Repeats':0,'Spring':0,
   'Head 1 playback':2,'Head 2 playback':0,'Head 3 playback':0,'Head 4 playback':0,
   'Head 4 return':0,'Output mode':1}
panning=[]
for ins in [1,2]:
    left,_,_=render(x,{**p,'Head 1 pan':-1},INPUT_CHANNELS=ins)
    right,_,_=render(x,{**p,'Head 1 pan':1},INPUT_CHANNELS=ins)
    mono,_,_=render(x,{**p,'Head 1 pan':-1,'Output mode':0},INPUT_CHANNELS=ins)
    lp=np.max(abs(left),axis=0);rp=np.max(abs(right),axis=0)
    assert lp[0]>.001 and lp[1]<1e-9,(ins,lp)
    separation=float(20*np.log10(rp[1]/rp[0]))
    assert separation>23,(ins,separation)
    assert np.max(abs(mono[:,0]-mono[:,1]))<1e-9,'Mono Sum compatibility'
    panning.append(dict(inputs=ins,outputs=2,left_peak=lp.tolist(),right_separation_db=separation))
report=dict(stereo_panning=panning,version='0.4.3',audio_unit_render_cases=rows,stereo_dry_unity=True,
            two_instances_and_classinfo_restore=True,midi_pc_006_warm_tape=True,
            host_bypass_unity=True,host_tempo_change_arrivals=arrivals)
(work/'audio-unit-render.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS AU render, dry channels, mono, bypass, MIDI program, state, multiple instances and host tempo')
