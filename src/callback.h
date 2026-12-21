#ifndef CALLBACK_H
#define CALLBACK_H

#include <string>
#include <vector>

using namespace Napi;

class ReadAreaCallbackWorker : public AsyncWorker
{
public:
    ReadAreaCallbackWorker(Function &callback, TS7Client *Client, int Area, int DBNumber, int Start, int Amount, int WordLen, int WordSize)
        : AsyncWorker(callback),
          Client(Client),
          Area(Area),
          DBNumber(DBNumber),
          Start(Start),
          Amount(Amount),
          WordLen(WordLen),
          WordSize(WordSize) {}

    ~ReadAreaCallbackWorker() {}

    void Execute()
    {
        dataLength = Amount * WordSize;
        data.resize(dataLength);

        Client->mutex.lock();

        res = Client->ReadArea(Area, DBNumber, Start, Amount, WordLen, data.data());

        Client->mutex.unlock();
    }

    void OnOK()
    {
        // HandleScope scope(Env());
        if (res == 0)
        {
            Callback().Call({Env().Undefined(), Buffer<uint8_t>::Copy(Env(), data.data(), dataLength)});
        }
        else
        {
            Callback().Call({Number::New(Env(), res)});
        }
    }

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
};

class WriteAreaCallbackWorker : public AsyncWorker
{
public:
    WriteAreaCallbackWorker(Function &callback, TS7Client *Client, int Area, int DBNumber, int Start, int Amount, int WordLen, uint8_t *Buffer, size_t Length)
        : AsyncWorker(callback),
          Client(Client),
          Area(Area),
          DBNumber(DBNumber),
          Start(Start),
          Amount(Amount),
          WordLen(WordLen),
          Data(Buffer, Buffer + Length) {}

    ~WriteAreaCallbackWorker() {}

    void Execute()
    {
        Client->mutex.lock();

        res = Client->WriteArea(Area, DBNumber, Start, Amount, WordLen, Data.data());

        Client->mutex.unlock();
    }

    void OnOK()
    {
        Callback().Call({Number::New(Env(), res)});
    }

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
};

class DBReadCallbackWorker : public AsyncWorker
{
public:
    DBReadCallbackWorker(Function &callback, TS7Client *Client, int DBNumber, int Start, int WordSize)
        : AsyncWorker(callback),
          Client(Client),
          DBNumber(DBNumber),
          Start(Start),
          WordSize(WordSize) {}

    ~DBReadCallbackWorker() {}

    void Execute()
    {
        dataLength = 1 * WordSize;
        data.resize(dataLength);

        Client->mutex.lock();

        res = Client->DBRead(DBNumber, Start, WordSize, data.data());

        Client->mutex.unlock();
    }

    void OnOK()
    {
        // HandleScope scope(Env());
        if (res == 0)
        {
            Callback().Call({Env().Undefined(), Buffer<uint8_t>::Copy(Env(), data.data(), dataLength)});
        }
        else
        {
            Callback().Call({Number::New(Env(), res)});
        }
    }

private:
    TS7Client *Client;
    int DBNumber;
    int Start;
    int WordSize;
    int res;
    std::vector<uint8_t> data; // owned by the worker, copied into the Buffer given to JavaScript
    size_t dataLength;
};

class DBWriteCallbackWorker : public AsyncWorker
{
public:
    DBWriteCallbackWorker(Function &callback, TS7Client *Client, int DBNumber, int Start, int WordSize, uint8_t *Buffer, size_t Length)
        : AsyncWorker(callback),
          Client(Client),
          DBNumber(DBNumber),
          Start(Start),
          WordSize(WordSize),
          Data(Buffer, Buffer + Length) {}

    ~DBWriteCallbackWorker() {}

    void Execute()
    {
        Client->mutex.lock();

        res = Client->DBWrite(DBNumber, Start, WordSize, Data.data());

        Client->mutex.unlock();
    }

    void OnOK()
    {
        Callback().Call({Number::New(Env(), res)});
    }

private:
    TS7Client *Client;
    int DBNumber;
    int Start;
    int WordSize;
    int res;
    std::vector<uint8_t> Data; // copy of the JavaScript buffer: the worker thread never reads JavaScript memory
};

// Connect / ConnectTo with a callback: the TCP connection and the S7 negotiation run on the thread pool, as the
// reads and writes, instead of holding the event loop (up to the ping timeout for an unreachable host)
class ConnectCallbackWorker : public AsyncWorker
{
public:
    // Connect(): parameters given before (SetConnectionParams)
    ConnectCallbackWorker(Function &callback, TS7Client *Client)
        : AsyncWorker(callback), Client(Client), WithAddress(false), Rack(0), Slot(0) {}

    // ConnectTo(Address, Rack, Slot)
    ConnectCallbackWorker(Function &callback, TS7Client *Client, std::string Address, int Rack, int Slot)
        : AsyncWorker(callback), Client(Client), WithAddress(true), Address(Address), Rack(Rack), Slot(Slot) {}

    ~ConnectCallbackWorker() {}

    void Execute()
    {
        Client->mutex.lock();

        res = WithAddress ? Client->ConnectTo(Address.c_str(), Rack, Slot) : Client->Connect();

        Client->mutex.unlock();
    }

    void OnOK()
    {
        // as node-snap7: callback(error code) on failure, callback() connected
        if (res == 0)
        {
            Callback().Call({});
        }
        else
        {
            Callback().Call({Number::New(Env(), res)});
        }
    }

private:
    TS7Client *Client;
    bool WithAddress;
    std::string Address;
    int Rack;
    int Slot;
    int res;
};
#endif