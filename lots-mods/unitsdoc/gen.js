const fs=require('fs');
const {Document,Packer,Paragraph,TextRun,HeadingLevel,Table,TableRow,TableCell,WidthType,ShadingType,AlignmentType,LevelFormat,TableOfContents,PageBreak,BorderStyle,Footer,PageNumber}=require('docx');
const d=JSON.parse(fs.readFileSync('/tmp/udoc/units.json','utf8'));
const F="Arial";
const W=9638; // A4 content width with 2 cm margins approx
const cols=[1250,1250,1300,1100,1150,1000,2588];
const HEAD=["Atak","Obrona","Obrażenia","Życie","Szybkość","Strzały","Koszt / przyrost"];
const border={style:BorderStyle.SINGLE,size:4,color:"BBBBBB"};
const borders={top:border,bottom:border,left:border,right:border};
function cell(t,w,head){return new TableCell({width:{size:w,type:WidthType.DXA},borders,
  shading:head?{type:ShadingType.CLEAR,fill:"E3E8F0",color:"auto"}:undefined,
  margins:{top:40,bottom:40,left:80,right:80},
  children:[new Paragraph({alignment:AlignmentType.CENTER,children:[new TextRun({text:String(t),font:F,size:18,bold:!!head})]})]});}
function statTable(u){
  const vals=[u.attack,u.defense,u.damage,u.hp,u.speed,u.shots||"–",`${u.cost||"–"} / ${u.growth??"–"} tyg.`];
  return new Table({width:{size:W,type:WidthType.DXA},columnWidths:cols,rows:[
    new TableRow({children:HEAD.map((h,i)=>cell(h,cols[i],true))}),
    new TableRow({children:vals.map((v,i)=>cell(v,cols[i],false))})]});
}
const kids=[];
kids.push(new Paragraph({heading:HeadingLevel.TITLE,children:[new TextRun({text:"Jednostki w grze – Legacy of the Silence w VCMI",font:F})]}));
kids.push(new Paragraph({children:[new TextRun({text:"Wszystkie jednostki dostępne w mieście każdej frakcji oraz jednostki neutralne, z poziomem, statystykami, kosztem, przyrostem i opisem każdej zdolności. Dane pochodzą z gry (komendy /get config i /translate z 20.12.2026), więc uwzględniają wszystkie włączone mody i zmiany portu LotS.",font:F,size:22})]}));
kids.push(new Paragraph({children:[new TextRun({text:"Jak czytać: Obrażenia to obrażenia jednej istoty (min–max). Koszt dotyczy jednej istoty, przyrost to liczba istot na tydzień w siedlisku (bez premii za Fort, Cytadelę i Zamek). Strzały „–” oznacza jednostkę walczącą wręcz. Opisy zdolności są takie, jakie gra pokazuje w oknie jednostki; liczby są już wstawione.",font:F,size:22})]}));
kids.push(new Paragraph({children:[new PageBreak()]}));
kids.push(new TableOfContents("Spis treści",{hyperlink:true,headingStyleRange:"1-1"}));
function unitBlock(u,tier){
  const title=`${u.name}${u.wide?" (2 pola)":""}`;
  kids.push(new Paragraph({heading:HeadingLevel.HEADING_3,children:[new TextRun({text:title,font:F})]}));
  const meta=[`Poziom ${u.level??tier}`]; if(u.upgrades&&u.upgrades.length) meta.push(`ulepsza się do: ${u.upgrades.join(", ")}`);
  kids.push(new Paragraph({spacing:{after:60},children:[new TextRun({text:meta.join(" · "),font:F,size:18,color:"555555"})]}));
  kids.push(statTable(u));
  if(!u.abilities.length){kids.push(new Paragraph({spacing:{before:80},children:[new TextRun({text:"Brak zdolności specjalnych.",font:F,size:20,italics:true})]}));return;}
  kids.push(new Paragraph({spacing:{before:80,after:20},children:[new TextRun({text:"Zdolności:",font:F,size:20,bold:true})]}));
  for(const [n,b] of u.abilities){
    const runs=[]; if(n) runs.push(new TextRun({text:n.replace(/:$/,"")+(b?" – ":""),font:F,size:20,bold:true}));
    if(b) runs.push(new TextRun({text:b,font:F,size:20}));
    kids.push(new Paragraph({numbering:{reference:"b",level:0},spacing:{after:20},children:runs}));
  }
}
for(const s of d.sections){
  kids.push(new Paragraph({children:[new PageBreak()]}));
  kids.push(new Paragraph({heading:HeadingLevel.HEADING_1,children:[new TextRun({text:s.faction,font:F})]}));
  for(const l of s.levels){
    kids.push(new Paragraph({heading:HeadingLevel.HEADING_2,children:[new TextRun({text:`Poziom ${l.tier}`,font:F})]}));
    for(const u of l.units) unitBlock(u,l.tier);
  }
}
kids.push(new Paragraph({children:[new PageBreak()]}));
kids.push(new Paragraph({heading:HeadingLevel.HEADING_1,children:[new TextRun({text:"Jednostki neutralne i pozostałe",font:F})]}));
kids.push(new Paragraph({children:[new TextRun({text:"Jednostki spoza siedlisk miast: neutralne potwory, przywoływane istoty i jednostki z dodatkowych paczek, uporządkowane według poziomu.",font:F,size:22})]}));
let cur=null;
for(const u of d.neutral){
  if(u.level!==cur){cur=u.level;kids.push(new Paragraph({heading:HeadingLevel.HEADING_2,children:[new TextRun({text:`Poziom ${cur}`,font:F})]}));}
  unitBlock(u,cur);
}
const doc=new Document({features:{updateFields:true},
  styles:{default:{document:{run:{font:F,size:22}}},
    paragraphStyles:[
      {id:"Title",name:"Title",basedOn:"Normal",run:{font:F,size:40,bold:true},paragraph:{spacing:{before:0,after:240},keepNext:true}},
      {id:"Heading1",name:"Heading 1",basedOn:"Normal",next:"Normal",quickFormat:true,run:{font:F,size:34,bold:true,color:"1F3864"},paragraph:{spacing:{before:240,after:160},keepNext:true,outlineLevel:0}},
      {id:"Heading2",name:"Heading 2",basedOn:"Normal",next:"Normal",quickFormat:true,run:{font:F,size:26,bold:true,color:"2E5597"},paragraph:{spacing:{before:240,after:80},keepNext:true,outlineLevel:1}},
      {id:"Heading3",name:"Heading 3",basedOn:"Normal",next:"Normal",quickFormat:true,run:{font:F,size:23,bold:true},paragraph:{spacing:{before:200,after:20},keepNext:true,outlineLevel:2}}]},
  numbering:{config:[{reference:"b",levels:[{level:0,format:LevelFormat.BULLET,text:"•",alignment:AlignmentType.LEFT,style:{paragraph:{indent:{left:360,hanging:240}}}}]}]},
  sections:[{properties:{page:{margin:{top:1134,bottom:1134,left:1134,right:1134}}},
    footers:{default:new Footer({children:[new Paragraph({alignment:AlignmentType.CENTER,children:[new TextRun({children:[PageNumber.CURRENT],font:F,size:18})]})]})},
    children:kids}]});
Packer.toBuffer(doc).then(b=>{fs.writeFileSync('/tmp/udoc/Jednostki_LotS_VCMI.docx',b);console.log('ok')});
