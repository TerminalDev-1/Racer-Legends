import * as T from "three";

// Repeat a deterministic volume of value noise. The GPU interpolates eight
// neighbours per sample, including across the wrap seam.
function weatherNoise() {
  const size = 64,
    data = new Uint8Array(size ** 3);
  let seed = 7331;
  for (let i = 0; i < data.length; i++) {
    seed = (Math.imul(seed, 1664525) + 1013904223) >>> 0;
    data[i] = seed >>> 24;
  }
  const tex = new T.Data3DTexture(data, size, size, size);
  tex.format = T.RedFormat;
  tex.minFilter = tex.magFilter = T.LinearFilter;
  tex.wrapS = tex.wrapT = tex.wrapR = T.RepeatWrapping;
  tex.needsUpdate = true;
  return tex;
}

const vertexShader = `
  varying vec2 uvScreen;
  varying vec3 direction;
  uniform mat3 basis;
  uniform vec2 lens;
  void main(){
    uvScreen=position.xy*.5+.5;
    direction=basis*vec3(position.xy*lens,-1.);
    gl_Position=vec4(position.xy,0.,1.);
  }`;
const shared = `
  varying vec2 uvScreen;
  varying vec3 direction;
  uniform vec3 eye, solar;
  uniform float seconds;
  const vec3 sunlight=vec3(1.,.57,.27);
  const vec3 horizon=vec3(.22,.34,.55);
  const float base=96., top=264.;
  float glare(vec3 ray){return max(dot(ray,solar),0.);}
  vec3 air(vec3 ray){
    return horizon+sunlight*pow(glare(ray),12.)*.32;
  }
`;

const volume =
  shared +
  `
  uniform highp sampler3D weather;
  float noiseAt(vec3 p){return texture(weather,p/64.).r;}
  float density(vec3 p){
    float h=(p.y-base)/(top-base);
    float profile=smoothstep(.0,.18,h)*(1.-smoothstep(.44,1.,h));
    vec3 q=(p+vec3(4.5*seconds,0.,1.4*seconds))*vec3(.009,.012,.009);
    q+=.22*vec3(noiseAt(3.*q),noiseAt(3.*q+13.),noiseAt(3.*q+41.));
    float mass=.48*noiseAt(q)+.27*noiseAt(q*2.19+7.)+.15*noiseAt(q*5.1)+.10*noiseAt(q*15.8);
    // Two banks on the flight path make the climb and descent pass through mist.
    float bank=1.-smoothstep(40.,185.,length(vec2(p.x,min(abs(p.z+430.),abs(p.z+1870.)))));
    return max(0.,mass-.448+.19*bank-.38*(1.-profile))*profile;
  }
  void main(){
    vec3 ray=normalize(direction);
    float y=abs(ray.y)<.0001?.0001:ray.y;
    vec2 span=(vec2(base,top)-eye.y)/y;
    float start=max(0.,min(span.x,span.y));
    float end=min(2200.,max(span.x,span.y));
    if(end<=start){gl_FragColor=vec4(0.,0.,0.,1.);return;}
    float jitter=fract(52.982*fract(dot(gl_FragCoord.xy,vec2(.06711,.00584))));
    float forward=pow(glare(ray),14.);
    float through=1.;
    vec3 scatter=vec3(0.);
    // Bias samples toward the viewer when looking along the cloud deck.
    for(int i=0;i<STEPS;i++){
      float f=float(i)/float(STEPS),g=(float(i)+1.)/float(STEPS);
      float a=mix(start,end,f*(.46+.54*f)),b=mix(start,end,g*(.46+.54*g));
      float d=mix(a,b,jitter);
      vec3 p=eye+ray*d;
      float rho=density(p);
      if(rho>.001){
        float shade=density(p+solar*11.)*18.+density(p+solar*34.)*40.+density(p+solar*76.)*58.;
        float light=exp(-shade*.18);
        float height=clamp((p.y-base)/(top-base),0.,1.);
        vec3 ambient=mix(vec3(.035,.063,.13),vec3(.22,.345,.56),height);
        vec3 lit=ambient+sunlight*(light*1.12+.18*exp(-shade*.05))*(.76+forward*.68);
        lit=mix(lit,air(ray),1.-exp(-.00048*d));
        float opacity=1.-exp(-rho*(b-a)*.19);
        scatter+=through*lit*opacity;
        through*=1.-opacity;
        if(through<.012)break;
      }
    }
    gl_FragColor=vec4(scatter,through);
  }`;

