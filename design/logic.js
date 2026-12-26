const SETS=['look','bright','glow','rest','wake','clock','link'],PICKS={glow:GLOWS,rest:RESTS,wake:WAKES,clock:CLOCKS},ROLL=/^(rooms|here|settings|glow|rest|wake|clock)$/;
class Component extends DCLogic{
  state={screen:'device',r:HOME.start||0,i:0,ctl:0,li:0,pick:null,ran:false,frame:0,cfg:{look:0,bright:100,glow:1,rest:1,wake:0,clock:0},
    devs:Object.fromEntries(HOME.devs.map(d=>[d.id,d])),rooms:HOME.rooms.map(r=>Object.assign({last:0},r))};
  scenes=HOME.scenes;
  knob=0;
  // Material 3 Expressive springs: damping, stiffness
  sp={v:{x:this.value(),v:0,t:this.value(),z:.6,k:800},rot:{x:0,v:0,t:0,z:.6,k:800},slide:{x:0,v:0,t:0,z:.8,k:380},pop:{x:1,v:0,t:1,z:.6,k:800},open:{x:1,v:0,t:1,z:.8,k:380}};
  componentDidMount(){this.still=typeof matchMedia==='function'&&matchMedia('(prefers-reduced-motion: reduce)').matches;this.stir();}
  componentWillUnmount(){cancelAnimationFrame(this.raf);['ht','mt','rt','wt','at','rp'].forEach(k=>clearTimeout(this[k]));}
  // "All lights" is worked out from the room's lights: the average of the ones that are on
  lights(room){return Object.values(this.state.devs).filter(d=>d.type==='light'&&d.room===room&&!d.dead);}
  shades(room){return Object.values(this.state.devs).filter(d=>d.type==='shade'&&d.room===room&&!d.dead);}
  get(id){const at=id.indexOf(':'),g=id.slice(0,at),room=id.slice(at+1);
    if(g==='shades'){const L=this.shades(room),avg=k=>L.reduce((a,d)=>a+d[k],0)/L.length;return{id,room,name:'All shades',type:'shade',group:true,level:avg('level'),pos:avg('pos'),moving:L.some(d=>d.moving),n:L.length};}
    if(g!=='lights')return this.state.devs[id];
    const L=this.lights(room),on=L.filter(d=>d.on),A=on.length?on:L,w=A.find(d=>d.warm!=null);
    return{id,room,name:'All lights',type:'light',group:true,gcolor:A[0].color,on:on.length>0,level:A.reduce((a,d)=>a+d.level,0)/A.length,warm:w&&w.warm,cm:A.every(d=>d.cm==='color')?'color':'warm',n:L.length,k:on.length};}
  devs(r){const R=this.state.rooms[r==null?this.state.r:r];return R.ids.map(id=>this.get(id)).concat(R.scenes?[{type:'scenes',room:R.name,name:'Scenes',list:R.scenes.map(k=>this.scenes[k])}]:[]);}
  dev(){return this.devs()[this.state.i];}
  ctls(d){return CTL[(d||this.dev()).type](d||this.dev());}
  ctlId(){const d=this.dev(),c=this.ctls()[this.state.ctl];return c?c.id:d.type==='climate'?'temp':d.type==='scenes'?'scene':'level';}
  modeOf(d){return d.on===false?3:MODES.findIndex(m=>m[0]===d.mode);}
  value(){const S=this.state;
    if(/^(rooms|here|settings)$/.test(S.screen))return S.li;if(S.screen==='look')return 70;if(S.screen==='bright')return S.cfg.bright;if(PICKS[S.screen])return S.pick;
    const d=this.dev(),id=this.ctlId();return id==='scene'?S.pick||0:id==='mode'?(S.pick!=null?S.pick:this.modeOf(d)):d[id];}
  put(m){this.setState(s=>{const devs=Object.assign({},s.devs);for(const id in m)devs[id]=Object.assign({},devs[id],m[id]);return{devs};});}
  patch(o){const d=this.dev();this.put(d.group?Object.fromEntries(this[d.type+'s'](d.room).map(l=>[l.id,o])):{[d.id]:o});}
  // whole room: lights keep their balance, and all of them still reach 100%
  dimAll(d,nv){const c=d.level;this.put(Object.fromEntries(this.lights(d.room).filter(l=>l.on).map(l=>[l.id,{level:clamp(nv>c?l.level+(100-l.level)*(nv-c)/(100-c):l.level*nv/c,1,100)}])));}
  cfg(o){this.setState(s=>({cfg:Object.assign({},s.cfg,o)}));}
  jump(){setTimeout(()=>{this.sp.v.t=this.sp.v.x=this.value();this.sp.v.v=0;this.setState({frame:0});},0);}
  show(screen,o){clearTimeout(this.mt);this.sp.slide.x=0;if(ROLL.test(screen)){this.sp.open.x=0;this.sp.open.v=0;}else this.sp.pop.x=.92;this.setState(Object.assign({screen,pick:null},o||{}));this.jump();this.kick();}
  // rest after a while. The clock doesn't show a device, so whatever dismisses it only wakes the dial
  stir(){clearTimeout(this.rt);const s=RESTS[this.state.cfg.rest][0];if(s)this.rt=setTimeout(()=>this.sleep(),s*1000);}
  sleep(){const S=this.state;if(S.screen==='wait'||Object.values(S.devs).some(d=>d.moving)){this.stir();return;}this.show('idle',S.cfg.wake===1?{ctl:0,r:0,i:0}:{ctl:0});this.clock();}
  clock(){clearTimeout(this.wt);this.wt=setTimeout(()=>{if(this.state.screen==='idle'){this.setState({frame:0});this.clock();}},60000);}
  wake(){this.setState({screen:'device'});this.jump();this.kick();}
  kick(){if(this.raf)return;this.last=0;this.raf=requestAnimationFrame(t=>this.tick(t));}
  tick(now){
    const dt=Math.min(.032,this.last?(now-this.last)/1000:.016);this.last=now;let busy=false;
    if(this.state.screen==='wait'){busy=true;if(!this.still)this.sp.rot.t=this.sp.rot.x+=120*dt;}
    const roll=ROLL.test(this.state.screen)||(this.state.screen==='device'&&/mode|scene/.test(this.ctlId()));this.sp.v.z=roll?.8:.6;this.sp.v.k=roll?380:800;
    for(const k in this.sp){const s=this.sp[k];if(this.still){s.x=s.t;s.v=0;continue;}
      for(let n=0;n<4;n++){const h=dt/4;s.v+=(-s.k*(s.x-s.t)-2*s.z*Math.sqrt(s.k)*s.v)*h;s.x+=s.v*h;}
      const e=k==='pop'||k==='open'||(k==='v'&&s.t<6)?.002:.05;if(Math.abs(s.x-s.t)<e&&Math.abs(s.v)<e*20){s.x=s.t;s.v=0;}else busy=true;}
    let devs=null;Object.values(this.state.devs).forEach(d=>{if(!d.moving)return;busy=true;if(now<(this.wait||0))return;
      const g=d.level-d.pos,st=14*dt,done=Math.abs(g)<=st;if(done)this.landed={id:d.id,t:now};devs=devs||Object.assign({},this.state.devs);
      devs[d.id]=Object.assign({},d,{pos:done?d.level:d.pos+Math.sign(g)*st,moving:!done});});
    this.setState(devs?{devs,frame:now}:{frame:now});
    this.raf=busy?requestAnimationFrame(t=>this.tick(t)):0;
  }
  nudge(dir){this.sp.slide.v=dir*520;this.kick();}
  // a slow click is one step; the faster the clicks come, the more each one counts
  speed(n,one){const now=performance.now(),ms=(now-(this.lt||-1e4))/Math.abs(n);this.lt=now;if(one||ms>300||Math.sign(n)!==this.ld)this.ms=300;else this.ms=(this.ms+ms)/2;this.ld=Math.sign(n);return quick(this.ms);}
  turn(n,one){
    const same=!one&&performance.now()-(this.lt||-1e4)<250,m=this.speed(n,one);this.stir();const S=this.state,sc=S.screen;if(sc==='wait')return;
    this.knob+=n;this.sp.rot.t=this.knob*15;if(sc==='idle'){this.wake();this.woke=true;return;}if(this.woke&&same)return;this.woke=false; // the rest of the spin that woke it
    const step=(cur,max)=>{const x=clamp(cur+n,0,max);if(x===cur)this.nudge(n);this.kick();return x;};
    if(/^(rooms|here|settings)$/.test(sc)){const li=step(S.li,sc==='rooms'?S.rooms.length:sc==='here'?this.devs().length-1:SETS.length);this.setState({li});this.sp.v.t=li;return;}
    if(sc==='look'){this.setState({pick:step(S.pick,2)});return;}
    if(PICKS[sc]){const k=step(S.pick,PICKS[sc].length-1);this.setState({pick:k});this.sp.v.t=k;return;}
    if(sc==='link'){this.nudge(n);return;}
    if(sc==='bright'){const b=clamp(S.cfg.bright+5*n,10,100);if(b===S.cfg.bright)this.nudge(n);this.cfg({bright:b});this.sp.v.t=b;this.kick();return;}
    const d=this.dev(),id=this.ctlId();if(d.dead){this.nudge(n);return;}
    if(id==='mode'){const k=step(S.pick,3);this.setState({pick:k});this.sp.v.t=k;this.arm();return;}
    if(id==='scene'){const k=step(S.pick||0,d.list.length-1);this.setState({pick:k,ran:false});this.sp.v.t=k;return;}
    const cur=d.type==='climate'?d[id]:Math.round(d[id]);let nv=cur;
    if(d.on===false){if(d.type==='light'&&id==='level'&&n>0){nv=5;this.sp.v.x=0;this.patch({on:true,level:5});this.setState({ctl:0});}else if(d.type==='fan'&&n>0){nv=Math.round(d.step);this.sp.v.x=0;this.patch({on:true,level:nv});}else{this.nudge(n);return;}}
    else if(id==='level'&&d.type==='light'){nv=clamp(cur+m*n,1,100);if(nv!==cur){if(d.group)this.dimAll(d,nv);else this.patch({level:nv});}}
    else if(d.type==='fan'){nv=Math.round(clamp(Math.round(cur/d.step)+n,1,Math.round(100/d.step))*d.step);this.patch({level:nv});}
    else if(d.type==='speaker'){nv=clamp(cur+(n>0?Math.min(m,2):m)*n,0,100);this.patch({level:nv});}
    else if(id==='level'){nv=clamp(cur+m*n,0,100);if(nv!==cur){this.wait=performance.now()+450;this.patch({level:nv,moving:true});}}
    else if(id==='tilt'){nv=clamp(cur+m*n,0,100);this.patch({tilt:nv});}
    else if(id==='warm'){nv=clamp(cur+50*m*n,2000,6500);const o={warm:nv,cm:'warm'};if(d.group)this.put(Object.fromEntries(this.lights(d.room).filter(l=>l.on&&l.warm!=null).map(l=>[l.id,o])));else this.patch(o);}
    else if(id==='color'){nv=clamp(cur+4*m*n,0,350);this.patch({color:nv,cm:'color'});}
    else{const st=d.step||1,gap=st<1?1:2,lo=id==='high'?d.low+gap:tmin(d),hi=id==='low'?d.high-gap:tmax(d);nv=clamp(Math.round((cur+n*st)/st)*st,lo,hi);this.patch({[id]:nv});}
    if(nv===cur)this.nudge(n);this.sp.v.t=nv;this.kick();
  }
  // thermostat mode: highlight, then confirm; without a confirm it closes unchanged
  mode(){this.setState({ctl:this.ctls().length-1,pick:this.modeOf(this.dev())});this.sp.open.x=0;this.sp.open.v=0;this.arm();this.jump();this.kick();}
  arm(){clearTimeout(this.mt);this.mt=setTimeout(()=>{if(this.ctlId()==='mode'&&this.state.screen==='device'){this.sp.pop.x=.96;this.setState({ctl:0,pick:null});this.jump();this.kick();}},5000);}
  press(){
    this.stir();const S=this.state,sc=S.screen;if(sc==='wait')return;this.sp.pop.x=.93;this.kick();
    if(sc==='idle'){this.wake();return;}
    if(sc==='rooms'){if(S.li===S.rooms.length)this.show('settings',{li:0});else this.show('device',{r:S.li,i:S.rooms[S.li].last,ctl:0});return;}
    if(sc==='here'){this.show('device',{i:S.li,ctl:0,rooms:this.used(S.li)});return;}
    if(sc==='settings'){const to=SETS[S.li];if(!to){this.restart();return;}this.show(to,{pick:to==='look'||PICKS[to]?S.cfg[to]:null});return;}
    if(sc==='look'){this.cfg({look:S.pick});this.show('settings',{li:0});return;}
    if(PICKS[sc])this.cfg({[sc]:S.pick});
    if(SETS.includes(sc)){this.show('settings',{li:SETS.indexOf(sc)});setTimeout(()=>this.stir(),0);return;}
    const d=this.dev();if(d.dead){this.nudge(1);return;}
    if(d.type==='climate'){if(this.ctlId()!=='mode'){this.mode();return;}
      clearTimeout(this.mt);this.patch(S.pick===3?{on:false}:{on:true,mode:MODES[S.pick][0]});this.setState({ctl:0,pick:null});this.jump();return;}
    if(d.type==='shade'){if(d.moving){const p=Math.round(d.pos);if(d.group)this.put(Object.fromEntries(this.shades(d.room).map(l=>[l.id,{moving:false,level:Math.round(l.pos),pos:Math.round(l.pos)}])));else this.patch({moving:false,level:p,pos:p});if(this.ctlId()==='level')this.sp.v.t=p;}
      else if(this.landed&&(this.landed.id===d.id||d.group&&this.state.devs[this.landed.id].room===d.room)&&performance.now()-this.landed.t<800)return;
      else{const lv=d.level>0?0:100;this.wait=performance.now()+250;if(this.ctlId()!=='level')this.sp.v.x=d.level;this.patch({level:lv,moving:true});this.setState({ctl:0});this.sp.v.t=lv;}return;}
    if(d.type==='scenes'){this.run(d.list[S.pick||0]);return;}
    if(d.type==='speaker'){this.patch(d.on===false?{on:true,idle:true}:{playing:!d.playing,idle:false});return;}
    this.patch({on:!d.on});const all=d.group?this.lights(d.room):[d];if(S.ctl===0){this.sp.v.x=d.on?d.level:0;this.sp.v.t=all.reduce((a,l)=>a+l.level,0)/all.length;}else this.jump();
  }
  run(sc){const m={};for(const id in sc.set){const o=sc.set[id],d=this.state.devs[id];m[id]=d.type==='shade'?Object.assign({moving:d.pos!==o.level},o):o;}
    this.wait=performance.now()+250;this.put(m);this.setState({ran:true});clearTimeout(this.at);this.at=setTimeout(()=>{this.sp.pop.x=.97;this.setState({ran:false});this.kick();},1600);}
  used(i){return this.state.rooms.map((R,a)=>a===this.state.r?Object.assign({},R,{last:i}):R);}
  // tap the top: what is in this room. hold: all rooms. In settings both go one step back
  here(){this.stir();if(this.state.screen!=='device'){this.hold();return;}this.show('here',{li:this.state.i,ctl:0});}
  hold(){this.stir();const S=this.state,k=SETS.indexOf(S.screen);if(S.screen==='wait')return;if(S.screen==='idle'){this.wake();return;}
    if(k>=0)this.show('settings',{li:k});else if(S.screen==='settings')this.show('rooms',{li:S.rooms.length});else if(S.screen==='rooms')this.show('device');else this.show('rooms',{li:S.r,ctl:0});}
  restart(){this.show('wait',{note:'Restarting'});setTimeout(()=>this.setState({note:'Reconnecting'}),1200);setTimeout(()=>{this.sp.rot.x=this.sp.rot.t=this.knob*15;this.show('device',{ctl:0});},2800);}
  go(n){this.stir();const S=this.state,L=this.devs();if(S.screen==='idle'){this.wake();return;}if(S.screen!=='device'||L.length<2){this.nudge(-n);return;}
    let i=S.i;do i=(i+n+L.length)%L.length;while(L[i].dead&&i!==S.i);clearTimeout(this.mt);if(L[i].type==='scenes'){this.sp.open.x=0;this.sp.open.v=0;}this.setState({i,ctl:0,pick:null,ran:false,rooms:this.used(i)});this.sp.slide.x=n*110;this.sp.slide.v=0;this.jump();this.kick();}
  next(){this.stir();const d=this.dev(),id=this.ctlId();if((d.moving&&id==='level')||id==='mode'||id==='scene'||d.type==='speaker'){this.press();return;}const c=this.ctls();if(c.length<2)return;
    const j=(this.state.ctl+1)%c.length;if(c[j].id==='mode'){this.mode();return;}this.setState({ctl:j,pick:null});this.sp.pop.x=.95;this.jump();this.kick();}
  tap(fn){return()=>{if(this.moved){this.moved=false;return;}if(this.state.screen==='idle'){this.stir();this.wake();return;}fn();};}
  holdStart(){this.moved=false;clearTimeout(this.ht);this.ht=setTimeout(()=>{this.moved=true;this.hold();},500);}
  down(e){this.holdStart();this.drag={x:e.clientX,y:e.clientY,on:false,s:0};}
  move(e){const g=this.drag;if(!g)return;const dx=e.clientX-g.x,dy=e.clientY-g.y,list=/^(rooms|here|settings)$/.test(this.state.screen);
    if(!g.on&&Math.hypot(dx,dy)>9){g.on=true;this.moved=true;clearTimeout(this.ht);try{e.currentTarget.setPointerCapture(e.pointerId);}catch(_){}}
    if(!g.on)return;
    if(list){const n=Math.trunc(-dy/70)-g.s;if(n){g.s+=n;this.turn(n);}}
    else{this.sp.slide.x=dx*.35;this.sp.slide.v=0;this.setState({frame:e.timeStamp});}}
  up(e){const g=this.drag;clearTimeout(this.ht);this.drag=null;if(!g||!g.on)return;const dx=e.clientX-g.x;
    if(!/^(rooms|here|settings)$/.test(this.state.screen)&&Math.abs(dx)>50)this.go(dx<0?1:-1);else this.kick();setTimeout(()=>{this.moved=false;},30);}
  // on-screen turn buttons: a click is one step, holding one spins faster and faster
  spin(dir){this.rep=false;clearTimeout(this.rp);let gap=150;const go=()=>{this.rep=true;this.turn(dir);gap=Math.max(28,gap*.86);this.rp=setTimeout(go,gap);};this.rp=setTimeout(go,380);}
  spun(dir){clearTimeout(this.rp);if(this.rep){this.rep=false;return;}this.turn(dir,true);}
  glow(){const S=this.state,on=GLOWS[S.screen==='glow'?S.pick:S.cfg.glow][0];if(S.screen==='glow')return['#a8c7fa',on];const g=glowOf(this.dev());return[g[0],/idle|wait/.test(S.screen)?0:g[1]*on];}
  ang(e){const b=e.currentTarget.getBoundingClientRect();return Math.atan2(e.clientY-b.top-b.height/2,e.clientX-b.left-b.width/2)/RAD;}
  rimDown(e){this.rim={a:this.ang(e),s:0};try{e.currentTarget.setPointerCapture(e.pointerId);}catch(_){}}
  rimMove(e){if(!this.rim)return;const a=this.ang(e);let q=a-this.rim.a;if(q>180)q-=360;if(q<-180)q+=360;this.rim.a=a;this.rim.s+=q;const n=Math.trunc(this.rim.s/15);if(n){this.rim.s-=n*15;this.turn(n);}}
  wheel(e){this.wa=(this.wa||0)+e.deltaY;const n=Math.trunc(this.wa/40);if(n){this.wa-=n*40;this.turn(clamp(n,-3,3));}}
  scene(){const S=this.state,c=S.cfg,look=LOOKS[S.screen==='look'?S.pick:c.look][0],b={look,v:this.sp.v.x,n:this.value(),rot:this.sp.rot.x,open:this.sp.open.x,screen:S.screen,i:0,ctl:0};
    const one=d=>[Object.assign({room:'Settings',on:true},d)];
    if(S.screen==='here')return Object.assign(b,{screen:'list',title:S.rooms[S.r].name,items:this.devs().map(devRow),devs:this.devs()});
    if(S.screen==='rooms'||S.screen==='settings')return Object.assign(b,{screen:'list',title:S.screen==='rooms'?'Rooms':'Settings',items:S.screen==='rooms'?roomList(S.rooms.map((R,r)=>({name:R.name,fav:R.fav,devs:this.devs(r).filter(d=>!d.group&&d.type!=='scenes')}))):setList(c),devs:this.devs()});
    if(S.screen==='look')return Object.assign(b,{devs:one({room:'Look',name:LOOKS[S.pick][1],type:'light',level:70}),confirm:true,dots:{n:3,i:S.pick}});
    if(S.screen==='bright')return Object.assign(b,{devs:one({name:'Brightness',type:'setting',level:c.bright}),confirm:true});
    if(PICKS[S.screen])return Object.assign(b,{screen:'pick',opts:PICKS[S.screen],devs:this.devs()});
    if(S.screen==='wait')return Object.assign(b,{label:S.note,devs:this.devs()});
    return Object.assign(b,{devs:this.devs(),i:S.i,ctl:S.ctl,ran:S.ran,dead:S.screen==='device'&&!!this.dev().dead,time:timeText(new Date(),c.clock===1)});}
  renderVals(){
    const S=this.state,sc=S.screen,list=/^(rooms|here|settings)$/.test(sc),sub=SETS.includes(sc),G=this.glow(),sl=this.sp.slide.x,z=this.sp.pop.x,d=this.dev(),id=this.ctlId(),o=dial(this.scene()),c=o.c||[],mode=sc==='device'&&id==='mode';
    return{p:o.p,t:o.t,tx:o.tx,arcs:o.arcs,cp:c.filter(e=>!e.tx),ct:c.filter(e=>e.tx),hasClip:!!o.clip,clip:o.clip||'M0 0',
      move:`translate(${n1(sl)} 0) translate(120 120) scale(${z.toFixed(3)}) translate(-120 -120)`,fade:clamp(1-Math.abs(sl)/130,0,1).toFixed(2),
      rim:`rotate(${n1(this.sp.rot.x)} 300 300)`,dim:((100-S.cfg.bright)*.008).toFixed(2),
      gc:G[0],go:G[1].toFixed(2),left:()=>this.spun(-1),right:()=>this.spun(1),ls:()=>this.spin(-1),rs:()=>this.spin(1),se:()=>clearTimeout(this.rp),pressB:()=>{if(this.moved){this.moved=false;return;}this.press();},holdB:()=>this.hold(),
      hs:()=>this.holdStart(),he:()=>clearTimeout(this.ht),
      topA:this.tap(()=>list?this.turn(-1):this.here()),midA:this.tap(()=>this.press()),lowA:this.tap(()=>list?this.turn(1):sub?this.press():this.next()),
      topL:list?'Previous':sub?'Back':'In this room',midL:list?'Open':sub||mode?'Done':d.type==='shade'?(d.moving?'Stop':'Open or close'):d.type==='climate'?'Change mode':d.type==='speaker'?'Play or pause':d.type==='scenes'?'Start scene':'On or off',lowL:list?'Next':sub||mode?'Done':d.moving&&id==='level'?'Stop':d.type==='speaker'?'Play or pause':d.type==='scenes'?'Start scene':'Next control',
      hasLow:list||sub||o.zones.low,down:e=>this.down(e),pmove:e=>this.move(e),up:e=>this.up(e),
      rd:e=>this.rimDown(e),rm:e=>this.rimMove(e),ru:()=>{this.rim=null;},wheel:e=>this.wheel(e)};
  }
}
