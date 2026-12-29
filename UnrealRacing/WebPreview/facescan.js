// Face scan for the hub's studio: camera or photo, 68 points, then the avatar's head. Everything happens in this browser.
import * as T from 'three';
const KEY = 'neon-redline-face', SIZE = 768, TRACKER = 'https://cdn.jsdelivr.net/npm/@vladmandic/face-api@1.7.15/dist/face-api.js';
const canvas = (w, h = w) => Object.assign(document.createElement('canvas'), {width: w, height: h});
const el = (tag, cls, text) => { const e = document.createElement(tag); if (cls) e.className = cls; if (text !== undefined) e.textContent = text; return e; };
const button = (text, act, cls = '') => { const b = el('button', cls, text); b.type = 'button'; b.dataset.f = text; b.onclick = act; return b; };
const twin = i => i <= 16 ? 16 - i : i <= 26 ? 43 - i : i <= 30 ? i : i <= 35 ? 66 - i : i <= 47 ? [45, 44, 43, 42, 47, 46, 39, 38, 37, 36, 41, 40][i - 36] : [54, 53, 52, 51, 50, 49, 48, 59, 58, 57, 56, 55, 64, 63, 62, 61, 60, 67, 66, 65][i - 48];
// Points of an average face in our square crop, for photos the tracker cannot read.
const GUESS = (() => { const p = [], put = (...a) => a.forEach(([x, y]) => p.push([.5 + x * .30, .42 + y * .30]));
  for (let i = 0; i <= 16; i++) { const a = Math.PI * i / 16; put([-Math.cos(a) * .98, .02 + Math.pow(Math.sin(a), 1.15) * 1.42]); }
  put([-.72, -.30], [-.58, -.42], [-.42, -.45], [-.28, -.42], [-.15, -.36], [.15, -.36], [.28, -.42], [.42, -.45], [.58, -.42], [.72, -.30]);
  put([0, 0], [0, .18], [0, .36], [0, .52], [-.18, .60], [-.09, .64], [0, .66], [.09, .64], [.18, .60]);
  put([-.58, 0], [-.48, -.06], [-.35, -.06], [-.25, .02], [-.35, .06], [-.48, .06], [.25, .02], [.35, -.06], [.48, -.06], [.58, 0], [.48, .06], [.35, .06]);
  put([-.34, .96], [-.20, .89], [-.08, .86], [0, .88], [.08, .86], [.20, .89], [.34, .96], [.20, 1.05], [.08, 1.09], [0, 1.10], [-.08, 1.09], [-.20, 1.05], [-.28, .96], [-.08, .95], [0, .96], [.08, .95], [.28, .96], [.08, .97], [0, .98], [-.08, .97]); return p; })();

