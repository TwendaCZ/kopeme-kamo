import {connect} from 'mqtt'

const endpoints={A:'wss://broker.emqx.io:8084/mqtt', B:'wss://broker.hivemq.com:8884/mqtt'}
const encode = data=> btoa(String.fromCharCode(...new Uint8Array(data)))
  .replaceAll('+','-').replaceAll('/','_').replaceAll('=','')
const random=n=>crypto.getRandomValues(new Uint8Array(n))
const utf=new TextEncoder()
export const invite=server=>server+'-'+encode(random(16))
export const valid=code=>/^[AB]-[A-Za-z0-9_-]{22}$/.test(code)

// Only ephemeral encrypted race snapshots ever leave the browser. The room
// token is shared out-of-band and never included in the MQTT topic or payload.
export async function link(code,host,snapshot,onPacket,status){
  const keyBytes=Uint8Array.from(atob(code.slice(2).replaceAll('-','+').replaceAll('_','/')),c=>c.charCodeAt(0))
  const key=await crypto.subtle.importKey('raw',keyBytes,'AES-GCM',false,['encrypt','decrypt'])
  const room='kopeme/sprint1/'+encode(await crypto.subtle.digest('SHA-256',keyBytes))+'/'
  const id=encode(random(12))
  const client=connect(endpoints[code[0]],{reconnectPeriod:2400,connectTimeout:7000,
    clean:true,resubscribe:false,queueQoSZero:false,keepalive:18})
  let seq=0, last=0, peer='', active=false, closed=false
  async function send(){
    if(!active || closed || !client.connected) return
    const iv=random(12)
    const data=utf.encode(JSON.stringify({...snapshot(),id,to:peer,seq:++seq,host}))
    const cipher=await crypto.subtle.encrypt({name:'AES-GCM',iv},key,data)
    if(!closed && client.connected) client.publish(room+Number(host),new Uint8Array([...iv,...new Uint8Array(cipher)]))
  }
  client.on('connect',()=>{
    client.subscribe(room+Number(!host),(err,granted)=>{
      if(closed || err || !granted || granted[0]?.qos===128) return
      active=true
      status(true)
      send()
    })
  })
  client.on('error',()=>{if(!closed) status(false)})
  client.on('close',()=>{active=false; if(!closed) status(false)})
  client.on('message',async (_,bytes,packet)=>{
    if(closed || packet.retain || bytes.length>768 || bytes.length<28) return
    try {
      const data=await crypto.subtle.decrypt({name:'AES-GCM',iv:bytes.slice(0,12)},key,bytes.slice(12))
      const msg=JSON.parse(new TextDecoder().decode(data))
      if(closed || msg.host===host || (msg.to && msg.to!==id) || (peer && peer!==msg.id) || msg.seq<=last) return
      // Challenge the other browser before accepting any race state.
      if(!msg.to && !host) return
      peer=msg.id
      last=msg.seq
      if(msg.to===id) onPacket(msg)
    } catch { /* Discard malformed traffic on the public test broker. */ }
  })
  const timer=setInterval(send,250)
  return ()=>{ closed=true; clearInterval(timer); client.end(true) }
}
