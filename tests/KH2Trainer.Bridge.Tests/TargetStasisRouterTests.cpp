#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define KH2_TARGET_STASIS_ROUTER_TESTS
#define KH2_GUMMI_INPUT_ROUTER_TESTS
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "../../src/KH2Trainer.Bridge/TargetStasisRouter.h"
#include "../../src/KH2Trainer.Bridge/GummiInputRouter.h"
#include "../../src/KH2Trainer.Bridge/TargetStasisPins.inl"
namespace {
namespace ts=target_stasis_router;
using Fn=BYTE(__fastcall*)(uintptr_t);
unsigned checks=0,failures=0,calls=0,routed=0;bool active=true;uintptr_t expectedReturn=0,lastReturn=0;ts::Router* current=nullptr;
void Check(bool okay,const char* text){++checks;if(!okay){++failures;printf("FAIL %s\n",text);}}
__declspec(noinline) BYTE __fastcall Native(uintptr_t value){++calls;return BYTE(value&1);}
__declspec(noinline) BYTE __fastcall Callback(uintptr_t value){lastReturn=reinterpret_cast<uintptr_t>(_ReturnAddress());++routed;
    return reinterpret_cast<Fn>(current->OriginalAddress())(value)|(active&&value==2?1:0);}
void Write(uintptr_t p,const void* bytes,SIZE_T n){DWORD old=0;VirtualProtect(reinterpret_cast<void*>(p),n,PAGE_EXECUTE_READWRITE,&old);
    memcpy(reinterpret_cast<void*>(p),bytes,n);VirtualProtect(reinterpret_cast<void*>(p),n,old,&old);FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(p),n);}
uintptr_t Image(){const uintptr_t base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x400000,MEM_COMMIT|MEM_RESERVE,PAGE_READWRITE));
    if(!base)abort();const BYTE entry[]={0x53,0x48,0x83,0xec,0x20,0x48,0x89,0xcb,0xeb,0x08};
    memcpy(reinterpret_cast<void*>(base+0x3BFDC0),entry,sizeof(entry));
    memcpy(reinterpret_cast<void*>(base+ts::WindowRva),target_stasis_pins::Window,16);
    // Keep the entire original JNE (its final displacement bytes lie after the
    // CAS window); both branches return via balanced original-style epilogues.
    const BYTE tail[]={0,0};memcpy(reinterpret_cast<void*>(base+0x3BFDE0),tail,2);
    const BYTE epilogue[]={0x48,0x83,0xc4,0x20,0x5b,0xc3};
    memcpy(reinterpret_cast<void*>(base+0x3BFDE2),epilogue,sizeof(epilogue));memcpy(reinterpret_cast<void*>(base+0x3BFF5E),epilogue,sizeof(epilogue));
    BYTE jump[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};const uintptr_t native=reinterpret_cast<uintptr_t>(Native);memcpy(jump+2,&native,8);
    memcpy(reinterpret_cast<void*>(base+ts::OriginalRva),jump,sizeof(jump));DWORD old=0;
    Check(VirtualProtect(reinterpret_cast<void*>(base),0x400000,PAGE_EXECUTE_READ,&old)!=FALSE,"private source RX");return base;}
