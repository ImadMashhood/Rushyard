// Build the downloadable club sheet directly from the in-game roster and PNGs.
const fs=require('node:fs'),{execFileSync:run}=require('node:child_process');
process.chdir(__dirname+'/..');
const content='Unreal/Rushyard/Content',dir='outputs/Rushyard Logos';
const clubs=JSON.parse(fs.readFileSync(content+'/League/Caricatures/players.json')).filter(p=>p.id%10===0);
const args=['-respect-parentheses','-size','1920x2016','xc:#08111d','+size','-font',content+'/Data/Anton.ttf','-gravity','northwest'];
for(const [i,p] of clubs.entries()){
 const x=480*(i%4),y=504*Math.floor(i/4);
 const label=p.code==='LV'
   ? ['(', 'label:LAS VEGAS RAP','(', '-pointsize','3.2','label:p','-gravity','south','-background','none','-splice','0x7',')','-pointsize','32','label:ERS','-gravity','south','+append',')']
   : ['label:'+p.club.toUpperCase()];
 args.push('-fill','#122030','-draw','roundrectangle '+[x+10,y+10,x+470,y+494,14,14].join(','),
  '-fill','#'+p.colors[0],'-draw','rectangle '+[x+30,y+26,x+96,y+31].join(','),
  '-fill','#'+p.colors[1],'-draw','rectangle '+[x+96,y+26,x+126,y+31].join(','),
  '(',dir+'/Transparent/'+p.code+'.png','-resize','380x360','-background','none','-gravity','center','-extent','384x365','+repage',')','-gravity','northwest','-geometry','+'+(x+48)+'+'+(y+47),'-composite',
  '(', '-background','none','-fill','#f5f5e9','-pointsize','32',...label,'-trim','+repage','-resize','412x38>','-gravity','center','-extent','420x52',')','-gravity','northwest','-geometry','+'+(x+30)+'+'+(y+423),'-composite');
}
run('magick',[...args,'-depth','8',dir+'/All 16 clubs.png']);
run('zip',['-q','-r','Rushyard Logos.zip','Rushyard Logos'],{cwd:'outputs'});
