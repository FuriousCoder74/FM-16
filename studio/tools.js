'use strict';
const $=id=>document.getElementById(id);
const bridge=q=>window.webkit.messageHandlers.studio.postMessage(JSON.stringify(q));
const esc=s=>String(s).replaceAll('&','&amp;').replaceAll('<','&lt;').replaceAll('>','&gt;').replaceAll('"','&quot;');
const hex=(n,w=4)=>n.toString(16).toUpperCase().padStart(w,'0');
const clone=x=>JSON.parse(JSON.stringify(x));
const names=['Palette','Sprites & Animation','Tile Maps','Combiner','PCM Editor','Disk','CPU & Memory','Budget & Profiler','PrismPaint'];
let project,tool=0,dirty=false,past=[],future=[],saved,playing,context,source,working=false;
let pen=7,frame=0,tile=1,plane=0,sx=0,sy=0,solo=false,ls=7,ld=12;
let disk,fileIndex=0,symbols={},state,profile,core=0,ticks=400000,addr=0x100000,target='0',drag=null;
function note(s,error=false){$('status').textContent=s;$('status').className=error?'error':''}
function fail(e){note(e.message||String(e),true)}
async function sdk(action,params={}){
    $('mask').classList.add('show'); working=true;
    try {
        const result=JSON.parse(await bridge({action,...params}));
        if(result.error) throw Error(result.error);
        return result.value;
    }finally{working=false;$('mask').classList.remove('show')}
}
function mark(){
    dirty=JSON.stringify(project)!==saved;
    bridge({action:'dirty',value:dirty});
    $('undo').disabled=!past.length;$('redo').disabled=!future.length;
    $('save').textContent=dirty?'Save Project… •':'Save Project…';
}
function remember(){
    past.push(JSON.stringify(project));if(past.length>18)past.shift();
    future=[];mark();
}
function change(fn){remember();fn();mark();render()}
function restore(from,to){
    if(!from.length)return;
    to.push(JSON.stringify(project));project=JSON.parse(from.pop());resetSelection();mark();render();
}
function resetSelection(){frame=tile=plane=sx=sy=0;solo=false}
function split(im,n){
    if(im.width%n || im.height%n)throw Error('Sheet dimensions must be multiples of '+n);
    let a=[];
    for(let y=0;y<im.height;y+=n)for(let x=0;x<im.width;x+=n){
        let t=[];
        for(let j=0;j<n;j++)t.push(...im.pixels.slice((y+j)*im.width+x,(y+j)*im.width+x+n));
        a.push(t);
    }
    return a;
}
function newMap(im,n){
    const atlas=split(im,n);
    if(atlas.length>256)throw Error('Use up to 256 tiles.');
    const width=24,height=16,count=atlas.length;
    let blank=atlas.findIndex(t=>t.every(x=>x===0));
    if(blank<0){blank=count;atlas.push(Array(n*n).fill(0))}
    return {atlas,size:n,width,height,flips:true,planes:[
        Array.from({length:width*height},(_,i)=>i%count),
        Array(width*height).fill(blank)]};
}
function validate(p){
    const int=(n,min,max)=>Number.isInteger(n)&&n>=min&&n<=max;
    const array=(a,n,max=255)=>Array.isArray(a)&&a.length===n&&a.every(x=>int(x,0,max));
    const {image:i,sprite:s,map:m,audio:a}=p;
    if(p.version!==1||!array(p.colors,256,65535)||!Array.isArray(p.locks)||p.locks.length>256||
       !p.locks.every(x=>int(x,0,255))||!int(i.width,1,76800)||!int(i.height,1,76800)||
       (i.width*i.height>76800&&(i.width>640||i.height>400))||!array(i.pixels,i.width*i.height)||!array(p.lut,65536)||
       ![8,16,32,64].includes(s.size)||!Array.isArray(s.frames)||!int(s.frames.length,1,64)||
       !s.frames.every(f=>array(f,s.size*s.size))||!int(s.key,0,255)||!int(s.fps,1,60)||
       !int(s.hotX,0,s.size-1)||!int(s.hotY,0,s.size-1)||!int(s.priority,0,15)||
       !int(s.offset,0,1048575)||!int(s.x,-32768,32767)||!int(s.y,-32768,32767)||
       ![8,16].includes(m.size)||m.width!==24||m.height!==16||typeof m.flips!=='boolean'||
       !Array.isArray(m.atlas)||!int(m.atlas.length,1,257)||!m.atlas.every(t=>array(t,m.size*m.size))||
       !Array.isArray(m.planes)||m.planes.length!==2||!m.planes.every(t=>array(t,384,m.atlas.length-1))||
       !int(a.pcm.length,1,131072)||!array(a.pcm,a.pcm.length)||!int(a.start,0,a.pcm.length-1)||
       !int(a.end,a.start+1,a.pcm.length)||typeof a.loop!=='boolean')throw Error('Invalid FuryStudio project.');
    return p;
}
function install(p){
    project=validate(p);saved=JSON.stringify(project);past=[];future=[];resetSelection();mark();render()
}
function stopPlayback(){
    clearInterval(playing);playing=null;
    if(source){source.stop();source=null}
}
function selectTool(n){tool=n;if(project)render()}
const btn=(id,label,c='')=>`<button id="${id}" class="${c}">${label}</button>`;
const card=(title,html)=>`<section class="card"><h3>${title}</h3>${html}</section>`;
const row=(...children)=>'<div class="row">'+children.join('')+'</div>';
const grid=(a,b,c='')=>`<div class="grid ${c}"><div>${a}</div><div>${b}</div></div>`;
const canvas=(id,c='')=>`<canvas id="${id}" class="${c}"></canvas>`;
const num=(id,label,value,min,max)=>`<label>${label}<input id="${id}" type="number" value="${value}" min="${min}" max="${max}"></label>`;
const field=(id,label,value)=>`<label>${label}<input type="text" id="${id}" value="${esc(value)}"></label>`;
const check=(id,label,v)=>`<label><input id="${id}" type="checkbox" ${v?'checked':''}>${label}</label>`;
const select=(id,options,v)=>`<select id="${id}">${options.map(x=>`<option ${String(x)===String(v)?'selected':''}>${esc(x)}</option>`).join('')}</select>`;
function value(id){
    const el=$(id);
    if(!el.checkValidity()||el.value==='')throw Error('Enter an integer from '+el.min+' to '+el.max);
    return Number(el.value)
}
function bind(id,fn,event='onclick'){$(id)[event]=async e=>{
    if(working)return;
    try{await fn(e)}catch(error){fail(error)}
}}
function editNumbers(object,keys){
    for(const key of keys)bind(key,()=>{let v=value(key);change(()=>object[key]=v)},'onchange')
}
async function output(kind,data,filename){
    const r=await sdk('export',{kind,data,filename});
    if(r)note('Saved '+r.name+'  ·  '+r.size.toLocaleString()+' bytes');
    return r
}
function render(){
    stopPlayback();drag=null;
    document.querySelectorAll('[data-tool]').forEach(b=>b.classList.toggle('on',+b.dataset.tool===tool));
    $('title').textContent=names[tool];
    $('page').scrollTop=0;
    note(tool>=5&&tool<=7?disk.name+'  ·  read-only source':'Shared artwork and PCM  ·  '+(dirty?'Unsaved changes':'Project ready'));
    [palettePage,spritePage,mapPage,lutPage,pcmPage,diskPage,cpuPage,profilePage,paintPage][tool]();
}
function rgb(c){return [Math.round((c>>11)*255/31),Math.round((c>>5&63)*255/63),Math.round((c&31)*255/31)]}
const css=c=>'#'+rgb(c).map(x=>hex(x,2)).join('');
function raster(id,w,h,pixels,key=-1){
    const el=$(id);el.width=w;el.height=h;
    const g=el.getContext('2d'),img=g.createImageData(w,h),colors=project.colors.map(rgb);
    for(let i=0;i<w*h;i++){
        let k=pixels[i],v=k===key?(((i%w>>1)^(Math.floor(i/w)>>1))&1?47:34):0;
        img.data.set(v?[v,v,v+6]:colors[k],i*4);img.data[i*4+3]=255;
    }
    g.putImageData(img,0,0)
}
function point(e,el,w,h){
    const b=el.getBoundingClientRect();
    return [Math.max(0,Math.min(w-1,Math.floor((e.clientX-b.left)*w/b.width))),
            Math.max(0,Math.min(h-1,Math.floor((e.clientY-b.top)*h/b.height)))]
}
function paint(id,w,h,put,refresh){
    const el=$(id);
    function move(e){
        const [x,y]=point(e,el,w,h);
        const [a,b]=drag||[x,y],n=Math.max(Math.abs(x-a),Math.abs(y-b),1);
        for(let j=1;j<=n;j++)put(Math.round(a+(x-a)*j/n),Math.round(b+(y-b)*j/n));
        drag=[x,y];refresh()
    }
    el.onpointerdown=e=>{if(!working){remember();el.setPointerCapture(e.pointerId);move(e)}};
    el.onpointermove=e=>{if(drag)move(e)};
    el.onpointerup=el.onpointercancel=()=>{drag=null;mark()};
}
function swatches(){
    return '<div class="swatches">'+project.colors.map((c,i)=>
        `<button data-index="${i}" title="${i} · ${hex(c)}" class="${i===pen?'active':''} ${project.locks.includes(i)?'lock':''}" style="background:${css(c)}"></button>`).join('')+'</div>'
}
function pick(){
    document.querySelectorAll('[data-index]').forEach(b=>b.onclick=()=>{pen=+b.dataset.index;render()})
}
function palettePage(){
    const p=project,locked=p.locks.includes(pen),im=p.image;
    $('page').innerHTML=grid(card('RGB565  /  256 colors',swatches()+row(
        `<input type="color" id="color" value="${css(p.colors[pen])}" ${locked?'disabled':''}>`,
        `<span class="mono">${pen}  ·  ${hex(p.colors[pen])}</span>`,btn('lock',locked?'Unlock':'Lock'),
        num('dest','Swap',Math.min(255,pen+1),0,255),btn('swap','Move'))),
        card('Conversion preview  /  '+im.width+' × '+im.height,canvas('preview')+
        '<p>PNG or BMP. Use the current palette or quantize a new one. Locked entries stay fixed during conversion.</p>'+
        row(btn('match','Map image…'),btn('quant','Quantize…')))+
        card('Native files',row(btn('load','Open .pal…'),btn('pal','Export .pal','primary'),btn('img','Export .img'))+
        '<p>All art shares the palette. Swapping colors changes the indices’ appearance across tools.</p>'),'equal');
    pick();raster('preview',im.width,im.height,im.pixels);
    bind('color',()=>change(()=>{
        const c=parseInt($('color').value.slice(1),16);
        p.colors[pen]=((c>>19)<<11)|(((c>>10)&63)<<5)|((c>>3)&31)
    }),'onchange');
    bind('lock',()=>change(()=>p.locks=locked?p.locks.filter(x=>x!==pen):[...p.locks,pen]));
    bind('swap',()=>{const d=value('dest');if(locked||p.locks.includes(d))throw Error('Unlock both entries to swap.');
        change(()=>{[p.colors[pen],p.colors[d]]=[p.colors[d],p.colors[pen]];pen=d})});
    bind('load',async()=>{const colors=await sdk('palette');if(colors)change(()=>colors.forEach((c,i)=>{if(!p.locks.includes(i))p.colors[i]=c}))});
    for(const id of ['match','quant'])bind(id,async()=>{
        const opts=id==='match'?{palette:p.colors}:p.locks.length?{palette:p.colors,locks:p.locks}:{};
        const result=await sdk('image',opts);
        if(result)change(()=>{const {palette,...image}=result;p.image=image;p.colors=palette})
    });
    bind('pal',()=>output('palette',{colors:p.colors},'colors.pal'));
    bind('img',()=>output('image',im,'picture.img'))
}

