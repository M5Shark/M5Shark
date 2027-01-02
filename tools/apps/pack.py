#!/usr/bin/env python3
"""Makes docs/apps/catalog.json, the list the phone app shows, from the apps in docs/apps, and puts each app's icon
into its first lines. The pictures come from the simulator (tools/apps/play). usage: pack.py [folder in the phone app]"""
import hashlib,json,os,re,shutil,subprocess,sys
D=os.path.dirname(os.path.abspath(__file__)); R=os.path.join(D,'../..'); A=os.path.join(R,'docs/apps'); O=os.path.join(D,'out/shots')
sys.path.insert(0,D); import icons,png
# apps other people shared: shark-studio/tools/take.mjs looked at them and wrote this list
PEOPLE=json.load(open(A+'/people.json')) if os.path.exists(A+'/people.json') else []
# in this order in the app; the pictures that show it best
ORDER=[('reef-run',(1,2,0)),('tower',(2,1,0)),('bricks',(2,1,0)),('merge',(1,)),('mines',(1,2)),('trip',(1,)),('best-spot',(2,1)),('focus',(1,2)),('passwords',(1,2)),('dice',(2,1,4)),('life',(3,2,1)),('mirror',(2,1)),('shark-studio',(1,))]
DECK=[('something_new','Tells you when a new signal stays'),('rush_hour','When is the air full?'),('zigbee_channel','The quietest channel for lamps'),('bluetooth_lanes','How busy phones and tags keep it')]
def head(t): 
    h={}
    for l in t.splitlines():
        if not l.startswith('-- '): break
        k,_,v=l[3:].partition(': '); h[k]=v.strip()
    return h
subprocess.check_call([os.path.join(D,'build.sh')])
os.makedirs(O,exist_ok=True)
jobs=[(n,subprocess.Popen([D+'/out/sim',f'{A}/{n}.lua',f'{D}/play/{n}.txt',O,'3'],stdout=subprocess.PIPE,text=True)) for n,_ in ORDER]
for n,j in jobs:
    t=j.communicate()[0]; print(t,end='')
    if j.returncode: sys.exit(n+' does not run')
have={f[:-4] for f in os.listdir(A) if f.endswith('.lua')}; assert have=={n for n,_ in ORDER}|{a['id'] for a in PEOPLE},have
out=[]
for n,shots in ORDER:
    p=f'{A}/{n}.lua'; t=open(p).read(); t=re.sub(r'^-- icon: .*\n','',t,flags=re.M)
    i=t.index('\n',t.index('-- about: '))+1; t=t[:i]+'-- icon: '+icons.hexed(n)+'\n'+t[i:]; open(p,'w').write(t)
    b=t.encode(); h=head(t); assert t.isascii() and len(b)<=65536 and len(h['about'])<=30 and len(h['name'])<=24 and h['kind'] in('game','tool','fun'),n
    names=[]
    for k,s in enumerate(shots):
        w,hh,d=png.ppm(f'{O}/{n}-{s}.ppm'); f=f'{n}-{k+1}.png'; png.png(f'{A}/{f}',w,hh,d,2); names.append(f)
    out.append(dict(id=n,device='m5shark',name=h['name'],version=int(h['version']),api=int(h['api']),kind=h['kind'],about=h['about'],more=h['more'],uses=[u for u in re.split(r'[ ,]+',h.get('uses','')) if u],file=n+'.lua',size=len(b),sha256=hashlib.sha256(b).hexdigest(),icon=icons.hexed(n),pictures=names))
for n,about in DECK:
    b=open(f'{A}/sharkdeck/{n}.py','rb').read(); l=b.decode().splitlines(); assert len(b)<=16384
    out.append(dict(id=n,device='sharkdeck',name=l[0].strip('# '),version=1,api=1,kind='tool',about=about,more=l[1].strip('# '),uses=['radio'],file=f'sharkdeck/{n}.py',size=len(b),sha256=hashlib.sha256(b).hexdigest(),icon=icons.hexed(n),pictures=[]))
for a in PEOPLE:
    b=open(f"{A}/{a['file']}",'rb').read(); assert a['sha256']==hashlib.sha256(b).hexdigest() and a['id'] not in dict(ORDER),a['id']
    out.append({k:v for k,v in a.items() if k!='github'})
json.dump(dict(format=1,apps=out),open(f'{A}/catalog.json','w'),indent=1); print(len(out),'apps')
if len(sys.argv)>1:
    T=sys.argv[1]; shutil.rmtree(T,ignore_errors=True); os.makedirs(T+'/sharkdeck')       # a copy made here, never edited there
    for f in ['catalog.json']+[a['file'] for a in out]+[p for a in out for p in a['pictures']]: shutil.copy(f'{A}/{f}',f'{T}/{f}')
    print('copied to',T,sum(os.path.getsize(os.path.join(r,f)) for r,_,fs in os.walk(T) for f in fs)//1024,'KB')
