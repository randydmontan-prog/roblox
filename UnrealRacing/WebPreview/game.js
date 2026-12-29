import * as T from 'three';
import {faceScanner} from './facescan.js';
import {EffectComposer} from 'three/addons/postprocessing/EffectComposer.js';
import {RenderPass} from 'three/addons/postprocessing/RenderPass.js';
import {GTAOPass} from 'three/addons/postprocessing/GTAOPass.js';
import {UnrealBloomPass} from 'three/addons/postprocessing/UnrealBloomPass.js';
import {ShaderPass} from 'three/addons/postprocessing/ShaderPass.js';
import {OutputPass} from 'three/addons/postprocessing/OutputPass.js';

const $ = id => document.getElementById(id);

// Newest first. Updated as the Unreal project progresses.
const LOG = [
  ['Done', 'Tidewater Row: a walkable hub with your own character, a clothing store, a barber, a cafe, an arcade and a basketball hoop'],
  ['Done', 'Every car has its own wheelbase and balance, and its own cabin: dash, dials, steering wheel, seats and trim. New driver\'s-eye camera'],
  ['Done', 'Spectators, sponsor boards, layered canyon rock, detailed side walls, police colours'],
  ['Done', 'Seven handling characters and five engine sounds; police chases can now be won'],
  ['Done', 'Garage with 13 kinds of customisation, upgrades and seven original cars inspired by real sports cars'],
  ['Done', 'Palmera Bay rebuilt: original street buildings, shops, trees, pavements and evening light'],
  ['Done', 'New original car body, wheels and pit complex'],
  ['Done', 'Scanned rock, boulders and bare earth from Poly Haven (CC0)'],
  ['Now', 'First build in Unreal on a real PC'],
  ['Done', 'Visual pass: real tree shapes, guardrails, power lines, farms, rocks, horizon, worn roads, car cabin'],
  ['Done', 'Graphics presets for RTX 5050 at 1080p'],
  ['Done', 'Unreal project written: cars, world, menus, HUD, audio, materials (not yet compiled in Unreal)'],
  ['Done', 'Live car reflections, flake paint, road dirt, puddles, contact shadows, verge grass'],
  ['Done', 'Realistic surface textures and rubbered-in racing line'],
  ['Done', 'Playable browser preview'],
  ['Done', 'Race, pursuit, drift and time-trial events'],
  ['Done', 'Police AI, nitrous, drift scoring, upgrades'],
  ['Done', 'Three maps, racing AI, car model, engine sound'],
  ['Done', 'Tyre, suspension, engine and aero simulation'],
];
$('log').replaceChildren(...LOG.map(([s, t]) => { const li = document.createElement('li'), b = document.createElement('b'); b.textContent = s + ': '; li.append(b, t); return li; }));

const MAPS = [
  {name: 'Apex Ridge', note: 'Flowing countryside circuit in clear daylight', top: '#3f7fc4', low: '#cfe0ec', sun: [-.5, .62, -.45], sunC: '#fff2dc', sunI: 3.4, hemi: ['#bcd8f5', '#34362c', 1.2], fog: ['#c5d6e2', 350, 2600], exp: .85},
  {name: 'Palmera Bay', note: 'Beach-city avenues in the last hour of sun', top: '#6c7fae', low: '#f2c49a', sky: 'Dusk', skyTurn: 0, sun: [.91, .21, -.37], sunC: '#ffb878', sunI: 4.2, hemi: ['#b9b4cc', '#6a5445', .55], env: 1.15, fog: ['#d9b192', 30, 1050], exp: .92, night: true},
  {name: 'Red Mesa', note: 'High-speed desert canyon at golden hour', top: '#4a78b0', low: '#ffd0a0', sun: [.8, .33, .5], sunC: '#ffca8c', sunI: 3.6, hemi: ['#c9cfe6', '#5e4738', 1.0], fog: ['#e6b892', 300, 3000], exp: .85},
];
const MODES = [['Street race', 'Start last, finish first'], ['Police pursuit', 'Lose the police before they box you in'], ['Drift attack', 'Two minutes to bank drift points'], ['Time trial', 'You against the clock']];

// Same order as apex::Mat in ApexMesh.h: colour, roughness, metalness, emissive.
const M = [['#c01818', .28, .35], ['#f2f2f2', .3, .1], ['#111214', .5, .2], ['#0a0d10', .06, .1], ['#ffffff', .1, 0, '#fff3d0'], ['#7a0505', .3, 0, '#ff1a1a'], ['#b8bcc2', .28, .9], ['#151515', .9, 0], ['#777777', .35, .9], ['#e0b000', .4, .1],
  ['#4a4947', .93, 0], ['#e4e4e4', .7, 0], ['#b81414', .6, 0], ['#474f3a', 1, 0], ['#b8aa90', 1, 0], ['#a5a5a2', .9, 0], ['#a3a7aa', .5, .4], ['#33552a', 1, 0], ['#5f5245', 1, 0], ['#2456a6', .7, 0], ['#dcdedf', .7, 0], ['#17222e', .1, .5], ['#1450b4', .5, 0], ['#f0c020', .5, 0], ['#1a1a1a', .95, 0],
  ['#8d8583', .95, 0], ['#cdb89a', 1, 0], ['#8d7468', 1, 0], ['#0f3a56', .08, .2], ['#d3a591', .8, 0], ['#a8bdb0', .8, 0], ['#e2d4b6', .8, 0], ['#401028', .4, 0, '#ff2f92'], ['#08333a', .4, 0, '#22e0ff'], ['#443010', .4, 0, '#ffc070'], ['#4a3a22', .4, 0, '#ffb860'], ['#476b3a', .95, 0],
  ['#303134', .95, 0], ['#121315', .97, 0], ['#6b5a45', 1, 0], ['#75685a', .9, 0], ['#0d0e10', .85, 0], ['#ffffff', .75, 0], ['#ffffff', .8, 0], ['#5f7462', 1, 0],
  ['#94857d', .9, 0], ['#b5a890', .8, 0], ['#8f8a81', .8, 0], ['#2a2a2a', .92, 0, '#ffffff'], ['#d09a2a', .6, 0], ['#70402f', .85, 0], ['#c01818', .28, .35], ['#c01818', .28, .35], ['#c01818', .28, .35], ['#4a4d55', .72, 0], ['#202428', .4, 0, '#dcebff'],
  ['#be8a62', .5, 0], ['#9a5a48', .42, 0], ['#2e1f16', .55, 0], ['#e6e4de', .85, 0], ['#25272b', .85, 0], ['#2f4566', .88, 0], ['#e6e4de', .7, 0], ['#e9e6df', .75, 0], ['#b3261e', .85, 0], ['#c98b3e', .8, 0], ['#e9e4dc', .1, 0], ['#6a4526', .1, 0],
  ['#ffffff', .03, 0], ['#c00308', .05, 0], ['#eceeef', .09, 1], ['#b4b5b6', .50, .8], ['#7a3a06', .25, 0, '#ff7a10'], ['#c47f52', .32, 1], ['#d9d6c6', .45, 0]];
const GLOW = {4: 1.6, 5: 1.4, 32: 2.4, 33: 2.2, 34: 3, 35: .7, 48: 1.15, 55: 1.1, 72: .5};

const coarse = matchMedia('(pointer:coarse)').matches;
let C, renderer, scene, camera, composer, sun, cars = [], level = null, playing = false, cam = 0, pick = {map: 1, mode: 0};
// Car parts are built once by the C++ core and shared by every car that uses them.
const parts = {}, part = (what, a = 0, b = 0) => parts[[what, a, b]] ??= readMesh(['part', what, a, b]);
let OPT = {}; // option name -> index, read from the core so both always agree
const hex = v => '#' + (v >>> 0).toString(16).padStart(6, '0');

// Tiling photo-style textures (made by Tools/make_textures.py), mapped by world position
// so every surface gets a consistent real-world scale. Two scales hide the repetition.
const tl = new T.TextureLoader(), TEX = {};
function tex(n) { const t = tl.load('tex/T_' + n + '.jpg'); t.wrapS = t.wrapT = T.RepeatWrapping; t.anisotropy = 8; if (n.endsWith('_C')) t.colorSpace = T.SRGBColorSpace; return t; }
function surface(mat, name, metres, bump, tone) {
  const soil = name === 'Grass' || name === 'Sand';
  if (soil) TEX.Earth ??= [tex('Earth_C'), tex('Earth_N')];
  TEX[name] ??= [tex(name + '_C'), tex(name + '_N')];
  mat.onBeforeCompile = s => {
    s.uniforms.tC = {value: TEX[name][0]}; s.uniforms.tN = {value: TEX[name][1]}; s.uniforms.uWet = WET; if (soil) { s.uniforms.tE = {value: TEX.Earth[0]}; s.uniforms.tEN = {value: TEX.Earth[1]}; } s.uniforms.uGrey = name === 'Rock' ? GREY : {value: 0};
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute float shade;varying float vS;varying vec3 vW,vG;').replace('#include <project_vertex>', '#include <project_vertex>\nvS=shade;vW=(modelMatrix*vec4(transformed,1.)).xyz;vG=normal;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>
varying float vS;varying vec3 vW,vG;uniform sampler2D tC,tN${soil ? ',tE,tEN' : ''};
#define EARTH ${(metres / 3.15).toFixed(3)}
uniform float uWet,uGrey;${NOISE}
vec2 wuv(){vec3 a=abs(vG);return (a.y>.6?vW.xz:a.x>a.z?vW.zy:vW.xy)/${metres.toFixed(2)};}`)
      .replace('#include <color_fragment>', `#include <color_fragment>
vec2 q=wuv();float farK=smoothstep(12.,120.,distance(vW,cameraPosition));
vec3 t1=mix(texture2D(tC,q).rgb,texture2D(tC,q.yx*.61+.37).rgb,.35+.4*farK);float macro=.62+.76*fbm(vec3(vW.x,0.,vW.z)*.07);t1=mix(t1,vec3(dot(t1,vec3(.3333))),uGrey);
diffuseColor.rgb*=t1/${tone.toFixed(4)}*mix(1.,macro,.6);${name === 'Asphalt' ? 'diffuseColor.rgb*=1.-.62*vS;' : name === 'Grass' || name === 'Sand' ? 'float earth=smoothstep(.25,.75,vS+(t1.g/' + tone.toFixed(4) + '-1.)*.35);diffuseColor.rgb=mix(diffuseColor.rgb,mix(texture2D(tE,q*EARTH).rgb,texture2D(tE,q.yx*EARTH*.43+.2).rgb,.3+.4*farK),earth*.9);' : name === 'Rock' ? 'float ly=vW.y*.42+fbm(vW*.05)*2.2;float bed=n3(vec3(ly,3.3,7.7))*.65+n3(vec3(ly*3.1,1.3,5.7))*.35;diffuseColor.rgb*=mix(mix(vec3(.60,.52,.50),vec3(1.34,1.20,1.05),smoothstep(.25,.75,bed)),vec3(1.),uGrey)*(1.-.4*vS);' : 'diffuseColor.rgb*=1.-.4*vS;'}
float pool=uWet*smoothstep(.93,.995,abs(vG).y)*smoothstep(.50,.62,fbm(vW*.21)*.8+fbm(vW*.9)*.2);
diffuseColor.rgb*=mix(1.,.55,uWet)*mix(1.,.5,pool);`)
      .replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nroughnessFactor*=1.-.22*vS;roughnessFactor=mix(roughnessFactor*mix(1.,.5,uWet),.04,pool);')
      .replace('#include <normal_fragment_maps>', `#include <normal_fragment_maps>
{vec3 m=texture2D(tN,q).xyz*2.-1.;${soil ? 'm=mix(m,texture2D(tEN,q*EARTH).xyz*2.-1.,earth);' : ''}m.y=-m.y;m.xy*=${bump.toFixed(2)}*(1.-.85*farK)*(1.-pool);vec3 g=abs(vG);vec3 wt=g.y>.6?vec3(m.x,0.,m.y):g.x>g.z?vec3(0.,m.y,m.x):vec3(m.x,m.y,0.);normal=normalize(normal+(viewMatrix*vec4(wt,0.)).xyz);}`);
  };
  mat.customProgramCacheKey = () => name + metres;
  return mat;
}
// Shared noise for grime, metal flake and puddles.
const NOISE = `
float h3(vec3 p){p=fract(p*.3183099+.1);p*=17.;return fract(p.x*p.y*p.z*(p.x+p.y+p.z));}
float n3(vec3 x){vec3 i=floor(x),f=fract(x);f=f*f*(3.-2.*f);return mix(mix(mix(h3(i),h3(i+vec3(1,0,0)),f.x),mix(h3(i+vec3(0,1,0)),h3(i+vec3(1,1,0)),f.x),f.y),mix(mix(h3(i+vec3(0,0,1)),h3(i+vec3(1,0,1)),f.x),mix(h3(i+vec3(0,1,1)),h3(i+vec3(1,1,1)),f.x),f.y),f.z);}
float fbm(vec3 p){return n3(p)*.5+n3(p*2.1)*.3+n3(p*4.3)*.2;}
`;
const WET = {value: 0}, GREY = {value: 0}; // rock is red only in the desert
// Road film low on the body, uneven polish, and optional metallic flake. Object space, so it moves with the car.
function grime(mat, flake) {
  mat.onBeforeCompile = s => {
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vO;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvO=position;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vO;' + NOISE)
      .replace('#include <color_fragment>', `#include <color_fragment>
float low=clamp(1.-(vO.y+.25)/.45,0.,1.);float film=clamp(low*low*(.3+fbm(vO*5.))*.8+clamp(fbm(vO*2.1)-.66,0.,1.),0.,1.);
${flake ? 'float fc=clamp(dot(normalize(vNormal),normalize(vViewPosition)),0.,1.);diffuseColor.rgb=diffuseColor.rgb*mix(.55,1.06,fc)+step(.965,h3(floor(vO*420.)))*.05*(diffuseColor.rgb+.25)*smoothstep(14.,4.,length(vViewPosition));' : ''}
diffuseColor.rgb=mix(diffuseColor.rgb,vec3(.10,.08,.06),film*.5);`)
      .replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\nroughnessFactor=clamp(roughnessFactor+film*.4+(fbm(vO*11.)-.5)*.10,.03,1.);');
  };
  mat.customProgramCacheKey = () => 'grime' + !!flake; return mat;
}
// Road paint and kerbs: chipped where tyres cross, never a clean flat colour.
function worn(mat) {
  mat.onBeforeCompile = s => {
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vW;').replace('#include <project_vertex>', '#include <project_vertex>\nvW=(modelMatrix*vec4(transformed,1.)).xyz;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vW;' + NOISE)
      .replace('#include <color_fragment>', `#include <color_fragment>
float chip=smoothstep(.60,.70,fbm(vW*9.)*.6+fbm(vW*1.3)*.4);diffuseColor.rgb=mix(diffuseColor.rgb*(.74+.26*fbm(vW*2.7)),vec3(.05),chip*.8);`);
  };
  mat.customProgramCacheKey = () => 'worn'; return mat;
}
// Leaves: alpha cards that share one rounded crown normal, so trees shade as volumes.
function leafy(mat, file) {
  const t = tl.load('tex/T_' + file + '.png'); t.colorSpace = T.SRGBColorSpace; t.anisotropy = 4;
  Object.assign(mat, {map: t, alphaTest: .42, side: T.DoubleSide});
  mat.onBeforeCompile = s => {
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute float shade;varying float vS;varying vec3 vP;').replace('#include <begin_vertex>', `#include <begin_vertex>
vS=shade;
#ifdef USE_INSTANCING
vP=instanceMatrix[3].xyz;
#else
vP=vec3(0.);
#endif`);
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying float vS;varying vec3 vP;' + NOISE)
      .replace('float faceDirection = gl_FrontFacing ? 1.0 : - 1.0;', 'float faceDirection = 1.0;').replace('#include <normal_fragment_begin>', T.ShaderChunk.normal_fragment_begin.replace('gl_FrontFacing ? 1.0 : - 1.0', '1.0'))
      .replace('#include <color_fragment>', `#include <color_fragment>
float hue=n3(vP*.37),lit=n3(vP*1.9+3.);diffuseColor.rgb*=mix(vec3(1.04,1.,.66),vec3(.74,.98,.84),hue)*(${file === 'Needle' ? '1.25' : '.82'}+.45*lit)*(1.-.68*vS);`)
      .replace('#include <emissivemap_fragment>', '#include <emissivemap_fragment>\ntotalEmissiveRadiance+=diffuseColor.rgb*(1.-vS)*.10;')
      .replace('#include <lights_physical_fragment>', '#include <lights_physical_fragment>\nmaterial.specularColor=vec3(.015);material.specularF90=0.;');
  };
  mat.customProgramCacheKey = () => 'leaf' + file; return mat;
}
// Signs and lit rooms share one picture; shade dims individual windows.
function atlas(mat) {
  const t = tl.load('tex/T_City.jpg'); t.colorSpace = T.SRGBColorSpace; t.anisotropy = 8; mat.map = mat.emissiveMap = t; mat.envMapIntensity = .35;
  mat.onBeforeCompile = s => {
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nattribute float shade;varying float vS;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvS=shade;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying float vS;').replace('#include <emissivemap_fragment>', '#include <emissivemap_fragment>\ntotalEmissiveRadiance*=1.-vS;');
  };
}
const mats = M.map((m, i) => {
  const o = new T.MeshStandardMaterial({color: m[0], roughness: m[1], metalness: m[2]});
  if (m[3]) { o.emissive.set(m[3]); o.emissiveIntensity = GLOW[i]; }
  const S = {10: ['Asphalt', 1.6, .8, 0.0200], 13: ['Grass', 4, .9, 0.0482], 14: ['Sand', 3, .8, 0.2324], 37: ['Asphalt', 1.1, .7, 0.0200], 40: ['Concrete', 1.3, .35, 0.2248], 15: ['Concrete', 4, .6, 0.2248], 25: ['Concrete', 4, .6, 0.2248], 26: ['Sand', 5, .8, 0.2324], 27: ['Rock', 9, 1.0, 0.1038], 29: ['Concrete', 9, .3, 0.2248], 30: ['Concrete', 9, .3, 0.2248], 31: ['Concrete', 9, .3, 0.2248], 18: ['Bark', 1.1, 1.1, .0890], 45: ['Brick', 2.2, .9, .0817], 46: ['Stone', 2.6, .8, .2467], 47: ['Paving', 3.6, .7, .2033]}[i];
  if (S) surface(o, ...S); else if ([1, 2, 6, 7, 8, 9].includes(i)) grime(o); else if (i === 11 || i === 12 || i === 49 || i === 50) worn(o); if (i === 48) atlas(o);
  if (i === 42) leafy(o, 'Leaf'); if (i === 43) leafy(o, 'Needle');
  if (i === 68 || i === 69) { const l = new T.MeshPhysicalMaterial({color: m[0], roughness: m[1], transparent: true, opacity: i === 68 ? .13 : .46, depthWrite: false, clearcoat: 1, clearcoatRoughness: .02, envMapIntensity: 1.6}); return l; }
  if (i === 3) Object.assign(o, {transparent: true, opacity: .42, depthWrite: false});
  return o;
});