function spritePage(){
    const s=project.sprite,n=s.size,count=s.frames.length;
    $('page').innerHTML=grid(card('Frame '+(frame+1)+' / '+count+'   ·   '+n+' × '+n,canvas('pixels','square')+
        row(btn('prev','‹'),btn('next','›'),btn('play','Play'),btn('duplicate','Duplicate'),btn('delete','Delete'),num('fps','FPS',s.fps,1,60))+
        row(select('size',[8,16,32,64],n),btn('new','New frame set'),btn('import','Import sheet…'))),
        card('Ink  /  '+pen,swatches())+
        card('Descriptor',row(num('hotX','Hot X',s.hotX,0,n-1),num('hotY','Hot Y',s.hotY,0,n-1),num('key','Key',s.key,0,255))+
        row(num('x','X',s.x,-32768,32767),num('y','Y',s.y,-32768,32767),num('priority','Priority',s.priority,0,15))+
        row(num('offset','VRAM offset',s.offset,0,1048575))+
        '<p>Positions and offsets are decimal. The hotspot is subtracted from X and Y. Paint with the key to erase.</p>'+
        row(btn('art','Export .art','primary'),btn('sprite','Export .sprite'))));
    function draw(i=frame){raster('pixels',n,n,s.frames[i],s.key)}
    draw();pick();
    paint('pixels',n,n,(x,y)=>{stopPlayback();$('play').textContent='Play';s.frames[frame][y*n+x]=pen},draw);
    editNumbers(s,['hotX','hotY','x','y','key','priority','offset','fps']);
    bind('prev',()=>{frame=(frame+count-1)%count;render()});
    bind('next',()=>{frame=(frame+1)%count;render()});
    $('duplicate').disabled=count>=64;$('delete').disabled=count===1;
    bind('duplicate',()=>change(()=>{s.frames.splice(frame+1,0,s.frames[frame].slice());frame++}));
    bind('delete',()=>change(()=>{s.frames.splice(frame,1);frame=Math.max(0,frame-1)}));
    bind('play',()=>{
        if(playing){render();return}
        let i=frame;$('play').textContent='Stop';playing=setInterval(()=>draw(i=(i+1)%count),1000/s.fps)
    });
    for(const id of ['new','import'])bind(id,async()=>{
        const size=+$('size').value;
        const im=id==='new'?null:await sdk('image',{palette:project.colors});
        if(id==='import'&&!im)return;
        const frames=im?split(im,size):[Array(size*size).fill(s.key)];
        if(frames.length>64)throw Error('At most 64 frames per sheet.');
        change(()=>{Object.assign(s,{size,frames,hotX:0,hotY:0});frame=0})
    });
    for(const kind of ['art','sprite'])bind(kind,()=>output(kind,s,'frames.'+kind))
}
function mapPage(){
    const m=project.map,n=m.size,w=n*m.width,h=n*m.height;
    $('page').innerHTML=card('Map  /  24 × 16 tiles',row(btn('back','Layer 1',plane===0?'on':''),btn('front','Layer 2',plane===1?'on':''),
        check('solo','Solo',solo),num('sx','Scroll X',sx,0,23),num('sy','Y',sy,0,15),check('flips','Merge flips',m.flips)))+
        grid(card('Paint  /  '+w+' × '+h,canvas('board')+'<p>Drag to stamp tiles. Index 0 is transparent on the upper layer. Scroll wraps the preview in whole tiles.</p>'),
        card('Atlas  /  tile '+tile,canvas('atlas')+row(select('size',[8,16],n),btn('import','Import sheet…'))+
        '<p>Import replaces both maps. The first layer repeats the atlas. The second starts clear. A blank tile is added if needed.</p>')+
        card('Deduplicated output',row(btn('tiles','Atlas','primary'),btn('map0','Map 1'),btn('map1','Map 2'))+
        '<p>Export all three after editing. Both maps reference the same compact atlas.</p>'));
    const cols=Math.min(Math.max(8,Math.ceil(Math.sqrt(m.atlas.length))),m.atlas.length),rows=Math.ceil(m.atlas.length/cols),a=[];
    for(let y=0;y<rows*n;y++)for(let x=0;x<cols*n;x++)a.push(m.atlas[Math.floor(y/n)*cols+Math.floor(x/n)]?.[(y%n)*n+x%n]||0);
    raster('atlas',cols*n,rows*n,a);
    const g=$('atlas').getContext('2d');g.strokeStyle='#64ebbd';g.strokeRect(tile%cols*n+.5,Math.floor(tile/cols)*n+.5,n-1,n-1);
    $('atlas').onclick=e=>{const [x,y]=point(e,$('atlas'),cols,rows);if(y*cols+x<m.atlas.length){tile=y*cols+x;render()}};
    const cell=(x,y)=>((y+sy)%16)*24+(x+sx)%24;
    function draw(){
        const data=[];
        for(let y=0;y<h;y++)for(let x=0;x<w;x++){
            const i=cell(Math.floor(x/n),Math.floor(y/n)),j=y%n*n+x%n;
            const at=k=>m.atlas[m.planes[k][i]][j];
            data.push(solo?at(plane):at(1)||at(0))
        }
        raster('board',w,h,data)
    }
    draw();paint('board',24,16,(x,y)=>m.planes[plane][cell(x,y)]=tile,draw);
    bind('back',()=>{plane=0;render()});bind('front',()=>{plane=1;render()});
    bind('solo',()=>{solo=!solo;draw()});
    for(const id of ['sx','sy'])bind(id,()=>{sx=value('sx');sy=value('sy');draw()},'onchange');
    bind('flips',()=>change(()=>m.flips=!m.flips));
    bind('import',async()=>{
        const im=await sdk('image',{palette:project.colors});
        if(im){const next=newMap(im,+$('size').value);change(()=>{project.map=next;resetSelection()})}
    });
    for(const id of ['tiles','map0','map1'])bind(id,()=>output(id,m,id==='tiles'?'atlas.tiles':id+'.map'))
}
function lutPage(){
    const p=project,idx=ls*256+ld;
    const chip=i=>`<span class="mono" style="padding:9px;background:${css(p.colors[i])};text-shadow:0 1px 3px black">${i}</span>`;
    $('page').innerHTML=grid(card('Lookup SRAM  /  source ↓  destination →',canvas('table','square')+
        '<p>Click a cell to inspect its blend. Each row contains the 256 results for one source index.</p>'),
        card('Generate table',row(select('op',['source','destination','xor','add','multiply','alpha'],'alpha'),check('colors','RGB565 arithmetic',true))+
        row(num('alpha','Source %',50,0,100),check('key','Source 0 passes through',true))+
        row(btn('generate','Generate','primary'),btn('import','Open .lut…'))+
        '<p>Alpha always uses the palette. Add and multiply also support index arithmetic. Regenerate after changing palette colors.</p>')+
        card('Blend  /  offset '+hex(idx),row(num('src','Source',ls,0,255),num('dst','Destination',ld,0,255))+
        row(chip(ls),' + ',chip(ld),' → ',chip(p.lut[idx]))+row(num('out','Result',p.lut[idx],0,255),btn('apply','Set cell'))+
        row(btn('export','Export .lut','primary'))),'equal');
    raster('table',256,256,p.lut);
    $('table').onclick=e=>{[ld,ls]=point(e,$('table'),256,256);lutPage()};
    for(const id of ['src','dst'])bind(id,()=>{ls=value('src');ld=value('dst');lutPage()},'onchange');
    bind('apply',()=>{const v=value('out');change(()=>p.lut[idx]=v)});
    bind('generate',async()=>{
        const op=$('op').value;
        const colors=op==='alpha'||(['multiply','add'].includes(op)&&$('colors').checked)?p.colors:null;
        note('Generating 65,536 entries…');
        const lut=await sdk('generate',{op,colors,alpha:value('alpha'),key:$('key').checked?0:null});
        change(()=>p.lut=lut)
    });
    bind('import',async()=>{const lut=await sdk('lut');if(lut)change(()=>p.lut=lut)});
    bind('export',()=>output('lut',{values:p.lut},'combine.lut'))
}
function pcmPage(){
    const a=project.audio,len=a.pcm.length;
    $('page').innerHTML=card('Signed mono  /  22,050 Hz',canvas('wave')+row(
        btn('play','Play region','primary'),btn('stop','Stop'),check('loop','Loop',a.loop),
        num('start','Start',a.start,0,a.end-1),num('end','End',a.end,a.start+1,len),btn('crop','Crop'),btn('all','Select all'))+
        '<p>Drag on the waveform to set the region. End is exclusive. Crop keeps that region and resets both markers.</p>')+
        grid(card('ARAM  /  '+len.toLocaleString()+' of 131,072 bytes',`<progress value="${len}" max="131072"></progress><p>${(len/22050).toFixed(3)} seconds total · ${a.end-a.start} frames selected</p>`),
        card('Whole clip',row(btn('import','Import…'),btn('pcm','Export .pcm'),btn('wav','Export WAV'))+
        '<p>WAV, AIFF, native .pcm or CloverSampler disk. Import converts to Clover’s sample rate. Save Project retains the loop markers.</p>'),'equal');
    const c=$('wave');c.width=1200;c.height=300;
    const g=c.getContext('2d'),signed=i=>(a.pcm[i]<<24)>>24;
    function draw(b,e){
        g.fillStyle='#11131a';g.fillRect(0,0,1200,300);
        g.fillStyle='#203939';g.fillRect(b*1200/len,0,(e-b)*1200/len,300);
        for(let x=0;x<1200;x++){
            let lo=128,hi=-128;
            for(let i=Math.floor(len*x/1200);i<len*(x+1)/1200;i++){lo=Math.min(lo,signed(i));hi=Math.max(hi,signed(i))}
            g.fillStyle=x*len/1200>=b&&x*len/1200<e?'#64ebbd':'#848da2';g.fillRect(x,150-hi,1,hi-lo+1)
        }
    }
    draw(a.start,a.end);
    let first=null;
    c.onpointerdown=e=>{c.setPointerCapture(e.pointerId);first=point(e,c,len,1)[0]};
    c.onpointermove=e=>{if(first!==null){let i=point(e,c,len,1)[0];draw(Math.min(i,first),Math.max(i,first)+1)}};
    c.onpointerup=e=>{if(first!==null){let i=point(e,c,len,1)[0];change(()=>{a.start=Math.min(first,i);a.end=Math.max(first,i)+1})}};
    editNumbers(a,['start','end']);
    bind('loop',()=>change(()=>a.loop=!a.loop));
    bind('crop',()=>change(()=>{a.pcm=a.pcm.slice(a.start,a.end);a.start=0;a.end=a.pcm.length}));
    bind('all',()=>change(()=>{a.start=0;a.end=len}));
    bind('stop',stopPlayback);
    bind('play',()=>{
        stopPlayback();context??=new AudioContext();context.resume();
        const buffer=context.createBuffer(1,a.end-a.start,22050),values=buffer.getChannelData(0);
        for(let i=0;i<values.length;i++)values[i]=signed(a.start+i)/128;
        source=context.createBufferSource();source.buffer=buffer;source.loop=a.loop;source.connect(context.destination);source.start()
    });
    bind('import',async()=>{const pcm=await sdk('pcm');if(pcm)change(()=>project.audio={pcm,start:0,end:pcm.length,loop:false})});
    for(const k of ['pcm','wav'])bind(k,()=>output(k,{pcm:a.pcm},'sample.'+k))
}