let tracker = null;
const script = src => new Promise((ok, no) => { const s = el('script'); s.src = src; s.onload = ok; s.onerror = () => { s.remove(); no(Error('The face tracker could not be loaded.')); }; document.head.append(s); });
function loadTracker() {
  return tracker ??= (async () => {
    await Promise.all([script(TRACKER), script('facemodel.js')]); const F = globalThis.faceapi, tf = F.tf;
    try { await tf.setBackend('webgl'); await tf.ready(); } catch { await tf.setBackend('cpu'); await tf.ready(); }
    for (const [net, m] of [[F.nets.tinyFaceDetector, globalThis.FACE_MODELS.find], [F.nets.faceLandmark68Net, globalThis.FACE_MODELS.points]])
      net.loadFromWeightMap(tf.io.decodeWeights(Uint8Array.from(atob(m.data), c => c.charCodeAt(0)).buffer, m.specs));
    return F;
  })().catch(e => { tracker = null; throw e; });
}
async function find(c) { // 68 [x, y] in pixels of the canvas, or null
  const F = await loadTracker(); for (const inputSize of [416, 224, 608]) { const r = await F.detectSingleFace(c, new F.TinyFaceDetectorOptions({inputSize, scoreThreshold: .3})).withFaceLandmarks(); if (r) return r.landmarks.positions.map(q => [q.x, q.y]); } return null;
}
const mid = (p, a, b) => { let x = 0, y = 0; for (let i = a; i <= b; i++) { x += p[i][0]; y += p[i][1]; } return [x / (b - a + 1), y / (b - a + 1)]; };
/** Turns the picture so the eyes are level and the face fills a square. Returns the square and a map for points. */
function square(src, p) {
  const r = mid(p, 36, 41), l = mid(p, 42, 47), a = Math.atan2(l[1] - r[1], l[0] - r[0]), e = [(r[0] + l[0]) / 2, (r[1] + l[1]) / 2], drop = Math.hypot(p[8][0] - e[0], p[8][1] - e[1]), k = SIZE * .43 / drop, c = canvas(SIZE), g = c.getContext('2d');
  g.imageSmoothingQuality = 'high'; g.translate(SIZE * .5, SIZE * .42); g.scale(k, k); g.rotate(-a); g.translate(-e[0], -e[1]); g.drawImage(src, 0, 0);
  const cs = Math.cos(a), sn = Math.sin(a); return [c, p.map(([x, y]) => { const u = x - e[0], v = y - e[1]; return [.5 + (u * cs + v * sn) * k / SIZE, .42 + (v * cs - u * sn) * k / SIZE]; })];
}
function shrink(src, most) { const w = src.videoWidth || src.naturalWidth || src.width, h = src.videoHeight || src.naturalHeight || src.height, k = Math.min(1, most / Math.max(w, h)), c = canvas(Math.max(1, Math.round(w * k)), Math.max(1, Math.round(h * k))); c.getContext('2d').drawImage(src, 0, 0, c.width, c.height); return c; }
/** Finds the face, squares it up, then looks again at the square and at its mirror image and averages the two. */
async function measure(src) {
  const whole = shrink(src, 1600), first = await find(whole);
  if (!first) { const s = Math.min(whole.width, whole.height), c = canvas(SIZE); c.getContext('2d').drawImage(whole, (whole.width - s) / 2, (whole.height - s) / 2, s, s, 0, 0, SIZE, SIZE); return {img: c, pts: GUESS.map(q => [...q]), found: false}; }
  const [img, p] = square(whole, first), flip = canvas(SIZE), g = flip.getContext('2d'); g.translate(SIZE, 0); g.scale(-1, 1); g.drawImage(img, 0, 0);
  const a = await find(img), b = await find(flip), sets = [a && a.map(([x, y]) => [x / SIZE, y / SIZE]), b && a && b.map((_, i) => { const q = b[twin(i)]; return [1 - q[0] / SIZE, q[1] / SIZE]; })].filter(Boolean);
  return {img, pts: sets.length ? p.map((_, i) => [0, 1].map(k => sets.reduce((s, q) => s + q[i][k], 0) / sets.length)) : p, found: true};
}
/** Evens out the light on the photo and fades it into plain skin outside the face, so it joins the ears and neck. */
function finish(img, pts, outline) {
  const n = SIZE, src = img.getContext('2d', {willReadFrequently: true}).getImageData(0, 0, n, n), at = (i, j, t) => [0, 1].map(k => pts[i][k] * (1 - t) + pts[j][k] * t), px = [];
  const brow = mid(pts, 17, 26), eyes = mid(pts, 36, 47);
  for (const [x, y] of [at(31, 3, .45), at(35, 13, .45), at(31, 2, .40), at(35, 14, .40), [brow[0], brow[1] - (eyes[1] - brow[1]) * .6], at(27, 30, .5)]) for (let j = -7; j <= 7; j += 2) for (let i = -7; i <= 7; i += 2) { const u = Math.round(x * n) + i, v = Math.round(y * n) + j; if (u >= 0 && v >= 0 && u < n && v < n) px.push([0, 1, 2].map(k => src.data[(v * n + u) * 4 + k])); }
  const bright = q => q[0] * .3 + q[1] * .6 + q[2] * .1; px.sort((a, b) => bright(a) - bright(b)); const core = px.slice(px.length * .3 | 0, Math.max(1, px.length * .7 | 0)), tone = [0, 1, 2].map(k => core.reduce((s, q) => s + q[k], 0) / core.length), css = `rgb(${tone.map(Math.round)})`;
  const small = canvas(64), sg = small.getContext('2d'); sg.fillStyle = '#fff'; sg.beginPath(); for (let i = 0; i < outline.length; i += 2) sg.lineTo(outline[i] * 64, outline[i + 1] * 64); sg.fill();
  const soft = canvas(n), mg = soft.getContext('2d', {willReadFrequently: true}); mg.imageSmoothingQuality = 'high'; for (const d of [-9, 0, 9]) for (const e of [-9, 0, 9]) { mg.globalAlpha = .28; mg.drawImage(small, d, e, n, n); } const mask = mg.getImageData(0, 0, n, n).data;
  // Broad light and shade: the face alone, shrunk to a few cells and stretched again.
  const face = canvas(n), fg = face.getContext('2d'); fg.fillStyle = css; fg.fillRect(0, 0, n, n); fg.save(); fg.beginPath(); for (let i = 0; i < outline.length; i += 2) fg.lineTo(outline[i] * n, outline[i + 1] * n); fg.clip(); fg.drawImage(img, 0, 0); fg.restore();
  let step = face; for (let s = n / 2; s >= 12; s /= 2) { const c = canvas(s); c.getContext('2d').drawImage(step, 0, 0, s, s); step = c; } const wide = canvas(n), wg = wide.getContext('2d', {willReadFrequently: true}); wg.imageSmoothingQuality = 'high'; wg.drawImage(step, 0, 0, n, n); const broad = wg.getImageData(0, 0, n, n).data;
  const out = canvas(n), og = out.getContext('2d'), d = og.createImageData(n, n), base = bright(tone);
  for (let i = 0; i < n * n * 4; i += 4) { const m = Math.min(1, mask[i + 3] / 235), light = Math.min(1.8, Math.max(.6, Math.pow((base + 6) / (bright([broad[i], broad[i + 1], broad[i + 2]]) + 6), .75))); for (let k = 0; k < 3; k++) d.data[i + k] = tone[k] * (1 - m) + src.data[i + k] * light * m; d.data[i + 3] = 255; }
  og.putImageData(d, 0, 0); return {out, tone: tone.reduce((s, v) => s * 256 + Math.max(0, Math.min(255, Math.round(v))), 0)};
}