function readMesh(which) {
  let n = 1; if (which === 'tuft') C._buildTuft(); else if (which[0] === 'part') C._buildPart(...which.slice(1)); else if (Array.isArray(which)) C._buildPlant(...which); else n = C._buildTrack();
  const k = C._materials(), out = [];
  for (let c = 0; c < n; c++) for (let m = 0; m < k; m++) {
    const vc = C._vertexCount(c, m), ic = C._indexCount(c, m);
    if (!ic) continue;
    let p = C._vertices(c, m) >> 2; const v = new T.InterleavedBuffer(C.HEAPF32.slice(p, p + vc * 6), 6);
    p = C._shades(c, m) >> 2; const sh = p ? C.HEAPF32.slice(p, p + vc) : new Float32Array(vc);
    p = C._indices(c, m) >> 2; const ix = C.HEAP32.slice(p, p + ic);
    const g = new T.BufferGeometry();
    g.setAttribute('position', new T.InterleavedBufferAttribute(v, 3, 0)); g.setAttribute('normal', new T.InterleavedBufferAttribute(v, 3, 3));
    if (which[0] === 'part' && which[1] === 7 && which[2] === 2 && (m === 56 || m === 57)) { p = C._uvs(c, m) >> 2; g.setAttribute('uv', new T.BufferAttribute(C.HEAPF32.slice(p, p + vc * 2), 2)); }
    if (m === 42 || m === 43 || m === 48) { p = C._uvs(c, m) >> 2; const uv = C.HEAPF32.slice(p, p + vc * 2); for (let i = 1; i < uv.length; i += 2) uv[i] = 1 - uv[i]; g.setAttribute('uv', new T.BufferAttribute(uv, 2)); }
    g.setAttribute('shade', new T.BufferAttribute(sh, 1));
    g.setIndex(new T.BufferAttribute(new Uint32Array(ix.buffer), 1));
    out.push([g, m]);
  }
  return out;
}

// Photographed dusk (Poly Haven, CC0), stored as pow(light / 16, .4), turned so its sun meets ours, fading into the haze.
function photoSky(L) {
  const t = tl.load('tex/T_' + L.sky + '.jpg', () => { if (level === L && scene) lightFromSky(L); }); t.wrapS = T.RepeatWrapping; t.minFilter = T.LinearFilter; t.generateMipmaps = false;
  return new T.Mesh(new T.SphereGeometry(4500, 48, 32), new T.ShaderMaterial({side: T.BackSide, depthWrite: false, fog: false, uniforms: {t: {value: t}, f: {value: new T.Color(L.fog[0])}, s: {value: new T.Vector3(...L.sun).normalize()}, c: {value: new T.Color(L.sunC)}},
    vertexShader: 'varying vec3 d;void main(){d=normalize(position);gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
    fragmentShader: `varying vec3 d;uniform sampler2D t;uniform vec3 f,s,c;
void main(){vec3 v=normalize(d);float az=(atan(v.z,v.x)-atan(s.z,s.x))/6.2831853+.6056;float q=max(dot(v,s),0.);
vec3 k=pow(texture2D(t,vec2(az,.5+asin(clamp(max(v.y,.004),0.,1.))/3.14159265)).rgb,vec3(2.5))*16.;k=min(k,vec3(5.))*vec3(1.05,.98,.88);
k=mix(k,f*(1.+.9*pow(q,5.)),exp(-max(v.y,0.)*9.)*.85);k+=c*(pow(q,1600.)*14.+pow(q,40.)*.5);gl_FragColor=vec4(k,1.);
#include <colorspace_fragment>
}`}));
}
function lightFromSky(L) {
  const pm = new T.PMREMGenerator(renderer), es = new T.Scene(); es.add(L.dome || (L.sky ? skies[L.sky] : skyDome(L)));
  es.add(new T.Mesh(new T.CircleGeometry(4000, 24).rotateX(-Math.PI / 2).translate(0, -200, 0), new T.MeshBasicMaterial({color: L.hemi[1]})));
  scene.environment = pm.fromScene(es, 0, .1, 9000).texture; scene.environmentIntensity = L.env || .55; pm.dispose();
  if (L.sky) scene.add(L.dome || skies[L.sky]);
}
const skies = {}, LENS = {uniforms: {tDiffuse: {value: null}}, vertexShader: 'varying vec2 u;void main(){u=uv;gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
  fragmentShader: 'varying vec2 u;uniform sampler2D tDiffuse;void main(){vec3 c=texture2D(tDiffuse,u).rgb;vec2 p=u-.5;float l=dot(c,vec3(.3,.59,.11));c=mix(vec3(l),c,1.06);c=mix(c*vec3(.97,.98,1.05),c*vec3(1.03,1.,.95),smoothstep(.1,.7,l));c*=1.-.62*dot(p,p)*1.25;gl_FragColor=vec4(c,1.);}'};
function skyDome(L) {
  if (L.sky) return skies[L.sky] ??= photoSky(L);
  const g = new T.SphereGeometry(4500, 32, 20), m = new T.ShaderMaterial({side: T.BackSide, depthWrite: false, fog: false, uniforms: {a: {value: new T.Color(L.top)}, b: {value: new T.Color(L.low)}, s: {value: new T.Vector3(...L.sun).normalize()}, c: {value: new T.Color(L.sunC)}},
    vertexShader: 'varying vec3 d;void main(){d=normalize(position);gl_Position=projectionMatrix*modelViewMatrix*vec4(position,1.);}',
    fragmentShader: `varying vec3 d;uniform vec3 a,b,s,c;
float h(vec2 p){return fract(sin(dot(p,vec2(12.9,78.2)))*43758.5);}float n(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.-2.*f);return mix(mix(h(i),h(i+vec2(1,0)),f.x),mix(h(i+vec2(0,1)),h(i+1.),f.x),f.y);}
void main(){vec3 v=normalize(d);float y=max(v.y,0.);vec3 k=mix(b,a,pow(y,.45));float q=max(dot(v,s),0.);k+=c*(pow(q,900.)*3.+pow(q,12.)*.28);
if(v.y>.02){vec2 p=v.xz/(v.y+.12)*1.6;float f=.5*n(p)+.3*n(p*2.3)+.2*n(p*5.1);k=mix(k,mix(b,vec3(1.),.45),smoothstep(.52,.85,f)*.6*smoothstep(.02,.25,v.y));}
gl_FragColor=vec4(k,1.);
#include <colorspace_fragment>
}`});
  return new T.Mesh(g, m);
}

function initGraphics() {
  renderer = new T.WebGLRenderer({canvas: $('view'), antialias: !coarse, powerPreference: 'high-performance'});
  renderer.setPixelRatio(Math.min(devicePixelRatio, coarse ? 1.25 : 1.5));
  renderer.shadowMap.enabled = true; renderer.shadowMap.type = T.PCFSoftShadowMap;
  renderer.toneMapping = T.ACESFilmicToneMapping;
  camera = new T.PerspectiveCamera(62, 1, .15, 6000);
  addEventListener('resize', size);
}
function size() {
  const w = innerWidth, h = innerHeight;
  renderer.setSize(w, h, false); composer?.setSize(w, h); camera.aspect = w / h; camera.updateProjectionMatrix();
}

const smokeTex = (() => { const c = document.createElement('canvas'); c.width = c.height = 64; const x = c.getContext('2d'), g = x.createRadialGradient(32, 32, 2, 32, 32, 32); g.addColorStop(0, '#fff'); g.addColorStop(1, '#fff0'); x.fillStyle = g; x.fillRect(0, 0, 64, 64); return new T.CanvasTexture(c); })();
let testView = null, probe = null, ao = null, slow = 0, frameNo = 0, forest = null, smoke = [], smokeAt = 0, grassFields = [];

