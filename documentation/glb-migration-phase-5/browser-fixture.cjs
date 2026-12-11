// NODE_PATH=/path/to/node_modules node browser-fixture.cjs URL OUTPUT_PREFIX
const { chromium } = require('playwright');
const fs = require('node:fs');
(async () => {
    const browser = await chromium.launch({headless: true,
        args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader']});
    const errors = [], logs = [];
    try {
        const page = await browser.newPage({viewport: {width: 1280, height: 900}});
        page.on('pageerror', e => errors.push(String(e)));
        page.on('console', m => logs.push(m.text()));
        await page.goto(process.argv[2]);
        await page.waitForFunction(() => window.Module && Module.fixtureReady === true, null, {timeout: 60000});
        for (let frame = 0; frame < 12; ++frame) {
            const encoded = await page.evaluate(frame => {
                const bytes = Module.FS.readFile(`/fixture-${frame}.ppm`);
                let binary = '';
                for (let i = 0; i < bytes.length; i += 32768)
                    binary += String.fromCharCode(...bytes.subarray(i, i + 32768));
                return btoa(binary);
            }, frame);
            fs.writeFileSync(`${process.argv[3]}-${frame}.ppm`, Buffer.from(encoded, 'base64'));
        }
        const gsmFiles = await page.evaluate(() => ['nowbody.gsm', 'nowturret.gsm', 'body.gsm']
            .filter(name => Module.FS.analyzePath('/' + name).exists));
        fs.writeFileSync(process.argv[3] + '.json', JSON.stringify({browser: browser.version(), errors, gsmFiles, logs}, null, 2) + '\n');
        if (errors.length) throw new Error('Browser errors');
    } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
