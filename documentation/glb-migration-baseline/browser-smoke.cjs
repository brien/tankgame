// NODE_PATH=/path/to/node_modules node browser-smoke.cjs URL OUTPUT_PREFIX
const { chromium } = require('playwright');
const fs = require('node:fs');
(async () => {
    const browser = await chromium.launch({headless: true, args: ['--use-angle=swiftshader', '--enable-unsafe-swiftshader']});
    const errors = [], logs = [];
    try {
        const page = await browser.newPage({viewport: {width: 1280, height: 900}});
        page.on('pageerror', e => errors.push(String(e)));
        page.on('console', m => logs.push(m.text()));
        await page.goto(process.argv[2]);
        await page.waitForFunction(() => document.querySelector('#output').value.includes('Browser first frame completed'), {timeout: 60000});
        await page.screenshot({path: process.argv[3] + '-title.png'});
        await page.locator('#canvas').focus();
        await page.keyboard.press('Enter', {delay: 250});
        await page.waitForFunction(() => document.querySelector('#output').value.includes('GameTask: Game setup complete'));
        await page.waitForTimeout(1000);
        await page.screenshot({path: process.argv[3] + '-gameplay.png'});
        const graphics = await page.evaluate(() => {
            const canvas = document.querySelector('#canvas');
            const gl = canvas.getContext('webgl2') || canvas.getContext('webgl');
            return {error: gl.getError(), contextLost: gl.isContextLost()};
        });
        fs.writeFileSync(process.argv[3] + '.json', JSON.stringify({browser: browser.version(), errors, graphics, logs}, null, 2));
        if (errors.length || graphics.error || graphics.contextLost) throw new Error('Browser graphics errors');
    } finally { await browser.close(); }
})().catch(e => { console.error(e); process.exitCode = 1; });
