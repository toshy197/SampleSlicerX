// Makes the manual's pictures: crops the UI test's snapshots and draws numbered callouts on them,
// through a small HTML page that Edge renders to PNG. Also renders the plain HTML diagrams.
//   node annotate.cjs <shots.json> <snapshot folder> <out folder> <msedge.exe>
'use strict';
const fs = require('fs');
const path = require('path');
const os = require('os');
const { execFileSync } = require('child_process');
const { pathToFileURL } = require('url');

const [shotsFile, srcDir, outDir, edge] = process.argv.slice(2);
if (!edge) { console.error('usage: node annotate.cjs <shots.json> <snapshot folder> <out folder> <msedge.exe>'); process.exit(2); }

const spec = JSON.parse(fs.readFileSync(shotsFile, 'utf8'));
const manualDir = path.dirname(shotsFile);
const fonts = path.resolve(manualDir, '..', '..', 'Resources', 'fonts');
const scale = spec.scale || 2;        // pixels a point in the snapshots
const badge = spec.badge || 18;       // callout diameter, in points
const work = fs.mkdtempSync(path.join(os.tmpdir(), 'ssx-manual-'));
fs.mkdirSync(outDir, { recursive: true });

const fontFace = `@font-face { font-family: Inter; font-weight: 700; src: url('${pathToFileURL(path.join(fonts, 'Inter-Bold.ttf'))}'); }`;

function render(html, w, h, out) {
    const page = path.join(work, 'page.html');
    fs.writeFileSync(page, html);
    execFileSync(edge, ['--headless=new', '--disable-gpu', '--hide-scrollbars', '--force-device-scale-factor=1',
                        `--window-size=${w},${h}`, `--screenshot=${out}`, '--virtual-time-budget=2000',
                        pathToFileURL(page).href], { stdio: 'ignore' });
    if (!fs.existsSync(out)) throw new Error('Edge wrote no picture for ' + out);
}

let made = 0;
for (const im of spec.images) {
    const out = path.join(outDir, im.name + '.png');
    if (im.html) {   // a diagram drawn in HTML, at the manual's scale
        const file = path.resolve(manualDir, im.html);
        const body = fs.readFileSync(file, 'utf8').replace('/*FONTS*/', fontFace);
        render(body, im.size[0] * scale, im.size[1] * scale, out);
        made++;
        continue;
    }
    if (im.grid) {   // several whole snapshots side by side, each with its name under it
        const g = im.grid, cw = g.width * scale, ch = Math.round(cw * 760 / 1280), lh = 16 * scale, gap = 8 * scale;
        const rows = Math.ceil(g.srcs.length / g.cols);
        const w = g.cols * cw + (g.cols - 1) * gap, h = rows * (ch + lh + gap);
        const cells = g.srcs.map(([file, label]) => {
            const f = path.join(srcDir, file);
            if (!fs.existsSync(f)) throw new Error('missing snapshot ' + f);
            return `<figure><img src="${pathToFileURL(f)}"><figcaption>${label}</figcaption></figure>`;
        }).join('');
        render(`<!DOCTYPE html><html><head><meta charset="utf-8"><style>${fontFace}
            html,body{margin:0;background:#fff}
            .g{display:grid;grid-template-columns:repeat(${g.cols},${cw}px);gap:0 ${gap}px}
            figure{margin:0 0 ${gap}px}
            img{width:${cw}px;height:${ch}px;display:block;border-radius:${3 * scale}px;box-shadow:0 0 0 ${scale}px #d9cfc8}
            figcaption{font:700 ${9 * scale}px/${lh}px Inter,sans-serif;color:#3e5079}
            </style></head><body><div class="g">${cells}</div></body></html>`, w, h, out);
        made++;
        continue;
    }
    const src = path.join(srcDir, im.src);
    if (!fs.existsSync(src)) throw new Error('missing snapshot ' + src);
    const [x, y, w, h] = im.crop || [0, 0, 1280, 760];
    const s = scale, d = (im.badge || badge) * s;
    const dots = (im.callouts || []).map(([n, cx, cy]) =>
        `<div class="b" style="left:${(cx - x) * s - d / 2}px;top:${(cy - y) * s - d / 2}px">${n}</div>`).join('');
    const html = `<!DOCTYPE html><html><head><meta charset="utf-8"><style>${fontFace}
        html,body{margin:0;padding:0;overflow:hidden;background:#fff}
        .f{position:relative;width:${w * s}px;height:${h * s}px;overflow:hidden}
        .f img{position:absolute;left:${-x * s}px;top:${-y * s}px;transform-origin:0 0;transform:scale(${s / (im.srcScale || s)})}
        .b{position:absolute;width:${d}px;height:${d}px;border-radius:50%;background:#e4572e;color:#fff;
           font:700 ${Math.round(d * 0.58)}px/${d}px Inter,sans-serif;text-align:center;
           box-shadow:0 0 0 ${2 * s}px #fff,0 ${s}px ${4 * s}px rgba(0,0,0,.35)}
        </style></head><body><div class="f"><img src="${pathToFileURL(src)}">${dots}</div></body></html>`;
    render(html, w * s, h * s, out);
    made++;
}
fs.rmSync(work, { recursive: true, force: true });
console.log(`annotate: ${made} pictures in ${outDir}`);
