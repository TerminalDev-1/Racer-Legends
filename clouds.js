import * as T from "three";

// Clouds with real volume. Rays march through a layer of air between 1.1 and
// 3.4 km up, and at every step a second march towards the sun finds how much
// light is left. That is far too much work for one frame, so the whole sky is
// painted into a panorama a tile at a time, and the sky reads that instead.
const WIDE = 1536,
  TALL = 400,
  COLUMNS = 24,
  ROWS = 8,
  TILES = COLUMNS * ROWS;
export const deck = 1700;
// The block of cloud shapes, for anything else made of cloud.
export const billows = { value: null };

// Where a direction lands in the panorama. Rows bunch up near the horizon,
// where a road game spends its time looking.
export const panorama = `
 vec2 unwrap(vec3 ray){
  return vec2(atan(ray.z,ray.x)*.15915494+.5,sqrt(asin(clamp(ray.y,0.,1.))*.63661977));
 }`;

const vertexShader = "varying vec2 st;void main(){st=position.xy*.5+.5;gl_Position=vec4(position.xy,0.,1.);}";

// A repeating block of billows: R holds the cloud shapes, GBA finer and finer
// round cells that eat into their edges.
const shapes = `
 varying vec2 st;uniform float slice;
 vec3 scatter(vec3 p){
  uvec3 q=uvec3(ivec3(p))*uvec3(1597334673u,3812015801u,2798796415u);
  uint n=(q.x^q.y^q.z);
  return vec3(n*1597334673u,n*3812015801u,n*2798796415u)*(1./4294967295.);
 }
 float cells(vec3 p,float f){
  p*=f;vec3 id=floor(p),w=p-id;float near=1.;
  for(int x=-1;x<=1;x++)for(int y=-1;y<=1;y++)for(int z=-1;z<=1;z++){
   vec3 o=vec3(x,y,z);
   vec3 d=o+scatter(mod(id+o,f)+f*7.)-w;
   near=min(near,dot(d,d));
  }
  return 1.-sqrt(near);
 }
 float slope(vec3 id,vec3 w,vec3 o,float f){return dot(scatter(mod(id+o,f)+f*3.)*2.-1.,w-o);}
 float gradient(vec3 p,float f){
  p*=f;vec3 id=floor(p),w=p-id,u=w*w*w*(w*(w*6.-15.)+10.);
  vec2 e=vec2(0.,1.);
  return mix(mix(mix(slope(id,w,e.xxx,f),slope(id,w,e.yxx,f),u.x),mix(slope(id,w,e.xyx,f),slope(id,w,e.yyx,f),u.x),u.y),
   mix(mix(slope(id,w,e.xxy,f),slope(id,w,e.yxy,f),u.x),mix(slope(id,w,e.xyy,f),slope(id,w,e.yyy,f),u.x),u.y),u.z);
 }
 void main(){
  vec3 p=vec3(st,slice);
  float soft=0.,size=1.,f=4.;
  for(int i=0;i<5;i++){soft+=size*gradient(p,f);size*=.55;f*=2.;}
  soft=clamp(soft*.62+.5,0.,1.);
  float a=cells(p,4.),b=cells(p,8.),c=cells(p,16.),d=cells(p,32.);
  float round=a*.625+b*.25+c*.125;
  // Round cells push up through soft noise, which gives heaped tops.
  float shape=clamp((soft-(round-1.)*.75)/(1.-(round-1.)*.75)-.12,0.,1.);
  shape=mix(soft,clamp(round+(soft-.5)*.9,0.,1.),.62);
  gl_FragColor=vec4(shape,b*.625+c*.25+d*.125,c*.7+d*.3,soft);
 }`;