function loadLevel(map, wet) {
  if (level) { scene.traverse(o => { if (o.userData.own) o.geometry.dispose(); }); }
  const L = MAPS[map];
  scene = new T.Scene(); level = L;
  scene.fog = new T.Fog(L.fog[0], L.fog[1] * (wet ? .5 : 1), L.fog[2] * (wet ? .6 : 1));
  const dome = skyDome(L); scene.add(dome); scene.userData.dome = dome;
  lightFromSky(L);
  scene.add(new T.HemisphereLight(...L.hemi));
  sun = new T.DirectionalLight(L.sunC, L.sunI * (wet ? .35 : 1)); sun.castShadow = true; sun.shadow.mapSize.set(2048, 2048); sun.shadow.normalBias = .06;
  Object.assign(sun.shadow.camera, {left: -55, right: 55, top: 55, bottom: -55, near: 1, far: 500}); scene.add(sun, sun.target);
  renderer.toneMappingExposure = L.exp;
  WET.value = wet ? 1 : 0; GREY.value = map === 2 ? 0 : 1; mats[42].color.set(L.sky ? '#a89a7c' : '#ffffff'); mats[10].color.set(L.sky ? '#5a5349' : M[10][0]); mats[11].color.set(L.sky ? '#b9b2a4' : M[11][0]); mats[15].color.set(L.sky ? '#8c877e' : M[15][0]); mats[25].color.set(L.sky ? '#7d766c' : M[25][0]);
  for (const [g, m] of readMesh('track')) { const o = new T.Mesh(g, mats[m]); o.receiveShadow = true; o.castShadow = ![10, 11, 13, 25, 26, 28].includes(m); o.userData.own = true; o.matrixAutoUpdate = false; scene.add(o); }
  if (L.night) { // pools of light under the street lamps
    let p = C._lamps(0) >> 2; const n = C.HEAPF32[p], a = C.HEAPF32.slice(p + 1, p + 1 + n * 3);
    const im = new T.InstancedMesh(new T.PlaneGeometry(24, 24).rotateX(-Math.PI / 2), new T.MeshBasicMaterial({map: smokeTex, color: '#ffb066', transparent: true, opacity: L.sky ? .05 : .13, blending: T.AdditiveBlending, depthWrite: false, fog: false}), n), m4 = new T.Matrix4();
    for (let i = 0; i < n; i++) im.setMatrixAt(i, m4.makeTranslation(a[i * 3], a[i * 3 + 1] - 7.9, a[i * 3 + 2]));
    im.frustumCulled = false; scene.add(im);
  }
  grassFields = [];
  { let p = C._grass() >> 2; const n = C.HEAPF32[p], a = C.HEAPF32.slice(p + 1, p + 1 + n * 6), SEG = 40;
    if (n) {
      const geo = readMesh('tuft')[0][0], uv = geo.attributes.position, cl = new Float32Array(uv.count * 3); for (let i = 0; i < uv.count; i++) { const h = uv.getY(i); cl.set([.35 + .75 * h, .4 + .8 * h, .3 + .55 * h], i * 3); } geo.setAttribute('color', new T.BufferAttribute(cl, 3));
      const mat = new T.MeshStandardMaterial({color: map === 2 ? '#b89a5c' : '#5d7034', roughness: .85, vertexColors: true}), groups = {}, m4 = new T.Matrix4(), q = new T.Quaternion(), Y = new T.Vector3(0, 1, 0), P = new T.Vector3(), S = new T.Vector3(), col = new T.Color();
      for (let i = 0; i < n; i++) (groups[Math.floor(a[i * 6 + 5] / SEG)] ??= []).push(i);
      for (const list of Object.values(groups)) {
        const im = new T.InstancedMesh(geo, mat, list.length); let cx = 0, cz = 0;
        list.forEach((i, k) => { const o = i * 6, s = a[o + 4]; im.setMatrixAt(k, m4.compose(P.set(a[o], a[o + 1], a[o + 2]), q.setFromAxisAngle(Y, a[o + 3]), S.set(.35 + s, s, .35 + s))); im.setColorAt(k, col.setHSL(0, 0, .75 + .25 * Math.random())); cx += a[o]; cz += a[o + 2]; });
        im.receiveShadow = true; im.frustumCulled = false; scene.add(im); grassFields.push([im, cx / list.length, cz / list.length]);
      }
    } }
  forest = null;
  { const p = C._plants() >> 2, n = C.HEAPF32[p], a = C.HEAPF32.slice(p + 1, p + 1 + n * 6), kinds = Array.from({length: 8}, () => []);
    const m4 = new T.Matrix4(), q = new T.Quaternion(), Y = new T.Vector3(0, 1, 0);
    for (let i = 0; i < n; i++) { const o = i * 6, s = a[o + 4]; kinds[a[o + 5]].push({x: a[o], z: a[o + 2], m: m4.compose(new T.Vector3(a[o], a[o + 1], a[o + 2]), q.setFromAxisAngle(Y, a[o + 3]), new T.Vector3(s, s, s)).toArray()}); }
    if (n) forest = {x: 1e9, z: 1e9, kinds: kinds.map((list, k) => ({list, lods: [0, 1].map(l => list.length ? readMesh([k, l]).map(([g, m]) => { const im = new T.InstancedMesh(g, mats[m], list.length); im.castShadow = !l; im.receiveShadow = true; im.frustumCulled = false; scene.add(im); return im; }) : [])}))};
  }
  // The player's car reflects the real surroundings, not just the sky.
  probe?.renderTarget.dispose(); probe = coarse ? null : new T.CubeCamera(.6, 1500, new T.WebGLCubeRenderTarget(192, {type: T.HalfFloatType, generateMipmaps: true, minFilter: T.LinearMipmapLinearFilter}));
  cars = [];
  for (let i = 0, n = C._carCount(); i < n; i++) cars.push(makeCar(i));
  smoke = Array.from({length: 70}, () => { const s = new T.Sprite(new T.SpriteMaterial({map: smokeTex, color: L.night ? '#b79ab0' : '#ddd8d2', transparent: true, opacity: 0, depthWrite: false})); s.visible = false; scene.add(s); return s; });
  makeComposer(L, dome);
  size(); drawTrack();
}

function makeComposer(L, dome) {
  composer = null;
  if (!coarse) { composer = new EffectComposer(renderer, new T.WebGLRenderTarget(innerWidth, innerHeight, {type: T.HalfFloatType, samples: 4})); composer.addPass(new RenderPass(scene, camera)); ao = new GTAOPass(scene, camera, innerWidth, innerHeight); ao.updateGtaoMaterial({radius: .7, distanceExponent: 1.4, thickness: 1, scale: 1.1, samples: 12}); ao.blendIntensity = .9;
    const run = ao.overrideVisibility.bind(ao), back = ao.restoreVisibility.bind(ao); let seen = [];
    ao.overrideVisibility = () => { run(); seen = []; scene.traverse(o => { if (o.isSprite || o.material?.transparent || o === dome) { seen.push([o, o.visible]); o.visible = false; } }); }; ao.restoreVisibility = () => { back(); for (const [o, v] of seen) o.visible = v; };
    // The shading pass ignores transparency, so leaf cards would darken the sky as solid squares.
    const hide = ao.overrideVisibility.bind(ao);
    ao.overrideVisibility = () => { hide(); scene.traverse(o => { if (o.material === mats[42] || o.material === mats[43]) o.visible = false; }); };
    composer.addPass(ao); composer.addPass(new UnrealBloomPass(new T.Vector2(innerWidth / 2, innerHeight / 2), L.night ? .20 : .08, .5, .95)); composer.addPass(new OutputPass()); if (L.sky) composer.addPass(new ShaderPass(LENS)); }
}

// Paint finishes: metallic, gloss, pearl, satin, matt.
const FINISH = [{metalness: .5, roughness: .30, clearcoat: 1, clearcoatRoughness: .03, flake: true}, {metalness: 0, roughness: .42, clearcoat: 1, clearcoatRoughness: .02}, {metalness: .25, roughness: .34, clearcoat: 1, clearcoatRoughness: .03, iridescence: .85, iridescenceIOR: 1.7, iridescenceThicknessRange: [260, 260], flake: true},
  {metalness: .35, roughness: .46, clearcoat: .25, clearcoatRoughness: .45}, {metalness: 0, roughness: .74, clearcoat: 0}];
/** Everything visible on a car from its look: number per option. `env` is the live reflection, if any. */
function dress(o, look, env, police, apart) {
  const L = n => look[OPT[n]], colour = n => hex(C._swatch(OPT[n], L(n))), own = {};
  const {flake, ...f} = FINISH[L('Finish')], coat = c => grime(new T.MeshPhysicalMaterial({color: c, ...f}), flake);
  const paint = coat(colour('Paint')), second = coat(colour('Stripe colour')), stripes = L('Stripes');
  Object.assign(own, {0: paint, 5: mats[5].clone(), 51: L('Bonnet') ? mats[2] : paint, 52: stripes & 1 ? second : paint, 53: stripes & 2 ? second : paint});
  own[5].emissive.set('#ff0a06'); own[3] = mats[3].clone(); own[3].opacity = [.30, .55, .86][L('Window tint')];
  own[6] = grime(new T.MeshStandardMaterial({color: colour('Wheel colour'), roughness: .3, metalness: L('Wheel colour') === 4 ? .1 : .75}));
  own[9] = grime(new T.MeshPhysicalMaterial({color: colour('Brake calipers'), roughness: .4, clearcoat: .8})); own[1] = police ? mats[22] : mats[1].clone();
  if (env) for (const m of [paint, second, own[3], own[1]]) { m.envMap = env; m.envMapIntensity = 1; }
  const put = (to, list, skip) => { for (const [g, m] of list) { const k = new T.Mesh(g, m === 6 && skip ? mats[6] : own[m] || mats[m]); k.castShadow = true; k.receiveShadow = true; to.add(k); } };
  const model = L('Car');
  own[54] = mats[54].clone(); own[54].color.set(hex(C._carFit(model, 10))); own[55] = mats[55].clone(); own[55].emissive.set(hex(C._carFit(model, 11)));
  const wide = L('Body kit') === 2 ? .03 : 0;
  // Taken apart, the bodywork and the cabin are groups of their own so they can be lifted off.
  const skin = apart ? new T.Group() : o, cabin = apart ? new T.Group() : o; if (apart) o.add(skin, cabin);
  put(skin, part(apart ? 15 : 0, model), true); if (L('Rear wing')) put(skin, part(1, model, L('Rear wing'))); if (L('Body kit')) put(skin, part(2, model, L('Body kit')));
  if (apart) {
    own[6] = mats[6]; put(cabin, part(16, model)); put(o, part(12, model));
    if (apart > 1) { const ghost = {}; for (const [g, m] of part(13, model)) { const k = new T.Mesh(g, ghost[m] ??= Object.assign((own[m] || mats[m]).clone(), {transparent: true, opacity: .09, depthWrite: false})); k.renderOrder = 2; o.add(k); } put(o, part(14, model)); } else put(o, part(13, model));
  }
  const wheels = [0, 1, 2, 3].map(w => { const h = new T.Group(), sp = new T.Group(), left = w & 1 ? 0 : 1; put(sp, part(3, L('Wheels'), left)); put(h, part(4, 0, left)); h.add(sp); o.add(h); h.position.set(C._carFit(model, w < 2 ? 1 : 2), -.095, (w & 1 ? 1 : -1) * (.83 + wide)); return [h, sp]; });
  // This car's own steering wheel, which turns with the front wheels.
  const rake = new T.Group(), helm = new T.Group(); put(helm, part(6, model)); rake.add(helm); rake.position.set(C._carFit(model, 3), C._carFit(model, 4), C._carFit(model, 5)); rake.rotation.z = -C._carFit(model, 6); cabin.add(rake);
  if (L('Underglow')) { const g = new T.Mesh(new T.PlaneGeometry(5.6, 3.0).rotateX(-Math.PI / 2), new T.MeshBasicMaterial({map: smokeTex, color: colour('Underglow'), transparent: true, opacity: .75, blending: T.AdditiveBlending, depthWrite: false, fog: false})); g.position.y = -.40; o.add(g); }
  return {wheels, tail: own[5], helm, skin, cabin};
}
// Distant copy of a car part: points merged on a fine grid, so eight cars stay cheap to draw.
const farCache = new Map();
function farther(g, cell = .055) {
  let f = farCache.get(g); if (f) return f;
  const p = g.attributes.position, map = new Map(), to = new Uint32Array(p.count), P = [], N = [], S = [], sh = g.attributes.shade, I = [];
  const V = p.data.array, st = p.data.stride, // position then normal, as readMesh packs them
    q = v => Math.round(v / cell) + 128, d = v => Math.round(v) + 1;
  for (let i = 0; i < p.count; i++) {
    // Opposite-facing skins must not merge, or thin panels fold through each other.
    const o = i * st, x = V[o], y = V[o + 1], z = V[o + 2], a = V[o + 3], b = V[o + 4], c = V[o + 5], k = (((q(x) * 256 + q(y)) * 256 + q(z)) * 3 + d(a)) * 9 + d(b) * 3 + d(c); let j = map.get(k);
    if (j === undefined) { map.set(k, j = P.length / 3); P.push(x, y, z); N.push(a, b, c); S.push(sh.array[i]); } to[i] = j;
  }
  const ix = g.index.array; for (let i = 0; i < ix.length; i += 3) { const a = to[ix[i]], b = to[ix[i + 1]], c = to[ix[i + 2]]; if (a !== b && b !== c && a !== c) I.push(a, b, c); }
  f = new T.BufferGeometry(); f.setAttribute('position', new T.Float32BufferAttribute(P, 3)); f.setAttribute('normal', new T.Float32BufferAttribute(N, 3)); f.setAttribute('shade', new T.Float32BufferAttribute(S, 1)); f.setIndex(I);
  farCache.set(g, f); return f;
}
const lookOf = i => Array.from({length: C._optionCount()}, (_, k) => C._getLook(i, k));

function makeCar(i) {
  const o = new T.Group(), police = readCar(i).police, {wheels, tail, helm} = dress(o, lookOf(i), i === 0 && probe ? probe.renderTarget.texture : null, police);
  const flame = new T.Sprite(new T.SpriteMaterial({map: smokeTex, color: '#59c8ff', blending: T.AdditiveBlending, depthWrite: false})); flame.position.set(C._carFit(C._getLook(i, OPT.Car), 13) - .27, -.02, 0); flame.scale.set(.34, .16, 1); o.add(flame);
  const bar = [];
  if (police) for (const [z, c] of [[-.3, '#ff2030'], [.3, '#2060ff']]) { const b = new T.Mesh(new T.BoxGeometry(.18, .1, .5), new T.MeshStandardMaterial({color: '#222', emissive: c})); b.position.set(-.35, .86, z); o.add(b); bar.push(b.material); }
  if (i === 0 && level.night) { const l = new T.SpotLight('#fff0d8', 260, 95, .42, .6, 1.4); l.position.set(C._carFit(C._getLook(0, OPT.Car), 12) - .24, .25, 0); l.target.position.set(30, -1.6, 0); o.add(l, l.target); }
  const swap = []; if (i) o.traverse(k => { if (k.isMesh && k.geometry.attributes.shade) { swap.push([k, k.geometry, farther(k.geometry)]); k.geometry = swap.at(-1)[2]; } });
  scene.add(o);
  return {o, wheels, tail, helm, flame, bar, swap, near: !i};
}
function readCar(i) {
  const p = (C._transforms() >> 2) + i * 22, h = C.HEAPF32;
  return {active: h[p] > 0, police: h[p + 1] > 0, pos: [h[p + 2], h[p + 3], h[p + 4]], q: [h[p + 5], h[p + 6], h[p + 7], h[p + 8]], steer: h[p + 9], spin: h.subarray(p + 10, p + 14), hub: h.subarray(p + 14, p + 18), brake: h[p + 18], nitro: h[p + 19] > 0, slip: h[p + 20], impact: h[p + 21]};
}

