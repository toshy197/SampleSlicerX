// Turns the manual's Markdown into one HTML page for printing (Edge prints it to PDF).
// Heading ids follow GitHub's rule, so the same #links work on GitHub and in the PDF.
//   node build.cjs <manual.md> <manual.css> <out.html>      (NODE_PATH must reach the marked package)
'use strict';
const fs = require('fs');
const path = require('path');
const { pathToFileURL } = require('url');
const { Marked } = require('marked');

const [mdFile, cssFile, outFile] = process.argv.slice(2);
if (!outFile) { console.error('usage: node build.cjs <manual.md> <manual.css> <out.html>'); process.exit(2); }

const manualDir = path.dirname(path.resolve(mdFile));
const fonts = path.resolve(manualDir, '..', '..', 'Resources', 'fonts');
const md = fs.readFileSync(mdFile, 'utf8');

// GitHub: lower case, drop everything but letters, digits, spaces, hyphens and underscores, spaces to hyphens
const used = new Map();
function slug(text) {
    let s = text.toLowerCase().trim().replace(/[^\p{L}\p{N}\s_-]/gu, '').replace(/\s/g, '-');
    const n = used.get(s) || 0;
    used.set(s, n + 1);
    return n ? `${s}-${n}` : s;
}
const plain = (tokens) => tokens.map((t) => (t.tokens ? plain(t.tokens) : (t.text ?? t.raw ?? ''))).join('');

const marked = new Marked({ gfm: true });
marked.use({
    renderer: {
        heading({ tokens, depth }) {
            const id = slug(plain(tokens));
            return `<h${depth} id="${id}">${this.parser.parseInline(tokens)}</h${depth}>\n`;
        },
        image({ href, text }) {
            // printed at 0.26 mm a window point (the pictures are 2 px a point), at most the page width
            const file = path.join(manualDir, href);
            const px = fs.existsSync(file) ? fs.readFileSync(file).readUInt32BE(16) : 0;
            const style = px ? ` style="width:min(100%, ${(px / 2 * 0.26).toFixed(1)}mm)"` : '';
            return `<img src="${href}" alt="${text}"${style}>`;
        },
    },
});

const body = marked.parse(md);
const css = fs.readFileSync(cssFile, 'utf8').replaceAll('FONTS/', pathToFileURL(fonts).href + '/');
const html = `<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8">
<base href="${pathToFileURL(manualDir).href}/">
<title>SampleSlicerX User Manual</title>
<style>${css}</style></head>
<body>${body}</body></html>`;
fs.writeFileSync(outFile, html);

// every #link must reach a heading
const ids = new Set([...html.matchAll(/ id="([^"]+)"/g)].map((m) => m[1]));
const broken = [...html.matchAll(/href="#([^"]+)"/g)].map((m) => m[1]).filter((id) => !ids.has(id));
if (broken.length) { console.error('broken links: ' + [...new Set(broken)].join(', ')); process.exit(1); }
const missing = [...html.matchAll(/<img src="([^"]+)"/g)].map((m) => m[1]).filter((f) => !fs.existsSync(path.join(manualDir, f)));
if (missing.length) { console.error('missing pictures: ' + missing.join(', ')); process.exit(1); }
console.log(`build: ${outFile} (${ids.size} headings)`);
