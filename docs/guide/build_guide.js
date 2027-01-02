// Builds docs/Rclone-Explorer-Guide.pdf from guide.txt, guide.css and pictures/.
//
//     node docs/guide/build_guide.js
//
// Needs Playwright with Chromium, and the Inter font (fonts-inter on Ubuntu).
// The version comes from VERSION, the logo names from docs/remote-icons.md. The
// pictures show the demo set-up of tools/screenshots/; retake them when the app looks different.
const fs = require('fs'), os = require('os'), path = require('path'), url = require('url');
const { chromium } = require('playwright');

const docs = path.dirname(__dirname);
const read = (...p) => fs.readFileSync(path.join(...p), 'utf8');
const version = read(docs, '..', 'VERSION').trim();
const file = (...p) => url.pathToFileURL(path.join(...p)).href;
const code = (s) => s.replace(/&(?!(lt|gt|amp);)/g, '&amp;').replace(/<(?!br)/g, '&lt;');

// `code` and **bold**; what is inside code stays as it is
const inline = (s) => s.split(/(`[^`\n]+`)/).map((p) =>
  p.startsWith('`') && p.length > 1 ? `<code>${code(p.slice(1, -1))}</code>`
    : p.replace(/\*\*(.+?)\*\*/g, '<b>$1</b>')).join('');
const bold = (s) => inline(s).replace(/<b>([^<]*(?:<code>[^<]*<\/code>[^<]*)*)<\/b>/g, '<b>$1</b>');

const number = (n, style = '') => `<span class="n" style="${style}">${n}</span>`;
function picture(spec) {
  const [name, marks = '', style = ''] = spec.split('|');
  const numbers = marks.split(' ').filter(Boolean).map((m) => {
    const [, n, x, y] = m.match(/^(\d)@([-.\d]+),([-.\d]+)$/);
    return number(n, `left:${x}%;top:${y}%`);
  });
  return `<div class="shot" style="${style}"><img src="${file(__dirname, 'pictures', name + '.png')}" alt="">${numbers.join('')}</div>`;
}

// the tables of remote-icons.md: type and service
function icons() {
  return read(docs, 'remote-icons.md').split(/^## /m).slice(1).map((section) => {
    const rows = [...section.matchAll(/^\| `([^`]+)\.png` \| ([^|]+) \|/gm)];
    return rows.length ? `<h3>${section.split('\n')[0].replace(/&/g, '&amp;')}</h3><p class="types">` +
      rows.map(([, type, service]) => `<span><code>${type}</code> ${service.trim()}</span>`).join(' ') + '</p>' : '';
  }).join('');
}

const pages = read(__dirname, 'guide.txt').split(/^=== /m).slice(1).map((text) => {
  const end = text.indexOf('\n');
  const [part, title, lead] = text.slice(0, end).split('|').map((s) => s.trim());
  return { part, title, lead, body: text.slice(end + 1) };
});
const FIRST = 3; // after the cover and the contents
const pageOf = (title) => {
  const i = pages.findIndex((p) => p.title === title);
  if (i < 0) throw new Error(`no page "${title}"`);
  return i + FIRST;
};
const fill = (s) => s.replace(/\{\{V\}\}/g, version)
  .replace(/\{\{page:([^}]+)\}\}/g, (_, t) => `<a href="#p${pageOf(t)}">${pageOf(t)}</a>`);

const sheet = (i, inner) => `<section class="pg" id="p${i}">${inner}<div class="foot"><span>Rclone Explorer ${version}</span><span>${i}</span></div></section>`;
const body = pages.map((p, k) => {
  const html = fill(p.body).replace(/\{\{icons\}\}/g, icons).replace(/\{\{([^}]+)\}\}/g, (_, s) => picture(s))
    .replace(/\[\[(\d)\|([^|]+)\|([\s\S]+?)\]\]/g, (_, n, t, x) => `<div class="step">${number(n)}<div><strong>${t}</strong>${x}</div></div>`);
  return sheet(k + FIRST, `<div class="k">${p.part}</div><h1>${p.title}</h1><div class="lead">${bold(p.lead)}</div>${bold(html)}`);
});
const parts = [...new Set(pages.map((p) => p.part))];
const contents = parts.map((part) => `<div class="part"><h2>${part}</h2>` + pages.map((p, k) => p.part === part
  ? `<a href="#p${k + FIRST}"><span>${p.title}</span><span>${k + FIRST}</span></a>` : '').join('') + '</div>').join('');

const html = `<!doctype html><html lang="en"><meta charset="utf-8"><title>Rclone Explorer ${version} User Guide</title>
<style>${read(__dirname, 'guide.css')}</style>
<section class="pg cover"><img class="logo" src="${file(docs, 'logo.png')}" alt=""><h1>Rclone Explorer</h1>
<div class="lead">User guide. All your clouds in one window, on Windows, Linux and Mac.</div><div class="v">Version ${version}</div>
<img class="pic" src="${file(__dirname, 'pictures', 'cover.png')}" alt=""></section>
${sheet(2, `<h1>What do you want to do?</h1><div class="lead">Click a line to go there.</div><div class="toc">${contents}</div>`)}
${body.join('\n')}</html>`;

(async () => {
  const tmp = path.join(fs.mkdtempSync(path.join(os.tmpdir(), 'guide-')), 'guide.html');
  fs.writeFileSync(tmp, html);
  const browser = await chromium.launch();
  const page = await browser.newPage();
  await page.goto(url.pathToFileURL(tmp).href);
  const problems = await page.evaluate(async () => {
    await document.fonts.ready;
    const out = [];
    if (!document.fonts.check('12px Inter')) out.push('the Inter font is missing');
    for (const img of document.images) if (!img.naturalWidth) out.push(`missing picture ${img.src}`);
    for (const pg of document.querySelectorAll('.pg:not(.cover)')) {
      const foot = pg.querySelector('.foot').getBoundingClientRect().top;
      const bottom = Math.max(...[...pg.children].filter((e) => !e.matches('.foot')).map((e) => e.getBoundingClientRect().bottom));
      const spare = Math.round((foot - bottom) / 3.78);
      if (spare < 2) out.push(`${pg.id} is ${2 - spare} mm too full`);
      else if (spare > 70) console.log(`${pg.id}: ${spare} mm empty`);
      for (const e of pg.querySelectorAll('code, td, pre')) if (e.getBoundingClientRect().right > pg.getBoundingClientRect().right - 60) out.push(`${pg.id}: too wide: ${e.textContent.slice(0, 50)}`);
    }
    return out;
  });
  const out = path.join(docs, 'Rclone-Explorer-Guide.pdf');
  await page.pdf({ path: out, preferCSSPageSize: true, printBackground: true, outline: true, tagged: true });
  await browser.close();
  fs.rmSync(path.dirname(tmp), { recursive: true });
  console.log(`${out}: version ${version}, ${pages.length + 2} pages`);
  if (problems.length) { console.error(problems.join('\n')); process.exit(1); }
})();
