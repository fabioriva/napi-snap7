#ifndef PROMISE_H
#define PROMISE_H

#include <string>
#include <vector>

using namespace Napi;

class ReadAreaPromiseWorker : public AsyncWorker
{
public:
    ReadAreaPromiseWorker(Napi::Env &env, TS7Client *Client, int Area, int DBNumber, int Start, int Amount, int WordLen, int WordSize)
        : AsyncWorker(env),
          Client(Client),
          Area(Area),
          DBNumber(DBNumber),
          Start(Start),
          Amount(Amount),
          WordLen(WordLen),
          WordSize(WordSize),
          deferred(Promise::Deferred::New(env)) {}

    ~ReadAreaPromiseWorker() {}

    void Execute()
    {
        dataLength = Amount * WordSize;
        data.resize(dataLength);

        Client->mutex.lock();

        res = Client->ReadArea(Area, DBNumber, Start, Amount, WordLen, data.data());

        Client->mutex.unlock();

        if (res != 0)
        {
            AsyncWorker::SetError("Eroor");
        }
    }

    void OnOK()
    {
        deferred.Resolve(Buffer<uint8_t>::Copy(Env(), data.data(), dataLength));
    }

    void OnError(Error const &error)
    {
        // deferred.Reject(error.Value());
        deferred.Reject(Number::New(Env(), res));
    }

    Promise GetPromise() { return deferred.Promise(); }

private:
    TS7Client *Client;
    int Area;
    int DBNumber;
    int Start;
    int Amount;
    int WordLen;
    int WordSize;
    int res;
    std::vector<uint8_t> data; // owned by the worker, copied into the Buffer given to JavaScript
    size_t dataLength;

    Promise::Deferred deferred;
};

class WriteAreaPromiseWorker : public AsyncWorker
{
public:
    WriteAreaPromiseWorker(Napi::Env &env, TS7Client *Client, int Area, int DBNumber, int Start, int Amount, int WordLen, uint8_t *Buffer, size_t Length)
        : AsyncWorker(env),
          Client(Client),
          Area(Area),
          DBNumber(DBNumber),
          Start(Start),
          Amount(Amount),
          WordLen(WordLen),
          Data(Buffer, Buffer + Length),
          deferred(Promise::Deferred::New(env)) {}

    ~WriteAreaPromiseWorker() {}

    void Execute()
    {
        Client->mutex.lock();

        res = Client->WriteArea(Area, DBNumber, Start, Amount, WordLen, Data.data());

        Client->mutex.unlock();

        if (res != 0)
        {
            AsyncWorker::SetError("Error!");
        }
    }

    void OnOK()
    {
        deferred.Resolve(Number::New(Env(), res));
    }

    void OnError(Error const &error)
    {
        deferred.Reject(error.Value());
    }

    Promise GetPromise() { return deferred.Promise(); }

private:
    TS7Client *Client;
    int Area;
    int DBNumber;
    int Start;
    int Amount;
    int WordLen;
    int WordSize;
    int res;
    std::vector<uint8_t> Data; // copy of the JavaScript buffer: the worker thread never reads JavaScript memory

    Promise::Deferred deferred;
};

class DBReadPromiseWorker : public AsyncWorker
{
public:
    DBReadPromiseWorker(Napi::Env &env, TS7Client *Client, int DBNumber, int Start, int WordSize)
        : AsyncWorker(env),
          Client(Client),
          DBNumber(DBNumber),
          Start(Start),
          WordSize(WordSize),
          deferred(Promise::Deferred::New(env)) {}

    ~DBReadPromiseWorker() {}

    void Execute()
    {
        dataLength = 1 * WordSize;
        data.resize(dataLength);

        Client->mutex.lock();

        res = Client->DBRead(DBNumber, Start, WordSize, data.data());

        Client->mutex.unlock();

        if (res != 0)
        {
            AsyncWorker::SetError("Eroor");
        }
    }

    void OnOK()
    {
        deferred.Resolve(Buffer<uint8_t>::Copy(Env(), data.data(), dataLength));
    }

    void OnError(Error const &error)
    {
        // deferred.Reject(error.Value());
        deferred.Reject(Number::New(Env(), res));
    }

    Promise GetPromise() { return deferred.Promise(); }

private:
    TS7Client *Client;
    int DBNumber;
    int Start;
    int WordSize;
    int res;
    std::vector<uint8_t> data; // owned by the worker, copied into the Buffer given to JavaScript
    size_t dataLength;

    Promise::Deferred deferred;
};

class DBWritePromiseWorker : public AsyncWorker
{
public:
    DBWritePromiseWorker(Napi::Env &env, TS7Client *Client, int DBNumber, int Start, int WordSize, uint8_t *Buffer, size_t Length)
        : AsyncWorker(env),
          Client(Client),
          DBNumber(DBNumber),
          Start(Start),
          WordSize(WordSize),
          Data(Buffer, Buffer + Length),
          deferred(Promise::Deferred::New(env)) {}

    ~DBWritePromiseWorker() {}

    void Execute()
    {
        Client->mutex.lock();

        res = Client->DBWrite(DBNumber, Start, WordSize, Data.data());

        Client->mutex.unlock();

        if (res != 0)
        {
            AsyncWorker::SetError("Error!");
        }
    }

    void OnOK()
    {
        deferred.Resolve(Number::New(Env(), res));
    }

    void OnError(Error const &error)
    {
        deferred.Reject(error.Value());
    }

    Promise GetPromise() { return deferred.Promise(); }

private:
    TS7Client *Client;
    int DBNumber;
    int Start;
    int WordSize;
    int res;
    std::vector<uint8_t> Data; // copy of the JavaScript buffer: the worker thread never reads JavaScript memory

    Promise::Deferred deferred;
};
#endif
