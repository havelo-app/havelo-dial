// Decides what goes on the dial, from a plain list of Home Assistant devices.
// Every rule is general: nothing here knows about one particular home.
import fs from 'node:fs';
const KINDS={light:'light',cover:'shade',climate:'climate',fan:'fan',media_player:'speaker',scene:'scene'};
const words=s=>s.toLowerCase().split(/\s+/).filter(Boolean);
const KIND_NAME={light:'Light',shade:'Shades',climate:'Thermostat',fan:'Fan',speaker:'Speaker'};

// "Kitchen Kitchen Shelf Lights" in Kitchen → "Shelf Lights"; "Bedroom Radiator" in Main Bedroom → "Radiator"
export function shortName(name,room,kind){
  if(!room)return name;let w=name.split(/\s+/);const r=words(room);
  for(let again=true;again;){again=false;
    for(let i=0;i<r.length;i++){const tail=r.slice(i);if(tail.every((x,k)=>w[k]&&w[k].toLowerCase()===x)){w=w.slice(tail.length);again=w.length>0;break;}}}
  const s=w.join(' ').replace(/^[-–:·]\s*/,'');
  if(!s)return KIND_NAME[kind]||name;
  if(/^[\d\s-]+$/.test(s))return name;
  return s[0].toUpperCase()+s.slice(1);
}

