// node boards.js [home.json] [out folder] → the boards around the working dial
process.chdir(__dirname);const draw=require('./static.js'),fs=require('fs'),path=require('path');
const [homeFile='homes/demo.json',OUT='../build/design/project']=process.argv.slice(2),H=JSON.parse(fs.readFileSync(homeFile,'utf8'));
let picks={};try{picks=JSON.parse(fs.readFileSync(path.join(path.dirname(homeFile),'picks.json'),'utf8'));}catch{}

const {roomList,setList,MODES,RESTS,CLOCKS,GLOWS,WAKES,glowOf,devRow}=draw.lib;
const base=[{room:'Living room',name:'Ceiling light',type:'light',on:true,level:70,warm:2700,color:30},{room:'Kitchen',name:'Pendants',type:'light',on:false,level:40,warm:4000},{room:'Living room',name:'Front shades',type:'shade',level:40,pos:40},{room:'Kitchen',name:'Blinds',type:'shade',level:60,pos:60,tilt:45},{room:'Upstairs',name:'Thermostat',type:'climate',on:true,mode:'heat',temp:70,now:67,low:68,high:74},
 {room:'Living room',name:'All lights',type:'light',group:true,on:true,level:70,warm:2700,n:2,k:2},{room:'Living room',name:'Speaker',type:'speaker',level:35,playing:true,title:'Evening jazz'},{room:'Bedroom',name:'Ceiling fan',type:'fan',on:true,level:67,step:100/3},
 {room:'Living room',name:'Scenes',type:'scenes',list:[{name:'Movie',ic:'movie'},{name:'Relax',ic:'sofa'},{name:'Bright',ic:'sun'}]}].map((d,i)=>({...d,...(picks.boards||[])[i]}));
// where a device sits among its room's pages
const pages=R=>R.ids.concat(R.scenes?['scenes']:[]),idOf=d=>d.type==='scenes'?'scenes':d.group?d.type+'s:'+d.room:(H.devs.find(e=>e.room===d.room&&e.name===d.name)||{}).id;
const dotsIn=(R,d)=>{const L=R?pages(R):[],i=L.indexOf(idOf(d));return i<0?{n:0}:{n:L.length,i};},dotsOf=d=>dotsIn(H.rooms.find(R=>R.name===d.room),d),favs=H.rooms.find(R=>R.fav);
const page=(title,w,h,body)=>`<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<title>${title}</title>
<script src="./support.js"></script>
</head>
<body>
<x-dc>
<helmet>
<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Roboto+Flex:opsz,wdth,wght@8..144,25..151,100..1000&amp;display=swap">
<style>body{margin:0;background:#131314}</style>
</helmet>
<div style="width: ${w}px; height: ${h}px; box-sizing: border-box; background: #131314; color: #e3e3e3; font-family: 'Roboto Flex', Roboto, sans-serif; ${body.style}">
${body.html}
</div>
</x-dc>
<script type="text/x-dc" data-dc-script data-props='{"$preview":{"width":${w},"height":${h}}}'>
class Component extends DCLogic { renderVals(){ return {}; } }
</script>
</body>
</html>
`;
const st=(look,i,ctl,v,o={},x={})=>({look,devs:base.map((d,j)=>j===i?{...d,...o}:d),i,ctl,v,rot:8,dots:dotsOf(base[i]),...x});
const boards={};
for(const [look,name] of [['ring','Ring'],['fill','Fill'],['shape','Shape']]){
  const ds=[[st(look,5,0,70),'All living room lights at 70 percent'],[st(look,2,0,40),'Front shades 40 percent open'],[st(look,4,0,70),'Upstairs thermostat heating to 70 degrees'],[st(look,6,0,35),'Speaker at 35 percent volume, playing'],[st(look,7,0,67),'Ceiling fan at 67 percent']];
  fs.writeFileSync(`${OUT}/${name}.dc.html`,page(name+' look: lights, shade, thermostat, speaker, fan',1708,400,{style:'display: flex; align-items: center; justify-content: center; gap: 32px; padding: 40px',html:ds.map(d=>draw(d[0],300,d[1])).join('\n')}));}
