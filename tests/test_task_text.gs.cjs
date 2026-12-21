const {test}=require('node:test'), a=require('node:assert/strict'), vm=require('node:vm'), fs=require('node:fs'), path=require('node:path');
const token='a'.repeat(48), id='DON-0000000000000001';
const base={action:'update_content',id,token,name:'=No evalúes',description:'Párrafo\n📋',priority:'Media',owner:'Yo',state:'En curso'};
function open(){
 const date=new Date('2026-12-01T12:00Z');
 const rows=[['Nombre','Descripción','Prioridad','Responsable','Fecha de creación','Estado','ID','Fecha foco'],
             ['Antes','Anterior','Media','Yo',date,'Pendiente',id,'2026-12-04']];
 let writes=0, opens=0;
 const range=(y,x,n=1,m=1)=>({
   getValues:()=>Array.from({length:n},(_,i)=>Array.from({length:m},(_,j)=>rows[y+i-5]?.[x+j-2]??'')),
   setValues(grid){writes++;for(let i=0;i<n;i++)for(let j=0;j<m;j++){
     let v=grid[i][j];if(typeof v==='string'&&v.startsWith("'"))v=v.slice(1);
     else if(typeof v==='string'&&v.startsWith('='))throw Error('formula');
     rows[y+i-5][x+j-2]=v;
   }},
 });
 const sh={getLastRow:()=>rows.length+4,getLastColumn:()=>9,getRange:range};
 const script=vm.createContext({Date,Utilities:{formatDate:()=> '2026-12-04'},
  PropertiesService:{getScriptProperties:()=>({getProperty:k=>k==='DON_GAS_TOKEN'?token:'sheet'})},
  LockService:{getScriptLock:()=>({tryLock:()=>true,releaseLock(){}})},
  SpreadsheetApp:{openById:()=>{opens++;return {getSheetByName:()=>sh};},flush(){}},
  ContentService:{MimeType:{JSON:'json'},createTextOutput:x=>({setMimeType:()=>JSON.parse(x)})}});
 vm.runInContext(fs.readFileSync(path.join(__dirname,'../Don-V2-Apps-Script.txt'),'utf8'),script);
 return {p:b=>script.doPost({postData:{contents:JSON.stringify(b)}}),rows,date,writes:()=>writes,opens:()=>opens};
}
test('edits text and state in the same row, preserves creation, ID and focus; retry creates no writes',()=>{
 const x=open(); a.equal(x.p(base).content_saved,true);
 a.deepEqual(x.rows[1],['=No evalúes','Párrafo\n📋','Media','Yo',x.date,'En curso',id,'2026-12-04']);
 const count=x.writes();
 a.equal(x.p(base).content_saved,true);a.equal(x.writes(),count);a.equal(x.rows.length,2);
 a.equal(x.p({token,action:'list'}).tasks[0].description,base.description);
});
test('empty description is allowed and old updates never overwrite edited name or description',()=>{
 const x=open(); a.equal(x.p({...base,description:''}).content_saved,true);
 a.equal(x.p({...base,action:'update',name:'Ignorar',description:'Ignorar',priority:'Alta'}).content_saved,undefined);
 a.equal(x.rows[1][0],base.name);a.equal(x.rows[1][1],'');a.equal(x.rows[1][2],'Alta');
});
test('blank title, long text, invalid states and bad token never open the Sheet',()=>{
 const x=open();
 for(const extra of [{name:' '},{description:'📋'.repeat(1401)},{token:'b'.repeat(48)},{state:'xxx'}])
   a.equal(x.p({...base,...extra}).ok,false);
 a.equal(x.opens(),0);a.equal(x.writes(),0);
});
test('missing or duplicate IDs never mutate rows; empty lists advertise firmware capability',()=>{
 const x=open();
 a.equal(x.p({...base,id:'DEMO-999'}).error,'not_found');
 x.rows.push([...x.rows[1]]);
 a.equal(x.p(base).error,'duplicate_id');a.equal(x.writes(),0);
 x.rows.splice(1);
 a.equal(x.p({action:'list',token}).content_edit,true);
});
