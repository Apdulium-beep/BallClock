"""Create an offline browser fixture of the real mobile AP editor (no clock requests)."""
import json
from pathlib import Path

root=Path(__file__).resolve().parents[3]
html=(root/'source/android/assets/mobile.html').read_text(encoding='utf-8')
state={'device':'ballclock','s':{'font':2,'apOnly':1,'ssid':'','showIp':0,'gmt':420},
       't':{'synced':1,'saved':1,'time':'12:34:56','ap':1,'ip':'192.168.4.1','apPasswordSupported':1,'apSecured':0},
       'scan':{'supported':1,'scanning':0,'nets':[]},'art':{'names':[]}}
mock='<script>window.fetch=async()=>({ok:true,json:async()=>('+json.dumps(state)+')});</script>'
html=html.replace('</head>',mock+'</head>')
html=html.replace('</body>',"<script>setTimeout(()=>{tab=4;AP.enabled=true;AP.dirty=true;layout(true);document.body.setAttribute('data-overflow',document.documentElement.scrollWidth>innerWidth?'yes':'no');document.body.setAttribute('data-window',innerWidth);document.body.setAttribute('data-document',document.documentElement.scrollWidth)},200)</script></body>")
output=root/'build/ap-security-preview.html';output.write_text(html,encoding='utf-8');print(output)
