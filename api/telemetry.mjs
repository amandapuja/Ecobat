/**
 * ECOBAT Smart AI BMS - Real-Time Telemetry & Arduino Gateway API
 * Endpoint: POST & GET /api/telemetry
 * Allows Arduino, ESP32, ESP8266, Raspberry Pi, or external sensors to:
 * 1. POST battery telemetry (voltage, current, temperature, soc, cells) to the dashboard.
 * 2. GET pending commands (fan_pwm, contactor state, estop) set from the web dashboard.
 */

// Global in-memory cache for the serverless instance
const defaults = {
  voltage: 350.2,
  current: -45.1,
  temperature: 29.4,
  soc: 64.5,
  soh: 97.8,
  contactor: "CLOSED",
  cooling_fan_pwm: 35,
  current_limit: 90,
  estop: false,
  cells: [3.65, 3.64, 3.65, 3.66, 3.64, 3.65, 3.65, 3.64, 3.65, 3.65, 3.64, 3.66, 3.65, 3.64, 3.65, 3.65],
  source: "default",
  updated_at: Date.now()
};

const initialCommand = {
  fan_pwm: 35,
  contactor: "CLOSED",
  current_limit: 90,
  estop: false,
  updated_at: Date.now()
};

// Cloud telemetry can use a private Redis REST endpoint. Never persist actuator commands.
let latestTelemetry=defaults, latestCommand=initialCommand;
const url=process.env.UPSTASH_REDIS_REST_URL || process.env.KV_REST_API_URL;
const token=process.env.UPSTASH_REDIS_REST_TOKEN || process.env.KV_REST_API_TOKEN;
const key='ecobat:telemetry:v1';
async function redis(command){
 const r=await fetch(url,{method:'POST',headers:{Authorization:'Bearer '+token,'Content-Type':'application/json'},body:JSON.stringify(command),signal:AbortSignal.timeout(2500)});
 if(!r.ok)throw Error('Storage unavailable');
 const data=await r.json();
 if(data.error)throw Error('Storage unavailable');
 return data.result;
}
const ranges={voltage:[0,5000],current:[-10000,10000],temperature:[-150,500],soc:[0,100],soh:[0,100],cooling_fan_pwm:[0,100],current_limit:[0,10000]};
function parse(body){
 if(!body||typeof body!=='object'||Array.isArray(body))return null;
 const fields={};
 for(const [raw,v] of Object.entries(body)){
  const k=raw==='temp'?'temperature':raw==='fan_pwm'?'cooling_fan_pwm':raw==='set_contactor'?'contactor':raw;
  if(Object.hasOwn(ranges,k)){
   if(!Number.isFinite(v)||v<ranges[k][0]||v>ranges[k][1])return null;
  }else if(k==='cells'){
   if(!Array.isArray(v)||![4,8,16].includes(v.length)||!v.every(x=>Number.isFinite(x)&&x>=0&&x<10))return null;
  }else if(k==='contactor'){
   if(!['OPEN','CLOSED'].includes(v))return null;
  }else if(k==='estop'){
   if(typeof v!=='boolean')return null;
  }else if(k==='source'){
   if(typeof v!=='string'||!/^[-a-zA-Z0-9_. ]{1,48}$/.test(v))return null;
  }else continue;
  fields[k]=v;
 }
 return fields;
}
export default async function handler(req,res){
 res.setHeader('Cache-Control','private, no-store');
 const now=Date.now();
 const secret=process.env.ECOBAT_DEVICE_TOKEN;
 const authorized=!!secret&&req.headers.authorization==='Bearer '+secret;
 if(!['GET','POST'].includes(req.method))return res.status(405).end();
 let data;
 if(req.method==='POST'){
  if(secret&&!authorized)return res.status(401).json({ok:false,error:'Device authorization required'});
  try{data=parse(typeof req.body==='string'?JSON.parse(req.body):req.body)}catch{}
  if(!data||!Object.keys(data).length)return res.status(400).json({ok:false,error:'Invalid telemetry'});
 }
 try{
  const storage=url&&token?'redis':'memory';
  const saved=storage==='redis'?JSON.parse(await redis(['GET',key])||'null'):latestTelemetry;
  const telemetry=saved&&now-saved.updated_at<15000?saved:defaults;
  const command=now-latestCommand.updated_at<10000?latestCommand:initialCommand;
  if(!data)return res.status(200).json({ok:true,storage,telemetry,server_time:now,...(authorized?{command}:{})});
  if(['voltage','temperature','current','soc','soh','cells'].some(k=>k in data)){
   const next={...telemetry,...data,source:authorized?'verified_wifi':'demo_wifi',updated_at:now};
   if(storage==='redis')await redis(['SET',key,JSON.stringify(next),'EX',15]);
   else latestTelemetry=next;
   return res.status(200).json({ok:true,status:'telemetry_received',updated_at:now,...(authorized?{command}:{})});
  }
  if(!authorized)return res.status(401).json({ok:false,error:'Device authorization required'});
  if('cooling_fan_pwm' in data){data.fan_pwm=data.cooling_fan_pwm;delete data.cooling_fan_pwm}
  if('source' in data)return res.status(400).json({ok:false});
  latestCommand={...command,...data,updated_at:now};
  return res.status(200).json({ok:true,status:'command_updated',command:latestCommand});
 }catch{return res.status(503).json({ok:false,error:'Storage unavailable'})}
}
