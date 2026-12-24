// Light/dark switch, shared by every page. The saved choice is applied
// before paint by a small inline script in each page's <head>.
  // theme switch
  var sun = '<svg class="ic" viewBox="0 0 24 24" aria-hidden="true"><circle cx="12" cy="12" r="4" /><path d="M12 2v2" /><path d="M12 20v2" /><path d="m4.93 4.93 1.41 1.41" /><path d="m17.66 17.66 1.41 1.41" /><path d="M2 12h2" /><path d="M20 12h2" /><path d="m6.34 17.66-1.41 1.41" /><path d="m19.07 4.93-1.41 1.41" /></svg>',
      moon = '<svg class="ic" viewBox="0 0 24 24" aria-hidden="true"><path d="M12 3a6 6 0 0 0 9 9 9 9 0 1 1-9-9Z" /></svg>';
  function paintThemeIcon() {
    var dark = document.documentElement.getAttribute("data-theme") === "dark";
    document.getElementById("theme-icon").innerHTML = dark ? sun : moon;
  }
  document.getElementById("theme").addEventListener("click", function () {
    var button = this;
    var next = document.documentElement.getAttribute("data-theme") === "dark" ? "light" : "dark";
    function apply() {
      document.documentElement.setAttribute("data-theme", next);
      try { localStorage.setItem("theme", next); } catch (e) {}
      paintThemeIcon();
    }
    // as in the app: the new theme spreads in a circle from the button
    var still = window.matchMedia && window.matchMedia("(prefers-reduced-motion: reduce)").matches;
    if (!document.startViewTransition || still) { apply(); return; }
    var r = button.getBoundingClientRect();
    var x = r.left + r.width / 2, y = r.top + r.height / 2;
    var end = Math.hypot(Math.max(x, innerWidth - x), Math.max(y, innerHeight - y));
    document.startViewTransition(apply).ready.then(function () {
      document.documentElement.animate(
        { clipPath: ["circle(0px at " + x + "px " + y + "px)", "circle(" + end + "px at " + x + "px " + y + "px)"] },
        { duration: 400, easing: "ease-in-out", pseudoElement: "::view-transition-new(root)" });
    });
  });
  paintThemeIcon();

  // phone menu
  (function () {
    var button = document.getElementById("menu-btn"), menu = document.getElementById("menu");
    if (!button || !menu) return;
    function set(open) {
      menu.classList.toggle("open", open);
      button.setAttribute("aria-expanded", String(open));
    }
    button.addEventListener("click", function () { set(!menu.classList.contains("open")); });
    menu.addEventListener("click", function () { set(false); });
    document.addEventListener("keydown", function (e) { if (e.key === "Escape") set(false); });
  })();

  // marks the menu entry of the section being read
  (function () {
    var links = [].slice.call(document.querySelectorAll('#menu a[href^="#"]'));
    if (!links.length) return;
    var parts = links.map(function (a) { return document.getElementById(a.getAttribute("href").slice(1)); });
    var waiting = false;
    function mark() {
      waiting = false;
      var best = -1, top = -Infinity;
      parts.forEach(function (el, i) {
        var y = el ? el.getBoundingClientRect().top : Infinity;
        if (y < 200 && y > top) { top = y; best = i; }
      });
      links.forEach(function (a, i) {
        if (i === best) a.setAttribute("aria-current", "true"); else a.removeAttribute("aria-current");
      });
    }
    addEventListener("scroll", function () {
      if (!waiting) { waiting = true; requestAnimationFrame(mark); }
    }, { passive: true });
    mark();
  })();

  // old addresses with .html keep working; the bar shows the short one
  if (/\.html$/.test(location.pathname) && location.protocol !== "file:") {
    history.replaceState(null, "", location.pathname.replace(/(index)?\.html$/, "") + location.search + location.hash);
  }