const keys = new Set();
addEventListener('keydown', e => {
  if (!playing) return;
  if (/^(Arrow|Space)/.test(e.code)) e.preventDefault();
  if (!e.repeat) { if (e.code === 'KeyC') cam = (cam + 1) % 4; if (e.code === 'KeyR') C._recover(); if (e.code === 'KeyE') C._shift(1); if (e.code === 'KeyQ') C._shift(-1); if (e.code === 'Escape') stop(); }
  keys.add(e.code);
});
addEventListener('keyup', e => keys.delete(e.code)); addEventListener('blur', () => keys.clear());
for (const b of document.querySelectorAll('#touch button')) { b.onpointerdown = e => { b.setPointerCapture(e.pointerId); keys.add(b.dataset.k); }; b.onpointerup = b.onpointercancel = () => keys.delete(b.dataset.k); b.oncontextmenu = e => e.preventDefault(); }
let padWas = [];
function readInput() {
  const k = (...a) => a.some(x => keys.has(x)) ? 1 : 0;
  const r = {steer: k('ArrowRight', 'KeyD') - k('ArrowLeft', 'KeyA'), gas: k('ArrowUp', 'KeyW'), brake: k('ArrowDown', 'KeyS'), hand: k('Space'), nos: k('ShiftLeft', 'ShiftRight')};
  let p; try { p = [...navigator.getGamepads()].find(Boolean); } catch { /* blocked in this frame */ }
  if (p) {
    const x = p.axes[0] || 0; if (Math.abs(x) > .08) r.steer = Math.sign(x) * ((Math.abs(x) - .08) / .92) ** 1.4;
    const b = i => p.buttons[i]?.value || 0; r.gas = Math.max(r.gas, b(7)); r.brake = Math.max(r.brake, b(6)); r.hand = Math.max(r.hand, b(1)); r.nos = Math.max(r.nos, b(0));
    const hit = i => b(i) > .5 && !(padWas[i] > .5); if (hit(3)) cam = (cam + 1) % 4; if (hit(8)) C._recover(); if (hit(5)) C._shift(1); if (hit(4)) C._shift(-1);
    padWas = p.buttons.map(q => q.value);
  }
  return r;
}

let audio;
function startAudio() {
  try {
    audio ??= new AudioContext(); audio.resume(); if (audio.apex) return;
    const n = audio.createScriptProcessor(1024, 0, 1); n.onaudioprocess = e => { const o = e.outputBuffer.getChannelData(0); if (!playing) return o.fill(0); const p = C._sound(o.length, audio.sampleRate) >> 2; o.set(C.HEAPF32.subarray(p, p + o.length)); };
    const g = audio.createGain(); g.gain.value = .45; n.connect(g).connect(audio.destination); audio.apex = n;
  } catch { /* no sound is fine */ }
}

let last = 0, camP = new T.Vector3(), camL = new T.Vector3(), shake = 0, banner = 0, bannerText = '';
function frame(now) {
  if (!playing) return;
  requestAnimationFrame(frame);
  const dt = T.MathUtils.clamp((now - last) / 1000 || .016, 0, .05); last = now;
  const i = readInput(); C._tick(dt, i.steer, i.gas, i.brake, i.hand, i.nos);
  const h = Array.from(C.HEAPF32.subarray(C._readHud() >> 2, (C._readHud() >> 2) + 30));
  cars.forEach((c, n) => {
    const s = readCar(n); c.o.visible = s.active; if (!s.active) return;
    c.o.position.set(...s.pos); c.o.quaternion.set(...s.q);
    if (n) { const d = c.o.position.distanceTo(camera.position), near = d < (c.near ? 21 : 17); if (near !== c.near) { c.near = near; for (const [k, full, far] of c.swap) { k.geometry = near ? full : far; k.visible = near || far.index.count > 360; k.castShadow = near || far.index.count > 3000; } } }
    c.wheels.forEach(([hub, sp], w) => { hub.position.y = s.hub[w]; if (w < 2) hub.rotation.y = -s.steer; sp.rotation.z = -s.spin[w]; });
    c.helm.rotation.x += (T.MathUtils.clamp(s.steer * 7, -1.9, 1.9) - c.helm.rotation.x) * Math.min(1, dt * 14);
    c.tail.emissiveIntensity = s.brake > .05 ? 5 : 1.2; c.flame.visible = s.nitro; if (s.nitro) c.flame.scale.x = .30 + Math.random() * .22;
    c.bar.forEach((b, k) => b.emissiveIntensity = (Math.floor(now / 110) % 4 < 2) === !k ? 9 : .2);
    if (s.slip > 3 && Math.random() < .7) for (const z of [-.8, .8]) puff(c.o.localToWorld(new T.Vector3(-1.3, -.3, z)), Math.min(1, s.slip / 12));
    if (n === 0) shake = Math.max(shake * Math.exp(-dt * 6), Math.min(1, s.impact / 12));
  });
  for (const s of smoke) if (s.visible) { s.userData.t += dt; const t = s.userData.t / .9; if (t > 1) s.visible = false; s.position.y += dt * .8; s.scale.setScalar(.8 + 3 * t); s.material.opacity = .32 * s.userData.a * (1 - t); }
  moveCamera(dt, h); sunFollow(); if (testView) { camera.position.set(...testView[0]); camera.lookAt(...testView[1]); camera.fov = testView[2] || 60; camera.updateProjectionMatrix(); }
  sortForest();
  for (const [g, x, z] of grassFields) g.visible = Math.hypot(x - camera.position.x, z - camera.position.z) < (coarse ? 90 : 190); scene.userData.dome.position.copy(camera.position);
  drawHud(h, dt);
  frameNo++;
  if (probe && frameNo % 4 === 1) { // the car sees its real surroundings, minus itself
    const me = cars[0].o, off = cars.filter(c => c.o.visible && c.o.position.distanceTo(me.position) > 40); me.visible = false; for (const c of off) c.o.visible = false; probe.position.copy(me.position); probe.position.y += .45; probe.update(renderer, scene); me.visible = true; for (const c of off) c.o.visible = true;
  }
  // Step quality down on slower machines rather than drop frames.
  slow = dt > .024 ? slow + 1 : Math.max(0, slow - 1);
  if (slow > 90 && ao?.enabled) { ao.enabled = false; slow = 0; } else if (slow > 90 && probe) { probe = null; slow = 0; }
  composer ? composer.render() : renderer.render(scene, camera);
}
function puff(p, a) { const s = smoke[smokeAt++ % smoke.length]; s.position.copy(p); s.visible = true; s.userData = {t: 0, a}; }
function moveCamera(dt, h) {
  const o = cars[0].o, v = h[0] / 3.6, f = new T.Vector3(1, 0, 0).applyQuaternion(o.quaternion), q = o.position;
  if (cam === 0) {
    // Trails the direction of travel a little, so drifts read clearly.
    const a = h[27] * .55, d = new T.Vector3(f.x * Math.cos(a) - f.z * Math.sin(a), 0, f.x * Math.sin(a) + f.z * Math.cos(a)).normalize();
    const want = q.clone().addScaledVector(d, -(5.6 + v * .012)).add(new T.Vector3(0, 1.75, 0)); const k = camP.distanceTo(want) > 30 ? 1 : 1 - Math.exp(-dt * 11);
    camP.lerp(want.addScaledVector(d, 0), k); camL.lerp(q.clone().addScaledVector(d, 7).add(new T.Vector3(0, .55, 0)), k > .9 ? 1 : 1 - Math.exp(-dt * 16));
    const lag = camP.clone().sub(q); if (lag.length() > 8.5) camP.copy(q).add(lag.setLength(8.5));
    camera.position.copy(camP);
  } else { const m = C._getLook(0, OPT.Car), at = cam === 1 ? [7, 8, 9].map(k => C._carFit(m, k)) : cam === 2 ? [.95, .72, 0] : [C._carFit(m, 12) + .10, .15, 0]; // driver's eyes, bonnet, bumper
    camera.position.copy(o.localToWorld(new T.Vector3(...at))); camL.copy(o.localToWorld(cam === 1 ? new T.Vector3(30, at[1] - 3.3, at[2]) : new T.Vector3(30, .4, 0))); }
  const j = shake * (cam === 1 ? .02 : .12) + (v > 55 ? (v - 55) * .0006 : 0); camera.position.add(new T.Vector3((Math.random() - .5) * j, (Math.random() - .5) * j, (Math.random() - .5) * j));
  camera.lookAt(camL);
  const fov = (cam === 1 ? 70 : 60) + v * (cam === 1 ? .06 : .16) + (readCar(0).nitro ? 9 : 0); camera.fov += (fov - camera.fov) * (1 - Math.exp(-dt * 5)); camera.updateProjectionMatrix();
}
// One draw per species and detail level: near trees in full, far ones simplified.
function sortForest() {
  const c = camera.position; if (!forest || Math.hypot(c.x - forest.x, c.z - forest.z) < 12) return;
  forest.x = c.x; forest.z = c.z; const near = coarse ? 80 : 150;
  for (const {list, lods} of forest.kinds) {
    const n = [0, 0];
    for (const t of list) { const d = Math.hypot(t.x - c.x, t.z - c.z), l = d < near ? 0 : 1; if (d > 1600) continue; for (const im of lods[l]) im.instanceMatrix.array.set(t.m, n[l] * 16); n[l]++; }
    lods.forEach((ims, l) => { for (const im of ims) { im.count = n[l]; im.visible = n[l] > 0; im.instanceMatrix.needsUpdate = true; } });
  }
}
function sunFollow() { const p = cars[0].o.position; sun.target.position.copy(p); sun.position.copy(p).addScaledVector(new T.Vector3(...level.sun).normalize(), 220); }

const time = s => s > 0 ? Math.floor(s / 60) + ':' + (s % 60).toFixed(2).padStart(5, '0') : '–:––.––';
let track, tBox, paid = false, paidSum = 0;
function drawTrack() {
  const n = C._nodeCount(), p = C._nodeLine() >> 2, a = C.HEAPF32.slice(p, p + n * 2); let x0 = 1e9, x1 = -1e9, y0 = 1e9, y1 = -1e9;
  for (let i = 0; i < n; i++) { x0 = Math.min(x0, a[i * 2]); x1 = Math.max(x1, a[i * 2]); y0 = Math.min(y0, a[i * 2 + 1]); y1 = Math.max(y1, a[i * 2 + 1]); }
  track = a; const s = 300 / Math.max(x1 - x0, y1 - y0); tBox = (x, y) => [170 + (x - (x0 + x1) / 2) * s, 170 + (y - (y0 + y1) / 2) * s];
}
function drawHud(h, dt) {
  const [kmh, rpm, gear, nos, state, clock, pos, racers, lap, lt, ll, bl, score, chain, mult, heat, bust, evade, pst, reward, dmg] = h, m = pick.mode;
  $('pos').innerHTML = m === 0 ? `${pos}<small> / ${racers}</small>` : m === 2 ? `${Math.max(0, 120 - Math.max(0, clock)).toFixed(0)}<small> s left</small>` : '';
  const laps = $('laps').value;
  $('times').textContent = ''; const add = t => { const d = document.createElement('div'); d.textContent = t; $('times').append(d); };
  if (m === 0) add(`Lap ${Math.min(lap + 1, laps)} of ${laps}`); if (m === 0 || m === 3) { add(time(lt)); add('Best ' + time(bl)); if (!h[24]) add('Lap not valid'); } if (m !== 3) add('Style ' + Math.round(score).toLocaleString());
  $('heat').hidden = m !== 1; if (m === 1) { $('heatT').textContent = pst === 1 ? 'Losing them…' : 'Heat ' + Math.floor(heat) + ' · ' + h[28] + ' units left'; $('bust').style.width = bust * 100 + '%'; $('evade').style.width = evade * 100 + '%'; }
  $('sub').textContent = chain > 30 ? `+${Math.round(chain).toLocaleString()}  ×${mult.toFixed(1)}` : '';
  if (state === 2 && !paid) { paid = true; paidSum = C._payout(Math.round(reward)); C._setCash(C._getCash() + paidSum); saveGarage(); }
  let msg = '';
  if (state === 0) msg = clock > -3 ? String(Math.ceil(-clock)) : ''; else if (clock < 1) msg = 'Go';
  if (state === 2) { msg = m === 0 ? (pos === 1 ? 'You win' : `P${pos}`) : m === 1 ? (pst === 2 ? 'Escaped' : 'Busted') : 'Time up'; $('sub').textContent = `Earned $${paidSum.toLocaleString()}`; $('back').style.display = 'block'; }
  $('msg').textContent = msg;
  // minimap
  let x = $('map2').getContext('2d'); x.clearRect(0, 0, 340, 340); x.beginPath(); for (let i = 0; i < track.length; i += 8) x.lineTo(...tBox(track[i], track[i + 1])); x.closePath(); x.lineJoin = 'round'; x.strokeStyle = '#1c0a25cc'; x.lineWidth = 13; x.stroke(); x.strokeStyle = '#fff3ea'; x.lineWidth = 5; x.stroke();
  for (let i = cars.length - 1; i >= 0; i--) { const c = readCar(i); if (!c.active) continue; const [a, b] = tBox(c.pos[0], c.pos[2]); x.beginPath(); x.arc(a, b, i ? 8 : 11, 0, 7); x.fillStyle = i ? (c.police ? '#4d8dff' : '#ff7a5c') : '#53d8c9'; x.fill(); x.lineWidth = 3; x.strokeStyle = '#1c0a25'; x.stroke(); }
  // tachometer and nitrous
  x = $('dash').getContext('2d'); x.clearRect(0, 0, 540, 420); const cx = 330, cy = 230, R = 170, a0 = Math.PI * .75, a1 = Math.PI * 2.1, at = r => a0 + (a1 - a0) * Math.min(1, r / 9500);
  x.lineWidth = 60; x.strokeStyle = '#1c0a2590'; x.beginPath(); x.arc(cx, cy, R - 14, a0, a1); x.stroke();
  x.lineWidth = 16; x.strokeStyle = '#fff3ea'; x.beginPath(); x.arc(cx, cy, R, a0, at(rpm)); x.stroke(); x.strokeStyle = '#ff4d4d'; x.beginPath(); x.arc(cx, cy, R, at(8600), a1); x.stroke();
  x.lineWidth = 12; x.strokeStyle = '#53d8c9'; x.beginPath(); x.arc(cx, cy, R - 26, a0, a0 + (a1 - a0) * nos); x.stroke();
  x.fillStyle = '#fff3ea'; x.shadowColor = '#000a'; x.shadowBlur = 8; x.textAlign = 'center'; x.font = 'italic 800 120px "Saira Condensed",sans-serif'; x.fillText(Math.round(kmh), cx, cy + 32); x.font = '700 32px "Saira Condensed",sans-serif'; x.fillText('km/h', cx, cy + 70); x.font = '700 56px "Saira Condensed",sans-serif'; x.fillText(gear < 0 ? 'R' : gear || 'N', cx, cy + 132); x.shadowBlur = 0;
  if (dmg > .02) { x.font = '700 28px "Saira Condensed",sans-serif'; x.fillText(`Damage ${Math.round(dmg * 100)}%`, cx, cy + 172); }
}


