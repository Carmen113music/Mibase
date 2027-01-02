import subprocess, sys, os, numpy as np, wave, mido
fs=44100; seg=20
def pista(nom,prog,notes,canal=0):
    m=mido.MidiFile(ticks_per_beat=480); t=mido.MidiTrack(); m.tracks.append(t)
    t.append(mido.MetaMessage("set_tempo",tempo=500000)); t.append(mido.Message("program_change",program=prog,channel=canal))
    ev=[]
    for (b,n,d,v) in notes: ev+= [(b,1,n,v),(b+d,0,n,0)]
    ev.sort(); a=0
    for (b,on,n,v) in ev:
        k=int(b*480); t.append(mido.Message("note_on" if on else "note_off",note=n,velocity=v,time=k-a,channel=canal)); a=k
    m.save(nom+".mid"); subprocess.run(["fluidsynth","-ni","-r",str(fs),"-g","0.6","-F",nom+".wav","/usr/share/sounds/sf2/FluidR3_GM.sf2",nom+".mid"],check=True,capture_output=True)
    w=wave.open(nom+".wav"); x=np.frombuffer(w.readframes(w.getnframes()),"<i2").reshape(-1,2)/32768.
    y=np.zeros((fs*seg,2)); n=min(len(x),len(y)); y[:n]=x[:n]; return y
ac=[(45,[57,60,64,69]),(41,[53,57,60,65]),(36,[55,60,64,67]),(43,[55,59,62,67])]
dr,ba,gu,pi=[],[],[],[]
for c in range(seg//2):
    r,n=ac[c%4]; o=c*4
    for b in range(4):
        dr.append((o+b,36 if b%2==0 else 38,.2,110)); dr+=[(o+b,42,.1,80),(o+b+.5,42,.1,70)]
        ba+=[(o+b,r-12 if r>40 else r,.45,105),(o+b+.5,r-12 if r>40 else r,.45,90)]
    for s in (0,1.5,2.5,3.5): gu+=[(o+s+.012*i,x-5 if False else x,.9,95) for i,x in enumerate([r]+n)]
    for s in (0,1,2,3): pi+=[(o+s,x+12,.95,85) for x in n]
def una(nomprova,prog):
    P={"drums":pista("d",0,dr,9),"bass":pista("b",33,ba),"guitar":pista("g",prog,gu),"piano":pista("p",0,pi)}
    P["guitar"]*=1.3
    mix=sum(P.values()); k=.85/abs(mix).max(); P={a:v*k for a,v in P.items()}; mix=mix*k
    mix.astype("<f4").tofile("e.f32"); L=[nomprova]
    for nom,exe,mod,env in (("BS-RoFormer","b/separador/MibaseSeparadorRoformer","model/m.gguf",{"MIBASE_CPU":"1","MIBASE_TROS":"352800"}),("Demucs 6","b/separador/MibaseSeparador","model/d.bin",{})):
        os.makedirs("s",exist_ok=True); r=subprocess.run([exe,mod,"e.f32","s","4","estereo"],env={**os.environ,**env},capture_output=True,text=True)
        L.append("%s codi %d %s"%(nom,r.returncode,[l for l in r.stdout.splitlines() if l.startswith("SEGONS")]))
        for st in ("drums","bass","guitar","piano","vocals","other"):
            x=np.fromfile("s/%s.f32"%st,"<f4").reshape(-1,2)
            if st in P:
                y=P[st]; n=min(len(x),len(y)); L.append("  %-7s SDR %6.2f dB"%(st,10*np.log10((y[:n]**2).sum()/(((y[:n]-x[:n])**2).sum()+1e-9))))
            else: L.append("  %-7s rms %.4f"%(st,np.sqrt((x**2).mean())))
    print("::notice title=Comparacio::"+"%0A".join(L).replace("% ","%25 "))
una("guitarra acustica",25); una("guitarra electrica distorsionada",30); una("electrica neta",27)
