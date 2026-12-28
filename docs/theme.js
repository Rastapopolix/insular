// SPDX-License-Identifier: GPL-3.0-only
// Day and night for every page of the site, as Reel's: night (Tessera's page grey, the FM-1's screens black) unless the visitor
// chose day (paper, and the FM-1's inks for light). Loaded in the head, so the page never flashes the other one. The button
// #theme names the one it turns to; a "themechange" event tells a page that draws.
(() => {
  const root = document.documentElement, KEY = "insular-theme";
  const day = () => root.classList.contains("day");
  const show = () => {
    const b = document.getElementById("theme");
    let m = document.querySelector('meta[name="theme-color"]');
    if (!m) { m = document.createElement("meta"); m.name = "theme-color"; document.head.append(m); }
    if (b) b.textContent = day() ? "NIGHT" : "DAY";
    m.content = day() ? "#ece4d0" : "#111111";
  };
  try { root.classList.toggle("day", localStorage.getItem(KEY) === "day"); } catch (e) {}
  addEventListener("DOMContentLoaded", () => {
    show();
    const b = document.getElementById("theme");
    if (b) b.addEventListener("click", () => {
      root.classList.toggle("day");
      try { localStorage.setItem(KEY, day() ? "day" : "night"); } catch (e) {}
      show();
      dispatchEvent(new Event("themechange"));
    });
  });
})();
