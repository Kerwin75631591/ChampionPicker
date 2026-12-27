import {reactive} from 'vue'
import data from '../heroes.json'
export const heroes=data.hero.map(h=>({id:Number(h.heroId),name:h.title,title:h.name,search:[h.name,h.title,h.alias,h.keywords,h.heroId].join(' ').toLowerCase()}))
export const images=reactive({})
export const hero=id=>heroes.find(h=>h.id===id)
export const useAkariResourceProvider=()=>({champions:{name:id=>hero(id)?.name||String(id)}})
export const useTranslation=()=>({t:(key,options)=>({current:'当前英雄',bench:'备战席',subset:'个人抽卡',waiting:options?.name+' · 等待开放',locked:options?.name+' · 暂不可选'}[key.split('.').pop()])})
