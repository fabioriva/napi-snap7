#ifndef WORKER_H
#define WORKER_H

#include <deque>
#include <functional>
#include <memory>
#include <vector>
#include <napi.h>
#include "snap7.h"

class ClientWorker;

// The native client and its pending jobs, shared by the JavaScript wrapper and every job: the native client lives
// until the last of them is gone, even when the wrapper is collected first.
//
// Only one job is on the thread pool at a time, in the order of the calls. The main thread uses the native client only
// when no job is pending, so it never needs a lock. All the members are used on the main thread.
class ClientQueue
{
public:
    TS7Client Client;

    bool Busy() const { return !Jobs.empty(); }
    void Add(ClientWorker *job);
    void Done();

    // state of the client: while a job is pending, as it was when this job started
    bool Connected() { return Busy() ? connected : Client.Connected(); }
    int LastError() { return Busy() ? lastError : Client.LastError(); }
    int ExecTime() { return Busy() ? execTime : Client.ExecTime(); }

private:
    void Start();

    std::deque<ClientWorker *> Jobs; // the first one is on the thread pool
    bool connected = false;
    int lastError = 0;
    int execTime = 0;
};

// What a job does with the native client, on the thread pool: the snap7 result code. The bytes are those of the job:
// filled by a read, a copy of the JavaScript buffer for a write.
typedef std::function<int(TS7Client &Client, uint8_t *Data)> Operation;

// A job without answer to JavaScript (Disconnect), and the base of the others
class ClientWorker : public Napi::AsyncWorker
{
public:
    ClientWorker(Napi::Env env, std::shared_ptr<ClientQueue> Owner, Operation Run)
        : AsyncWorker(env), Owner(Owner), Run(Run) {}

    void Execute() override { res = Run(Owner->Client, Data.data()); }

    void OnOK() override
    {
        // before the answer: its callback may use the client again
        Owner->Done();
        Answer();
    }

protected:
    ClientWorker(const Napi::Function &callback, std::shared_ptr<ClientQueue> Owner, Operation Run, std::vector<uint8_t> Data)
        : AsyncWorker(callback), Owner(Owner), Run(Run), Data(std::move(Data)) {}

    ClientWorker(Napi::Env env, std::shared_ptr<ClientQueue> Owner, Operation Run, std::vector<uint8_t> Data)
        : AsyncWorker(env), Owner(Owner), Run(Run), Data(std::move(Data)) {}

    virtual void Answer() {}

    Napi::Value DataCopy() { return Napi::Buffer<uint8_t>::Copy(Env(), Data.data(), Data.size()); }

    std::shared_ptr<ClientQueue> Owner;
    Operation Run;
    std::vector<uint8_t> Data;
    int res = 0;
};

enum class JobKind
{
    Connect, // callback() or callback(error code), as node-snap7
    Read,    // callback(undefined, data) or callback(error code); promise of the data, rejected with the error code
    Write    // callback(result code); promise of 0, rejected with an Error
};

class CallbackWorker : public ClientWorker
{
public:
    CallbackWorker(const Napi::Function &callback, std::shared_ptr<ClientQueue> Owner, JobKind Kind, Operation Run, std::vector<uint8_t> Data)
        : ClientWorker(callback, Owner, Run, std::move(Data)), Kind(Kind) {}

protected:
    void Answer() override
    {
        if (res != 0 || Kind == JobKind::Write)
            Callback().Call({Napi::Number::New(Env(), res)});
        else if (Kind == JobKind::Read)
            Callback().Call({Env().Undefined(), DataCopy()});
        else
            Callback().Call({});
    }

private:
    JobKind Kind;
};

class PromiseWorker : public ClientWorker
{
public:
    PromiseWorker(Napi::Env env, std::shared_ptr<ClientQueue> Owner, JobKind Kind, Operation Run, std::vector<uint8_t> Data)
        : ClientWorker(env, Owner, Run, std::move(Data)), Kind(Kind), deferred(Napi::Promise::Deferred::New(env)) {}

    Napi::Promise GetPromise() { return deferred.Promise(); }

protected:
    void Answer() override
    {
        if (Kind == JobKind::Read)
        {
            if (res == 0)
                deferred.Resolve(DataCopy());
            else
                deferred.Reject(Napi::Number::New(Env(), res));
        }
        else
        {
            if (res == 0)
                deferred.Resolve(Napi::Number::New(Env(), res));
            else
                deferred.Reject(Napi::Error::New(Env(), CliErrorText(res)).Value());
        }
    }

private:
    JobKind Kind;
    Napi::Promise::Deferred deferred;
};

inline void ClientQueue::Add(ClientWorker *job)
{
    Jobs.push_back(job);
    if (Jobs.size() == 1)
        Start();
}

inline void ClientQueue::Done()
{
    Jobs.pop_front();
    if (!Jobs.empty())
        Start();
}

inline void ClientQueue::Start()
{
    connected = Client.Connected();
    lastError = Client.LastError();
    execTime = Client.ExecTime();
    Jobs.front()->Queue();
}

#endif
