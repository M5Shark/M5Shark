# Lists every tile RunSetup builds: "menu<TAB>name<TAB>menu it opens", in order.
import re,sys,os
R=sys.argv[1]; m=open(R+'/m5shark/MenuFunctions.cpp').read()
m=m[m.index('void MenuFunctions::RunSetup()'):]; m=m[:m.index('this->organizeMenus();')]
m=re.sub(r'/\*.*?\*/','',m,flags=re.S)
L=''.join(open(R+'/m5shark/'+f,errors='replace').read() for f in os.listdir(R+'/m5shark') if f.startswith('lang'))
tab=re.search(r'text_table1\[\][^{]*\{(.*?)\};',L,re.S)
def val(e):
  e=e.strip()
  if e.startswith('"'): return e.strip('"')
  q=re.match(r'text_table1\[(\d+)\]',e)
  if q: return val([x.strip() for x in tab[1].replace('\n',' ').split(',') if x.strip()][int(q[1])])
  z=re.search(r'\b'+re.escape(e)+r'\[?\]?\s*(?:PROGMEM)?\s*=\s*"([^"]*)"',L); return z[1] if z else None
seen=set()
for q in re.finditer(r'addNodes\(&(\w+), ((?:"[^"]*")|text_table1\[\d+\]|\w+),\s*(\w+),(?:[^\[]{0,60})\[[^\]]*\]\(\)(?:\s*mutable)?\s*\{',m,re.S):
  n=(val(q[2]) or '').strip()
  if not n or (q[1],n) in seen: continue
  seen.add((q[1],n)); go=re.search(r'changeMenu\(&(\w+)',m[q.end():q.end()+500].split('addNodes')[0])
  print(q[1],n,go[1] if go else '-',sep='\t')
