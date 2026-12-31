'use strict';
// Check control IDs, proxy types, drawable references and authored rectangles
// without spawning the client. Only the DBPF index and selected SPUI metadata
// are consumed. The optional text check also reads CSS and TTF metrics.
// No game art, bitmaps, fonts or layouts are written to disk.
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const game = 'C:\\SteamLibrary\\steamapps\\common\\spore';
const project = path.join(game, 'SporeContinuum');
assert.equal(__dirname, path.join(project, 'tests'));
function local(name) {
    const absolute = path.resolve(game, name);
    assert.ok(absolute.startsWith(game + '\\'));
    let here = 'C:\\';
    for (const part of absolute.slice(3).split('\\')) {
        here = path.join(here, part);
        assert.ok(!fs.lstatSync(here).isSymbolicLink());
    }
    return absolute;
}
const definition = fs.readFileSync(local('SporeContinuum\\src\\shared\\Mission.h'), 'utf8');
const readNumber = name => parseInt(definition.match(new RegExp('\\b' + name + '=(0x[0-9a-f]+)', 'i'))[1], 16);
const cardNames = ['ClgMissionCard','CrgMissionCard','TrgMissionCard','CvgMissionCard','SpgMissionCard'];
const controls = ['Head','Plate','Caption','Detail'].map(readNumber);
const specs = definition.split('\n').filter(l=>l.trim().startsWith('{0x')).map(line=>line.match(/0x[0-9a-f]+|-?\d+/gi).map(Number));
const hash = label => Array.from(label.toLowerCase()).reduce((v,ch) => (Math.imul(v,16777619) ^ ch.charCodeAt(0))>>>0,2166136261);
assert.equal(specs.length, cardNames.length);
const wanted = new Set([0x06b5d940]);
for (const [i,spec] of specs.entries()) {
    assert.equal(spec.length, 17);
    assert.equal(spec[0], hash(cardNames[i]));
    wanted.add(spec[0]);
}
function unpack(src, length) {
    if (src.length === length) return src;
    assert.ok(length < 1024*1024);
    const out=Buffer.alloc(length);
    let at = (src[0]&128)?6:5, filled = 0;
    function literal(n) {
        assert.ok(at+n<=src.length && filled+n<=length);
        src.copy(out,filled,at,at+n);filled+=n;at+=n;
    }
    while(at<src.length) {
        const c=src[at++];let back,count;
        if(c<128) {
            back=((c&96)<<3)+src[at++]+1;count=((c&28)>>2)+3;literal(c&3);
        } else if(c<192) {
            const a=src[at++];back=((a&63)<<8)+src[at++]+1;count=(c&63)+4;literal(a>>>6);
        } else if(c<224) {
            back=((c&16)<<12)+(src[at++]<<8)+src[at++]+1;
            count=((c&12)<<6)+src[at++]+5;literal(c&3);
        } else if(c<252){literal(((c&31)<<2)+4);continue;}
        else{literal(c&3);break;}
        assert.ok(filled>=back && filled+count<=length);
        while(count-->0){out[filled]=out[filled-back];filled++;}
    }
    assert.equal(filled,length);return out;
}
// Read only Unicode mapping and horizontal advances, never outlines.
// A format-4 table covers the characters used in this interface.
function fontAdvance(buf){
    const u=i=>buf.readUInt16BE(i), r=i=>buf.readUInt32BE(i), tabs={};
    assert.equal(r(0),0x10000);
    for(let i=12;i<12+16*u(4);i+=16){
        const tag=buf.toString('ascii',i,i+4);
        if(['head','maxp','hhea','hmtx','cmap'].includes(tag)){
            tabs[tag]=r(i+8);assert.ok(tabs[tag]+r(i+12)<=buf.length);
        }
    }
    const units=u(tabs.head+18), horizontal=u(tabs.hhea+34), count=u(tabs.maxp+4),start=tabs.cmap;
    assert.ok(units>0 && horizontal>0 && count>=horizontal);
    let cmap;
    for(let i=0;i<u(start+2);++i){
        const at=start+4+i*8, sub=start+r(at+4);
        if((u(at)===0 || (u(at)===3 && u(at+2)===1)) && u(sub)===4)cmap=sub;
    }
    assert.ok(cmap);
    const n=u(cmap+6)/2, end=cmap+14, begin=end+n*2+2,delta=begin+n*2,offset=delta+n*2;
    return function advance(code){
        if(code<0 || code>=65535)return null;
        let lo=0,hi=n-1;
        while(lo<hi){
            const middle=(lo+hi)>>1;
            if(u(end+2*middle)<code)lo=middle+1;else hi=middle;
        }
        const i=lo*2;
        if(code<u(begin+i) || code>u(end+i))return null;
        const skip=u(offset+i);
        const first=skip?u(offset+i+skip+2*(code-u(begin+i))):code;
        const glyph=first?(first+u(delta+i))&65535:0;
        if(!glyph)return null;
        assert.ok(glyph<count);
        return u(tabs.hmtx+4*Math.min(glyph,horizontal-1))/units;
    };
}
// Read the layout IDs and the inherited font settings directly from the
// installed stylesheets. The Russian override changes some other styles.
const styles=new Map();
let metric, fonts=0;
function readStyles(css){
    const rules=css.toString('utf8').replace(/\/\/[^\n]*/g,'');
    for(const m of rules.matchAll(/\b(\w+)\((0x[0-9a-f]+)\)\s*(?:\:\s*(\w+))?\s*\{([^}]*)\}/gi)){
        if(!['DefaultStyle','DefaultStyleCentered','ButtonCaption','MediumGoalCardSmallText'].includes(m[1]))continue;
        const attrs={};
        for(const entry of m[4].matchAll(/([\w-]+)\s*:\s*([^;]+);/g))attrs[entry[1]]=entry[2].trim().replace(/"/g,'');
        styles.set(m[1],{base:m[3],key:Number(m[2]),attrs});
    }
}
function style(name,depth=0){
    const value=styles.get(name);
    assert.ok(value && depth<4);
    return {...(value.base?style(value.base,depth+1):{}),...value.attrs};
}
function measure(){
    assert.ok(fonts && metric);
    const card=style('MediumGoalCardSmallText'),button=style('ButtonCaption');
    assert.equal(styles.get('MediumGoalCardSmallText').key,0x05e8f5eb);
    assert.equal(styles.get('ButtonCaption').key,0xaf14b67e);
    assert.equal(card['font-family'],'Trebuchet EA');
    assert.equal(button['font-family'],'Trebuchet EA');
    assert.equal(card['font-size'],'9px');assert.equal(button['font-size'],'10px');
    const sizeCard=parseInt(card['font-size']),sizeButton=parseInt(button['font-size']);
    let blocks=0,count=0,labels=0,compressed=0,cards=0;
    const unknown=new Set(),chars=new Map(),overflow=[];
    function checkText(text,pixels,room,where){
        let size=0;
        for(const c of text){
            if(!chars.has(c))chars.set(c,metric(c.codePointAt(0)));
            const n=chars.get(c);
            if(n===null){unknown.add(c);continue;}
            size+=n*pixels;
        }
        ++count;
        if(size>room)overflow.push({where,room,size:Math.ceil(size),text});
        if(size*4/3>room)++compressed;
    }
    function lines(input){
        const file=local('SporeContinuum\\.lab\\quality\\'+input);
        return fs.readFileSync(file,'utf8').trimEnd().split(/\r?\n/);
    }
    for(const base of ['models.tsv','game-panels.tsv']){
        let panel=null;
        for(const line of lines(base)){
            const fields=line.split('\t');
            if(fields[0]==='#'){panel=fields[1];++blocks;continue;}
            assert.ok(panel);assert.equal(fields.length,11);
            checkText(fields[9],sizeButton,Number(fields[3])-(Number(fields[0])?14:4),panel);
            ++labels;
        }
        for(const line of lines(base+'.cards')){
            ++cards;
            const [stage,title,top,bottom]=line.split('\t');
            const spec=specs[Number(stage)];
            checkText(title,sizeCard,spec[11]-4,cardNames[Number(stage)]);
            checkText(top,sizeCard,spec[15]-4,cardNames[Number(stage)]);
            checkText(bottom,sizeCard,spec[15]-4,cardNames[Number(stage)]);
        }
    }
    const mainCount=count;
    const village=lines('village-ui.tsv');
    assert.ok(village.length>2000);
    for(const line of village){
        const fields=line.split('\t');
        assert.equal(fields.length,6);
        checkText(fields[5],sizeButton,Number(fields[4])-(Number(fields[3])?14:4),'Village '+fields.slice(0,3).join('/'));
    }
    console.log('Village:',village.length,'additional entries including wide player names and notification variants');
    console.log('Trebuchet EA, 9px / 10px:',blocks,'panels,',labels,'labels and commands,',cards,'cards,',mainCount,'strings,',chars.size,'characters');
    console.log('Outside primary font:',Array.from(unknown).join('') || 'none','| overflow:',overflow.length,'| extra 33% stress:',compressed);
    if(overflow.length)console.log(overflow.slice(0,4));
    assert.equal(unknown.size,0);
    assert.equal(overflow.length,0);
    assert.ok(blocks>2000 && cards>700);
    console.log('Sum of installed advances only. Excludes engine line breaking, rendering, kerning and display scale.');
}