const march = `
 varying vec2 st;
 uniform highp sampler3D volume;
 uniform vec3 light;
 uniform vec2 drift;
 uniform float cover,seconds;
 const float base=1100.,top=3400.,planet=900000.;
 const float PI=3.14159265;
 float squeeze(float v,float lo,float hi){return clamp((v-lo)/(hi-lo),0.,1.);}
 // How high a point stands above the curved ground.
 float altitude(vec3 p){return p.y+dot(p.xz,p.xz)/(2.*planet);}
 float crowd(vec2 p){
  // Banks of cloud and open gaps between them, several kilometres wide.
  float wide=texture(volume,vec3(p/31000.,.31)).a,mid=texture(volume,vec3(p/11500.+.4,.72)).a;
  return clamp((wide*.55+mid*.45-.5)*1.9+.5,0.,1.);
 }
 float density(vec3 p,float h,float fill,bool fine){
  if(h<=0.||h>=1.)return 0.;
  vec3 q=vec3(p.x+drift.x,p.y*1.2,p.z+drift.y);
  // Tops lean downwind.
  q.x+=h*420.;
  vec4 n=texture(volume,q/5600.);
  // A level base, then heaps that narrow as they climb. An overcast sky
  // flattens into a sheet.
  float rise=h/mix(.3+.75*fill,.6,cover*cover);
  float taper=1.-smoothstep(.12,1.,rise);
  float foot=smoothstep(0.,.07,h+.03*(n.g-.5));
  float d=squeeze(n.r,1.-fill*(.42+.58*taper),1.)*foot*step(rise,1.);
  if(d<=0.)return 0.;
  if(!fine)return min(1.,d*3.2);
  vec4 m=texture(volume,q/1450.+vec3(0.,-seconds*.0012,0.));
  vec4 k=texture(volume,q/410.+m.rga*.08);
  float rough=clamp((m.g*.42+m.b*.16+k.g*.42-.5)*2.5+.5,0.,1.);
  // Wisps hang below, cauliflower heads pile up on top.
  rough=mix(rough,1.-rough,clamp(h*7.,0.,1.));
  return min(1.,squeeze(d,rough*.46*(1.-.4*cover),1.)*4.);
 }
 float fillAt(vec2 p){
  float c=crowd(p+drift);
  return clamp(mix(.15,.74,cover)+.2*smoothstep(.75,.95,cover)+(c-.5)*mix(1.25,.2,cover),0.,.95);
 }
 float lobe(float c,float g){return (1.-g*g)/pow(1.+g*g-2.*g*c,1.5);}
 void main(){
  float az=(st.x-.5)*2.*PI,el=st.y*st.y*PI*.5;
  vec3 ray=vec3(cos(az)*cos(el),sin(el),sin(az)*cos(el));
  // Where the ray meets the layer over a gently curved ground.
  float a=dot(ray.xz,ray.xz)/(2.*planet)+1e-9,b=ray.y;
  float from=(-b+sqrt(b*b+4.*a*base))/(2.*a),to=(-b+sqrt(b*b+4.*a*top))/(2.*a);
  to=min(to,from+26000.);
  // Long strides through clear air, short ones once inside a cloud.
  float stride=(to-from)/52.,small=stride*.25;
  // Ordered offsets hide the gaps between steps.
  float jitter=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));
  float c=dot(ray,light);
  // Thin edges throw light forward, hence the silver lining around the sun.
  float sharp=min(mix(lobe(c,.82)*.55+lobe(c,.35)*.45,lobe(c,-.22),.3),14.);
  float broad=mix(lobe(c,.4),lobe(c,-.1),.45);
  float through=1.,direct=0.,fillLight=0.;
  float t=from+small*jitter;
  int empty=9;
  float fill=0.;
  for(int i=0;i<170;i++){
   if(t>to)break;
   vec3 p=ray*t;
   float h=(altitude(p)-base)/(top-base);
   if(empty>6){
    fill=fillAt(p.xz);
    if(density(p,h,fill,false)<=0.){t+=stride;continue;}
    t=max(from+small*jitter,t-stride+small);empty=0;continue;
   }
   float d=density(p,h,fill,true);
   if(d<=.004)empty++;
   else{
    empty=0;
    // Look back towards the sun in growing strides.
    float shade=0.,s=38.,reach=0.;
    for(int j=0;j<5;j++){
     vec3 q=p+light*(reach+s*.5);
     float g=(altitude(q)-base)/(top-base);
     if(g>1.||g<0.)break;
     shade+=density(q,g,fill,j<2)*s;
     reach+=s;s*=2.;
    }
    float tau=shade*.0135;
    // Light that has bounced more than once reaches deeper and spreads wider.
    float lit=.85*exp(-tau)*sharp+.3*exp(-tau*.3)*broad+.15*exp(-tau*.06)*(.7+.3*broad);
    // Creases lose the light that scattered out before reaching them.
    lit*=mix(1.-exp(-d*3.2-.25),1.,clamp(.35+c*.6,0.,1.));
    float open=mix(.3,1.,smoothstep(0.,.5,h))*(.45+.55*exp(-d*1.6));
    float w=1.-exp(-d*small*.021);
    direct+=through*w*lit;fillLight+=through*w*open;
    through*=1.-w;
    if(through<.012){through=0.;break;}
   }
   t+=small;
  }
  // Ice wisps far above, combed out by the wind.
  vec2 up=(ray.xz/(ray.y+.06))*8200.+drift;
  vec2 comb=vec2(up.x*.28+up.y*.12,up.y)/21000.;
  float bend=texture(volume,vec3(up/61000.,.5)).a-.5;
  float wisp=texture(volume,vec3(comb+bend*.3,.16)).a*.6+texture(volume,vec3(comb*vec2(2.1,3.7)+bend*.6,.55)).a*.27+texture(volume,vec3(comb*vec2(4.,11.)+bend*.8,.85)).a*.13;
  float patches=texture(volume,vec3(up/47000.+.2,.93)).a;
  wisp=smoothstep(.5,.78,wisp+(patches-.53)*.8)*smoothstep(.03,.2,ray.y)*(.75+.25*broad);
  // Sunlight, light from the sky, wisps, and how much shows through. The sky
  // adds the colours, so dusk can redden between two paintings.
  gl_FragColor=vec4(direct,fillLight,wisp,through);
 }`;

