// How skin, eyes, hair and clothes look: the shaders behind people.js. All
// patterns are worked out from where a point was while the body was sculpted,
// so seams, zips and buttons stay sharp however close the camera gets.
import * as T from "three";

const tools = `
float hash3(vec3 p){p=fract(p*vec3(.1031,.1030,.0973));p+=dot(p,p.yxz+33.33);return fract((p.x+p.y)*p.z);}
float grain(vec3 p){
  vec3 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);
  return mix(mix(mix(hash3(i),hash3(i+vec3(1,0,0)),f.x),mix(hash3(i+vec3(0,1,0)),hash3(i+vec3(1,1,0)),f.x),f.y),
    mix(mix(hash3(i+vec3(0,0,1)),hash3(i+vec3(1,0,1)),f.x),mix(hash3(i+vec3(0,1,1)),hash3(i+vec3(1,1,1)),f.x),f.y),f.z);
}
// Which way something grows over the surface, as seen by the camera.
vec3 uphill(float h,vec3 n){
  vec3 a=dFdx(-vViewPosition),b=dFdy(-vViewPosition),r=cross(b,n),s=cross(n,a);
  float det=dot(a,r);
  return (r*dFdx(h)+s*dFdy(h))/(abs(det)<1e-14?1e-14:det);
}
`;
const vertexHead = `
attribute float shade;attribute vec4 marks;
varying vec3 vRest;varying vec3 vFace;varying float vShade;varying vec4 vMarks;varying float vArm;
uniform float speak,cover;
`;
// The jaw drops a little with every word. Everything else stays where it is.
const vertexMain = `
#include <begin_vertex>
#ifdef COVERED
// Trousers make room for whatever hangs over them.
transformed-=normal*.014*smoothstep(cover-.03,cover+.005,position.y);
#endif
vRest=position;vFace=normal;vShade=shade;vMarks=marks;vArm=0.;
#ifdef USE_SKINNING
vArm=dot(skinWeight,vec4(lessThan(abs(skinIndex-5.5),vec4(.6)))+vec4(lessThan(abs(skinIndex-10.5),vec4(.6))));
#elif defined(JAW)
{
  float front=smoothstep(.01,.08,-position.z);
  // Open at the centre of the lips, keeping the corners together.
  float part=.0806+.0009*cos(min(abs(position.x)/.011,1.)*3.14159)+2.*position.x*position.x;
  float opening=1.-smoothstep(.003,.026,abs(position.x));
  float low=mix(1.-smoothstep(.048,.081,position.y),1.-smoothstep(part-.0007,part+.0007,position.y),opening)*smoothstep(.0,.04,position.y);
  transformed.y-=speak*low*mix(.35,1.,1.-smoothstep(.0,.05,abs(position.x)))*front;
  transformed.z+=speak*low*.3*front;
}
#endif
`;
const lights = {
  // Light goes into skin and comes out again a little further on, mostly red.
  skin: `
void RE_Direct_Person(const in IncidentLight l,const in vec3 p,const in vec3 n,const in vec3 v,const in vec3 c,const in PhysicalMaterial m,inout ReflectedLight r){
  RE_Direct_Physical(l,p,n,v,c,m,r);
  float nl=dot(n,l.direction);
  vec3 w=vec3(.5,.2,.12),wrap=max((nl+w)/(1.+w),0.);
  wrap=wrap*wrap-vec3(max(nl,0.)*max(nl,0.));
  r.directDiffuse+=max(wrap,0.)*l.color*BRDF_Lambert(m.diffuseColor)*vec3(.8,.55,.48);
}`,
  // Two bands of shine that run across the strands.
  hair: `
vec3 strands=vec3(0.,1.,0.);float jitter=0.;
void RE_Direct_Person(const in IncidentLight l,const in vec3 p,const in vec3 n,const in vec3 v,const in vec3 c,const in PhysicalMaterial m,inout ReflectedLight r){
  RE_Direct_Physical(l,p,n,v,c,m,r);
  vec3 h=normalize(l.direction+v);
  float lit=smoothstep(-.1,.45,dot(n,l.direction));
  float a=dot(normalize(strands+n*(jitter*.5-.12)),h),b=dot(normalize(strands+n*(jitter*.8+.14)),h);
  r.directSpecular+=l.color*lit*shine*(.03*pow(max(1.-a*a,0.),70.)+m.diffuseColor*.6*pow(max(1.-b*b,0.),18.)*(.4+.6*jitter));
}`,
};
function patch(material, { light, uniforms = {}, head = "", colour = "", bump = "", after = "", jaw, covered }) {
  material.onBeforeCompile = (s) => {
    Object.assign(s.uniforms, { speak: { value: 0 } }, uniforms);
    s.vertexShader = (jaw ? "#define JAW\n" : "") + (covered ? "#define COVERED\n" : "") + s.vertexShader.replace("#include <common>", "#include <common>\n" + vertexHead).replace("#include <begin_vertex>", vertexMain);
    const part = light ? "\n" + lights[light] + "\n#undef RE_Direct\n#define RE_Direct RE_Direct_Person\n" : "";
    s.fragmentShader = s.fragmentShader
      .replace("#include <common>", "#include <common>\nvarying vec3 vRest;varying vec3 vFace;varying float vShade;varying vec4 vMarks;varying float vArm;float rise=0.,gloss=1.,metal=0.,shine=1.;\n" + tools + head)
      .replace("#include <lights_physical_pars_fragment>", "#include <lights_physical_pars_fragment>" + part)
      .replace("#include <color_fragment>", "float px=max(length(dFdx(vRest)),length(dFdy(vRest)));\n" + colour)
      .replace("#include <roughnessmap_fragment>", "float roughnessFactor=clamp(roughness*gloss,.04,1.);")
      .replace("#include <metalnessmap_fragment>", "float metalnessFactor=metal;")
      .replace("#include <normal_fragment_maps>", "normal=normalize(normal-uphill(rise,normal));\n" + bump)
      .replace(
        "#include <aomap_fragment>",
        "float closed=clamp(vShade,0.,1.);reflectedLight.indirectDiffuse*=closed;reflectedLight.indirectSpecular*=closed*closed;reflectedLight.directDiffuse*=.45+.55*closed;reflectedLight.directSpecular*=closed;\n" + after,
      );
  };
  return material;
}
const value = (v) => ({ value: v });
const tint = (hex) => ({ value: hex?.isColor ? hex : new T.Color(hex) });

