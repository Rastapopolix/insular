/* SPDX-License-Identifier: GPL-3.0-only
 * RECORD, for every firmware's web simulator (Theo, 2026-12-23): the screen, or the whole FM-1 as it is drawn, with the sound, as
 * one video in your downloads. After Soft Wax's web/sim/panel.js; goes with shell.js. One file, the same everywhere: change
 * tools/shell/record.js in tessera-notes, then copy it.
 *   recorder({ root, canvas, button, say, name, whole() , audio() })   root: shell.js's div; audio(): { ac, node }, or null
 *   the browser's own video format (WebM; MP4 in Safari). Without MediaRecorder the button goes. */
export function recorder(o) {
  const REC = window.MediaRecorder;
  if (!REC || !HTMLCanvasElement.prototype.captureStream) { o.button.hidden = true; o.say("This browser can't record the page."); return; }
  const num = (n, k) => parseFloat(n.getAttribute(k) || "0"), paint = (c) => c && c !== "none" && c !== "transparent" && !/rgba\([^)]*,\s*0\)$/.test(c);
  function node(cx, n) {                                        /* one element of the drawing, in the colours the page shows now */
    const tag = n.tagName, st = getComputedStyle(n);
    if (st.display === "none" || st.visibility === "hidden") return;
    cx.save();
    if (tag === "g") { for (const c of n.children) node(cx, c); cx.restore(); return; }
    const t = /rotate\(([-\d.]+)[ ,]+([-\d.]+)[ ,]+([-\d.]+)\)/.exec(n.getAttribute("transform") || "");
    if (t) { cx.translate(+t[2], +t[3]); cx.rotate(+t[1] * Math.PI / 180); cx.translate(-t[2], -t[3]); }
    const sh = /drop-shadow\((rgba?\([^)]*\))\s+\S+\s+\S+\s+([\d.]+)px\)/.exec(st.filter || ""); if (sh) { cx.shadowColor = sh[1]; cx.shadowBlur = +sh[2] * 2; }
    if (tag === "text") {
      cx.font = `${st.fontWeight} ${st.fontSize} ${st.fontFamily}`; if ("letterSpacing" in cx) cx.letterSpacing = st.letterSpacing === "normal" ? "0px" : st.letterSpacing;
      cx.textAlign = "center"; if (paint(st.fill)) { cx.fillStyle = st.fill; cx.fillText(n.textContent, num(n, "x"), num(n, "y")); }
      cx.restore(); return;
    }
    cx.beginPath();
    if (tag === "rect") cx.roundRect(num(n, "x"), num(n, "y"), num(n, "width"), num(n, "height"), num(n, "rx"));
    else if (tag === "circle") cx.arc(num(n, "cx"), num(n, "cy"), num(n, "r"), 0, 2 * Math.PI);
    else if (tag === "line") { cx.moveTo(num(n, "x1"), num(n, "y1")); cx.lineTo(num(n, "x2"), num(n, "y2")); cx.lineCap = "round"; }
    if (tag !== "line" && paint(st.fill)) { cx.fillStyle = st.fill; cx.fill(); }
    if (paint(st.stroke) && parseFloat(st.strokeWidth)) { cx.shadowBlur = 0; cx.strokeStyle = st.stroke; cx.lineWidth = parseFloat(st.strokeWidth); cx.stroke(); }
    cx.restore();
  }
  let rec = null, raf = 0;
  function start() {
    const a = o.audio(); if (!a) { o.say("Switch it on first."); return; }
    const film = document.createElement("canvas"), fx = film.getContext("2d"), whole = o.whole(), svg = o.root.querySelector("svg"), vb = svg.viewBox.baseVal, cv = o.canvas, s = cv.style, pc = (v) => parseFloat(v) / 100;
    if (whole) { film.width = vb.width > vb.height ? 1920 : 1080; film.height = Math.round(film.width * vb.height / vb.width / 2) * 2; } else film.width = film.height = 960;
    const w = film.width, h = film.height;
    const draw = () => {
      raf = requestAnimationFrame(draw); fx.imageSmoothingEnabled = false;
      if (!whole) { fx.drawImage(cv, 0, 0, w, h); return; }
      fx.fillStyle = getComputedStyle(document.documentElement).backgroundColor; fx.fillRect(0, 0, w, h);
      fx.save(); fx.scale(w / vb.width, h / vb.height); for (const c of svg.children) node(fx, c); fx.restore();
      fx.imageSmoothingEnabled = false; fx.drawImage(cv, pc(s.left) * w, pc(s.top) * h, pc(s.width) * w, pc(s.height) * h);
    };
    draw();
    const to = a.ac.createMediaStreamDestination(); a.node.connect(to);
    const type = ["video/webm;codecs=vp9,opus", "video/webm;codecs=vp8,opus", "video/webm", "video/mp4"].find((t) => REC.isTypeSupported(t)), parts = [];
    rec = new REC(new MediaStream([...film.captureStream(60).getVideoTracks(), ...to.stream.getAudioTracks()]), { mimeType: type, videoBitsPerSecond: 12e6, audioBitsPerSecond: 256e3 });
    rec.ondataavailable = (e) => { if (e.data.size) parts.push(e.data); };
    rec.onstop = () => {
      cancelAnimationFrame(raf); a.node.disconnect(to); rec = null; o.button.textContent = "RECORD"; o.button.setAttribute("aria-pressed", "false");
      const l = document.createElement("a"), d = new Date(), p = (n) => String(n).padStart(2, "0"), url = URL.createObjectURL(new Blob(parts, { type: type.split(";")[0] }));
      l.href = url; l.download = `${o.name}-${d.getFullYear()}${p(d.getMonth() + 1)}${p(d.getDate())}-${p(d.getHours())}${p(d.getMinutes())}${p(d.getSeconds())}.${type.includes("mp4") ? "mp4" : "webm"}`; l.click();
      setTimeout(() => URL.revokeObjectURL(url), 10000); o.say("Saved to your downloads.");
    };
    rec.start(1000); o.button.textContent = "STOP RECORDING"; o.button.setAttribute("aria-pressed", "true"); o.say(whole ? "Recording the whole FM-1 and the sound." : "Recording the screen and the sound.");
  }
  o.button.addEventListener("click", (e) => { if (e.detail) o.button.blur(); if (rec) rec.stop(); else start(); });   /* (clicked, not by keyboard: Space is PLAY again, not this button) */
}
