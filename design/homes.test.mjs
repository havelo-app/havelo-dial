// Runs the dial without a browser: every room, device and gesture in every home and look, with a pretend clock.
// node homes.test.mjs home.json [...]
import fs from 'node:fs';import path from 'node:path';const dir=path.dirname(new URL(import.meta.url).pathname);
let clock=0,timers=[],frame=null;const tick=ms=>{for(const end=clock+ms;clock<end;){clock=Math.min(end,clock+16);const f=frame;frame=null;if(f)f(clock);const due=timers.filter(t=>t.at<=clock);timers=timers.filter(t=>t.at>clock);due.forEach(t=>t.fn());}};
let nid=1;const env={DCLogic:class{setState(o){Object.assign(this.state,typeof o==='function'?o(this.state):o);}},performance:{now:()=>clock},requestAnimationFrame:f=>{frame=f;return nid++;},cancelAnimationFrame:()=>{frame=null;},setTimeout:(fn,ms)=>{const id=nid++;timers.push({id,fn,at:clock+(ms||0)});return id;},clearTimeout:id=>{timers=timers.filter(t=>t.id!==id);},matchMedia:()=>({matches:false})};
const src=fs.readFileSync(dir+'/dial.js','utf8')+fs.readFileSync(dir+'/logic.js','utf8')+';return {Component,dial,wide,devRow};';
let n=0,bad=0;const fails=new Map();const ok=(what,c,x)=>{n++;if(!c){bad++;const e=fails.get(what)||[];e.push(x);fails.set(what,e);}};
for(const file of process.argv.slice(2)){const H=JSON.parse(fs.readFileSync(file,'utf8')),tag=path.basename(file,'.json');let cut=new Set(),pages=0;const t0=Date.now();
 for(const look of[0,1,2]){timers=[];frame=null;const lib=new Function('HOME',...Object.keys(env),src)(structuredClone(H),...Object.values(env));const D=new lib.Component();ok('starts at the real value',D.sp.v.x===D.value(),tag);D.componentDidMount();D.cfg({look,rest:4});D.stir();
  const at=()=>`${tag}/${['Ring','Fill','Shape'][look]} ${D.state.screen} ${D.state.rooms[D.state.r].name} › ${D.dev().name}`;
  const check=()=>{const o=lib.dial(D.scene()),j=JSON.stringify(o);ok('no broken numbers',!/NaN|undefined|null,|Infinity/.test(j),at());
   // each centred or left-aligned text must sit inside the circle
   for(const [L,left] of[[o.t,0],[o.tx,1]])for(const e of L){if(e.o!=null&&e.o<.5||!e.t)continue;const big=/wdth' (\d+)/.exec(e.fv),w=lib.wide(e.t,e.z)*(left?1:Math.max(.86,(big?+big[1]:100)/100))+(e.u?e.us*.8:0),x0=left?e.x:e.x-w/2,x1=x0+w,mid=e.y-e.z*.36,
     // on a device page in the Ring look the limit is the ring itself, measured at the letters' outer edge
     inRing=look===0&&D.state.screen==='device'&&!/mode|scene/.test(D.ctlId()),R=inRing?92:118,far=Math.max(Math.abs(e.y-e.z*.71-120),Math.abs(e.y-120)),half=Math.sqrt(Math.max(0,R**2-far**2));if(left&&Math.abs(mid-120)>70)continue;ok(inRing?'text clear of the ring':'text inside the circle',x0>=120-half-(inRing?0:3)&&x1<=120+half+(inRing?0:3),`${at()}: "${e.t}" ${Math.round(x0)}–${Math.round(x1)} of ${Math.round(120-half)}–${Math.round(120+half)}`);if(e.t.endsWith('…'))cut.add(e.t);}
   {const e=+(/^M0 ([\d.]+)H240V240H0Z$/.exec(o.clip)||[])[1];if(look===1&&e<240)for(const t of o.t)if(t.z<=17)ok('the fill never cuts through small letters',e<=t.y-t.z*.72+1||e>=t.y-.5,`${at()}: "${t.t}" at ${t.y}, edge ${e}`);}
   for(const a of o.arcs){const w=lib.wide(a.r+a.t,15);ok('curved name fits',w<=292,at()+' '+Math.round(w));}};
  check();
  for(let r=0;r<H.rooms.length;r++){D.show('rooms',{li:r});tick(500);check();ok('room row says what is on',!!D.scene().items[r].t,at());D.press();tick(500);ok('room opens',D.state.screen==='device'&&D.state.r===r,at());
   const L=D.devs(),names=L.map(d=>d.type+d.name);ok('names in a room are unique',H.rooms[r].fav||new Set(names).size===names.length,at()+' '+names.filter((x,i)=>names.indexOf(x)!==i));
   D.here();tick(500);ok('tapping the name lists the room',D.state.screen==='here',at());while(D.state.li>0){D.turn(-1,true);tick(300);}for(let i=0;i<L.length;i++){check();if(i<L.length-1){D.turn(1,true);tick(300);}}
   ok('list reaches the end',D.state.li===L.length-1,at());D.press();tick(400);ok('list opens the device',D.state.i===L.length-1&&D.state.screen==='device',at());
   const seen=new Set();for(let k=0;k<L.length+1;k++){seen.add(D.state.i);D.go(1);tick(700);}ok('swiping reaches everything online',L.every((d,i)=>d.dead||seen.has(i)),at());
   for(let i=0;i<L.length;i++){D.show('here',{li:i});tick(200);D.press();tick(400);pages++;const d=()=>D.dev(),k=D.ctlId();check();const v0=JSON.stringify(D.state.devs);
    for(const [how,go] of[['press',()=>D.press()],['turn',()=>D.turn(1)],['swipe',()=>D.go(1)],['tap',()=>D.tap(()=>D.press())()],['hold',()=>D.hold()],['quick spin',()=>{for(let q=0;q<8;q++){D.turn(1);tick(40);}}]]){D.sleep();tick(300);if(D.state.screen!=='idle')continue;check();go();tick(400);
     ok('dismissing the clock with a '+how+' changes nothing',D.state.screen==='device'&&D.state.i===i&&D.state.pick==null&&!D.state.ran&&JSON.stringify(D.state.devs)===v0,at());check();}
    if(d().dead){D.turn(1,true);D.press();tick(300);ok('offline devices cannot be changed',JSON.stringify(D.state.devs)===v0,at());check();continue;}
    if(d().type==='climate'){if(d().on===false){D.press();tick(300);ok('off thermostat offers modes',D.ctlId()==='mode',at());check();D.turn(-3,true);tick(300);D.press();tick(400);ok('thermostat turns on',D.dev().on,at());}
     const st=d().step||1,a=d().temp;D.turn(1,true);tick(300);ok('thermostat moves one step',Math.abs(D.dev().temp-a-st)<.01||a>=d().max,at()+` ${a}→${D.dev().temp}`);for(let q=0;q<90;q++){D.turn(1);tick(20);}tick(300);check();ok('thermostat stops at its maximum',D.dev().temp===d().max,at()+' '+D.dev().temp);for(let q=0;q<120;q++){D.turn(-1);tick(20);}tick(300);check();ok('thermostat stops at its minimum',D.dev().temp===d().min,at()+' '+D.dev().temp);continue;}
    if(d().type==='scenes'){D.turn(1,true);tick(300);check();D.press();tick(300);ok('scene starts',D.state.ran,at());check();tick(2000);continue;}
    if(d().on===false&&d().type==='speaker'){D.press();tick(300);check();ok('speaker turns on',D.dev().on!==false,at());}
    for(let q=0;q<60;q++){D.turn(1);tick(24);}tick(9000);check();ok('spins up to the top',Math.round(D.dev().level)===100,at()+' '+D.dev().level);
    D.press();tick(400);check();if(d().type==='light'||d().type==='fan'){ok('press turns it off',D.dev().on===false,at());D.press();tick(400);check();ok('press turns it on',D.dev().on===true,at());}
    if(d().type==='shade'){ok('press closes it',D.dev().moving,at());tick(1200);D.press();tick(300);ok('press stops it',!D.dev().moving,at());check();}}
   D.hold();tick(300);ok('hold shows all rooms',D.state.screen==='rooms',at());check();}}
 console.log(`${tag}: ${pages/3} pages in 3 looks, ${cut.size} shortened names${cut.size?': '+[...cut].slice(0,14).join(' | '):''} (${Date.now()-t0} ms)`);}
for(const [k,v] of fails){const u=[...new Set(v)];console.log(`FAIL ${k} ×${u.length}: `+u.slice(0,6).join('\n       '));}
console.log(`${n-bad} of ${n} passed`);process.exit(bad?1:0);
