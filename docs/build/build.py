# makes ../index.html from page.html, page.css, page.js, flash.js, data.json (menus) and shark.woff (the device's letters, see font.py)
import json, hashlib, os
B=os.path.dirname(os.path.abspath(__file__))+'/'; R=lambda f:open(B+f).read()
data=json.loads(R('data.json'))
parts=[('Size','About 80 × 50 × 18 mm without antennas, 110 g','front',.46,.40,0),
('Touch screen','2.4 inch, colour, 240 × 320','front',.41,.415,470),
('Wi‑Fi antenna','Wi‑Fi 6 on 2.4 and 5 GHz','front',.303,.10,430),
('GPS antenna','GPS and BeiDou, ATGM336H receiver','front',.612,.09,430),
('Power button','On the right side','front',.785,.241,330),
('Memory card','microSD slot for your files and updates','side',.607,.611,480),
('Lights','GPS, status and charging','side',.357,.565,480),
('Case','Black PETG, 3D printed, closed with four screws','back',.647,.263,480)]      # name, text, photo, the place in it, how many of its pixels to show (0 = all)
tiles=['Safety Check','Hidden Cam Finder','Tracker Watch','Evil Twin Watch','WiFi Body','WiFi Radar','New Device Alert','Games']
specs=[('Chip','ESP32‑C5'),('Other radios','Bluetooth 5 LE, Zigbee and Thread (802.15.4)'),('Battery','2000 mAh, built in'),('Charging','USB‑C, 5 V / 1 A')]
qa=[('Do I need a phone or a computer?','No. The M5Shark has its own screen and battery and works alone.'),
('Will it find every hidden camera?','No. It finds cameras that send over Wi‑Fi. A camera that is switched off, or that only records to a card, sends nothing and stays invisible to it. Treat every result as a clue and look with your own eyes too. If you find something in a rented room, take a photo, tell the host or the police, and do not take it apart.'),
('What does WiFi Body see?','Movement. A person who moves changes the Wi‑Fi signal in a room, and the M5Shark reads those changes. It does not see a picture and cannot tell who is there. The breathing estimate is not a medical reading. WiFi Sensing is new in R159 and still in development.'),
('Where may I use it?','Use the testing tools only on networks and devices that are yours, or that you have permission to test. The rules differ from country to country.'),
('What else do I need?','A USB‑C cable for charging, and a microSD card if you want to save files or install updates from the card.'),
('How do I update it?','<a href="#flash">Flash it from this page</a> with a computer, or copy the file update.bin from GitHub to the microSD card and choose Update Firmware on the device. Very old versions need one update over USB first.'),
('Can I add apps?','Yes, since R160. An app is one small text file on the memory card. Twelve are ready: games like Reef Run and Tower, and tools like Best Spot and Focus. <a href="https://github.com/M5Shark/M5Shark/tree/main/docs/apps">Get them on GitHub</a>, copy them into the folder APPS on the card and open Fun, then Apps. You can also make your own. Apps cannot read your files, go online or attack anything.'),
('Does it belong to ESP32 Marauder?','No. The hardware works with ESP32 Marauder firmware, but M5Shark is a separate project and is not connected to it.')]
files=[('m5shark.bin','firmware',0x10000),('bootloader.bin','bootloader',0x2000),('partitions.bin','partition table',0x8000),('boot_app0.bin','start selector',0xe000)]
V='R160'; D=f'flash/{V.lower()}/'; raw={f:open(B+'../'+D+f,'rb').read() for f,_,_ in files}
fw={'version':V,'dir':D,'lib':'flash/esptool-js-0.7.1.js','files':[{'file':f,'name':n,'at':a,'sha256':hashlib.sha256(raw[f]).hexdigest()} for f,n,a in files]}
count=sum(1 for m in data['menus'].values() for t in m['t'] if t[0]!='back' and t[0] not in data['menus'])
js=lambda o:json.dumps(o,ensure_ascii=False,separators=(',',':')).replace('</','<\\/')
out=R('page.html')
import re, base64
def path(m):                                                             # where a tool is in the menu of the device
    n=m[1]
    for i,x in data['menus'].items():
        if any(t[1]==n and t[0]!='back' for t in x['t']):
            p=[]
            while i!='main': p.insert(0,data['menus'][i]['n']); i=data['menus'][i]['up']
            return '<p class="path"><span class="hide">On the device: </span>'+' &gt; '.join(f'<span>{x}</span>' for x in p+[n])+'</p>'
    raise SystemExit('no tool '+n)
def box(m):                                                              # px(line,inside): a box with pixel corners, for border-image
    line,fill=m[1],m[2]
    svg=f"<svg xmlns='http://www.w3.org/2000/svg' width='7' height='7' shape-rendering='crispEdges'><path fill='{line}' d='M2 0h3v1H2zM2 6h3v1H2zM0 2h1v3H0zM6 2h1v3H6zM1 1h1v1H1zM5 1h1v1H5zM1 5h1v1H1zM5 5h1v1H5z'/>"+(f"<path fill='{fill}' d='M2 1h3v1h1v3H5v1H2V5H1V2h1z'/>" if fill!='none' else '')+"</svg>"
    return 'url("data:image/svg+xml,'+svg.replace('#','%23').replace('<','%3C').replace('>','%3E')+'")'
css=re.sub(r'px\((#?\w+),(#?\w+)\)',box,R('page.css').strip()).replace('SHARKFONT','data:font/woff;base64,'+base64.b64encode(open(B+'shark.woff','rb').read()).decode())
out=re.sub(r'\{\{PATH:([^}]+)\}\}',path,out)
for k,v in {'CSS':css,'JS':R('page.js').strip(),'FLASHJS':R('flash.js').strip(),'DATA':js(data),'FW':js(fw),'COUNT':count,'VER':V,'MB':f'{len(raw["m5shark.bin"])/1e6:.1f}','TILES':''.join(f'<button type="button" data-run="{t}"><i data-icon="{t}"></i><span>{"Snake" if t=="Games" else t}</span></button>' for t in tiles),'SPOTS':js([p[2:] for p in parts]),'PARTS':''.join(f'<li><button type="button" aria-pressed="{"true" if i==0 else "false"}"><b>{p[0]}</b><span>{p[1]}</span></button></li>' for i,p in enumerate(parts)),
 'BUY':'https://m5shark.com/products/m5shark-marauder-v8','GIT':'https://github.com/M5Shark/M5Shark',
 'SPECS':''.join(f'<div><dt>{a}</dt><dd>{b}</dd></div>' for a,b in specs),'QA':''.join(f'<details{" open" if i==0 else ""}><summary>{a}</summary><p>{b}</p></details>' for i,(a,b) in enumerate(qa))}.items(): out=out.replace('{{'+k+'}}',str(v))
assert '{{' not in out.replace('`{{','') , out[out.find('{{')-40:out.find('{{')+40]
open(B+'../index.html','w').write(out); print(len(out),'letters,',count,'tools')
