import * as T from "three";

// Shared, linear-light sky reflections, with separate paneling for the
// cylindrical fuselage and the swept wings. Local metres follow the aircraft.
export function airframe(plane, sun) {
  for (const mesh of plane.children) {
    mesh.castShadow = mesh.receiveShadow = true;
    const mat = mesh.material;
    const wing = !!mesh.userData.wing;
    const body = mesh.geometry.type === "CylinderGeometry" && mesh.position.x === 0;
    mat.metalness = 0.24;
    mat.roughness = wing ? 0.33 : 0.24;
    mat.customProgramCacheKey = () => "airframe-" + wing + "-" + body;
    mat.onBeforeCompile = (s) => {
      s.uniforms.solar = { value: sun.position.clone().normalize() };
      s.vertexShader =
        "varying vec3 localPoint;\n" +
        s.vertexShader.replace("#include <begin_vertex>", "#include <begin_vertex>\nlocalPoint=position;");
      s.fragmentShader =
        "varying vec3 localPoint; uniform vec3 solar;\n" +
        s.fragmentShader.replace(
          "#include <opaque_fragment>",
          `
        vec3 reflected=reflect(-normalize(vViewPosition),normal);
        vec3 r=normalize((vec4(reflected,0.)*viewMatrix).xyz);
        float fresnel=pow(1.-clamp(dot(normal,normalize(vViewPosition)),0.,1.),4.);
        float mu=max(0.,dot(r,solar));
        vec3 reflection=mix(vec3(.09,.13,.18),vec3(.5,.72,1.0),smoothstep(-.25,.12,r.y));
        reflection+=vec3(1.,.64,.28)*(pow(mu,28.)*.9+pow(mu,185.)*2.);
        outgoingLight+=reflection*(.06+.44*fresnel);
        ${
          body
            ? `
          float joint=abs(fract(localPoint.z/1.68+.5)-.5);
          outgoingLight*=.87+.13*smoothstep(0.,max(.01,fwidth(joint)),joint);

        `
            : ""
        }
        ${
          wing
            ? `
          float span=abs(localPoint.x);
          float chord=(localPoint.z+3.-span*.475)/(6.7-.31875*span);
          float seam=min(abs(chord-.21),abs(chord-.74));
          float joint=abs(fract(span*.4)-.5);
          float groove=min(seam*4.,joint);
          outgoingLight*=.73+.27*smoothstep(.001,.012+fwidth(groove),groove);
          outgoingLight*=mix(vec3(.7,.77,.86),vec3(1.),step(.21,chord));
          outgoingLight+=vec3(.4,.29,.21)*(1.-smoothstep(.015,.05,chord));
        `
            : ""
        }
        #include <opaque_fragment>
      `,
        );
    };
  }
}

export function groundMaterial(runway) {
  const mat = new T.MeshStandardMaterial({ roughness: runway ? 0.77 : 1, metalness: 0 });
  mat.customProgramCacheKey = () => (runway ? "tarmac" : "field");
  mat.onBeforeCompile = (s) => {
    s.vertexShader =
      "varying vec2 ground;\n" +
      s.vertexShader.replace(
        "#include <begin_vertex>",
        "#include <begin_vertex>\nground=(modelMatrix*vec4(position,1.)).xz;",
      );
    s.fragmentShader =
      "varying vec2 ground;\n" +
      s.fragmentShader.replace(
        "#include <color_fragment>",
        `
    #include <color_fragment>
    float x=abs(ground.x);
    float z=ground.y;
    vec2 cell=floor(ground*11.);
    float grit=fract(sin(dot(mod(cell,4096.),vec2(17.31,37.91)))*2741.);
    ${
      runway
        ? `
      float marks=max(1.-smoothstep(.13,.22,abs(x-23.5)),
        (1.-smoothstep(.32,.4,x))*step(11.,mod(z,25.)));
      float rubber=exp(-.8*pow(abs(x-2.7),2.))*(.27+.17*sin(z*.065)+.14*cos(x*17.));
      float slab=step(.985,fract(z*.125))*.16;
      diffuseColor.rgb=mix(vec3(.083,.091,.107),vec3(.82,.8,.71),marks)*(.76+.46*grit-rubber-slab);
    `
        : `
      float stripe=step(.5,fract(z*.069));
      float taxi=1.-smoothstep(8.,8.3,abs(x-89.));
      float line=1.-smoothstep(.08,.18,abs(x-89.));
      vec3 grass=vec3(.135,.155,.046)*(.63+.52*grit+stripe*.115+.08*sin(z*.17+ground.x*.08));
      diffuseColor.rgb=mix(grass,mix(vec3(.105),vec3(.82,.52,.08),line),taxi);
    `
    }
  `,
      );
  };
  return mat;
}
