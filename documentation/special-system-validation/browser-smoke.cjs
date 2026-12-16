// Run with Electron while serving runtime/ on port 8766.
const {app, BrowserWindow} = require('electron');
const fs = require('fs');
const path = require('path');
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));
app.setPath('userData', '/tmp/tankgame-special-browser-profile');
const coop = process.env.TANKGAME_SMOKE_COOP === '1';
const prefix = coop ? 'coop-' : '';
const report = {errors: [], screenshots: [], console: []};
app.whenReady().then(async () => {
    const win = new BrowserWindow({width: 1280, height: 900, webPreferences: {backgroundThrottling: false}});
    const wc = win.webContents;
    wc.on('console-message', (event, ...args) => { report.console.push(event.message || args[1] || JSON.stringify(args)); fs.writeFileSync('/tmp/special-browser-console.json', JSON.stringify(report.console)); });
    wc.on('render-process-gone', (_event, details) => report.errors.push(JSON.stringify(details)));
    const evaluate = js => wc.executeJavaScript(js);
    const watchdog = setTimeout(() => app.exit(2), 55000);
    async function key(keyCode) {
        wc.sendInputEvent({type:'keyDown',keyCode}); await sleep(100);
        wc.sendInputEvent({type:'keyUp',keyCode}); await sleep(300);
    }
    async function capture(label) {
        const state = await evaluate(`(() => {const g=document.querySelector('#canvas').getContext('webgl'); return {error:g.getError(),lost:g.isContextLost()};})()`);
        if(state.error || state.lost) throw Error('WebGL failure '+JSON.stringify(state));
        fs.writeFileSync(path.join(__dirname,prefix+label+'.png'),(await wc.capturePage()).toPNG());
        report.screenshots.push(label);
    }
    try {
        await wc.session.clearCache();
        await win.loadURL('http://127.0.0.1:8766/tankgame-linux.html');
        let ready = false;
        for (let i=0;i<300;++i) {
            ready = await evaluate("typeof calledRun !== 'undefined' && calledRun && document.querySelector('#status').hidden");
            if(ready) break;
            await sleep(100);
        }
        if(!ready) throw Error('Game did not initialize');
        win.focus(); wc.focus();
        await evaluate("document.querySelector('#canvas').focus()");
        await key('I'); if(coop) await key('Right'); await key('Return'); await sleep(500);
        await capture('browser-charging');
        if(coop) { await sleep(13000); await capture('browser-timed-progress'); }
        await key('I'); await capture('browser-ready');
        const point=await evaluate(`(() => {const r=document.querySelector('#canvas').getBoundingClientRect();return {x:Math.round(r.x+r.width*.6),y:Math.round(r.y+r.height*.5)};})()`);
        wc.sendInputEvent({type:'mouseMove',...point});
        wc.sendInputEvent({type:'mouseDown',button:'right',clickCount:1,...point});
        await sleep(100); await capture('browser-activation');
        await sleep(700);
        wc.sendInputEvent({type:'mouseUp',button:'right',clickCount:1,...point});
        await capture('browser-recharging');
        win.setSize(801,601); await sleep(500); await capture('browser-small');
        report.output=await evaluate("document.querySelector('#output').value");
        report.configuration = await evaluate("JSON.parse(FS.readFile('/gameplay.json', {encoding:'utf8'})).schemaVersion");
        if(report.configuration !== 2 || /RuntimeError|memory access out of bounds/i.test(report.output))
            throw Error('Gameplay/configuration failed');
    } catch(e) {report.errors.push(e.stack); fs.writeFileSync(path.join(__dirname,'browser-failure.png'),(await wc.capturePage()).toPNG()); report.status=await evaluate("document.body.innerText"); report.output=await evaluate("document.querySelector('#output').value").catch(()=> '');}
    clearTimeout(watchdog);
    fs.writeFileSync(path.join(__dirname,prefix+'browser-smoke.json'),JSON.stringify(report,null,2));
    app.exit(report.errors.length?1:0);
});
