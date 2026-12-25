import {Lane,GOAL,upgrades,winner,step} from './race.js'
import {display} from './mine.js'
import {invite,valid,link} from './link.js'

const $=id=>document.getElementById(id)
const show=(id,visible)=>$(id).hidden=!visible
const time=s=>Math.floor(s/60)+':'+String(Math.floor(s%60)).padStart(2,'0')+'.'+Math.floor(s*10)%10
const label=['Východ','Západ']
const gallery=['Pískovec','Ledová žíla','Malachit','Ametyst']
const controls=[
  ['KeyW','KeyA','KeyD','KeyS','KeyQ','Digit1','Digit2','Digit3','Digit4'],
  ['ArrowUp','ArrowLeft','ArrowRight','ArrowDown','ShiftRight','Digit7','Digit8','Digit9','Digit0']
]
const keys=new Set()
let render,mode='',lanes=[],hud=[],elapsed=0,round=0,scores=[0,0],over=false,paused=false
let host=false,closeLink,remote,lastSeen=0,token=0,connected=false,vote=false
let event='',eventId=0
let audio,silent=false,best=0
try{best=Number(localStorage.getItem('sprint-best-v1'))||0}catch{}
function unlock(){
  if(!silent && !audio && window.AudioContext) audio=new AudioContext()
  if(audio?.state==='suspended') audio.resume()
}
function sound(kind){
  if(!audio || silent) return
  const [freq,end,len,type]=({
    dig:[158,53,.12,'triangle'], gold:[1260,730,.1,'sine'],sale:[630,1180,.18,'sine'],
    buy:[340,820,.2,'triangle'],blast:[142,22,.44,'sawtooth'],open:[336,810,.4,'sine'],
    bell:[880,880,.13,'sine'],win:[460,1440,.48,'triangle']
  })[kind]
  const osc=audio.createOscillator(),gain=audio.createGain(),now=audio.currentTime
  osc.type=type
  osc.frequency.setValueAtTime(freq,now)
  osc.frequency.exponentialRampToValueAtTime(end,now+len)
  gain.gain.setValueAtTime(type==='sawtooth'?.042:.112,now)
  gain.gain.exponentialRampToValueAtTime(.0001,now+len)
  osc.connect(gain).connect(audio.destination)
  osc.start(now)
  osc.stop(now+len)
}
$('sound').onclick=()=>{
  silent=!silent
  $('sound').textContent=silent?'Zvuk vyp.':'Zvuk zap.'
  if(!silent){unlock();sound('bell')}
}
function modal(content){
  keys.clear()
  $('card').innerHTML=content
  show('shade',true)
  if($('back')) $('back').onclick=home
}
const back='<button class="plain" id="back">Zpět do menu</button>'
function home(){
  token++
  closeLink?.()
  closeLink=remote=null
  mode=''
  round=0
  connected=over=paused=vote=false
  scores=[0,0]
  keys.clear()
  lanes=[]
  show('home',true)
  show('shade',false)
  for(const id of ['play','pause','clock']) show(id,false)
  $('call').textContent=''
  $('best').textContent=best?'Osobní rekord  '+time(best):''
}
const rules='<p>Drž <b>W</b> pro běh i kopání. Na zlato zamiř držením <b>A</b> nebo <b>D</b>. Pusť obě pro střed. Zlato má trojnásobnou sílu i cenu.</p>'+
  '<p>Plný batoh se sám vrací k výkupu. <b>S</b> ho pošle dřív. Nakupuj za běhu pomocí <b>1–4</b>. Začni silou. Vrták kope sám, vozík prodává bez návratu.</p>'+
  '<p>Po pěti zásazích zlata odpal u stěny nálož klávesou <b>Q</b>. Pět zásahů v řadě přidá i peníze. Po průrazu drž <b>W</b> až za šachovnici!</p>'
