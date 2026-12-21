#include "snap7_client.h"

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
                        InstanceValue("S7WLChar", Napi::Number::New(env, 0x03)), // not in snap7.h
                        InstanceValue("S7WLWord", Napi::Number::New(env, S7WLWord)),
                        InstanceValue("S7WLInt", Napi::Number::New(env, 0x05)),
                        InstanceValue("S7WLDWord", Napi::Number::New(env, S7WLDWord)),
                        InstanceValue("S7WLDInt", Napi::Number::New(env, 0x07)),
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
    : Napi::ObjectWrap<S7Client>(info)
{
    Napi::Env env = info.Env();
    Napi::HandleScope scope(env);

    Client = new TS7Client();
}
//---------------------------------------------------------------------------
S7Client::~S7Client()
{
    delete Client;
}
//---------------------------------------------------------------------------
Napi::Value S7Client::Connect(const Napi::CallbackInfo &info)
{
    // Connect(callback): on the thread pool; Connect(): synchronous, the result code returned
    if (info.Length() > 0 && info[0].IsFunction())
    {
        Napi::Function callback = info[0].As<Function>();
        ConnectCallbackWorker *wk = new ConnectCallbackWorker(callback, Client);
        wk->Queue();
        return info.Env().Undefined();
    }
    int res = Client->Connect();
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

    // const char *RemAddress = info[0].As<Napi::String>().Utf8Value().c_str(); // not for windows!
    std::string str = info[0].As<Napi::String>().Utf8Value();
    const char *RemAddress = str.c_str();
    int Rack = info[1].As<Napi::Number>().Int32Value();
    int Slot = info[2].As<Napi::Number>().Int32Value();

    // ConnectTo(Address, Rack, Slot, callback): on the thread pool; without callback: synchronous, the result code
    // returned
    if (info.Length() > 3 && info[3].IsFunction())
    {
        Napi::Function callback = info[3].As<Function>();
        ConnectCallbackWorker *wk = new ConnectCallbackWorker(callback, Client, str, Rack, Slot);
        wk->Queue();
        return env.Undefined();
    }

    int res = Client->ConnectTo(RemAddress, Rack, Slot);

    return Napi::Number::New(env, res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::Disconnect(const Napi::CallbackInfo &info)
{
    int res = Client->Disconnect();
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
    int res = Client->SetConnectionParams(Address, LocalTSAP, RemoteTSAP);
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
    int res = Client->SetConnectionType(ConnectionType);
    return Napi::Number::New(env, res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::ReadAreaSync(const Napi::CallbackInfo &info)
{
    ParametersCheck(info, 5);

    Napi::Env env = info.Env();

    int Area = info[0].As<Napi::Number>().Int32Value();
    int DBNumber = info[1].As<Napi::Number>().Int32Value();
    int Start = info[2].As<Napi::Number>().Int32Value();
    int Amount = info[3].As<Napi::Number>().Int32Value();
    int WordLen = info[4].As<Napi::Number>().Int32Value();

    int WordSize = GetWordSize(WordLen);
    int size = Amount * WordSize;
    uint8_t *pBuffer = new uint8_t[size];

    int res = Client->ReadArea(Area, DBNumber, Start, Amount, WordLen, pBuffer);

    if (res == 0)
    {
        Napi::Buffer<uint8_t> data = Napi::Buffer<uint8_t>::Copy(env, pBuffer, size);
        delete[] pBuffer;
        return data;
    }
    else
    {
        delete[] pBuffer;
        TextString err = CliErrorText(res);
        Napi::TypeError::New(env, err).ThrowAsJavaScriptException();
        return env.Null();
    }
}
//---------------------------------------------------------------------------
Napi::Value S7Client::ReadArea(const Napi::CallbackInfo &info)
{
    ParametersCheck(info, 5);

    Napi::Env env = info.Env();

    int Area = info[0].As<Napi::Number>().Int32Value();
    int DBNumber = info[1].As<Napi::Number>().Int32Value();
    int Start = info[2].As<Napi::Number>().Int32Value();
    int Amount = info[3].As<Napi::Number>().Int32Value();
    int WordLen = info[4].As<Napi::Number>().Int32Value();
    int WordSize = GetWordSize(WordLen);

    if (info[5].IsFunction())
    {
        Napi::Function callback = info[5].As<Function>();
        ReadAreaCallbackWorker *wk = new ReadAreaCallbackWorker(callback, Client, Area, DBNumber, Start, Amount, WordLen, WordSize);
        wk->Queue();
        return env.Undefined();
    }
    else
    {
        ReadAreaPromiseWorker *wk = new ReadAreaPromiseWorker(env, Client, Area, DBNumber, Start, Amount, WordLen, WordSize);
        auto promise = wk->GetPromise();
        wk->Queue();
        return promise;
    }
}
//---------------------------------------------------------------------------
Napi::Value S7Client::WriteAreaSync(const Napi::CallbackInfo &info)
{
    ParametersCheck(info, 5);

    Napi::Env env = info.Env();

    int Area = info[0].As<Napi::Number>().Int32Value();
    int DBNumber = info[1].As<Napi::Number>().Int32Value();
    int Start = info[2].As<Napi::Number>().Int32Value();
    int Amount = info[3].As<Napi::Number>().Int32Value();
    int WordLen = info[4].As<Napi::Number>().Int32Value();

    Napi::Uint8Array arr = info[5].As<Napi::Uint8Array>();
    // size_t length = arr.ElementLength(); // == size
    // the bytes of the view: a Node.js Buffer may start inside a shared ArrayBuffer
    uint8_t *Buffer = reinterpret_cast<uint8_t *>(arr.Data());

    int res = Client->WriteArea(Area, DBNumber, Start, Amount, WordLen, Buffer);

    return Napi::Number::New(env, res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::WriteArea(const Napi::CallbackInfo &info)
{
    ParametersCheck(info, 5);

    Napi::Env env = info.Env();

    int Area = info[0].As<Napi::Number>().Int32Value();
    int DBNumber = info[1].As<Napi::Number>().Int32Value();
    int Start = info[2].As<Napi::Number>().Int32Value();
    int Amount = info[3].As<Napi::Number>().Int32Value();
    int WordLen = info[4].As<Napi::Number>().Int32Value();

    Napi::Uint8Array arr = info[5].As<Napi::Uint8Array>();
    // size_t length = arr.ElementLength(); // == size
    uint8_t *Buffer = reinterpret_cast<uint8_t *>(arr.Data());

    if (info[6].IsFunction())
    {
        Napi::Function callback = info[6].As<Function>();
        WriteAreaCallbackWorker *wk = new WriteAreaCallbackWorker(callback, Client, Area, DBNumber, Start, Amount, WordLen, Buffer, arr.ByteLength());
        wk->Queue();
        return env.Undefined();
    }
    else
    {
        WriteAreaPromiseWorker *wk = new WriteAreaPromiseWorker(env, Client, Area, DBNumber, Start, Amount, WordLen, Buffer, arr.ByteLength());
        auto promise = wk->GetPromise();
        wk->Queue();
        return promise;
    }
}
//---------------------------------------------------------------------------

Napi::Value S7Client::DBReadSync(const Napi::CallbackInfo &info)
{
    ParametersCheck(info, 3);

    Napi::Env env = info.Env();

    int DBNumber = info[0].As<Napi::Number>().Int32Value();
    int Start = info[1].As<Napi::Number>().Int32Value();
    int WordSize = info[2].As<Napi::Number>().Int32Value();

    uint8_t *pBuffer = new uint8_t[WordSize];

    int res = Client->DBRead(DBNumber, Start, WordSize, pBuffer);

    if (res == 0)
    {
        Napi::Buffer<uint8_t> data = Napi::Buffer<uint8_t>::Copy(env, pBuffer, WordSize);
        delete[] pBuffer;
        return data;
    }
    else
    {
        delete[] pBuffer;
        TextString err = CliErrorText(res);
        Napi::TypeError::New(env, err).ThrowAsJavaScriptException();
        return env.Null();
    }
}
//---------------------------------------------------------------------------
Napi::Value S7Client::DBRead(const Napi::CallbackInfo &info)
{
    ParametersCheck(info, 3);

    Napi::Env env = info.Env();

    int DBNumber = info[0].As<Napi::Number>().Int32Value();
    int Start = info[1].As<Napi::Number>().Int32Value();
    int WordSize = info[2].As<Napi::Number>().Int32Value();

    if (info[3].IsFunction())
    {
        Napi::Function callback = info[3].As<Function>();
        DBReadCallbackWorker *wk = new DBReadCallbackWorker(callback, Client, DBNumber, Start, WordSize);
        wk->Queue();
        return env.Undefined();
    }
    else
    {
        DBReadPromiseWorker *wk = new DBReadPromiseWorker(env, Client, DBNumber, Start, WordSize);
        auto promise = wk->GetPromise();
        wk->Queue();
        return promise;
    }
}
//---------------------------------------------------------------------------
Napi::Value S7Client::DBWriteSync(const Napi::CallbackInfo &info)
{
    ParametersCheck(info, 3);

    Napi::Env env = info.Env();

    int DBNumber = info[0].As<Napi::Number>().Int32Value();
    int Start = info[1].As<Napi::Number>().Int32Value();
    int WordSize = info[2].As<Napi::Number>().Int32Value();

    Napi::Uint8Array arr = info[3].As<Napi::Uint8Array>();
    // size_t length = arr.ElementLength(); // == size
    // the bytes of the view: a Node.js Buffer may start inside a shared ArrayBuffer
    uint8_t *Buffer = reinterpret_cast<uint8_t *>(arr.Data());

    int res = Client->DBWrite(DBNumber, Start, WordSize, Buffer);

    return Napi::Number::New(env, res);
}
//---------------------------------------------------------------------------
Napi::Value S7Client::DBWrite(const Napi::CallbackInfo &info)
{
    ParametersCheck(info, 3);

    Napi::Env env = info.Env();

    int DBNumber = info[0].As<Napi::Number>().Int32Value();
    int Start = info[1].As<Napi::Number>().Int32Value();
    int WordSize = info[2].As<Napi::Number>().Int32Value();

    Napi::Uint8Array arr = info[3].As<Napi::Uint8Array>();
    // size_t length = arr.ElementLength(); // == size
    uint8_t *Buffer = reinterpret_cast<uint8_t *>(arr.Data());

    if (info[4].IsFunction())
    {
        Napi::Function callback = info[4].As<Function>();
        DBWriteCallbackWorker *wk = new DBWriteCallbackWorker(callback, Client, DBNumber, Start, WordSize, Buffer, arr.ByteLength());
        wk->Queue();
        return env.Undefined();
    }
    else
    {
        DBWritePromiseWorker *wk = new DBWritePromiseWorker(env, Client, DBNumber, Start, WordSize, Buffer, arr.ByteLength());
        auto promise = wk->GetPromise();
        wk->Queue();
        return promise;
    }
}
//---------------------------------------------------------------------------

Napi::Value S7Client::GetConnected(const Napi::CallbackInfo &info)
{
    bool connected = Client->Connected();
    return Napi::Boolean::New(info.Env(), connected);
}
//---------------------------------------------------------------------------
// SetParam(ParamNumber, Value) / GetParam(ParamNumber), as node-snap7: RemotePort, PingTimeout, SendTimeout,
// RecvTimeout, SrcRef, DstRef, SrcTSap, PDURequest. true / the value, false for another parameter or an error.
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
        res = Client->SetParam(ParamNumber, &value);
        break;
    }
    case p_i32_PingTimeout:
    case p_i32_SendTimeout:
    case p_i32_RecvTimeout:
    case p_i32_PDURequest:
    {
        int32_t value = info[1].As<Napi::Number>().Int32Value();
        res = Client->SetParam(ParamNumber, &value);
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
        if (Client->GetParam(ParamNumber, &value) != 0)
            return Napi::Boolean::New(env, false);
        return Napi::Number::New(env, value);
    }
    case p_i32_PingTimeout:
    case p_i32_SendTimeout:
    case p_i32_RecvTimeout:
    case p_i32_PDURequest:
    {
        int32_t value = 0;
        if (Client->GetParam(ParamNumber, &value) != 0)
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
    int res = Client->LastError();
    return Napi::Number::New(info.Env(), res);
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
    int time = Client->ExecTime();
    return Napi::Number::New(info.Env(), time);
}
//---------------------------------------------------------------------------
void S7Client::ParametersCheck(const Napi::CallbackInfo &info, int length)
{
    Napi::Env env = info.Env();

    if (length == 3)
    {
        if (info.Length() < length)
        {
            Napi::TypeError::New(env, "Usage: DBNumber, Start, WordSize").ThrowAsJavaScriptException();
            return;
        }
        if (!info[0].IsNumber()) // DBNumber
        {
            Napi::TypeError::New(env, "DBNumber must be of type integer").ThrowAsJavaScriptException();
            return;
        }
        if (!info[1].IsNumber()) // Start
        {
            Napi::TypeError::New(env, "Start must be of type integer").ThrowAsJavaScriptException();
            return;
        }
        if (!info[2].IsNumber()) // WordSize
        {
            Napi::TypeError::New(env, "WordSize must be of type integer").ThrowAsJavaScriptException();
            return;
        }
    }

    if (length == 5)
    {
        if (info.Length() < length)
        {
            Napi::TypeError::New(env, "Usage: Area, DBNumber, Start, Amount, WordLen").ThrowAsJavaScriptException();
            return;
        }
        if (!info[0].IsNumber()) // Area
        {
            Napi::TypeError::New(env, "Area must be of type integer").ThrowAsJavaScriptException();
            return;
        }
        if (!info[1].IsNumber()) // DBNumber
        {
            Napi::TypeError::New(env, "DBNumber must be of type integer").ThrowAsJavaScriptException();
            return;
        }
        if (!info[2].IsNumber()) // Start
        {
            Napi::TypeError::New(env, "Start must be of type integer").ThrowAsJavaScriptException();
            return;
        }
        if (!info[3].IsNumber()) // Amount
        {
            Napi::TypeError::New(env, "Amount must be of type integer").ThrowAsJavaScriptException();
            return;
        }
        if (!info[4].IsNumber()) // WordLen
        {
            Napi::TypeError::New(env, "WordLen must be of type integer").ThrowAsJavaScriptException();
            return;
        }
    }
}
//---------------------------------------------------------------------------
void S7Client::ParametersCheck(int DBNumber, int Start, int WordSize)
{
}
//---------------------------------------------------------------------------
void S7Client::ParametersCheck(int Area, int DBNumber, int Start, int Amount, int WordLen)
{
}
//---------------------------------------------------------------------------
int S7Client::GetWordSize(int WordLen)
{
    switch (WordLen)
    {
    case S7WLBit:
    case S7WLByte:
        return 1;
    case S7WLWord:
    case S7WLCounter:
    case S7WLTimer:
        return 2;
    case S7WLDWord:
    case S7WLReal:
        return 4;
    default:
        return 0;
    }
}
//---------------------------------------------------------------------------