const fs = require('node:fs'), path = require('node:path'), assert = require('node:assert/strict');
const {crc32,gunzipSync}=require('node:zlib'),{createHash}=require('node:crypto');
const dir=path.resolve(process.argv[2] || path.join(__dirname,'images'));
const read=n=>fs.readFileSync(path.join(dir,n)),sha=b=>createHash('sha256').update(b).digest('hex');
function crc(b){assert.equal((~crc32(b.subarray(0,-4)))>>>0,b.readUInt32BE(b.length-4));}
function verify(n,readback){
  const image=read('rn02-split-mtd'+n+'.ubi');
  const u=readback||image;
  const file=read(n===19?'split-kernel.itb':'rn02-rom.squashfs');
  const vol=n===19?{0:['kernel',50],2:['rootfs_data',9]}:{0:['rn02_rom',128],1:['cfg',9]};
  const blocks=n===19?336:214;
  const size=131072, start=4096, vid=2048;
  const tables=[],chunks=[];
  assert.equal(u.length,image.length); assert.equal(u.length/size,vol[0][1]+2);
  assert.equal(Math.ceil(file.length/126976),vol[0][1]);
  const seq=u.readUInt32BE(24);
  for(let i=0;i<u.length;i+=size){
    const b=u.subarray(i,i+size);
    crc(b.subarray(0,64));crc(b.subarray(vid,vid+64));
    assert.equal(b.readUInt32BE(0),0x55424923);assert.equal(b.readUInt32BE(vid),0x55424921);
    assert.equal(b[4],1);assert.equal(b[vid+4],1);assert.equal(b[vid+5],1);
    assert.equal(b.readUInt32BE(16),vid);assert.equal(b.readUInt32BE(20),start);
    assert.equal(b.readUInt32BE(24),seq);
    const id=b.readUInt32BE(vid+8),index=b.readUInt32BE(vid+12);
    assert(id===0||id===0x7fffefff);
    const target=id?tables:chunks;assert.equal(index,target.length);target.push(b.subarray(start));
    assert(b.subarray(vid).equals(image.subarray(i+vid,i+size)));
  }
  assert.equal(tables.length,2);assert(tables[0].equals(tables[1]));
  for(const table of tables) for(let i=0;i<128;i++){
    const r=table.subarray(i*172,i*172+172);crc(r);
    if (!vol[i]){assert(r.subarray(0,168).every(c=>!c));continue;}
    assert.equal(r.readUInt32BE(0),vol[i][1]);assert.equal(r.readUInt32BE(4),1);
    assert.equal(r.readUInt32BE(8),0);assert.equal(r[12],1);assert.equal(r[13],0);assert.equal(r[144],i?1:0);
    assert.equal(r.toString('ascii',16,16+r.readUInt16BE(14)),vol[i][0]);
  }
  const data=Buffer.concat(chunks);
  assert(data.subarray(0,file.length).equals(file));assert(data.subarray(file.length).every(c=>c===255));
  const actual=blocks-20-4-vol[0][1];assert(actual>=9);
  console.log({mtd:n,ECandVID:u.length/size,tableCRC:256,padded_sha256:sha(data),resizedLEB:actual,readback:!!readback});
}
for(const s of read('SHA256SUMS').toString().trim().split(/\r?\n/)){
 const [expected,name]=s.split(/\s+/);assert.equal(path.basename(name),name);assert.equal(sha(read(name)),expected);
}
verify(19);verify(23);
assert.equal(read('rn02-rom.squashfs').toString('ascii',0,4),'hsqs');
const kernel=read('split-kernel.itb');
assert(kernel.includes(Buffer.from(' ubi.mtd=rootfs ubi.mtd=overlay,0,20,1 ubi.block=1,rn02_rom root=/dev/ubiblock1_0 rootfstype=squashfs')));
for(const [name,len,crcValue,rawSize] of [
  ['rn02-tx-ram.itb',30164904,0x1736461c,39323656],
  ['split-kernel.itb',6258360,0xe831e933,15075336]
]){
  const b=read(name);
  assert.equal(b.length,len);
  assert.equal(b.readUInt32BE(0),0xd00dfeed);
  assert.equal(crc32(b),crcValue);
  assert(b.includes(Buffer.from('config@mi01.2')));
  const i=b.indexOf(Buffer.from('1f8b08','hex'));
  assert(i>8);
  const arm=gunzipSync(b.subarray(i,i+b.readUInt32BE(i-8)));
  assert.equal(arm.length,rawSize);
  assert(arm.subarray(56,60).equals(Buffer.from([65,82,77,100])));
  console.log(name,b.length,crc32(b).toString(16),arm.length);
}
if (process.argv.length>3) {
  const n=Number(process.argv[3]);
  assert([19,23].includes(n));
  verify(n,fs.readFileSync(process.argv[4]));
}
console.log('RN02 split images OK');
