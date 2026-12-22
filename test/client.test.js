// npm test: the public entry point against test/s7Server.js. Node.js 16.17 or later (node:test).
const assert = require('assert');
const test = require('node:test');
const v8 = require('v8');
const vm = require('vm');
const snap7 = require('..');
const { startServer } = require('./s7Server');

const JOB_PENDING = 0x00300000;
const INVALID_PARAMS = 0x00200000;
const INVALID_WORD_LEN = 0x00500000;
const BUFFER_TOO_SMALL = 0x02200000;

const HOST = '127.0.0.1';

v8.setFlagsFromString('--expose-gc');
const gc = vm.runInNewContext('gc');

const sleep = (ms) => new Promise((resolve) => setTimeout(resolve, ms));

async function until(condition, what) {
  for (let i = 0; i < 200; i++) {
    if (await condition()) return;
    await sleep(10);
  }
  assert.fail(`never reached: ${what}`);
}

function newClient(server) {
  const client = new snap7.S7Client();
  assert.strictEqual(client.SetParam(client.RemotePort, server.port), true);
  return client;
}

const connect = (client) => new Promise((resolve) => client.ConnectTo(HOST, 0, 1, resolve));

async function withServer(options, run) {
  const server = await startServer(options);
  try {
    await run(server);
  } finally {
    await server.stop();
  }
}

// the three forms of a read and of a write, with the same result: { code, data }
const reads = {
  sync: async (client, ...args) => {
    try {
      return { code: 0, data: client.ReadAreaSync(...args) };
    } catch (err) {
      return { code: err.message };
    }
  },
  callback: (client, ...args) =>
    new Promise((resolve) => client.ReadArea(...args, (err, data) => resolve({ code: err || 0, data }))),
  promise: (client, ...args) => client.ReadArea(...args).then((data) => ({ code: 0, data }), (code) => ({ code })),
};
const writes = {
  sync: async (client, ...args) => client.WriteAreaSync(...args),
  callback: (client, ...args) => new Promise((resolve) => client.WriteArea(...args, resolve)),
  promise: (client, ...args) => client.WriteArea(...args).catch((err) => err.message),
};
const dbReads = {
  sync: async (client, ...args) => {
    try {
      return { code: 0, data: client.DBReadSync(...args) };
    } catch (err) {
      return { code: err.message };
    }
  },
  callback: (client, ...args) =>
    new Promise((resolve) => client.DBRead(...args, (err, data) => resolve({ code: err || 0, data }))),
  promise: (client, ...args) => client.DBRead(...args).then((data) => ({ code: 0, data }), (code) => ({ code })),
};
const dbWrites = {
  sync: async (client, ...args) => client.DBWriteSync(...args),
  callback: (client, ...args) => new Promise((resolve) => client.DBWrite(...args, resolve)),
  promise: (client, ...args) => client.DBWrite(...args).catch((err) => err.message),
};

// a refused call: the error code by callback and by synchronous write, its text otherwise (reads by promise: the code)
function assertRefused(client, result, code, form) {
  assert.ok(result === code || result === client.ErrorText(code), `${form}: ${result} instead of ${code}`);
}

test('connection: callback, and synchronous overloads with a numeric code', () => withServer({}, async (server) => {
  const client = newClient(server);
  assert.strictEqual(await connect(client), undefined);
  assert.strictEqual(client.Connected(), true);
  assert.strictEqual(client.Disconnect(), 0);
  assert.strictEqual(client.Connected(), false);

  assert.strictEqual(client.ConnectTo(HOST, 0, 1), 0);
  assert.strictEqual(client.GetConnected(), true);
  client.Disconnect();
  assert.strictEqual(client.Connect(), 0); // the address given before
  client.Disconnect();
  assert.strictEqual(await new Promise((resolve) => client.Connect(resolve)), undefined);
  client.Disconnect();

  await server.stop();
  const refused = client.ConnectTo(HOST, 0, 1);
  assert.strictEqual(typeof refused, 'number');
  assert.notStrictEqual(refused, 0);
}));

test('GetLastError() gives the numeric code of the last read or write', () => withServer({}, async (server) => {
  const client = newClient(server);
  await connect(client);
  assert.strictEqual(client.GetLastError(), 0);
  const code = await client.ReadArea(client.S7AreaDB, 1, 0, 2, client.S7WLBit).catch((err) => err); // one bit at most
  assert.strictEqual(typeof code, 'number');
  assert.strictEqual(client.GetLastError(), code);
  await client.DBRead(1, 0, 1);
  assert.strictEqual(client.GetLastError(), 0);
  client.Disconnect();
}));

