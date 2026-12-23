#pragma once
// Copied from cinema.js by tools/glsl.mjs. Change it there.
namespace glsl {
inline constexpr const char* passVertex = R"~(
    varying vec2 st;
    void main(){st=position.xy*.5+.5;gl_Position=vec4(position,1.);}
  )~";
inline constexpr const char* shrink = R"~(
      uniform sampler2D src;uniform vec2 texel;uniform float first;
      // Weight by brightness, so one hot pixel cannot make the glow flicker.
      vec4 tap(vec2 o){
        vec3 c=max(texture2D(src,st+o*texel).rgb,0.);
        if(first<.5)return vec4(c,1.);
        float l=max(c.r,max(c.g,c.b));
        c*=smoothstep(.75,1.9,l);
        return vec4(c,1.)/(1.+l);
      }
      void main(){
        vec4 c=tap(vec2(0.))*4.+tap(vec2(-1.,-1.))+tap(vec2(1.,-1.))+tap(vec2(-1.,1.))+tap(vec2(1.,1.));
        gl_FragColor=vec4(c.rgb/c.a,1.);
      })~";
inline constexpr const char* grow = R"~(
      uniform sampler2D src,base;uniform vec2 texel;
      vec3 tap(float x,float y){return texture2D(src,st+vec2(x,y)*texel).rgb;}
      void main(){
        vec3 c=tap(-1.,-1.)+tap(1.,-1.)+tap(-1.,1.)+tap(1.,1.)+2.*(tap(-1.,0.)+tap(1.,0.)+tap(0.,-1.)+tap(0.,1.))+4.*tap(0.,0.);
        gl_FragColor=vec4(texture2D(base,st).rgb+c*(.95/16.),1.);
      })~";
inline constexpr const char* ray = R"~(
      uniform sampler2D src,zBuffer;uniform vec3 sun;uniform float aspect;
      void main(){
        vec2 stride=(sun.xy-st)/26.;
        // Sixteen different starting points, which the next pass averages out.
        vec2 cell=mod(floor(gl_FragCoord.xy),4.);
        vec2 uv=st+stride*fract((cell.x+cell.y*4.)*.4375+.03);
        float light=0.,weight=1.;
        for(int i=0;i<26;i++){
          vec2 d=(uv-sun.xy)*vec2(aspect,1.),edge=step(vec2(0.),uv)*step(uv,vec2(1.));
          float near=exp(-7.*dot(d,d))*edge.x*edge.y;
          if(near>.02&&texture2D(zBuffer,uv).r>=.99995){
            vec3 c=texture2D(src,uv).rgb;
            light+=near*weight*clamp(dot(c,vec3(.3,.5,.2))-.85,0.,2.5);
          }
          weight*=.965;uv+=stride;
        }
        gl_FragColor=vec4(vec3(light/17.*sun.z),1.);
      })~";
inline constexpr const char* settle = R"~(
      uniform sampler2D src;uniform vec2 texel;
      float tap(float x,float y){return texture2D(src,st+vec2(x,y)*texel).r;}
      void main(){gl_FragColor=vec4(vec3(.25*(tap(-1.5,-1.5)+tap(.5,-1.5)+tap(-1.5,.5)+tap(.5,.5))),1.);})~";
