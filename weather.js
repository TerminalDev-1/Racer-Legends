import * as T from "three";
import { deck, panorama } from "./clouds.js";
export const climates = ["Sunny", "Cloudy", "Tornado", "Rain", "Fog", "Cloudy"];
// A minute on the clock takes three seconds, so a whole day is 72 minutes.
export const daySeconds = 24 * 60 * 3,
  weatherSeconds = 90;
const smooth = (v) => T.MathUtils.smoothstep(v, 0, 1);
export class Climate {
  hour = 10;
  seconds = 0;
  weatherTime = 0;
  index = 0;
  rain = 0;
  fog = 0;
  storm = 0;
  cover = 0.21;
  set(mode) {
    if (mode in { Day: 1, Evening: 1, Night: 1, Dawn: 1 })
      this.hour = { Day: 10, Evening: 17.7, Night: 23, Dawn: 6.2 }[mode];
    else {
      this.index = climates.indexOf(mode);
      this.weatherTime = 0;
    }
  }
  update(dt) {
    this.seconds += dt;
    this.hour = (this.hour + (24 * dt) / daySeconds) % 24;
    this.weatherTime += dt;
    while (this.weatherTime >= weatherSeconds) {
      this.weatherTime -= weatherSeconds;
      this.index = (this.index + 1) % climates.length;
    }
    const kind = climates[this.index],
      blend = 1 - Math.exp(-dt * 0.36);
    this.rain += ((kind === "Rain" ? 1 : kind === "Tornado" ? 0.3 : 0) - this.rain) * blend;
    this.storm += ((kind === "Tornado" ? 1 : 0) - this.storm) * blend;
    this.cover +=
      ((kind === "Sunny" ? 0.21 : kind === "Cloudy" ? 0.68 : 0.95) -
        this.cover) *
      blend;
    this.fog += ((kind === "Fog" ? 1 : 0) - this.fog) * blend;
    const arc = (Math.PI * (this.hour - 6)) / 12;
    this.elevation = Math.sin(arc);
    this.day = smooth((this.elevation + 0.18) / 0.48);
    this.warm = 1 - smooth(Math.abs(this.elevation - 0.055) / 0.25);
    this.label =
      String(Math.floor(this.hour)).padStart(2, "0") +
      ":" +
      String(Math.floor((this.hour % 1) * 60)).padStart(2, "0") +
      "  ·  " +
      (kind === "Sunny" && this.day < 0.4 ? "Clear" : kind);
  }
}
const skyShader = `
uniform float time,day,warm,cover,mist,disc,storm;
uniform vec3 sunDir;
uniform sampler2D noiseMap,cloudsBefore,cloudsAfter;
uniform vec2 slipBefore,slipAfter;
uniform float turn;
varying vec3 v;
float n(vec2 p){return texture2D(noiseMap,p/256.).r;}
float field(vec2 p){
 mat2 m=mat2(1.62,1.23,-1.23,1.62);
 float f=.5*n(p);p=m*p+11.;
 f+=.25*n(p);p=m*p+31.;
 f+=.14*n(p);p=m*p+8.;
 f+=.075*n(p)+.035*n(m*p);
 return f;
}
${panorama}
vec4 clouds(sampler2D map,vec3 ray,vec2 slip){
 vec3 at=ray*(${deck.toFixed(1)}/max(ray.y,.03));
 at.xz+=slip;
 return texture2D(map,unwrap(normalize(at)));
}
void main(){
 vec3 ray=normalize(v);float h=max(ray.y,0.);
 float sun=max(0.,dot(ray,sunDir));
 vec3 horizon=mix(vec3(.133,.17,.255),vec3(.77,.865,.96),day);
 vec3 zenith=mix(vec3(.046,.076,.149),vec3(.085,.3,.565),day);
 // The glow along the horizon fades with the last of the day.
 horizon=mix(horizon,vec3(1.,.62,.39)*mix(.42,1.,smoothstep(0.,.6,day))*(1.-.25*cover*(1.-day)),warm);
 vec3 c=mix(horizon,zenith,pow(smoothstep(0.,.88,h),.43));
 // Afterglow low in the sky where the sun went down or is about to rise.
 float toward=.5+.5*dot(normalize(ray.xz+1e-5),normalize(sunDir.xz));
 c+=vec3(1.,.4,.13)*warm*.5*toward*toward*toward*toward*exp(-h*6.)*(1.-.75*cover);
 // Air glows around the sun: white and tight at noon, wide and amber when low.
 vec3 ember=mix(vec3(1.,.93,.78),vec3(1.,.56,.24),warm);
 c+=ember*(pow(sun,6.)*(.05+.2*warm)+pow(sun,40.)*(.1+.2*warm))*day;
 vec2 uv=ray.xz/(h+.085)*2.1+vec2(time*.036,time*.009);
 vec2 skyUV=vec2(atan(ray.x,ray.z),asin(clamp(ray.y,-1.,1.)))*145.;
 float starSize=length(fract(skyUV)-.5);
 float stars=step(.988,n(floor(skyUV)+.5))*(1.-smoothstep(.01,.15,day))*
   smoothstep(.055,.31,h)*(1.-smoothstep(.04,.24,starSize));
 c+=vec3(stars*.67);
 c+=vec3(.7,.82,1.)*smoothstep(.99972,.99983,-dot(ray,sunDir));
 // The painted clouds, slid along with the wind since they were painted.
 vec4 heap=mix(clouds(cloudsBefore,ray,slipBefore),clouds(cloudsAfter,ray,slipAfter),turn);
 // A tornado sky closes over: cloud behind any gap, no blue and no sun.
 heap+=vec4(.04+.1*n(ray.xz/max(ray.y,.06)*9.),.42,0.,-heap.a)*vec4(heap.aa*storm,0.,storm);
 float alpha=1.-heap.a,cirrus=heap.b;
 float az=atan(ray.z,ray.x);
 // Low wooded hills and far rooftops along the horizon.
 float ridge=.004+.034*field(vec2(az*7.,15.))+.006*n(vec2(az*150.,2.));
 float ridge2=.02+.04*field(vec2(az*4.,62.))+.003*n(vec2(az*110.,4.));
 c=mix(c,horizon*vec3(.79,.84,.93),.68*(1.-smoothstep(ridge2-.003,ridge2,h)));
 c=mix(c,horizon*vec3(.65,.72,.81),.82*(1.-smoothstep(ridge-.002,ridge,h)));
 c=mix(c,horizon*.85,mist*.83+cover*.1);
 // Linear radiance for the exposure and bloom pass.
 vec3 radiance=pow(max(c,vec3(0.)),vec3(2.2))*(1.12+.37*day);
 float up=smoothstep(-.13,-.04,sunDir.y);
 vec3 sunlit=mix(vec3(1.,.965,.92)*1.2,vec3(2.2,.84,.3),warm)*day*up+vec3(.05,.068,.11)*(1.-day);
 vec3 skylit=mix(vec3(.011,.016,.03),mix(vec3(.37,.52,.82),vec3(.4,.46,.56),cover),day);
 // Rain clouds keep most of the sun for themselves.
 sunlit*=1.-.62*smoothstep(.72,.95,cover);
 skylit=mix(skylit,vec3(.27,.19,.33),warm*day)*(1.-.35*cover);
 // Tornado weather: a low, bruised sky with a sickly green in it.
 sunlit*=mix(vec3(1.),vec3(.42,.46,.4),storm);skylit*=mix(vec3(1.),vec3(.5,.64,.53),storm);
 radiance*=mix(vec3(1.),vec3(.55,.66,.58),storm);
 float clear=1.-mist*.9;
 radiance=mix(radiance,radiance+sunlit*.5+skylit*.35,cirrus*.5*clear*(1.-.6*cover));
 // Distant cloud sinks into the air in front of it.
 vec3 veil=radiance;
 float haze=exp(-max(h-.015,0.)*8.5)*(.92-.2*cover);
 vec3 lit=heap.r*sunlit+heap.g*skylit;
 radiance=mix(radiance,radiance*heap.a+mix(lit,veil*alpha,haze),clear*smoothstep(.0,.03,h));
 // The disc itself, darker towards its limb, with a corona that thin cloud
 // spreads and thick cloud puts out.
 float away=acos(clamp(dot(ray,sunDir),-1.,1.));
 float edge=clamp(away/(.021+.009*warm),0.,1.);
 float face=(1.-smoothstep(.93,1.,edge))*(.45+.55*sqrt(1.-edge*edge));
 float corona=2.2*exp(-away*30.)+.42*exp(-away*9.);
 float through=heap.a*heap.a*(1.-.96*mist)*smoothstep(-.05,.02,sunDir.y)*disc;
 radiance+=mix(vec3(1.,.95,.84),vec3(1.,.5,.17),warm)*(face*mix(30.,13.,warm)+corona*(1.-.35*cirrus))*through;
 gl_FragColor=vec4(radiance,1.);
}`;
export function atmosphere(scene, sun, ambient) {
  const climate = new Climate();
  const data = new Uint8Array(256 * 256);
  for (let i = 0; i < data.length; i++) data[i] = Math.random() * 256;
  const map = new T.DataTexture(data, 256, 256, T.RedFormat);
  map.magFilter = map.minFilter = T.LinearFilter;
  map.wrapS = map.wrapT = T.RepeatWrapping;
  map.needsUpdate = true;
  const dir = new T.Vector3();
  const uniforms = {
    time: { value: 0 },
    phase: { value: 1 },
    day: { value: 1 },
    warm: { value: 0 },
    cover: { value: 0 },
    mist: { value: 0 },
    storm: { value: 0 },
    disc: { value: 1 },
    sunDir: { value: dir },
    noiseMap: { value: map },
    cloudsBefore: { value: null },
    cloudsAfter: { value: null },
    slipBefore: { value: new T.Vector2() },
    slipAfter: { value: new T.Vector2() },
    turn: { value: 1 },
  };
  const sky = new T.Mesh(
    new T.SphereGeometry(1100, 40, 20),
    new T.ShaderMaterial({
      uniforms,
      side: T.BackSide,
      depthWrite: false,
      vertexShader:
        "varying vec3 v;void main(){v=position;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}",
      fragmentShader: skyShader,
    }),
  );
  sky.renderOrder = 500;
  scene.add(sky);
  const drops = new Float32Array(1600 * 6);
  for (let i = 0; i < drops.length; i += 6) {
    drops[i] = Math.random() * 32 - 16;
    drops[i + 1] = Math.random() * 17 - 4;
    drops[i + 2] = Math.random() * 32 - 16;
    drops[i + 3] = drops[i] + 0.056;
    drops[i + 4] = drops[i + 1] - 0.53;
    drops[i + 5] = drops[i + 2];
  }
  // Leave the near field empty so streaks never pass through the cabin.
  for (let i = 0; i < drops.length; i += 6)
    if (Math.hypot(drops[i], drops[i + 2]) < 2.6) {
      drops[i] += 6;
      drops[i + 3] += 6;
    }
  const geometry = new T.BufferGeometry();
  geometry.setAttribute("position", new T.BufferAttribute(drops, 3));
  const rain = new T.LineSegments(
    geometry,
    new T.LineBasicMaterial({
      color: 0xc1d9ee,
      transparent: true,
      depthWrite: false,
    }),
  );
  rain.frustumCulled = false;
  scene.add(rain);
  const rgb = (hex) => new T.Color(hex);
  const night = rgb(0x253553),
    blue = rgb(0xcfe4f7),
    gold = rgb(0xffac76),
    dusk = new T.Color(),
    murk = new T.Color(0.46, 0.56, 0.5),
    gray = rgb(0x9bafc2),
    moon = rgb(0xaec7ff),
    white = rgb(0xfff0d9);
  function update(dt, water, pavement) {
    climate.update(dt);
    const { day, warm, cover, fog, elevation, hour, seconds } = climate;
    uniforms.time.value = seconds;
    uniforms.day.value = day;
    uniforms.warm.value = warm;
    uniforms.cover.value = cover;
    uniforms.mist.value = fog;
    uniforms.storm.value = climate.storm;
    uniforms.phase.value = day * 2 - 1 - warm * 0.34;
    dir
      // Kept off the zenith, so shadows reach into the streets, yet high
      // enough through the afternoon to leave part of the road in the sun.
      .set(0.76 * Math.cos(((hour - 6) * Math.PI) / 12), 0.84 * Math.sign(elevation) * Math.abs(elevation) ** 0.75, -0.48)
      .normalize();
    scene.fog.color
      .copy(night)
      .lerp(blue, day)
      .lerp(dusk.copy(gold).multiplyScalar(T.MathUtils.lerp(0.14, 1, T.MathUtils.smoothstep(day, 0, 0.6)) * (1 - 0.45 * cover * (1 - day))), warm)
      .lerp(gray, day * cover * 0.42)
      .multiplyScalar(1 - 0.5 * cover * (1 - day))
      .lerp(dusk.copy(scene.fog.color).multiply(murk), climate.storm);
    scene.fog.density = 0.00335 + fog * 0.017 + climate.rain * 0.003;
    ambient.color.setRGB(0.8, 0.86, 0.96).lerp(gray, cover * 0.44);
    ambient.groundColor.setRGB(0.33, 0.245, 0.19);
    ambient.intensity = 0.5 + day * (0.38 + 0.24 * cover);
    sun.color.copy(moon).lerp(white, day).lerp(gold, warm);
    sun.intensity = (0.5 + 6.6 * day) * (1 - Math.max(0, cover - 0.1) * 0.86) * (1 - 0.5 * climate.storm);
    scene.environmentIntensity = 0.75 + day * 0.3;
    pavement.userData.tint.value.set(
      0.045 + day * 0.77,
      0.065 + day * 0.96,
      0.13 + day * 1.18,
    );
    pavement.userData.sun.value.copy(dir);
    pavement.roughness = 0.77 - climate.rain * 0.45;
    water.light.value = 0.19 + day * 0.81;
    water.horizon.value.copy(scene.fog.color).convertLinearToSRGB();
    water.direction.value.copy(dir);
    rain.visible = climate.rain > 0.015;
    if (rain.visible) {
      rain.material.opacity = 0.42 * climate.rain;
      for (let i = 0; i < drops.length; i += 6) {
        drops[i + 1] -= dt * 18;
        if (drops[i + 1] < -4) drops[i + 1] += 17;
        drops[i + 4] = drops[i + 1] - 0.53;
      }
      geometry.attributes.position.needsUpdate = true;
    }
  }
  const grid = new T.Matrix4(),
    inverse = new T.Matrix4(),
    origin = new T.Vector3(),
    upward = new T.Vector3(0, 1, 0),
    snapped = new T.Vector3();
  function position(camera) {
    sky.position.copy(camera);
    rain.position.copy(camera);
    sun.target.position.set(camera.x, 0, camera.z);
    sun.position.copy(dir).multiplyScalar(dir.y < 0 ? -1 : 1);
    sun.position.y = Math.max(0.15, sun.position.y);
    sun.position.normalize();
    // Move the shadow map in whole texels, so edges hold still while driving.
    const texel = 116 / 2048;
    grid.lookAt(sun.position, origin, upward);
    inverse.copy(grid).invert();
    snapped.copy(sun.target.position).applyMatrix4(inverse);
    snapped.x = Math.round(snapped.x / texel) * texel;
    snapped.y = Math.round(snapped.y / texel) * texel;
    sun.target.position.copy(snapped.applyMatrix4(grid));
    sun.position.multiplyScalar(120).add(sun.target.position);
  }
  return { climate, uniforms, update, position, material: sky.material };
}
