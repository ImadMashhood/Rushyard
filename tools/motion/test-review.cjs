const {chromium}=require('playwright-core'),assert=require('assert'),fs=require('fs'),url=require('url');
(async()=>{
 const b=await chromium.launch({executablePath:process.env.CHROME || '/usr/bin/google-chrome',headless:true});
 try{
 const root=require('path').resolve(process.argv[2] || '.');
 const rows=fs.readFileSync(root+'/art/MotionLab/'+'UnrealFeet.csv','utf8').trim().split(/\r?\n/).slice(1).map(x=>x.split(',').map(Number));
 const frames=rows.filter(x=>x[1]%2===0);
 const p=await b.newPage({viewport:{width:1366,height:960}}), errors=[];
 p.on('pageerror',err=>errors.push(err));
 await p.goto(url.pathToFileURL(root+'/docs/footwork.html').href)
 await p.waitForFunction(()=>document.querySelector('#film').readyState>=2&&!document.querySelector('#film').seeking,null,{timeout:6000});
 const get=()=>p.locator('#live strong').allTextContents();
 console.log('STEP 58',await get());
 const fn=v=>v.toFixed(1);
 assert.deepStrictEqual(await get(),frames[29].slice(2).map(fn));
 const result=await p.evaluate(()=>Array.from({length:432},(_,n)=>{display(n);return [...document.querySelectorAll('#live strong')].map(e=>[e.textContent,e.classList.contains('low')])}))
 assert.deepStrictEqual(result,frames.map(row=>row.slice(2).map(v=>[fn(v),v < -1])));
 console.log('All 1728 checks passed');
 for(let d=0;d<6;d++){
   await p.keyboard.press(String(d+1));await p.click('#bones');await p.waitForFunction(()=>!document.querySelector('#film').seeking);
   const n=72*d+18;
   assert.deepStrictEqual(await get(),frames[n].slice(2).map(fn));
   const t=await p.locator('#film').evaluate(v=>v.currentTime);assert.strictEqual(Math.floor(t*30),n);
 }
 for(let w of [1366,1141,1120,1024,900,741,700,480,390,320]){await p.setViewportSize({width:w,height:940});assert(await p.evaluate(()=>document.documentElement.scrollWidth<=innerWidth && document.querySelector('#live').scrollWidth<=document.querySelector('#live').clientWidth),String(w));}
 assert.deepStrictEqual(errors,[]);console.log('ok')
 }finally{await b.close()}
})()
