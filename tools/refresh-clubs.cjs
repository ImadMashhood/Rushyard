// Pack the new club art into the existing UV rectangles and paint stadium end zones.
const fs=require('node:fs'), {execFileSync:run}=require('node:child_process');
process.chdir(__dirname+'/..');
const root='Unreal/Rushyard/Content', dir=root+'/League/Marks', font=root+'/Data/Anton.ttf',
      src='art/identity/club-sheets', out='outputs/Rushyard Logos/Transparent',
      marks=JSON.parse(fs.readFileSync(dir+'/marks.json')), codes=Object.keys(marks);
const image=(...a)=>run('magick',a.map(String)), file=c=>out+'/'+c+'.png';
const tmp=fs.mkdtempSync('/tmp/rushyard-marks-');
try {
for(const [c,id] of Object.entries({BUF:2,BAL:5,PIT:6,NYJ:2,NE:1})){
  const east=c==='NYJ'||c==='NE';
  image(src+(east?'/EastRevised.png':'/Revision.png'),'(','+clone','-alpha','extract','-threshold',east?'45%':'20%',
    '-define','connected-components:keep='+id,'-define','connected-components:mean-color=true',
    '-connected-components',8,'-background','black','-alpha','remove','-morphology','Dilate','Disk:2','-alpha','copy',')',
    '-compose','DstIn','-composite','-trim','+repage',file(c));
}
image('-size','620x620','xc:none','-fill','black','-stroke','white','-strokewidth',10,
 '-draw','circle 310,310 310,9','-stroke','none','-fill','white','-font',font,'-gravity','center',
 '-pointsize',91,'-annotate','+0-170','THE','-pointsize',184,'-annotate','+0-35','COLOR',
 '-pointsize',156,'-annotate','+0+143','BLACK',file('CLE'));
for(const [division,start] of [['East',4],['North',8]]){
  const args=['-size','1254x1254','xc:none'];
  for(const c of codes.slice(start,start+4)){
    const [x,y,w,h]=marks[c];
    args.push('(',file(c),'-resize',(w-8)+'x'+(h-8),'-background','none','-gravity','center','-extent',w+'x'+h,'+repage',')','-gravity','northwest','-geometry','+'+x+'+'+y,'-composite');
  }
  image(...args,dir+'/'+division+'.png');
}
const cities=['Houston','Indianapolis','Jacksonville','Tennessee','Buffalo','Miami','New England','New York','Baltimore','Cincinnati','Cleveland','Pittsburgh','Denver','Kansas City','Las Vegas','Los Angeles'];
const palettes=['ab1c38 ffac42','312ba5 b4d7ff','00665f ffbd65','193c65 67ccfe','144b9d ef344a','027a82 ff8837','0c2343 db1d40','005b42 b8f4d3','422080 b09656','a83403 ff8b22','131313 ffffff','22232b ffc51e','c64312 102f54','ab1424 ffbc22','1b1b22 bbc3cb','0664aa ffcb24'];
const rows=codes.map((c,i)=>{
 const [base,accent]=palettes[i].split(' '), row=tmp+'/'+i+'.png';
 const args=['-size','2048x256','xc:#'+base];
 for(const s of [-1,1]){
   for(let j=0;j<3;j++){
     const x=1024+s*(932-j*38);
     args.push('-fill',j===1?'#'+accent:'#091627','-draw','polygon '+[x,0,x+s*65,128,x,255,x-s*22,255,x+s*43,128,x-s*22,0].join(','));
   }
   args.push('(',file(c),'-resize','200x202',')','-gravity','center','-geometry',(s>0?'+':'-')+'711+0','-composite');
 }
 image(...args,'(','-background','none','-font',font,'-pointsize',225,'-stroke','#081424','-strokewidth',10,'-fill','#fff7df','label:'+cities[i].toUpperCase(),'-shear','-7x0','-trim','+repage','-resize','1150x183',')','-gravity','center','-geometry','+0+0','-composite','-depth',8,row);
 return row;
});
image(...rows,'-append','-alpha','off','-seed',77,'-attenuate','.12','+noise','Gaussian','-depth',8,'art/Arena/Endzones.png');
}finally{fs.rmSync(tmp,{recursive:true,force:true})}
