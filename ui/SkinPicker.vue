<script setup>
import {ref,onBeforeUnmount} from 'vue'
import {Shirt,Check,ChevronDown} from 'lucide-vue-next'
import {readSkins,applySkin} from '../native/skins'
const props=defineProps({champion:Number})
const expanded=ref(false),busy=ref(false),list=ref([]),selected=ref(0),message=ref('选择皮肤')
let active=true
onBeforeUnmount(()=>active=false)
async function toggle(){
 expanded.value=!expanded.value
 if(!expanded.value)return
 busy.value=true;list.value=[]
 try{
  const data=await readSkins(props.champion)
  list.value=data.list;selected.value=data.selected
  message.value=list.value.find(s=>s.id===selected.value)?.label||(list.value.length?'选择皮肤':'暂无可用皮肤')
 }catch{message.value='暂不可选，点击重试';expanded.value=false}
 finally{busy.value=false}
}
async function select(item){
 busy.value=true
 try{
  await applySkin(props.champion,item.id,()=>active)
  selected.value=item.id;message.value=item.label
 }catch{message.value='切换失败，点击重试'}
 finally{expanded.value=false;busy.value=false}
}
</script>
<template>
<div class="skins">
 <button type="button" class="trigger" @click="toggle" :aria-expanded="expanded" :disabled="busy"><Shirt :size="15"/><span>{{busy?'正在同步…':message}}</span><ChevronDown :size="14"/></button>
 <div v-if="expanded&&list.length" class="choices">
  <button v-for="s in list" :key="s.id" :disabled="busy" :class="{chosen:selected===s.id}" @click="select(s)">
   <i v-if="s.color" :style="{backgroundColor:s.color}"/><span>{{s.label}}</span><Check v-if="selected===s.id" :size="14"/>
  </button>
 </div>
</div>
</template>
<style scoped>
.skins{margin-top:8px;font-size:12px}.skins button{width:100%;padding:7px 9px;justify-content:flex-start;text-align:left;border-radius:6px}
.skins span{flex:1;overflow:hidden;text-overflow:ellipsis;white-space:nowrap}
.skins .trigger,.skins .chosen{background:#56dbba12;color:#6ce1c6}.choices{max-height:126px;overflow:auto;scrollbar-width:thin}
.skins i{width:10px;height:10px;border-radius:50%;border:1px solid #fff4}
</style>