$('guide').onclick=()=>modal('<h2>Jak hrát</h2>'+rules+'<p>Ve dvou na jednom PC ovládá druhý hráč běh a míření šipkami, odstřel pravým Shiftem a nákupy čísly 7–0.</p>'+back)
$('solo').onclick=()=>{mode='solo';start(1)}
$('split').onclick=()=>{
  modal('<h2>Dva na jednom PC</h2><p><b>Východ</b> &nbsp; W kope · A / D míří · S prodá<br>Q odstřel · 1–4 obchod</p>'+
    '<p><b>Západ</b> &nbsp; ↑ kope · ← / → míří · ↓ prodá<br>Pravý Shift odstřel · 7–0 obchod</p>'+
    '<p>Bez míření trefíš střed. Sleduj zlato ×3. Plný batoh se prodá automaticky. První za šachovnicí vyhrává.</p><button id="go" class="primary">Na start</button>'+back)
  $('go').onclick=()=>{mode='split';start(1)}
}
$('host').onclick=()=>room(true,invite('A'))
$('guest').onclick=()=>{
  modal('<h2>Připojit se</h2><p>Vlož celý kód od kamaráda. Po spojení začne odpočet.</p><input id="code" placeholder="Kód závodu" spellcheck="false" autocomplete="off">'+
    '<div id="status"></div><button id="join" class="primary">Připojit</button>'+back)
  $('code').focus()
  $('code').onkeydown=e=>{if(e.key==='Enter') $('join').click()}
  $('join').onclick=()=>{
    const code=$('code').value.trim()
    if(valid(code)) room(false,code)
    else $('status').textContent='Zkontroluj kód, má 24 znaků včetně pomlčky.'
  }
}
function snapshot(){
  return {r:round,t:elapsed,d:lanes[0]?.dug||0,f:lanes[0]?.done||0,
    pause:paused||document.hidden,v:vote,event,eventId}
}
async function room(owner,code){
  unlock()
  closeLink?.()
  const generation=++token
  connected=false
  host=owner
  remote=null
  modal('<h2>'+(host?'Pozvi kamaráda':'Hledám soupeře')+'</h2>'+
    (host?'<p>Pošli mu tento kód soukromě. Zvolí <b>Připojit se</b>. Po spojení začne odpočet.</p><input id="code" readonly><button id="copy" class="primary">Kopírovat kód</button>':'')+
    '<p id="status">Připojuji se…</p><p>Drž W pro kopání. A / D míří na zlato, bez nich kopeš uprostřed. 1–4 nakupují, Q odpálí nálož.</p>'+
    '<small>Šifrovaná hra přes veřejný server '+(code[0]==='A'?'EMQX':'HiveMQ')+'.</small>'+
    (host?'<button id="switch">Jiný server a nový kód</button>':'')+back)
  if(host){
    $('code').value=code
    $('copy').onclick=async()=>{
      $('code').select()
      try{await navigator.clipboard.writeText(code); if($('copy')) $('copy').textContent='Zkopírováno!'}
      catch{if($('copy')) $('copy').textContent='Stiskni Ctrl + C'}
    }
    $('switch').onclick=()=>room(true,invite(code[0]==='A'?'B':'A'))
  }
  function status(up){
    if(token!==generation) return
    connected=up
    if(!round && $('status')) $('status').textContent=up?'Připojeno · čekám na druhého hráče…':'Obnovuji připojení… Pokud to trvá, zkuste jiný server.'
  }
  function receive(msg){
    if(token!==generation) return
    lastSeen=performance.now()
    if(round && msg.r===round && msg.eventId!==remote?.eventId && msg.event){
      const notice={blast:'Soupeř odpálil nálož!',open:'Soupeř běží do cíle!',combo:'Soupeř má sérii ×5!'}[msg.event]
      if(notice){set(hud[0].news,notice);hud[0].newsUntil=elapsed+1.9}
    }
    remote=msg
    if(!round){
      if(host || msg.r===1){mode='online';start(1)}
    } else if(!host && msg.r===round+1 && vote) start(msg.r)
    else if(host && over && vote && msg.r===round && msg.v) start(round+1)
    if(over && msg.v && $('again') && !vote) $('again').textContent='Přijmout odvetu'
  }
  try{
    const stop=await link(code,host,snapshot,receive,status)
    if(token===generation) closeLink=stop
    else stop()
  }catch{if(generation===token && $('status')) $('status').textContent='Spojení selhalo. Zkus Chrome nebo Edge a jiný server.'}
}

