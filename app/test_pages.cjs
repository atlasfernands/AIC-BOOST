const {chromium}=require('playwright'),assert=require('node:assert/strict'),{pathToFileURL}=require('node:url')
const file=n=>pathToFileURL(__dirname+'/AIC-'+n+'.html').href
;(async()=>{
const browser=await chromium.launch({headless:true,executablePath:process.env.CHROME,args:['--disable-dev-shm-usage','--disable-background-networking','--no-sandbox','--use-fake-device-for-media-stream','--use-fake-ui-for-media-stream']})
try{
for(const width of [390,1080]){
 const p=await browser.newPage({viewport:{width,height:980},offline:true}),errs=[];p.on('pageerror',e=>errs.push(e.message));p.setDefaultTimeout(8000)
 await p.goto(file('Arena'))
 for(const [n,t] of Object.entries({player:'Atlas',map:'Teste',kills:'12',deaths:'4',head:'13'}))await p.fill('[name='+n+']',t)
 await p.click('#entry .primary');assert.match(await p.innerText('#note'),/Headshots/)
 await p.fill('[name=head]','6');await p.click('#entry .primary')
 await p.reload();assert.equal(await p.innerText('#kd'),'3,00');assert.equal(await p.innerText('#hs'),'50%')
 assert.ok(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 p.once('dialog',d=>d.accept());await p.click('td button');assert.equal(await p.innerText('#games'),'0')
 await p.goto(file('Voz'))
 await p.fill('#incoming','invalid');await p.click('#answer');assert.match(await p.innerText('#note'),/inválido/)
 await p.click('#offer');await p.waitForFunction(()=>document.querySelector('#outgoing').value.length>5)
 const proposal=await p.inputValue('#outgoing');assert.equal(JSON.parse(proposal).type,'offer')
 await p.click('#mute');assert.match(await p.innerText('#mute'),/Reativar/)
 assert.ok(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth))
 const peer=await browser.newPage({offline:true});await peer.goto(file('Voz'));await peer.fill('#incoming',proposal);await peer.click('#answer')
 await peer.waitForFunction(()=>document.querySelector('#outgoing').value.length>5,null,{timeout:10000})
 await p.fill('#incoming',await peer.inputValue('#outgoing'));await p.click('#accept');await p.waitForFunction(()=>document.querySelector('#accept').disabled);assert.ok(await p.isDisabled('#accept'))
 await p.waitForTimeout(650)
 console.log(width,'px. Arena e voz, sinalização com microfones simulados. Estado do WebRTC',await p.evaluate(()=>call.connectionState))
 await peer.click('#end');await peer.close();await p.click('#end');assert.equal(await p.inputValue('#outgoing'),'');assert.deepEqual(errs,[]);await p.close()
}
}finally{await browser.close()}
})().catch(e=>{console.error(e);process.exit(1)})