function table(headers,rows){
    return '<table><thead><tr>'+headers.map(x=>'<th>'+x+'</th>').join('')+'</tr></thead><tbody>'+
        rows.map((r,i)=>`<tr data-file="${i}">${r.map(x=>'<td>'+esc(x)+'</td>').join('')}</tr>`).join('')+'</tbody></table>'
}
function setDisk(d){
    disk=d;symbols={};state=profile=null;fileIndex=0;target='0';
}
async function openDisk(){
    const d=await sdk('openDisk',{prompt:'Choose a FuryDisk image. The debugger will reset.'});
    if(d){setDisk(d);render()}
}
function diskPage(){
    const r=disk.rows[fileIndex];
    $('page').innerHTML=card('FuryDisk 32  /  '+esc(disk.name),row(btn('mount','Open disk…','primary'),btn('checkDisk','Verify'),btn('debug','Debug'),btn('budget','Budget'),
        `<span class="accent">${disk.editable?'Flat SDK image':'FuryFS tree'} · ${disk.rows.length} entries</span>`)+
        '<p>Select a record to inspect or extract it. First sector and chain length are derived from the allocation table.</p>'+
        table(['Name','Bytes','First LBA','Clusters','Flags'],disk.rows.map(e=>[e.name,e.bytes,60+4*e.clusters[0],e.clusters.length,
            (e.flags&1?'DIR ':'')+(e.flags&2?'RO ':'')+(e.flags&4?'HIDDEN':'')||'—'])))+
        grid(card('Selection',r?`<pre>${esc(r.name)}\nCluster chain   ${r.clusters.slice(0,12).join(' → ')}${r.clusters.length>12?' …':''}\nTimestamp       ${r.timestamp} s since 1992</pre>`+btn('extract','Extract…'):'<p>Empty volume</p>'),
        card('New disk copy',row(field('name','Name','ART.BIN'),btn('add','Add file…'))+
        row(btn('boot','Replace BOOT.EXE…'))+'<p>Flat SDK images only. Reopen the new copy to continue editing. Check any fixed LBAs expected by the new executable.</p>'),'equal');
    document.querySelectorAll('tr[data-file]').forEach(el=>{
        el.classList.toggle('chosen',+el.dataset.file===fileIndex);
        el.onclick=()=>{fileIndex=+el.dataset.file;diskPage()}
    });
    bind('mount',openDisk);bind('debug',()=>selectTool(6));bind('budget',()=>selectTool(7));
    bind('checkDisk',async()=>{await sdk('verify');note('Verified allocation chains, directory records and any root BOOT.EXE.')});
    if(r){
        $('extract').disabled=!!(r.flags&1);
        bind('extract',async()=>{const out=await sdk('extract',{name:r.name,filename:r.name.split('/').pop()});if(out)note('Extracted '+out.name)})
    }
    for(const op of ['add','boot']){
        $(op).disabled=!disk.editable;
        bind(op,async()=>{
            const result=await sdk(op,{name:$('name').value,filename:'Edited.f32',
                prompt:op==='boot'?'Choose a packed FM16 .exe':'Choose a resource to add'});
            if(result)note('Saved '+result.name+'. Open that copy to inspect changes.')
        })
    }
}
function controls(){
    return row(btn('mount','Open disk…'),btn('reset','Reset'),num('ticks','Ticks',ticks,1,100000000),
        btn('run','Run'),btn('profile','Profile','primary'),`<span class="accent mono">${state?state.ticks.toLocaleString()+' ticks':'Ready'}</span>`)
}
async function advance(command){
    if($('ticks'))ticks=value('ticks');
    if($('addr')){
        const input=$('addr').value.trim();
        if(!/^(0x)?[0-9a-f]{1,6}$/i.test(input))throw Error('Enter a hexadecimal memory address');
        addr=parseInt(input,16);target=$('target').value.trim();core=+$('core').value
    }
    let data;
    try{data=await sdk('debug',{command,ticks,core,addr,target})}
    catch(e){if($('addr'))addr=state?.memory.address??0x100000;throw e}
    state=data;
    if(data.profile)profile=data.profile;
    if(command==='reset')profile=null;
    if(command==='profile')tool=7;
    render();note(disk.name+'  ·  '+data.reason+'  ·  '+data.ticks.toLocaleString()+' master ticks')
}
function bindControls(){
    bind('mount',openDisk);
    for(const op of ['reset','run','profile','state','step','until'])if($(op))bind(op,()=>advance(op))
}
function cpuPage(){
    let html=card('Execution  /  '+esc(disk.name),controls()+row('Core',select('core',[0,1],core),btn('step','Step'),
        btn('symbols','Load .map…'),field('target','PC or symbol',target),btn('until','Run until'),field('addr','Memory',hex(addr,6)),btn('state','Inspect')));
    if(state){
        const {dma,cpu,video,audio,disk:d,memory}=state;
        const cores=cpu.map((c,k)=>{
            const sym=Object.keys(symbols).find(s=>symbols[s]===c.pc);
            const regs=c.regs.map((v,i)=>'R'+('0'+i).slice(-2)+' '+hex(v)+(i%4===3?'\n':'  ')).join('');
            return card('Core '+k+'  /  '+(c.blocked?'Waiting':['Halted','Fetch','Extension','Execute','Bus','Vector low','Vector high'][c.stage]),
                `<pre><span class="accent">PC ${hex(c.pc,6)}  ${esc(sym||'')}   IR ${hex(c.ir)} ${state.ops[c.ir>>10]||'?'}</span>\nFlags ${hex(c.flags)}  Mask ${hex(c.mask)}  IRQ ${hex(c.pending)}\nFault ${c.fault}   FIFO ${c.outgoing.length}/32   Retired ${c.retired}\n\n${regs}</pre>`)
        });
        const mem=Array.from({length:8},(_,i)=>hex(memory.address+i*16,6)+'   '+memory.bytes.slice(i*16,i*16+16).map(b=>hex(b,2)).join(' ')).join('\n');
        html+=grid(...cores,'equal')+card('Memory  /  128 bytes',`<pre>${mem}</pre>`)+
            card('Hardware',`<pre>Prism   MODE ${video.mode}   FRONT ${hex(video.front,6)}   GPU ${video.gpu}   ERR ${video.error}
Clover  PLAY ${audio.play}   Samples ${audio.samples}   ERR ${audio.error}
Disk    LBA ${d.lba}    ${d.busy?'Busy':'Idle'}    ERR ${d.error}</pre>`+
            table(['DMA','Source','Destination','Left','Status','Error'],dma.map((v,i)=>[i,hex(v.src,6),hex(v.dst,6),v.left,v.status,v.error])))
    }else html+=card('Start a session','<p>Choose Inspect to see reset state, or Run until with PC 0 to stop at the usual application entry. Set Ticks to 50000000 for a cold boot. The selected disk is mounted read-only.</p>');
    $('page').innerHTML=html;bindControls();
    bind('symbols',async()=>{const s=await sdk('symbols');if(s){symbols=s;cpuPage();note('Loaded '+Object.keys(s).length+' symbols. Type a symbol name in the PC field.')}});
    $('target').setAttribute('list','labels');
    $('target').insertAdjacentHTML('afterend','<datalist id="labels">'+Object.keys(symbols).map(s=>`<option value="${esc(s)}"></option>`).join('')+'</datalist>')
}
function profilePage(){
    const budget=Object.entries(disk.capacity).map(([name,max])=>{
        const used=disk.segments.filter(s=>s.region===name).reduce((a,s)=>a+s.bytes,0);
        return `<p>${name}   ·   ${used.toLocaleString()} / ${max.toLocaleString()} bytes</p><progress max="${max}" value="${used}"></progress>`
    }).join('');
    let report='<p>Run through boot, then profile one frame (400,000 ticks). Each measurement advances the same session as CPU &amp; Memory.</p>';
    if(profile){
        const p=profile;
        report=`<p>${p.duration.toLocaleString()} ticks ending at ${p.ticks.toLocaleString()}  ·  ${p.samples} audio frames</p>`+
            table(['Core','Retired','Blocked','Bus','Full FIFO'],p.cpu.map((c,i)=>[i,c.retired,c.blocked_ticks,c.bus_ticks,c.full_pipe_ticks]))+
            `<pre>Disk busy   ${p.disk_busy_ticks}\nGPU busy    ${p.gpu_busy_ticks}\nDMA 0–3     ${p.dma_busy_ticks.join(' / ')}</pre>`
    }
    const buses=['PRAM','DRAM','VRAM','ARAM','LUT','ROM','FuryLink','FuryDisk','Prism ports','Clover ports'];
    $('page').innerHTML=card('Session  /  '+esc(disk.name),controls())+
        grid(card('BOOT.EXE  /  resident bytes',disk.segments.length?budget:'<p>No root boot executable.</p>'),
        card('Last profile',report+btn('cpu','CPU & memory')),'equal')+
        (profile?card('Controller activity',table(['Bus','Requests','Grants','Reserved ticks'],profile.buses.map((b,i)=>[buses[i],b.requests,b.grants,b.reserved_ticks]))):'');
    bindControls();bind('cpu',()=>selectTool(6))
}
document.querySelectorAll('[data-tool]').forEach(el=>el.onclick=()=>selectTool(+el.dataset.tool));
bind('undo',()=>restore(past,future));bind('redo',()=>restore(future,past));
bind('save',async()=>{if(await output('project',project,'Artwork.json')){saved=JSON.stringify(project);mark()}});
bind('open',async()=>{
    const next=await sdk('project',{prompt:'Open a FuryStudio artwork JSON project'});
    if(next){validate(next);remember();project=next;saved=JSON.stringify(project);resetSelection();mark();render();note('Opened project. Undo restores your previous artwork.')}
});
async function start(){
    let testing=false;
    try{
        const initial=await bridge({action:'ready'});testing=initial===-1;
        tool=testing?0:initial;
        const demo=await sdk('demo');setDisk(demo.disk);symbols=demo.symbols;
        const {palette,...image}=demo.image;
        install({version:1,colors:demo.paintColors,image,locks:[],
            sprite:{frames:split(demo.sprite,32),size:32,offset:2104,x:88,y:116,hotX:0,hotY:0,priority:1,key:0,fps:8},
            audio:{pcm:demo.pcm,start:0,end:demo.pcm.length,loop:false},map:newMap(demo.tiles,8),
            lut:Array.from({length:65536},(_,i)=>(i>>8)^(i&255))});
        if(testing){
            for(let i=0;i<9;i++)selectTool(i);
            $('blank').click();
            flood(project.image,0,0,35);
            if(project.image.pixels.some(c=>c!==35))throw Error('Paint fill');
            $('undo').click();
            selectTool(1);$('duplicate').click();
            if(project.sprite.frames.length!==2)throw Error('Duplicate frame');
            $('undo').click();
            if(project.sprite.frames.length!==1)throw Error('Undo');
            selectTool(0);$('lock').click();
            if(!project.locks.includes(pen))throw Error('Lock palette');
            $('undo').click();
            selectTool(3);$('out').value=253;$('apply').click();
            if(project.lut[ls*256+ld]!==253)throw Error('Write LUT cell');
            $('undo').click();
            selectTool(4);$('end').value=300;$('end').dispatchEvent(new Event('change'));$('crop').click();
            if(project.audio.pcm.length!==300)throw Error('Crop clip');
            $('undo').click();$('undo').click();
            validate(JSON.parse(JSON.stringify(project)));
            if(dirty)throw Error('Restore example');
            future=[];mark();
            selectTool(6);$('ticks').value=60000000;$('target').value='FRAME';await advance('until');
            if(state.cpu[0].pc!==symbols.FRAME)throw Error('Symbol stop');
            $('ticks').value=400000;await advance('profile');
            if(!profile.cpu[0].retired)throw Error('Empty profile');
            for(let i=0;i<9;i++){
                selectTool(i);
                await bridge({action:'capture',index:i})
            }
            await bridge({action:'tested',result:'ok'})
        }
    }catch(error){fail(error);if(testing)await bridge({action:'tested',result:String(error)+' '+error.stack})}
}
function flood({pixels:p,width:w,height:h},x,y,color){
    const seed=x+y*w,old=p[seed];
    if(old===color)return;
    const todo=[];
    function push(i){if(p[i]===old){p[i]=color;todo.push(i)}}
    push(seed);
    while(todo.length){
        const i=todo.pop();
        if(i%w)push(i-1);
        if(i%w<w-1)push(i+1);
        if(i>=w)push(i-w);
        if(i<w*(h-1))push(i+w)
    }
}
let brush='Pencil';
function paintPage(){
    const im=project.image,{width:w,height:h,pixels:p}=im;
    $('page').innerHTML=grid(card(w+' × '+h+'  /  indexed color',row(
        select('brush',['Pencil','Line','Box','Fill','Pick'],brush),
        btn('clearArt','Fill all'),btn('blank','New 320 × 200'))+
        canvas('art')+'<p>Drag to draw. Right-click to sample. Use Palette to import a picture or adjust colors.</p>'+
        row(btn('raw','Export .img'),btn('colors','Export .pal')))+
        card('FuryOS',row(btn('paintOpen','Import disk…'),btn('paintSave','New boot disk…','primary'))+
        '<p>Transfer a canvas up to 640 × 400 and its shared palette.</p>'+
        check('suite','Include Studio frames, map and LUT',false)+
        '<p>Studio uses four 16 × 16 frames as tiles and the top left 12 × 12 of Layer 1. Import replaces those tools.</p>'),
        card('Ink  /  '+pen+'  ·  '+hex(project.colors[pen]),swatches()));
    pick();
    bind('brush',()=>brush=$('brush').value,'onchange');
    bind('blank',()=>change(()=>project.image={width:320,height:200,pixels:Array(64000).fill(0)}));
    bind('clearArt',()=>change(()=>p.fill(pen)));
    bind('raw',()=>output('image',im,'CANVAS.IMG'));
    bind('colors',()=>output('palette',{colors:project.colors},'ART.PAL'));
    bind('paintSave',()=>{
        if(w>640||h>400)throw Error('The native canvas can be up to 640 × 400.');
        const data={width:w,height:h,pixels:p,colors:project.colors};
        if($('suite').checked){
            const {sprite,map,lut}=project;
            if(sprite.size!==16||sprite.frames.length!==4)throw Error('Use exactly four 16 × 16 sprite frames.');
            const cells=Array.from({length:144},(_,i)=>map.planes[0][Math.floor(i/12)*24+i%12]);
            if(cells.some(i=>i>=4))throw Error('Use only tile numbers 0 to 3 in the 12 × 12 region.');
            Object.assign(data,{frames:sprite.frames,cells,lut})
        }
        return output('paintdisk',data,'PrismPaint.f32')
    });
    bind('paintOpen',async()=>{
        const data=await sdk('painting',{suite:$('suite').checked,prompt:'Import artwork from a PrismPaint disk'});
        if(data)change(()=>{
            const {palette,frames,cells,lut,...image}=data;
            project.image=image;project.colors=palette;project.locks=[];
            if(frames){
                Object.assign(project.sprite,{size:16,frames,hotX:0,hotY:0,fps:8});
                project.map=newMap({width:16,height:64,pixels:frames.flat()},16);
                project.map.planes[0].fill(0);
                cells.forEach((v,i)=>project.map.planes[0][Math.floor(i/12)*24+i%12]=v);
                project.lut=lut;
                resetSelection()
            }
        })
    });
    const el=$('art'),draw=()=>raster('art',w,h,p);
    let base,last;
    draw();
    el.oncontextmenu=e=>e.preventDefault();
    el.onpointerdown=e=>{
        if(working||!e.isPrimary)return;
        const [x,y]=point(e,el,w,h);
        if(e.button===2||brush==='Pick'){pen=p[y*w+x];render();return}
        if(brush==='Fill'){change(()=>flood(im,x,y,pen));return}
        remember();el.setPointerCapture(e.pointerId);
        last=[x,y];base=p.slice();el.onpointermove(e)
    };
    el.onpointermove=e=>{
        if(!last||!e.isPrimary)return;
        const [x,y]=point(e,el,w,h),[a,b]=last,n=Math.max(1,Math.abs(x-a),Math.abs(y-b));
        if(brush!=='Pencil')for(let i=0;i<p.length;i++)p[i]=base[i];
        for(let i=0;i<=n;i++){
            const u=Math.round(a+(x-a)*i/n),v=Math.round(b+(y-b)*i/n);
            if(brush==='Box')p[y*w+u]=p[b*w+u]=p[v*w+a]=p[v*w+x]=pen;
            else p[v*w+u]=pen
        }
        if(brush==='Pencil')last=[x,y];
        draw()
    };
    el.onlostpointercapture=el.onpointercancel=()=>{if(last){last=null;mark()}};
}

start();
