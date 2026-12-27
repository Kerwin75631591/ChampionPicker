import {rpc} from './lcu'
const base='/lol-champ-select/v1/'
export const selector=base+'skin-selector-info', carousel=base+'skin-carousel-skins'
export const selection=base+'session/my-selection'
type Item={id:number,championId?:number,unlocked:boolean,disabled?:boolean,name:string,shortName?:string,colors?:string[],childSkins?:Item[]}
export function options(items:Item[],champion:number){
 const list:{id:number,label:string,color:string}[]=[]
 for(const skin of items){
  if(!skin.unlocked||skin.championId!==champion)continue
  if(!skin.disabled)list.push({id:skin.id,label:skin.name||'默认皮肤',color:''})
  for(const child of skin.childSkins??[]){
   if(!child.unlocked||child.disabled)continue
   const name=child.shortName||child.name||'炫彩'
   list.push({id:child.id,label:name.startsWith(skin.name)?name:skin.name+' · '+name,color:child.colors?.[0]||''})
  }
 }
 return list.filter(i=>Number.isSafeInteger(i.id)&&i.id>0)
}
export async function readSkins(id:number,call=rpc){
 const [rows,info]=await Promise.all([call(carousel),call(selector)])
 if(!Array.isArray(rows)||info?.selectedChampionId!==id||info.skinSelectionDisabled)throw Error('当前无法选择皮肤')
 return {list:options(rows,id),selected:info.selectedSkinId}
}
export async function applySkin(champion:number,id:number,stillCurrent:()=>boolean,call=rpc){
 const fresh=await readSkins(champion,call)
 if(!stillCurrent()||!fresh.list.some(s=>s.id===id))throw Error('皮肤列表已变化')
 if(fresh.selected!==id)await call(selection,'PATCH',{selectedSkinId:id})
}
