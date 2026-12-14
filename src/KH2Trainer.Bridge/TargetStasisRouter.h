#pragma once
#include <windows.h>
#include <intrin.h>
#include <stdint.h>
#include <string.h>

// A direct CALL to a resident, near, tail-jump stub. No exception handler,
// copied prologue, stack rewrite, or per-Actor publication synchronization.
// Install/Restore are permitted only at the verified post-Update safe point.
namespace target_stasis_router {
constexpr uintptr_t CallRva=0x3BFDD5,OriginalRva=0x3BAAD0,ReturnRva=CallRva+5,WindowRva=0x3BFDD0;
static_assert((WindowRva&15)==0&&(CallRva&63)+5<=64,"Atomic window and CALL cache-line bounds");
enum class Error:unsigned {None,Arguments,Memory,Bytes,Pin,Capacity,Protect,Foreign,Flush,Thread};
class Router final {
    uintptr_t module=0,target=0,stub=0;DWORD thread=0;
    BYTE before[16]{},after[16]{};
    bool owned=false,protectionPending=false,flushPending=false,exposed=false;
    Error error=Error::None;
#ifdef KH2_TARGET_STASIS_ROUTER_TESTS
public:
    bool testPrivateSource=true,testPinFail=false,testAllocationFail=false,testFlushFail=false;
    int testProtectCalls=0,testProtectFail=-1,testProtectFail2=-1;
    void(*testBeforeCas)(uintptr_t)=nullptr;void(*testAfterCas)(uintptr_t)=nullptr;
private:
#endif
    bool Source(bool writing=false)const {
        MEMORY_BASIC_INFORMATION m{};const uintptr_t p=module+WindowRva;
        if(!module||VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))!=sizeof(m)||m.State!=MEM_COMMIT||
           reinterpret_cast<uintptr_t>(m.AllocationBase)!=module)return false;
        bool type=m.Type==MEM_IMAGE;
#ifdef KH2_TARGET_STASIS_ROUTER_TESTS
        type|=testPrivateSource&&m.Type==MEM_PRIVATE;
#endif
        const uintptr_t begin=reinterpret_cast<uintptr_t>(m.BaseAddress);
        return type&&begin<=p&&m.RegionSize<=UINTPTR_MAX-begin&&p+16<=begin+m.RegionSize&&
            (m.Protect==PAGE_EXECUTE_READ||(writing&&m.Protect==PAGE_EXECUTE_READWRITE));
    }
    bool Equals(const BYTE* expected)const {__try{return !memcmp(reinterpret_cast<void*>(module+WindowRva),expected,16);}
        __except(EXCEPTION_EXECUTE_HANDLER){return false;}}
    bool StubValid()const{MEMORY_BASIC_INFORMATION m{};
        if(!stub||VirtualQuery(reinterpret_cast<void*>(stub),&m,sizeof(m))!=sizeof(m)||m.State!=MEM_COMMIT||
           reinterpret_cast<uintptr_t>(m.AllocationBase)!=stub||m.Protect!=PAGE_EXECUTE_READ)return false;
        BYTE code[12]={0x48,0xb8};memcpy(code+2,&target,8);code[10]=0xff;code[11]=0xe0;
        __try{return !memcmp(reinterpret_cast<void*>(stub),code,12);}__except(EXCEPTION_EXECUTE_HANDLER){return false;}}
    bool Protect(DWORD value){
#ifdef KH2_TARGET_STASIS_ROUTER_TESTS
        const int n=testProtectCalls++;if(n==testProtectFail||n==testProtectFail2)return false;
#endif
        DWORD old=0;return VirtualProtect(reinterpret_cast<void*>(module+WindowRva),16,value,&old)!=FALSE;
    }
    bool Flush(){
#ifdef KH2_TARGET_STASIS_ROUTER_TESTS
        if(testFlushFail)return false;
#endif
        return FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(module+WindowRva),16)!=FALSE;
    }
    bool Pin(uintptr_t address,bool source){
#ifdef KH2_TARGET_STASIS_ROUTER_TESTS
        if(testPinFail)return false;if(source&&testPrivateSource)return true;
#else
        (void)source;
#endif
        HMODULE h=nullptr;return GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS|GET_MODULE_HANDLE_EX_FLAG_PIN,
            reinterpret_cast<LPCWSTR>(address),&h)!=FALSE;
    }
    bool RestoreProtection(){if(!protectionPending)return true;MEMORY_BASIC_INFORMATION m{};
        if(VirtualQuery(reinterpret_cast<void*>(module+WindowRva),&m,sizeof(m))!=sizeof(m)||m.State!=MEM_COMMIT||
           reinterpret_cast<uintptr_t>(m.AllocationBase)!=module)return false;
        // Only the temporary RWX transition made here belongs to this router.
        if(m.Protect!=PAGE_EXECUTE_READWRITE){protectionPending=false;return true;}
        if(!Protect(PAGE_EXECUTE_READ)){error=Error::Protect;return false;}protectionPending=false;return true;}
    bool Near(){
#ifdef KH2_TARGET_STASIS_ROUTER_TESTS
        if(testAllocationFail)return false;
#endif
        const uintptr_t center=module+ReturnRva,lo=center>0x7fff0000?center-0x7fff0000:0x10000;
        const uintptr_t hi=center<UINTPTR_MAX-0x7fff0000?center+0x7fff0000:UINTPTR_MAX-0x10000;
        SYSTEM_INFO info{};GetSystemInfo(&info);const uintptr_t gran=info.dwAllocationGranularity;
        uintptr_t p=(lo+gran-1)&~(gran-1);
        for(unsigned attempts=0;p<hi&&attempts<4096;++attempts){MEMORY_BASIC_INFORMATION m{};
            if(VirtualQuery(reinterpret_cast<void*>(p),&m,sizeof(m))!=sizeof(m))break;
            const uintptr_t start=reinterpret_cast<uintptr_t>(m.BaseAddress);
            if(m.RegionSize>UINTPTR_MAX-start)break;const uintptr_t end=start+m.RegionSize;
            if(m.State==MEM_FREE&&p+gran>=p&&p+gran<=end&&p+gran<=hi){
                void* memory=VirtualAlloc(reinterpret_cast<void*>(p),gran,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
                if(memory){stub=reinterpret_cast<uintptr_t>(memory);break;}}
            if(end<=p||end>UINTPTR_MAX-gran)break;p=(end+gran-1)&~(gran-1);
        }
        if(!stub)return false;
        BYTE code[12]={0x48,0xb8};memcpy(code+2,&target,8);code[10]=0xff;code[11]=0xe0;
        memcpy(reinterpret_cast<void*>(stub),code,sizeof(code));DWORD old=0;
        if(!VirtualProtect(reinterpret_cast<void*>(stub),12,PAGE_EXECUTE_READ,&old)||
           !FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(stub),12)){
            VirtualFree(reinterpret_cast<void*>(stub),0,MEM_RELEASE);stub=0;return false;}
        return true;
    }
    bool Swap(const BYTE* expected,const BYTE* replacement){
        __declspec(align(16)) LONG64 compare[2]{};LONG64 value[2]{};
        memcpy(compare,expected,16);memcpy(value,replacement,16);
#ifdef KH2_TARGET_STASIS_ROUTER_TESTS
        if(testBeforeCas)testBeforeCas(module+WindowRva);
#endif
        const bool changed=_InterlockedCompareExchange128(reinterpret_cast<volatile LONG64*>(module+WindowRva),value[1],value[0],compare)!=0;
#ifdef KH2_TARGET_STASIS_ROUTER_TESTS
        if(testAfterCas)testAfterCas(module+WindowRva);
#endif
        return changed;
    }