const get=(R,id)=>{const [g,room]=[id.slice(0,id.indexOf(':')),id.slice(id.indexOf(':')+1)],L=H.devs.filter(d=>d.room===room&&!d.dead&&d.type+'s'===g);
  if(g==='lights'){const on=L.filter(d=>d.on),A=on.length?on:L;return{type:'light',group:true,room,name:'All lights',on:on.length>0,k:on.length,n:L.length,level:A.reduce((a,d)=>a+d.level,0)/A.length,warm:(L.find(d=>d.warm)||{}).warm};}
  if(g==='shades'){const a=L.reduce((x,d)=>x+d.level,0)/L.length;return{type:'shade',group:true,room,name:'All shades',level:a,pos:a};}
  return H.devs.find(d=>d.id===id);};
const devsOf=R=>R.ids.map(id=>get(R,id)).concat(R.scenes?[{type:'scenes',room:R.name,name:'Scenes',list:R.scenes.map(k=>H.scenes[k])}]:[]);
const rooms=H.rooms.map(R=>({name:R.name,fav:R.fav,devs:devsOf(R).filter(d=>!d.group&&d.type!=='scenes')})),rA=H.rooms.findIndex(R=>R.name===base[0].room),rB=H.rooms.findIndex(R=>R.name===base[1].room);
const cfg={look:0,bright:80,glow:1,rest:1,wake:0,clock:0},R=li=>({look:'ring',devs:base,i:0,screen:'list',title:'Rooms',items:roomList(rooms),li}),S=li=>({look:'ring',devs:base,i:0,screen:'list',title:'Settings',items:setList(cfg),li});
const one=(d,x)=>({look:'ring',devs:[{room:'Settings',on:true,...d}],i:0,ctl:0,v:d.level,confirm:true,rot:8,...x});
const mode=n=>st('ring',4,1,n);
const cells=[
 [st('ring',0,0,15,{level:15}),'Dim light'],[st('ring',0,1,2700),'Light warmth'],[st('ring',0,2,30),'Light color'],[st('ring',1,0,40),'Light off'],[st('ring',2,0,80,{level:80,pos:52,moving:true}),'Shade opening'],
 [st('ring',2,0,0,{level:0,pos:0}),'Shade closed'],base[3].tilt!=null?[st('ring',3,1,45),'Blind tilt']:[{look:'ring',devs:[{type:'shade',group:true,room:base[2].room,name:'All shades',level:60,pos:60}],i:0,ctl:0,v:60,rot:8,dots:dotsOf({type:'shade',group:true,room:base[2].room})},'All shades'],[st('ring',4,0,68,{mode:'auto',now:71}),'Heat and cool'],[st('ring',4,0,66,{mode:'cool',temp:66,now:71}),'Cooling'],[st('ring',4,0,70,{on:false}),'Thermostat off'],
 [{look:'ring',devs:base,i:0,screen:'idle'},'Resting'],[st('ring',0,0,70,{},{note:'No response',noteBad:true}),'Command failed'],[st('ring',0,0,0,{},{dead:true}),'Device offline'],[{look:'ring',devs:base,i:0,screen:'wait',rot:10},'Home Assistant offline'],[R(rA),'Rooms'],
 [st('ring',5,0,40,{level:40,k:base[5].k-1}),'Some lights on'],[st('ring',6,0,35,{playing:false}),'Speaker paused'],[st('ring',7,0,33,{level:33}),'Fan, low'],[st('ring',8,0,1),'Scenes'],[st('ring',8,0,1,{},{ran:true}),'Scene started']];
fs.writeFileSync(OUT+'/Screens.dc.html',page('Every other screen, in the Ring look',1460,1360,{style:'display: grid; grid-template-columns: repeat(5, minmax(0, 1fr)); gap: 40px 20px; align-content: center; padding: 40px',
 html:cells.map(([s,l])=>`<div style="display: flex; flex-direction: column; align-items: center; gap: 16px">${draw(s,250,l)}<div style="font-size: 18px; line-height: 24px; font-weight: 500">${l}</div></div>`).join('\n')}));
