import pathlib, zipfile, hashlib, json, csv
import numpy as np

OUT = pathlib.Path(__file__).resolve().parent
rows=[]
def integer(bits):
    return int(''.join(map(str,bits)),2)
def crc15(bits):
    c=0
    for v in bits:
        f=(c>>14)^v
        c=(c<<1)&0x7fff
        if f: c^=0x4599
    return c
for p in pathlib.Path('D:/S32').rglob('*.atkdl'):
    z=zipfile.ZipFile(p)
    settings=z.read('set.ini').decode('utf-8-sig')
    st=json.loads(next(x.split('=',1)[1] for x in settings.splitlines() if x.startswith('settingData=')))
    hz=st['setHz']; depth=10000000
    files=sorted(n for n in z.namelist() if n.startswith('0/') and n.endswith('.bin'))
    b=np.unpackbits(np.frombuffer(b''.join(z.read(n) for n in files),dtype=np.uint8),bitorder='little')[:depth]
    edges=np.flatnonzero(b[1:]!=b[:-1])+1
    internal='error' in p.name.lower(); nominal=39 if internal else 40
    # Candidate SOFs: falling edges preceded by at least seven recessive bits.
    starts=[i for i,e in enumerate(edges) if b[e]==0 and (i==0 or e-edges[i-1]>7*nominal)]
    result=[]
    for ix in starts:
        e0=int(edges[ix]); raw=[]; positions=[]; runlens=[]
        for j in range(ix,min(ix+180,len(edges))):
            e=int(edges[j]); end=int(edges[j+1]) if j+1<len(edges) else depth
            n=int(round((end-e)/nominal))
            raw.extend([int(b[e])]*min(n,180)); positions.extend([e+k*nominal for k in range(min(n,180))])
            runlens.append((end-e,n))
            if len(raw)>180: break
        clean=[]; ri=0; last=None; run=0; stuff=[]; fail=None; target=19
        while len(clean)<target and ri<len(raw):
            v=raw[ri]
            if run==5:
                if v==last: fail=f'stuff error raw bit {ri}';break
                stuff.append(ri); last=v;run=1;ri+=1;continue
            clean.append(v);run=run+1 if v==last else 1;last=v;ri+=1
            if len(clean)==19:
                dlc=integer(clean[15:19]);target=19+8*min(dlc,8)+15
        r={'start_sample':e0,'start_us':e0/hz*1e6,'id':hex(integer(clean[1:12])) if len(clean)>=12 else None,'error':fail}
        if not fail and len(clean)==target:
            # A mandatory stuff bit may follow the last CRC bit.
            if run==5:
                if raw[ri]==last:r['error']='stuff error after CRC'
                else:stuff.append(ri);ri+=1
            dlc=integer(clean[15:19]);payload=clean[19:-15]
            r.update(dlc=dlc,data=' '.join(f'{integer(payload[k:k+8]):02X}' for k in range(0,len(payload),8)),crc=hex(integer(clean[-15:])),crc_expected=hex(crc15(clean[:-15])),crc_ok=integer(clean[-15:])==crc15(clean[:-15]),stuff_count=len(stuff),tail=''.join(map(str,raw[ri:ri+18])),crc_end_raw_bit=ri)
        # SOF + ID10 are 00, ID9 + ID8 are 11 for ID 0x301.
        if len(edges)>ix+2:
            r['four_bit_us']=(int(edges[ix+2])-e0)/hz*1e6
        result.append(r)
    # Stable run-duration estimate: same-polarity edges over known rounded bit counts.
    estimates=[]
    for i in range(len(edges)-2):
        d=int(edges[i+2]-edges[i]);n=round(d/nominal)
        if 2<=n<=10 and abs(d-n*nominal)<4:estimates.append((d,n))
    tq=sum(d for d,n in estimates)/sum(n for d,n in estimates)/hz*1e6
    report={'file':str(p),'sha256':hashlib.sha256(p.read_bytes()).hexdigest(),'sample_rate':hz,'depth':depth,'setting':st,'edge_count':len(edges),'candidate_count':len(result),'fitted_bit_us':tq,'fitted_kbps':1000/tq,'frames':result}
    name=p.parent.name+('_internal' if internal else '_external')
    (OUT/(name+'.json')).write_text(json.dumps(report,ensure_ascii=False,indent=2),encoding='utf-8')
    from collections import Counter
    patterns=Counter((r.get('dlc'),r.get('data'),r.get('crc_ok'),r.get('tail'),r.get('error')) for r in result)
    summary={'capture':name,'edges':len(edges),'attempts':len(result),'bit_us':tq,'kbps':1000/tq,'patterns':[(str(k),v) for k,v in patterns.items()],'first_frames':result[:4]}
    rows.append(summary)
(OUT/'summary.json').write_text(json.dumps(rows,ensure_ascii=False,indent=2),encoding='utf-8')
print(json.dumps(rows,ensure_ascii=True,indent=2))
