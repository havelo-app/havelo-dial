// node build.js [home.json] [out folder] → Main.dc.html, the working dial for that home
const fs=require('fs'),path=require('path');const [home='homes/demo.json',out='../build/design/project']=process.argv.slice(2);
process.chdir(__dirname);const H=JSON.parse(fs.readFileSync(home,'utf8'));delete H.left;
// Home Assistant's own ids stay out of the page
const ids=new Map(),short=i=>i.includes(':')?i:ids.get(i)||(ids.set(i,'d'+(ids.size+1)),ids.get(i));
H.devs.forEach(d=>{d.id=short(d.id);});H.scenes=Object.fromEntries(Object.entries(H.scenes||{}).map(([k,v])=>[short(k),{...v,set:Object.fromEntries(Object.entries(v.set||{}).map(([a,b])=>[short(a),b]))}]));H.rooms.forEach(r=>{r.ids=r.ids.map(short);if(r.scenes)r.scenes=r.scenes.map(short);});
fs.mkdirSync(out,{recursive:true});
fs.writeFileSync(path.join(out,'Main.dc.html'),fs.readFileSync('main.tpl.html','utf8').replace('/*LOGIC*/',()=>'const HOME='+JSON.stringify(H).replace(/</g,'\\u003c')+';\n'+fs.readFileSync('dial.js','utf8')+fs.readFileSync('logic.js','utf8')));
