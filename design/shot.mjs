import {createRequire} from 'node:module';const r=createRequire('/private/tmp/claude-501/s/770638048083/scratchpad/m3/');const {chromium}=r('playwright-core');
const [,,url,out,w,h,scale]=process.argv;const b=await chromium.launch({executablePath:'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome',headless:true});
const p=await b.newPage({viewport:{width:+w||2340,height:+h||1000},deviceScaleFactor:+scale||1});p.on('pageerror',e=>console.log('ERR',e.message));p.on('console',m=>['error','warning'].includes(m.type())&&console.log(m.type(),m.text()));
await p.goto(url,{waitUntil:'networkidle'});await p.evaluate(()=>document.fonts.ready);await p.waitForTimeout(300);await p.screenshot({path:out,fullPage:true});await b.close();
