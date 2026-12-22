#include "snap7_client.h"

// word lengths known to snap7, but missing in snap7.h
static const int S7WLChar = 0x03;
static const int S7WLInt = 0x05;
static const int S7WLDInt = 0x07;

// An S7 address is 24 bits long and counts bits: nothing can be read or written beyond 2 MB
static const int MaxSize = 0x200000;

Napi::Object S7Client::Init(Napi::Env env, Napi::Object exports)
{
    Napi::Function func =
        DefineClass(env,
                    "S7Client",
                    {
                        InstanceMethod("Connect", &S7Client::Connect),
                        InstanceMethod("ConnectTo", &S7Client::ConnectTo),
                        InstanceMethod("Disconnect", &S7Client::Disconnect),
                        InstanceMethod("SetConnectionParams", &S7Client::SetConnectionParams),
                        InstanceMethod("SetConnectionType", &S7Client::SetConnectionType),
                        InstanceMethod("ReadAreaSync", &S7Client::ReadAreaSync),
                        InstanceMethod("ReadArea", &S7Client::ReadArea),
                        InstanceMethod("WriteAreaSync", &S7Client::WriteAreaSync),
                        InstanceMethod("WriteArea", &S7Client::WriteArea),
                        InstanceMethod("DBReadSync", &S7Client::DBReadSync),
                        InstanceMethod("DBRead", &S7Client::DBRead),
                        InstanceMethod("DBWriteSync", &S7Client::DBWriteSync),
                        InstanceMethod("DBWrite", &S7Client::DBWrite),
                        InstanceMethod("GetConnected", &S7Client::GetConnected),
                        InstanceMethod("Connected", &S7Client::GetConnected),
                        InstanceMethod("SetParam", &S7Client::SetParam),
                        InstanceMethod("GetParam", &S7Client::GetParam),
                        InstanceMethod("GetLastError", &S7Client::GetLastError),
                        InstanceMethod("ErrorText", &S7Client::ErrorText),
                        InstanceMethod("ExecTime", &S7Client::ExecTime),
                        // constants of node-snap7, on the instances
                        InstanceValue("CONNTYPE_PG", Napi::Number::New(env, CONNTYPE_PG)),
                        InstanceValue("CONNTYPE_OP", Napi::Number::New(env, CONNTYPE_OP)),
                        InstanceValue("CONNTYPE_BASIC", Napi::Number::New(env, CONNTYPE_BASIC)),
                        InstanceValue("S7AreaPE", Napi::Number::New(env, S7AreaPE)),
                        InstanceValue("S7AreaPA", Napi::Number::New(env, S7AreaPA)),
                        InstanceValue("S7AreaMK", Napi::Number::New(env, S7AreaMK)),
                        InstanceValue("S7AreaDB", Napi::Number::New(env, S7AreaDB)),
                        InstanceValue("S7AreaCT", Napi::Number::New(env, S7AreaCT)),
                        InstanceValue("S7AreaTM", Napi::Number::New(env, S7AreaTM)),
                        InstanceValue("S7WLBit", Napi::Number::New(env, S7WLBit)),
                        InstanceValue("S7WLByte", Napi::Number::New(env, S7WLByte)),
                        InstanceValue("S7WLChar", Napi::Number::New(env, S7WLChar)),
                        InstanceValue("S7WLWord", Napi::Number::New(env, S7WLWord)),
                        InstanceValue("S7WLInt", Napi::Number::New(env, S7WLInt)),
                        InstanceValue("S7WLDWord", Napi::Number::New(env, S7WLDWord)),
                        InstanceValue("S7WLDInt", Napi::Number::New(env, S7WLDInt)),
                        InstanceValue("S7WLReal", Napi::Number::New(env, S7WLReal)),
                        InstanceValue("S7WLCounter", Napi::Number::New(env, S7WLCounter)),
                        InstanceValue("S7WLTimer", Napi::Number::New(env, S7WLTimer)),
                        InstanceValue("RemotePort", Napi::Number::New(env, p_u16_RemotePort)),
                        InstanceValue("PingTimeout", Napi::Number::New(env, p_i32_PingTimeout)),
                        InstanceValue("SendTimeout", Napi::Number::New(env, p_i32_SendTimeout)),
                        InstanceValue("RecvTimeout", Napi::Number::New(env, p_i32_RecvTimeout)),
                        InstanceValue("SrcRef", Napi::Number::New(env, p_u16_SrcRef)),
                        InstanceValue("DstRef", Napi::Number::New(env, p_u16_DstRef)),
                        InstanceValue("SrcTSap", Napi::Number::New(env, p_u16_SrcTSap)),
                        InstanceValue("PDURequest", Napi::Number::New(env, p_i32_PDURequest)),
                    });

    Napi::FunctionReference *constructor = new Napi::FunctionReference();
    *constructor = Napi::Persistent(func);

    exports.Set("S7Client", func);
    return exports;
}
//---------------------------------------------------------------------------
S7Client::S7Client(const Napi::CallbackInfo &info)
    : Napi::ObjectWrap<S7Client>(info), Queue(std::make_shared<ClientQueue>())
{
}
//---------------------------------------------------------------------------
int S7Client::RunSync(std::function<int(TS7Client &)> Run)
{
    return Queue->Busy() ? (int)errCliJobPending : Run(Queue->Client);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::RunAsync(Napi::Env env, Napi::Value callback, JobKind Kind, Operation Run, std::vector<uint8_t> Data)
{
    if (callback.IsFunction())
    {
        Queue->Add(new CallbackWorker(callback.As<Napi::Function>(), Queue, Kind, Run, std::move(Data)));
        return env.Undefined();
    }
    PromiseWorker *wk = new PromiseWorker(env, Queue, Kind, Run, std::move(Data));
    Napi::Promise promise = wk->GetPromise();
    Queue->Add(wk);
    return promise;
}
//---------------------------------------------------------------------------
Napi::Value S7Client::ReadResult(Napi::Env env, int res, const std::vector<uint8_t> &Data)
{
    if (res != 0)
    {
        Napi::TypeError::New(env, CliErrorText(res)).ThrowAsJavaScriptException();
        return env.Null();
    }
    return Napi::Buffer<uint8_t>::Copy(env, Data.data(), Data.size());
}
//---------------------------------------------------------------------------
Napi::Value S7Client::Connect(const Napi::CallbackInfo &info)
{
    // Connect(callback): on the thread pool; Connect(): synchronous, the result code returned
    if (info[0].IsFunction())
    {
        return RunAsync(info.Env(), info[0], JobKind::Connect, [](TS7Client &Client, uint8_t *)
                        { return Client.Connect(); });
    }
    int res = RunSync([](TS7Client &Client)
                      { return Client.Connect(); });
    return Napi::Number::New(info.Env(), res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::ConnectTo(const Napi::CallbackInfo &info)
{
    Napi::Env env = info.Env();

    if (info.Length() < 3)
    {
        Napi::TypeError::New(env, "Wrong number of arguments").ThrowAsJavaScriptException();
        return env.Null();
    }

    if (!info[0].IsString() || !info[1].IsNumber() || !info[2].IsNumber())
    {
        Napi::TypeError::New(env, "Wrong arguments").ThrowAsJavaScriptException();
        return env.Null();
    }

    std::string Address = info[0].As<Napi::String>().Utf8Value();
    int Rack = info[1].As<Napi::Number>().Int32Value();
    int Slot = info[2].As<Napi::Number>().Int32Value();

    // ConnectTo(Address, Rack, Slot, callback): on the thread pool; without callback: synchronous, the result code
    // returned
    if (info[3].IsFunction())
    {
        return RunAsync(env, info[3], JobKind::Connect, [=](TS7Client &Client, uint8_t *)
                        { return Client.ConnectTo(Address.c_str(), Rack, Slot); });
    }
    int res = RunSync([&](TS7Client &Client)
                      { return Client.ConnectTo(Address.c_str(), Rack, Slot); });
    return Napi::Number::New(env, res);
}
//---------------------------------------------------------------------------
// Never refused: with pending jobs it runs after them, on the thread pool, and 0 means accepted
Napi::Value S7Client::Disconnect(const Napi::CallbackInfo &info)
{
    int res = 0;
    if (Queue->Busy())
    {
        Queue->Add(new ClientWorker(info.Env(), Queue, [](TS7Client &Client, uint8_t *)
                                    { return Client.Disconnect(); }));
    }
    else
    {
        res = Queue->Client.Disconnect();
    }
    return Napi::Number::New(info.Env(), res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::SetConnectionParams(const Napi::CallbackInfo &info)
{
    Napi::Env env = info.Env();
    if (info.Length() < 3)
    {
        Napi::TypeError::New(env, "Wrong number of arguments").ThrowAsJavaScriptException();
        return env.Null();
    }

    if (!info[0].IsString() || !info[1].IsNumber() || !info[2].IsNumber())
    {
        Napi::TypeError::New(env, "Wrong arguments").ThrowAsJavaScriptException();
        return env.Null();
    }

    // const char *Address = info[0].As<Napi::String>().Utf8Value().c_str(); // not for windows!
    std::string str = info[0].As<Napi::String>().Utf8Value();
    const char *Address = str.c_str();
    int LocalTSAP = info[1].As<Napi::Number>().Uint32Value();
    int RemoteTSAP = info[2].As<Napi::Number>().Uint32Value();
    int res = RunSync([&](TS7Client &Client)
                      { return Client.SetConnectionParams(Address, LocalTSAP, RemoteTSAP); });
    return Napi::Number::New(env, res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::SetConnectionType(const Napi::CallbackInfo &info)
{
    Napi::Env env = info.Env();
    if (info.Length() < 1)
    {
        Napi::TypeError::New(env, "Wrong number of arguments").ThrowAsJavaScriptException();
        return env.Null();
    }

    if (!info[0].IsNumber())
    {
        Napi::TypeError::New(env, "ConnectionType PG=0x01, OP=0x02, S7=0x03..0x10").ThrowAsJavaScriptException();
        return env.Null();
    }

    word ConnectionType = info[0].As<Napi::Number>().Uint32Value();
    int res = RunSync([&](TS7Client &Client)
                      { return Client.SetConnectionType(ConnectionType); });
    return Napi::Number::New(env, res);
}
//---------------------------------------------------------------------------
// Arguments of ReadArea / WriteArea and DBRead / DBWrite, once checked
struct AreaRequest
{
    int Area, DBNumber, Start, Amount, WordLen;

    explicit AreaRequest(const Napi::CallbackInfo &info)
        : Area(info[0].As<Napi::Number>().Int32Value()),
          DBNumber(info[1].As<Napi::Number>().Int32Value()),
          Start(info[2].As<Napi::Number>().Int32Value()),
          Amount(info[3].As<Napi::Number>().Int32Value()),
          WordLen(info[4].As<Napi::Number>().Int32Value()) {}

    int Read(TS7Client &Client, uint8_t *Data) const { return Client.ReadArea(Area, DBNumber, Start, Amount, WordLen, Data); }
    int Write(TS7Client &Client, uint8_t *Data) const { return Client.WriteArea(Area, DBNumber, Start, Amount, WordLen, Data); }
};

struct DBRequest
{
    int DBNumber, Start, Amount;

    explicit DBRequest(const Napi::CallbackInfo &info)
        : DBNumber(info[0].As<Napi::Number>().Int32Value()),
          Start(info[1].As<Napi::Number>().Int32Value()),
          Amount(info[2].As<Napi::Number>().Int32Value()) {}

    int Read(TS7Client &Client, uint8_t *Data) const { return Client.DBRead(DBNumber, Start, Amount, Data); }
    int Write(TS7Client &Client, uint8_t *Data) const { return Client.DBWrite(DBNumber, Start, Amount, Data); }
};

static const std::vector<const char *> AreaParameters = {"Area", "DBNumber", "Start", "Amount", "WordLen"};
static const std::vector<const char *> DBParameters = {"DBNumber", "Start", "WordSize"};
//---------------------------------------------------------------------------
Napi::Value S7Client::ReadAreaSync(const Napi::CallbackInfo &info)
{
    if (!CheckParameters(info, AreaParameters, false))
        return info.Env().Null();

    AreaRequest request(info);
    size_t Size;
    int res = CheckedSize(request.Amount, GetWordSize(request.WordLen), Size);
    std::vector<uint8_t> Data(Size);
    if (res == 0)
        res = RunSync([&](TS7Client &Client)
                      { return request.Read(Client, Data.data()); });
    return ReadResult(info.Env(), res, Data);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::ReadArea(const Napi::CallbackInfo &info)
{
    if (!CheckParameters(info, AreaParameters, false))
        return info.Env().Null();

    AreaRequest request(info);
    size_t Size;
    int res = CheckedSize(request.Amount, GetWordSize(request.WordLen), Size);
    return RunAsync(info.Env(), info[5], JobKind::Read, [=](TS7Client &Client, uint8_t *Data)
                    { return res != 0 ? res : request.Read(Client, Data); }, std::vector<uint8_t>(Size));
}
//---------------------------------------------------------------------------
Napi::Value S7Client::WriteAreaSync(const Napi::CallbackInfo &info)
{
    if (!CheckParameters(info, AreaParameters, true))
        return info.Env().Null();

    AreaRequest request(info);
    Napi::Uint8Array View = info[5].As<Napi::Uint8Array>();
    size_t Size;
    int res = CheckedSize(request.Amount, GetWordSize(request.WordLen), View, Size);
    if (res == 0)
        res = RunSync([&](TS7Client &Client)
                      { return request.Write(Client, View.Data()); });
    return Napi::Number::New(info.Env(), res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::WriteArea(const Napi::CallbackInfo &info)
{
    if (!CheckParameters(info, AreaParameters, true))
        return info.Env().Null();

    AreaRequest request(info);
    Napi::Uint8Array View = info[5].As<Napi::Uint8Array>();
    size_t Size;
    int res = CheckedSize(request.Amount, GetWordSize(request.WordLen), View, Size);
    return RunAsync(info.Env(), info[6], JobKind::Write, [=](TS7Client &Client, uint8_t *Data)
                    { return res != 0 ? res : request.Write(Client, Data); }, std::vector<uint8_t>(View.Data(), View.Data() + Size));
}
//---------------------------------------------------------------------------
Napi::Value S7Client::DBReadSync(const Napi::CallbackInfo &info)
{
    if (!CheckParameters(info, DBParameters, false))
        return info.Env().Null();

    DBRequest request(info);
    size_t Size;
    int res = CheckedSize(request.Amount, 1, Size);
    std::vector<uint8_t> Data(Size);
    if (res == 0)
        res = RunSync([&](TS7Client &Client)
                      { return request.Read(Client, Data.data()); });
    return ReadResult(info.Env(), res, Data);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::DBRead(const Napi::CallbackInfo &info)
{
    if (!CheckParameters(info, DBParameters, false))
        return info.Env().Null();

    DBRequest request(info);
    size_t Size;
    int res = CheckedSize(request.Amount, 1, Size);
    return RunAsync(info.Env(), info[3], JobKind::Read, [=](TS7Client &Client, uint8_t *Data)
                    { return res != 0 ? res : request.Read(Client, Data); }, std::vector<uint8_t>(Size));
}
//---------------------------------------------------------------------------
Napi::Value S7Client::DBWriteSync(const Napi::CallbackInfo &info)
{
    if (!CheckParameters(info, DBParameters, true))
        return info.Env().Null();

    DBRequest request(info);
    Napi::Uint8Array View = info[3].As<Napi::Uint8Array>();
    size_t Size;
    int res = CheckedSize(request.Amount, 1, View, Size);
    if (res == 0)
        res = RunSync([&](TS7Client &Client)
                      { return request.Write(Client, View.Data()); });
    return Napi::Number::New(info.Env(), res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::DBWrite(const Napi::CallbackInfo &info)
{
    if (!CheckParameters(info, DBParameters, true))
        return info.Env().Null();

    DBRequest request(info);
    Napi::Uint8Array View = info[3].As<Napi::Uint8Array>();
    size_t Size;
    int res = CheckedSize(request.Amount, 1, View, Size);
    return RunAsync(info.Env(), info[4], JobKind::Write, [=](TS7Client &Client, uint8_t *Data)
                    { return res != 0 ? res : request.Write(Client, Data); }, std::vector<uint8_t>(View.Data(), View.Data() + Size));
}
//---------------------------------------------------------------------------
// While a job is pending, GetConnected / Connected, GetLastError and ExecTime answer the state before this job
Napi::Value S7Client::GetConnected(const Napi::CallbackInfo &info)
{
    return Napi::Boolean::New(info.Env(), Queue->Connected());
}
//---------------------------------------------------------------------------
// SetParam(ParamNumber, Value) / GetParam(ParamNumber), as node-snap7: RemotePort, PingTimeout, SendTimeout,
// RecvTimeout, SrcRef, DstRef, SrcTSap, PDURequest. true / the value, false for another parameter, an error, or while a job is pending.
Napi::Value S7Client::SetParam(const Napi::CallbackInfo &info)
{
    Napi::Env env = info.Env();
    if (info.Length() < 2 || !info[0].IsNumber() || !info[1].IsNumber())
    {
        Napi::TypeError::New(env, "Usage: SetParam(ParamNumber, Value)").ThrowAsJavaScriptException();
        return env.Null();
    }
    int ParamNumber = info[0].As<Napi::Number>().Int32Value();
    int res;
    switch (ParamNumber)
    {
    case p_u16_RemotePort:
    case p_u16_SrcRef:
    case p_u16_DstRef:
    case p_u16_SrcTSap:
    {
        uint16_t value = (uint16_t)info[1].As<Napi::Number>().Uint32Value();
        res = RunSync([&](TS7Client &Client)
                      { return Client.SetParam(ParamNumber, &value); });
        break;
    }
    case p_i32_PingTimeout:
    case p_i32_SendTimeout:
    case p_i32_RecvTimeout:
    case p_i32_PDURequest:
    {
        int32_t value = info[1].As<Napi::Number>().Int32Value();
        res = RunSync([&](TS7Client &Client)
                      { return Client.SetParam(ParamNumber, &value); });
        break;
    }
    default:
        return Napi::Boolean::New(env, false);
    }
    return Napi::Boolean::New(env, res == 0);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::GetParam(const Napi::CallbackInfo &info)
{
    Napi::Env env = info.Env();
    if (info.Length() < 1 || !info[0].IsNumber())
    {
        Napi::TypeError::New(env, "Usage: GetParam(ParamNumber)").ThrowAsJavaScriptException();
        return env.Null();
    }
    int ParamNumber = info[0].As<Napi::Number>().Int32Value();
    switch (ParamNumber)
    {
    case p_u16_RemotePort:
    case p_u16_SrcRef:
    case p_u16_DstRef:
    case p_u16_SrcTSap:
    {
        uint16_t value = 0;
        if (RunSync([&](TS7Client &Client)
                    { return Client.GetParam(ParamNumber, &value); }) != 0)
            return Napi::Boolean::New(env, false);
        return Napi::Number::New(env, value);
    }
    case p_i32_PingTimeout:
    case p_i32_SendTimeout:
    case p_i32_RecvTimeout:
    case p_i32_PDURequest:
    {
        int32_t value = 0;
        if (RunSync([&](TS7Client &Client)
                    { return Client.GetParam(ParamNumber, &value); }) != 0)
            return Napi::Boolean::New(env, false);
        return Napi::Number::New(env, value);
    }
    default:
        return Napi::Boolean::New(env, false);
    }
}
//---------------------------------------------------------------------------
Napi::Value S7Client::GetLastError(const Napi::CallbackInfo &info)
{
    return Napi::Number::New(info.Env(), Queue->LastError());
}
//---------------------------------------------------------------------------
Napi::Value S7Client::ErrorText(const Napi::CallbackInfo &info)
{
    double arg0 = info[0].As<Napi::Number>().DoubleValue();

    TextString err = CliErrorText(arg0);
    return Napi::String::New(info.Env(), err);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::ExecTime(const Napi::CallbackInfo &info)
{
    return Napi::Number::New(info.Env(), Queue->ExecTime());
}
//---------------------------------------------------------------------------
bool S7Client::CheckParameters(const Napi::CallbackInfo &info, const std::vector<const char *> &Names, bool WithData)
{
    Napi::Env env = info.Env();

    if (info.Length() < Names.size())
    {
        std::string usage = "Usage: ";
        for (size_t i = 0; i < Names.size(); i++)
            usage += (i ? ", " : "") + std::string(Names[i]);
        Napi::TypeError::New(env, usage).ThrowAsJavaScriptException();
        return false;
    }
    for (size_t i = 0; i < Names.size(); i++)
    {
        if (!info[i].IsNumber())
        {
            Napi::TypeError::New(env, std::string(Names[i]) + " must be of type integer").ThrowAsJavaScriptException();
            return false;
        }
    }
    if (WithData && !(info[Names.size()].IsTypedArray() && info[Names.size()].As<Napi::TypedArray>().TypedArrayType() == napi_uint8_array))
    {
        Napi::TypeError::New(env, "The data to write must be a Buffer or a Uint8Array").ThrowAsJavaScriptException();
        return false;
    }
    return true;
}
//---------------------------------------------------------------------------
int S7Client::CheckedSize(int Amount, int WordSize, size_t &Size)
{
    Size = 0;
    if (WordSize == 0)
        return errCliInvalidWordLen;
    if (Amount < 1 || Amount > MaxSize / WordSize)
        return errCliInvalidParams;
    Size = (size_t)Amount * WordSize;
    return 0;
}
//---------------------------------------------------------------------------
int S7Client::CheckedSize(int Amount, int WordSize, const Napi::Uint8Array &View, size_t &Size)
{
    int res = CheckedSize(Amount, WordSize, Size);
    if (res == 0 && View.ByteLength() < Size)
    {
        Size = 0;
        return errCliBufferTooSmall;
    }
    return res;
}
//---------------------------------------------------------------------------
int S7Client::GetWordSize(int WordLen)
{
    switch (WordLen)
    {
    case S7WLBit:
    case S7WLByte:
    case S7WLChar:
        return 1;
    case S7WLWord:
    case S7WLInt:
    case S7WLCounter:
    case S7WLTimer:
        return 2;
    case S7WLDWord:
    case S7WLDInt:
    case S7WLReal:
        return 4;
    default:
        return 0;
    }
}
//---------------------------------------------------------------------------