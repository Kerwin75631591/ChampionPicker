import {connect,Client,phase,ready,cs,pool,subset,current,chat} from './lcu'
import {choose,pending} from '../akari-core.js'

export type Config={accept:boolean,grab:boolean,side:boolean,public:boolean,heroes:number[]}
const ids=(list:any[])=> (Array.isArray(list)?list:[]).map(x=>Number(x?.championId??x)).filter(x=>Number.isInteger(x)&&x>0)
const labels={1:'蓝色方 ↙ 左下侧',2:'红色方 ↗ 右上侧'}
const phases={Lobby:'房间',Matchmaking:'匹配中',ReadyCheck:'对局确认',InProgress:'游戏中',None:'待机'}
export class Monitor{
 private client?:Client
 private paused=false
 private accepted=false
 private boardKey=''
 private revision=0
 private manual?:{id:number,revision:number,complete:boolean,time:number}
 private seen=new Set<number>()
 private sent=new Set<string>()
 private tried=new Map<number,{count:number,next:number}>()
 private game=''
 private timer?:NodeJS.Timeout
 private running=false
 private dirty=false
 private stopped=false
 private last=''
 private selecting=false
 constructor(private post:(event:any[])=>void,private config:Config){}
 private status(s:string){if(this.last!==s){this.last=s;this.post(['status',s])}}
 private publish(board?:any){
  const key=JSON.stringify(board??null)
  if(key===this.boardKey)return
  this.boardKey=key
  this.post(['board',board?{...board,revision:++this.revision}:null])
 }
 private reset(){
  this.publish();this.manual=undefined;this.tried.clear()
  if(this.paused){this.paused=false;this.post(['resume'])}
 }
 command(cmd:string,arg:any){
  if(cmd==='icons'){if(Array.isArray(arg))this.icons(arg.slice(0,20));return}
  if(cmd==='config')this.config=arg
  if(cmd==='pause'&&this.selecting){this.paused=!!arg;this.post(['paused',this.paused])}
  if(cmd==='pick'&&this.selecting&&arg?.revision===this.revision)this.manual={...arg,time:Date.now()}
  this.wake()
 }
 private icons(list:number[]){
  const c=this.client
  if(!c)return
  for(const id of list){
   if(!Number.isInteger(id)||id<=0||this.seen.has(id))continue
   this.seen.add(id)
   c.call('/lol-game-data/assets/v1/champion-icons/'+id+'.png','GET',undefined,true)
    .then(b=>{if(b)this.post(['icon',id,b]);else this.seen.delete(id)}).catch(()=>this.seen.delete(id))
  }
 }
 async tick(c:Pick<Client,'call'>){
  const cfg=this.config
  const state=await c.call(phase)
  if(!state)throw Error('等待对局状态')
  this.selecting=state==='ChampSelect'
  if(state!=='ReadyCheck')this.accepted=false
  if(!this.selecting){
   this.reset()
   if(state==='ReadyCheck'&&cfg.accept&&!this.accepted&&pending(await c.call(ready))&&this.config.accept&&!this.stopped){
    await c.call(ready+'/accept','POST');this.accepted=true;this.post(['note','已确认对局'])
   }
   return this.status('已连接 · '+(phases[state]||state))
  }
  const s=await c.call(cs)
  if(!s?.benchEnabled||s.isSpectating){
   this.publish();this.manual=undefined
   return this.status('已连接 · 等待备战席')
  }
  const game=String(s.gameId||s.id||'')
  if(game!==this.game){this.reset();this.game=game}
  const me=s.myTeam?.find(m=>m.cellId===s.localPlayerCellId)
  const stage=s.timer?.phase, privatePick=s.allowSubsetChampionPicks&&stage==='BAN_PICK'
  const action=privatePick?s.actions?.flat().find(a=>a.actorCellId===s.localPlayerCellId&&a.type==='pick'&&!a.completed)?.id:null
  const aux=(path:string)=>c.call(path).catch(()=>null)
  const [flow,allowed,sub,held]=await Promise.all([aux('/lol-gameflow/v1/session'),aux(pool),
   privatePick?aux(subset):[],me?.championId||aux(current)])
  const bench=ids(s.benchChampions),personal=ids(sub)
  const shown=[...new Set([...personal,...bench])].filter(i=>i!==held)
  const active=me&&['ARAM','KIWI'].includes(flow?.map?.gameMode)
  const scope=privatePick?personal:stage==='FINALIZATION'?bench:[]
  const usable=new Set(active?ids(allowed).filter(i=>scope.includes(i)&&shown.includes(i)):[])
  this.icons([held,...shown])
  this.publish({game,held:held||0,slots:shown.map(i=>[i,usable.has(i)]),action:action!=null,actionId:action})
  if(!active){this.manual=undefined;return this.status('已连接 · 该模式仅查看')}
  const label=labels[me.team]
  this.status('英雄选择 · '+(cfg.side&&label?label:'大乱斗'))
  if(cfg!==this.config||this.stopped)return
  const req=this.manual
  this.manual=undefined
  const swap=(id:number)=>c.call(cs+'/bench/swap/'+id,'POST')
  if(req){
   if(this.revision!==req.revision||!usable.has(req.id)||Date.now()-req.time>=2000)
    return this.post(['note','换人列表已变化，请重新选择'])
   try{
    if(action!=null)await c.call(cs+'/actions/'+action,'PATCH',{championId:req.id,completed:!!req.complete,type:'pick'})
    else if(held)await swap(req.id)
    else return
    this.post(['note','已选择英雄 #'+req.id])
   }catch{this.post(['note','换人失败，请刷新后重试'])}
  }else if(cfg.grab&&!this.paused&&action==null&&held&&usable.size){
   const [,id]=choose({...s,myTeam:[{...me,championId:held}],benchChampions:bench.map(championId=>({championId}))},cfg.heroes,[...usable],personal)
   const attempt=this.tried.get(id)??{count:0,next:0}
   if(id&&attempt.count<5&&Date.now()>=attempt.next){
    this.tried.set(id,{count:attempt.count+1,next:Date.now()+800})
    try{await swap(id);this.tried.set(id,{count:5,next:0});this.post(['note','已换入英雄 #'+id])}
    catch{this.post(['note','换人未成功'])}
   }else if(!id)this.tried.clear()
  }else this.tried.clear()
  if(!cfg.side||!label||this.sent.has(game))return
  const rooms=(await aux(chat))?.filter(r=>r.type==='championSelect')
  const room=rooms?.[0]?.id
  if(!room||rooms.length!==1||this.sent.has(room)||this.config!==cfg||this.stopped)return
  this.sent.add(room);if(game)this.sent.add(game)
  try{
   await c.call(chat+'/'+encodeURIComponent(room)+'/messages','POST',{body:'本局我方位于'+label,
    type:cfg.public?'chat':'celebration',isHistorical:false,fromPid:'',fromSummonerId:0,id:room,timestamp:''})
   this.post(['note','已提示阵营 · '+(cfg.public?'队友可见':'仅自己')])
  }catch{this.post(['note','已跳过阵营消息 · 聊天不可用'])}
 }
 wake=()=>{
  if(this.stopped)return
  if(this.running){this.dirty=true;return}
  clearTimeout(this.timer)
  this.timer=setTimeout(()=>this.run(),0)
 }
 private async run(){
  this.running=true;this.dirty=false
  try{
   if(!this.client){
    const c=await connect()
    if(this.stopped){c?.close();return}
    if(!c)return this.status('等待英雄联盟客户端启动')
    this.client=c;c.listen(this.wake)
   }
   await this.tick(this.client)
  }catch(error){
   this.client?.close();this.client=undefined;this.manual=undefined;this.publish()
   const reason=error instanceof Error?error.message:''
   this.status(reason==='multiple'?'检测到多个客户端，请只保留一个':
    reason==='unavailable'?'已找到客户端 · 无法读取启动参数':'连接中断 · 正在重试')
  }finally{
   this.running=false
   if(!this.stopped)this.timer=setTimeout(()=>this.run(),!this.client?2500:this.dirty?0:this.selecting?250:1000)
  }
 }
 close(){this.stopped=true;clearTimeout(this.timer);this.client?.close()}
}