// ---- Garage: the workshop, an orbiting camera, and every option the core offers. ----
let shop = null, tab = 'Car', inShop = false, orbit = {a: -.75, h: .16, d: 6.6, drag: null, idle: 0}, seat = {on: false, a: .22, h: -.30};
const SAVE = 'neon-redline-garage';
function saveGarage() { try { localStorage.setItem(SAVE, JSON.stringify({look: lookOf(-1), cash: C._getCash(), parts: Array.from({length: C._partCount()}, (_, p) => C._partLevel(p)), wear: Array.from({length: C._wearCount()}, (_, o) => [C._getWorn(o), C._ownedMask(o)]), boost: C._getBoost()})); } catch { /* not kept between visits here */ } }
function loadGarage() {
  try { const s = JSON.parse(localStorage.getItem(SAVE)); if (!s) return; s.look.forEach((c, o) => Number.isInteger(c) && C._setLook(o, c)); s.parts.forEach((l, p) => p < C._partCount() && C._setPart(p, l | 0)); if (Number.isFinite(s.cash)) C._setCash(Math.max(0, s.cash | 0)); s.wear?.forEach(([c, bits], o) => { C._setOwnedMask(o, bits | 0); C._tryOn(o, c | 0); }); C._undress(); C._setBoost(s.boost | 0); } catch { /* start fresh */ }
}
function buildShop() {
  const L = {...MAPS[1], fog: ['#d9b192', 60, 1400], exp: .95, env: .5}, sc = new T.Scene(); level = L; scene = sc; WET.value = 0; GREY.value = 1;
  sc.fog = new T.Fog(...L.fog); const dome = skyDome(L); sc.add(dome); sc.userData.dome = dome;
  sun = new T.DirectionalLight(L.sunC, 2.4); sun.position.set(40, 9, -13); sun.castShadow = true; sun.shadow.mapSize.set(2048, 2048); sun.shadow.normalBias = .04; Object.assign(sun.shadow.camera, {left: -13, right: 13, top: 9, bottom: -9, near: 5, far: 70}); sc.add(sun);
  sc.add(new T.HemisphereLight('#ffe6cc', '#5b4a40', .55));
  for (const x of [-5, 0, 5]) { const l = new T.SpotLight('#ffe6c8', 60, 14, 1.15, .8, 1.7); l.position.set(x, 4.2, x ? 0 : -.6); l.target.position.set(x * .7, 0, 0); if (!x) { l.castShadow = true; l.shadow.mapSize.set(2048, 2048); l.shadow.bias = -.0004; l.shadow.normalBias = .02; } sc.add(l, l.target); }
  for (const [g, m] of part(5)) { const k = new T.Mesh(g, shopMat(m)); k.receiveShadow = true; k.castShadow = ![4, 32, 33, 34, 35].includes(m); sc.add(k); }
  // The room lights itself: its own strips and window become the reflections.
  const cube = new T.CubeCamera(.3, 900, new T.WebGLCubeRenderTarget(512, {type: T.HalfFloatType})); cube.position.set(0, 1.15, 0); sc.add(cube);
  if (L.sky) sc.environment = null; renderer.toneMappingExposure = L.exp; dome.position.set(0, 0, 0);
  cube.update(renderer, sc); const pm = new T.PMREMGenerator(renderer); shop = {sc, L, dome, env: pm.fromCubemap(cube.renderTarget.texture).texture, car: null, sun}; pm.dispose(); sc.environment = shop.env; sc.environmentIntensity = .8;
}
const shopMats = {};
function shopMat(m) { // indoors: cleaner floor, warmer timber, glow that suits the exposure
  if (shopMats[m]) return shopMats[m]; const e = {4: 1, 32: 3, 33: 3, 34: 4.5, 35: 1}[m];
  if (m === 15) { const o = surface(new T.MeshStandardMaterial({color: '#7d7a76', roughness: .38}), 'Concrete', 3, .25, .2248); return shopMats[m] = o; }
  if (m === 40) { const o = grime(new T.MeshStandardMaterial({color: '#8a6446', roughness: .62})); return shopMats[m] = o; }
  if (m === 45) return shopMats[m] = surface(new T.MeshStandardMaterial({color: '#6b6460', roughness: .92}), 'Brick', 2.2, .5, .0817);
  if (m === 28) return shopMats[m] = new T.MeshStandardMaterial({color: '#28485a', roughness: .22, metalness: .1});
  if (e) { const o = mats[m].clone(); o.emissiveIntensity = e; return shopMats[m] = o; } return mats[m];
}
function dressShop() {
  if (shop.car) { shop.sc.remove(shop.car); shop.car.traverse(o => { if (o.material && !mats.includes(o.material)) o.material.dispose(); }); }
  const o = new T.Group(), was = shop.lift || 0; shop.up = dress(o, lookOf(-1), null, false, tab === 'Parts' ? strip : 0); shop.lift = tab === 'Parts' && strip ? was : 0; o.position.y = .475; shop.car = o; shop.sc.add(o); raise();
}
// ---- Parts view: the body lifts away, and the camera goes to whatever you pick. ----
let strip = 0, near = null; const aim = {at: new T.Vector3(0, .62, 0), d: 5.6};
const PIECES = [['Headlight', 0, m => [C._carFit(m, 12) - .20, .62, .70], .95, .62, .16], ['Tail light', 0, m => [C._carFit(m, 13) + .10, .72, .62], 1.0, 2.62, .14], ['Wheel and brake', 0, m => [C._carFit(m, 1), .36, .90], 1.15, 1.45, .06],
  ['Grille and badge', 0, m => [C._carFit(m, 12) - .05, .45, 0], 1.15, .25, .12], ['Paint', 0, m => [C._carFit(m, 1), .86, .60], .80, 1.0, .42], ['Exhaust tips', 0, m => [C._carFit(m, 13) - .02, .40, .30], .75, 2.85, .10],
  ['Engine', 1, m => [C._engineX(m), .50, 0], 1.45, .9, .50], ['Turbo or filter', 1, m => [C._engineX(m) + .10, .50, .22], 1.0, 1.35, .30], ['Front suspension', 1, m => [C._carFit(m, 1), .45, .50], 1.25, .75, .34], ['Rear suspension', 1, m => [C._carFit(m, 2), .45, .50], 1.25, 2.3, .34],
  ['Gearbox and axle', 1, m => [C._carFit(m, 2) + .15, .32, 0], 1.35, 2.4, .55], ['Radiators', 1, m => [C._carFit(m, 12) - .28, .40, 0], 1.25, .30, .28], ['Exhaust system', 1, m => [C._carFit(m, 13) + .40, .30, .20], 1.35, 2.75, .30], ['Fuel, brakes and wiring', 1, m => [C._carFit(m, 1) - .38, .55, -.15], 1.15, -.5, .55],
  ['Pistons and crank', 2, m => [C._engineX(m), .42, 0], 1.05, 1.2, .25], ['Valves and cams', 2, m => [C._engineX(m), .62, .05], .75, 1.0, .42]];
