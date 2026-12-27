import {test} from 'node:test'
import assert from 'node:assert/strict'
import {Monitor} from '../native/monitor'
import {phase,ready,cs,pool,subset,chat} from '../native/lcu'

function setup(){
 const data:any={
  [phase]:'ChampSelect',[ready]:{state:'InProgress',playerResponse:'None'},
  [cs]:{gameId:42,localPlayerCellId:1,myTeam:[{cellId:1,team:2,championId:1}],
   timer:{phase:'FINALIZATION'},benchEnabled:true,benchChampions:[{championId:3},{championId:2}]},
  [pool]:[2,3], [subset]:[2], [chat]:[{type:'championSelect',id:'a/b'}],
  '/lol-gameflow/v1/session':{map:{gameMode:'KIWI'}}}
 const cfg={accept:true,grab:true,side:false,public:false,heroes:[2,3,1]}
 const writes:any[]=[],events:any[]=[]
 const m=new Monitor(e=>events.push(e),cfg)
 const tick=()=>m.tick({async call(path,method='GET',body){
  if(method!=='GET')writes.push([path,method,body])
  return data[path]
 }})
 return {m,data,cfg,writes,events,tick}
}
test('only accept unanswered checks once',async()=>{
 const {data,tick,writes}=setup()
 data[phase]='ReadyCheck';data[ready].playerResponse='Declined';await tick()
 assert.equal(writes.length,0)
 data[ready].playerResponse='None';await tick();await tick()
 assert.deepEqual(writes,[[ready+'/accept','POST',undefined]])
})
test('prioritize allowed heroes and suppress duplicate swaps',async()=>{
 const {tick,writes}=setup();await tick();await tick()
 assert.deepEqual(writes,[[cs+'/bench/swap/2','POST',undefined]])
})
test('keep current favorite and ignore unsupported games',async()=>{
 const {cfg,data,tick,writes}=setup()
 cfg.heroes=[1,2];await tick();cfg.heroes=[2]
 data['/lol-gameflow/v1/session'].map.gameMode='CLASSIC';await tick()
 data['/lol-gameflow/v1/session'].map.gameMode='ARAM';data[pool]=[];await tick()
 assert.equal(writes.length,0)
})
test('pause resets on leaving selection',async()=>{
 const {m,cfg,data,tick,writes}=setup()
 cfg.grab=false;await tick();m.command('pause',true);cfg.grab=true;await tick()
 assert.equal(writes.length,0);data[phase]='Lobby';await tick();data[phase]='ChampSelect';await tick()
 assert.equal(writes.length,1);m.close()
})
test('private pick requires matching board revision',async()=>{
 const {m,data,tick,writes,events}=setup()
 Object.assign(data[cs],{timer:{phase:'BAN_PICK'},allowSubsetChampionPicks:true,
 actions:[[{actorCellId:1,type:'pick',id:7,completed:false}]]})
 await tick()
 m.command('pick',{id:2,revision:events.find(x=>x[0]==='board'&&x[1])[1].revision,complete:true})
 data[cs].actions[0][0].id=8;await tick();assert.equal(writes.length,0)
 m.command('pick',{id:2,revision:events.filter(x=>x[0]==='board').at(-1)[1].revision,complete:false})
 await tick();m.close()
 assert.deepEqual(writes,[[cs+'/actions/8','PATCH',{championId:2,completed:false,type:'pick'}]])
})
for(const visible of [true,false])test('side message once, public='+visible,async()=>{
 const {cfg,tick,writes}=setup()
 cfg.side=true;cfg.public=visible;cfg.grab=false
 await tick();await tick()
 assert.equal(writes.length,1);assert.equal(writes[0][0],chat+'/a%2Fb/messages')
 assert.equal(writes[0][2].type,visible?'chat':'celebration')
 assert.match(writes[0][2].body,/红色方/)
})

test('disabled automation never writes',async()=>{
 const {data,tick,cfg,writes}=setup()
 cfg.accept=false;cfg.grab=false;cfg.side=false;cfg.public=true
 for(const state of ['ReadyCheck','ChampSelect','InProgress']){
  data[phase]=state;await tick()
 }
 assert.deepEqual(writes,[])
})
test('spectator mode never swaps or posts',async()=>{
 const {data,tick,cfg,writes}=setup()
 cfg.side=true;data[cs].isSpectating=true;await tick()
 assert.deepEqual(writes,[])
})
test('manual bench swap honors pause',async()=>{
 const {cfg,tick,m,events,writes}=setup()
 cfg.grab=false;await tick();m.command('pause',true)
 m.command('pick',{id:3,revision:events.find(e=>e[0]==='board'&&e[1])[1].revision})
 await tick();m.close()
 assert.deepEqual(writes,[[cs+'/bench/swap/3','POST',undefined]])
})
