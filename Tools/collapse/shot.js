const {chromium}=require('playwright'),fs=require('fs'),http=require('http');
const root='/home/user/collapse2/site/',W='/tmp/web/node_modules/three/';
(async()=>{const srv=http.createServer((q,r)=>{const f=root+(q.url.split(/[?#]/)[0].slice(1)||'index.html');fs.readFile(f,(e,d)=>{r.writeHead(e?404:200,{'content-type':f.endsWith('html')?'text/html':f.endsWith('js')?'text/javascript':'application/json'});r.end(d)})}).listen(8124);
const b=await chromium.launch({args:['--use-gl=swiftshader','--enable-webgl','--ignore-gpu-blocklist']});
const [w,h,dpr,out,...jobs]=process.argv.slice(2);const p=await b.newPage({viewport:{width:+w,height:+h},deviceScaleFactor:+dpr});
p.on('console',m=>console.log(m.text()));p.on('pageerror',e=>console.log('ERR',e.message));
await p.route('**/three.min.js',r=>r.fulfill({path:W+'build/three.min.js'}));await p.route('**/OrbitControls.js',r=>r.fulfill({path:W+'examples/js/controls/OrbitControls.js'}));await p.route('**fonts.g*/**',r=>r.abort());
await p.goto('http://localhost:8124/index.html');await p.waitForFunction(()=>document.getElementById('load').hidden,{timeout:60000});
for(const j of jobs){const[v,c,t,full]=j.split(',');await p.evaluate(async([v,c,t])=>{await peak.pick(+v);peak.look(c);peak.set(+t);await new Promise(r=>setTimeout(r,60))},[v,c,t]);await p.waitForTimeout(400);
 const o=`${out}_${v}_${c}_${Math.round(t*100)}.jpg`;if(full)await p.screenshot({path:o,type:'jpeg',quality:88});else await p.locator('#c').screenshot({path:o,type:'jpeg',quality:90,style:'#cams{display:none}'});console.log(o)}
await b.close();srv.close()})()
