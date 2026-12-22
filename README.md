# napi-snap7

[![Build status](https://ci.appveyor.com/api/projects/status/github/fabioriva/napi-snap7?svg=true)](https://ci.appveyor.com/project/fabioriva/napi-snap7/branch/master)

Asyncronous, non-blocking [Snap7](http://snap7.sourceforge.net) bindings for Node.js

```
npm install napi-snap7
```

## About Snap7

Snap7 is an open source, 32/64 bit, multi-platform Ethernet communication suite for interfacing natively with **Siemens S7 PLCs** (See [compatibility](http://snap7.sourceforge.net/snap7_client.html#target_compatibility)).

## Motivation

I have been using the [node-snap7](https://github.com/mathiask88/node-snap7) module since the first releases.  
So this writing was inspired by the great work done previously by the author of the node-snap7 module.  
As a member of the open source community I decided to contribute writing my own addon using the modern [node-addon-api](https://github.com/nodejs/node-addon-api) module.  
node-addon-api is based on [Node-API](https://nodejs.org/api/n-api.html) and supports using different Node-API versions.

## Features

All the I/O functions in the module have synchronous, callback, and promise-based forms, and are accessible using both CommonJS syntax and ES6 Modules (ESM).

Prebuilt binaries shipped with [prebuildify](https://github.com/prebuild/prebuildify).

### Connection

`Connect([callback])` and `ConnectTo(address, rack, slot[, callback])` run on the thread pool when given a callback,
as the I/O functions, so that the event loop keeps running while the PLC does not answer (up to the ping timeout for
an unreachable host). The callback gets the error code, or nothing once connected, as in node-snap7. Without a
callback they stay synchronous and return the result code (0 once connected).

```js
client.ConnectTo('192.168.0.1', 0, 1, (err) => {
  if (err) return console.log(client.ErrorText(err));
  console.log('connected', client.Connected());
});
```

### Calls that overlap

Each client runs its asynchronous calls (callback or promise) one at a time, in the order of the calls. A call made
while one of them is pending never waits on the event loop:

| Call | While an asynchronous call is pending |
| --- | --- |
| asynchronous calls | run after it |
| `Disconnect()` | accepted (returns 0), runs after the pending calls; poll `Connected()` to know when it is done |
| `Connected()`, `GetConnected()`, `GetLastError()`, `ExecTime()` | answer the state before the running call |
| `Connect()`, `ConnectTo()`, `SetConnectionParams()`, `SetConnectionType()`, `WriteAreaSync()`, `DBWriteSync()` | do nothing, return `0x00300000` (`CLI : Job pending`) |
| `ReadAreaSync()`, `DBReadSync()` | throw `CLI : Job pending` |
| `SetParam()`, `GetParam()` | do nothing, return `false` |

A client can be dropped while its calls are pending: they still complete.

### Sizes

A read or a write whose size is not valid is refused before reaching the PLC, with the error of snap7 and in the way of
the other errors of the function (code, exception, callback or rejection):

- `0x00500000`, unknown word length;
- `0x00200000`, amount lower than 1, or more than the 2 MB that an S7 address can reach;
- `0x02200000`, the buffer to write is shorter than the amount asked for.

### Parameters and constants

`SetParam(paramNumber, value)` and `GetParam(paramNumber)`, as in node-snap7, for `RemotePort`, `PingTimeout`,
`SendTimeout`, `RecvTimeout`, `SrcRef`, `DstRef`, `SrcTSap` and `PDURequest`. The constants of node-snap7 are on the
instances: `client.S7AreaDB`, `client.S7WLWord`, `client.CONNTYPE_BASIC`, `client.RemotePort`...

```js
client.SetParam(client.RemotePort, 1102);
client.SetParam(client.PingTimeout, 500);
```

## Tests

`npm run build && npm test`, with Node.js 16.17 or later: no PLC needed, the tests come with a small S7 server.
`npm pack && node test/package.js napi-snap7-*.tgz` installs the package in a clean directory and checks it.

## Acknowledgements

Davide Nardella for creating Snap7 and Mathias Küsel for creating node-snap7

## License

MIT