inline constexpr const char* contact = R"~(
      uniform sampler2D zBuffer;uniform vec2 pixels,zRange,slant;uniform float murky;
      float depthAt(vec2 uv){
        float d=texture2D(zBuffer,uv).r;
        return zRange.x*zRange.y/(zRange.y-d*(zRange.y-zRange.x));
      }
      vec3 spot(vec2 uv,float z){return vec3((uv*2.-1.)*slant,-1.)*z;}
      void main(){
        float z=depthAt(st);
        if(z>170.){gl_FragColor=vec4(1.);return;}
        vec3 p=spot(st,z);
        // The surface, from whichever neighbours lie on it.
        vec2 e=2./pixels;
        float l=depthAt(st-vec2(e.x,0.)),r=depthAt(st+vec2(e.x,0.)),b=depthAt(st-vec2(0.,e.y)),t=depthAt(st+vec2(0.,e.y));
        vec3 dx=abs(l-z)<abs(r-z)?p-spot(st-vec2(e.x,0.),l):spot(st+vec2(e.x,0.),r)-p,
             dy=abs(b-z)<abs(t-z)?p-spot(st-vec2(0.,e.y),b):spot(st+vec2(0.,e.y),t)-p;
        vec3 n=normalize(cross(dx,dy));
        vec2 cell=mod(floor(gl_FragCoord.xy),4.);
        float noise=fract((cell.x+cell.y*4.)*.4375+.03);
        // Centimetres on a face, metres along a street.
        float reach=clamp(z*.16,.14,3.2),wide=min(reach/(z*slant.y)*.5,.2),total=0.;
        for(int i=0;i<11;i++){
          float k=(float(i)+noise)/11.,a=float(i)*2.39996+noise*6.2832;
          vec2 uv=st+vec2(cos(a)*slant.y/slant.x,sin(a))*wide*(.06+.94*k*k);
          vec3 v=spot(uv,depthAt(uv))-p;
          float d=dot(v,v),near=max(0.,1.-d/(reach*reach));
          total+=near*near*max(0.,dot(v,n)-.012*z*.12-.004)/sqrt(d+1e-5);
        }
        float open=clamp(1.-total/11.*2.1,0.,1.);
        gl_FragColor=vec4(vec3(mix(open,1.,max(smoothstep(110.,170.,z),murky*smoothstep(7.,10.,z)))),1.);
      })~";
