#ifndef SNAP7_CLIENT_H
#define SNAP7_CLIENT_H

// #include <iostream>
#include <napi.h>
#include "snap7.h"
#include "worker.h"

class S7Client : public Napi::ObjectWrap<S7Client>
{
public:
    static Napi::Object Init(Napi::Env env, Napi::Object exports);
    S7Client(const Napi::CallbackInfo &info);
    // Control functions
    Napi::Value Connect(const Napi::CallbackInfo &info);
    Napi::Value ConnectTo(const Napi::CallbackInfo &info);
    Napi::Value Disconnect(const Napi::CallbackInfo &info);
    Napi::Value SetConnectionParams(const Napi::CallbackInfo &info);
    Napi::Value SetConnectionType(const Napi::CallbackInfo &info);
    // Data I/O Main functions
    Napi::Value ReadAreaSync(const Napi::CallbackInfo &info);
    Napi::Value ReadArea(const Napi::CallbackInfo &info);
    Napi::Value WriteAreaSync(const Napi::CallbackInfo &info);
    Napi::Value WriteArea(const Napi::CallbackInfo &info);
    // Data I/O Lean functions
    Napi::Value DBReadSync(const Napi::CallbackInfo &info);
    Napi::Value DBRead(const Napi::CallbackInfo &info);
    Napi::Value DBWriteSync(const Napi::CallbackInfo &info);
    Napi::Value DBWrite(const Napi::CallbackInfo &info);
    // Utility functions
    Napi::Value GetConnected(const Napi::CallbackInfo &info);
    Napi::Value SetParam(const Napi::CallbackInfo &info);
    Napi::Value GetParam(const Napi::CallbackInfo &info);
    Napi::Value GetLastError(const Napi::CallbackInfo &info);
    Napi::Value ErrorText(const Napi::CallbackInfo &info);
    Napi::Value ExecTime(const Napi::CallbackInfo &info);

private:
    std::shared_ptr<ClientQueue> Queue;

    // synchronous use of the native client: errCliJobPending while a job is pending, instead of waiting for it
    int RunSync(std::function<int(TS7Client &)> Run);
    // job on the thread pool, answered through the callback, or through the promise returned when it is not a function
    Napi::Value RunAsync(Napi::Env env, Napi::Value callback, JobKind Kind, Operation Run, std::vector<uint8_t> Data = {});
    Napi::Value ReadResult(Napi::Env env, int res, const std::vector<uint8_t> &Data);

    static int GetWordSize(int WordLen);
    // bytes of Amount elements, checked before any allocation: 0, or the snap7 error code and Size 0
    static int CheckedSize(int Amount, int WordSize, size_t &Size);
    // the same for a write: the bytes of the view must cover them
    static int CheckedSize(int Amount, int WordSize, const Napi::Uint8Array &View, size_t &Size);
    static bool CheckParameters(const Napi::CallbackInfo &info, const std::vector<const char *> &Names, bool WithData);
};

#endif