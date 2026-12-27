<script setup>
import {ref,computed,reactive,watch} from 'vue'
import {NConfigProvider,NSwitch,darkTheme} from 'naive-ui'
import {Pin,Minus,X,MousePointer2,CheckCheck,MapPin,Users,Pause,Search,ChevronUp,ChevronDown,GripVertical,Plus,Check,Radio,ShieldHalf,ArrowUpDown} from 'lucide-vue-next'
import SkinPicker from './SkinPicker.vue'
import ChampionBench from './bench/ChampionBench.vue'
import ChampionIcon from './ChampionIcon.vue'
import {heroes,images,hero} from './resources'
const cfg=reactive({accept:false,grab:false,side:false,public:false,heroes:[]})
const status=ref('正在连接客户端'),warn=ref(''),note=ref(''),pinned=ref(true),pause=ref(false),board=ref(null),query=ref(''),busy=ref(false),pending=ref(false),search=ref(null),open=ref(false)
const send=(k,v)=>window.picker?.send(k,v)
const rows=[
 ['grab',MousePointer2,'0 CD 抢英雄','按优先级自动换入'],
 ['pause',Pause,'本局暂停','仅暂停自动抢英雄'],
 ['accept',CheckCheck,'自动确认对局','匹配成功后自动接受'],
 ['side',MapPin,'地图位置提示','选人时提示蓝方或红方'],
 ['public',Users,'队友可见','在选人聊天中发送位置']
]
let timeout,dragId
function info(s){note.value=s;clearTimeout(timeout);timeout=setTimeout(()=>note.value='',4000)}
function load(ids){const missing=ids.filter(id=>!images[id]);if(missing.length)send('icons',missing)}
function save(){send('config',JSON.parse(JSON.stringify(cfg)))}
function change(k,v){
 if(k==='pause'){send('pause',v);return}
 cfg[k]=v;save()
 if(k==='grab'&&v&&!cfg.heroes.length){search.value.focus();info('请添加想抢的英雄')}
}
function pin(){pinned.value=!pinned.value;send('pin',pinned.value)}
function pick(id,complete){
 if(!board.value||pending.value)return
 pending.value=true;send('pick',{id,complete,revision:board.value.revision})
 setTimeout(()=>pending.value=false,700)
}
function toggle(id){
 if(cfg.heroes.includes(id))cfg.heroes=cfg.heroes.filter(n=>n!==id)
 else cfg.heroes.push(id)
 save();query.value='';open.value=false
}
function move(id,to){
 const old=cfg.heroes.indexOf(id)
 if(old<0||to<0||to>=cfg.heroes.length)return
 cfg.heroes.splice(old,1);cfg.heroes.splice(to,0,id);save()
}
const results=computed(()=>heroes.filter(h=>h.search.includes(query.value.trim().toLowerCase())))
const slots=computed(()=>board.value?.slots.map(([id,ok])=>({championId:id,availability:ok?'available':'locked'}))||[])
const personal=computed(()=>board.value?.action?slots.value.filter(x=>x.availability==='available'):[])
const bench=computed(()=>slots.value.filter(x=>!personal.value.includes(x)))
const connected=computed(()=>/^(已连接|英雄选择|正在同步|正在等待)/.test(status.value))
const caption=computed(()=>status.value.replace(/^已连接 · /,'').replace('英雄选择 · ',''))
function visible(){if(open.value)load(results.value.slice(0,12).map(x=>x.id))}
watch([query,open],visible)
function onScroll(e){let idx=Math.floor(e.target.scrollTop/40);load(results.value.slice(idx,idx+10).map(x=>x.id))}
window.picker?.on(([op,a,b])=>{
 if(op==='config'){Object.assign(cfg,a);load(cfg.heroes.slice(0,20));warn.value='';busy.value=false}
 if(op==='pinned')pinned.value=a
 if(op==='status'){status.value=a;if(connected.value)load(cfg.heroes.slice(0,20))}
 if(op==='note'){info(a);pending.value=false}
 if(op==='board'){board.value=a;pending.value=false}
 if(op==='paused'||op==='resume')pause.value=op==='paused'&&a
 if(op==='icon')images[a]='data:image/png;base64,'+b
 if(op==='busy'){warn.value='请先退出旧版大乱斗助手，再点重连';busy.value=true;status.value='旧版正在运行'}
 if(op==='fatal'){warn.value=a;busy.value=true;status.value='未连接'}
})
</script>
<template>
<n-config-provider :theme="darkTheme" :theme-overrides="{common:{primaryColor:'#57debc',fontFamily:'Microsoft YaHei UI, sans-serif'}}">
<header><img src="./picker.png" width="27" height="27" alt="" draggable="false"><strong>抢英雄助手</strong>
<button title="置顶" :class="{active:pinned}" @click="pin"><Pin :size="16"/></button>
<button title="最小化" @click="send('min')"><Minus :size="18"/></button>
<button class="close" title="关闭" @click="send('close')"><X :size="18"/></button></header>
<main @click="open=false">
<div v-if="warn" class="warning">{{warn}}<button v-if="busy" @click="send('retry')">重连</button></div>
<div class="card arena">
<div class="line"><h2>英雄备战席</h2><span class="state" :class="{online:connected}"><i/>{{caption}}</span></div>
<ChampionBench :current-champion-id="board?.held||null" :champions="bench" :subset="personal" :selecting="pending" @select="pick"/>
<SkinPicker v-if="board?.held" :key="board.game+'-'+board.held" :champion="board.held"/>
<div class="hint"><Radio :size="14"/>{{note||(board?(board.action?'左键锁定，右键预选':'点击可用头像换入英雄'):'进入大乱斗选人阶段后自动显示')}}</div>
</div>
<div class="line heading"><h2>自动操作</h2><span>设置自动保存</span></div>
<div class="card opts">
<div v-for="[key,icon,title,desc] in rows" :key="key" class="row" :class="{off:key==='pause'&&!board||key==='public'&&!cfg.side}">
<component :is="icon" :size="17"/><label>{{title}}</label><small>{{desc}}</small>
<n-switch :aria-label="title" :value="key==='pause'?pause:cfg[key]" :disabled="busy||key==='pause'&&!board||key==='public'&&!cfg.side" @update:value="v=>change(key,v)"/>
</div>
</div>
<div class="line heading"><h2>抢英雄优先级 <b>{{cfg.heroes.length}}</b></h2><span><ArrowUpDown :size="12"/> 越靠上越优先</span></div>
<div class="card priority">
<div class="field" @click.stop><Search :size="16"/><input ref="search" v-model="query" placeholder="搜索英雄名称、称号或别名" @focus="open=true" @click="open=true" @keydown.escape="open=false" @keydown.enter="results.length&&toggle(results[0].id)"><button title="展开英雄列表" @click="open=!open"><ChevronUp v-if="open" :size="16"/><ChevronDown v-else :size="16"/></button>
<div class="result" v-if="open" @scroll="onScroll">
<button v-for="h in results" :key="h.id" @click="toggle(h.id)"><ChampionIcon :champion-id="h.id"/>{{h.name}} <small>{{h.title}}</small><Check v-if="cfg.heroes.includes(h.id)" :size="16"/><Plus v-else :size="16"/></button>
<p v-if="!results.length">没有找到英雄</p>
</div></div>
<p v-if="!cfg.heroes.length">{{cfg.grab?'还未添加英雄，自动抢英雄暂不执行':'添加常用英雄，开启后按顺序抢英雄'}}</p>
<div class="list" @scroll="e=>load(cfg.heroes.slice(Math.floor(e.target.scrollTop/40),Math.floor(e.target.scrollTop/40)+10))">
<div class="hero" v-for="(id,n) in cfg.heroes" :key="id" draggable="true" @dragstart="dragId=id" @dragover.prevent @drop.prevent="move(dragId,n)">
<GripVertical :size="14"/><em>{{n+1}}</em><ChampionIcon :champion-id="id"/>{{hero(id)?.name||id}}
<small>{{hero(id)?.title}}</small><button title="上移" :disabled="!n" @click="move(id,n-1)"><ChevronUp :size="16"/></button><button title="下移" :disabled="n===cfg.heroes.length-1" @click="move(id,n+1)"><ChevronDown :size="16"/></button><button title="移除" @click="toggle(id)"><X :size="15"/></button>
</div></div>
</div>
</main></n-config-provider>
</template>