function buildHUD(i){
  const lane=document.createElement('div')
  lane.className='lane'
  const id=mode==='online'&&!host?1:i
  const bar=(who,cls)=>'<div class="'+cls+'"><div class="side">'+who+'<span></span></div><div class="bar"><div></div></div></div>'
  lane.innerHTML='<div class="top">'+bar((mode==='online'?'Ty · ':'')+label[id],'local')+
    (mode==='online'?bar('Soupeř · '+label[1-id],'rival'):'')+'<span class="news"></span></div>'+
    '<div class="notice"></div><div class="reticle"></div><div class="panel">'+
    '<div class="keys"></div><div class="hint"></div><div class="stats"><span class="money"></span><span class="tool"></span><span class="bag"></span><span class="blast"></span></div>'+
    '<div class="shop">'+upgrades.map(({name,hint},j)=>'<button title="'+hint+'"><kbd>'+((i?7:1)+j)%10+'</kbd>'+name+'<span class="price"></span></button>').join('')+'</div></div>'
  $('play').append(lane)
  const h={lane,until:0}
  for(const c of ['notice','keys','hint','money','tool','bag','blast','reticle','news']) h[c]=lane.querySelector('.'+c)
  h.prices=[...lane.querySelectorAll('.price')]
  h.prices.forEach((v,j)=>v.parentNode.onclick=()=>{if(running()) lanes[i].buy(j)})
  h.blast.onclick=()=>{if(running()) lanes[i].blast()}
  h.bars=[...lane.querySelectorAll('.bar')].map(el=>[el.firstChild,el.previousSibling.firstElementChild])
  return h
}
function start(number){
  unlock()
  round=number
  event=''
  eventId=acc=0
  paused=vote=over=false
  elapsed=-3
  keys.clear()
  show('shade',false)
  show('home',false)
  for(const id of ['play','pause','clock']) show(id,true)
  $('play').replaceChildren()
  $('play').className=mode==='split'?'dual':''
  hud=mode==='split'?[buildHUD(0),buildHUD(1)]:[buildHUD(0)]
  lanes=hud.map((h,i)=>new Lane(round*4711,(kind,text)=>{
    sound(kind)
    if(kind==='blast'||kind==='open'||(kind==='gold'&&lanes[i].streak%5===0)){
      event=kind==='gold'?'combo':kind
      eventId++
    }
    h.notice.textContent=text
    h.until=elapsed+(kind==='dig'||kind==='gold'?.39:.89)
  }))
}
function blocked(){
  if(mode!=='online') return ''
  if(!connected || performance.now()-lastSeen>3500) return 'Čekám na spojení…'
  if(remote?.r!==round) return 'Čekám na soupeře…'
  if(remote.pause) return 'Soupeř má pauzu'
  return ''
}
function running(){return round && !over && !paused && elapsed>=0 && !blocked()}
function toggle(){
  if(!round){if(!$('shade').hidden) home();return}
  if(over) return
  paused=!paused
  if(paused){
    modal('<h2>Pauza</h2>'+rules+'<button class="primary" id="resume">Pokračovat</button>'+back)
    $('resume').onclick=toggle
  }else show('shade',false)
}
$('pause').onclick=toggle
function finish(a,b){
  const win=winner(a,b)
  over=true
  keys.clear()
  $('call').textContent=''
  const solo=mode==='solo'
  if(win<2) scores[win]++
  sound('win')
  const own=mode==='online'&&!host?b:a
  if(own && (!best || own<best)){
    best=own
    try{localStorage.setItem('sprint-best-v1',String(best))}catch{}
  }
  const title=solo?'Jsi venku!':win===2?'Remíza!':mode==='online'?((win===0)===host?'Vyhráváš!':'Vyhrál soupeř!'):'Vítězí '+label[win]+'!'
  modal('<h2>'+title+'</h2><p>Čas vítěze <b>'+time(win===1?b:a)+'</b> · Kolo '+round+'</p>'+
    (solo?'<p>Osobní rekord <b>'+time(best)+'</b></p>':'<p>Východ &nbsp; <b>'+scores[0]+' – '+scores[1]+'</b> &nbsp; Západ</p>')+
    '<p>'+lanes[0].gold+'× zlato · '+lanes[0].tool+' · '+Math.floor(100*lanes[0].dug/GOAL)+' % hory</p>'+
    '<button id="again" class="primary">'+(solo?'Znovu':'Odveta')+'</button>'+back)
  $('again').onclick=()=>{
    if(mode!=='online') start(round+1)
    else {vote=true;$('again').textContent='Čekám na soupeře…'}
  }
}
function tick(){
  const before=elapsed
  elapsed+=step
  if(before<0 && Math.ceil(-before)!==Math.ceil(-elapsed)) sound('bell')
  if(elapsed<0) return
  lanes.forEach((p,i)=>{
    const [forward,left,right]=controls[i]
    p.aim=Number(keys.has(right))-Number(keys.has(left))
    p.tick(step,keys.has(forward)||(!i&&keys.has('Space')),elapsed)
  })
  const a=lanes[0].done
  if(mode==='online'){
    const b=remote.f
    // Wait until both simulations have passed the earliest crossing before deciding.
    if((a && remote.t>=a) || (b && elapsed>=b)){
      if(host) finish(a,b)
      else finish(b,a)
    }
  } else if(a || lanes[1]?.done) finish(a,lanes[1]?.done||0)
}
function set(el,text){
  if(el.textContent!==text) el.textContent=text
}
function update(p,i){
  const h=hud[i], walk=i?'↑':'W', aim=i?'← / →':'A / D',blast=i?'P. Shift':'Q'
  h.bars.forEach(([fill,value],j)=>{
    const d=j?remote.d:p.dug
    fill.style.width=(100*d/GOAL)+'%'
    const pct=Math.floor(d*1000/GOAL)/10
    set(value,(j?'':(p.open?'Cíl':gallery[p.layer])+' · ')+String(pct).replace('.',',')+' %')
  })
  if(elapsed>h.newsUntil) set(h.news,'')
  if(elapsed>h.until) set(h.notice,'')
  set(h.money,p.cash+' Kč')
  set(h.tool,p.tool+' ×'+p.power)
  set(h.bag,'Batoh '+p.bag+'/'+p.capacity)
  set(h.blast,blast+' · '+(p.charge===5?'Odstřel!':p.charge+'/5'))
  h.blast.classList.toggle('ready',p.charge===5)
  set(h.keys,p.done?'V cíli!':p.open?'Drž '+walk+' · proběhni cílem!':p.returning?'Zpět k výkupu · '+p.goods+' Kč':!p.reach?'Drž '+walk+' · ke stěně':'Drž '+walk+' · kopej')
  const shop='Nakupuj za běhu · '+(i?'7–0':'1–4')
  const guide=aim+' míří na zlato · pusť pro střed'
  set(h.hint,p.open?'Cesta ven je volná':p.returning || (!p.reach && p.cash>=4)?shop:
    p.charge===5?'U stěny stiskni '+blast+' · odstřel ×8':p.streak>1?'Zlatá série ×'+p.streak+' · '+guide:guide)
  h.reticle.hidden=!p.reach||p.open||p.returning
  const aspect=h.lane.clientWidth/innerHeight
  const offset=p.aim*Math.min(1.27,aspect*1.12)/(2*2.8*Math.tan(65*Math.PI/360)*aspect)
  h.reticle.style.left=(50+100*offset)+'%'
  h.reticle.classList.toggle('lock',p.target===p.aim)
  h.prices.forEach((el,j)=>{
    const price=p.price(j)
    set(el,price?price+' Kč':'MAX')
    el.parentElement.classList.toggle('can',p.cash>=price)
  })
}
window.addEventListener('keydown',e=>{
  if(e.code==='Escape' && !e.repeat){toggle();return}
  if(e.target.tagName==='INPUT') return
  if(e.code==='KeyM' && !e.repeat) $('sound').click()
  if(!round || paused || over) return
  e.preventDefault()
  keys.add(e.code)
  if(!running()||e.repeat) return
  lanes.forEach((p,i)=>{
    const index=controls[i].indexOf(e.code)
    if(index===3 && p.bag && !p.open) p.returning=true
    if(index===4) p.blast()
    if(index>=5) p.buy(index-5)
  })
})
window.addEventListener('keyup',e=>keys.delete(e.code))
window.addEventListener('blur',()=>keys.clear())
document.addEventListener('visibilitychange',()=>{
  keys.clear()
  if(document.hidden && round && !paused && !over) toggle()
})
let previous=performance.now(),acc=0
function frame(now){
  const dt=Math.min(.35,(now-previous)/1000)
  previous=now
  if(round && !over && !paused){
    const reason=blocked()
    if(!reason){
      acc+=dt
      while(acc>=step && !over){tick();acc-=step}
    }
    set($('clock'),time(Math.max(0,elapsed)))
    set($('call'),over?'':reason || (elapsed<0?String(Math.ceil(-elapsed)):elapsed<.53?'Start!':''))
    lanes.forEach(update)
  }
  render(now/1000,round?lanes:null)
  requestAnimationFrame(frame)
}
home()
try{
  render=display($('mine'))
  requestAnimationFrame(frame)
}catch(e){
  console.error(e)
  modal('<h2>Chybí WebGL 2</h2><p>Spusť hru v aktuálním Chromu nebo Edge se zapnutou hardwarovou akcelerací.</p>')
}