test('connection timeout: the event loop keeps running, Connected() can be polled', () =>
  withServer({ silent: true }, async (server) => {
    const client = newClient(server);
    client.SetParam(client.RecvTimeout, 500);
    let ticks = 0;
    const timer = setInterval(() => {
      ticks++;
      assert.strictEqual(client.Connected(), false);
    }, 20);
    const started = Date.now();
    const err = await connect(client);
    clearInterval(timer);
    assert.ok(err > 0);
    assert.ok(Date.now() - started >= 400, `${Date.now() - started} ms`);
    assert.ok(ticks >= 5, `${ticks} timer ticks during the timeout`);
  }));

test('Disconnect() during a pending connection: runs after it, nothing stays open', () =>
  withServer({}, async (server) => {
    for (let i = 0; i < 20; i++) {
      const client = newClient(server);
      const connected = connect(client);
      assert.strictEqual(client.Disconnect(), 0);
      assert.strictEqual(await connected, undefined);
      await until(() => !client.Connected(), 'disconnected');
    }
    await until(async () => (await server.state()).open === 0, 'connections closed');
  }));

test('Disconnect() during a pending read: the read ends first', () => withServer({}, async (server) => {
  const client = newClient(server);
  await connect(client);
  await server.hold(true);
  const read = client.ReadArea(client.S7AreaDB, 1, 0, 10, client.S7WLByte);
  await until(async () => (await server.state()).held === 1, 'read received');
  assert.strictEqual(client.Disconnect(), 0);
  assert.strictEqual(client.Connected(), true); // not yet
  await server.hold(false);
  assert.strictEqual((await read).length, 10);
  await until(() => !client.Connected(), 'disconnected');
  await until(async () => (await server.state()).open === 0, 'connection closed');
  assert.deepStrictEqual((await server.state()).jobs, ['read', 'close']);
}));

test('calls during a pending job: busy, without waiting', () => withServer({}, async (server) => {
  const client = newClient(server);
  await connect(client);
  const recvTimeout = client.GetParam(client.RecvTimeout);
  await server.hold(true);
  const read = client.ReadArea(client.S7AreaDB, 1, 0, 10, client.S7WLByte);
  const started = Date.now();
  assert.strictEqual(client.SetParam(client.RecvTimeout, 1), false);
  assert.strictEqual(client.GetParam(client.RecvTimeout), false);
  assert.strictEqual(client.SetConnectionType(client.CONNTYPE_OP), JOB_PENDING);
  assert.strictEqual(client.SetConnectionParams(HOST, 0x100, 0x101), JOB_PENDING);
  assert.strictEqual(client.Connect(), JOB_PENDING);
  assert.strictEqual(client.ConnectTo(HOST, 0, 1), JOB_PENDING);
  assert.strictEqual(client.WriteAreaSync(client.S7AreaDB, 1, 0, 1, client.S7WLByte, Buffer.alloc(1)), JOB_PENDING);
  assert.strictEqual(client.DBWriteSync(1, 0, 1, Buffer.alloc(1)), JOB_PENDING);
  assert.throws(() => client.ReadAreaSync(client.S7AreaDB, 1, 0, 1, client.S7WLByte), /Job pending/);
  assert.throws(() => client.DBReadSync(1, 0, 1), /Job pending/);
  assert.strictEqual(client.Connected(), true);
  assert.strictEqual(client.GetLastError(), 0);
  assert.strictEqual(typeof client.ExecTime(), 'number');
  assert.ok(Date.now() - started < 500);
  await server.hold(false);
  await read;
  assert.strictEqual(client.GetParam(client.RecvTimeout), recvTimeout);
  assert.strictEqual(client.SetParam(client.RecvTimeout, 1000), true);
  client.Disconnect();
}));

