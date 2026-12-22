import * as T from "three";

// Makes a suspect impossible to miss: the car or the person glows through walls
// and traffic, a beam of light stands over them that can be seen from streets
// away, and a tag on the screen says who it is and how far. When they are out
// of the picture the tag waits at the edge and points the way.
const HIGH = 90;
const glow = () =>
  new T.ShaderMaterial({
    uniforms: { tone: { value: new T.Color() }, power: { value: 1 } },
    vertexShader: `varying vec3 n,v;void main(){vec4 p=modelViewMatrix*vec4(position+normal*.035,1.);
      n=normalize(normalMatrix*normal);v=normalize(-p.xyz);gl_Position=projectionMatrix*p;}`,
    fragmentShader: `uniform vec3 tone;uniform float power;varying vec3 n,v;
      void main(){float rim=1.-abs(dot(normalize(n),normalize(v)));gl_FragColor=vec4(tone,power*(.2+.8*rim*rim));}`,
    transparent: true, depthTest: false, depthWrite: false, toneMapped: false,
  });
const light = () =>
  new T.ShaderMaterial({
    uniforms: { tone: { value: new T.Color() }, power: { value: 1 }, time: { value: 0 } },
    vertexShader: `varying vec2 at;void main(){at=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}`,
    fragmentShader: `uniform vec3 tone;uniform float power,time;varying vec2 at;
      void main(){float side=max(0.,1.-abs(at.x*2.-1.));float a=pow(side,1.6)+.9*smoothstep(.82,1.,side);
      a*=pow(max(0.,1.-at.y),1.25)*(.82+.18*sin(at.y*70.-time*7.));gl_FragColor=vec4(tone*(1.+side*.6),a*power);}`,
    transparent: true, depthWrite: false, side: T.DoubleSide, blending: T.AdditiveBlending, toneMapped: false,
  });
