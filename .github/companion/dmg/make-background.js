// Draws the disk image's backgrounds (and their @2x versions) from the viewer's login page:
//
//   tools/slmoney/node_modules/.bin/electron .github/companion/dmg/make-background.js <source folder>
//
// The logo and font are taken from the bundled login page, so <source folder> is a checkout of an
// integration branch. Finder writes icon names in black in light mode and white in dark mode: the
// plates behind them are a blue that both can be read on. settings.py has the same numbers: keep
// them in step.
const { app, BrowserWindow } = require('electron');
const fs = require('fs');
const os = require('os');
const path = require('path');

const W = 400, H = 552;
const source = path.resolve(process.argv[2]);
const page = fs.readFileSync(path.join(source, 'indra/newview/skins/default/html/en-us/login/index.html'), 'utf8');
const font = page.match(/url\((data:[^)]+)\)\s*format/)[1];
const logo = page.match(/<img src="(data:image\/png;base64,[^"]+)"/)[1];
const layouts = {
    'background': [[106, 287], [294, 287], [200, 443]],
    'background-viewer': [[200, 287], [200, 443]],
};

const html = (centers, scale) => `<!doctype html><meta charset="utf-8"><style>
@font-face { font-family: Syncopate; src: url(${font}) format("woff2"); }
html, body { margin: 0; background: #000; overflow: hidden; }
body { position: absolute; width: ${W}px; height: ${H}px; transform: scale(${scale}); transform-origin: 0 0; }
img { position: absolute; left: 50%; top: 18px; height: 150px; transform: translateX(-50%); }
h1 { position: absolute; left: 0; right: 0; top: 180px; margin: 0; text-align: center; color: #fff;
     font: 400 24px/30px Syncopate; letter-spacing: .08em; text-indent: .08em; white-space: nowrap; }
i { position: absolute; width: 176px; height: 24px; border-radius: 12px; background: #3d7db3; }
</style><img src="${logo}"><h1>Companion Viewer</h1>` +
    centers.map(([x, y]) => `<i style="left:${x - 88}px;top:${y + 62}px"></i>`).join('');

app.commandLine.appendSwitch('force-device-scale-factor', '1');
app.setPath('userData', fs.mkdtempSync(path.join(os.tmpdir(), 'dmg-background-')));
app.on('window-all-closed', () => {}); // a window per image
app.whenReady().then(async () => {
    for (const [name, centers] of Object.entries(layouts)) {
        for (const scale of [1, 2]) {
            const win = new BrowserWindow({ show: false, frame: false, useContentSize: true, width: W * scale, height: H * scale,
                                            enableLargerThanScreen: true, webPreferences: { offscreen: true } });
            const file = path.join(app.getPath('userData'), 'page.html');
            fs.writeFileSync(file, html(centers, scale));
            await win.loadFile(file);
            await win.webContents.executeJavaScript('document.fonts.ready.then(() => document.images[0].decode())');
            await new Promise((done) => setTimeout(done, 500));
            const image = await win.webContents.capturePage();
            fs.writeFileSync(path.join(__dirname, name + (scale === 2 ? '@2x' : '') + '.png'), image.toPNG());
            win.destroy();
        }
    }
    app.quit();
}).catch((error) => { console.error(error); app.exit(1); });