// flow: placed elements, arrows between dials
const Z=210,G=110,P=64;let mk=0,html=[],bands=[];
const arrow=(x,y,n,name)=>{const id='dc-arrow-head-filled-'+(++mk);return `<svg role="img" aria-label="${name}" width="${n}" height="8" viewBox="0 0 ${n} 8" preserveAspectRatio="none" style="position: absolute; left: ${x}px; top: ${y-4}px; width: ${n}px; height: 8px; overflow: visible; fill: none; stroke: #a8c7fa; stroke-width: 2; stroke-linecap: round; stroke-linejoin: round"><defs><marker id="${id}" orient="auto" markerWidth="5" markerHeight="5" refX="2" refY="2" overflow="visible"><path d="M0 0 L4 2 L0 4 Z" fill="#a8c7fa" stroke="none" style="stroke: none; fill: #a8c7fa; fill: context-stroke"></path></marker></defs><path d="M 0 4 L ${n-4} 4" marker-end="url(#${id})"></path></svg>`;};
const at=(x,y,inner)=>`<div style="position: absolute; left: ${x}px; top: ${y}px">${inner}</div>`;
const cap=(x,y,w,t,c)=>`<div style="position: absolute; left: ${x}px; top: ${y}px; width: ${w}px; text-align: center; font-size: 17px; line-height: 24px; font-weight: 500; color: ${c||'#e3e3e3'}">${t}</div>`;
const row=(y,title,items)=>{html.push(`<div style="position: absolute; left: ${P}px; top: ${y}px; font-size: 28px; line-height: 36px; font-weight: 500">${title}</div>`);let x=P;const dy=y+60;
  items.forEach((it,k)=>{if(it.via){html.push(arrow(x+8,dy+Z/2,G-17-(it.pad||0),`${it.via}: from ${items[k-1].cap} to ${it.cap}`));html.push(`<div style="position: absolute; left: ${x}px; top: ${dy+Z/2-32}px; width: ${G-(it.pad||0)}px; text-align: center; font-size: 16px; line-height: 20px; font-weight: 600; color: #a8c7fa">${it.via}</div>`);x+=G;}else if(k)x+=24;
    html.push(at(x,dy,draw(it.s,Z,it.cap)));html.push(cap(x-10,dy+Z+12,Z+20,it.cap));x+=Z;});return x;};