test('asynchronous calls run in the order of the calls', () => withServer({}, async (server) => {
  const client = newClient(server);
  const order = [];
  const results = [];
  results.push(connect(client).then(() => order.push('connect')));
  for (let i = 0; i < 20; i++) {
    const value = Buffer.from([i + 1]);
    results.push(client.WriteArea(client.S7AreaDB, 1, 500, 1, client.S7WLByte, value).then(() => order.push(`w${i}`)));
    results.push(client.DBRead(1, 500, 1).then((data) => {
      assert.strictEqual(data[0], i + 1);
      order.push(`r${i}`);
    }));
  }
  client.Disconnect();
  await Promise.all(results);
  const expected = ['connect'];
  for (let i = 0; i < 20; i++) expected.push(`w${i}`, `r${i}`);
  assert.deepStrictEqual(order, expected);
  await until(() => !client.Connected(), 'disconnected');
}));

test('synchronous calls work inside the callback of the last job', () => withServer({}, async (server) => {
  const client = newClient(server);
  await new Promise((resolve, reject) => client.ConnectTo(HOST, 0, 1, () => {
    try {
      assert.strictEqual(client.DBReadSync(1, 0, 4).length, 4);
      resolve();
    } catch (err) {
      reject(err);
    }
  }));
  client.Disconnect();
}));

// a promise and its node-style callback, made apart: the callback must not hold the client
function deferred() {
  let callback;
  const promise = new Promise((resolve, reject) => {
    callback = (err, data) => (err ? reject(new Error(String(err))) : resolve(data));
  });
  return { promise, callback };
}

test('a client collected with pending jobs: callbacks and promises still complete', () =>
  withServer({}, async (server) => {
    await server.hold(true);
    const reads = [];
    const others = [];
    const refs = [];
    const start = () => {
      const byCallback = deferred();
      const reader = newClient(server);
      assert.strictEqual(reader.ConnectTo(HOST, 0, 1), 0);
      reads.push(reader.ReadArea(reader.S7AreaDB, 1, 0, 100, reader.S7WLByte), byCallback.promise);
      reader.DBRead(1, 0, 100, byCallback.callback);
      others.push(reader.DBWrite(2, 1000, 4, Buffer.alloc(4)));

      const connection = deferred();
      const connecting = newClient(server);
      connecting.ConnectTo(HOST, 0, 1, connection.callback);
      others.push(connection.promise);
      refs.push(new WeakRef(reader), new WeakRef(connecting));
    };
    for (let i = 0; i < 10; i++) start();
    await until(() => {
      gc();
      return refs.every((ref) => ref.deref() === undefined);
    }, 'clients collected');
    await sleep(50); // finalizers
    await server.hold(false);
    for (const data of await Promise.all(reads)) assert.strictEqual(data.length, 100);
    await Promise.all(others);
    // each native client goes with its last job
    await until(async () => (await server.state()).open === 0, 'native clients released');
  }));

test('read lengths: every word type, every form', () => withServer({}, async (server) => {
  const client = newClient(server);
  await connect(client);
  const widths = {
    S7WLByte: 1, S7WLChar: 1, S7WLWord: 2, S7WLInt: 2, S7WLDWord: 4, S7WLDInt: 4, S7WLReal: 4, S7WLCounter: 2, S7WLTimer: 2,
  };
  for (const [name, width] of Object.entries(widths)) {
    // several PDUs, but for the counters and timers: their address is a number, not a byte
    const amount = name === 'S7WLCounter' || name === 'S7WLTimer' ? 100 : 300;
    for (const form of Object.keys(reads)) {
      const { code, data } = await reads[form](client, client.S7AreaDB, 1, 0, amount, client[name]);
      assert.strictEqual(code, 0, `${name} ${form}`);
      assert.strictEqual(data.length, amount * width, `${name} ${form}`);
      assert.ok(data.every((byte, i) => byte === i % 251), `${name} ${form}`);
    }
  }
  const bit = await reads.promise(client, client.S7AreaDB, 1, 8, 1, client.S7WLBit);
  assert.strictEqual(bit.data.length, 1);
  client.Disconnect();
}));