public:
    uintptr_t OriginalAddress()const{return module?module+OriginalRva:0;}
    uintptr_t StubAddress()const{return stub;}
    bool Owned()const{return owned&&module&&Equals(after);}
    bool Verify()const{return Owned()&&Source()&&StubValid()&&!protectionPending&&!flushPending;}
    bool Pending()const{return owned||protectionPending||flushPending;}
    Error LastError()const{return error;}
    bool Prepare(uintptr_t base,uintptr_t callback,const BYTE expected[16]){
        if(!base||!callback||!expected||base>UINTPTR_MAX-ReturnRva||!IsProcessorFeaturePresent(PF_COMPARE_EXCHANGE128)){
            error=Error::Arguments;return false;}
        if(module){if(module!=base||target!=callback||thread!=GetCurrentThreadId()){error=Error::Arguments;return false;}
            return StubValid()&&!Pending()&&Source()&&Equals(before);}
        module=base;target=callback;thread=GetCurrentThreadId();memcpy(before,expected,16);memcpy(after,before,16);
        int32_t displacement=0;memcpy(&displacement,before+6,4);
        if(before[5]!=0xe8||base+ReturnRva+displacement!=base+OriginalRva||!Source()||!Equals(before)){
            error=Error::Bytes;module=target=0;return false;}
        if(!Pin(callback,false)||!Pin(base,true)){error=Error::Pin;module=target=0;return false;}
        if(!Near()){error=Error::Capacity;module=target=0;return false;}
        const intptr_t distance=static_cast<intptr_t>(stub)-static_cast<intptr_t>(base+ReturnRva);
        if(distance<INT32_MIN||distance>INT32_MAX){error=Error::Capacity;return false;}
        displacement=static_cast<int32_t>(distance);memcpy(after+6,&displacement,4);error=Error::None;return true;
    }
    bool Install(bool quiescent){
        if(!quiescent||thread!=GetCurrentThreadId()){error=Error::Thread;return false;}
        if(!module||!StubValid()||Pending()||!Source()||!Equals(before)){error=Error::Bytes;return false;}
        if(!Protect(PAGE_EXECUTE_READWRITE)){error=Error::Protect;return false;}protectionPending=true;
        bool changed=false;__try{if(Source(true))changed=Swap(before,after);}
        __finally{owned=Equals(after);if(changed||owned){exposed=true;flushPending=true;}RestoreProtection();}
        if(flushPending&&Flush())flushPending=false;
        if(!changed){error=Error::Foreign;return false;}
        if(protectionPending){error=Error::Protect;return false;}if(flushPending){error=Error::Flush;return false;}
        error=Error::None;return true;
    }
    bool Restore(bool quiescent){
        if(!Pending())return true;if(!quiescent||thread!=GetCurrentThreadId()){error=Error::Thread;return false;}
        if(owned&&!Equals(after)){owned=false;error=Error::Foreign;}
        if(owned){if(!Source(true)||!Protect(PAGE_EXECUTE_READWRITE)){error=Error::Protect;return false;}protectionPending=true;
            __try{if(Source(true)){const bool changed=Swap(after,before);if(changed)flushPending=true;}}
            __finally{owned=Equals(after);RestoreProtection();}}
        RestoreProtection();if(flushPending&&Flush())flushPending=false;
        return !Pending();
    }
    // No destructor cleanup: the callback module and RX stub deliberately remain
    // resident after exposure, so a delayed original CALL cannot enter freed code.
};
}
