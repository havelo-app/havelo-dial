// literal SVG for a dial state (static boards)
const fs=require('fs');const src=fs.readFileSync(__dirname+'/dial.js','utf8');
const {dial,...lib}=new Function(src+';return {dial,roomList,setList,MODES,RESTS,CLOCKS,GLOWS,WAKES,glowOf,quick,devRow,wide,cut}')();
const esc=s=>String(s).replace(/&/g,'&amp;').replace(/</g,'&lt;');let uid=0;
const T=(t,anchor)=>`<text x="${t.x}" y="${t.y}" font-size="${t.z}" text-anchor="${anchor}" fill="${t.f}"${t.o!=null&&t.o<1?` opacity="${t.o}"`:''} style="font-variation-settings: ${t.fv}">${esc(t.t)}${t.u?`<tspan font-size="${t.us}" dx="2">${t.u}</tspan>`:''}</text>`;
const P=e=>`<path d="${e.d}" fill="${e.f}"${e.o!==1?` fill-opacity="${e.o}"`:''}${e.m?` transform="${e.m}"`:''}></path>`;
module.exports=function(s,size,label){const o=dial(s),id='d'+(++uid);
 return `<div style="width: ${size}px; height: ${size}px; border-radius: 50%; overflow: hidden; background: #000; flex: none"><svg width="${size}" height="${size}" viewBox="0 0 240 240" role="img" aria-label="${esc(label)}" style="display: block; font-family: 'Roboto Flex', Roboto, sans-serif; font-variant-numeric: tabular-nums">`+
 (o.clip?`<defs><clipPath id="${id}"><path d="${o.clip}"></path></clipPath></defs>`:'')+(o.arcs.length?`<defs><path id="${id}a" d="M19 120A101 101 0 0 1 221 120"></path></defs>`:'')+
 o.p.map(P).join('')+o.t.map(t=>T(t,'middle')).join('')+o.tx.map(t=>T(t,'start')).join('')+
 (o.c.length?`<g clip-path="url(#${id})">${o.c.map(e=>e.tx?T(e,'middle'):P(e)).join('')}</g>`:'')+
 o.arcs.map(a=>`<text font-size="15" fill="${a.f}" text-anchor="middle" xml:space="preserve" style="font-variation-settings: 'wght' 600; white-space: pre"><textPath href="#${id}a" startOffset="50%"><tspan fill="#9aa0a6">${esc(a.r)}</tspan>${esc(a.t)}</textPath></text>`).join('')+`</svg></div>`;};

module.exports.lib=lib;