row(64,'Go to another room',[{s:st('ring',0,0,70),cap:'Any device'},{via:'Hold',s:R(rA),cap:'Rooms'},{via:'Turn',s:R(rB),cap:'Pick a room'},{via:'Press',s:st('ring',1,0,55,{on:true,level:55}),cap:'Last device used there'},{via:'Swipe',s:picks.boards?st('ring',2,0,60,{level:60}):st('ring',3,0,60),cap:'Next device in the room'}]);
const RB=H.rooms[rB],LB=devsOf(RB),iB=LB.findIndex(d=>d.name===base[3].name),here=li=>({look:'ring',devs:base,i:0,screen:'list',title:RB.name,items:LB.map(devRow),li});
row(64+366,'Find a device in a room',[{s:st('ring',1,0,55,{on:true,level:55}),cap:'Any device'},{via:'Tap its name',s:here(LB.findIndex(d=>d.name===base[1].name)),cap:'Everything in the room'},{via:'Turn',s:here(iB),cap:'Pick a device'},{via:'Press',s:st('ring',3,0,60),cap:'That device'}]);
const y2=64+732,sx=P+2*Z+2*G-16;bands.push(`<div style="position: absolute; left: ${sx}px; top: ${y2+44}px; width: ${7*Z+6*24+32}px; height: ${Z+68}px; border-radius: 28px; background: #1e1f20"></div>`);
row(y2,'Change a setting',[{s:R(H.rooms.length),cap:'End of the rooms'},{via:'Press',s:S(0),cap:'Settings'},{via:'Press',pad:16,s:one({room:'Look',name:'Fill',type:'light',level:70},{look:'fill',dots:{n:3,i:1}}),cap:'Look, shown live'},{s:one({name:'Brightness',type:'setting',level:80}),cap:'Screen brightness'},{s:{look:'ring',devs:base,i:0,screen:'pick',opts:GLOWS,n:1},cap:'Glow'},{s:{look:'ring',devs:base,i:0,screen:'pick',opts:RESTS,n:1},cap:'Rest after'},{s:{look:'ring',devs:base,i:0,screen:'pick',opts:WAKES,n:0},cap:'Wake to'},{s:{look:'ring',devs:base,i:0,screen:'pick',opts:CLOCKS,n:0},cap:'Clock format'},{s:{look:'ring',devs:base,i:0,screen:'link'},cap:'Connection'}]);
row(y2+366,'Change thermostat mode',[{s:st('ring',4,0,70),cap:'Thermostat'},{via:'Press',s:mode(0),cap:'Modes'},{via:'Turn',s:mode(1),cap:'Pick a mode'},{via:'Press',s:st('ring',4,0,70,{mode:'cool',now:73}),cap:'Mode changed'}]);
html.push(`<div style="position: absolute; left: ${P+4*Z+3*G+56}px; top: ${y2+366+60+Z/2-36}px; width: 340px; font-size: 20px; line-height: 28px; color: #c4c7c5">No second press within 5 seconds: it goes back and nothing changes.</div>`);
fs.writeFileSync(OUT+'/Flow.dc.html',page('How you get around the dial',2408,1496,{style:'position: relative',html:bands.concat(html).join('\n')}));
// a real page of a room, as it is now
const page1=(R,i)=>{const L=devsOf(R),k=i<0?L.length+i:i,d=L[k];return{look:'ring',devs:[d],i:0,ctl:0,v:d.type==='climate'?d.temp:d.level,rot:8,dead:!!d.dead,dots:{n:L.length,i:k}};},whole=id=>{const R=H.rooms.find(R=>!R.fav&&R.ids.includes(id));return page1(R,R.ids.indexOf(id));};
// second board: whole room, scenes, favorites, knob speed, glow
html=[];const RH=366,Y=64;
row(Y,'Dim a whole room',[{s:st('ring',5,0,70),cap:'All lights'},{via:'Turn',s:st('ring',5,0,40,{level:40}),cap:'All dim together'},{via:'Press',s:st('ring',5,0,40,{level:40,on:false}),cap:'All off'},picks.boards?{via:'Swipe',s:whole('shades:'+base[5].room),cap:'All shades, the same way'}:{via:'Swipe',s:st('ring',0,0,40,{level:40,on:false}),cap:'One light'}]);
row(Y+RH,'Start a scene',[{s:picks.boards?page1(H.rooms.find(R=>R.name===base[8].room),-2):st('ring',6,0,35),cap:'Last device in the room'},{via:'Swipe',s:st('ring',8,0,0),cap:'Then its scenes'},{via:'Turn',s:st('ring',8,0,1),cap:'Pick a scene'},{via:'Press',s:st('ring',8,0,1,{},{ran:true}),cap:'Scene started'}]);
row(Y+2*RH,'Open a favorite',[{s:R(0),cap:'Top of the rooms'},{via:'Press',s:st('ring',5,0,70,{},{dots:dotsIn(favs,base[5])}),cap:'First favorite'},{via:'Swipe',s:st('ring',...(picks.boards?[4,0,70]:[6,0,25]),picks.boards?{}:{room:'Kitchen',name:'Kitchen speaker',level:25,playing:false},{dots:picks.boards?dotsIn(favs,base[4]):{n:5,i:1}}),cap:'From another room'},{via:'Swipe',s:picks.boards?page1(favs,2):st('ring',7,0,67,{},{dots:dotsIn(favs,base[7])}),cap:'And another'}]);
row(Y+3*RH,'Turn slowly or quickly',[{s:st('ring',0,0,40,{level:40}),cap:'Before'},{via:'One click',s:st('ring',0,0,41,{level:41}),cap:'1% per slow click'},{via:'Quick spin',s:st('ring',0,0,100,{level:100}),cap:'All the way, in under a turn'}]);
{const y=Y+4*RH,z=170,g=80,W=[[st('ring',0,0,70,{cm:'warm'}),'Warm light'],[st('ring',0,2,270,{cm:'color',color:270}),'Color light'],[st('ring',4,0,72,{temp:72}),'Heating'],[st('ring',4,0,68,{mode:'cool',temp:68,now:73}),'Cooling'],[st('ring',0,0,70,{on:false}),'Off, no glow']];
 html.push(`<div style="position: absolute; left: ${P}px; top: ${y}px; font-size: 28px; line-height: 36px; font-weight: 500">Glow</div>`);
 W.forEach(([s,c],i)=>{const x=P+i*(z+g),t=y+88,[col,k]=glowOf(s.devs[s.i]),o=z*.24;html.push(`<div style="position: absolute; left: ${x-o}px; top: ${t-o}px; width: ${z+2*o}px; height: ${z+2*o}px; border-radius: 50%; opacity: ${(k*.8).toFixed(2)}; background-color: ${col}; mask-image: radial-gradient(closest-side, #000 66%, rgba(0,0,0,.45) 76%, rgba(0,0,0,.14) 87%, transparent 100%)"></div>`);html.push(at(x,t,draw(s,z,c)));html.push(cap(x-10,t+z+44,z+20,c));});}
