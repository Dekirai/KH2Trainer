#pragma once
#include <windows.h>
#include <intrin.h>
#include <stdint.h>
#include <string.h>

// One-byte interception of the existing CALL. The callee is never patched and
// no copied prologue or generated unwind image is required. The route, module
// and handler remain resident after publication, including successful restore.
namespace gummi_input_router {
constexpr uintptr_t CallRva=0x1FD26C,OriginalRva=0x1FE860,ReturnRva=CallRva+5;
enum class Error:unsigned {None,Arguments,Memory,Bytes,Debugger,Pin,Handler,Protect,Foreign,Flush,Stack};
template<uintptr_t Site,uintptr_t Callee> class CallRouter final {
    static constexpr uintptr_t CallRva=Site,OriginalRva=Callee,ReturnRva=Site+5;
    uintptr_t module=0,entry=0,target=0;BYTE original[5]{};
    // Publication: 0 never installed, 1 first CAS unresolved, 2 installed at
    // least once. State 2 remains resident for exceptions raised before restore.
    PVOID handler=nullptr;volatile LONG owned=0,exposed=0,publisher=0;bool protectionPending=false,flushPending=false;
    Error error=Error::None;
    inline static CallRouter* volatile active=nullptr;
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
public:
    bool testPrivateSource=true,testDebugger=false,testPinFail=false,testHandlerFail=false,testFlushFail=false;
    int testProtectCalls=0,testProtectFail=-1,testProtectFail2=-1;
    uintptr_t testStackLow=0,testStackHigh=0;
    void(*testBeforeCas)(uintptr_t)=nullptr;
    void(*testAfterCas)(uintptr_t)=nullptr;volatile LONG testWaiting=0;
private:
#endif
    static LONG Load(volatile LONG& p){return InterlockedCompareExchange(&p,0,0);}
    bool Debugger()const{
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
        return testDebugger;
#else
        return IsDebuggerPresent()!=FALSE;
#endif
    }
    bool Source(bool writing=false)const{
        MEMORY_BASIC_INFORMATION m{};
        if(!entry||VirtualQuery(reinterpret_cast<void*>(entry),&m,sizeof(m))!=sizeof(m)||m.State!=MEM_COMMIT||
           reinterpret_cast<uintptr_t>(m.AllocationBase)!=module)return false;
        bool type=m.Type==MEM_IMAGE;
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
        type|=testPrivateSource&&m.Type==MEM_PRIVATE;
#endif
        const uintptr_t begin=reinterpret_cast<uintptr_t>(m.BaseAddress);
        return type&&begin<=entry&&m.RegionSize<=UINTPTR_MAX-begin&&entry+5<=begin+m.RegionSize&&
            (m.Protect==PAGE_EXECUTE_READ||(writing&&m.Protect==PAGE_EXECUTE_READWRITE));
    }
    bool Operands()const{__try{return !memcmp(reinterpret_cast<void*>(entry+1),original+1,4);}
        __except(EXCEPTION_EXECUTE_HANDLER){return false;}}
    bool Protect(DWORD value){
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
        const int n=testProtectCalls++;if(n==testProtectFail||n==testProtectFail2)return false;
#endif
        DWORD unused=0;return VirtualProtect(reinterpret_cast<void*>(entry),1,value,&unused)!=FALSE;
    }
    bool Flush(){
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
        if(testFlushFail)return false;
#endif
        return FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(entry),1)!=FALSE;
    }
    bool RestoreProtection(){
        if(!protectionPending)return true;MEMORY_BASIC_INFORMATION m{};
        if(VirtualQuery(reinterpret_cast<void*>(entry),&m,sizeof(m))!=sizeof(m)||m.State!=MEM_COMMIT||
           reinterpret_cast<uintptr_t>(m.AllocationBase)!=module)return false;
        if(m.Protect!=PAGE_EXECUTE_READWRITE){
            // RX already satisfies our restoration; any other protection was
            // changed by another writer and is not our RWX transition to undo.
            protectionPending=false;return true;
        }
        if(!Protect(PAGE_EXECUTE_READ)){error=Error::Protect;return false;}
        protectionPending=false;return true;
    }
    bool Pin(uintptr_t address,bool source){
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
        if(testPinFail)return false;if(source&&testPrivateSource)return true;
#else
        (void)source;
#endif
        HMODULE h=nullptr;return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(address),&h)!=FALSE;
    }
    static LONG WINAPI Handle(PEXCEPTION_POINTERS info)noexcept{
        CallRouter* r=static_cast<CallRouter*>(InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(&active),nullptr,nullptr));
        if(!r||!info||!info->ExceptionRecord||!info->ContextRecord)return EXCEPTION_CONTINUE_SEARCH;
        const auto* e=info->ExceptionRecord;auto* c=info->ContextRecord;
        if(e->ExceptionCode!=EXCEPTION_BREAKPOINT||e->ExceptionFlags||
           (c->ContextFlags&CONTEXT_CONTROL)!=CONTEXT_CONTROL||
           reinterpret_cast<uintptr_t>(e->ExceptionAddress)!=r->entry||c->Rip!=r->entry)return EXCEPTION_CONTINUE_SEARCH;
        LONG publication=Load(r->exposed);
        if(publication==1){
            // On another CPU the trap may win the interval between our byte
            // CAS and publication of its result. Wait for that result, never
            // infer ownership merely from seeing CC. On the publisher itself
            // a synchronous pre-CAS callback cannot be our installed CALL.
            if(DWORD(Load(r->publisher))==GetCurrentThreadId())return EXCEPTION_CONTINUE_SEARCH;
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
            InterlockedIncrement(&r->testWaiting);
#endif
            unsigned spins=0;do{if(++spins<64)YieldProcessor();else SwitchToThread();publication=Load(r->exposed);}while(publication==1);
        }
        if(publication!=2)return EXCEPTION_CONTINUE_SEARCH;
        // Status/current byte are intentionally not gates: an INT3 already
        // raised before restoration must still execute its original CALL once.
        const NT_TIB* tib=reinterpret_cast<const NT_TIB*>(NtCurrentTeb());
        uintptr_t low=reinterpret_cast<uintptr_t>(tib->StackLimit),high=reinterpret_cast<uintptr_t>(tib->StackBase);
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
        if(r->testStackLow){low=r->testStackLow;high=r->testStackHigh;}
