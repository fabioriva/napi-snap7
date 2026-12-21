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
callback they stay synchronous and return the result code.

```js
client.ConnectTo('192.168.0.1', 0, 1, (err) => {
  if (err) return console.log(client.ErrorText(err));
  console.log('connected', client.Connected());
});
```

### Parameters and constants

`SetParam(paramNumber, value)` and `GetParam(paramNumber)`, as in node-snap7, for `RemotePort`, `PingTimeout`,
`SendTimeout`, `RecvTimeout`, `SrcRef`, `DstRef`, `SrcTSap` and `PDURequest`. The constants of node-snap7 are on the
instances: `client.S7AreaDB`, `client.S7WLWord`, `client.CONNTYPE_BASIC`, `client.RemotePort`...

```js
client.SetParam(client.RemotePort, 1102);
client.SetParam(client.PingTimeout, 500);
```

## Acknowledgements

Davide Nardella for creating Snap7 and Mathias Küsel for creating node-snap7

## License

MIT
