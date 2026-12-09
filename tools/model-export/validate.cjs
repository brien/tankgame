const fs = require('node:fs');
const path = require('node:path');
const validator = require('gltf-validator');
(async () => {
    const root = path.resolve(__dirname, '../..');
    const directory = path.resolve(process.argv[2] || path.join(root, 'runtime/models'));
    const reports = {};
    for (const name of Object.keys(JSON.parse(fs.readFileSync(path.join(directory, 'manifest.json'))).assets).sort()) {
        const report = await validator.validateBytes(new Uint8Array(fs.readFileSync(path.join(directory, name))), {uri: name, maxIssues: 10000});
        delete report.validatedAt;
        reports[name] = report;
        console.log(name, 'errors:', report.issues.numErrors, 'warnings:', report.issues.numWarnings);
        if (report.issues.numErrors || report.issues.numWarnings) process.exitCode = 1;
    }
    fs.writeFileSync(path.join(root, 'documentation/glb-migration-phase-2/validator.json'), JSON.stringify({version: validator.version(), reports}, null, 2)+'\n');
})().catch(error => { console.error(error); process.exitCode = 1; });
