// Run from this directory with Node and ImageMagick 7. Only reads the original art and game archives.
import {readFileSync, writeFileSync, existsSync} from 'node:fs';
import {execFileSync} from 'node:child_process';

import {fileURLToPath} from 'node:url';
import {compileSeeded, materialAt, regionShapes} from './seeded.mjs';
process.chdir(fileURLToPath(new URL('.', import.meta.url)));
const names = JSON.parse(readFileSync('roster.json'));
const disc = '../../../ports/build-dist/disc/';

// Fit hand-drawn boundaries to the paint. Merge adjacent pixels across small
// colour differences first, then let each connected patch vote for its region.
function fit(src,w,keys) {
  const size=w*w, parent=new Int32Array(size), count=new Int32Array(size);
  const limit=new Float32Array(size), edges=Array.from({length:256},()=>[]);
  const find=i=>{while(parent[i]!==i){parent[i]=parent[parent[i]];i=parent[i]}return i};
  function edge(i,j,dir){
    if(!keys[j])return;
    const a=4*i,b=4*j;
    const diff=Math.max(...[0,1,2].map(k=>Math.abs(src[a+k]-src[b+k])));
    edges[diff].push(2*i+dir);
  }
  for(let i=0;i<size;i++)if(keys[i]){
    parent[i]=i; count[i]=1; limit[i]=200;
    if(i%w)edge(i,i-1,0);
    if(i>=w)edge(i,i-w,1);
  }
  for(const small of [false,true])for(let d=0;d<160;d++)for(const e of edges[d]){
    const i=e>>1,a=find(i),b=find(i-(e&1?w:1));
    if(a===b || (small?Math.min(count[a],count[b])>=22:d>Math.min(limit[a],limit[b])))continue;
    parent[b]=a;count[a]+=count[b];limit[a]=d+200/count[a];
  }
  const votes=new Map();
  for(let i=0;i<size;i++)if(keys[i]){
    const root=find(i);
    if(!votes.has(root))votes.set(root,{});
    const v=votes.get(root);
    v[keys[i]]=(v[keys[i]]||0)+1;
  }
  for(const [k,v] of votes)votes.set(k,Object.keys(v).sort((a,b)=>v[b]-v[a])[0]);
  for(let i=0;i<size;i++)if(keys[i])keys[i]=votes.get(find(i));
}
// Write a file only when its bytes change; another program (a viewer, the indexer) may hold it
// open for a moment, so a refused open is retried for up to five seconds
function save(path,bytes) {
  if(existsSync(path) && readFileSync(path).equals(bytes)) return;
  for(let tries=0;;tries++){
    try { writeFileSync(path,bytes); return; }
    catch(e) {
      if(tries>=50 || !['UNKNOWN','EBUSY','EPERM','EACCES'].includes(e.code)) throw e;
      Atomics.wait(new Int32Array(new SharedArrayBuffer(4)),0,0,100);
    }
  }
}
// The idle sprite's pixels as palette slots (bank 1 adds 16), from sprite_export's text form
function spriteOf(dat,id,idle,label) {
  const spritePath='../../../tools/c/build/sprite_export.exe';
  const out=process.argv[2]+'/'+id+'_codes';
  execFileSync(spritePath,['--dat',dat,'--spr',String(idle),'--out',out,'--codes'],{windowsHide:true});
  const codes=readFileSync(out+'/spr_'+idle.toString(16).padStart(4,'0')+'.txt','utf8');
  const [,width,height]=codes.match(/: (\d+)x(\d+)/);
  const pixels=Buffer.alloc(width*height);
  for(const [,bank,body] of codes.matchAll(/bank (\d+)\r?\n([\s\S]*?)(?=bank |$)/g)){
    const grid=body.split(/\r?\n/).slice(3,3+Number(height)).map(line=>line.slice(6)).join('');
    if(+bank>1 || grid.length!==pixels.length)throw Error('Invalid grid for '+label);
    for(let i=0;i<grid.length;i++) if(/[0-9a-f]/.test(grid[i]))pixels[i]=16*bank+parseInt(grid[i],16);
  }
  return {width:+width,height:+height,pixels:Array.from(pixels)};
}
function compile(name) {
  const map=JSON.parse(readFileSync(name+'.json'));
  const {id,crop,materials,regions,base,idle,name:label}=map;
  const [left,top,w]=crop;
  const src=execFileSync('magick',['../'+name+'.png','-crop',w+'x'+w+'+'+left+'+'+top,'+repage','-depth','8','rgba:-'],{maxBuffer:8<<20,windowsHide:true});
  if(src.length!==w*w*4) throw Error('Wrong input size');
  const dat=disc+'PL'+id+'_DAT.BIN';
  const sprite=spriteOf(dat,id,idle,label);
  const lut=map.seeds?seededLut(name,src,w,map,sprite):polygonLut(src,w,left,top,materials,regions,base);
  save(name+'.lut',lut);
  const data=readFileSync(dat), start=data.readUInt32LE(8);
  const colors=Array.from({length:6},(_,n)=>Array.from({length:32},(_,s)=>{
    const color=data.readUInt16LE(start+256*n+2*s);
    return [8,4,0].map(k=>((color>>k)&15)*17);
  }));
  return {label,id,w,name,colors,sprite,map:lut.toString('base64')};
}
// A seeded map (seeded.mjs). The parts each pixel took go to the scratch folder for checking.
function seededLut(name,src,w,map,sprite) {
  const counts=new Array(32).fill(0);
  for(const p of sprite.pixels) if(p) counts[p]++;
  const made=compileSeeded(src,w,map,counts);
  const parts=Object.keys(map.parts);
  writeFileSync(process.argv[2]+'/'+name+'.parts.json',JSON.stringify({parts,materials:made.materials}));
  writeFileSync(process.argv[2]+'/'+name+'.parts',Buffer.from(made.keys.map(k=>k?1+parts.indexOf(k):0)));
  return made.lut;
}
// A polygon map: the last region that covers a pixel names its material, the base the rest
function polygonLut(src,w,left,top,materials,regions,base) {
  const shapes=regionShapes(regions);
  const keys=new Array(w*w);
  for(let i=0;i<keys.length;i++)if(src[4*i+3]>160)
    keys[i]=materialAt(shapes,base,left+i%w+.5,top+Math.floor(i/w)+.5);
  if(materials[base][0].length===4)fit(src,w,keys);
  const lut=Buffer.alloc(src.length);
  for(let i=0;i<lut.length;i+=4){
    const a=src[i+3];
    if(a<=160) continue;
    const key=keys[i/4];
    const [[r,g,b,peak=0],curve]=materials[key];
    // The white glow contributes behind the ink at partially covered edges.
    const coverage=(a-160)/95;
    const value=((src[i]*r+src[i+1]*g+src[i+2]*b+peak*Math.max(src[i],src[i+1],src[i+2]))*a/255-(1-coverage)*160)/coverage;
    let t=2;
    while(t+2<curve.length && value>curve[t]) t+=2;
    lut[i]=curve[t-1];
    lut[i+1]=curve[t+1];
    lut[i+2]=Math.round(255*Math.min(1,Math.max(0,(value-curve[t-2])/(curve[t]-curve[t-2]))));
    lut[i+3]=Math.round(255*coverage);
  }
  return lut;
}
if(!process.argv[2]) throw Error('Pass an absolute scratch directory for the idle sprite exports.');
// A third argument, fighters' names separated by commas, rebuilds only their maps and leaves preview.html
const only=process.argv[3]?process.argv[3].split(','):null;
const content=(only??names).map(compile);
if(!only) writeFileSync('preview.html',readFileSync('viewer.html','utf8').replace('/*DATA*/',()=>JSON.stringify(content)));

