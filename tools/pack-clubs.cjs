// Split each generated division sheet into the four connected emblems and
// pack them into the UV rectangles used by the game and the roster browser.
const {chromium}=require('playwright-core');
const fs=require('fs');
const dest='Unreal/Rushyard/Content/League/Marks';
const marks=JSON.parse(fs.readFileSync(dest+'/marks.json'));
const exported='outputs/Rushyard Logos/Transparent';
fs.mkdirSync(exported,{recursive:true});
function save(path,png){fs.writeFileSync(path,Buffer.from(png.split(',')[1],'base64'))}
(async()=>{
  const browser=await chromium.launch({executablePath:process.env.CHROME || '/usr/bin/google-chrome'});
  try{
    const page=await browser.newPage();
    for(const [d,name] of ['South','East','North','West'].entries()){
      const src=fs.readFileSync('art/identity/club-sheets/'+name+'.png').toString('base64');
      const cells=Object.entries(marks).slice(d*4,d*4+4);
      const result=await page.evaluate(async({src,cells})=>{
        const image=new Image();
        image.src='data:image/png;base64,'+src;
        await image.decode();
        const N=1254;
        if(image.width!==N||image.height!==N)throw Error('Unexpected atlas size');
        const canvas=new OffscreenCanvas(N,N), ctx=canvas.getContext('2d');
        ctx.drawImage(image,0,0);
        const pixels=ctx.getImageData(0,0,N,N);
        const labels=new Int32Array(N*N);
        const queue=new Int32Array(N*N);
        const regions=[];
        let label=0;
        for(let seed=0;seed<N*N;seed++){
          if(labels[seed]||pixels.data[seed*4+3]<36)continue;
          labels[seed]=++label;
          let count=1,l=N,r=0,t=N,b=0;
          queue[0]=seed;
          for(let j=0;j<count;j++){
            const p=queue[j],x=p%N,y=Math.floor(p/N);
            l=Math.min(l,x);r=Math.max(r,x);t=Math.min(t,y);b=Math.max(b,y);
            for(let yy=Math.max(y-1,0);yy<=Math.min(y+1,N-1);yy++)
              for(let xx=Math.max(x-1,0);xx<=Math.min(x+1,N-1);xx++){
                const k=yy*N+xx;
                if(!labels[k]&&pixels.data[k*4+3]>=36){
                  labels[k]=label;queue[count++]=k;
                }
              }
          }
          if(count>50000)regions.push({l,r,t,b,label,slot:(l+r>N?1:0)+(t+b>N?2:0)});
        }
        if(new Set(regions.map(r=>r.slot)).size!==4||regions.length!==4)throw Error('Expected four emblems');
        ctx.clearRect(0,0,N,N);
        ctx.imageSmoothingQuality='high';
        const png=async c=>new Promise(async resolve=>{
          const reader=new FileReader();reader.onload=()=>resolve(reader.result);
          reader.readAsDataURL(await c.convertToBlob());
        });
        const output={};
        for(const {l,r,t,b,label,slot} of regions){
          const [code,[x,y,w,h]]=cells[slot];
          const width=r-l+13,height=b-t+13;
          const item=new OffscreenCanvas(width,height),sub=item.getContext('2d');
          sub.putImageData(pixels,6-l,6-t);
          // Keep two extra pixels for the antialiased edge of each sprite.
          const crop=sub.getImageData(0,0,width,height);
          for(let j=0;j<height;j++)for(let i=0;i<width;i++){
            const k=(j*width+i)*4+3;
            if(!crop.data[k])continue;
            const p=(j+t-6)*N+i+l-6;
            if(labels[p]===label)continue;
            let edge=false;
            for(let dy=-2;dy<=2;dy++)for(let dx=-2;dx<=2;dx++)
              if(labels[p+dy*N+dx]===label)edge=true;
            if(!edge)crop.data[k]=0;
          }
          sub.putImageData(crop,0,0);
          const scale=Math.min(w/width,h/height);
          ctx.drawImage(item,x+(w-width*scale)/2,y+(h-height*scale)/2,width*scale,height*scale);
          output[code]=await png(item);
        }
        return {sheet:await png(canvas),output};
      },{src,cells});
      save(dest+'/'+name+'.png',result.sheet);
      for(const [code,data] of Object.entries(result.output))save(exported+'/'+code+'.png',data);
    }
  }finally{await browser.close()}
  require("./refresh-clubs.cjs");
})().catch(err=>{console.error(err);process.exitCode=1});
