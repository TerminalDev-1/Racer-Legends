import { region } from "./world.js";
import { grids } from "./navigation.js";
import * as T from "three";
import { mirrorUniforms, streetMirror } from "./mirrors.js";

const num = (n) => n.toFixed(2);
// Light from the street lamps at any point in town. The lamps stand on the
// same pattern in every block, so nothing has to be passed to the shader.
export const lampLight = `
 float townAt(vec2 p){return step(.5,${grids
   .map((g) => `step(${num(g.west - 12)},p.x)*step(p.x,${num(g.east + 12)})*step(${num(g.north - 12)},p.y)*step(p.y,${num(g.south + 12)})`)
   .join("+")});}
 float lampGap(float v,float middle){return min(min(abs(v-20.),abs(v-middle)),abs(v-100.));}
 vec3 lampGlow(vec3 p){
  vec2 l=abs(mod(p.xz+60.,120.)-60.),k=mod(p.xz,120.);
  vec2 a=vec2(l.x-7.75,lampGap(k.y,65.)),b=vec2(l.y-7.75,lampGap(k.x,60.));
  float up=7.1-p.y;
  float d=min(dot(a,a),dot(b,b))+up*up;
  return vec3(1.,.69,.4)*townAt(p.xz)*pow(60./(d+10.),1.6)*(1.-smoothstep(6.2,8.5,p.y));
 }
`;
const noise = `
 float randCell(vec2 p){vec3 q=fract(p.xyx*.1031);q+=dot(q,q.yzx+33.33);return fract((q.x+q.y)*q.z);}
 float blot(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
  return mix(mix(randCell(i),randCell(i+vec2(1.,0.)),f.x),mix(randCell(i+vec2(0.,1.)),randCell(i+1.),f.x),f.y);}
`;

