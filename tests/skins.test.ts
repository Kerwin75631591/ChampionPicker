import test from 'node:test'
import assert from 'node:assert/strict'
import {options,applySkin,selector,selection} from '../native/skins'
const rows=[{championId:7,id:7000,name:'原画',unlocked:true,childSkins:[
 {id:7001,name:'蓝',unlocked:true},{id:7002,name:'红',unlocked:false}]},
 {championId:7,id:7003,name:'禁用',unlocked:true,disabled:true}]
test('only unlocked matching skins and chromas',()=>{
 assert.deepEqual(options(rows,7).map(x=>x.id),[7000,7001])
 assert.deepEqual(options(rows,8),[])
})
test('revalidate champion, skin and selection before patch',async()=>{
 const writes:any[]=[]
 const info={selectedChampionId:7,skinSelectionDisabled:false,selectedSkinId:7000}
 const call=async(path:string,method?:string,data?:unknown)=>{
  if(method)writes.push([path,method,data])
  return path===selector?info:rows
 }
 await applySkin(7,7001,()=>true,call)
 await assert.rejects(applySkin(7,7002,()=>true,call))
 await assert.rejects(applySkin(7,7001,()=>false,call))
 info.skinSelectionDisabled=true
 await assert.rejects(applySkin(7,7001,()=>true,call))
 assert.deepEqual(writes,[[selection,'PATCH',{selectedSkinId:7001}]])
})