function raise() { const k = shop.lift * shop.lift * (3 - 2 * shop.lift); if (!strip || tab !== 'Parts') return; shop.up.skin.position.y = 1.62 * k; shop.up.cabin.position.y = .98 * k; }
function inspect(p) { near = p; if (!p) return; const m = lookOf(-1)[OPT.Car]; if (strip !== p[1]) { strip = p[1]; dressShop(); } near = {name: p[0], at: new T.Vector3(...p[2](m)), d: p[3]}; near.at.y = p[2](m)[1] + .04; orbit.a = p[4]; orbit.h = p[5]; orbit.idle = 0; sit(false); }
function garage(on) {
  inShop = on; $('menu').hidden = on || fromHub; $('garage').hidden = !on; if (!on) { saveGarage(); if (fromHub) { fromHub = false; hub(true); } return; }
  $('done').textContent = fromHub ? 'Back to the hub' : 'Back to menu';
  $('load').hidden = false; if (!shop) buildShop(); else { level = shop.L; scene = shop.sc; sun = shop.sun; scene.add(shop.dome); renderer.toneMappingExposure = shop.L.exp; WET.value = 0; GREY.value = 1; }
  $('load').hidden = true; shop.dome.position.set(0, 0, 0); mats[11].color.set(M[11][0]); mats[15].color.set(M[15][0]); testView = null; frameNo = 0; slow = 0;
  dressShop(); makeComposer({...shop.L, night: true}, shop.dome); size(); drawPanel(); last = performance.now(); requestAnimationFrame(shopFrame);
}
function shopFrame(now) {
  if (!inShop) return; requestAnimationFrame(shopFrame); const dt = T.MathUtils.clamp((now - last) / 1000 || .016, 0, .05); last = now;
  const still = matchMedia('(prefers-reduced-motion:reduce)').matches; orbit.idle += dt; if (!orbit.drag && orbit.idle > 4 && !still) orbit.a += dt * .10;
  const tall = innerWidth < innerHeight, ease = still ? 1 : 1 - Math.exp(-dt * 5), up = tab === 'Parts' && strip && !near;
  if (tab === 'Parts' && strip && shop.lift < 1) { shop.lift = still ? 1 : Math.min(1, shop.lift + dt / 1.4); raise(); }
  aim.at.lerp(near ? near.at : new T.Vector3(0, up ? 1.05 : .62, 0), ease); aim.d += ((near ? near.d : orbit.d * (up ? 1.12 : 1)) - aim.d) * ease; const d = aim.d * (tall ? 1.55 : 1), c = Math.cos(orbit.h), at = aim.at;
  camera.position.set(at.x + Math.cos(orbit.a) * c * d, at.y + Math.sin(orbit.h) * d, at.z + Math.sin(orbit.a) * c * d); camera.position.x = T.MathUtils.clamp(camera.position.x, -9.4, 9.4); camera.position.z = T.MathUtils.clamp(camera.position.z, -5.6, 5.6); camera.position.y = Math.max(.25, camera.position.y);
  camera.near = seat.on || near ? .05 : .15; camera.fov = 42; camera.lookAt(at);
  if (seat.on) { // in the driver's seat: drag to look around
    if (orbit.idle > 4 && !orbit.drag && !still) seat.a += (.30 + .5 * Math.sin(now * .0004) - seat.a) * Math.min(1, dt * .8);
    const m = lookOf(-1)[OPT.Car], e = [7, 8, 9].map(k => C._carFit(m, k)), k = Math.cos(seat.h); camera.position.set(e[0], e[1] + shop.car.position.y, e[2]);
    camera.fov = tall ? 88 : 72; camera.lookAt(e[0] + Math.cos(seat.a) * k, camera.position.y + Math.sin(seat.h), e[2] + Math.sin(seat.a) * k);
  }
  if (testView) { camera.position.set(...testView[0]); camera.lookAt(...testView[1]); camera.fov = testView[2]; }
  // Keep the car clear of the panel: beside it on wide screens, above it on tall ones.
  const w = innerWidth, h = innerHeight; if (testView) camera.clearViewOffset(); else tall ? camera.setViewOffset(w, h, 0, h * .20, w, h) : camera.setViewOffset(w, h, Math.min(400, w * .4) / 2, 0, w, h); camera.updateProjectionMatrix();
  slow = dt > .04 ? slow + 1 : Math.max(0, slow - 1); if (slow > 60 && ao?.enabled) { ao.enabled = false; slow = 0; }
  frameNo++; composer ? composer.render() : renderer.render(scene, camera);
}
$('view').onpointerdown = e => { if (inShop) { $('view').setPointerCapture(e.pointerId); orbit.drag = [e.clientX, e.clientY]; } };
$('view').onpointermove = e => { if (!inShop || !orbit.drag) return; const dx = e.clientX - orbit.drag[0], dy = e.clientY - orbit.drag[1]; if (seat.on) { seat.a = T.MathUtils.clamp(seat.a - dx * .004, -1.9, 2.4); seat.h = T.MathUtils.clamp(seat.h + dy * .004, -1.0, .5); } else { orbit.a += dx * .008; orbit.h = T.MathUtils.clamp(orbit.h + dy * .005, -.02, .62); } orbit.drag = [e.clientX, e.clientY]; orbit.idle = 0; };
$('view').onpointerup = $('view').onpointercancel = () => { orbit.drag = null; };
$('view').addEventListener('wheel', e => { if (inShop && near) { e.preventDefault(); near.d = T.MathUtils.clamp(near.d * Math.exp(e.deltaY * .001), .45, 3); orbit.idle = 0; } else if (inShop) { e.preventDefault(); orbit.d = T.MathUtils.clamp(orbit.d * Math.exp(e.deltaY * .001), 3.6, 8.5); orbit.idle = 0; } }, {passive: false});
const TABS = {Car: ['Car'], Paint: ['Paint', 'Finish', 'Bonnet'], Stripes: ['Stripes', 'Stripe colour'], Wheels: ['Wheels', 'Wheel colour', 'Brake calipers'], Body: ['Rear wing', 'Body kit', 'Window tint', 'Underglow'], Parts: null, Tuning: null};
const str = p => C.UTF8ToString(p);
function el(tag, cls, text) { const e = document.createElement(tag); if (cls) e.className = cls; if (text != null) e.textContent = text; if (tag === 'button') e.type = 'button'; return e; }
function showTab(t) { const was = tab; tab = t; near = null; if (was !== t && (was === 'Parts' || t === 'Parts')) { strip = 0; dressShop(); } }
function drawPanel(focus) {
  $('cash').textContent = '$' + C._getCash().toLocaleString();
  $('tabs').replaceChildren(...Object.keys(TABS).map(t => { const b = el('button', '', t); b.setAttribute('aria-pressed', t === tab); b.onclick = () => { showTab(t); drawPanel('tab' + t); }; b.dataset.f = 'tab' + t; return b; }));
  const box = $('opts'), kids = [];
  if (tab === 'Tuning') {
    kids.push(el('p', 'hint', 'Upgrades fit every car you own. Earn cash in events.'));
    for (let p = 0; p < C._partCount(); p++) {
      const l = C._partLevel(p), row = el('div', 'tune'), name = el('div'); name.append(el('b', '', str(C._partName(p)))); const pips = el('span', 'pips'); pips.setAttribute('role', 'img'); pips.setAttribute('aria-label', `Level ${l} of 3`); for (let k = 0; k < 3; k++) pips.append(el('i', k < l ? 'on' : '')); name.append(pips);
      const cost = C._partPrice(p), b = el('button', 'buy', l >= 3 ? 'Fully upgraded' : `Buy $${cost.toLocaleString()}`); b.disabled = l >= 3 || cost > C._getCash(); b.dataset.f = 'buy' + p; b.onclick = () => { if (C._buyPart(p)) { saveGarage(); drawPanel('buy' + p); } }; row.append(name, b); kids.push(row);
    }
  } else if (tab === 'Parts') {
    const chips = (list, now, go) => { const c = el('div', 'chips'); list.forEach(([label, v], i) => { const b = el('button', '', label); b.setAttribute('aria-pressed', now(v)); b.dataset.f = 'part' + label; b.onclick = () => { go(v); drawPanel(b.dataset.f); }; c.append(b); }); return c; };
    kids.push(el('p', 'hint', `${str(C._choiceName(OPT.Car, lookOf(-1)[OPT.Car]))}: ${str(C._engineName(lookOf(-1)[OPT.Car]))}.`), chips([['Whole car', 0], ['Taken apart', 1], ['Inside the engine', 2]], v => !near && v === strip, v => { near = null; if (v !== strip) { strip = v; dressShop(); } if (v === 2) inspect(PIECES[14]); }));
    for (const [title, k] of [['Outside', 0], ['Under the body', 1], ['Inside the engine', 2]]) kids.push(el('h3', '', title), chips(PIECES.filter(p => p[1] === k).map(p => [p[0], p]), v => near?.name === v[0], inspect));
    kids.push(el('p', 'hint', 'Drag to turn it. Scroll or pinch to move closer.'));
  } else for (const name of TABS[tab]) {
    const o = OPT[name], now = C._getLook(-1, o), n = C._choices(o); if (TABS[tab].length > 1) kids.push(el('h3', '', name));
    const list = el('div', tab === 'Car' ? 'carlist' : C._swatch(o, 0) >= 0 ? 'swatches' : 'chips');
    for (let c = 0; c < n; c++) {
      const label = str(C._choiceName(o, c)), sw = C._swatch(o, c), b = el('button'); b.setAttribute('aria-pressed', c === now); b.dataset.f = o + '-' + c;
      if (tab === 'Car') { b.append(el('b', '', label), el('span', '', `${str(C._carBlurb(c))} ${C._carFit(c, 0).toFixed(2)} m wheelbase.`)); const st = el('span', 'stats'); for (const [t, v] of [['Power', (C._carStat(c, 1) - .8) / .4], ['Grip', (C._carStat(c, 2) - .955) / .07], ['Lightness', (1640 - C._carStat(c, 0)) / 440]]) { const m = el('span', '', t), bar = el('i'); bar.style.setProperty('--v', Math.round(T.MathUtils.clamp(v, .08, 1) * 100) + '%'); m.append(bar); st.append(m); } b.append(st); }
      else if (sw >= 0) { b.style.setProperty('--c', hex(sw)); b.setAttribute('aria-label', label); b.title = label; if (name === 'Underglow' && !c) { b.className = 'off'; b.textContent = 'Off'; } } else b.textContent = label;
      b.onclick = () => { C._setLook(o, c); saveGarage(); hubCar = null; dressShop(); drawPanel(b.dataset.f); }; list.append(b);
    }
    if (C._swatch(o, 0) >= 0) kids.push(el('p', 'hint', str(C._choiceName(o, now)))); kids.push(list);
  }
  const top = box.scrollTop; box.replaceChildren(...kids); box.scrollTop = focus?.startsWith('tab') ? 0 : top; if (focus) document.querySelector(`#garage [data-f="${focus}"]`)?.focus({preventScroll: true});
}
function sit(on) { seat.on = on; seat.a = .22; seat.h = -.30; orbit.idle = 0; $('inside').textContent = on ? 'Look outside' : 'Look inside'; $('inside').setAttribute('aria-pressed', on); }
$('inside').onclick = () => sit(!seat.on);
$('toGarage').onclick = () => { sit(false); garage(true); }; $('done').onclick = () => garage(false); $('drive').onclick = () => { fromHub = false; garage(false); play(); };
addEventListener('keydown', e => { if (inShop && e.code === 'Escape') garage(false); });

// ---- Tidewater Row: walk about, dress, play. Rules, walking and camera live in the C++ core. ----
let inHub = false, fromHub = false, place = null, me = null, hubCar = null, hs = [], hubTab = 0, hubDrag = {}, stick = [0, 0], drawn = '', hubPad = [];
const SPOT = {clothes: 0, studio: 1, cafe: 2, arcade: 3, court: 4, garage: 5, race: 6}, tints = {};
// Skin, hair and cloth. The mesh carries folds, sewing and crease shading; this adds what is finer than its triangles.
const HEIGHT = [ // metres of relief, from the surface point p and the size of a pixel on it, px
  'float h=(crest(fbm(p*vec3(26.,19.,26.))))*.0017+(sin(p.y*2900.)*sin(atan(p.z,p.x)*260.))*.00012*fine(.0022);', // knit
  'float h=(crest(fbm(p*vec3(30.,22.,30.))))*.0030+sin((p.y+p.x*.6+p.z*.6)*3400.)*.00012*fine(.0018)+n3(p*vec3(900.,120.,900.))*.0002*fine(.0016);', // woven
  'float h=pow(crest(fbm(p*vec3(34.,27.,34.))),2.)*.0026+(crest(n3(p*420.)))*.00030*fine(.0024);', // leather
  'float h=pow(crest(fbm(p*vec3(38.,24.,38.))),2.)*.0040+pow(crest(n3(p*95.)),3.)*.0007;', // shell
  'float h=(crest(fbm(p*vec3(20.,16.,20.))))*.0032+n3(p*620.)*.0005*fine(.0016);', // fleece
  'float h=fbm(p*190.)*.00042+n3(p*1300.)*.00016*fine(.0008);', // skin
  'float h=n3(vec3(p.x*900.,p.y*70.,p.z*900.))*.0011*fine(.0011)+n3(vec3(p.x*260.,p.y*22.,p.z*260.))*.0022;']; // hair
