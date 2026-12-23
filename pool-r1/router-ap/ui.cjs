const fs=require('node:fs'),assert=require('node:assert/strict'),path=require('node:path')
const base=path.join(__dirname,'pkg')
const read=p=>fs.readFileSync(path.join(base,p),'utf8')
const entry=JSON.parse(read('usr/share/luci/menu.d/luci-app-rn02-mode.json'))['admin/network/rn02-mode']
assert.equal(entry.title,'路由/AP')
const acl=JSON.parse(read('usr/share/rpcd/acl.d/luci-app-rn02-mode.json'))[entry.depends.acl[0]]
assert.deepEqual(Object.keys(acl.write.file),['/usr/libexec/rn02-mode ap','/usr/libexec/rn02-mode router'])
const txt=read('www/luci-static/resources/view/'+entry.action.path+'.js')
const make=new Function('view','fs','ui','E',txt)
function E(tag, attrs={}, kids=[]) {return {tag,attrs,kids,addEventListener(k,v){this.attrs[k]=v}}}
let dialogs=[],actions=[],errs=[]
const api=make({extend:x=>x},{exec:async (cmd,args)=>{assert.equal(cmd,'/usr/libexec/rn02-mode');actions.push(args[0]);return {code:0,stdout:'queued\n'}}},{showModal:(t,d)=>dialogs.push({t,d}),hideModal:()=>{},addNotification:(a,s)=>errs.push(s)},E)
;(async()=>{
for (let mode of ['router','ap','to-ap','to-router','custom']) {
 let ap=mode==='ap'
 let tree=api.render({code:0,stdout:'mode='+mode+'\naddress=192.168.31.1\nrouter=192.168.31.1\nmac=example\nports=lan1 lan2 lan3'+(ap?' wan':'')+'\nproto='+(mode==='custom'?'none':ap?'dhcp':'static')+'\ndhcp='+(ap?'1':'0')+'\n'})
 assert.equal(tree.kids[0].kids[0],'路由/AP')
 let b=tree.kids.find(k=>k.tag==='button')
 if (mode.startsWith('to-')||mode==='custom') {assert(!b);continue}
 assert.equal(b.kids[0],ap?'切回路由':'切换到 AP')
 const n=actions.length;b.attrs.click()
 assert.equal(actions.length,n)
 let box=dialogs.at(-1);box.d.at(-1).kids.at(-1).attrs.click();await new Promise(r=>setImmediate(r))
 assert.equal(actions.at(-1),ap?'router':'ap')
 assert.equal(dialogs.at(-1).t,'设备即将重启')
}
assert.deepEqual(errs,[]);assert.deepEqual(actions,['ap','router'])
console.log('PASS LuCI menu, ACL, 5 display states, 2 confirmation paths, mock calls only')
})().catch(e=>{console.error(e);process.exitCode=1})