fs.writeFileSync(OUT+'/More.dc.html',page('Whole room, scenes, favorites, knob speed and glow',1300,1920,{style:'position: relative',html:html.join('\n')}));
// every room in this home, as it opens
{const plural=(n,a,b)=>n?(n>1?n+' '+b:a==='thermostat'||a==='speaker'||a==='fan'?a:'1 '+a):'',sum=R=>{const c={};devsOf(R).forEach(d=>{if(!d.group)c[d.type]=(c[d.type]||0)+1;});return[plural(c.light,'light','lights'),plural(c.shade,'shade','shades'),plural(c.climate,'thermostat','thermostats'),plural(c.speaker,'speaker','speakers'),plural(c.fan,'fan','fans'),c.scenes&&R.scenes.length>1?R.scenes.length+' scenes':c.scenes?'1 scene':''].filter(Boolean).map(x=>x.replace(/ /g,'\u00a0')).join(', ');};
const val=d=>d.type==='climate'?d.temp:d.type==='scenes'?0:d.level,cols=7,Zr=208,live=H.rooms.filter(R=>!R.fav),left=Object.entries(H.left||{}).sort((a,b)=>b[1].length-a[1].length),rowsN=Math.ceil(live.length/cols),h=150+rowsN*330+(left.length?210:0);
const cell=R=>{const L=devsOf(R),d=L.find(x=>!x.dead)||L[0];return `<div style="display: flex; flex-direction: column; align-items: center; gap: 4px">${draw({look:'ring',devs:[d],i:0,ctl:0,v:val(d),rot:8,dead:!!d.dead,dots:{n:L.length,i:L.indexOf(d)}},Zr,R.name+' as it opens')}<div style="margin-top: 12px; font-size: 20px; line-height: 28px; font-weight: 600">${R.name.replace(/</g,'&lt;')}</div><div style="font-size: 16px; line-height: 22px; color: #9aa0a6; text-align: center">${sum(R)}</div></div>`;};
fs.writeFileSync(OUT+'/Rooms.dc.html',page('Every room on the dial',1840,h,{style:'padding: 56px 64px',html:`<div style="font-size: 36px; line-height: 44px; font-weight: 500">${H.devs.length} devices in ${live.length} rooms</div>
<div style="margin-top: 32px; display: grid; grid-template-columns: repeat(${cols}, minmax(0, 1fr)); column-gap: 24px; row-gap: 0; grid-auto-rows: 330px">${live.map(cell).join('\n')}</div>`+(left.length?`<div style="background: #1e1f20; border-radius: 28px; padding: 28px 32px"><div style="font-size: 22px; line-height: 28px; font-weight: 600">Left out</div><div style="margin-top: 16px; display: grid; grid-template-columns: repeat(4, minmax(0, 1fr)); gap: 8px 32px; font-size: 17px; line-height: 24px">${left.map(([k,v])=>`<div style="display: flex; gap: 12px"><span style="min-width: 32px; text-align: right; font-weight: 600; color: #a8c7fa">${v.length}</span><span style="color: #c4c7c5">${k}</span></div>`).join('')}</div></div>`:'')}));
console.log('rooms board height',h);}