export function skin(colour, hair, { speak, hand = false, rough = 0.5 } = {}) {
  const m = new T.MeshStandardMaterial({ color: colour, roughness: rough });
  // A moving lip can expose the reverse side of the crease between the lips.
  if (speak) m.side = T.DoubleSide;
  m.customProgramCacheKey = () => "people-skin" + !!speak;
  return patch(m, {
    light: "skin",
    jaw: !!speak,
    uniforms: { hairColour: tint(hair), isHand: value(hand ? 1 : 0), ...(speak && { speak }) },
    head: "uniform vec3 hairColour;uniform float isHand,speak;",
    colour: `
      vec3 p=vRest;vec3 base=diffuseColor.rgb;
      float near=smoothstep(.004,.0008,px);
      float blotch=grain(p*55.)*.6+grain(p*140.+7.)*.4;
      vec3 c=base*mix(vec3(.96,.94,.93),vec3(1.03,1.04,1.05),blotch);
      // Blood close to the surface.
      c=mix(c,base*vec3(1.07,.7,.64),vMarks.w*.62);
      float lum=dot(base,vec3(.3,.5,.2));
      if(isHand>.5){
        vec3 palm=mix(base,vec3(.62,.36,.27),.45);
        c=mix(c,palm,smoothstep(.2,.8,-vFace.x)*step(p.y,-.25)*smoothstep(.45,.1,lum));
        c=mix(c,mix(base,vec3(.8,.5,.43),.45)*1.12,vMarks.y*.8);
        gloss*=mix(1.15,.5,vMarks.y);
        rise+=.00012*grain(vec3(p.x*120.,p.y*620.,p.z*120.))*near*(1.-vMarks.y);
      }else{
        vec3 lip=mix(base*vec3(.86,.47,.45),vec3(.42,.13,.12),.22);
        c=mix(c,lip*(.9+.2*grain(p*vec3(900.,120.,300.))),vMarks.x*.85);
        // Shaved, but not this minute.
        float dots=smoothstep(.35,.75,grain(p*1500.));
        float scalp=smoothstep(.125,.14,p.y);
        float beard=vMarks.z*mix(.5,.3+.5*dots,near)*(1.-scalp);
        c=mix(c,hairColour*.8,vMarks.z*scalp*mix(.72,.35+.6*dots,near)*smoothstep(.0,.9,vMarks.z));
        // Lashes, and the shade under them.
        vec3 q=vec3(abs(p.x)-.0318,p.y-.148,p.z+.0822);float ball=length(q),lash=smoothstep(.0148,.0134,ball)*step(q.z,0.);
        c=mix(c,mix(base*.3,vec3(.012,.008,.007),.6),lash*smoothstep(-.002,.0012,q.y)*.92);
        c=mix(c,base*vec3(.9,.62,.56),lash*smoothstep(.0,-.003,q.y)*.6);
        c=mix(c,mix(base*.42,hairColour,.55),beard*.5);
        float brow=vMarks.y*(.72+.28*grain(vec3(p.x*700.,p.y*1900.,0.)));
        c=mix(c,hairColour*1.15,brow*.93);
        // The line between the lips, and the dark behind it when they part.
        float gap=smoothstep(.0016,.0004,abs(p.y-.0806-2.*p.x*p.x))*smoothstep(.0262,.022,abs(p.x))*step(p.z,-.085);
        c=mix(c,vec3(.035,.008,.008),gap*(.35+.65*smoothstep(.0,.0015,speak)));
        gloss*=mix(1.,.62,vMarks.x)*mix(1.,1.25,vMarks.y);
        // The forehead and nose shine, the cheeks do not.
        gloss*=1.-.16*smoothstep(.035,.0,abs(p.x))*step(p.z,-.06);
        rise+=near*(.00009*grain(p*1250.)+.00005*grain(p*2600.)+.00035*brow*grain(vec3(p.x*700.,p.y*1900.,0.))+.0001*vMarks.x*grain(p*vec3(1700.,200.,400.)));
      }
      c*=mix(vec3(.78,.62,.56),vec3(1.),smoothstep(0.,.75,vShade));
      diffuseColor.rgb=c;`,
  });
}
export function eyeball(iris) {
  const m = new T.MeshStandardMaterial({ roughness: 0.09 });
  m.customProgramCacheKey = () => "people-eye";
  return patch(m, {
    uniforms: { iris: tint(iris) },
    head: "uniform vec3 iris;",
    colour: `
      vec3 p=vRest/.0121;
      float r=length(p.xy),a=atan(p.y,p.x);
      float fibre=grain(vec3(a*9.,r*5.,1.))*.6+grain(vec3(a*23.,r*9.,4.))*.4;
      vec3 c=vec3(.70,.655,.62);
      // A little red towards the corners.
      c=mix(c,vec3(.62,.36,.31),smoothstep(.5,1.,abs(p.x))*.45*(.6+.6*grain(p*vec3(5.,22.,5.))));
      vec3 i=iris*(.55+1.1*fibre)*(1.-.35*smoothstep(.3,.5,r))+iris*.5*smoothstep(.34,.22,r);
      i=mix(i,vec3(.004),smoothstep(.235,.21,r));
      i*=1.-.8*smoothstep(.45,.52,r);
      c=mix(i,c,smoothstep(.505,.555,r));
      // The upper lid keeps the top of the eye dark.
      c*=mix(1.,.3,smoothstep(.02,.42,p.y))*mix(1.,.72,smoothstep(.35,.95,abs(p.x)));
      diffuseColor.rgb=c;`,
  });
}
// kind: 0 strands, 1 short and dense, 2 curls, 3 knitted wool, 4 horsehair, 5 a scarf,
// 6 strands from a parting, 7 strands pulled back
export function hairy(colour, kind, speak) {
  // The inside shows past the far edge of a hairline.
  const m = new T.MeshStandardMaterial({ color: colour, roughness: kind === 3 || kind === 5 ? 0.95 : 0.62, side: T.DoubleSide });
  m.customProgramCacheKey = () => "people-hair" + !!speak;
  return patch(m, {
    light: "hair",
    jaw: !!speak,
    uniforms: { kind: value(kind), ...(speak && { speak }) },
    head: "uniform float kind;",
    colour: `
      vec3 p=vRest;float f=-p.z;
      // Thinner towards the hairline, down to single hairs.
      if(kind!=3.&&kind!=5.&&vMarks.x<.98&&vMarks.x<.06+.86*grain(vec3(atan(p.x,f+.032)*240.,p.y*(kind==1.?500.:130.),f*(kind==1.?500.:130.))))discard;
      float a=atan(p.x,f+.032),l=length(vec3(p.x,f+.032,p.y-.262));
      float near=smoothstep(.003,.0006,px);
      vec3 c=diffuseColor.rgb;
      if(kind==3.){
        float rib=.5+.5*sin(a*150.),row=.5+.5*sin(p.y*2600.);
        rise+=.0005*(rib*.7+rib*row*.5)*smoothstep(.0035,.001,px);
        c*=mix(1.,.72+.5*rib,near);shine=0.;
      }else if(kind==5.){
        rise+=.00016*grain(p*vec3(900.,900.,900.))*near;c*=.92+.14*grain(p*30.);shine=0.;
      }else{
        if(kind==6.){
          float w=smoothstep(0.,.05,f)*smoothstep(.165,.2,p.y);a=mix(a,f*13.+1.1*abs(p.x),w);
          // Where the two directions meet neither shows.
          near*=1.-3.8*w*(1.-w);
        }
        if(kind==7.&&f>-.125)a=atan(p.x,p.y-.12)*1.15;
        if(p.y<.11&&f<.02&&(kind==0.||kind==6.))a=p.x*9.;
        float bend=a+.12*grain(vec3(a*5.,l*18.,2.))+.02*grain(vec3(a*20.,l*60.,5.));
        float s=kind==2.?grain(p*430.):kind==1.?grain(p*vec3(1300.,500.,1300.)):grain(vec3(bend*85.,l*16.,f*4.));
        float t=kind==2.?grain(p*900.+3.):kind==1.?grain(p*2100.):grain(vec3(bend*240.,l*26.,f*6.));
        float lock=kind==0.||kind>3.?grain(vec3(bend*22.,l*9.,1.)):.5;
        jitter=mix(.5,s*.55+t*.45,near);
        shine=kind==1.?.25:kind==2.?.4:1.;
        c*=.5+.95*mix(.5,s*.6+t*.4,near)*(.65+.7*lock);
        c+=diffuseColor.rgb*.25*smoothstep(.04,.18,l)*lock;
        rise+=near*(.0011*s+.0005*t)+.0016*lock*mix(1.,near,step(5.5,kind)*step(kind,6.5))*smoothstep(.006,.002,px);
      }
      c*=.45+.55*smoothstep(0.,.8,vShade);
      diffuseColor.rgb=c;`,
    bump: `
      {vec3 g=uphill(length(vec3(vRest.x,-vRest.z+.032,vRest.y-.262)),normal);strands=normalize(g-normal*dot(g,normal)+vec3(0.,1e-5,0.));}`,
  });
}