void Release(uintptr_t base){VirtualFree(reinterpret_cast<void*>(base),0,MEM_RELEASE);}
void ForeignBefore(uintptr_t window){reinterpret_cast<BYTE*>(window)[0]^=1;}
void ThrowAfter(uintptr_t){RaiseException(0xE1234567,0,0,nullptr);}
bool InstallFault(ts::Router& r){bool caught=false;__try{r.Install(true);}__except(GetExceptionCode()==0xE1234567?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){caught=true;}return caught;}
DWORD WINAPI OtherThread(void* p){auto* r=static_cast<ts::Router*>(p);return r->Install(true)?1:0;}
void Cases(){
    uintptr_t b=Image();ts::Router r;current=&r;Fn call=reinterpret_cast<Fn>(b+0x3BFDC0);calls=routed=0;active=true;
    Check(call(0)==0&&call(1)==1&&calls==2,"unmodified real CALL and both native branches");
    Check(r.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window),"resident near stub prepared");
    Check(!r.Install(false)&&!r.Pending(),"nonquiescent publication refused");
    HANDLE th=CreateThread(nullptr,0,OtherThread,&r,0,nullptr);WaitForSingleObject(th,INFINITE);DWORD code=1;GetExitCodeThread(th,&code);CloseHandle(th);
    Check(code==0&&!r.Pending(),"foreign publication thread refused");
    Check(r.Install(true)&&r.Verify(),"atomic complete window installed");expectedReturn=b+ts::ReturnRva;
    for(unsigned i=0;i<1000;++i){Check(call(i)==BYTE((i&1)||(i==2)),"direct routed boolean/ABI");Check(lastReturn==expectedReturn,"tail jump preserves exact original return address");}
    Check(calls==1002&&routed==1000,"exactly one native call per routed invocation");
    Check(!r.Restore(false)&&r.Pending(),"nonquiescent removal deferred");Check(r.Restore(true)&&!r.Pending(),"source fully restored");
    Check(!memcmp(reinterpret_cast<void*>(b+ts::WindowRva),target_stasis_pins::Window,16),"all original neighboring bytes restored");
    active=false;const unsigned prior=calls;Check(reinterpret_cast<Fn>(r.StubAddress())(2)==0&&calls==prior+1,"late resident stub forwards original once after removal");
    Check(r.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window)&&r.Install(true),"same router reuses resident stub");
    BYTE foreign=0x90;Write(b+ts::WindowRva,&foreign,1);Check(!r.Verify()&&r.Restore(true)&&!r.Pending(),"foreign window preserved and ownership relinquished");
    Check(*reinterpret_cast<BYTE*>(b+ts::WindowRva)==foreign,"cleanup never overwrites foreign adjacent byte");
    Check(call(2)==0,"foreign-owned retained CALL still has safe resident forwarder");Release(b);
    for(int failure=0;failure<2;++failure){b=Image();ts::Router f;current=&f;Check(f.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window),"failure fixture prepared");
        f.testProtectFail=failure;Check(!f.Install(true),"protection failure reported");f.testProtectFail=-1;Check(f.Restore(true)&&!f.Pending(),"failed publication fully cleaned");Release(b);}
    b=Image();ts::Router fl;current=&fl;Check(fl.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window),"flush fixture prepared");fl.testFlushFail=true;
    Check(!fl.Install(true)&&fl.Pending()&&!fl.Verify(),"flush failure remains pending");Check(!fl.Restore(true)&&fl.Pending(),"unconfirmed flush keeps cleanup pending");fl.testFlushFail=false;
    Check(fl.Restore(true)&&!fl.Pending(),"flush retry confirms cleanup");Release(b);
    b=Image();ts::Router cf;current=&cf;Check(cf.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window),"CAS fixture prepared");cf.testBeforeCas=ForeignBefore;
    Check(!cf.Install(true)&&!cf.Pending(),"whole-window CAS rejects foreign neighboring change");Release(b);
    b=Image();ts::Router se;current=&se;Check(se.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window),"SEH fixture prepared");se.testAfterCas=ThrowAfter;
    Check(InstallFault(se)&&se.Pending(),"post-CAS exception preserves actual ownership");se.testAfterCas=nullptr;Check(se.Restore(true)&&!se.Pending(),"SEH ownership still cleans up");Release(b);
    b=Image();ts::Router sb;current=&sb;Check(sb.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window),"stub fixture prepared");foreign=0x90;Write(sb.StubAddress(),&foreign,1);
    Check(!sb.Install(true)&&!sb.Pending(),"mutated resident stub cannot be published");Release(b);
    b=Image();ts::Router np;np.testPinFail=true;Check(!np.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window)&&!np.Pending(),"pin failure rejects before publication");Release(b);
    b=Image();ts::Router na;na.testAllocationFail=true;Check(!na.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window)&&!na.Pending(),"near allocation failure rejects");Release(b);
}
double Bench(Fn fn,unsigned count){LARGE_INTEGER begin{},end{},frequency{};QueryPerformanceFrequency(&frequency);QueryPerformanceCounter(&begin);
    volatile unsigned total=0;for(unsigned i=0;i<count;++i)total+=fn(i&1);QueryPerformanceCounter(&end);Check(total==count/2,"benchmark semantic result");return double(end.QuadPart-begin.QuadPart)*1.e9/double(frequency.QuadPart)/count;}
void Benchmark(){const uintptr_t b=Image();ts::Router r;current=&r;active=false;Fn call=reinterpret_cast<Fn>(b+0x3BFDC0);
    const double baseline=Bench(call,1000000);Check(r.Prepare(b,reinterpret_cast<uintptr_t>(Callback),target_stasis_pins::Window)&&r.Install(true),"benchmark direct route installed");
    const double direct=Bench(call,1000000);Check(r.Restore(true),"benchmark route restored");
    printf("PRIVATE_BENCH baseline_ns=%.2f direct_forward_ns=%.2f overhead_ns=%.2f; no live-FPS inference\n",baseline,direct,direct-baseline);Release(b);}
}
int main(){Cases();Benchmark();printf("TargetStasisRouterTests: %u checks, %u failures\n",checks,failures);return failures?1:0;}
