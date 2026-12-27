import {Monitor,Config} from './monitor'
import {host,rpc} from './lcu'
let monitor:Monitor|undefined,emit:(e:any[])=>void
const valid=(x:Config)=>x&&['accept','grab','side','public'].every(k=>typeof x[k]==='boolean')&&
 Array.isArray(x.heroes)&&x.heroes.length<=300&&x.heroes.every(i=>Number.isInteger(i)&&i>0&&i<10000)
async function start(){
 try{
  const {check,settings}=await rpc('init')
  const cfg=settings??{accept:false,grab:false,side:false,public:false,heroes:[]}
  if(!valid(cfg))throw Error()
  emit(['config',cfg])
  if(check){
   emit(['status','自检 · 未连接游戏'])
   setTimeout(()=>host.postMessage([0,'checked',document.querySelectorAll('[role=switch]').length]))
   return
  }
  monitor?.close()
  monitor=new Monitor(emit,cfg)
  monitor.wake()
 }catch{emit(['fatal','无法读取设置，请检查 settings.json'])}
}
window.addEventListener('picker-pin',(e:CustomEvent)=>emit?.(['pinned',e.detail]))
if(host)(window as any).picker={
 on(fn){emit=fn;window.addEventListener('load',()=>setTimeout(start,100),{once:true})},
 send(cmd,arg){
  if(['close','pin','min'].includes(cmd))host.postMessage([0,cmd,!!arg])
  else if(cmd==='retry')start()
  else if(cmd==='config'){
   if(!valid(arg)||!monitor)return
   monitor.command(cmd,arg)
   rpc('save','PUT',arg).catch(()=>emit(['fatal','设置未保存，请检查目录权限']))
  }else monitor?.command(cmd,arg)
 }
}
window.addEventListener('pagehide',()=>monitor?.close())