/** `host`: {core, changed(), redraw()}: the simulation, "the head is different" and "draw the panel again". */
export function faceScanner(host) {
  let mode = 'idle', note = '', work = null, stream = null, video = null, saved = null, map = null, turn = 0, downloads = null;
  const C = () => host.core(), say = (m, t = '') => { mode = m; note = t; host.redraw(); };
  const stopCamera = () => { stream?.getTracks().forEach(t => t.stop()); stream = null; video = null; };
  const fit = (pts, tone) => { const at = C()._scanPoints(0) >> 2; pts.forEach(([x, y], i) => { C().HEAPF32[at + 2 * i] = x; C().HEAPF32[at + 2 * i + 1] = y; }); return C()._scanFit(tone); };
  const wear = src => { map?.dispose(); map = new T.CanvasTexture(src); map.colorSpace = T.SRGBColorSpace; map.flipY = false; map.anisotropy = 8; host.changed(); };
  const keep = () => { try { saved ? localStorage.setItem(KEY, JSON.stringify(saved)) : localStorage.removeItem(KEY); return true; } catch { return false; } };

  async function take(src) {
    const mine = ++turn; say('busy', 'Finding your face…'); await new Promise(r => setTimeout(r, 30));
    try { const m = await measure(src); if (mine !== turn) return; work = m; say('edit', m.found ? '' : 'No face found by itself. Drag the dots onto yours, or try a photo with more light.'); }
    catch (e) { if (mine !== turn) return; const c = shrink(src, 1600), s = Math.min(c.width, c.height), q = canvas(SIZE); q.getContext('2d').drawImage(c, (c.width - s) / 2, (c.height - s) / 2, s, s, 0, 0, SIZE, SIZE); work = {img: q, pts: GUESS.map(p => [...p]), found: false}; say('edit', `${e.message} Drag the dots onto your face instead.`); }
  }
  async function camera() {
    const mine = ++turn; say('busy', 'Waiting for the camera…');
    try { const s = await navigator.mediaDevices.getUserMedia({video: {facingMode: 'user', width: {ideal: 1280}, height: {ideal: 960}}}); if (mine !== turn) { s.getTracks().forEach(t => t.stop()); return; } stream = s; video = el('video'); video.muted = video.playsInline = true; video.srcObject = s; await video.play(); if (mine !== turn) return; say('camera'); loadTracker().catch(() => {}); }
    catch { if (mine !== turn) return; stopCamera(); say('idle', 'The camera is not available here. Choose a photo instead; on a phone that can open your camera too.'); }
  }
  function choose(file) {
    if (!file) return; const mine = ++turn, img = new Image(), url = URL.createObjectURL(file); say('busy', 'Opening the photo…');
    img.onload = () => { URL.revokeObjectURL(url); if (mine === turn) take(img); }; img.onerror = () => { URL.revokeObjectURL(url); if (mine === turn) say('idle', 'That file could not be opened as a picture. Try a JPEG or PNG.'); }; img.src = url;
  }
  function use() {
    const r = fit(work.pts, 0xc89878); if (r) { if (saved) fit(saved.pts, saved.tone); return say('edit', r === 2 ? 'Your head is turned. Take one looking straight ahead.' : 'The dots do not make a face yet. Check the eyes, mouth and chin.'); }
    const o = C()._scanOutline() >> 2, n = C().HEAPF32[o], {out, tone} = finish(work.img, work.pts, Array.from(C().HEAPF32.subarray(o + 1, o + 1 + n * 2))); C()._scanTone(tone);
    saved = {v: 1, on: true, tone, pts: work.pts.map(p => p.map(v => +v.toFixed(5))), img: out.toDataURL('image/jpeg', .9)}; work = null; wear(out); say('idle', keep() ? '' : 'It will not be kept after you close the page: this browser has no room for it.');
  }
  const toggle = on => { saved.on = on; if (on) { fit(saved.pts, saved.tone); if (!map) return restore(); } else C()._scanOff(); keep(); host.changed(); host.redraw(); };
  function remove() { ++turn; saved = null; work = null; C()._scanOff(); map?.dispose(); map = null; keep(); host.changed(); say('idle', 'Your scan has been deleted.'); }
  function restore() {
    const img = new Image(); img.onload = () => { if (saved?.on && fit(saved.pts, saved.tone) === 0) { const c = canvas(img.width, img.height); c.getContext('2d').drawImage(img, 0, 0); wear(c); host.redraw(); } }; img.src = saved.img;
  }
  async function exportFile() {
    const at = C()._scanHeader(), text = C().UTF8ToString(at) + saved.img.split(',')[1] + '\n', data = new Blob([text], {type: 'text/plain'});
    try { await downloads.save({filename: 'MyFace.face.txt', data}); say('idle', 'Saved. Put it in the Unreal project under Saved/Face.'); } catch { say('idle', 'The file was not saved.'); }
  }
  /** The photo with its dots. Dragging moves the nearest dots together. */
  function editor() {
    const c = canvas(560), g = c.getContext('2d'); c.className = 'scan'; c.setAttribute('aria-label', 'Your photo with dots on the features. Drag a dot to correct it.'); let hold = null;
    const draw = () => { g.drawImage(work.img, 0, 0, 560, 560); g.lineWidth = 2; g.strokeStyle = '#53d8c9b0'; const line = (a, b, shut) => { g.beginPath(); for (let i = a; i <= b; i++) g.lineTo(work.pts[i][0] * 560, work.pts[i][1] * 560); if (shut) g.closePath(); g.stroke(); }; line(0, 16); line(17, 21); line(22, 26); line(27, 30); line(31, 35); line(36, 41, 1); line(42, 47, 1); line(48, 59, 1); g.fillStyle = '#fff3ea'; for (const [x, y] of work.pts) { g.beginPath(); g.arc(x * 560, y * 560, 3.4, 0, 7); g.fill(); } };
    const where = e => { const b = c.getBoundingClientRect(); return [(e.clientX - b.left) / b.width, (e.clientY - b.top) / b.height]; };
    c.onpointerdown = e => { const q = where(e); let best = 0, d = 9; work.pts.forEach((p, i) => { const k = Math.hypot(p[0] - q[0], p[1] - q[1]); if (k < d) { d = k; best = i; } }); if (d > .09) return; const [bx, by] = work.pts[best], group = i => i <= 16 ? 0 : i <= 26 ? 1 : i <= 35 ? 2 : i <= 41 ? 3 : i <= 47 ? 4 : 5; hold = {q, was: work.pts.map(p => [...p]), pull: work.pts.map(([x, y], i) => i === best ? 1 : group(i) === group(best) ? Math.exp(-((x - bx) ** 2 + (y - by) ** 2) / .0025) : 0)}; try { c.setPointerCapture(e.pointerId); } catch { /* still drags */ } e.preventDefault(); };
    c.onpointermove = e => { if (!hold) return; const q = where(e); work.pts = hold.was.map((p, i) => [p[0] + (q[0] - hold.q[0]) * hold.pull[i], p[1] + (q[1] - hold.q[1]) * hold.pull[i]]); draw(); };
    c.onpointerup = c.onpointercancel = () => { hold = null; }; draw(); return c;
  }
  function panel() {
    const kids = [], pick = () => { const l = el('label', 'file', 'Choose a photo'), i = el('input'); i.type = 'file'; i.id = 'scanFile'; i.accept = 'image/*'; i.setAttribute('capture', 'user'); if (!matchMedia('(pointer:coarse)').matches) i.removeAttribute('capture'); i.onchange = () => choose(i.files[0]); l.append(i); return l; };
    if (mode === 'camera') { const f = el('div', 'live'); f.append(video, el('i')); video.play().catch(() => {}); kids.push(el('p', 'hint', 'Camera on. Fill the oval, look straight ahead, mouth closed, hair off your forehead, glasses off.'), f, button('Take the picture', () => { const shot = shrink(video, 1600); stopCamera(); take(shot); }, 'big'), button('Cancel', () => { stopCamera(); say('idle'); })); }
    else if (mode === 'edit') kids.push(el('p', 'hint', note || 'Check the dots. Drag any that miss your eyes, mouth, nose or jaw.'), editor(), button('Use this face', use, 'big'), button('Start again', () => { work = null; say('idle'); }));
    else if (mode === 'busy') kids.push(el('p', 'result', note), button('Cancel', () => { ++turn; stopCamera(); say('idle'); }));
    else {
      kids.push(el('p', 'hint', 'Put your own face on your driver. The picture is worked on in this browser and kept only here; it is not sent anywhere. Scan your own face, or one whose owner has said yes.'));
      if (note) kids.push(el('p', 'result', note));
      if (saved) { const w = el('div', 'chips'); for (const [t, on] of [['My face', true], ['Standard face', false]]) { const b = button(t, () => toggle(on)); b.setAttribute('aria-pressed', saved.on === on); w.append(b); } kids.push(w); }
      if (navigator.mediaDevices?.getUserMedia) kids.push(button(saved ? 'Scan again with the camera' : 'Use the camera', camera, 'big')); kids.push(pick());
      if (saved) { if (downloads && saved.on) kids.push(button('Save for Unreal', exportFile)); kids.push(button('Delete my scan', remove)); }
      kids.push(el('p', 'hint', 'Hair and beard stay as you pick them in the other tabs. A racing helmet hides your face.'));
    }
    return kids;
  }
  return {panel, take, map: () => saved?.on ? map : null, on: () => !!saved?.on && !!map, use, remove, work: () => work, saved: () => saved,
    leave() { if (mode === 'idle') { note = ''; return; } ++turn; stopCamera(); work = null; mode = 'idle'; note = ''; },
    start() { try { saved = JSON.parse(localStorage.getItem(KEY)); if (saved && (saved.pts?.length !== 68 || !/^data:image\/jpeg/.test(saved.img))) saved = null; } catch { saved = null; } if (saved?.on) restore(); globalThis.claude?.use?.('downloads').then(d => { downloads = d; }).catch(() => {}); }};
}