export function build(list,{celsius=false}={}){
  const left={};const drop=(why,e)=>{(left[why]=left[why]||[]).push((e.area?e.area+': ':'')+e.name);};
  const use=list.filter(e=>KINDS[e.domain]),rooms=new Map(),noRooms=!use.some(e=>e.area);
  const whole=new Set(use.filter(e=>!e.seg).map(e=>e.domain+'|'+e.name)),strips=new Map(),seen=new Map(),climates=new Set(use.filter(e=>e.domain==='climate').map(e=>e.area+'|'+e.name));
  const keep=[];
  for(const e of use){const a=e.attrs||{},offline=e.state==='unavailable';
    if(e.seg){const p=e.name.replace(/ Segment \d+$/,'');strips.set(p,true);drop('Light strip segments',e);
      if(!whole.has('light|'+p)){whole.add('light|'+p);keep.push({...e,id:e.id+'_whole',name:p,seg:false,strip:true});}continue;}
    if((e.domain==='light'||e.domain==='cover')&&(a.entity_id||/^All /.test(e.name))){drop('Groups the dial makes itself',e);continue;}
    if(e.domain==='cover'&&/^(door|garage|gate)$/.test(a.device_class||'')){drop('Doors and gates',e);continue;}
    if(e.domain==='media_player'){
      if(offline){drop('Offline players',e);continue;}
      if(!e.area&&!noRooms){drop('Players without a room',e);continue;}
      if(/\b(camera|doorbell)\b/i.test(e.name)||/^Home Assistant Voice/.test(e.name)){drop('Camera, doorbell and voice assistant speakers',e);continue;}
      if(a.volume_level==null&&!/^(speaker|tv|receiver)$/.test(a.device_class||'')){drop('Players without volume control',e);continue;}}
    if(e.domain==='fan'&&climates.has(e.area+'|'+e.name)){drop('Fans inside a thermostat',e);continue;}
    if(e.domain==='fan'&&offline&&/humidifier/i.test(e.name)){drop('Fans inside another appliance',e);continue;}
    keep.push(e);}
  // the same device from two integrations: keep the one that knows more
  const score=e=>(e.state!=='unavailable'?4:0)+(e.attrs.volume_level!=null?2:0)+(e.state!=='off'?1:0);
  for(const e of keep){const k=[e.domain,e.area,e.name.toLowerCase()].join('|'),o=seen.get(k);if(!o)seen.set(k,e);else if(score(e)>score(o)){drop('Listed twice',o);seen.set(k,e);}else drop('Listed twice',e);}
  for(const e of seen.values()){const room=e.area||(noRooms?'Home':'Other');if(!rooms.has(room))rooms.set(room,[]);rooms.get(room).push(e);}
  const devs=[],out=[],scenes={},num=(x,d)=>x==null||x===''?d:+x,offRooms=[];
  for(const [room,es] of [...rooms].sort((a,b)=>(a[0]==='Other')-(b[0]==='Other')||a[0].localeCompare(b[0]))){
    if(es.every(e=>e.state==='unavailable')){offRooms.push(room);es.forEach(e=>drop('Rooms with everything offline',e));continue;}
    const short=new Map(es.map(e=>[e,shortName(e.name,e.area,KINDS[e.domain])])),n={};for(const s of short.values())n[s.toLowerCase()]=(n[s.toLowerCase()]||0)+1;
    const by=k=>es.filter(e=>KINDS[e.domain]===k).sort((a,b)=>short.get(a).localeCompare(short.get(b),'en',{numeric:true})),ids=[];
    const add=e=>{const a=e.attrs,kind=KINDS[e.domain],s=short.get(e),d={id:e.id,room,type:kind,name:n[s.toLowerCase()]>1&&s!==e.name?e.name:s};
      if(e.state==='unavailable')d.dead=true;
      if(kind==='light'){d.on=e.state==='on';d.level=Math.max(1,Math.round(num(a.brightness,255)/2.55));if(e.strip||strips.has(e.name)){d.warm=2700;d.color=30;}}
      if(kind==='shade'){d.level=d.pos=num(a.current_position,e.state==='open'?100:0);}
      if(kind==='climate'){const C=celsius||/C/.test(a.temperature_unit||'');Object.assign(d,{on:e.state!=='off',mode:e.state==='off'?'heat':e.state,temp:num(a.temperature,C?20:70),now:num(a.current_temperature,C?20:70),min:num(a.min_temp,C?7:50),max:num(a.max_temp,C?35:90),step:num(a.target_temp_step,C?.5:1)});d.low=d.temp-(C?1:2);d.high=d.temp+(C?2:4);}
      if(kind==='fan'){d.on=e.state==='on';d.step=num(a.percentage_step,100/3);d.level=num(a.percentage,0)||Math.round(d.step);}
      if(kind==='speaker'){d.on=e.state!=='off';d.playing=e.state==='playing';d.idle=e.state==='idle';d.level=Math.round(num(a.volume_level,.3)*100);d.title=a.media_title||'Playing';if(a.device_class==='tv')d.tv=true;}
      devs.push(d);ids.push(d.id);};
    const live=k=>by(k).filter(e=>e.state!=='unavailable').length;
    if(room!=='Other'&&live('light')>1)ids.push('lights:'+room);if(room!=='Other'&&live('shade')>1)ids.push('shades:'+room);
    // whole-room pages first, single-device kinds next, then the long lists
    for(const k of['climate','speaker','fan','light','shade'])by(k).forEach(add);
    const sc=by('scene');let r={name:room,ids};
    if(sc.length){const names=sc.map(e=>short.get(e).split(' '));let c=0;if(sc.length>1)while(names.every(w=>w.length>c+1&&w[c]===names[0][c]))c++;if(c<2)c=0;
      r.scenes=sc.map((e,i)=>{scenes[e.id]={name:names[i].slice(c).join(' '),set:{}};return e.id;});}
    out.push(r);}
  return{home:{devs,rooms:out,scenes,celsius},left};
}
if(process.argv[2]){const [,,src,dst]=process.argv,list=JSON.parse(fs.readFileSync(src,'utf8'));let cfg='';try{cfg=fs.readFileSync(src.replace(/[^/]+$/,'configuration.yaml'),'utf8');}catch{}
  const {home,left}=build(list,{celsius:/unit_system:\s*metric/.test(cfg)});
  // optional picks next to the result: favorites and the room to start in
  try{const p=JSON.parse(fs.readFileSync(dst.replace(/[^/]+$/,'picks.json'),'utf8')),id=x=>Array.isArray(x)?(home.devs.find(d=>d.room===x[0]&&d.name===x[1])||{}).id:x;
    if(p.favorites)home.rooms.unshift({name:'Favorites',fav:true,ids:p.favorites.map(id).filter(Boolean),scenes:Object.keys(home.scenes).filter(k=>(p.scenes||[]).includes(home.scenes[k].name))});
    home.start=Math.max(0,home.rooms.findIndex(r=>r.name===p.start));}catch(e){if(e.code!=='ENOENT')throw e;}
  fs.writeFileSync(dst,JSON.stringify({...home,left},null,1));
  console.log(`${list.length} entities → ${home.devs.length} devices in ${home.rooms.length} rooms, ${Object.keys(home.scenes).length} scenes; left out: `+Object.entries(left).map(([k,v])=>`${v.length} ${k.toLowerCase()}`).join(', '));
  if(process.argv[4])for(const r of home.rooms)console.log('  '+r.name+': '+r.ids.map(i=>(home.devs.find(d=>d.id===i)||{name:i.startsWith('lights')?'[All lights]':'[All shades]'}).name).join(' · ')+(r.scenes?' · Scenes: '+r.scenes.map(i=>home.scenes[i].name).join(', '):''));}