#endif
        const uintptr_t sp=static_cast<uintptr_t>(c->Rsp);
        if((sp&15)||low>UINTPTR_MAX-8||sp<low+8||sp>high)return EXCEPTION_CONTINUE_SEARCH;
        MEMORY_BASIC_INFORMATION m{};const uintptr_t pushed=sp-8;
        if(VirtualQuery(reinterpret_cast<void*>(pushed),&m,sizeof(m))!=sizeof(m)||m.State!=MEM_COMMIT||
           (m.Protect&(PAGE_GUARD|PAGE_NOACCESS))||
           ((m.Protect&255)!=PAGE_READWRITE&&(m.Protect&255)!=PAGE_WRITECOPY))return EXCEPTION_CONTINUE_SEARCH;
        const uintptr_t page=reinterpret_cast<uintptr_t>(m.BaseAddress);
        if(page>pushed||m.RegionSize>UINTPTR_MAX-page||sp>page+m.RegionSize)return EXCEPTION_CONTINUE_SEARCH;
        __try{*reinterpret_cast<uintptr_t*>(pushed)=r->module+ReturnRva;}
        __except(EXCEPTION_EXECUTE_HANDLER){return EXCEPTION_CONTINUE_SEARCH;}
        c->Rsp=pushed;c->Rip=r->target;return EXCEPTION_CONTINUE_EXECUTION;
    }
public:
    CallRouter()=default;CallRouter(const CallRouter&)=delete;CallRouter&operator=(const CallRouter&)=delete;
    uintptr_t Base()const{return module;}
    uintptr_t OriginalAddress()const{return module?module+OriginalRva:0;}
    Error LastError()const{return error;}
    bool Owned(){return Load(owned)!=0;}
    bool Pending(){return Owned()||protectionPending||flushPending;}
    bool Prepared()const{return handler!=nullptr;}
    bool ReadyToInstall(){return entry&&!Pending()&&!Debugger()&&Source()&&Operands()&&*reinterpret_cast<BYTE*>(entry)==0xe8;}
    bool Verify(){return Owned()&&!protectionPending&&!flushPending&&Source()&&Operands()&&*reinterpret_cast<BYTE*>(entry)==0xcc;}
    bool Prepare(uintptr_t sourceBase,uintptr_t callback){
        if(module)return module==sourceBase&&target==callback&&handler!=nullptr;
        if(!sourceBase||sourceBase>UINTPTR_MAX-ReturnRva||!callback){error=Error::Arguments;return false;}
        if(Debugger()){error=Error::Debugger;return false;}
        module=sourceBase;entry=sourceBase+CallRva;target=callback;
        const int32_t distance=static_cast<int32_t>(int64_t(OriginalRva)-int64_t(ReturnRva));original[0]=0xe8;memcpy(original+1,&distance,4);
        if(!Source()||!Operands()||*reinterpret_cast<BYTE*>(entry)!=0xe8){error=Error::Bytes;module=entry=target=0;return false;}
        if(!Pin(entry,true)||!Pin(callback,false)||!Pin(reinterpret_cast<uintptr_t>(Handle),false)){error=Error::Pin;module=entry=target=0;return false;}
        if(InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(&active),this,nullptr)!=nullptr){error=Error::Handler;module=entry=target=0;return false;}
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
        if(!testHandlerFail)