// Every wall is divided into whole bays. A view ray is followed through each
// opening: past the reveal, onto the frame and glass, then into a room.
export function facade(phase, sunDir, clock) {
  const mat = new T.MeshStandardMaterial({ roughness: 0.82 });
  mat.onBeforeCompile = (s) => {
    s.uniforms.phase = phase;
    s.uniforms.sunDir = sunDir;
    s.uniforms.clock = clock;
    Object.assign(s.uniforms, mirrorUniforms);
    s.vertexShader =
      "varying vec3 world,wallAt;flat varying vec3 wallSize;flat varying vec2 wallSeed;\n" +
      s.vertexShader.replace(
        "#include <project_vertex>",
        `
 world=(modelMatrix*instanceMatrix*vec4(transformed,1.)).xyz;
 wallSize=vec3(length(instanceMatrix[0].xyz),length(instanceMatrix[1].xyz),length(instanceMatrix[2].xyz));
 wallAt=vec3(position.x,position.y+.5,position.z)*wallSize;
 wallSeed=floor((modelMatrix*instanceMatrix[3]).xz+.5);
 #include <project_vertex>`,
      );
    s.fragmentShader =
      `varying vec3 world,wallAt;flat varying vec3 wallSize;flat varying vec2 wallSeed;
 uniform float phase,clock;uniform vec3 sunDir;
 ${noise}${lampLight}${streetMirror}
 // Coverage of a line of half width w, steady at any distance.
 float line(float a,float w,float px){return clamp((w-abs(a))/px+.5,0.,1.)*min(1.,2.*w/px);}
 float within(vec2 p,vec2 c,vec2 r,float px){vec2 d=abs(p-c)-r;return clamp(.5-max(d.x,d.y)/px,0.,1.);}
 ` +
      s.fragmentShader.replace(
        "#include <opaque_fragment>",
        `
 vec3 N=normalize((vec4(normal,0.)*viewMatrix).xyz);
 float daylight=smoothstep(-.95,.8,phase),dark=smoothstep(.15,-.65,phase);
 vec3 lamps=lampGlow(world)*dark;
 outgoingLight+=diffuseColor.rgb*lamps*.55;
 if(abs(N.y)<.5){
  vec3 wallLight=outgoingLight/max(diffuseColor.rgb,vec3(.03));
  bool lateral=abs(N.x)>.5;
  float W=lateral?wallSize.z:wallSize.x,u=lateral?wallAt.z:wallAt.x,y=wallAt.y;
  float px=max(fwidth(u),fwidth(y))+.0015;
  float near=1.-smoothstep(.012,.05,px),clear=1.-smoothstep(.06,.28,px),deepView=1.-smoothstep(.2,.7,px);
  float floors=max(1.,floor(wallSize.y/3.45+.5)),H=wallSize.y/floors;
  float level=clamp(floor(y/H),0.,floors-1.),fy=y-level*H;
  float house=randCell(wallSeed*.37+3.);
  bool brick=diffuseColor.r>diffuseColor.b*1.3,shop=level<.5,sash=brick&&floors<6.5,curtain=!brick&&house>.45;
  float pitch=shop?3.4:sash?2.3:curtain?1.55:2.9;
  float n=max(1.,floor((W-1.1)/pitch)),bw=(W-1.1)/n;
  float b=(u+W*.5-.55)/bw,bay=clamp(floor(b),0.,n-1.),fx=(b-bay-.5)*bw;
  vec4 rnd;vec2 cell=vec2(bay+wallSeed.x*.7+(lateral?17.:0.)+dot(N,vec3(5.,0.,9.)),level*3.1+wallSeed.y*.9);
  rnd=vec4(randCell(cell),randCell(cell+7.3),randCell(cell+19.1),randCell(cell+41.7));

  // The opening: half width, foot, head and depth of the reveal.
  float low=shop?.56:curtain?.82:.82,high=shop?2.92:curtain?H-.06:sash?(level>floors-1.5&&floors>2.?2.5:2.8):2.95;
  vec2 hs=vec2(shop?bw*.5-.13:sash?.57:curtain?bw*.5-.035:bw*.5-.4,(high-low)*.5);
  float deep=shop?.14:curtain?.05:sash?.17:.24;
  vec2 c=vec2(0.,(low+high)*.5),p=vec2(fx,fy)-c;

  // Who is in, and the colour of their light. It spills over the wall outside.
  float lit=shop?mix(step(.14,fract(house*7.7)),1.,daylight):step(mix(.46,.94,daylight),rnd.x);
  vec3 warmth=mix(vec3(1.,.63,.32),vec3(.86,.93,1.),shop||!brick?step(.55,house):step(.92,rnd.y));
  // Somebody watches television in the dark: cold light that jumps about.
  bool telly=!shop&&brick&&lit<.5&&rnd.y>.74;
  if(telly){
   float cut=floor(clock*(1.1+rnd.x)+rnd.z*40.);
   lit=dark*(.3+.45*randCell(vec2(cut,rnd.w*90.))+.08*sin(clock*11.+rnd.x*50.));
   warmth=mix(vec3(.3,.5,1.),vec3(.75,.7,.95),randCell(vec2(cut,7.)));
  }
  vec3 V=normalize(world-cameraPosition);
  float vn=max(.045,-dot(V,N)),sunny=max(dot(sunDir,N),0.)*step(0.,phase);

  // Street lamps beside the camera have no business on the twentieth floor.
  float aloft=1.-.88*dark*smoothstep(8.,17.,y);

  // Masonry: brick in stretcher bond, or cast panels with open joints.
  vec3 wall=outgoingLight;
  vec2 at=vec2(u,y);
  if(brick){
   vec2 q=at*vec2(4.44,13.33);q.x+=.5*step(1.,mod(q.y,2.));
   vec2 j=.5-abs(fract(q)-.5);
   float mortar=1.-smoothstep(.03,.09,min(j.x*.34,j.y));
   // Joints are raked back, so one edge of every brick catches the sun and
   // the edge opposite throws a thin shadow into the joint.
   vec2 raked=.5-abs(fract(q+vec2(lateral?sunDir.z:sunDir.x,sunDir.y)*vec2(.09,.2)/max(.35,sunny))-.5);
   float lip=1.-smoothstep(.03,.09,min(raked.x*.34,raked.y));
   float bevel=(lip-mortar)*near*smoothstep(.02,.3,sunny);
   float tone=randCell(floor(q)+wallSeed);
   vec3 burnt=mix(vec3(1.),vec3(.62,.6,.66),step(.86,tone));
   wall*=mix(vec3(1.),(.8+.4*tone)*burnt,near*${region === "in" ? ".15" : "1."});
   wall=mix(wall,wallLight*vec3(.42,.38,.33),mortar*near*.5);
   wall*=1.-.5*max(-bevel,0.)+.4*max(bevel,0.)*(1.-mortar);
   // Pits and grit in the face of the brick.
   wall*=1.+near*.22*(blot(at*vec2(95.,120.))-.5);
  }else{
   vec2 j=abs(fract(vec2(u+W*.5,y)/vec2(bw*.5,H*.5))-.5);
   wall*=1.-.22*clear*smoothstep(.49,.498,max(j.x,j.y));
   wall*=.95+.1*randCell(floor(vec2(u+W*.5,y)/vec2(bw*.5,H*.5)));
   // Cloudy concrete, with the four tie holes left by its shuttering.
   wall*=.9+.2*blot(at*vec2(1.1,.8)+wallSeed)+near*.12*(blot(at*70.)-.5);
   vec2 tie=abs(abs(fract(vec2(u+W*.5,y)/vec2(bw*.5,H*.5))-.5)-.3)*vec2(bw*.5,H*.5);
   wall*=1.-.55*near*(1.-smoothstep(.016,.028+px,length(tie)));
  }
  // Rain streaks below the sills, soot at the foot and under the eaves.
  float streak=blot(vec2(u*3.1,y*.16)+wallSeed);
  wall*=.84+.2*streak;
  wall*=.78+.22*smoothstep(0.,1.6,y);
  wall*=.8+.2*smoothstep(0.,.5,wallSize.y-y);
  vec3 joinery=vec3(.8,.79,.75);
  vec3 trim=wallLight*vec3(.58,.51,.4);
  if(shop){
   // Painted timber shopfronts, a different colour for every building.
   float pick=floor(house*6.);
   vec3 coat=pick<1.?vec3(.012,.05,.04):pick<2.?vec3(.016,.03,.085):pick<3.?vec3(.10,.016,.022):pick<4.?vec3(.017,.018,.02):pick<5.?vec3(.38,.36,.3):vec3(.05,.085,.1);
   joinery=coat;
   float timber=step(abs(u),W*.5-.55);
   vec3 front=wallLight*coat;
   vec2 panel=abs(vec2(fx,fy-.3))-vec2(bw*.5-.26,.15);
   float edge=max(panel.x,panel.y);
   front*=1.-.4*line(edge,.018,px)+.35*line(edge+.03,.012,px);
   front+=wallLight*.012;
   wall=mix(wall,front,timber);
   wall*=1.-.5*line(fy-.06,.06,px);
  }else if(sash){
   // Stone lintel with a keystone, a projecting sill and the shade below it.
   float lintel=within(p,vec2(0.,hs.y+.13),vec2(hs.x+.16,.13),px);
   lintel=max(lintel,within(p,vec2(0.,hs.y+.17),vec2(.1,.2),px));
   float sill=within(p,vec2(0.,-hs.y-.06),vec2(hs.x+.14,.06),px);
   wall*=1.-.42*within(p,vec2(.02,-hs.y-.2),vec2(hs.x+.12,.09),px+.05);
   wall=mix(wall,trim*(.9+.2*streak),max(lintel,sill));
  }else if(!curtain){
   wall*=1.-.35*within(p,vec2(0.,-hs.y-.07),vec2(hs.x+.04,.05),px+.04);
   joinery=vec3(.05,.055,.06);
  }else{
   // Back-painted glass between the floors of a curtain wall.
   wall=wallLight*mix(vec3(.045,.065,.08),diffuseColor.rgb*.5,step(.72,house));
   wall=mix(wall,aloft*streetMirror(world,reflect(V,normalize(N+(rnd.xyz-.5)*.012)),clamp(log2(px*26.),0.,3.)),.34+.6*pow(1.-vn,5.));
   joinery=vec3(.16,.17,.18);
  }
  // Sun on the pavement bounces back up the lower walls.
  wall*=1.+vec3(.16,.13,.09)*daylight*exp(-y*.3);
  // A lit window glows on the brick around it, and strongest on its own sill.
  if(!shop&&dark>0.){
   vec2 gap=max(abs(p)-hs,0.);
   float halo=exp(-length(gap)*(p.y<0.?3.4:5.5))*lit*dark;
   wall+=diffuseColor.rgb*warmth*halo*(telly?.25:.42);
  }

  float open=clamp(.5-max(abs(p.x)-hs.x,abs(p.y)-hs.y)/px,0.,1.)*step(abs(u),W*.5-.5);
  vec2 vt=vec2(lateral?V.z:V.x,V.y);
  vec2 q=p+vt/vn*deep*clear;
  vec3 pane;
  if(any(greaterThan(abs(q),hs+px))){
   // The side of the opening itself.
   bool top=abs(q.y)-hs.y>abs(q.x)-hs.x;
   pane=(shop?wallLight*joinery:sash?trim:wall)*(top?(q.y>0.?.3:.95):.6);
   pane+=joinery*warmth*lit*dark*(shop?.5:.32);
  }else{
   vec3 ray=vec3(vt,vn);
   float ry=q.y+c.y,D=shop?5.2:brick?3.8:6.;
   // A shop is one long room; the floors above are divided by the bay.
   float mid=shop?u-fx:0.,span=shop?W*.5:bw*.5,ax=max(abs(ray.x),1e-4),ay=max(abs(ray.y),1e-4);
   vec3 t3=vec3((span-sign(ray.x)*(q.x+mid))/ax,(ray.y>0.?H-.3-ry:ry)/ay,D/ray.z);
   float t=min(min(t3.x,t3.y),t3.z);
   vec3 hit=vec3(q.x,ry,0.)+ray*t;
   vec3 paint=mix(vec3(.62,.56,.46),rnd.y<.3?vec3(.3,.4,.36):rnd.y<.6?vec3(.36,.41,.5):vec3(.55,.36,.27),brick?.75:.2);
   if(shop)paint=vec3(.66,.63,.57);
   float lamp=0.;
   if(t==t3.z||(shop&&t==t3.x)){
    if(shop){
     // Shelves of stock along the back wall.
     vec2 s=vec2(t==t3.z?hit.x+mid:hit.z+7.,hit.y)/vec2(.17,.44);
     // The same product stands side by side, five or six wide, then the next.
     float row=floor(s.y),goods=randCell(vec2(floor(s.x/5.5+row*.37),row)+wallSeed);
     vec2 item=vec2(fract(s.x)-.5,fract(s.y));
     float kind=fract(goods*9.7),tall=.46+.36*fract(goods*3.7);
     // Boxes, jars with a lid and bottles with a neck.
     float half_=kind<.4?.44:kind<.7?.36:mix(.3,.11,smoothstep(tall*.62,tall*.74,item.y));
     float stand=step(abs(item.x),half_)*step(item.y,tall)*step(hit.y,2.3)*step(.3,hit.y);
     float hue=fract(goods*13.7);
     vec3 stock=hue<.2?vec3(.3,.045,.03):hue<.38?vec3(.42,.25,.06):hue<.54?vec3(.05,.13,.07):hue<.7?vec3(.04,.08,.19):hue<.86?vec3(.5,.45,.36):vec3(.1,.055,.03);
     // A label round the middle, a lid on top and a round shadow down the side.
     stock=mix(stock,vec3(.58,.53,.44),.75*step(abs(item.y-tall*.36),tall*.15));
     if(kind>=.4)stock=mix(stock,vec3(.16,.13,.1),step(tall-.07,item.y));
     stock*=1.05-.9*item.x*item.x/(half_*half_)*step(.4,kind);
     paint=mix(mix(paint,vec3(.2,.14,.09),step(hit.y,2.35)*.8),stock,stand*clear);
     paint*=1.-.6*step(.93,fract(s.y))*step(hit.y,2.35);
    }else{
     // A picture, a doorway and furniture along the far wall.
     float side=rnd.z-.5;
     paint=mix(paint,vec3(.16,.11,.08),step(abs(hit.x-side),.42)*step(hit.y,2.05)*step(.5,rnd.w));
     paint=mix(paint,.1+.6*vec3(rnd.w,rnd.x,rnd.z),step(abs(hit.x+side),.3)*step(abs(hit.y-1.65),.24));
     paint=mix(paint,brick?vec3(.2,.13,.1):vec3(.1,.11,.12),step(hit.y,.78)*step(abs(hit.x+side*.6),.75));
    }
   }else if(t==t3.y){
    if(ray.y>0.){
     paint=vec3(.72);
     lamp=brick&&!shop?smoothstep(.26,.1,length(vec2(hit.x,hit.z-1.7))):step(abs(fract(hit.z*.6)-.5),.07)*step(shop?abs(fract(hit.x*.4)-.5):abs(hit.x),shop?.38:bw*.32);
    }else paint=shop?vec3(.34,.3,.25)*(.8+.2*step(.5,fract((hit.x+mid)*1.6+floor(hit.z*1.6)*.5))):vec3(.24,.16,.1);
   }else paint*=.8;
   float fall=1.1/(1.+.16*dot(hit-vec3(0.,H-.5,1.7),hit-vec3(0.,H-.5,1.7)));
   vec3 sky=wallLight*.27;
   vec3 room=paint*(sky*exp(-hit.z*.5)*(1.-.4*step(2.2,hit.y))+lit*warmth*fall*mix(shop?1.5:1.15,.34,daylight));
   room+=lit*lamp*warmth*mix(3.4,1.1,daylight);
   room=mix(paint*(sky*.4+lit*warmth*mix(.75,.32,daylight)),room,deepView);
   // Now and then somebody stands at the window or walks past it.
   if(!shop&&!telly&&rnd.z>.6&&lit>.5&&deepView>.1){
    float stroll=sin(clock*.23*(.6+rnd.w)+rnd.x*40.);
    vec2 at2=q+ray.xy/ray.z*1.1-vec2(stroll*bw*.42,0.);
    float body=max(abs(at2.x)-.2+.07*smoothstep(.5,1.5,at2.y+c.y),at2.y+c.y-1.48);
    float head=length(vec2(at2.x,(at2.y+c.y-1.64)*.85))-.1;
    room*=1.-.82*deepView*(1.-smoothstep(-.02,.03,min(body,head)));
   }

   if(sash&&!shop){
    // Curtains to the sides, some drawn, and roller blinds half way down.
    float drawn=rnd.w<.14?1.:rnd.w<.7?.3+.2*rnd.z:0.;
    float cloth=step(hs.x*(1.-drawn),abs(q.x));
    float fold=.72+.28*sin(q.x*46.+rnd.x*9.)*clear;
    vec3 dye=rnd.y<.45?vec3(.66,.6,.5):rnd.y<.7?vec3(.35,.1,.09):vec3(.2,.27,.33);
    float blind=step(.7,rnd.w)*step(hs.y*(1.-1.5*rnd.z),q.y);
    vec3 hung=mix(dye*fold,vec3(.7,.66,.56),blind);
    room=mix(room,hung*(wallLight*.3+lit*warmth*mix(.75,.14,daylight)),max(cloth,blind));
   }else if(!shop){
    // Venetian blinds in the offices.
    float drop=step(.45,rnd.w)*step(hs.y*(1.-2.*rnd.z*rnd.z),q.y);
    float slat=.6+.4*smoothstep(.2,.5,abs(fract(q.y*14.)-.5))*clear;
    room=mix(room,vec3(.55)*slat*(wallLight*.3+lit*warmth*mix(.7,.12,daylight)),drop*.85);
   }

   // Old glass is never quite flat, so every pane catches its own bit of sky.
   vec3 tilt=normalize(normal+(rnd.xyz-.5)*(brick?.035:.014)+.006*sin(vec3(q*5.+rnd.xy*6.,0.))*clear);
   // Coated office glass mirrors far more than an old sash window.
   float polish=shop?.15:sash?.24:curtain?.5:.4;
   float fresnel=polish+(1.-polish)*pow(1.-vn,5.);
   vec3 bounce=reflect(V,normalize((vec4(tilt,0.)*viewMatrix).xyz));
   vec3 mirrored=aloft*streetMirror(world,bounce,clamp(log2(px*26.),0.,3.));
   vec3 glint=vec3(1.,.8,.55)*pow(max(dot(bounce,sunDir),0.),900.)*9.*step(0.,phase);
   pane=room*vec3(.86,.9,.88)*(1.-fresnel)+mirrored*fresnel*1.3+glint;

   // Sun over the reveal: the head and one jamb shade the top of the glass.
   float sn=dot(sunDir,N);
   vec2 sunAt=q+vec2(lateral?sunDir.z:sunDir.x,sunDir.y)/max(.15,sn)*deep;
   float shadow=sn>0.&&any(greaterThan(abs(sunAt),hs))?.5:1.;
   float bars=0.;
   vec2 rim=hs-abs(q);
   float outer=shop?.06:curtain?.03:.055;
   bars=max(clamp((outer-rim.x)/px+.5,0.,1.)*min(1.,outer/px),clamp((outer-rim.y)/px+.5,0.,1.)*min(1.,outer/px));
   if(shop)bars=max(bars,max(line(ry-2.36,.032,px),line(q.x,.026,px)));
   else if(sash){
    bars=max(bars,line(q.y,.036,px));
    bars=max(bars,line(q.x,.014,px));
    if(house>.5)bars=max(bars,line(abs(q.y)-hs.y*.5,.013,px));
   }else if(!curtain)bars=max(bars,max(line(q.x,.03,px),line(q.y-hs.y*.42,.025,px)));
   pane=mix(pane,wallLight*joinery*shadow,bars);
   pane*=mix(1.,.72+.28*smoothstep(0.,.16,rim.y+step(q.y,0.)),clear);
  }
  outgoingLight=mix(wall,pane,open);
 }
 #include <opaque_fragment>`,
      );
  };
  return mat;
}

