// Real Chrome/CDP test. Uses only built-in Node modules, no external packages.
const fs=require('node:fs'),path=require('node:path'),http=require('node:http'),os=require('node:os'),{spawn}=require('node:child_process'),assert=require('node:assert/strict');
const root=path.resolve(__dirname,'../../..'),html=fs.readFileSync(path.join(root,'source/android/assets/mobile.html'));
const state={device:'ballclock',api_version:1,s:{font:1,bmode:1,color:'ffffff',pal:0,bright:100,netData:1,gmt:420,location:'55.75,37.62',place:'Тестовое место',weatherMin:15,fxMin:240,cryptoMin:10,fiat0:'USD',fiat1:'EUR',fiat2:'CNY',coin0:'BTC',coin1:'ETH',coin2:'SOL',feedRules:'100207'+'000505'.repeat(17)},t:{synced:1,saved:1,time:'12:34:56',ap:1,ip:'192.168.4.1'},art:{names:Array(8).fill('')},feeds:{version:1,status:'ready',busy:-1,sources:[{ok:true,age:60,error:''},{ok:true,age:90,error:'',day:20261209},{ok:true,age:10,error:''},{ok:false,age:0,error:'not_loaded'}],values:['T -12.3C',...Array(17).fill(null)],cities:[{name:'Москва RU',location:'55.75000,37.62000'}]}};
let chrome,server,ws;const pending=new Map();let id=0;
state.s.ssid='Saved home';state.s.apOnly=1;state.scan={supported:1,scanning:0,error:'',nets:['Дом + & = 2.4','12345','Other']};
const cdp=(method,params={})=>new Promise((resolve,reject)=>{const n=++id;pending.set(n,{resolve,reject});ws.send(JSON.stringify({id:n,method,params}));});
const evaluate=async expression=>{const r=await cdp('Runtime.evaluate',{expression,returnByValue:true,awaitPromise:true});if(r.exceptionDetails)throw Error(JSON.stringify(r.exceptionDetails));return r.result.value;};
(async()=>{
 server=http.createServer((req,res)=>{if(req.url==='/'){res.setHeader('Content-Type','text/html; charset=utf-8');res.end(html);return;}res.setHeader('Content-Type','application/json');if(req.url==='/api/state'){res.end(JSON.stringify(state));return;}res.end(JSON.stringify({ok:true,saved:true}));});await new Promise(r=>server.listen(0,'127.0.0.1',r));
 const work=path.join(process.env.LOCALAPPDATA,'Temp/opencode','ballclock-internet-browser-'+Date.now());fs.mkdirSync(work,{recursive:true});
 const ready=new Promise((resolve,reject)=>{chrome=spawn('C:/Program Files/Google/Chrome/Application/chrome.exe',['--headless=new','--disable-gpu','--no-first-run','--disable-extensions','--remote-debugging-port=0','--user-data-dir='+work,'about:blank']);chrome.on('error',reject);chrome.stderr.on('data',data=>{const match=data.toString().match(/DevTools listening on ws:\/\/127\.0\.0\.1:(\d+)/);if(match)resolve(+match[1]);});chrome.on('exit',code=>reject(Error('Chrome exited '+code)));});
 const port=await ready,target=await(await fetch('http://127.0.0.1:'+port+'/json/new?about:blank',{method:'PUT'})).json();ws=new WebSocket(target.webSocketDebuggerUrl);await new Promise((r,j)=>{ws.onopen=r;ws.onerror=j;});ws.onmessage=e=>{const r=JSON.parse(e.data),p=pending.get(r.id);if(p){pending.delete(r.id);r.error?p.reject(Error(JSON.stringify(r.error))):p.resolve(r.result)}};
 await cdp('Page.enable');const loaded=new Promise(resolve=>{const original=ws.onmessage;ws.onmessage=e=>{original(e);if(JSON.parse(e.data).method==='Page.loadEventFired')resolve();};});await cdp('Page.navigate',{url:'http://127.0.0.1:'+server.address().port+'/'});await loaded;
 await evaluate(`(async()=>{if(!Object.keys(S).length)adopt(await(await fetch('/api/state')).json());tab=GROUPS.findIndex(g=>g.name==='Интернет');layout(true);return true})()`);
 const output=path.join(root,'build/internet-ui');fs.mkdirSync(output,{recursive:true});
 for(const [width,height] of [[320,740],[390,844],[800,1280],[1280,800]]){
  await cdp('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:true});
  const metrics=await evaluate(`(()=>{document.querySelector('details').open=true;return {scroll:document.documentElement.scrollWidth,width:innerWidth,details:document.querySelectorAll('details').length,names:FEED_NAMES.length,errors:document.querySelector('.feed-live').textContent}})()`);
  assert.equal(metrics.details,18);assert.equal(metrics.names,18);assert.ok(metrics.scroll<=width+1,JSON.stringify({width,metrics}));assert.match(metrics.errors,/Погода/);
  const shot=await cdp('Page.captureScreenshot',{format:'png',captureBeyondViewport:false});fs.writeFileSync(path.join(output,`${width}x${height}.png`),Buffer.from(shot.data,'base64'));
 }
 await evaluate(`document.querySelectorAll('#tabs button')[4].click()`);
 for(const [width,height] of [[320,740],[390,844],[800,1280],[1280,800]]){
  await cdp('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:true});
  const metrics=await evaluate(`(()=>{const select=document.querySelector('select[data-wifi-networks]');return {scroll:document.documentElement.scrollWidth,options:[...select.options].map(o=>({value:o.value,text:o.textContent})),ssid:W.ssid}})()`);
  assert.ok(metrics.scroll<=width+1);assert.equal(metrics.options.filter(o=>o.value.startsWith('net')).length,3);assert.ok(metrics.options.some(o=>o.value==='manual'));assert.equal(metrics.ssid,'Saved home');
  const shot=await cdp('Page.captureScreenshot',{format:'png',captureBeyondViewport:false});fs.writeFileSync(path.join(output,`wifi-${width}x${height}.png`),Buffer.from(shot.data,'base64'));
 }
 const chosen=await evaluate(`(()=>{const select=document.querySelector('select[data-wifi-networks]');select.value='net1';select.dispatchEvent(new Event('change'));return {ssid:W.ssid,type:typeof W.ssid,stored:S.ssid}})()`);assert.equal(chosen.ssid,'12345');assert.equal(chosen.type,'string');assert.equal(chosen.stored,'Saved home');
 console.log('PASS: real Chrome internet and Wi-Fi tabs at 320/390/800/1280px; dropdown/hidden-network option, exact SSID draft, 18 schedules and no horizontal overflow. Screenshots: build/internet-ui.');
})().catch(e=>{console.error(e);process.exitCode=1;}).finally(()=>{if(ws)ws.close();if(chrome)chrome.kill();if(server)server.close();});