const composite =
  shared +
  `
  uniform sampler2D image,depthMap,clouds;
  uniform vec2 clipRange;
  vec3 atmosphere(vec3 ray){

    float blue=1.-exp(-max(0.,ray.y)*6.8);
    vec3 sky=mix(air(ray)+vec3(.53,.16,.04),vec3(.012,.108,.34),blue);
    float angle=length(ray-solar);
    sky+=sunlight*(.009/(.002+angle*angle)+9.*(1.-smoothstep(.012,.015,angle)));
    return sky;
  }
  void main(){
    vec3 ray=normalize(direction);
    float depth=texture2D(depthMap,uvScreen).x;
    float distanceToSurface=length(direction)*clipRange.x*clipRange.y/
      (clipRange.y*(1.-depth)+depth*clipRange.x);
    vec3 surface=texture2D(image,uvScreen).rgb;
    vec3 sky=atmosphere(ray);
    float haze=1.-exp(-max(0.,distanceToSurface-45.)*.0014);
    vec3 color=depth>=.999999?sky:mix(surface,mix(air(ray),sky,smoothstep(650.,1750.,distanceToSurface)),haze);
    vec2 pixel=.78/vec2(textureSize(clouds,0));
    vec4 cloud=.36*texture2D(clouds,uvScreen)+.16*(
      texture2D(clouds,uvScreen+pixel)+texture2D(clouds,uvScreen-pixel)+
      texture2D(clouds,uvScreen+vec2(pixel.x,-pixel.y))+texture2D(clouds,uvScreen+vec2(-pixel.x,pixel.y)));
    // The cockpit and jet stay at native resolution. In the layer, limit
    // extinction on close surfaces to the length of air in front of them.
    float crossing=clamp((eye.y-base)/8.,0.,1.)*clamp((top-eye.y)/8.,0.,1.);
    float weight=smoothstep(48.,110.,distanceToSurface);
    weight=max(weight,crossing*(1.-exp(-distanceToSurface*.005)));
    if(eye.y<base && ray.y>0. && eye.y+ray.y*distanceToSurface<base)weight=0.;
    color=mix(color,cloud.rgb+color*cloud.a,weight);
    vec2 offset=uvScreen-.5;
    color*=.87;
    color+=vec3(1.,.59,.26)*.042*pow(glare(ray),14.)*cloud.a;
    color*=1.-.38*dot(offset,offset);
    gl_FragColor=vec4(color,1.);
    #include <tonemapping_fragment>
    #include <colorspace_fragment>
  }`;

// The volume has no hard edges. Sample it at lower resolution, then compose
// against the full-size depth buffer before the renderer's ACES display curve.
export function flightSky(renderer, sun) {
  const type = renderer.extensions.has("EXT_color_buffer_float") ? T.HalfFloatType : T.UnsignedByteType;
  const frame = new T.WebGLRenderTarget(1, 1, { type, depthTexture: new T.DepthTexture(1, 1) });
  const deck = new T.WebGLRenderTarget(1, 1, { type, depthBuffer: false });
  const uniforms = {
    weather: { value: weatherNoise() },
    seconds: { value: 0 },
    solar: { value: sun.position.clone().normalize() },
    eye: { value: new T.Vector3() },
    basis: { value: new T.Matrix3() },
    lens: { value: new T.Vector2() },
    image: { value: frame.texture },
    depthMap: { value: frame.depthTexture },
    clouds: { value: deck.texture },
    clipRange: { value: new T.Vector2() },
  };
  const low = renderer.userDataLowPower;
  const shader = (fragmentShader) =>
    new T.ShaderMaterial({
      vertexShader,
      fragmentShader,
      uniforms,
      depthTest: false,
      depthWrite: false,
      defines: { STEPS: low ? 22 : 36 },
    });
  const fog = shader(volume),
    finish = shader(composite);
  const screen = new T.Scene(),
    flat = new T.OrthographicCamera(-1, 1, 1, -1, 0, 1);
  const quad = new T.Mesh(new T.PlaneGeometry(2, 2), fog);
  screen.add(quad);
  return (scene, camera, time) => {
    const { width, height } = renderer.domElement;
    const scale = Math.min(0.66, Math.sqrt((low ? 96000 : 230400) / (width * height)));
    frame.setSize(width, height);
    deck.setSize(Math.max(1, Math.round(width * scale)), Math.max(1, Math.round(height * scale)));
    renderer.setRenderTarget(frame);
    renderer.render(scene, camera);
    const half = Math.tan((camera.fov * Math.PI) / 360);
    uniforms.lens.value.set(half * camera.aspect, half);
    uniforms.basis.value.setFromMatrix4(camera.matrixWorld);
    uniforms.eye.value.copy(camera.position);
    uniforms.clipRange.value.set(camera.near, camera.far);
    uniforms.seconds.value = time;
    quad.material = fog;
    renderer.setRenderTarget(deck);
    renderer.render(screen, flat);
    quad.material = finish;
    renderer.setRenderTarget(null);
    renderer.render(screen, flat);
  };
}
