export const phase='/lol-gameflow/v1/gameflow-phase', ready='/lol-matchmaking/v1/ready-check',
 cs='/lol-champ-select/v1/session',pool='/lol-champ-select/v1/pickable-champion-ids',
 subset='/lol-lobby-team-builder/champ-select/v1/subset-champion-list',
 current='/lol-champ-select/v1/current-champion',chat='/lol-chat/v1/conversations'
export const host=(globalThis as any).chrome?.webview
let seq=0, wake:(()=>void)|undefined
const calls=new Map<number,(value:any,error:string)=>void>()
host?.addEventListener('message',({data})=>{
 const [key,value,error]=data
 if(key==='pinned')window.dispatchEvent(new CustomEvent('picker-pin',{detail:value}))
 else if(key==='wake')wake?.()
 else calls.get(key)?.(value,error)
})
export function rpc(path:string,method='GET',body?:any):Promise<any>{
 const key=++seq
 return new Promise((resolve,reject)=>{
  const timer=setTimeout(()=>{calls.delete(key);reject(Error('timeout'))},6500)
  calls.set(key,(value,error)=>{
   clearTimeout(timer);calls.delete(key)
   if(error)reject(Error(error));else resolve(value)
  })
  host.postMessage([key,path,method,body??null])
 })
}
export async function connect(){
 const result=await rpc('connect')
 if(typeof result==='string')throw Error(result)
 return result===true?new Client():null
}
export class Client{
 call(path:string,method='GET',body?:any,raw=false){return rpc(path,method,body)}
 listen(fn:()=>void){wake=fn}
 close(){wake=undefined}
}