// Words that are printed on things, one under the other.
const words = ["POLICE", "PARAMEDIC", "PC 2217", "PRESS"];
let print;
const printed = () => {
  if (print) return print;
  const c = Object.assign(document.createElement("canvas"), { width: 512, height: 512 }),
    d = c.getContext("2d");
  d.fillStyle = "#fff";
  d.textAlign = "center";
  d.textBaseline = "middle";
  d.font = "900 112px Arial";
  words.forEach((w, i) => d.fillText(w, 256, 66 + i * 128, 490));
  print = new T.CanvasTexture(c);
  print.anisotropy = 8;
  return print;
};
// Everything that is sewn. One shader knows every garment, because a switch on
// a number costs next to nothing and another program costs a pause.
const garments = ["slacks", "jacket", "coat", "polo", "tee", "shirt", "suit", "robe", "kurta", "jeans", "cargo", "vest", "belt", "radio", "pack", "apron", "shoe", "boot", "cap", "peaked", "corners", "hood", "glove", "rubber", "hoodie", "puffer", "overcoat"];
const is = Object.fromEntries(garments.map((n, i) => [n, i]));
const sewn = `
uniform int part;uniform float cover;uniform vec3 second,third;uniform float pattern,word,shoulder;uniform sampler2D inkMap;
float line(float d,float w,float px){return 1.-smoothstep(w-px*.5,w+px*.8,abs(d));}
float within(float v,float a,float b,float px){return smoothstep(a-px*.6,a+px*.6,v)*smoothstep(b+px*.6,b-px*.6,v);}
float letters(vec2 st,float row){
  float ink=texture2D(inkMap,vec2(clamp(st.x,0.,1.),1.-(row+1.-clamp(st.y,0.,1.))*.25)).a;
  return abs(st.x-.5)>.5||abs(st.y-.5)>.5?0.:ink;
}
// Threads over and under each other.
float weave(vec2 q){vec2 g=fract(q)-.5;float o=step(.5,fract((floor(q.x)+floor(q.y))*.5));return mix(1.-4.*g.x*g.x,1.-4.*g.y*g.y,o);}
`;
const colourOf = `
  if(vRest.y>cover+.05&&part<11)discard;
  vec3 p=vRest;float ax=abs(p.x),f=-p.z,front=step(.0,f),e=px;
  vec3 c=diffuseColor.rgb,silver=vec3(.60,.63,.65);
  float close=smoothstep(.0022,.0005,px),mid=smoothstep(.009,.002,px);
  // Down the sleeve: around it, and along it from the shoulder.
  float ux=ax-shoulder,uy=p.y-1.4;
  vec2 sl=vec2(.9048*ux+.4259*uy,-.4259*ux+.9048*uy);
  float arm=smoothstep(.4,.6,vArm),body=1.-arm,seam=line(vArm-.5,.06,e*9.)*step(1.2,p.y);
  // A place on the cloth, for the threads.
  vec2 q=arm>.5?vec2(atan(p.z,sl.x)*.052,sl.y):abs(vFace.x)>.75?vec2(p.z,p.y):vec2(p.x,p.y);
  float worn=grain(p*23.)*.6+grain(p*61.)*.4;
  c*=.9+.2*worn;
  float tape=0.,stitch=0.;
  rise+=.00022*weave(q*700.)*close;
  if(part==0){
    // Pressed trousers, with a belt.
    gloss=.95;
    float press=front*line(ax-.094-(.955-p.y)*.075,.0035,e)*step(p.y,.9);rise+=.0015*press;c*=1.+.12*press;
    stitch=line(p.z-.004,.0009,e)*step(.6,abs(vFace.x))*step(p.y,.99);
    float strap=within(p.y,1.004,1.036,e);c=mix(c,vec3(.018,.014,.012),strap);gloss=mix(gloss,.5,strap);
    float buckle=strap*front*line(ax,.02,e)*(1.-line(ax,.0135,e)*line(p.y-1.02,.0085,e));c=mix(c,silver,buckle);metal=buckle*.9;gloss=mix(gloss,.35,buckle);
  }else if(part==1){
    // Bomber jacket: shiny nylon, knitted edges and a zip.
    gloss=.62;rise+=.0009*grain(p*vec3(70.,38.,70.))*mid;
    float knit=max(max(step(p.y,1.032)*body,step(sl.y,-.452)*arm),step(1.468,p.y)*body);
    float rib=.5+.5*cos(arm>.5?q.x*1300.:atan(p.x,f)*95.);
    c=mix(c,second*(.6+.6*rib),knit);gloss=mix(gloss,1.1,knit);rise+=.0007*rib*knit*mid;
    float zip=line(p.x,.0065,e)*front*body;
    c=mix(c,second*.8,zip);
    float teeth=line(p.x,.0025,e)*front*body;
    c=mix(c,vec3(.42,.42,.44),teeth*(.6+.4*step(.5,fract(p.y*300.))));metal=teeth*.8;
    stitch=line(ax-.011,.0006,e)*front*body;
    // Slanted pockets.
    vec2 k=vec2(ax-.105,p.y-1.125);float s=k.x*.9+k.y*.42,t=-k.x*.42+k.y*.9;
    float flap=line(s,.0075,e)*line(t,.068,e)*front*body;
    c*=1.-.28*flap;rise+=.0012*flap;
    stitch=max(stitch,line(abs(s)-.0085,.0006,e)*line(t,.07,e)*front*body);
  }else if(part==2){
    // High visibility, with a dark yoke and tape that gives the light back.
    gloss=.75;
    float yoke=max(smoothstep(1.335-e,1.335+e,p.y+.05*abs(vFace.x)*body)*body,arm*smoothstep(-.062-e,-.062+e,sl.y));
    yoke=max(yoke,arm*step(sl.y,-.44));yoke=max(yoke,body*step(p.y,.945));
    c=mix(c,second,yoke);
    tape=body*max(within(p.y,1.005,1.055,e),within(p.y,1.135,1.185,e));
    tape=max(tape,body*within(ax,.083,.128,e)*step(1.185,p.y)*smoothstep(1.435,1.425,p.y)*step(abs(vFace.y),.75));
    tape=max(tape,arm*max(within(sl.y,-.225,-.18,e),within(sl.y,-.375,-.33,e)));
    float zip=line(p.x,.006,e)*front*body;
    c=mix(c,vec3(.03),zip);tape*=1.-zip;
    stitch=line(ax-.014,.0007,e)*front*body;
    float back=(1.-front)*body;
    float board=back*within(p.y,1.228,1.318,e)*step(ax,.1405);
    c=mix(c,second,board);tape*=1.-board;
    c=mix(c,vec3(.92),board*letters(vec2(p.x/.27+.5,(p.y-1.234)/.08),word));
    float chest=front*body*within(p.y,1.292,1.318,e)*within(p.x,-.128,-.03,e);
    c=mix(c,second,chest);tape*=1.-chest;
    c=mix(c,vec3(.92),chest*letters(vec2((-p.x-.079)/.09+.5,(p.y-1.292)/.026),word));
  }else if(part==3){
    // A polo shirt: pique, a placket and two buttons.
    rise+=.0003*grain(vec3(q*900.,1.))*close;
    float duty=step(.5,third.r+third.g+third.b);
    float placket=line(p.x,.0165,e)*front*step(1.33,p.y)*body;
    stitch=line(ax-.0165,.0006,e)*front*step(1.33,p.y)*body;
    vec2 b=vec2(p.x,mod(p.y-1.345,.05)-.025);
    float button=smoothstep(.0055+e,.0055-e,length(b))*placket;
    c=mix(c,second*.8,button);gloss=mix(gloss,.4,button);
    // Epaulettes, and a badge on the sleeve.
    float strap=within(ax,.075,.158,e)*line(p.z-.004,.021,e)*step(1.4,p.y)*duty;
    c=mix(c,second*.7,strap);c=mix(c,vec3(.75),strap*line(p.z-.004,.006,e)*within(ax,.105,.142,e)*step(.4,fract(ax*110.)));
    rise+=.002*strap;
    vec2 badge=vec2(p.z,sl.y+.1)*vec2(1.,.86);
    float crest=arm*step(0.,sl.x)*smoothstep(.029+e,.029-e,length(badge))*duty;
    c=mix(c,third*.12,crest);c=mix(c,third,crest*line(length(badge)-.025,.0016,e));
    c=mix(c,third*.9,crest*smoothstep(.011+e,.011-e,length(badge)));
    stitch=max(stitch,arm*line(sl.y+.188,.0008,e));
  }else if(part==4){
    if(pattern==1.)c=mix(c,second,step(.5,fract((arm>.5?sl.y:p.y)*17.)));
    if(pattern==3.){float d=length(vec2(p.x,(p.y-1.285)*1.05));c=mix(c,second,front*body*max(line(d-.052,.006,e),line(p.y-1.285,.007,e)*step(d,.05))*.9);}
    float neck=step(1.452,p.y)*body;
    rise+=.0004*(.5+.5*cos(atan(p.x,f)*120.))*neck*mid;
    stitch=max(arm*line(sl.y+.187,.0007,e),body*line(p.y-.935,.0007,e));
  }else if(part==5){
    if(pattern==2.){
      // Checks, woven from two sets of bands.
      vec2 w=q/.052,g=abs(fract(w)-.5);
      float u1=smoothstep(.3,.26,g.x),u2=smoothstep(.3,.26,g.y),thin=max(line(g.x-.42,.02,e*19.),line(g.y-.42,.02,e*19.));
      c=mix(c,second,(u1+u2)*.42);c=mix(c,vec3(.8,.76,.66),thin*.4);
    }else if(pattern==1.)c=mix(c,second,step(.72,fract(q.x*95.))*.55);
    float placket=front*body*step(p.y,1.455);
    stitch=line(ax-.0155,.0006,e)*placket;rise+=.0007*line(p.x,.0155,e)*placket;
    vec2 b=vec2(p.x,mod(p.y-.97,.082)-.041);
    float button=smoothstep(.0052+e,.0052-e,length(b))*placket;
    c=mix(c,vec3(.72,.7,.64),button);gloss=mix(gloss,.35,button);rise+=.001*button;
    vec2 k=vec2(p.x+.083,p.y-1.285);
    float pocket=max(line(abs(k.x)-.043,.0007,e)*step(abs(k.y),.05),line(abs(k.y)-.05,.0007,e)*step(abs(k.x),.043))*front*body;
    stitch=max(stitch,max(pocket,arm*max(line(sl.y+.44,.0008,e),line(sl.y+.497,.0008,e))));
    if(word>=0.){
      c=mix(c,vec3(.03),(1.-front)*body*letters(vec2(p.x/.26+.5,(p.y-1.27)/.085),word));
      c=mix(c,vec3(.03),front*body*letters(vec2((-p.x-.08)/.085+.5,(p.y-1.3)/.028),word));
    }
  }else if(part==6){
    // A suit. Where it is open there is a shirt and a tie.
    gloss=.9;
    float v0=clamp((p.y-1.17)/.3,0.,1.),wide=.0045+.062*v0;
    float open=front*body*step(1.166,p.y)*smoothstep(wide+.0025,wide-.0005,ax);
    open=max(open,step(1.452,p.y)*step(length(vec2(ax/1.06,f+.018)),.078)*body);
    c*=1.-.12*step(.5,fract(q.x*130.))*pattern;
    vec2 b=vec2(p.x,p.y-1.145);b.y=abs(b.y+.045)-.045;
    float button=smoothstep(.0085+e,.0085-e,length(b))*front*body;
    c=mix(c,vec3(.025),button);gloss=mix(gloss,.35,button);rise+=.0016*button;
    c*=1.-.6*line(p.x-.004,.0012,e)*front*step(p.y,1.168)*body;
    vec2 k=vec2(p.x+.088,p.y-1.318);k.y-=.1*k.x;
    float breast=front*body*line(k.y,.006,e)*step(abs(k.x),.034);
    c*=1.-.3*breast*line(abs(k.y)-.006,.001,e);
    float square=front*body*step(abs(k.x),.026)*within(k.y,.005,.017-.006*abs(sin(k.x*120.)),e)*step(.5,pattern);
    c=mix(c,vec3(.85),square);
    float flap=front*body*line(p.y-1.055,.02,e)*within(ax,.07,.142,e);rise+=.0012*flap;c*=1.-.35*flap*line(abs(p.y-1.055)-.02,.0013,e);
    for(int i=0;i<4;i++){float s=smoothstep(.0045+e,.0045-e,length(vec2(atan(p.z,sl.x)*.04-.06,sl.y+.485-float(i)*.013)))*arm;c=mix(c,vec3(.03),s);}
    vec3 cotton=vec3(.83,.83,.82)*(.94+.12*worn);
    // Collar points either side of the knot.
    cotton*=1.-.45*step(1.43,p.y)*line(ax-.012-(1.462-p.y)*.6,.0011,e)-.3*line(p.y-1.474,.001,e);
    float knot=1.452,w=p.y>knot-.03?mix(.0115,.0165,clamp((p.y-knot+.03)/.03,0.,1.)):mix(.033,.0125,clamp((p.y-1.17)/(knot-1.2),0.,1.));
    float tie=smoothstep(w+e,w-e,ax)*step(p.y,knot+.004)*front*step(third.r+third.g+third.b,2.5);
    vec3 silk=second*(.85+.3*step(.5,fract((p.x+p.y)*42.)));
    cotton*=1.-.4*line(ax-w-.002,.002,e)*step(p.y,knot);
    c=mix(c,mix(cotton,silk,tie),open);gloss=mix(gloss,mix(1.,.55,tie),open);
    rise+=open*.002*tie;
  }else if(part==7){
    gloss=.8;
    // Two white bands at the throat, and a sash for some.
    vec2 k=vec2(ax-.019-(1.43-p.y)*.12,p.y-1.375);
    float bands=front*body*step(abs(k.x),.0145)*step(abs(k.y),.068);
    float sash=front*body*within(p.x,.055,.135,e)*step(.5,pattern)*step(p.y,1.42);
    c=mix(c,second,sash);
    c=mix(c,vec3(.86),max(bands,step(1.468,p.y)*body));rise+=.0015*bands+.0015*sash;
    c*=1.-.3*arm*line(sl.y+.452,.003,e);
  }else if(part==8){
    float placket=line(p.x,.017,e)*front*step(1.2,p.y)*body;
    stitch=line(ax-.017,.0007,e)*front*step(1.2,p.y)*body;
    vec2 b=vec2(p.x,mod(p.y-1.21,.062)-.031);float button=smoothstep(.0048+e,.0048-e,length(b))*placket;
    c=mix(c,vec3(.5,.42,.25),button);
    float trim=max(arm*step(sl.y,-.468),max(step(1.47,p.y)*body,placket*.5));
    c=mix(c,c*vec3(.84,.8,.7),trim*(.5+.5*step(.5,fract(q.x*110.+floor(q.y*110.)*.5))));
  }else if(part==9){
    // Denim: white threads showing through blue ones, faded where it is worn.
    float twill=.5+.5*sin((q.x+q.y)*2600.);
    float faded=smoothstep(.16,.02,abs(f-.1)+.3*abs(p.y-.72))*.5+smoothstep(.09,.0,abs(p.y-.5))*front*.35;
    c*=.78+.34*grain(vec3(p.x*260.,p.y*36.,p.z*260.))+.1*twill*close;
    c=mix(c,c*1.7+vec3(.035,.05,.07),faded*(.4+.6*worn));
    rise+=.00022*twill*close;
    c*=1.-.35*line(p.z-.004,.0016,e)*step(.55,abs(vFace.x))*step(p.y,.99);
    float fly=front*line(p.x-.022+.35*max(0.,.93-p.y),.0007,e)*within(p.y,.89,1.0,e);
    float pocket=front*line(length(vec2(ax-.16,p.y-1.02))-.085,.0008,e)*step(p.y,1.0)*step(ax,.155);
    float rx=abs(ax-.078);
    float rear=(1.-front)*max(line(rx-.052,.0008,e)*within(p.y,.80,.94,e),(line(p.y-.94,.0008,e)+line(p.y-.785-.3*rx,.0008,e))*step(rx,.052));
    float hem=line(p.y-.135,.0008,e);
    c=mix(c,vec3(.45,.24,.07),max(max(fly,pocket),max(rear,hem))*.75*smoothstep(.004,.0008,px));
    // The belt through its loops.
    float strap=within(p.y,1.004,1.036,e);
    c=mix(c,vec3(.035,.022,.016),strap);gloss=mix(gloss,.55,strap);
    float buckle=strap*front*line(ax,.021,e)*(1.-line(ax,.014,e)*line(p.y-1.02,.0085,e));c=mix(c,silver,buckle);metal=buckle*.9;gloss=mix(gloss,.35,buckle);
  }else if(part==10){
    // Work trousers, with a pocket on each thigh.
    vec2 g=abs(fract(q*170.)-.5);rise+=.00025*step(.44,max(g.x,g.y))*close;
    float outer=step(.55,abs(vFace.x))*step(.1,ax);
    vec2 k=vec2(p.z,p.y-.69);
    float pocket=outer*smoothstep(.075+e,.075-e,abs(k.x))*smoothstep(.085+e,.085-e,abs(k.y));
    float rim=outer*max(line(abs(k.x)-.075,.0012,e)*step(abs(k.y),.085),line(abs(k.y)-.085,.0012,e)*step(abs(k.x),.075));
    float flap=outer*step(abs(k.x),.077)*line(k.y-.04,.0016,e);
    rise+=.0018*pocket;c*=1.-.45*max(rim,flap);
    float strap=within(p.y,1.002,1.036,e);c=mix(c,vec3(.02),strap);gloss=mix(gloss,.6,strap);
    c=mix(c,vec3(.12),strap*front*line(ax,.018,e));
    if(pattern==4.)tape=max(within(p.y,.30,.345,e),within(p.y,.42,.465,e));
  }else if(part==11){
    // Body armour.
    gloss=.85;rise+=.0004*weave(q*420.)*mid;
    tape=step(.5,pattern)*max(within(p.y,1.085,1.118,e),within(p.y,1.235,1.262,e));
    float ahead=step(.02,f),back=step(f,-.02);
    if(pattern==1.){
      // Blue and white squares between the two bands.
      float a=atan(p.x,f)*.17;vec2 k=floor(vec2(a,p.y-1.1775)/.0195);
      c=mix(c,mod(k.x+k.y,2.)<.5?vec3(.86):vec3(.02,.05,.2),within(p.y,1.158,1.197,e)*(1.-ahead));
    }
    c=mix(c,vec3(.02),ahead*line(p.x,.004,e));
    float board=back*within(p.y,1.285,1.372,e)*step(ax,.135);
    c=mix(c,second,board);
    c=mix(c,vec3(.93),board*letters(vec2(p.x/.25+.5,(p.y-1.290)/.077),0.));
    float chest=ahead*within(p.y,1.356,1.386,e)*within(p.x,-.135,-.035,e);
    c=mix(c,second,chest);tape*=1.-chest;
    c=mix(c,vec3(.93),chest*letters(vec2((-p.x-.085)/.095+.5,(p.y-1.356)/.03),0.));
    // Pockets and the webbing above them are darker.
    float pouch=ahead*step(abs(ax-.078),.044)*step(1.105,p.y)*step(p.y,1.292);
    c=mix(c,vec3(.022,.026,.035),pouch*step(.5,pattern));tape*=1.-pouch;
    stitch=ahead*line(abs(ax-.078)-.044,.0007,e)*step(1.105,p.y)*step(p.y,1.292);
  }else if(part==12){
    gloss=.55;rise+=.00025*grain(p*700.)*close;
    float buckle=step(.02,f)*step(ax,.029)*step(abs(p.y-1.),.021);
    c=mix(c,vec3(.22),buckle);metal=buckle*.7;gloss=mix(gloss,.5,buckle);
  }else if(part==13){
    gloss=.5;rise+=.00012*grain(p*1500.)*close;
    float lens=smoothstep(.0085+e,.0075-e,length(vec2(p.x,p.y-1.315)));
    c=mix(c,vec3(.012,.02,.05),lens);gloss=mix(gloss,.08,lens);
    c=mix(c,vec3(1.,.04,.03),smoothstep(.0028+e,.0022,length(vec2(p.x-.014,p.y-1.283))));
    float panel=step(abs(p.x-.092),.0145)*step(abs(p.y-1.366),.0098);c=mix(c,vec3(.10,.2,.15),panel);gloss=mix(gloss,.2,panel);
    c*=1.-.6*step(abs(p.x-.092),.014)*within(p.y,1.312,1.345,e)*step(.5,fract(p.y*240.));
  }else if(part==14){
    rise+=.0005*weave(q*330.)*mid;
    float pocket=step(.262,p.z)*within(p.y,1.055,1.245,e)*step(ax,.114);
    c=mix(c,second,pocket*.85);
    float zip=max(line(p.y-1.233,.0035,e)*step(.262,p.z)*step(ax,.105),line(abs(p.z-.205),.003,e)*step(1.19,p.y)*step(.09,p.z));
    c=mix(c,vec3(.02),zip);
    c=mix(c,third,step(.255,p.z)*step(abs(p.y-1.165),.013)*step(ax,.04));
    stitch=step(f,-.1)*line(ax-.108,.0007,e);
  }else if(part==15){
    rise+=.0005*weave(q*300.)*mid;
    float pocket=max(line(ax-.085,.0008,e)*within(p.y,.80,.93,e),line(p.y-.93,.0012,e)*step(ax,.085)+line(p.x,.0008,e)*within(p.y,.80,.93,e));
    stitch=max(pocket,line(ax-.143,.0008,e)*step(p.y,1.1));
    float tag=step(.02,f)*step(abs(p.x+.055),.03)*step(abs(p.y-1.295),.0115);
    c=mix(c,third,tag);c=mix(c,vec3(.05),tag*line(p.y-1.295,.0025,e)*step(abs(p.x+.055),.022)*step(.3,fract(p.x*210.)));gloss=mix(gloss,.4,tag);
  }else if(part==16||part==17){
    bool boot=part==17;
    float lift=.008*smoothstep(-.12,-.21,p.z);
    float sole=smoothstep(-.071+lift+e*.5,-.0735+lift-e*.5,p.y);
    float laces=step(p.z,0.)*step(-.115,p.z)*smoothstep(.0165+e,.0145-e,ax)*smoothstep(-.6,.2,vFace.y)*step(-.04,p.y);
    if(boot)laces=max(laces,step(p.z,-.02)*step(-.02,p.y)*step(ax,.014)*step(p.y,.15));
    gloss=boot?.5:.8;
    rise+=(boot?.0002:.0003)*grain(p*(boot?520.:700.))*close;
    if(!boot){
      c*=1.-.4*line(p.z+.132-.3*(p.y+.05),.0011,e)*step(p.y,-.02);
      vec2 k=vec2(p.z+.055,p.y+.03);
      c=mix(c,third,step(.6,abs(vFace.x))*line(k.y-.35*k.x-.004,max(.0065-.1*abs(k.x),0.),e)*step(abs(k.x),.06));
      c=mix(c,third*.8,step(.048,p.z)*step(-.04,p.y));
    }
    c=mix(c,boot?second*1.8:third,laces*(.55+.45*step(.4,fract(p.z*83.))));
    c=mix(c,second,sole);gloss=mix(gloss,1.1,sole);
    rise-=.0012*sole*step(.5,fract(p.z*95.))*(boot?1.:.4)*mid;
  }else if(part>=18&&part<=20){
    float co=.99595,si=.08988,v=(p.y-.2)*co-f*si,w=(p.y-.2)*si+f*co,a=atan(p.x,w);
    bool peak=w>.096&&v<(part==18?.011:-.0075);
    float crown=peak?0.:1.;
    if(part==18){
      c*=1.-.35*line(sin(a*3.),.02,e*30.)*crown;
      stitch=peak?line(fract(length(vec2(p.x,w-.05))*90.)-.5,.06,e*90.):0.;
      vec2 k=vec2(p.x,v-.036);float r=length(k*vec2(.9,1.2));
      c=mix(c,second,crown*step(0.,w)*max(line(r-.0135,.0025,e),line(k.x+k.y,.0025,e)*step(r,.013)));
      c*=1.-.5*smoothstep(.0035,.002,length(vec2(ax-.048,v-.052)));
      c=mix(c,second*.35,(1.-crown)*step(vFace.y,-.3));
    }else{
      float band=step(v,.0255)*step(-.018,v)*crown;
      if(part==19&&pattern==1.){
        vec2 k=floor(vec2(a*.098,v+.016)/.0122);
        c=mix(c,mod(k.x+k.y,2.)<.5?vec3(.85):vec3(.012,.014,.022),band);
      }else c=mix(c,second,band);
      if(peak){c=vec3(.012,.013,.016);gloss=.16;}
      stitch=crown*line(v-.0265,.0012,e);
      vec2 k=vec2(p.x,v-.036);float r=length(k*vec2(1.,.82)),star=.0175+.0022*cos(atan(k.x,k.y)*8.);
      float badge=step(0.,w)*crown*smoothstep(star+e,star-e,r);
      c=mix(c,third,badge);metal=badge*.85;gloss=mix(gloss,.32,badge);rise+=.0022*badge*smoothstep(.02,.012,r);
      float core=badge*smoothstep(.0085+e,.0085-e,r);c=mix(c,vec3(.03,.06,.22),core*.85);metal*=1.-core;
    }
  }else if(part==21){
    rise+=.0004*grain(p*520.)*close;gloss=1.05;
  }else if(part==22){
    // Thin gloves, tight over the hand.
    gloss=.45;rise+=.0006*grain(p*vec3(150.,90.,150.))*close;
    c*=.85+.3*grain(p*70.);
  }else if(part==23)gloss=.5;
  else if(part==24){
    // Brushed cotton: ribbed at the edges, a pouch in front, cords at the neck.
    gloss=1.08;rise+=.00035*grain(p*vec3(520.,160.,520.))*close;
    float knit=max(step(p.y,1.0)*body,step(sl.y,-.452)*arm),rib=.5+.5*cos(arm>.5?q.x*1200.:atan(p.x,f)*90.);
    c*=1.-.22*knit*(1.-rib);rise+=.0006*rib*knit*mid;
    float slope=.142-.3*max(0.,p.y-1.075);
    float pouch=front*body*max(line(ax-slope,.0009,e)*within(p.y,1.005,1.2,e),line(p.y-1.2,.0009,e)*step(ax,slope));
    stitch=pouch;c*=1.-.16*front*body*smoothstep(slope+.006,slope,ax)*smoothstep(slope-.012,slope,ax)*within(p.y,1.01,1.19,e);
    float cord=front*body*line(ax-.03-.02*(1.46-p.y),.0028,e)*within(p.y,1.315,1.455,e);
    c=mix(c,second,cord);rise+=.0016*cord;c=mix(c,vec3(.5),cord*step(p.y,1.327));
    float mark=front*body*step(.5,pattern);
    vec2 k=vec2(p.x,p.y-1.29);
    if(pattern==1.)c=mix(c,second,mark*step(abs(k.y),.021)*step(ax,.085)*step(.32,fract((p.x+k.y*.35)*34.)));
    if(pattern==2.)c=mix(c,second,body*within(p.y,1.215,1.3,e));
  }else if(part==25){
    // Down in tubes: shiny, with a line of stitches between two of them.
    gloss=.5;
    float tube=arm>.5?sl.y:p.y,line0=abs(fract(tube*15.5+.25)-.5)*2.;
    c*=1.-.45*smoothstep(.86,1.,line0);rise+=.0012*grain(p*vec3(120.,50.,120.))*mid;
    float zip=line(p.x,.006,e)*front*body;c=mix(c,second,zip);metal=zip*.4;
    if(pattern==1.)c=mix(c,second,smoothstep(1.30-e,1.30+e,p.y)*body+arm*step(-.12,sl.y));
  }else if(part==26){
    // Wool coat: a lapel, big buttons and a slit at the back.
    gloss=1.1;rise+=.0004*grain(p*420.)*close;c*=.86+.26*grain(p*260.);
    if(pattern==1.){vec2 g=abs(fract(q*vec2(16.,16.))-.5);c=mix(c,second,(line(g.x-.25,.02,e*16.)+line(g.y-.25,.02,e*16.))*.4);}
    float edge=front*body*line(p.x-.032,.0011,e)*step(p.y,1.37);
    float lapel=front*body*line(ax-.03-(p.y-1.25)*.36,.0014,e)*within(p.y,1.27,1.47,e);
    c*=1.-.5*max(edge,lapel);rise+=.0016*lapel;
    float open=front*body*smoothstep(.0025,-.0005,ax-(p.y-1.29)*.3)*step(1.29,p.y);c=mix(c,second,open);
    vec2 b=vec2(ax-.042*step(p.x,2.),mod(p.y-.92,.115)-.057);
    float button=smoothstep(.0105+e,.0105-e,length(b))*front*body*within(p.y,.92,1.25,e);
    c=mix(c,vec3(.035,.028,.022),button);gloss=mix(gloss,.4,button);rise+=.0018*button;
    float flap=front*line(p.y-1.03,.011,e)*within(ax,.085,.165,e);c*=1.-.2*flap;rise+=.0014*flap;
    c*=1.-.6*(1.-front)*line(p.x,.0016,e)*step(p.y,.86);
  }
  c*=1.-.28*seam*(part==4||part==5?0.:1.);
  c*=1.-.3*stitch*smoothstep(.004,.0012,px);rise-=.0006*stitch*close;
  // Reflective tape: glass beads that send light back where it came from.
  if(tape>0.){
    float beads=.9+.1*step(.5,fract((q.x+q.y)*260.))*mid;
    c=mix(c,silver*beads*1.15,tape);gloss=mix(gloss,.42,tape);metal=mix(metal,.35,tape);rise+=.0008*tape;
  }
  rise+=.00009*grain(p*900.)*close;
  diffuseColor.rgb=c;`;
export function cloth(part, { color, second = 0x15171b, third = 0x000000, pattern = 0, word = -1, rough = 0.88, woman = false, cover = 9 }) {
  const m = new T.MeshStandardMaterial({ roughness: rough });
  if (color?.isColor) m.color = color;
  else m.color.setHex(color ?? 0x777777);
  m.customProgramCacheKey = () => "people-cloth";
  return patch(m, {
    uniforms: { part: value(is[part]), second: tint(second), third: tint(third), pattern: value(pattern), word: value(word), shoulder: value(woman ? 0.156 : 0.18), inkMap: { value: printed() }, cover: value(cover) },
    head: sewn,
    covered: true,
    colour: colourOf,
  });
}
// People who wear the same thing share it.
const closet = new Map();
export function wearing(part, o) {
  const key = part + JSON.stringify(o, (k, v) => (v?.isColor ? "shared " + v.id : v));
  if (!closet.has(key)) closet.set(key, cloth(part, o));
  return closet.get(key);
}