// Paving, kerbstones, lawns, slates and everything else in plain colours.
export function masonry(phase, sunDir) {
  const stone = new T.MeshLambertMaterial();
  stone.onBeforeCompile = (s) => {
    s.uniforms.phase = phase;
    s.uniforms.sunDir = sunDir;
    s.vertexShader =
      "varying vec3 world;\n" +
      s.vertexShader.replace(
        "#include <project_vertex>",
        `
 world=(modelMatrix*instanceMatrix*vec4(transformed,1.)).xyz;
 #include <project_vertex>`,
      );
    s.fragmentShader =
      `varying vec3 world;uniform float phase;uniform vec3 sunDir;${noise}${lampLight}` +
      s.fragmentShader
        .replace(
          "#include <color_fragment>",
          `
 #include <color_fragment>
 vec3 up=normalize((vec4(vNormal,0.)*viewMatrix).xyz);
 float far=length(vViewPosition),near=1.-smoothstep(16.,52.,far);
 if(world.y<.2&&up.y>.9){
  vec3 tint=diffuseColor.rgb;
  if(tint.g>tint.r*1.15&&tint.g>tint.b){
   // Mown grass: broad stripes, patches and single tufts.
   float tuft=randCell(floor(world.xz*24.));
   diffuseColor.rgb*=.72+.34*blot(world.xz*.45)+.22*blot(world.xz*3.1)+near*(tuft-.5)*.4;
   diffuseColor.rgb*=1.+townAt(world.xz)*.08*(step(.5,fract(world.x*.25))-.5);
  }else if(tint.r>.6){
   // Granite kerbs in lengths.
   float run=(world.x+world.z)/.915;
   diffuseColor.rgb*=.66+.18*randCell(vec2(floor(run),4.))+.1*randCell(floor(world.xz*60.))*near;
   diffuseColor.rgb*=1.-.5*near*(1.-smoothstep(.008,.02,abs(fract(run)-.5)));
  }else if(tint.r>.2){
   // Staggered concrete flags, worn smooth and stained along the middle.
   vec2 s=world.xz/vec2(.6,.9);
   s.y+=.5*mod(floor(s.x),2.);
   vec2 j=(.5-abs(fract(s)-.5))*vec2(.6,.9);
   float px=length(fwidth(world.xz))*.7+.001;
   float gap=1.-smoothstep(.005,.007+px,min(j.x,j.y));
   float tone=randCell(floor(s));
   float stain=blot(world.xz*.33)*.6+blot(world.xz*1.7)*.4;
   diffuseColor.rgb*=mix(vec3(1.),mix(vec3(1.06,1.,.92),vec3(.9,.95,1.02),tone),.6);
   diffuseColor.rgb*=.8+.16*(tone-.5)*(.3+.7*near)+.3*stain;
   diffuseColor.rgb*=1.+near*.16*(randCell(floor(world.xz*90.))-.5);
   vec2 gum=floor(world.xz*2.7);
   vec2 spot=fract(world.xz*2.7)-.25-.5*vec2(randCell(gum),randCell(gum+5.));
   diffuseColor.rgb*=1.-.3*near*step(.8,randCell(gum+9.))*(1.-smoothstep(.04,.07,length(spot)));
   // No two flags lie quite level, and their edges are rounded off.
   vec2 tip=(vec2(tone,randCell(floor(s)+31.))-.5)*.11;
   vec2 rim=(fract(s)-.5)*2.;
   tip+=sign(rim)*smoothstep(vec2(.93,.95),vec2(.985),abs(rim))*-.5*near;
   diffuseColor.rgb*=clamp(1.-dot(tip,sunDir.xz)/max(sunDir.y,.3)*smoothstep(0.,.2,sunDir.y),.6,1.5);
   diffuseColor.rgb*=1.-.5*gap*(1.-smoothstep(20.,46.,far));
  }
 }else if(distance(diffuseColor.rgb,vec3(.147,.102,.067))<.01){
  // Bark: long cracked plates, with paler patches of lichen.
  float turn=atan(up.x,up.z)*2.2;
  vec2 plate=vec2(turn*4.+blot(vec2(turn*2.,world.y*2.))*2.,world.y*2.6);
  diffuseColor.rgb*=mix(.85,.45+.95*blot(plate)*(.6+.8*blot(plate*vec2(3.,2.))),1.-smoothstep(12.,34.,far));
  diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.16,.17,.11),.4*smoothstep(.62,.8,blot(world.yz*1.7+world.x)));
 }else if(up.y>.3&&up.y<.94&&world.y>7.){
  // Welsh slates on the pitched roofs.
  float across=abs(up.x)>abs(up.z)?world.z:world.x;
  vec2 s=vec2(across/.34,world.y/.19);
  s.x+=.5*mod(floor(s.y),2.);
  float px=fwidth(s.y),seen=1.-smoothstep(.25,.8,px);
  diffuseColor.rgb*=.84+.3*randCell(floor(s))*seen+.14*blot(world.xz*.3);
  diffuseColor.rgb*=1.-seen*(.42*(1.-smoothstep(.0,.2+px,fract(s.y)))+.25*(1.-smoothstep(.02,.08,fract(s.x))));
 }`,
        )
        .replace(
          "#include <opaque_fragment>",
          `outgoingLight+=diffuseColor.rgb*lampGlow(world)*smoothstep(.15,-.65,phase)*(.6+2.6*max(0.,up.y));
 #include <opaque_fragment>`,
        );
  };
  return stone;
}
// A hipped roof over a unit square, with its ridge running along z.
export function hip() {
  const a = [-0.5, 0, -0.5],
    b = [0.5, 0, -0.5],
    c = [0.5, 0, 0.5],
    d = [-0.5, 0, 0.5],
    n = [0, 1, -0.2],
    s = [0, 1, 0.2];
  const g = new T.BufferGeometry();
  g.setAttribute("position", new T.Float32BufferAttribute([b, a, n, d, c, s, a, d, s, a, s, n, c, b, n, c, n, s].flat(), 3));
  g.setAttribute("uv", new T.Float32BufferAttribute(new Float32Array(36), 2));
  g.computeVertexNormals();
  return g;
}