export function clouds(renderer, uniforms) {
  const screen = new T.Scene(),
    flat = new T.OrthographicCamera(-1, 1, 1, -1, 0, 1);
  const triangle = new T.Mesh(new T.BufferGeometry());
  triangle.geometry.setAttribute("position", new T.Float32BufferAttribute([-1, -1, 0, 3, -1, 0, -1, 3, 0], 3));
  triangle.frustumCulled = false;
  screen.add(triangle);
  const bare = { vertexShader, depthTest: false, depthWrite: false };
  function paint(material, target, layer = 0) {
    triangle.material = material;
    renderer.setRenderTarget(target, layer);
    renderer.render(screen, flat);
  }

  const size = 128;
  const volume = new T.WebGL3DRenderTarget(size, size, size, { depthBuffer: false });
  Object.assign(volume.texture, {
    minFilter: T.LinearFilter,
    magFilter: T.LinearFilter,
    wrapS: T.RepeatWrapping,
    wrapT: T.RepeatWrapping,
    wrapR: T.RepeatWrapping,
  });
  const maker = new T.ShaderMaterial({ ...bare, uniforms: { slice: { value: 0 } }, fragmentShader: shapes });
  for (let i = 0; i < size; i++) {
    maker.uniforms.slice.value = (i + 0.5) / size;
    paint(maker, volume, i);
  }
  maker.dispose();
  billows.value = volume.texture;

  const type = renderer.extensions.has("EXT_color_buffer_float") ? T.HalfFloatType : T.UnsignedByteType;
  const skies = Array.from({ length: 3 }, () => {
    const target = new T.WebGLRenderTarget(WIDE, TALL, { type, depthBuffer: false, wrapS: T.RepeatWrapping });
    target.scissorTest = true;
    return { target, drift: new T.Vector2(), sun: new T.Vector3(), cover: -1 };
  });
  const brush = new T.ShaderMaterial({
    ...bare,
    uniforms: {
      volume: { value: volume.texture },
      light: { value: new T.Vector3(0, 1, 0) },
      drift: { value: new T.Vector2() },
      cover: { value: 0 },
      seconds: { value: 0 },
    },
    fragmentShader: march,
  });
  let [before, after, next] = skies,
    tile = 0,
    beat = 0,
    worked = 0,
    cut = true;
  const drift = new T.Vector2(),
    light = new T.Vector3();
  function begin(seconds) {
    tile = 0;
    next.drift.copy(drift);
    next.sun.copy(uniforms.sunDir.value);
    next.cover = uniforms.cover.value;
    brush.uniforms.light.value.copy(light);
    brush.uniforms.drift.value.copy(drift);
    brush.uniforms.cover.value = next.cover;
    brush.uniforms.seconds.value = seconds;
  }
  function work(count) {
    const w = WIDE / COLUMNS,
      h = Math.ceil(TALL / ROWS);
    for (; count > 0 && tile < TILES; count--, tile++) {
      next.target.scissor.set((tile % COLUMNS) * w, Math.floor(tile / COLUMNS) * h, w, h);
      paint(brush, next.target);
    }
  }
  const turn = () => ([before, after, next] = [after, next, before]);
  return (seconds, eye) => {
    const held = renderer.getRenderTarget();
    // The wind, and the driver's own travel, slide the clouds overhead.
    drift.set(eye.x + seconds * 26, eye.z + seconds * 7);
    const { sunDir, cover } = uniforms;
    // Cloud keeps its glow from below until the sun is well down. After that
    // the moon, opposite the sun, takes over.
    light.copy(sunDir.value);
    if (light.y < -0.13) light.negate();
    else light.y = Math.max(light.y, 0.02);
    light.normalize();
    // Somebody changed the hour, or travelled: paint the new sky at once.
    const stale = after.cover < 0 || after.sun.dot(sunDir.value) < 0.985 || after.drift.distanceTo(drift) > 900;
    if (stale) {
      begin(seconds);
      work(TILES);
      turn();
      begin(seconds);
      cut = true;
    } else {
      // Every other frame. The street capture takes the ones in between. New
      // weather gets a few tiles in every frame, so it is there in seconds.
      // The whole sky at once would hold up the game.
      if (Math.abs(after.cover - cover.value) > 0.12) work(3);
      else if (++beat % 2) {
        // Thirty tiles a second however slow the computer is. Any later and
        // the sun has moved too far, and the whole sky has to be done at once.
        work(Math.min(4, Math.max(1, Math.round((seconds - worked) * 30))));
        worked = seconds;
      }
      if (tile >= TILES) {
        turn();
        begin(seconds);
        cut = false;
      }
    }
    uniforms.cloudsBefore.value = before.target.texture;
    uniforms.cloudsAfter.value = after.target.texture;
    uniforms.slipBefore.value.subVectors(drift, before.drift);
    uniforms.slipAfter.value.subVectors(drift, after.drift);
    uniforms.turn.value = cut ? 1 : tile / TILES;
    renderer.setRenderTarget(held);
  };
}