test('writes: byte for byte from a view inside its ArrayBuffer, every form', () => withServer({}, async (server) => {
  const client = newClient(server);
  await connect(client);
  const memory = Buffer.from(Array.from({ length: 1000 }, (_, i) => (i * 7) % 256));
  let start = 0;
  for (const [name, width] of Object.entries({ S7WLByte: 1, S7WLChar: 1, S7WLInt: 2, S7WLDInt: 4, S7WLReal: 4 })) {
    for (const form of Object.keys(writes)) {
      const view = memory.subarray(13, 13 + 200 * width);
      assert.notStrictEqual(view.byteOffset, 0);
      const written = writes[form](client, client.S7AreaDB, 1, start, 200, client[name], view);
      assert.strictEqual(await written, 0, `${name} ${form}`);
      assert.deepStrictEqual((await dbReads[form](client, 1, start, view.length)).data, view, `${name} ${form}`);
      start += view.length + 3;
    }
  }
  for (const form of Object.keys(dbWrites)) {
    const view = new Uint8Array(memory.buffer, memory.byteOffset + 5, 50);
    assert.strictEqual(await dbWrites[form](client, 1, start, 50, view), 0, form);
    assert.deepStrictEqual((await dbReads[form](client, 1, start, 50)).data, Buffer.from(view), form);
    start += 60;
  }
  // the bytes of the call, even if the buffer changes before the write
  const changed = Buffer.from([1, 2, 3, 4]);
  const written = client.DBWrite(1, start, 4, changed);
  changed.fill(0xff);
  await written;
  assert.deepStrictEqual(client.DBReadSync(1, start, 4), Buffer.from([1, 2, 3, 4]));
  client.Disconnect();
}));

test('invalid sizes are refused before reaching the PLC, every form', () => withServer({}, async (server) => {
  const client = newClient(server);
  await connect(client);
  const db = client.S7AreaDB;
  for (const form of Object.keys(writes)) {
    const refused = async (result, code) => assertRefused(client, await result, code, form);
    await refused(writes[form](client, db, 1, 0, 64, client.S7WLByte, Buffer.alloc(2)), BUFFER_TOO_SMALL);
    await refused(writes[form](client, db, 1, 0, 2, client.S7WLInt, Buffer.alloc(3)), BUFFER_TOO_SMALL);
    await refused(writes[form](client, db, 1, 0, 1, client.S7WLDInt, Buffer.alloc(100).subarray(97)), BUFFER_TOO_SMALL);
    await refused(writes[form](client, db, 1, 0, 1, client.S7WLByte, Buffer.alloc(0)), BUFFER_TOO_SMALL);
    await refused(dbWrites[form](client, 1, 0, 3, Buffer.alloc(2)), BUFFER_TOO_SMALL);
    await refused(writes[form](client, db, 1, 0, 1, 99, Buffer.alloc(8)), INVALID_WORD_LEN);
    await refused(reads[form](client, db, 1, 0, 1, 99).then((r) => r.code), INVALID_WORD_LEN);
    for (const amount of [0, -1, 0x7fffffff]) {
      await refused(writes[form](client, db, 1, 0, amount, client.S7WLWord, Buffer.alloc(8)), INVALID_PARAMS);
      await refused(dbWrites[form](client, 1, 0, amount, Buffer.alloc(8)), INVALID_PARAMS);
      await refused(reads[form](client, db, 1, 0, amount, client.S7WLDInt).then((r) => r.code), INVALID_PARAMS);
      await refused(dbReads[form](client, 1, 0, amount).then((r) => r.code), INVALID_PARAMS);
    }
  }
  assert.deepStrictEqual((await server.state()).jobs, []);
  assert.strictEqual(client.Connected(), true);
  client.Disconnect();
}));

test('wrong argument types throw, and nothing is sent', () => withServer({}, async (server) => {
  const client = newClient(server);
  await connect(client);
  for (const data of [undefined, null, 'text', 12, {}, [1, 2]]) {
    assert.throws(() => client.WriteArea(client.S7AreaDB, 1, 0, 1, client.S7WLByte, data), TypeError);
    assert.throws(() => client.WriteAreaSync(client.S7AreaDB, 1, 0, 1, client.S7WLByte, data), TypeError);
    assert.throws(() => client.DBWrite(1, 0, 1, data), TypeError);
    assert.throws(() => client.DBWriteSync(1, 0, 1, data), TypeError);
  }
  assert.throws(() => client.ReadArea(client.S7AreaDB, 1, 0, '1', client.S7WLByte), TypeError);
  assert.throws(() => client.ReadAreaSync(client.S7AreaDB, 1), TypeError);
  assert.throws(() => client.DBRead(1, 0), TypeError);
  assert.throws(() => client.DBReadSync('1', 0, 1), TypeError);
  assert.deepStrictEqual((await server.state()).jobs, []);
  client.Disconnect();
}));