inline constexpr const char* grade = R"~(
      uniform vec3 corner[3],sunRay,air,eye;uniform mat4 before;uniform float streak;
      uniform sampler2D colorBuffer,zBuffer,bloomMap,shaftMap,aoMap;
      uniform vec2 pixels,zRange;
      uniform vec3 shaftColor;
      uniform float day,warm,clock,windshield,exposure;
      uniform vec4 sunAt;uniform vec3 sunTint;
      varying float glare;
      float depthAt(vec2 uv){
        float d=texture2D(zBuffer,uv).r;
        return zRange.x*zRange.y/(zRange.y-d*(zRange.y-zRange.x));
      }
      float ghost(vec2 p,float size,float soft){return 1.-smoothstep(size*(1.-soft),size,length(p));}
      // What a lens does with the sun in frame: a glow, a starburst from the
      // iris blades, a thin streak, and faint reflections across the middle.
      vec3 flare(){
        vec2 wide=vec2(sunAt.w,1.),d=(st-sunAt.xy)*wide;
        float r=length(d),a=atan(d.y,d.x);
        vec3 c=sunTint*(.55*exp(-r*5.5)+1.6*exp(-r*19.));
        float blades=pow(abs(cos(a*4.+.35)),90.)+.5*pow(abs(cos(a*4.+1.13)),140.);
        float fine=.5+.5*sin(a*37.+2.*sin(a*11.));
        c+=sunTint*(blades*.9*exp(-r*9.)+fine*fine*.22*exp(-r*10.));
        c+=mix(sunTint,vec3(.5,.75,1.),.4)*exp(-abs(d.y)*260.)*exp(-abs(d.x)*2.6)*.3;
        vec2 axis=(.5-sunAt.xy)*wide,q=(st-.5)*wide;
        c+=vec3(.5,.8,.35)*ghost(q-axis*.38,.045,.35)*.045;
        c+=vec3(1.,.6,.25)*ghost(q+axis*.28,.024,.5)*.07;
        c+=vec3(.3,.6,1.)*ghost(q-axis*.72,.095,.3)*.016;
        c+=vec3(.9,.4,.5)*ghost(q-axis*1.15,.06,.3)*.034;
        float ring=length(q-axis*1.5);
        c+=vec3(1.-smoothstep(0.,.022,abs(ring-.262)),1.-smoothstep(0.,.022,abs(ring-.25)),1.-smoothstep(0.,.022,abs(ring-.238)))*.03;
        return c;
      }
      // Refract the view through beads of rain on the windshield. A
      // per-column speed keeps the droplets from moving as a single sheet.
      vec3 beads(vec2 coord, float scale){
        vec2 uv=coord*scale;
        float column=fract(sin(floor(uv.x)*13.73)*921.71);
        uv.y+=clock*(.18+1.2*column);
        vec2 id=floor(uv);
        float seed=fract(sin(dot(id,vec2(23.21,73.3)))*1291.45);
        vec2 q=fract(uv)-.23-.54*vec2(seed,fract(seed*7.1));
        q.x+=sin(uv.y*2.4)*.035;
        q.y*=.83;
        float size=.025+.088*seed;
        float d=length(q)/size;
        float mask=(1.-smoothstep(.63,1.06,d))*step(.58,seed);
        return vec3(q*mask,mask);
      }
      // The response of a modern camera: bright colours bleach out towards white
      // instead of turning into neon. (AgX by Troy Sobotka, curve fit by B. Wrensch.)
      vec3 filmic(vec3 c){
        c*=exposure*1.5;
        c=mat3(.6274,.0691,.0164,.3293,.9195,.0880,.0433,.0113,.8956)*c;
        c=mat3(.856627153315983,.137318972929847,.11189821299995,.0951212405381588,.761241990602591,.0767994186031903,.0482516061458583,.101439036467562,.811302368396859)*c;
        c=clamp((log2(max(c,1e-10))+12.47393)/16.5,0.,1.);
        vec3 x2=c*c,x4=x2*x2;
        c=15.5*x4*x2-40.14*x4*c+31.96*x4-6.868*x2*c+.4298*x2+.1191*c-.00232;
        // A little more contrast and colour than the neutral look.
        float l=dot(c,vec3(.2126,.7152,.0722));
        c=pow(max(l+(c-l)*1.32,0.),vec3(1.36));
        c=mat3(1.1271005818144368,-.1413297634984383,-.14132976349843826,-.11060664309660323,1.157823702216272,-.11060664309660294,-.016493938717834573,-.016493938717834257,1.2519364065950405)*c;
        c=pow(max(c,0.),vec3(2.2));
        c=mat3(1.6605,-.1246,-.0182,-.5876,1.1329,-.1006,-.0728,-.0083,1.1187)*c;
        return clamp(c,0.,1.);
      }
      void main(){
        vec3 col=texture2D(colorBuffer,st).rgb;
        float z=depthAt(st);
        // The street streaks past while the eye moves. The car it sits in or
        // follows moves along with it, so anything close stays sharp.
        if(streak>0.&&z>8.){
          vec4 was=before*vec4(eye+(corner[0]+corner[1]*(st.x*2.-1.)+corner[2]*(st.y*2.-1.))*z,1.);
          vec2 trail=(st-(was.xy/was.w*.5+.5))*streak*smoothstep(8.,16.,z);
          trail*=min(1.,.03/max(length(trail),1e-5));
          if(dot(trail*pixels,trail*pixels)>1.){
            float jitter=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5,count=1.;
            for(int i=-3;i<=3;i++){
              if(i==0)continue;
              vec2 uv=st+trail*(float(i)+jitter)/6.;
              if(depthAt(uv)<8.)continue;
              col+=min(texture2D(colorBuffer,uv).rgb,vec3(24.));count+=1.;
            }
            col/=count;
          }
        }
        // Four reads on the corners between texels cover the whole four by four
        // pattern evenly. Anywhere else it shows through as a fine weave.
        vec2 half2=floor(pixels*.5),t=1./half2,mid=floor(st*half2+.5)*t;
        float open=.25*(texture2D(aoMap,mid+t).r+texture2D(aoMap,mid-t).r+texture2D(aoMap,mid+vec2(t.x,-t.y)).r+texture2D(aoMap,mid+vec2(-t.x,t.y)).r);
        // What little light gets into a corner has picked up some colour there,
        // and light straight from the sun or a lamp does not care.
        open=mix(open,1.,.55*smoothstep(.5,2.6,dot(col,vec3(.3,.5,.2))));
        col*=mix(vec3(open),sqrt(vec3(open)),vec3(.3,.12,.0));
        // Air lit by the sun. Looking towards it, the far end of a street sinks
        // into warm haze; looking away, it stays clear and a little blue.
        if(z<1200.){
          vec3 eye=corner[0]+corner[1]*(st.x*2.-1.)+corner[2]*(st.y*2.-1.);
          float far=z*length(eye),facing=dot(normalize(eye),sunRay);
          float amount=1.-exp(-max(far-12.,0.)*.0042);
          float lobe=.05+.95*pow(max(facing,0.)*.5+.5,7.)*smoothstep(-.1,.6,facing);
          col+=air*amount*lobe;
        }
        if(windshield>.05&&z>2.&&st.y>.38){
          vec2 uv=st*pixels/pixels.y;
          vec3 drops=beads(uv,18.)+beads(uv+7.1,39.);
          float amount=windshield*min(1.,drops.z);
          vec3 lens=texture2D(colorBuffer,st-drops.xy*.18).rgb;
          col=mix(col,lens*.78+max(0.,-drops.y)*vec3(.74,.86,1.14),amount);
        }
        col+=texture2D(bloomMap,st).rgb*mix(.15,.055,day);
        col+=texture2D(shaftMap,st).r*shaftColor;
        if(glare>.003){
          // Eyes narrow when the sun is in view.
          col*=1.-.2*glare;
          col+=flare()*glare;
        }
        vec2 p=st*2.-1.;
        col*=1.-.2*smoothstep(.45,2.,dot(p,p));
        col*=mix(vec3(.95,.99,1.1),vec3(1.03,1.005,.975),day);
        col=filmic(col);
        // Cool shadows against warm light, strongest at golden hour.
        float l=dot(col,vec3(.2126,.7152,.0722));
        col=mix(vec3(l),col,1.04);
        col+=mix(vec3(-.006,.001,.016),vec3(.016,.004,-.016),smoothstep(.12,.72,l))*(.8+warm);
        col=max(col,0.);
        col=mix(12.92*col,1.055*pow(col,vec3(.41667))-.055,step(.0031308,col));
        gl_FragColor=vec4(mix(col,col*col*(3.-2.*col),.2),1.);
      })~";
