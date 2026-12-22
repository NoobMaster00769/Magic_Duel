// Rebuild in an empty directory or pass --replace to replace generated SVGs.
const fs=require('fs');process.chdir(__dirname)
const tau=2*Math.PI, polar=(a,r)=>[r*Math.cos(a),r*Math.sin(a)]
let art=[]
function path(points,w=4){art.push('<polyline stroke-width="'+w+'" points="'+points.map(p=>p.map(x=>(512+x).toFixed(2)).join(',')).join(' ')+'"/>')}
function arc(r,w=4,a=0,l=tau,c=[0,0]){
 let n=Math.max(8,Math.ceil(l*r/6))
 path(Array.from({length:n+1},(_,j)=>polar(a+l*j/n,r).map((x,i)=>c[i]+x)),w)
}
function line(a,r,s,w){path([polar(a,r),polar(a,s)],w)}
function poly(n,r,w,angle=-tau/4,step=1){path(Array.from({length:n+1},(_,j)=>polar(angle+j*step*tau/n,r)),w)}
function facet(a,r,h,b,w){path([[r-h,0],[r,b],[r+h,0],[r,-b],[r-h,0]].map(([x,y])=>[x*Math.cos(a)-y*Math.sin(a),x*Math.sin(a)+y*Math.cos(a)]),w)}
function save(name){
 if(process.argv.includes('--fusion') && !/^(Cyclone|Corona|Rime|Crucible|Astrolabe|Solstice|Iris)/.test(name)){art=[];return}
 const f='SVG/T_Seal_'+name+'.svg'
 fs.writeFileSync(f,'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1024 1024" width="1024" height="1024" fill="none" stroke="white" stroke-linejoin="round" stroke-linecap="round">\n'+art.join('\n')+'\n</svg>',{flag:process.argv.includes('--replace')?'w':'wx'})
 art=[]
}
// Original nine-point pen alphabet. Each token describes one continuous pen stroke.
const alphabet=['1735 24','0826 14','61258 34','048 246','726 145','036 048 52','713 485','047 25','0742 58','0618 45','31572','036 348 42','614 208','8406 13','1573 47','0428 37','6035 47','0718 35','613 4528','4813 70','738 401','0415 68','1375 46','142 768']
function glyph(a,r,size,id){
 for(const part of alphabet[id%alphabet.length].split(' ')){
 path([...part].map(x=>{let y=r+(1-Math.floor(x/3))*size,t=(x%3-1)*size*.59;return [y*Math.cos(a)-t*Math.sin(a),y*Math.sin(a)+t*Math.cos(a)]}),size*.205)
 }}
arc(451,3);arc(407,5)
for(let i=0;i<72;i++){
 const a=tau*i/72
 if(i%9===0){facet(a,429,26,13,4);line(a,420,438,5);continue}
 glyph(a,429,14.6,(i*7+Math.floor(i/9)*5)%24)
}
for(let i=0;i<12;i++){
 let a=tau*i/12
 arc(464,5,a+.034,.31);arc(472,2,a+.095,.24)
 for(let k=0;k<5;k++)line(a+.37+.022*k,459,471+(k===2?9:0),3)
}
save('Script')
for(let [name,n,tilt] of [['Tempest',8,0],['Vector',3,0],['Pyre',4,tau/8],['Frost',4,0]]){
 let start=-tau/4+tilt
 arc(395,3)
 if(name==='Tempest'){arc(363,8);arc(341,3);poly(8,337,4,start,3);poly(8,280,3,start+tau/16)}
 else{
 poly(n,391,9,start);poly(n,368,3,start);poly(n,338,5,start)
 if(n===3)poly(3,281,4,start+Math.PI)
 else poly(4,249,4,start+tau/8)
 }
 for(let j=0;j<n;j++){
 let a=start+j*tau/n,b=a+Math.PI/n
 arc(382,5,a+.09,tau/n-.18)
 arc(373,2,a+.14,tau/n-.28)
 facet(a,362,38,16,5);line(a,305,399,3)
 let center=polar(b,318)
 if(n<8){
 arc(40,4,0,tau,center);arc(31,2,0,tau,center)
 glyph(b,318,20,3*j+(name==='Frost'?7:2))
 for(let sign of [-1,1]){
 const sides=n===3?8:4
 for(let k=1;k<=sides;k++)glyph(b+sign*(.117+k*.078),330,10.5,j*7+k)
 }
 }else {facet(b,353,14,7,4);line(b,311,340,5)}
 }
 save(name)
}
// Independent centre wheels, with different structures even in silhouette.
for(let [name,n,r] of [['Tempest',8,240],['Vector',3,151],['Pyre',4,216],['Frost',6,215]]){
 arc(r,5);arc(r*.91,3)
 for(let j=0;j<n;j++){
 let a=j*tau/n
 if(name==='Tempest')facet(a,r*.54,r*.33,r*.16,5)
 if(name==='Frost'){
   facet(a,r*.56,r*.35,r*.135,6)
   for(let side of [-1,1])path([polar(a,r*.47),polar(a+side*.35,r*.65),polar(a+side*.41,r*.79)],4)
 }
 if(name==='Pyre'){
   const points=[]
   for(let i=0;i<=48;i++){let t=i*tau/48;points.push(polar(a+.34*Math.sin(t)+.28*Math.cos(t),r*(.55+.33*Math.cos(t))))}
   path(points,6);facet(a-.45,r*.68,28,13,4)
 }
 if(name==='Vector'){arc(r*.47,6,0,tau,polar(a,r*.4));facet(a+Math.PI/3,r*.69,25,10,4)}
 }
 arc(r*.205,5);poly(4,r*.145,4);arc(6,7)
 save(name+'Heart')
}

