import * as T from 'three'
import {EXIT} from './race.js'

const stone=['#524054','#62444a','#834f42','#975948','#76443f','#4d3c4b']
const ice=['#21465f','#225b72','#25728c','#3d8295','#35738a']
const jade=['#2a4744','#245553','#357569','#428579','#484769']
const violet=['#4a3761','#624378','#6b5382','#895d8c','#534774']
const levels=[stone,ice,jade,violet]
const oak='#804432',pine='#bb7040',dark='#291e2b',metal='#536078',steel='#aeb8bf'
const lemon='#ffe568',gold='#ffb119',ochre='#bf5c13',ink='#192336',cyan='#5cfbef'
const shapes={box:new T.BoxGeometry(),rock:new T.DodecahedronGeometry(.58),
  gem:new T.OctahedronGeometry(.64),tube:new T.CylinderGeometry(.5,.5,1,10)}
const lit=new T.MeshStandardMaterial({roughness:.89,flatShading:true})
const unlit=new T.MeshBasicMaterial()
function group(parent,x=0,y=0,z=0){
  const g=new T.Group()
  g.position.set(x,y,z)
  parent.add(g)
  return g
}
function rng(seed){
  return ()=>((seed=Math.imul(seed,1664525)+1013904223>>>0)/4294967296)
}
// Batch static geometry by primitive, even when every rock has a different colour.
function build(root,fn){
  const batches={}
  function put(shape,c,x,y,z,w,h,d,rx=0,ry=0,rz=0){
    const o=new T.Object3D()
    o.position.set(x,y,z)
    o.scale.set(w,h,d)
    o.rotation.set(rx,ry,rz)
    o.updateMatrix()
    ;(batches[shape]??=[]).push([o.matrix,new T.Color(c)])
  }
  fn(...['box','rock','gem','tube','!box','!gem'].map(name=>put.bind(null,name)))
  for(const [name,items] of Object.entries(batches)){
    const mesh=new T.InstancedMesh(shapes[name.replace('!','')],name.startsWith('!')?unlit:lit,items.length)
    items.forEach(([m,c],i)=>{mesh.setMatrixAt(i,m);mesh.setColorAt(i,c)})
    root.add(mesh)
  }
}
function glowTexture(){
  const cn=document.createElement('canvas')
  cn.width=cn.height=128
  const ctx=cn.getContext('2d')
  const grad=ctx.createRadialGradient(64,64,0,64,64,64)
  for(const [r,a] of [[0,1],[.12,.54],[.32,.19],[.6,.068],[1,0]]) grad.addColorStop(r,'rgba(255,255,255,'+a+')')
  ctx.fillStyle=grad
  ctx.fillRect(0,0,128,128)
  return new T.CanvasTexture(cn)
}
const soft=glowTexture()
function glow(parent,x,y,z,size,color,opacity=.6){
  const s=new T.Sprite(new T.SpriteMaterial({map:soft,color,opacity,transparent:true,
    blending:T.AdditiveBlending,depthWrite:false}))
  s.position.set(x,y,z)
  s.scale.setScalar(size)
  parent.add(s)
  return s
}
function light(root,color,x,y,z,power,range){
  const l=new T.PointLight(color,power,range,1.65)
  l.position.set(x,y,z)
  root.add(l)
  return l
}
function crystals(root,x,y,z,color=gold,scale=1){
  const g=group(root,x,y,z)
  g.scale.setScalar(scale)
  build(g,(b,r,gem,t,f,shine)=>{
    r('#503437',0,-.17,0,.83,.62,.48,.2,.3)
    for(const s of [-1,0,1]){
      const h=s?.57:.87
      gem(color,.205*s,0,0,.32,h,.38,.16,.3,-s*.59)
      shine(color,.21*s,.04,.055,.18,h*.75,.29,.12,.3,-s*.59)
      shine('#fff8ae',.29*s,s?.19:.33,.12,.055,.18,.07,.2,0,-s*.59)
    }
  })
  glow(g,0,0,.24,1.65,color,.67)
  return g
}
function tool(parent,x,y,z,spoon=false){
  const g=group(parent,x,y,z)
  build(g,(b,r,gem,t,f)=>{
    t(pine,0,0,0,.105,1.45,.105)
    for(let i=0;i<5;i++) t(dark,0,-.31-i*.073,0,.126,.058,.126)
    if(spoon){
      r(steel,0,.82,0,.46,.66,.114)
      r(metal,0,.84,.025,.34,.49,.092)
    }else{
      b(metal,0,.62,0,.37,.31,.23)
      b(gold,0,.62,.125,.18,.14,.026)
      for(const s of [-1,1]){
        b(steel,.32*s,.605,0,.36,.225,.21,0,0,-s*.18)
        b(metal,.55*s,.51,0,.24,.17,.19,0,0,-s*.54)
        gem(steel,.7*s,.37,0,.15,.45,.2,0,0,-s*.63)
      }
    }
  })
  return g
}
function cart(root,x,z){
  const g=group(root,x,0,z)
  build(g,(b,r,gem,t)=>{
    b(metal,0,.66,0,1.45,.75,1.22)
    for(const s of [-1,1]){
      for(const j of [-1,1]){
        t(dark,s*.67,.29,j*.4,.47,.21,.47,0,0,Math.PI/2)
        b(ink,s*.6,.71,j*.61,.12,.71,.065)
        b(steel,s*.6,.81,j*.65,.063,.065,.044)
      }
      b(steel,0,.71+s*.33,0,1.56,.095,1.33)
    }
    for(let i=0;i<12;i++) r(i%2?gold:ochre,Math.sin(i*2.7)*.5,1.05+i*.013,Math.cos(i*4)*.36,.47,.42,.45,i,1)
  })
  return g
}
function miner(root){
  const m=group(root,1.48,.06,-2.83)
  m.rotation.y=-.4
  const coat='#0f858d',trim='#5de0cb',skin='#ef9665',beard='#592d2b'
  build(m,(b,r,gem,t,f)=>{
    b(ink,0,1.12,-.4,1.05,1.23,.54)
    b(coat,0,1.13,0,1.02,1.08,.72)
    b(dark,0,.84,0,1.08,.2,.78)
    b(gold,0,.84,.41,.26,.18,.09)
    b(ochre,0,1.64,0,1.08,.19,.82)
    b(skin,0,2.1,0,1.15,.88,.86)
    b(beard,0,1.8,.22,1.17,.54,.67)
    b(beard,0,1.59,.41,.79,.27,.39)
    b('#351f26',0,1.79,.565,.48,.18,.06)
    b('#fff5d5',0,1.84,.608,.39,.089,.03)
    b('#ed8055',0,2.04,.52,.245,.21,.245)
    for(const s of [-1,1]){
      b(ink,s*.295,.49,0,.45,.72,.56,0,0,s*.09)
      b(dark,s*.345,.215,.08,.54,.36,.76)
      b(oak,s*.345,.092,.08,.58,.128,.795)
      b(pine,s*.347,1.26,.381,.13,.61,.082)
      b(lemon,s*.347,1.22,.437,.15,.14,.03)
      b(coat,s*.627,1.29,.061,.4,.58,.5,0,0,s*.3)
      b(trim,s*.715,1.13,.124,.415,.13,.507,0,0,s*.32)
      b(ochre,s*.742,1.08,.29,.382,.42,.52)
      b(oak,s*.749,1.18,.49,.454,.416,.4)
      b(pine,s*.63,1.27,.64,.19,.24,.21)
      b(beard,s*.49,2.05,.423,.172,.41,.16)
      b(skin,s*.615,2.075,-.02,.16,.27,.23)
      b('#271a26',s*.243,2.174,.443,.113,.167,.04)
      f('#fff3bf',s*.234,2.208,.47,.04,.053,.015)
      b(beard,s*.243,2.297,.458,.29,.074,.057,0,0,s*.13)
      b('#79382a',s*.175,1.976,.59,.36,.139,.114,0,0,-s*.2)
    }
    b(ochre,0,2.388,0,1.49,.113,1.245)
    b(gold,0,2.478,0,1.434,.152,1.227)
    b(gold,0,2.64,-.043,1.205,.318,1.033)
    b(lemon,0,2.805,-.038,.78,.12,.812)
    b(ink,0,2.637,.475,1.24,.148,.094)
    t(ink,0,2.628,.604,.467,.222,.467,Math.PI/2)
    t(steel,0,2.628,.719,.382,.091,.382,Math.PI/2)
    f('#fffedc',0,2.628,.772,.255,.255,.063)
  })
  glow(m,0,2.628,.846,1.95,'#ffd772',.95)
  const pick=tool(m,-.935,1.55,.64)
  pick.rotation.z=.57
  pick.scale.setScalar(1.13)
  return m
}
function tunnel(scene,menu){
  const random=rng(774)
  const end=menu?20:EXIT+1
  build(scene,(b,r,gem,t,f)=>{
    b('#342633',0,-.17,-end/2,8,.28,end+8)
    for(let i=-4;i<end;i++){
      const palette=menu?ice:levels[Math.max(0,Math.min(3,Math.floor(i/9)))]
      b('#281f30',0,4.52,-i,8,.52,1.2)
      b('#6a4035',0,.015,-i,1.83,.098,.26,0,(random()-.5)*.084)
      for(const s of [-1,1]){
        for(let j=0;j<4;j++) r(palette[Math.floor(random()*palette.length)],s*(3.74+random()*.32),.59+j*1.11,-i,1.65,1.85,1.87,random(),random(),random())
        r(palette[0],s*2.35,4.43,-i,3.8,1.5,2.02,.13,random()*.16,s*.51)
        for(let a=0;a<5;a++){
          const d=.086+random()**3*.62
          r(palette[a],s*(1.15+random()*1.97),d*.167,-i+random(),d*1.34,d,d,random(),random())
        }
        if(i%5===0){
          b(oak,s*2.79,1.88,-i,.34,3.79,.42)
          b(pine,s*2.79,1.86,-i+.219,.18,3.6,.03)
          b(oak,s*2.33,3.16,-i,.23,1.62,.35,0,0,-s*.73)
          for(const y of [.35,2.88]) b(metal,s*2.79,y,-i,.394,.19,.46)
          b(dark,s*2.41,2.72,-i,.57,.11,.14)
          b(ink,s*2.24,2.28,-i,.255,.55,.217)
          f('#ffe398',s*2.24,2.28,-i,.27,.39,.235)
          glow(scene,s*2.24,2.28,-i+.15,2.28,'#ff912a',.91)
        }
      }
      if(i%5===0) b(oak,0,3.68,-i,6.12,.35,.47)
    }
    for(const s of [-1,1]){
      b(metal,s*.598,.094,-end/2,.095,.15,end+7)
      b(steel,s*.598,.172,-end/2,.122,.025,end+7)
    }
    if(!menu){
      for(let j=0;j<16;j++) for(let k=0;k<3;k++) f((j+k)%2?'#ffffff':ink,(j-7.5)*.38,3.42-k*.314,-EXIT,.38,.314,.11)
      for(const s of [-1,1]) b(gold,s*2.86,1.56,-EXIT,.21,3.36,.22)
      f('#beeefa',0,3,-EXIT-4,15,12,1)
      f('#87c753',0,-.1,-EXIT-2,14,.2,6)
    }
  })
}
function makeView(menu){
  const scene=new T.Scene(),camera=new T.PerspectiveCamera(menu?48:65,1,.04,66)
  scene.add(camera)
  scene.background=new T.Color('#152338')
  scene.fog=new T.FogExp2(menu?'#0c2537':'#142035',menu?.087:.06)
  scene.add(new T.HemisphereLight('#ffe7d6','#aab0ff',1.18))
  tunnel(scene,menu)
  const random=rng(42)
  if(menu){
    const hero=miner(scene)
    cart(scene,-.27,-5.27)
    for(const s of [-1,1]){
      crystals(scene,s*2.34,.34,-1.69,cyan,1.35)
      crystals(scene,s*2.6,.54,-6.84,gold,1.81)
    }
    crystals(scene,.5,.26,-1.45,gold,.93)
    light(scene,'#ffb34e',-.43,3.6,-.6,15,8)
    light(scene,'#57e5ff',2.2,2.96,-4.64,24,7)
    light(scene,'#ff800b',-1,1.86,-6.3,18,6)
    const dust=group(scene)
    build(dust,(b,r,g,t,f)=>{
      for(let i=0;i<75;i++){
        const w=.009+random()*.021
        f(i%2?lemon:cyan,random()*6-3,random()*4,-random()*8-.14,w,w*1.28,w,.3,.3,i)
      }
    })
    return {scene,camera,update(time){
      dust.position.y=.137*Math.sin(time)
      hero.rotation.y=-.39+.033*Math.sin(time)
      const narrow=camera.aspect<1.38
      camera.position.set(narrow?.84:0,1.74,narrow?2.45:1.55)
      camera.lookAt(narrow?.76:0,1.49,-3)
    }}
  }
  const moving=light(scene,'#ffb867',0,2,0,10,7)
  const rim=light(scene,'#54cfff',0,3,0,8,7)
  const walls=levels.map(palette=>{
    const g=group(scene)
    build(g,(b,r)=>{
      b(palette[0],0,1.89,-.51,7.85,5,.85)
      for(let i=-4;i<=4;i++) for(let j=0;j<6;j++){
        r(palette[Math.floor(random()*palette.length)],i*.83+random()*.14,j*.779-.043,-.19-random()*.21,1.32,1.32,1.14,random(),random(),random())
      }
    })
    return g
  })
  const vein=crystals(scene,0,0,0)
  const halo=light(scene,'#ffae22',0,0,0,1.84,1.85)
  const hand=group(camera,.58,-.59,-1.02)
  const spoon=tool(hand,0,0,0,true),pick=tool(hand,0,0,0)
  build(hand,(b)=>{
    b(oak,0,-.17,0,.31,.29,.27)
    b('#1e8686',0,-.35,.2,.28,.32,.49,-.52)
  })
  const bot=group(scene)
  build(bot,(b,r,g,t,f)=>{
    b(ochre,0,0,0,.64,.48,.63)
    b(ink,0,0,.332,.55,.23,.074)
    f(cyan,0,.01,.38,.34,.09,.04)
    for(const s of [-1,1]) b(dark,s*.3,-.24,0,.18,.29,.79)
    t(steel,0,0,-.59,.24,.65,.24,Math.PI/2)
  })
  const trolley=cart(scene,0,0)
  trolley.scale.setScalar(.68)
  const debris=group(scene)
  build(debris,(b,r)=>{
    for(let i=0;i<24;i++) r(i%3?pine:gold,random()*1.4-.7,random()*1.3-.52,random()*.69,.086,.099,.085,i,i)
  })
  let last=-1,impact=-1,hitX=0
  return {scene,camera,update(time,p){
    const layer=p.layer
    const col=Math.min(1.27,1.12*camera.aspect)
    const z=-p.face-3.27
    walls.forEach((g,i)=>{g.visible=!p.open && layer===i;g.position.z=z})
    if(last!==p.dug){
      if(last>=0 && p.dug) {impact=time;hitX=col*p.aim}
      last=p.dug
    }
    const age=time-impact, kick=Math.max(0,1-age*4)
    debris.visible=age<.32 && !p.open
    debris.position.set(hitX,1.52-12*age*age,z+.65+age*2)
    debris.scale.setScalar(.34+Math.min(1,age*4))
    vein.visible=!p.open
    vein.position.set(p.target*col,1.58,z+.47)
    vein.rotation.y=.17*Math.sin(3*time)
    vein.scale.setScalar(Math.min(.96,.88*camera.aspect))
    halo.position.copy(vein.position)
    halo.position.z+=.39
    halo.intensity=p.open?0:1.75+kick*4
    moving.position.set(0,2.52,-p.pos-.48)
    rim.position.set(-1.78,2.4,-p.pos-1.6)
    bot.visible=!!p.level[2]&&!p.open
    bot.position.set(-1.44,.47+.036*Math.sin(time*20),z+1.35)
    trolley.visible=!!p.level[3]&&!p.open
    trolley.position.z=-p.face*(1-p.cart/4.5)+.6
    camera.position.set(.03*Math.sin(p.pos*3),1.58+.033*Math.sin(p.pos*4)+kick*.046,-p.pos)
    camera.rotation.x=-.028*kick
    const size=Math.min(.57,camera.aspect*.53)
    hand.position.set(Math.min(.76,camera.aspect*.44)+kick*(p.aim*.35-.3),-.57+.021*Math.sin(time*3)+kick*.29,-1.02-kick*.34)
    hand.rotation.set(-1.27*kick,.12,.28+kick*.41)
    hand.scale.setScalar(size)
    spoon.visible=!p.level[0]
    pick.visible=!spoon.visible
  }}
}
export function display(canvas){
  const renderer=new T.WebGLRenderer({canvas,antialias:true,alpha:false})
  renderer.setPixelRatio(Math.min(1.5,devicePixelRatio))
  const menu=makeView(true),views=[]
  let w,h
  return (time,players)=>{
    if(innerWidth!==w || innerHeight!==h) renderer.setSize(w=innerWidth,h=innerHeight,false)
    const width=w/(players?.length||1)
    renderer.setScissorTest(true)
    for(let i=0;i<(players?.length||1);i++){
      const v=players?(views[i]??=makeView(false)):menu
      renderer.setViewport(i*width,0,width,h)
      renderer.setScissor(i*width,0,width,h)
      v.camera.aspect=width/h
      v.camera.updateProjectionMatrix()
      v.update(time,players?.[i])
      renderer.render(v.scene,v.camera)
    }
  }
}