inline constexpr const char* gradeVertex = R"~(
    varying vec2 st;varying float glare;
    uniform sampler2D colorBuffer;uniform vec4 sunAt;
    void main(){
      st=position.xy*.5+.5;gl_Position=vec4(position,1.);
      glare=0.;
      if(sunAt.z>0.){
        for(int i=0;i<20;i++){
          float a=float(i)*2.39996,r=.019*sqrt((float(i)+.5)/20.);
          vec3 c=textureLod(colorBuffer,sunAt.xy+vec2(cos(a)/sunAt.w,sin(a))*r,0.).rgb;
          glare+=smoothstep(2.,9.,c.r);
        }
        glare*=sunAt.z/20.;
      }
    })~";
inline constexpr const char* present = R"~(
      uniform sampler2D src;uniform vec2 texel;uniform float sharp,clock;
      float lum(vec3 c){return dot(c,vec3(.299,.587,.114));}
      void main(){
        vec3 m=texture2D(src,st).rgb;
        vec3 n=texture2D(src,st+vec2(0.,texel.y)).rgb,s=texture2D(src,st-vec2(0.,texel.y)).rgb;
        vec3 e=texture2D(src,st+vec2(texel.x,0.)).rgb,w=texture2D(src,st-vec2(texel.x,0.)).rgb;
        float lm=lum(m),ln=lum(n),ls=lum(s),le=lum(e),lw=lum(w);
        float lo=min(lm,min(min(ln,ls),min(le,lw))),hi=max(lm,max(max(ln,ls),max(le,lw)));
        float contrast=hi-lo;
        vec3 col=m;
        if(contrast>max(.045,hi*.11)){
          vec2 dir=vec2(ls-ln,le-lw);
          dir=clamp(dir/(min(abs(dir.x),abs(dir.y))+.02),-5.,5.)*texel;
          vec3 a=.5*(texture2D(src,st+dir*(1./6.)).rgb+texture2D(src,st-dir*(1./6.)).rgb);
          vec3 b=.5*a+.25*(texture2D(src,st+dir*.5).rgb+texture2D(src,st-dir*.5).rgb);
          float lb=lum(b);
          col=lb<lo||lb>hi?a:b;
        }else{
          vec3 soft=min(m,min(min(n,s),min(e,w))),hard=max(m,max(max(n,s),max(e,w)));
          vec3 amp=sqrt(clamp(min(soft,1.-hard)/max(hard,.001),0.,1.));
          vec3 k=amp*(-.125-.075*sharp);
          col=clamp((m+(n+s+e+w)*k)/(1.+4.*k),0.,1.);
        }
        float grain=fract(sin(dot(gl_FragCoord.xy+fract(clock)*61.,vec2(12.9898,78.233)))*43758.5453)-.5;
        gl_FragColor=vec4(col+grain*.012,1.);
      })~";
}