function person(kind, hexed, fabric) {
  const skin = kind === 56 || kind === 57, hair = kind === 58, eye = kind >= 66, sort = skin ? 5 : hair ? 6 : fabric, key = [kind, hexed, sort]; if (tints[key]) return tints[key];
  if (eye) return tints[key] = new T.MeshPhysicalMaterial({color: hexed, roughness: .12, clearcoat: 1, clearcoatRoughness: .03, envMapIntensity: 1.1});
  const rough = [.92, .88, .46, .50, .95, .47, .46][sort], o = new T.MeshPhysicalMaterial({color: hexed === 'face' ? '#fff' : hexed, roughness: kind === 57 ? .36 : rough, sheen: [.5, .3, 0, .1, .9, .10, 0][sort], sheenRoughness: sort === 4 ? .7 : .45, envMapIntensity: .9});
  if (sort === 2 || sort === 3) { o.clearcoat = sort === 2 ? .25 : .12; o.clearcoatRoughness = .38; }
  o.sheenColor.set(skin ? '#ff9a7a' : hexed).lerp(new T.Color('#fff'), skin ? 0 : .30);
  o.onBeforeCompile = s => {
    s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vO;varying float vS;attribute float shade;').replace('#include <begin_vertex>', '#include <begin_vertex>\nvO=position;vS=shade;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', `#include <common>
varying vec3 vO;varying float vS;${NOISE}
float px;float fine(float wave){return 1.-smoothstep(wave*.18,wave*.5,px);}
float crest(float n){return max(0.,1.-abs(2.*n-1.));}
float relief(vec3 o){vec3 p=o+.006*sin(o.yzx*70.+o.zxy*31.);${sort < 5 ? 'p=mat3(.80,.36,-.48,-.60,.48,-.64,0.,.80,.60)*p;' : ''}${HEIGHT[sort]}return h;}`).replace('#include <color_fragment>', `#include <color_fragment>
px=length(fwidth(vO));float dip=clamp(vS,0.,1.),worn=clamp(-vS,0.,1.);
${skin ? 'diffuseColor.rgb*=mix(vec3(1.),vec3(1.07,.93,.90),fbm(vO*30.));diffuseColor.rgb*=mix(vec3(1.),vec3(.52,.33,.28),dip);diffuseColor.rgb*=1.-.10*smoothstep(.62,.8,n3(vO*520.))*fine(.002);'
  : hair ? 'float strand=n3(vec3(vO.x*700.,vO.y*50.,vO.z*700.));diffuseColor.rgb*=.55+.85*strand;diffuseColor.rgb*=1.-.75*dip;diffuseColor.rgb+=diffuseColor.rgb*worn*.5;'
  : `float mott=fbm(vO*vec3(24.,14.,24.));diffuseColor.rgb*=.84+.30*mott;diffuseColor.rgb*=1.-.68*dip;diffuseColor.rgb=mix(diffuseColor.rgb,diffuseColor.rgb*1.35+vec3(.05,.055,.06),worn*${sort === 1 || sort === 2 ? '.75' : '.30'});${sort === 1 ? 'diffuseColor.rgb*=.90+.20*n3(vO*vec3(700.,60.,700.));' : sort === 0 || sort === 4 ? 'diffuseColor.rgb*=.94+.12*n3(vO*vec3(380.,260.,380.));' : ''}`}`)
      .replace('#include <normal_fragment_maps>', `#include <normal_fragment_maps>
{float h=relief(vO),hx=relief(vO+dFdx(vO))-h,hy=relief(vO+dFdy(vO))-h;vec3 sx=dFdx(-vViewPosition),sy=dFdy(-vViewPosition),r1=cross(sy,normal),r2=cross(normal,sx);float det=dot(sx,r1)*faceDirection;vec3 gr=sign(det)*(hx*r1+hy*r2);vec3 bent=abs(det)*normal-gr*${skin ? '.7' : '1.'};float size=length(bent);if(size>1e-12)normal=bent/size;}`)
      .replace('#include <roughnessmap_fragment>', '#include <roughnessmap_fragment>\n' + (skin ? 'roughnessFactor*=.80+.42*n3(vO*85.);' : 'roughnessFactor=clamp(roughnessFactor*(.88+.24*n3(vO*60.)),.05,1.);'))
      .replace('#include <aomap_fragment>', '#include <aomap_fragment>\nreflectedLight.indirectDiffuse*=1.-.65*dip;reflectedLight.indirectSpecular*=1.-.85*dip;reflectedLight.directSpecular*=1.-.6*dip;');
  }; o.customProgramCacheKey = () => 'person' + sort;
  return tints[key] = o;
}
function clothe(who, list, into) { for (const [g, m] of list) { const c = C._wearColour(who, m), k = new T.Mesh(g, c >= 0 ? person(m, hex(c), C._wearFabric(who, m)) : m === 66 ? person(66, '#cfc8be', 0) : hubMat(m)); k.castShadow = k.receiveShadow = true; into.add(k); } return into; }
const hubMats = {};
function hubMat(m) {
  if (hubMats[m]) return hubMats[m]; const e = {4: 1, 32: 4.5, 33: 3.6, 34: 3.6, 35: 1.6, 55: 1}[m]; if (m === 12) return hubMats[m] = new T.MeshStandardMaterial({color: '#a31a16', roughness: .5});
  if (m === 28) { const w = {value: 0}, o = new T.MeshStandardMaterial({color: '#17384a', roughness: .16, metalness: .05}); o.userData.t = w; o.onBeforeCompile = s => { s.uniforms.uT = w; s.vertexShader = s.vertexShader.replace('#include <common>', '#include <common>\nvarying vec3 vW;').replace('#include <project_vertex>', '#include <project_vertex>\nvW=(modelMatrix*vec4(transformed,1.)).xyz;');
    s.fragmentShader = s.fragmentShader.replace('#include <common>', '#include <common>\nvarying vec3 vW;uniform float uT;').replace('#include <normal_fragment_maps>', `#include <normal_fragment_maps>
{vec2 s=vec2(0.);for(int i=0;i<7;i++){float a=float(i)*2.4,k=.45*pow(1.65,float(i));vec2 d=vec2(cos(a),sin(a));s+=d*cos(dot(vW.xz,d)*k+uT*sqrt(k*9.8))*.05/(1.+float(i)*.35);}
s*=smoothstep(500.,20.,distance(vW,cameraPosition));normal=normalize((viewMatrix*vec4(-s.x,1.,-s.y,0.)).xyz);}`); }; return hubMats[m] = o; }
  if (m === 41) return hubMats[m] = new T.MeshStandardMaterial({color: '#17181b', roughness: .62}); if (m === 40) return hubMats[m] = grime(new T.MeshStandardMaterial({color: '#8a6446', roughness: .6}));
  if (m === 6) return hubMats[m] = new T.MeshStandardMaterial({color: '#d6dade', roughness: .10, metalness: 1}); if (m === 20) return hubMats[m] = new T.MeshStandardMaterial({color: '#dcdad4', roughness: .62}); if (m === 45) return hubMats[m] = surface(new T.MeshStandardMaterial({color: '#94857d', roughness: .92}), 'Brick', 2.2, .5, .0817);
  if (m === 50) return hubMats[m] = surface(new T.MeshStandardMaterial({color: '#7e3f2c', roughness: .8}), 'Asphalt', 1.6, .4, .02);
  if (m === 3) return hubMats[m] = new T.MeshPhysicalMaterial({color: '#dfeaf0', roughness: .04, transparent: true, opacity: .14, depthWrite: false});
  if (e) { const o = mats[m].clone(); o.emissiveIntensity = e; return hubMats[m] = o; } return mats[m];
}
function buildHub() {
  const L = {...MAPS[1], sun: [-.62, .20, .76], sunC: '#ffc899', hemi: ['#c4c6e0', '#7a6a60', .35], env: .42, fog: ['#d9b09a', 60, 1500], exp: .84}, sc = new T.Scene(); level = L; scene = sc; WET.value = 0; GREY.value = 1;
  // This sky has its own sun direction, so it needs its own dome.
  const dome = L.dome = photoSky(L); sc.fog = new T.Fog(...L.fog); sc.add(dome); lightFromSky(L); sc.userData.dome = dome;
  sun = new T.DirectionalLight(L.sunC, 3.3); sun.castShadow = true; sun.shadow.mapSize.set(coarse ? 1024 : 4096, coarse ? 1024 : 4096); sun.shadow.normalBias = .03; sun.shadow.bias = -.0002; Object.assign(sun.shadow.camera, {left: -30, right: 30, top: 16, bottom: -16, near: 5, far: 130});
  sun.position.set(...L.sun).normalize().multiplyScalar(60); sc.add(sun, sun.target); sc.add(new T.HemisphereLight(...L.hemi));
  { const p = C._hubLights() >> 2, n = C.HEAPF32[p], a = C.HEAPF32.slice(p + 1, p + 1 + n * 5); for (let i = 0; i < (coarse ? 5 : n); i++) { const [x, y, z, c, w] = a.subarray(i * 5, i * 5 + 5), l = new T.PointLight(c, 30 * w, 11, 1.8); l.position.set(x, y, z); l.userData.full = l.intensity; (sc.userData.lamps ??= []).push(l); sc.add(l); } }
  for (const [g, m] of part(10)) { const k = new T.Mesh(g, hubMat(m)); k.receiveShadow = true; k.castShadow = ![3, 4, 28, 32, 33, 34, 35, 47].includes(m); sc.add(k); }
  for (let i = 0; i < C._peopleCount(); i++) { const o = clothe(i, part(8, i), new T.Group()); o.position.set(C._person(i, 0), 0, C._person(i, 1)); o.rotation.y = -C._person(i, 2); o.userData.turn = o.rotation.y; sc.add(o); (sc.userData.folk ??= []).push(o); }
  const strollers = Array.from({length: C._walkerCount()}, (_, i) => Array.from({length: 13}, (_, p) => { const o = clothe(100 + i, part(9, i, p), new T.Group()); sc.add(o); return o; }));
  const ball = new T.Group(); for (const [g, m] of part(11)) { const k = new T.Mesh(g, m === 50 ? new T.MeshStandardMaterial({color: '#c4581f', roughness: .7}) : mats[m]); k.castShadow = true; ball.add(k); } sc.add(ball);
  // Fitting-room lights: a warm key from one side, a cool edge from behind.
  const key = new T.SpotLight('#ffe9d2', 0, 9, .42, .7, 1.6), edge = new T.SpotLight('#a9c8ff', 0, 9, .5, .8, 1.6); key.castShadow = true; key.shadow.mapSize.set(coarse ? 1024 : 2048, coarse ? 1024 : 2048); key.shadow.bias = -.0004; key.shadow.normalBias = .006; key.shadow.camera.near = .5; key.shadow.radius = 3; sc.add(key, key.target, edge, edge.target);
  place = {key, edge, sc, L, dome, sun, strollers, ball, me: null, car: null};
}
function dressMe() { // only parts whose shape changed are built again
  me ??= Array.from({length: 13}, () => { const o = new T.Group(); place.sc.add(o); return o; });
  me.forEach((o, p) => {
    const key = C._shapeKey(p) + (p === 2 ? ':' + faceVersion : '');
    if (o.userData.key !== key) { o.userData.key = key; for (const k of o.children) k.geometry.dispose(); o.clear(); clothe(-1, o.userData.list = readMesh(['part', 7, p, 0]), o); if (p === 2) wearFace(o); return; }
    o.userData.list.forEach(([, m], i) => { const c = C._wearColour(-1, m); if (c >= 0) o.children[i].material = person(m, hex(c), C._wearFabric(-1, m)); }); if (p === 2) wearFace(o);
  });
}
let faceSkin = null;
function wearFace(o) { // the photo, on the skin and lips of the head only
  const map = face.map(); if (!map) return;
  if (faceSkin?.map !== map) { faceSkin?.dispose(); faceSkin = person(56, 'face', 5); delete tints[[56, 'face', 5]]; faceSkin.map = map; }
  o.userData.list.forEach(([, m], i) => { if (m === 56 || m === 57) o.children[i].material = faceSkin; });
}
function hub(on) {
  inHub = on; $('menu').hidden = on || fromHub; $('hub').hidden = !on; keys.clear(); stick = [0, 0]; if (!on) { C._undress(); saveGarage(); return; }
  if (!place) buildHub(); level = place.L; scene = place.sc; sun = place.sun; renderer.toneMappingExposure = place.L.exp; WET.value = 0; GREY.value = 1; mats[11].color.set(M[11][0]); mats[15].color.set('#a5a5a2'); testView = null; frameNo = 0; slow = 0; camera.clearViewOffset(); camera.near = .06;
  if (hubCar !== lookOf(-1).join()) { if (place.car) { place.sc.remove(place.car); place.car.traverse(o => { if (o.material && !mats.includes(o.material)) o.material.dispose(); }); } const o = new T.Group(); dress(o, lookOf(-1), null, false); o.position.set(-17.5, .475, 8); o.rotation.y = -.42; place.car = o; place.sc.add(o); hubCar = lookOf(-1).join(); }
  C._hubLeave(); C._undress(); dressMe(); makeComposer({...place.L, night: true}, place.dome); size(); drawn = ''; hubPanel(-1); last = performance.now(); requestAnimationFrame(hubFrame);
}
function leaveSpot() { C._hubLeave(); C._undress(); dressMe(); saveGarage(); hubPanel(-1); $('view').focus?.(); }
function useSpot(s) {
  if (s < 0) return;
  if (s === SPOT.garage) { fromHub = true; hub(false); sit(false); garage(true); return; }
  C._hubUse(s); hubTab = 0; hubPanel(s);
}
const STORE = [['Tops', 5], ['Bottoms', 7], ['Shoes', 9], ['Hats', 11], ['Glasses', 13]], STUDIO = [['Body', 0, 1], ['Hair', 2, 3], ['Beard', 4], ['Face scan']], FACE = 3;
let faceVersion = 0; const face = faceScanner({core: () => C, changed: () => { faceVersion++; if (me) dressMe(); }, redraw: () => { if (inHub && C._hubState && !$('shopPanel').hidden && hubTab === FACE) hubPanel(SPOT.studio); }});
function hubPanel(s, focus) {
  if (s !== SPOT.studio || hubTab !== FACE) face.leave();
  $('shopPanel').hidden = s < 0; $('hubTop').hidden = $('hubHelp').hidden = $('emotes').hidden = s >= 0; if (s < 0) return;
  $('shopName').textContent = str(C._spotName(s)); $('shopCash').textContent = '$' + C._getCash().toLocaleString(); const box = $('shopOpts'), kids = [], tabs = s === SPOT.clothes ? STORE : s === SPOT.studio ? STUDIO : [];
  $('shopTabs').replaceChildren(...tabs.map(([t], i) => { const b = el('button', '', t); b.dataset.f = 't' + i; b.setAttribute('aria-pressed', i === hubTab); b.onclick = () => { hubTab = i; C._undress(); dressMe(); hubPanel(s, 't' + i); }; return b; })); $('shopTabs').hidden = !tabs.length;
  const swatches = o => { const w = el('div', 'swatches'); for (let c = 0; c < C._wearChoices(o); c++) { const b = el('button'); b.style.setProperty('--c', hex(C._wearSwatch(o, c))); b.title = str(C._wearChoice(o, c)); b.setAttribute('aria-label', b.title); b.setAttribute('aria-pressed', c === C._getTrial(o)); b.dataset.f = o + '-' + c; b.onclick = () => { C._tryOn(o, c); saveGarage(); dressMe(); hubPanel(s, b.dataset.f); }; w.append(b); } return w; };
  if (s === SPOT.clothes) {
    const o = STORE[hubTab][1], now = C._getTrial(o), list = el('div', 'carlist');
    if (o !== 13) { kids.push(el('p', 'hint', 'Colour: ' + str(C._wearChoice(o + 1, C._getTrial(o + 1))) + '. Changing it is free.'), swatches(o + 1)); }
    for (let c = 0; c < C._wearChoices(o); c++) { const own = C._wearOwned(o, c), price = C._wearPrice(o, c), row = el('div', 'item' + (c === now ? ' on' : '')), b = el('button', 'try'); b.append(el('b', '', str(C._wearChoice(o, c))), el('span', '', own ? (C._getWorn(o) === c ? 'Wearing' : 'Yours') : c === now ? 'Trying on' : 'Tap to try on')); b.setAttribute('aria-pressed', c === now); b.dataset.f = 'i' + c; b.onclick = () => { C._tryOn(o, c); saveGarage(); dressMe(); hubPanel(s, b.dataset.f); }; row.append(b);
      if (!own) { const buy = el('button', 'buy', '$' + price.toLocaleString()); buy.setAttribute('aria-label', `Buy ${str(C._wearChoice(o, c))} for $${price}`); buy.disabled = price > C._getCash(); buy.onclick = () => { if (C._buyWear(o, c)) { saveGarage(); dressMe(); hubPanel(s, b.dataset.f); } }; row.append(buy); } list.append(row); }
    kids.push(list);
  } else if (s === SPOT.studio && hubTab === FACE) kids.push(...face.panel());
  else if (s === SPOT.studio) {
    if (!hubTab && face.on()) kids.push(el('p', 'hint', 'Your skin colour comes from your face scan.'));
    for (const o of STUDIO[hubTab].slice(1)) { kids.push(el('h3', '', str(C._wearName(o)))); if (C._wearSwatch(o, 0) >= 0) { kids.push(swatches(o)); continue; } const w = el('div', 'chips'); for (let c = 0; c < C._wearChoices(o); c++) { const b = el('button', '', str(C._wearChoice(o, c))); b.setAttribute('aria-pressed', c === C._getTrial(o)); b.dataset.f = o + '-' + c; b.onclick = () => { C._tryOn(o, c); saveGarage(); dressMe(); hubPanel(s, b.dataset.f); }; w.append(b); } kids.push(w); }
    if (hubTab && C._getTrial(11) > 1) kids.push(el('p', 'hint', 'Your hat covers some of your hair. Take it off at Threadline.'));
  } else if (s === SPOT.cafe) {
    kids.push(el('p', 'hint', C._getBoost() ? `Your next event pays ${C._getBoost()}% more.` : 'A drink raises what your next event pays.'));
    for (let i = 0; i < C._drinkCount(); i++) { const row = el('div', 'tune'), t = el('div'), b = el('button', 'buy', '$' + C._drinkInfo(i, 0)); t.append(el('b', '', str(C._drinkText(i, 0))), el('span', 'hint', str(C._drinkText(i, 1)))); b.disabled = C._drinkInfo(i, 0) > C._getCash() || C._getBoost() >= C._drinkInfo(i, 1); b.onclick = () => { if (C._orderDrink(i)) { saveGarage(); hubPanel(s); } }; row.append(t, b); kids.push(row); }
  } else if (s === SPOT.arcade) {
    const row = el('div', 'tree'); for (let i = 0; i < 4; i++) row.append(el('i')); kids.push(el('p', 'hint', 'Three ambers, then green. Hit the button on green, not before. Under 0.20 s wins $250.'), row, el('p', 'result'), Object.assign(el('button', 'big', 'Play for $25'), {id: 'playBtn', onclick: act}));
  } else if (s === SPOT.court) {
    const m = el('div', 'meter'); m.append(el('i', 'band'), el('i', 'needle')); kids.push(el('p', 'hint', 'Five throws. Let go while the needle is in the band. $20 a basket, $100 extra for all five.'), m, el('p', 'result'), Object.assign(el('button', 'big', 'Play for $25'), {id: 'playBtn', onclick: act}));
  } else if (s === SPOT.race) {
    kids.push(el('p', 'hint', 'Pick a map and an event. Laps and rivals follow the main menu.'), el('h3', '', 'Map')); const chips = (list, key) => { const w = el('div', 'chips'); list.forEach(([n], i) => { const b = el('button', '', n); b.dataset.f = key + i; b.setAttribute('aria-pressed', pick[key] === i); b.onclick = () => { pick[key] = i; [...$(key === 'map' ? 'maps' : 'modes').children].forEach((q, j) => q.setAttribute('aria-pressed', j === i)); hubPanel(s, b.dataset.f); }; w.append(b); }); return w; };
    kids.push(chips(MAPS.map(m => [m.name]), 'map'), el('h3', '', 'Event'), chips(MODES, 'mode'), Object.assign(el('button', 'big', 'Drive'), {onclick: () => { hub(false); play(); }}));
  }
  const top = box.scrollTop; box.replaceChildren(...kids); box.scrollTop = focus?.startsWith('t') ? 0 : top; if (focus) document.querySelector(`#shopPanel [data-f="${focus}"]`)?.focus({preventScroll: true}); drawn = '';
}
function act() { C._hubAct(); $('shopCash').textContent = '$' + C._getCash().toLocaleString(); }
function drawGames() { // lamps and needle in the open panel
  const s = hs[1]; if (s === SPOT.arcade) {
    const [st, amb, time, prize, foul] = hs.slice(16, 21); [...document.querySelectorAll('.tree i')].forEach((l, i) => l.className = i < 3 ? (st === 1 && i < amb ? 'amber' : '') : st === 2 ? 'green' : foul ? 'red' : '');
    const key = [st, foul, prize].join(); if (key !== drawn) { drawn = key; $('playBtn').textContent = st === 1 || st === 2 ? 'Hit it' : 'Play for $25'; document.querySelector('#shopPanel .result').textContent = st !== 3 ? '' : foul ? 'Too soon. Wait for green.' : `${time.toFixed(3)} s. ` + (prize ? `You won $${prize}.` : 'No prize this time.'); $('shopCash').textContent = '$' + C._getCash().toLocaleString(); if (st === 3) saveGarage(); }
  } else if (s === SPOT.court) {
    const [st, shot, made, prize, needle, band, ok, ideal] = hs.slice(21, 29), b = document.querySelector('.band'), n = document.querySelector('.needle'); b.style.left = (ideal - band) * 100 + '%'; b.style.width = band * 200 + '%'; n.style.left = (st === 1 || st === 2 ? needle : 0) * 100 + '%';
    const key = [st, shot, made].join(); if (key !== drawn) { drawn = key; $('playBtn').textContent = st === 1 ? 'Throw' : st === 2 ? '…' : 'Play for $25'; document.querySelector('#shopPanel .result').textContent = st === 0 ? '' : st === 3 ? `${made} of 5. ` + (prize ? `You won $${prize}.` : 'No prize this time.') : `Throw ${Math.min(5, shot + 1)} of 5, ${made} in.`; $('shopCash').textContent = '$' + C._getCash().toLocaleString(); if (st === 3) saveGarage(); }
  }
}
function hubFrame(now) {
  if (!inHub) return; requestAnimationFrame(hubFrame); const dt = T.MathUtils.clamp((now - last) / 1000 || .016, 0, .05); last = now;
  const k = (...a) => a.some(x => keys.has(x)) ? 1 : 0; let f = k('KeyW', 'ArrowUp') - k('KeyS', 'ArrowDown') - stick[1], r = k('KeyD', 'ArrowRight') - k('KeyA', 'ArrowLeft') + stick[0], run = k('ShiftLeft', 'ShiftRight') || Math.hypot(...stick) > .95;
  let p; try { p = [...navigator.getGamepads()].find(Boolean); } catch { /* blocked in this frame */ }
  if (p) { const x = i => Math.abs(p.axes[i] || 0) > .15 ? p.axes[i] : 0, b = i => p.buttons[i]?.value || 0, hit = i => b(i) > .5 && !(hubPad[i] > .5); f -= x(1); r += x(0); run ||= b(10) > .5 || b(7) > .5; C._hubLook(x(2) * dt * 2.4, -x(3) * dt * 1.6); if (hit(0)) hs[1] === SPOT.arcade || hs[1] === SPOT.court ? act() : hs[1] < 0 && useSpot(hs[0]); if (hit(1) && hs[1] >= 0) leaveSpot(); hubPad = p.buttons.map(q => q.value); if (!inHub) return; }
  C._hubTick(dt, T.MathUtils.clamp(f, -1, 1), T.MathUtils.clamp(r, -1, 1), run ? 1 : 0); hubDraw(dt, now);
}
function setPose(list, who) { const p = C._hubPose(who) >> 2, a = C.HEAPF32; list.forEach((o, i) => { const q = p + i * 7; o.position.set(a[q], a[q + 1], a[q + 2]); o.quaternion.set(a[q + 3], a[q + 4], a[q + 5], a[q + 6]); }); }
function hubDraw(dt, now) {
  const p = C._hubState(dt) >> 2; hs = Array.from(C.HEAPF32.subarray(p, p + 29));
  setPose(me, -1); place.strollers.forEach((s, i) => setPose(s, i)); place.ball.position.set(...hs.slice(13, 16));
  scene.userData.folk.forEach((o, i) => { o.rotation.y = o.userData.turn + .035 * Math.sin(now * .0009 + i * 2); o.rotation.z = .006 * Math.sin(now * .0012 + i); });
  { const fit = hs[1] === 0 || hs[1] === 1, dx = hs[6] - hs[2], dz = hs[8] - hs[4], d = Math.hypot(dx, dz) || 1, ux = dx / d, uz = dz / d, {key, edge} = place; key.intensity = fit ? 15 : 0; edge.intensity = fit ? 15 : 0;
    for (const l of scene.userData.lamps) l.intensity = l.userData.full * (fit ? .30 : 1); scene.environmentIntensity = fit ? .20 : place.L.env; // darker room, so folds and faces show
    if (fit) { key.position.set(hs[2] + ux * 1.5 + uz * 1.9, 2.75, hs[4] + uz * 1.5 - ux * 1.9); edge.position.set(hs[2] - ux * 1.5 - uz * 1.5, 2.7, hs[4] - uz * 1.5 + ux * 1.5); for (const l of [key, edge]) l.target.position.set(hs[2], 1.15, hs[4]); } }
  if (hubMats[28]) hubMats[28].userData.t.value = now / 1000;
  camera.position.set(...hs.slice(6, 9)); camera.lookAt(...hs.slice(9, 12)); camera.fov = hs[12]; const w = innerWidth, h = innerHeight, tall = w < h; if (tall) camera.fov *= hs[1] >= 0 ? 1.55 : 1.25;
  if (testView) { camera.position.set(...testView[0]); camera.lookAt(...testView[1]); camera.fov = testView[2]; camera.clearViewOffset(); } else if (hs[1] >= 0) tall ? camera.setViewOffset(w, h, 0, h * .22, w, h) : camera.setViewOffset(w, h, Math.min(400, w * .4) / 2, 0, w, h); else camera.clearViewOffset();
  camera.updateProjectionMatrix(); const close = hs[1] < 0 && Math.hypot(hs[6] - hs[2], hs[8] - hs[4]) < .75; for (const o of me) o.visible = !close || !!testView;
  $('prompt').hidden = hs[0] < 0 || hs[1] >= 0; if (hs[0] >= 0) { const t = `${str(C._spotName(hs[0]))}: ${str(C._spotAction(hs[0])).toLowerCase()}`; if ($('promptT').textContent !== t) $('promptT').textContent = t; } $('hubCash').textContent = '$' + C._getCash().toLocaleString();
  if (hs[1] === SPOT.arcade || hs[1] === SPOT.court) drawGames();
  place.dome.position.copy(camera.position); slow = dt > .04 ? slow + 1 : Math.max(0, slow - 1); if (slow > 60 && ao?.enabled) { ao.enabled = false; slow = 0; }
  frameNo++; composer ? composer.render() : renderer.render(scene, camera);
}
{ // left thumb walks, anything else looks around
  const v = $('view'); v.addEventListener('pointerdown', e => { if (!inHub) return; v.setPointerCapture(e.pointerId); hubDrag[e.pointerId] = {x: e.clientX, y: e.clientY, ox: e.clientX, oy: e.clientY, walk: e.pointerType === 'touch' && e.clientX < innerWidth * .45 && hs[1] < 0}; });
  v.addEventListener('pointermove', e => { const d = inHub && hubDrag[e.pointerId]; if (!d) return; if (d.walk) { stick = [T.MathUtils.clamp((e.clientX - d.ox) / 60, -1, 1), T.MathUtils.clamp((e.clientY - d.oy) / 60, -1, 1)]; return; } C._hubLook((e.clientX - d.x) * (hs[1] < 0 ? .005 : -.008), (e.clientY - d.y) * (hs[1] < 0 ? -.004 : .005)); d.x = e.clientX; d.y = e.clientY; });
  const up = e => { if (hubDrag[e.pointerId]?.walk) stick = [0, 0]; delete hubDrag[e.pointerId]; }; v.addEventListener('pointerup', up); v.addEventListener('pointercancel', up);
  v.addEventListener('wheel', e => { if (inHub) { e.preventDefault(); C._hubZoom(Math.exp(e.deltaY * .001)); } }, {passive: false});
}
$('prompt').onclick = () => useSpot(hs[0]); $('shopClose').onclick = leaveSpot; $('hubLeave').onclick = () => hub(false); $('toHub').onclick = () => hub(true);
for (const b of document.querySelectorAll('#emotes button')) b.onclick = () => C._hubEmote(+b.dataset.a);
addEventListener('keydown', e => { if (!inHub) return; const typing = e.target.closest?.('button,select,input');
  if (/^Arrow|^Space/.test(e.code) && !typing) e.preventDefault(); if (e.repeat) return;
  if (e.code === 'Escape') hs[1] >= 0 ? leaveSpot() : hub(false); else if (e.code === 'KeyE' && hs[1] < 0) { useSpot(hs[0]); e.stopImmediatePropagation(); } else if (e.code === 'Space' && (hs[1] === SPOT.arcade || hs[1] === SPOT.court)) { e.preventDefault(); act(); } else if (/^Digit[1-4]$/.test(e.code) && hs[1] < 0) C._hubEmote([2, 3, 7, 1][e.code[5] - 1]);
  keys.add(e.code); });

function begin() { C._start(pick.map, pick.mode, +$('laps').value, +$('diff').value, $('wet').checked ? 1 : 0, $('arcade').checked ? 1 : 0, $('manual').checked ? 1 : 0); }
function play() {
  startAudio(); camera.clearViewOffset(); camera.near = .15; paid = false; begin(); loadLevel(pick.map, $('wet').checked); camP.set(0, 1e4, 0); keys.clear();
  $('menu').hidden = true; $('hud').hidden = false; $('touch').className = 'on'; $('back').style.display = coarse ? 'block' : 'none'; playing = true; last = performance.now(); requestAnimationFrame(frame);
}
function stop() { playing = false; $('menu').hidden = false; $('hud').hidden = true; $('touch').className = ''; $('back').style.display = 'none'; }
$('back').onclick = stop; $('setup').onsubmit = e => { e.preventDefault(); play(); };

function outline(i) {
  C._start(i, 3, 1, .5, 0, 1, 0); drawTrack(); let d = ''; for (let k = 0; k < track.length; k += 12) { const [x, y] = tBox(track[k], track[k + 1]); d += (k ? 'L' : 'M') + x.toFixed(0) + ' ' + y.toFixed(0); }
  return `<svg viewBox="0 0 340 340" aria-hidden="true"><path stroke-width="10" d="${d}Z"/></svg>`;
}
function choose(id, list, key, art) {
  $(id).innerHTML = list.map(([a, b], i) => `<button type="button" class="pick" data-i="${i}">${art ? art(i) : ''}<b>${a}</b><span>${b}</span></button>`).join('');
  const mark = () => [...$(id).children].forEach((b, i) => b.setAttribute('aria-pressed', i === pick[key])); mark();
  $(id).onclick = e => { const b = e.target.closest('button'); if (b) { pick[key] = +b.dataset.i; mark(); } };
}
try {
  C = await ApexCore();
  for (let o = 0; o < C._optionCount(); o++) OPT[str(C._optionName(o))] = o; loadGarage();  face.start();
  choose('maps', MAPS.map(m => [m.name, m.note]), 'map', outline); choose('modes', MODES, 'mode');
  initGraphics(); $('load').hidden = true; $('setup').hidden = false;
  window.apexTest = {face, hub, useSpot, leaveSpot, hubTab: (s, i) => { hubTab = i; hubPanel(s); }, wear: a => { a.forEach(([o, c]) => { C._setOwnedMask(o, -1); C._tryOn(o, c); }); dressMe(); }, at: (x, y, yaw) => C._hubPlace(x, y, yaw), core: () => C, state: () => hs, hubStep: (s, f, r, q) => { for (let t = 0; t < s; t += 1 / 60) C._hubTick(1 / 60, f, r, q ? 1 : 0); }, camera: () => camera, garage, sit, look: (a, h) => { seat.a = a; seat.h = h; orbit.idle = -1e9; }, dress: a => { a.forEach(([o, c]) => C._setLook(OPT[o], c)); if (inShop) { dressShop(); drawPanel(); } }, tab: t => { showTab(t); drawPanel(); }, strip: (s, name) => { showTab('Parts'); strip = s; dressShop(); shop.lift = 1; raise(); if (name) inspect(PIECES.find(p => p[0] === name)); drawPanel(); }, play, pick, keys, step: (s, i) => { for (let t = 0; t < s; t += 1 / 30) C._tick(1 / 30, ...i); }, setCam: c => cam = c, view: v => testView = v, car: () => cars[0].o, info: () => renderer.info, sample: (s, y) => { const p = C._roadPoint(s, y) >> 2; return Array.from(C.HEAPF32.subarray(p, p + 3)); }};
} catch (e) { $('load').textContent = 'The preview could not start here: ' + e.message + '. A desktop browser with WebGL 2 is needed.'; }
