// Real Edge/WebView-style layout and DOM actions, offline mock clock only.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const path=require('node:path');
const {spawn}=require('node:child_process');
const {EventEmitter}=require('node:events');
const {pathToFileURL}=require('node:url');
const root=path.resolve(__dirname,'../../..');
const profile=fs.mkdtempSync(path.join(process.env.LOCALAPPDATA,'Temp/opencode/edge-ap20-cdp-'));
const browser=spawn('C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe',[
 '--headless=new','--disable-gpu','--no-first-run','--no-default-browser-check',
 '--remote-debugging-port=0','--user-data-dir='+profile,'about:blank'
],{stdio:['ignore','ignore','pipe']});

(async()=>{
 const endpoint=await new Promise((resolve,reject)=>{let output='';browser.stderr.on('data',chunk=>{output+=chunk;const match=output.match(/DevTools listening on (ws:\/\/\S+)/);if(match)resolve(match[1])});browser.once('error',reject);browser.once('exit',()=>reject(Error('Browser exited before DevTools')))});
 const socket=new WebSocket(endpoint),events=new EventEmitter(),pending=new Map();let sequence=0;
 await new Promise((resolve,reject)=>{socket.onopen=resolve;socket.onerror=reject});
 socket.onmessage=event=>{const message=JSON.parse(event.data);if(message.id){const p=pending.get(message.id);if(!p)return;pending.delete(message.id);message.error?p.reject(Error(JSON.stringify(message.error))):p.resolve(message.result)}else events.emit(message.method+'|'+(message.sessionId||''),message.params)};
 function command(method,params={},sessionId){return new Promise((resolve,reject)=>{const id=++sequence;pending.set(id,{resolve,reject});socket.send(JSON.stringify({id,method,params,sessionId}))})}
 async function evaluate(sessionId,expression){const result=await command('Runtime.evaluate',{expression,awaitPromise:true,returnByValue:true},sessionId);if(result.exceptionDetails)throw Error(JSON.stringify(result.exceptionDetails));return result.result.value}
 try{
  for(const [width,height] of [[390,1200],[320,1200],[800,1100]]){
   const {targetId}=await command('Target.createTarget',{url:'about:blank'});
   const {sessionId}=await command('Target.attachToTarget',{targetId,flatten:true});
   await command('Page.enable',{},sessionId);
   await command('Emulation.setDeviceMetricsOverride',{width,height,deviceScaleFactor:1,mobile:true,screenWidth:width,screenHeight:height},sessionId);
   const loaded=new Promise(resolve=>events.once('Page.loadEventFired|'+sessionId,resolve));
   await command('Page.navigate',{url:pathToFileURL(path.join(root,'build/ap-security-preview.html')).href},sessionId);await loaded;
   await evaluate(sessionId,'new Promise(resolve=>setTimeout(resolve,500))');
   const layout=await evaluate(sessionId,'({width:innerWidth,document:document.documentElement.scrollWidth,inputs:document.querySelectorAll("[data-ap-password]").length})');
   assert.equal(layout.width,width);assert.ok(layout.document<=width+1,JSON.stringify(layout));assert.equal(layout.inputs,2);
   const screenshot=await command('Page.captureScreenshot',{format:'png'},sessionId);fs.writeFileSync(path.join(root,`build/ap-security-${width}.png`),Buffer.from(screenshot.data,'base64'));
   const applied=await evaluate(sessionId,`(async()=>{
    const inputs=document.querySelectorAll('[data-ap-password]');
    for(const input of inputs){input.value='Release20 + &=';input.dispatchEvent(new Event('input',{bubbles:true}))}
    document.querySelector('[data-ap-security] input[type=checkbox]').click();
    const original=window.fetch;let request;
    window.fetch=async(url,options)=>{if(url==='/api/v1/wifi/ap/password'){request={url,password:new URLSearchParams(options.body).get('password'),redirect:options.redirect};return {ok:true,json:async()=>({ok:true,saved:true})}}return original(url,options)};
    const saved=await applyApSecurity();return {saved,request,draft:AP.pass,notice:AP.notice};
   })()`);
   assert.equal(applied.saved,true);assert.equal(applied.request.password,'Release20 + &=');assert.equal(applied.request.redirect,'error');assert.equal(applied.draft,'');assert.match(applied.notice,/Пароль сохранён/);
   console.log(`PASS: ${width}px real browser AP editor, zero horizontal overflow, password/confirmation/acknowledgement DOM actions and exact secret POST without redirects.`);
   await command('Target.closeTarget',{targetId});
  }
 }finally{await command('Browser.close').catch(()=>{});socket.close()}
})().catch(error=>{console.error(error);browser.kill();process.exitCode=1});
