// Minimal S7 server for the tests: ISO connection, PDU negotiation, read and write of one memory per area.
// It runs in a worker thread, so that it answers while a synchronous call holds the main thread.
// hold(true) keeps the answers to reads and writes until hold(false): a call stays pending as long as needed.
const net = require('net');
const { Worker, isMainThread, parentPort, workerData } = require('worker_threads');

const COUNTER = 0x1c;
const TIMER = 0x1d;
const WORD_SIZES = { 1: 1, 2: 1, 3: 1, 4: 2, 5: 2, 6: 4, 7: 4, 8: 4, [COUNTER]: 2, [TIMER]: 2 };

function serve({ silent }) {
  const areas = new Map();
  const sockets = new Set();
  const jobs = [];
  let held = null;

  const memory = (area) => {
    if (!areas.has(area)) areas.set(area, Buffer.from(Array.from({ length: 65536 }, (_, i) => i % 251)));
    return areas.get(area);
  };

  const packet = (cotp, payload) => {
    const head = Buffer.from([3, 0, 0, 0]);
    head.writeUInt16BE(4 + cotp.length + payload.length, 2);
    return Buffer.concat([head, cotp, payload]);
  };

  const answer = (request, params, data) => {
    const head = Buffer.alloc(12);
    head[0] = 0x32;
    head[1] = 3;
    request.copy(head, 4, 4, 6); // sequence
    head.writeUInt16BE(params.length, 6);
    head.writeUInt16BE(data.length, 8);
    return packet(Buffer.from([2, 0xf0, 0x80]), Buffer.concat([head, params, data]));
  };

  const onPacket = (socket, cotp, s7) => {
    if (cotp[1] === 0xe0) { // connection request -> connection confirm
      if (silent) return;
      const confirm = Buffer.from(cotp);
      confirm[1] = 0xd0;
      socket.write(packet(confirm, Buffer.alloc(0)));
      return;
    }
    const params = s7.subarray(10, 10 + s7.readUInt16BE(6));
    if (params[0] === 0xf0) { // PDU negotiation
      socket.write(answer(s7, params, Buffer.alloc(0)));
      return;
    }
    const wordLen = params[5];
    const size = params.readUInt16BE(6) * WORD_SIZES[wordLen];
    const address = params.readUIntBE(11, 3);
    const start = wordLen === COUNTER || wordLen === TIMER ? address * 2 : address >> 3;
    const area = memory(params[10]);
    let data;
    if (params[0] === 4) {
      jobs.push('read');
      data = Buffer.concat([Buffer.from([0xff, 4, 0, 0]), area.subarray(start, start + size)]);
      data.writeUInt16BE(size * 8, 2);
    } else {
      jobs.push('write');
      s7.copy(area, start, 10 + params.length + 4, 10 + params.length + 4 + size);
      data = Buffer.from([0xff]);
    }
    const send = () => socket.write(answer(s7, Buffer.from([params[0], 1]), data));
    if (held) held.push(send);
    else send();
  };

  const server = net.createServer((socket) => {
    let input = Buffer.alloc(0);
    sockets.add(socket);
    socket.setNoDelay(true);
    socket.on('error', () => {});
    socket.on('close', () => {
      sockets.delete(socket);
      jobs.push('close');
    });
    socket.on('data', (chunk) => {
      input = Buffer.concat([input, chunk]);
      while (input.length >= 4 && input.length >= input.readUInt16BE(2)) {
        const length = input.readUInt16BE(2);
        const cotpEnd = 5 + input[4];
        onPacket(socket, input.subarray(4, cotpEnd), input.subarray(cotpEnd, length));
        input = input.subarray(length);
      }
    });
  });
  server.listen(0, '127.0.0.1', () => parentPort.postMessage(server.address().port));

  parentPort.on('message', ({ id, hold }) => {
    if (hold === true) held = held || [];
    if (hold === false && held) {
      const sends = held;
      held = null;
      sends.forEach((send) => send());
    }
    parentPort.postMessage({ id, jobs: [...jobs], open: sockets.size, held: held ? held.length : 0 });
  });
}

async function startServer(options = {}) {
  const worker = new Worker(__filename, { workerData: options });
  const port = await new Promise((resolve, reject) => {
    worker.once('message', resolve);
    worker.once('error', reject);
  });
  const waiting = new Map();
  let lastId = 0;
  worker.on('message', (message) => {
    waiting.get(message.id)(message);
    waiting.delete(message.id);
  });
  const ask = (request) => new Promise((resolve) => {
    waiting.set(++lastId, resolve);
    worker.postMessage({ ...request, id: lastId });
  });
  return {
    port,
    state: () => ask({}), // { jobs: what was received, in order, open: connections, held: answers kept }
    hold: (hold) => ask({ hold }),
    stop: () => worker.terminate(),
  };
}

if (isMainThread) module.exports = { startServer };
else serve(workerData);
