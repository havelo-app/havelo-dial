// Runs the same steps as the simulator on the design, so the two can be compared.
// node script.mjs home.json steps.txt out.html
import fs from 'node:fs';import path from 'node:path';import {createRequire} from 'node:module';const dir=path.dirname(new URL(import.meta.url).pathname),draw=createRequire(import.meta.url)('./static.js');
let clock=1000,timers=[],frame=null,nid=1;const tick=ms=>{for(const end=clock+ms;clock<end;){clock=Math.min(end,clock+16);const f=frame;frame=null;if(f)f(clock);const due=timers.filter(t=>t.at<=clock);timers=timers.filter(t=>t.at>clock);due.forEach(t=>t.fn());}};
const env={DCLogic:class{setState(o){Object.assign(this.state,typeof o==='function'?o(this.state):o);}},performance:{now:()=>clock},requestAnimationFrame:f=>{frame=f;return nid++;},cancelAnimationFrame:()=>{frame=null;},setTimeout:(fn,ms)=>{const id=nid++;timers.push({id,fn,at:clock+(ms||0)});return id;},clearTimeout:id=>{timers=timers.filter(t=>t.id!==id);},matchMedia:()=>({matches:false})};
const [,,home,steps,out]=process.argv,src=fs.readFileSync(dir+'/dial.js','utf8')+fs.readFileSync(dir+'/logic.js','utf8')+';return {Component};';
const D=new(new Function('HOME',...Object.keys(env),src)(JSON.parse(fs.readFileSync(home,'utf8')),...Object.values(env)).Component)();D.componentDidMount();
const SETS=["look","bright","glow","rest","wake","clock","link"],LIST=/^(rooms|here|settings)$/,cells=[],r1=v=>Math.round(v*10)/10,on=v=>v!==false;
const state=()=>{const S=D.state,d=D.dev(),a=[S.screen,S.rooms[S.r].name,d.name];
  if(S.screen==='device')a.push(D.ctlId()+' '+r1(D.value())+(d.type!=='scenes'&&d.type!=='shade'?on(d.on)?' on':' off':'')+(d.type==='climate'?' '+{heat:0,cool:1,auto:2}[d.mode]:'')+(d.type==='speaker'&&d.playing?' playing':'')+(d.type==='shade'?' '+Math.round(d.pos):'')+(d.dead?' offline':''));
  else if(S.screen!=='idle')a.push(''+(S.screen==='wait'?0:r1(D.value())));return a.join(' | ');};
for(const line of fs.readFileSync(steps,'utf8').split('\n')){const [w,a,b]=line.trim().split(/\s+/);const n=a==null?1:+a;
  if(!w||w[0]==='#')continue;
  if(w==='turn')for(let i=0;i<Math.abs(n);i++){D.turn(Math.sign(n));tick(400);}
  else if(w==='spin')for(let i=0;i<Math.abs(n);i++){D.turn(Math.sign(n));tick(+b);}
  else if(w==='press')D.press();else if(w==='hold')D.hold();else if(w==='top')D.tap(()=>LIST.test(D.state.screen)?D.turn(-1,true):D.here())();
  else if(w==='low')D.tap(()=>LIST.test(D.state.screen)?D.turn(1,true):SETS.includes(D.state.screen)?D.press():D.next())();
  else if(w==='swipe')D.go(n);else if(w==='sleep')D.sleep();else if(w==='wait')tick(n);else if(w==='look')D.cfg({look:n});else if(w==='rest'){D.cfg({rest:n});D.stir();}
  else if(w==='state')console.log(state());
  else if(w==='shot')cells.push(draw(Object.assign(D.scene(),{time:'9:30'}),240,a));
  else throw Error('Unknown step: '+line);}

if(out)fs.writeFileSync(out,'<!doctype html><link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Roboto+Flex:opsz,wdth,wght@8..144,25..151,100..1000"><body style="margin:0;background:#131314;display:grid;grid-template-columns:repeat(8,240px)">'+cells.join(''));
