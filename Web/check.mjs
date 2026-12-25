import {chromium} from 'playwright'
import {pathToFileURL} from 'node:url'
import {resolve} from 'node:path'
import {mkdirSync} from 'node:fs'
import assert from 'node:assert/strict'
const browser=await chromium.launch({channel:'chrome',headless:true,args:['--enable-unsafe-swiftshader','--disable-background-timer-throttling','--disable-renderer-backgrounding']})
const folder='qa/'+(process.env.SHOTS||'check')
mkdirSync(folder,{recursive:true})
const errors=[]
async function open(){
  const p=await browser.newPage({viewport:{width:1280,height:720}})
  p.on('pageerror',e=>{errors.push(e);console.error(e)})
  p.on('console',m=>{if(['warning','error'].includes(m.type())) console.log(m.text().slice(0,240))})
  await p.goto(pathToFileURL(resolve(process.env.FILE||'dist/Kopeme-Kamo.html')).href)
  await p.evaluate(()=>document.fonts.ready)
  await p.waitForTimeout(650)
  return p
}
const shot=(p,name)=>p.screenshot({path:folder+'/'+name+'.png',timeout:15000})
const online=process.argv.includes('--online')
try{
  const a=await open()
  if(!online){
    await shot(a,'menu')
    await a.click('#solo')
    await a.keyboard.down('w')
    await a.waitForFunction(()=>document.querySelector('.bag')?.textContent==='Batoh 1/4')
    await shot(a,'wall')
    await a.waitForFunction(()=>document.querySelector('.money').textContent!=='0 Kč')
    await a.keyboard.press('1')
    await a.waitForFunction(()=>document.querySelector('.tool').textContent.includes('Krumpáč'))
    await shot(a,'mine')
    await a.keyboard.press('Escape')
    await a.click('#back')
    await a.click('#split')
    await a.click('#go')
    await a.keyboard.down('w')
    await a.keyboard.down('ArrowUp')
    await a.waitForFunction(()=>[...document.querySelectorAll('.bag')].every(e=>e.textContent==='Batoh 1/4'))
    await shot(a,'split')
  }else{
    const b=await open()
    await a.click('#host')
    if(process.argv.includes('--backup')) await a.click('#switch')
    const code=await a.inputValue('#code')
    await b.click('#guest')
    await b.fill('#code',code)
    await b.click('#join')
    await Promise.all([a,b].map(p=>p.waitForSelector('#play',{timeout:20000}).catch(async e=>{console.log(await p.innerText('#card'));throw e})))
    console.log('Both players connected')
    await a.keyboard.down('w')
    await b.keyboard.down('w')
    await a.waitForFunction(()=>document.querySelector('.money')?.textContent!=='0 Kč')
    await shot(b,'online')
    console.log(await b.innerText('#play'))
    await a.keyboard.press('Escape')
    await b.waitForFunction(()=>document.querySelector('#call')?.textContent.includes('pauzu'))
    await a.click('#resume')
    await b.waitForFunction(()=>!document.querySelector('#call').textContent)
    console.log('Pause/resume passed')
    if(process.argv.includes('--full')){
      await a.keyboard.down('w')
      await b.keyboard.down('w')
      const deadline=Date.now()+175000
      let mid=false
      while(Date.now()<deadline && !(await a.isVisible('#again'))){
        const progress=await a.locator('.local .bar div').evaluate(el=>parseFloat(el.style.width))
        if(progress>40&&!mid){await shot(a,'deep');mid=true}
        for(const key of ['1','4','3','2','q']) await a.keyboard.press(key)
        await a.waitForTimeout(330)
      }
      await b.waitForSelector('#again',{timeout:9000})
      assert.equal(await a.innerText('h2'),'VYHRÁVÁŠ!')
      assert.ok(await a.locator('.rival .bar div').evaluate(el=>parseFloat(el.style.width)>1))
      assert.equal(await b.innerText('h2'),'VYHRÁL SOUPEŘ!')
      assert.equal(await a.innerText('#card p'),await b.innerText('#card p'))
      console.log(await a.innerText('#card'))
      await shot(a,'finish')
      await b.click('#again')
      await a.click('#again')
      for(const p of [a,b]){
        await p.waitForSelector('#shade',{state:'hidden',timeout:10000})
        await p.waitForFunction(()=>document.querySelector('.money').textContent==='0 Kč')
      }
      await b.keyboard.up('w')
      await b.keyboard.down('w')
      await a.waitForFunction(()=>parseFloat(document.querySelector('.rival .bar div').style.width)>0)
      console.log('Second race in progress')
    }
  }
  assert.equal(errors.length,0)
}finally{await browser.close()}