#endif
            handler=AddVectoredExceptionHandler(1,Handle);
        if(!handler){InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(&active),nullptr,this);error=Error::Handler;module=entry=target=0;return false;}
        return true;
    }
    bool Install(){
        if(!ReadyToInstall()){error=Error::Bytes;return false;}
        if(!Protect(PAGE_EXECUTE_READWRITE)){error=Error::Protect;return false;}protectionPending=true;
        bool changed=false,first=false,faulted=false;
        __try{if(Source(true)&&Operands()&&*reinterpret_cast<BYTE*>(entry)==0xe8){
            first=Load(exposed)==0;if(first){InterlockedExchange(&publisher,LONG(GetCurrentThreadId()));InterlockedExchange(&exposed,1);}
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
            if(testBeforeCas)testBeforeCas(entry);
#endif
            changed=_InterlockedCompareExchange8(reinterpret_cast<volatile char*>(entry),char(-52),char(-24))==char(-24);
            if(changed){InterlockedExchange(&owned,1);flushPending=true;}
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
            if(changed&&testAfterCas)testAfterCas(entry);
#endif
            if(first)InterlockedExchange(&exposed,changed?2:0);}}
        __except(EXCEPTION_EXECUTE_HANDLER){faulted=true;}
        if(first&&Load(exposed)==1)InterlockedExchange(&exposed,changed?2:0);
        RestoreProtection();
        if(flushPending&&Flush())flushPending=false;
        if(faulted||!changed||protectionPending||flushPending){error=faulted?Error::Memory:!changed?Error::Foreign:protectionPending?Error::Protect:Error::Flush;Restore();return false;}
        error=Error::None;return Verify();
    }
    bool Restore(){
        if(!module)return true;
        if(Owned()){
            if(!Source(protectionPending)){error=Error::Memory;return false;}
            const BYTE first=*reinterpret_cast<BYTE*>(entry);
            if(first!=0xcc)InterlockedExchange(&owned,0); // A foreign opcode is never overwritten.
            else{
                // Changed displacement with our INT3 still in place remains an
                // inert resident route until the original operand bytes return.
                if(!Operands()){error=Error::Foreign;return false;}
                if(!Protect(PAGE_EXECUTE_READWRITE)){error=Error::Protect;return false;}protectionPending=true;
                const char prior=_InterlockedCompareExchange8(reinterpret_cast<volatile char*>(entry),char(-24),char(-52));
                if(prior==char(-52))flushPending=true;
                InterlockedExchange(&owned,0);
            }
        }
        RestoreProtection();
        if(flushPending){if(Flush())flushPending=false;else error=Error::Flush;}
        return !Pending();
    }
#ifdef KH2_GUMMI_INPUT_ROUTER_TESTS
    static LONG TestHandle(PEXCEPTION_POINTERS p){return Handle(p);}
    // Test-only: caller must join every fixture invocation before unloading.
    bool TestRemoveAfterJoin(){testProtectFail=testProtectFail2=-1;testFlushFail=false;if(!Restore())return false;
        if(handler&&!RemoveVectoredExceptionHandler(handler))return false;handler=nullptr;
        InterlockedCompareExchangePointer(reinterpret_cast<void* volatile*>(&active),nullptr,this);return true;}
#endif
};
using Router=CallRouter<CallRva,OriginalRva>;
using FollowRouter=CallRouter<0x1FEB30,0x1F0160>;
using FactoryRouter=CallRouter<0x1E1CA3,0x1FCF00>;
}