export function spotlight(scene, camera, shellOf, count = 4) {
  const person = new T.CapsuleGeometry(0.36, 1.15, 6, 16).translate(0, 0.94, 0),
    pole = new T.PlaneGeometry(1, HIGH).translate(0, HIGH / 2, 0),
    hoop = new T.RingGeometry(0.82, 1, 48).rotateX(-Math.PI / 2),
    list = document.getElementById("marks");
  const marks = Array.from({ length: count }, () => {
    const body = new T.Mesh(person, glow()),
      beam = new T.Mesh(pole, light()),
      ring = new T.Mesh(hoop, new T.MeshBasicMaterial({ transparent: true, depthWrite: false, toneMapped: false, side: T.DoubleSide }));
    body.renderOrder = 7;
    beam.renderOrder = ring.renderOrder = 6;
    for (const m of [body, beam, ring]) {
      m.frustumCulled = false;
      m.visible = false;
      m.userData.noReflection = true;
      scene.add(m);
    }
    const tag = document.createElement("div");
    tag.innerHTML = `<svg viewBox="0 0 24 24"><path d="M12 2 21 20l-9-5-9 5z"/></svg><b></b><span></span>`;
    tag.hidden = true;
    list.append(tag);
    return { body, beam, ring, tag, text: tag.querySelector("b"), far: tag.querySelector("span"), needle: tag.firstChild };
  });
  const p = new T.Vector3(),
    said = [],
    half = [];
  const write = (el, text) => el.textContent !== text && (el.textContent = text);
  return {
    // `found` is a list of { at, car, color, text, away, main }: `car` when it
    // is a car, and `main` for the one that is being chased.
    update(found, time, day) {
      marks.forEach(({ body, beam, ring }, i) => {
        const f = found[i];
        body.visible = beam.visible = ring.visible = !!f;
        if (!f) return;
        const { at, car, color, main } = f,
          beat = 0.5 + 0.5 * Math.sin(time * 6);
        body.geometry = car ? shellOf(car) : person;
        body.position.set(at.x, 0, at.z);
        body.rotation.y = at.yaw ?? 0;
        body.material.uniforms.tone.value.setHex(color);
        const gone = Math.hypot(at.x - camera.position.x, at.z - camera.position.z),
          // Nobody needs help to find what is right in front of them.
          apart = T.MathUtils.smoothstep(gone, 5, 16);
        body.material.uniforms.power.value = (main ? 0.5 + 0.3 * beat : 0.4) * apart;
        beam.position.set(at.x, car ? 1.5 : 1.9, at.z);
        beam.rotation.y = Math.atan2(camera.position.x - at.x, camera.position.z - at.z);
        // As wide on the screen from far away as it is from close by.
        beam.scale.x = Math.max(car ? 1.6 : 0.8, gone * 0.022);
        beam.material.uniforms.tone.value.setHex(color);
        beam.material.uniforms.time.value = time;
        beam.material.uniforms.power.value = (main ? 1 : 0.6) * (0.5 + 0.5 * day) * apart;
        ring.position.set(at.x, 0.07, at.z);
        ring.scale.setScalar((car ? 3.1 : 0.9) + (main ? 0.35 * beat : 0));
        ring.material.color.setHex(color);
        ring.material.opacity = apart;
        ring.material.opacity = main ? 0.9 : 0.5;
      });
    },
    // Once the camera is where it is going to be.
    tags(found) {
      // The map and the target card are in the top right corner.
      const wide = innerWidth, low = innerHeight,
        panel = document.getElementById("radar").getBoundingClientRect(),
        talk = document.getElementById("roadside").getBoundingClientRect(),
        dial = document.getElementById("meter").getBoundingClientRect(),
        street = document.getElementById("corner").getBoundingClientRect(),
        purse = document.querySelector(".purse").getBoundingClientRect(),
        taken = [];
      marks.forEach(({ tag, text, far, needle }, i) => {
        const f = found[i];
        tag.hidden = !f || f.away < 7;
        if (tag.hidden) return;
        const { at, car, color, main } = f;
        p.set(at.x, car ? 2.5 : 2.35, at.z).applyMatrix4(camera.matrixWorldInverse);
        const behind = p.z > -0.5;
        p.applyMatrix4(camera.projectionMatrix);
        let x = p.x, y = p.y;
        if (behind) {
          // Straight behind is at the bottom, not in the middle.
          x = -x;
          y = -1.5;
        }
        write(text, f.text);
        write(far, Math.round(f.away) + " m");
        // Half of its own width, measured only when the words on it change. The
        // arrow is not always there, but there has to be room for it.
        if (said[i] !== f.text + main) {
          said[i] = f.text + main;
          half[i] = (tag.offsetWidth + (tag.classList.contains("out") ? 0 : 31)) / 2;
        }
        const left = half[i] + 18, top = 142, bottom = low - 118;
        let sx = ((x + 1) / 2) * wide,
          sy = ((1 - y) / 2) * low;
        const out = behind || sx < left || sx > wide - left || sy < 0 || sy > low;
        sx = Math.max(left, Math.min(wide - left, sx));
        sy = Math.max(top, Math.min(bottom, sy));
        if (panel.width && sx > panel.left - left && sy < panel.bottom + 56) {
          if (out) sy = panel.bottom + 56;
          else sx = Math.min(sx, panel.left - left);
        }
        if (sx < purse.right + left && sy < purse.bottom + 48) sy = purse.bottom + 48;
        // Neither do they cover the dial or the name of the street.
        if (dial.width && sx > dial.left - left && sy > dial.top - 14) sy = dial.top - 14;
        if (street.width && sx < street.right + left && sy > street.top - 10) sy = street.top - 10;
        if (talk.width && sx > talk.left - left && sy > talk.top - 30) sy = talk.top - 30;
        // What the keys do is written in the middle, so go round that.
        const aside = 236 + half[i];
        if (sy > low - 262 && Math.abs(sx - wide / 2) < aside) {
          // A narrow window has no room beside them, only above.
          if (aside + left > wide / 2) sy = low - 262;
          else sx = wide / 2 + (sx < wide / 2 ? -aside : aside);
          sy = Math.min(sy, low - 190);
        }
        // Two in the same corner stand on top of each other.
        while (taken.some((o) => Math.abs(o.x - sx) < 175 && Math.abs(o.y - sy) < 42)) sy -= 44;
        taken.push({ x: sx, y: sy });
        tag.style.transform = `translate(${Math.round(sx)}px,${Math.round(sy)}px)`;
        tag.className = (main ? "main" : "") + (out ? " out" : "");
        tag.style.setProperty("--tone", "#" + new T.Color(color).getHexString());
        if (out) {
          const way = Math.atan2(camera.position.x - at.x, camera.position.z - at.z) - camera.rotation.y;
          needle.style.transform = `rotate(${-way}rad)`;
        }
      });
    },
    hide() {
      for (const { body, beam, ring, tag } of marks) {
        body.visible = beam.visible = ring.visible = false;
        tag.hidden = true;
      }
    },
  };
}