function inspect(file) {
    const fd = fs.openSync(local(file),'r');
    try {
        const read=(offset,size)=>{
            assert.ok(size>=0 && size<48*1024*1024);
            const buf=Buffer.alloc(size);
            assert.equal(fs.readSync(fd,buf,0,size,offset),size);
            return buf;
        };
        const head=read(0,96);
        assert.equal(head.toString('ascii',0,4),'DBPF');
        const total=head.readUInt32LE(36), index=read(head.readUInt32LE(64),head.readUInt32LE(44));
        let p=0;
        const word=()=> { p+=4;return index.readUInt32LE(p-4); };
        const flags=word(), type=flags&1?word():null, group=flags&2?word():null,high=flags&4?word():null;
        let found=0;
        for(let i=0;i<total;++i){
            const t=type??word(),g=group??word(),part=high??word(),id=word();
            const offset=word(),bytes=word() & 0x7fffffff,len=word();word();
            if(part===0 && (g===0x0248e873 || g===0x05ad83f4) && id===hash('SporeUITextStyles') && t===0x0248f226){
                readStyles(unpack(read(offset,bytes),len));continue;
            }
            if(part===0 && t===0x027c5cef && g===0x0248e873 && id===hash('TrebuchetEAbold')){
                metric=fontAdvance(unpack(read(offset,bytes),len));++fonts;continue;
            }
            if(t!==0x250fe9a2 || g!==0x40464200 || part!==0 || !wanted.has(id))continue;
            const objects = layout(unpack(read(offset,bytes),len));
            check(id,objects);matched.add(id);++found;
        }
        assert.equal(p,index.length);
        if(found)console.log(file,found,'verified templates');
    } finally { fs.closeSync(fd); }
}
// Read only indexed top-level records and the fixed-size scalar fields
// required here. Do not interpret materials, animations or image data.
function layout(b) {
    assert.equal(b.readUInt32LE(0),0xe3fe3fb8);
    assert.equal(b.readUInt16LE(4),3);
    const n=i=>b.readUInt16LE(i),base=n(6)+n(8)+n(10),count=n(12);
    const start=14+(n(6)+n(8))*12;
    const offsets=[],objects=[];
    for(let i=0;i<count;i++){
        const key=Buffer.alloc(4);
        key.writeUInt16LE(0x5ff5);key.writeUInt16LE(i+base,2);
        offsets[i]=b.indexOf(key,i?offsets[i-1]+6:start);
        assert.ok(offsets[i]>=start);
    }
    const classes=offsets[0]-count*4;
    assert.ok(classes>=start);
    for(let i=0;i<count;i++){
        const buf=b.subarray(offsets[i],offsets[i+1]??(b.length-8));
        function field(suffix,t){
            const key=Buffer.alloc(4);
            key.writeUInt32LE(0xeec1b000+suffix);
            const pos=buf.indexOf(key,6);
            if(pos===-1)return null;
            assert.equal(buf.readUInt16LE(pos+4),t);
            assert.equal(buf.readUInt16LE(pos+6),1);
            return buf.subarray(pos+8);
        }
        const obj={kind:b.readUInt32LE(classes+4*i)};
        objects[i+base]=obj;
        const id=field(1,9);
        if(!id)continue;
        obj.id=id.readUInt32LE();
        const rect=field(5,16);
        obj.rect=[0,4,8,12].map(k=>rect.readFloatLE(k));
        obj.rect[2]-=obj.rect[0];obj.rect[3]-=obj.rect[1];
        obj.drawable=field(7,19)?.readUInt16LE();
        obj.font=field(14,9)?.readUInt32LE();
        const children=buf.indexOf(Buffer.from([0x0b,0xb0,0xc1,0xee,0x13,0x00]));
        if(children>=0)obj.children=Array.from({length:buf.readUInt16LE(children+6)},(_,j)=>buf.readUInt16LE(children+8+2*j));
    }
    return objects;
}
function check(id,objects) {
    const item=key=>{
        const hits=objects.filter(o=>o.id===key);
        assert.equal(hits.length,1,'Expected control '+key.toString(16)+' in '+id.toString(16));
        return hits[0];
    };
    if(id===0x06b5d940){
        assert.equal(item(0xfffffff1).kind,0xeeefe2c3);
        assert.equal(item(0xfffffff1).font,0xaf14b67e);
        const frame=item(0x065cf488);
        assert.equal(frame.kind,0x4ec1b8d8);
        assert.deepEqual(frame.rect,[0,0,547,160]);
        assert.equal(frame.children.length,24);
        assert.equal(frame.children.filter(i=>objects[i].kind===0x6f15f51b && objects[i].font===0xaf14b67f).length,1);
        assert.ok(frame.children.some(i=>objects[i]===item(0xfffffff1)));
        assert.equal(frame.children.filter(i=>objects[i].kind===0x4ec1b8d8 && objects[i].drawable!=null).length,19);
        assert.equal(objects[item(0xfffffff1).drawable].kind,0xb03c196f);
        return;
    }
    const index=specs.findIndex(o=>o[0]===id),spec=specs[index];
    controls.forEach((key,i)=>{
        const obj=item(key);
        assert.equal(obj.kind,[0xeeefe2c3,0x4ec1b8d8,0x6f15f51b,0x6f15f51b][i]);
        assert.deepEqual(obj.rect,spec.slice(1+i*4,5+i*4),cardNames[index]+' '+key.toString(16));
        if(i<2)assert.equal(objects[obj.drawable].kind,i?0xb03c196f:0x053eb32a);
        else assert.equal(obj.font,0x05e8f5eb);
    });
    console.log(cardNames[index],id.toString(16),'4 controls, dimensions, fonts and drawable types match');
}
const matched = new Set();
for(const file of ['Data\\Spore_Graphics.package','Data\\PatchData.package','DataEP1\\Spore_EP1_Data.package'])inspect(file);
assert.deepEqual(matched,wanted);
if(process.argv.includes('--metrics')){
    inspect('Data\\Locale\\ru-ru\\UI.package');
    inspect('Data\\Locale\\en-us\\UI.package');
    measure();
}
console.log('Verified 5 stage cards and 1 dialog. Rendering inside GA is outside this check.');
