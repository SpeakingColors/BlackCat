import json
from playwright.sync_api import sync_playwright
JS = r"""
() => {
 const win=document.querySelector('#win'); const wr=win.getBoundingClientRect(); const s=wr.width/win.offsetWidth;
 const R=(e)=>{const r=e.getBoundingClientRect();return [Math.round((r.left-wr.left)/s*10)/10,Math.round((r.top-wr.top)/s*10)/10,Math.round(r.width/s*10)/10,Math.round(r.height/s*10)/10];};
 const out={win:[win.offsetWidth,win.offsetHeight],knobs:[],segs:[],caps:[],mods:{},misc:{},texts:[]};
 document.querySelectorAll('.knob[data-key]').forEach(e=>{out.knobs.push({key:e.dataset.key,r:R(e),dial:R(e.querySelector('svg')),lb:R(e.querySelector('.lb')),rd:R(e.querySelector('.rd')),tip:e.dataset.tip,label:e.querySelector('.lb').textContent});});
 document.querySelectorAll('.seg[data-key]').forEach(e=>{out.segs.push({key:e.dataset.key,r:R(e),tip:e.dataset.tip,labels:[...e.querySelectorAll('button')].map(b=>b.textContent)});});
 document.querySelectorAll('.cap').forEach(e=>out.caps.push({t:e.textContent,r:R(e)}));
 ['#mTube','#mEq','#mid','#tscope','#escope','#mIn','#mOut','#ledT','#ledE','#ordchip','#ordhint','#tv','#tn','#msbox','#turbo','#logo','#pprev','#pnext','#pname','.cheek.l','.cheek.r'].forEach(q=>{const e=document.querySelector(q); if(e) out.misc[q]=R(e);});
 document.querySelectorAll('.hb').forEach(e=>out.texts.push({t:e.textContent,r:R(e),cls:e.className}));
 document.querySelectorAll('.grip').forEach((e,i)=>out.misc['grip'+i]=R(e));
 document.querySelectorAll('h1,h2,.sub,.stg,.ttl').forEach(e=>out.texts.push({t:e.textContent,r:R(e),cls:e.tagName+'.'+e.className}));
 document.querySelectorAll('.tg').forEach(e=>out.texts.push({t:e.textContent,r:R(e),cls:'tg'}));
 document.querySelectorAll('[data-led]').forEach(e=>out.misc['led_'+e.dataset.led]=R(e));
 document.querySelectorAll('[data-pick]').forEach(e=>out.misc['pick_'+e.dataset.pick]=R(e));
 document.querySelectorAll('svg[data-tube]').forEach(e=>out.misc['tube_'+e.dataset.tube]=R(e));
 const f=document.querySelector('#foot, .foot, footer'); if(f) out.misc.foot=R(f);
 return out;
}
"""
with sync_playwright() as pw:
    b=pw.chromium.launch(); pg=b.new_page(viewport={'width':1400,'height':900})
    pg.goto('file://'+__import__('os').path.abspath('docs/mockup/index.html')+''); pg.wait_for_timeout(600)
    d=pg.evaluate(JS); json.dump(d,open('docs/layout.json','w'),indent=1)
    print(d['win'], len(d['knobs']), len(d['segs']), len(d['caps']))
    for k in d['knobs'][:4]: print(k)
    print(d['misc'])
    print([ (t['t'],t['r']) for t in d['texts'][:14]])
    b.close()