arc(240,5);arc(219,3)
for(let i=0;i<8;i++){const a=i*tau/8; facet(a,136,75,35,5);arc(11,4,0,tau,polar(a+tau/16,185))}
arc(47,6);arc(31,3);save('Iris')

// Fusion plates. Each has a stationary perimeter and an independently rotating inlay.
function repeat(n,fn,start=-tau/4){for(let i=0;i<n;i++)fn(start+tau*i/n,i)}
function curve(fn,w=5,end=1,n=80){path(Array.from({length:n+1},(_,i)=>fn(end*i/n)),w)}
function orbit(a,r,w){arc(w,4,0,tau,polar(a,r))}
function border(n){
 arc(393,4)
 repeat(n,(a,i)=>{
  arc(382,6,a+.05,tau/n-.10)
  facet(a,376,22,10,4)
  glyph(a+tau/(2*n),357,14,i*5+3)
 })
}
// Cyclone • folded vanes inside a triangular cage
border(9)
poly(3,391,8);poly(3,362,3)
repeat(3,a=>{
 curve(t=>polar(a+.13+1.56*t,350-185*t*t),7)
 curve(t=>polar(a+.13+1.42*t,350-182*t*t),3)
 facet(a+tau/6,250,53,21,5)
})
save('Cyclone')
repeat(3,a=>{
 curve(t=>polar(a+2.9*t,154-130*t),10)
 curve(t=>polar(a+.17+2.74*t,148-124*t),3)
})
arc(28,6);save('CycloneHeart')
// Corona • square sun and a serrated eclipse
border(12);poly(4,372,8,tau/8);arc(257,4)
repeat(12,(a,i)=>{
 facet(a,281,i%3===0?106:69,29,6)
 line(a,246,325,3)
 orbit(a+tau/24,216,12)
})
save('Corona')
arc(160,9);arc(146,3)
repeat(16,a=>curve(t=>polar(a+t*.21,155+t*43),6))
arc(91,4);poly(8,82,5,0,3)
save('CoronaHeart')
// Rime • twin crystal coronets
border(8);poly(4,391,7);poly(4,355,3)
repeat(8,(a,i)=>{
 facet(a,253,i%2?79:121,38,6)
 for(let sign of [-1,1])path([polar(a,203),polar(a+sign*.24,282),polar(a+sign*.29,327)],4)
})
save('Rime')
repeat(6,a=>{
 line(a,30,158,7)
 for(let s of [-1,1])path([polar(a,90),polar(a+s*.31,139),polar(a+s*.45,143)],6)
})
poly(6,75,4);arc(42,6);save('RimeHeart')
// Crucible • four furnace doors with nested chevrons
border(4);poly(4,375,8,tau/8)
repeat(4,a=>{
 for(let r of [201,241,281])path([polar(a-.55,r-18),polar(a,r+73),polar(a+.55,r-18)],6)
 facet(a+tau/8,248,120,22,4)
 line(a+tau/8,150,313,5)
})
save('Crucible')
poly(3,164,10);poly(3,135,4)
repeat(3,a=>facet(a+Math.PI,105,49,23,6))
poly(3,49,6,Math.PI/2);save('CrucibleHeart')
// Astrolabe • six alternating ice gates and interlocked orbits
border(6);poly(6,371,7)
repeat(6,(a,i)=>{
 path([polar(a-.38,297),polar(a,382),polar(a+.38,297),polar(a+.32,188),polar(a,251),polar(a-.32,188),polar(a-.38,297)],5)
 orbit(a,307,23);line(a,281,337,4)
})
save('Astrolabe')
repeat(3,a=>curve(t=>{
 const x=190*Math.sin(t*tau),y=60*Math.cos(t*tau)
 return [x*Math.cos(a)-y*Math.sin(a),x*Math.sin(a)+y*Math.cos(a)]
},6))
arc(36,7);save('AstrolabeHeart')
// Solstice • asymmetric paired tides around a divided centre
border(10)
repeat(2,a=>{
 arc(324,7,a+.15,Math.PI-.34)
 for(let i=0;i<4;i++)curve(t=>polar(a+.08+2.5*t,332-(174-i*25)*Math.sin(t*Math.PI*.5)),i===0?8:4)
 orbit(a-.18,285,41);facet(a-.18,285,26,14,6)
})
save('Solstice')
arc(135,6);arc(67,7,-Math.PI/2,Math.PI,[0,-67]);arc(67,7,Math.PI/2,Math.PI,[0,67])
arc(19,7,0,tau,[0,-67]);poly(4,22,5,0)
arc(19,7,0,tau,[0,67]);save('SolsticeHeart')
