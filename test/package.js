// node test/package.js <tarball of npm pack>
// Installs the package in a clean directory, as a user does, and checks its public entry point: the binary shipped for
// this platform is the one loaded, with its new methods, and it talks to an S7 server.
const assert = require('assert');
const fs = require('fs');
const os = require('os');
const path = require('path');
const { execSync } = require('child_process');
const { createRequire } = require('module');
const { name } = require('../package.json');
const { startServer } = require('./s7Server');

const tarball = path.resolve(process.argv[2]);
const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'napi-snap7-'));

async function main() {
  fs.writeFileSync(path.join(dir, 'package.json'), '{ "private": true }');
  execSync(`npm install --no-audit --no-fund "${tarball}"`, { cwd: dir, stdio: 'inherit' });
  const installed = path.join(dir, 'node_modules', name);
  assert.ok(!fs.existsSync(path.join(installed, 'build')), 'compiled at install: no usable binary in the package');
  assert.ok(fs.existsSync(path.join(installed, 'prebuilds', `${process.platform}-${process.arch}`)));

  const snap7 = createRequire(path.join(dir, 'index.js'))(name);
  const server = await startServer();
  const client = new snap7.S7Client();
  assert.strictEqual(client.SetParam(client.RemotePort, server.port), true);
  assert.strictEqual(client.GetParam(client.RemotePort), server.port);
  assert.strictEqual(client.Connected(), false);
  const err = await new Promise((resolve) => client.ConnectTo('127.0.0.1', 0, 1, resolve));
  assert.strictEqual(err, undefined);
  assert.strictEqual(client.Connected(), true);
  const data = Buffer.from([0, 1, 2, 3, 4]).subarray(1);
  assert.strictEqual(await client.WriteArea(client.S7AreaDB, 1, 0, 2, client.S7WLInt, data), 0);
  assert.deepStrictEqual(client.ReadAreaSync(client.S7AreaDB, 1, 0, 1, client.S7WLDInt), data);
  assert.strictEqual(client.GetLastError(), 0);
  assert.strictEqual(client.Disconnect(), 0);
  await server.stop();
  console.log(`${path.basename(tarball)}: OK on ${process.platform}-${process.arch}, Node.js ${process.version}`);
}

main().catch((err) => {
  console.error(err);
  process.exitCode = 1;
});
