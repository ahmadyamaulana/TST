import http from 'node:http';
import {readFile} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import {join,extname} from 'node:path';
import {createSimulator} from '../frontend/simulator.js';
const root=fileURLToPath(new URL('../frontend/',import.meta.url));
const sim=createSimulator();
const device=process.env.ESP32_URL?.replace(/\/$/,'');
if(device){const u=new URL(device);if(!['http:','https:'].includes(u.protocol)||u.pathname!=='/'||u.username||u.password||u.search||u.hash)throw Error('ESP32_URL harus URL dasar ESP32, mis. http://192.168.1.20');}
const files=new Set(['index.html','style.css','app.js','simulator.js','firmware.txt']);
function json(res,code,body){res.writeHead(code,{'Content-Type':'application/json; charset=utf-8','Cache-Control':'no-store'});res.end(JSON.stringify(body));}
async function body(req){let data='';for await(const c of req){data+=c;if(data.length>4096)throw Error('Payload terlalu besar');}return JSON.parse(data);}
function validCommand(c){return c&&typeof c==='object'&&!Array.isArray(c)&&Object.keys(c).length===1&&((typeof c.autoMode==='boolean')||['CLEAN_NOW','STOP','CALIBRATE'].includes(c.action));}
async function esp(path,payload){const r=await fetch(device+path,{method:payload?'POST':'GET',headers:payload?{'Content-Type':'application/json'}:{},body:payload?JSON.stringify(payload):undefined,signal:AbortSignal.timeout(3500),redirect:'error'});if(!r.ok)throw Error('ESP32 HTTP '+r.status);return r.json();}
function validateTelemetry(d){for(const k of ['average','median','adcMin','adcMax','highCount','highPercent','baselineValue','thresholdValue','servoPos','acsRaw','uptimeSec'])if(typeof d[k]!=='number'||!Number.isFinite(d[k]))throw Error('Telemetri tidak valid: '+k);for(const k of ['dustStatus','relayStatus','autoMode'])if(typeof d[k]!=='boolean')throw Error('Telemetri tidak valid: '+k);if(d.highPercent<0||d.highPercent>100||d.servoPos<0||d.servoPos>90)throw Error('Telemetri di luar rentang');return d;}
export const server=http.createServer(async(req,res)=>{
  const path=new URL(req.url,'http://localhost').pathname;
  try{
    if(path.startsWith('/api/')){
      if(req.method==='POST'&&req.headers.origin&&req.headers.origin!==`http://${req.headers.host}`&&req.headers.origin!==`https://${req.headers.host}`)return json(res,403,{error:'Origin tidak diizinkan'});
      if(req.method==='GET'&&path==='/api/health')return json(res,200,{ok:true,source:device?'esp32':'simulation'});
      if(req.method==='GET'&&path==='/api/status'){try{return json(res,200,device?{...validateTelemetry(await esp('/api/status')),source:'esp32'}:sim.status());}catch(e){return json(res,503,{error:'ESP32 tidak terjangkau atau data tidak valid: '+e.message,source:'esp32'});}}
      if(req.method==='POST'&&path==='/api/command'){let c;try{c=await body(req);}catch{return json(res,400,{error:'JSON tidak valid'});}if(!validCommand(c))return json(res,400,{error:'Perintah tidak valid'});try{const result=device?await esp('/api/command',c):sim.command(c);if(device&&result.ok!==true)throw Error('ESP32 tidak mengonfirmasi perintah');return json(res,200,{ok:true});}catch(e){return json(res,device?503:409,{error:e.message});}}
      if(req.method==='POST'&&path==='/api/simulation'){if(device)return json(res,403,{error:'Simulasi dinonaktifkan pada mode ESP32'});try{const c=await body(req);return json(res,200,sim.setDust(c.highPercent));}catch(e){return json(res,400,{error:e.message});}}
      return json(res,404,{error:'Endpoint tidak ditemukan'});
    }
    if(req.method!=='GET'&&req.method!=='HEAD')return json(res,405,{error:'Method tidak diizinkan'});
    const name=path==='/'?'index.html':path.slice(1);if(!files.has(name))return json(res,404,{error:'File tidak ditemukan'});
    const b=await readFile(join(root,name));const type={'.html':'text/html','.css':'text/css','.js':'text/javascript','.txt':'text/plain'}[extname(name)];res.writeHead(200,{'Content-Type':type+'; charset=utf-8','X-Content-Type-Options':'nosniff'});res.end(req.method==='HEAD'?undefined:b);
  }catch(e){json(res,500,{error:'Kesalahan server'});}
});
if(process.argv[1]===fileURLToPath(import.meta.url)){const port=Number(process.env.PORT||3000);server.listen(port,process.env.HOST||'127.0.0.1',()=>console.log(`SolarClean: http://localhost:${port} (${device?'ESP32':'simulasi'})`));}
