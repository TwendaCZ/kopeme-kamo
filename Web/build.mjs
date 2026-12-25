import {build} from 'esbuild'
import {readFileSync as read, writeFileSync, mkdirSync} from 'node:fs'

const bundle=await build({entryPoints:['main.js'],bundle:true,minify:true,write:false,
  platform:'browser',format:'iife',target:'es2022',legalComments:'inline'})
const font=(name,weight)=> {
  const sources=['latin-ext','latin','extra'].map(sub=>{
    const f='node_modules/@fontsource/'+name+'/files/'+name+'-'+sub+'-'+weight+'-normal.woff2'
    const css=read('node_modules/@fontsource/'+name+'/'+sub+'-'+weight+'.css','utf8')
    const range=css.match(/unicode-range:[^;]+;/)?.[0]||''
    return '@font-face{font-family:'+name+';font-weight:'+weight+';src:url(data:font/woff2;base64,'+read(f).toString('base64')+');'+range+'}'
  })
  return sources.join('')
}
const licenses=['../LICENSE','node_modules/three/LICENSE','node_modules/mqtt/LICENSE.md',
  'node_modules/@fontsource/barlow/LICENSE','node_modules/@fontsource/barlow-condensed/LICENSE']
const html=read('index.html','utf8')
  .replace('/* style */',()=>font('barlow',600)+font('barlow-condensed',900)+read('style.css','utf8'))
  .replace('/* code */',()=>bundle.outputFiles[0].text.replace(/<\/script/gi,'<\\/script'))
  .replace('<!-- license -->',()=>'<template>'+licenses.map(f=>read(f,'utf8').replaceAll('<','&lt;')).join('\n')+'</template>')
mkdirSync('dist',{recursive:true})
writeFileSync('dist/Kopeme-Kamo.html',html)
