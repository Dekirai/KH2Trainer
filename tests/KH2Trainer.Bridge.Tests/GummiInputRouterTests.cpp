#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#define KH2_GUMMI_INPUT_ROUTER_TESTS
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "../../src/KH2Trainer.Bridge/GummiInputRouter.h"
namespace {
using gummi_input_router::Router;
using Fn=uint64_t(__fastcall*)(uint64_t,uint64_t,uint64_t);
Router* current=nullptr;uintptr_t base=0;volatile LONG originals=0,wrappers=0,bad=0;unsigned checks=0,failures=0;
void Check(bool good,const char* name){++checks;if(!good){++failures;printf("FAIL %s\n",name);}}
uint64_t __fastcall Wrapper(uint64_t a,uint64_t b,uint64_t c){InterlockedIncrement(&wrappers);return reinterpret_cast<Fn>(current->OriginalAddress())(a,b,c);}
Fn Entry(){return reinterpret_cast<Fn>(base+gummi_input_router::CallRva-4);}
void Write(uintptr_t at,const void* source,SIZE_T n){DWORD old=0,unused=0;VirtualProtect(reinterpret_cast<void*>(at),n,PAGE_EXECUTE_READWRITE,&old);
    memcpy(reinterpret_cast<void*>(at),source,n);VirtualProtect(reinterpret_cast<void*>(at),n,old,&unused);FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(at),n);}
void CallBytes(){BYTE call[5]={0xe8};const int32_t rel=int32_t(int64_t(gummi_input_router::OriginalRva)-int64_t(gummi_input_router::ReturnRva));memcpy(call+1,&rel,4);Write(base+gummi_input_router::CallRva,call,5);}
DWORD WINAPI Worker(void*){for(unsigned i=0;i<20000;++i)if(Entry()(i,11,7)!=i+18)InterlockedIncrement(&bad);return 0;}
void ForeignBefore(uintptr_t address){*reinterpret_cast<BYTE*>(address)=0x90;}
HANDLE publicationWorker=nullptr;volatile LONG foreignTraps=0,publicationResult=0;
DWORD WINAPI PublicationCaller(void*){__try{if(Entry()(1,2,3)==6)InterlockedIncrement(&publicationResult);}
    __except(GetExceptionCode()==EXCEPTION_BREAKPOINT?EXCEPTION_EXECUTE_HANDLER:EXCEPTION_CONTINUE_SEARCH){InterlockedIncrement(&foreignTraps);}return 0;}
void WaitForTrap(){publicationWorker=CreateThread(nullptr,0,PublicationCaller,nullptr,0,nullptr);const DWORD start=GetTickCount();
    while(!InterlockedCompareExchange(&current->testWaiting,0,0)&&DWORD(GetTickCount()-start)<5000)SwitchToThread();
    Check(current->testWaiting!=0,"parallel real exception waits for first publication result");}
void ForeignCCBefore(uintptr_t address){*reinterpret_cast<BYTE*>(address)=0xcc;
    alignas(16)uintptr_t stack[8]{};EXCEPTION_RECORD e{};CONTEXT c{};EXCEPTION_POINTERS p{&e,&c};
    e.ExceptionCode=EXCEPTION_BREAKPOINT;e.ExceptionAddress=reinterpret_cast<void*>(address);c.ContextFlags=CONTEXT_CONTROL;c.Rip=address;c.Rsp=reinterpret_cast<uintptr_t>(stack+4);
    const CONTEXT saved=c;Check(Router::TestHandle(&p)==EXCEPTION_CONTINUE_SEARCH&&!memcmp(&saved,&c,sizeof(c)),"publisher-thread pre-CAS foreign trap remains untouched");WaitForTrap();}
void OwnAfter(uintptr_t){WaitForTrap();}
void FaultBefore(uintptr_t address){ForeignCCBefore(address);RaiseException(0xE2345678,0,0,nullptr);}
void FaultAfter(uintptr_t address){OwnAfter(address);RaiseException(0xE2345678,0,0,nullptr);}
gummi_input_router::FollowRouter* followCurrent=nullptr;
gummi_input_router::FactoryRouter* factoryCurrent=nullptr;
uint64_t __fastcall FollowWrapper(uint64_t a,uint64_t b,uint64_t c){InterlockedIncrement(&wrappers);return reinterpret_cast<Fn>(followCurrent->OriginalAddress())(a,b,c);}
uint64_t __fastcall FactoryWrapper(uint64_t a,uint64_t b,uint64_t c){InterlockedIncrement(&wrappers);return reinterpret_cast<Fn>(factoryCurrent->OriginalAddress())(a,b,c);}
void ThreeRoutes(){
    constexpr uintptr_t sites[3]={0x1E1CA3,0x1FD26C,0x1FEB30},callees[3]={0x1FCF00,0x1FE860,0x1F0160};
    const BYTE prolog[]={0x48,0x83,0xEC,0x28},epilog[]={0x48,0x83,0xC4,0x28,0xC3};
    RUNTIME_FUNCTION entries[3]{};
    for(unsigned i=0;i<3;++i){BYTE stub[]={0x48,0xB8,0,0,0,0,0,0,0,0,0xF0,0xFF,0x00,0x48,0x8B,0xC1,0x48,0x03,0xC2,0x4C,0x01,0xC0,0xC3};
        const uintptr_t counter=reinterpret_cast<uintptr_t>(&originals);memcpy(stub+2,&counter,8);Write(base+callees[i],stub,sizeof(stub));
        Write(base+sites[i]-4,prolog,sizeof(prolog));Write(base+sites[i]+5,epilog,sizeof(epilog));
        BYTE call[5]={0xe8};const int32_t distance=int32_t(int64_t(callees[i])-int64_t(sites[i]+5));memcpy(call+1,&distance,4);Write(base+sites[i],call,5);
        entries[i]={DWORD(sites[i]-4),DWORD(sites[i]+10),0x3D2500};
    }
    Check(RtlAddFunctionTable(entries,3,base)!=FALSE,"three independent original CALL fixtures have unwind metadata");
    Router input;gummi_input_router::FollowRouter follow;gummi_input_router::FactoryRouter factory;
    current=&input;followCurrent=&follow;factoryCurrent=&factory;
    Check(factory.Prepare(base,reinterpret_cast<uintptr_t>(FactoryWrapper))&&factory.Install(),"factory observer installs before either mutation route");
    Check(follow.Prepare(base,reinterpret_cast<uintptr_t>(FollowWrapper))&&follow.Install(),"optional follow route installs independently");
    Check(input.Prepare(base,reinterpret_cast<uintptr_t>(Wrapper))&&input.Install(),"input route installs last with independent static handler instance");
    const LONG count=originals,wrapped=wrappers;
    for(unsigned i=0;i<3;++i)Check(reinterpret_cast<Fn>(base+sites[i]-4)(i+1,10,20)==i+31,"actual Windows exception dispatch selects correct input/follow/factory route");
    Check(originals-count==3&&wrappers-wrapped==3,"all three routed calls reach the respective original exactly once");
    Check(input.Restore()&&factory.Verify()&&follow.Verify(),"input restoration does not release another route");
    Check(follow.Restore()&&factory.Verify(),"follow restoration preserves factory lifetime observer");
    Check(factory.Restore(),"factory observer is removed last");
    const LONG after=wrappers;
    for(unsigned i=0;i<3;++i)Check(reinterpret_cast<Fn>(base+sites[i]-4)(3,4,5)==12,"restored three sites execute native CALL");
    Check(wrappers==after,"resident handlers do not intercept restored foreign sites");
    Check(factory.Install(),"factory observer available before partial install failure");
    follow.testBeforeCas=ForeignBefore;Check(!follow.Install()&&factory.Verify(),"failed second route does not fabricate complete installation");
    Check(factory.Restore()&&!factory.Pending(),"partial installation can roll back factory independently");
    Check(*reinterpret_cast<BYTE*>(base+sites[2])==0x90,"partial rollback leaves foreign follow opcode untouched");
    const BYTE original=0xe8;Write(base+sites[2],&original,1);
    Check(input.TestRemoveAfterJoin()&&follow.TestRemoveAfterJoin()&&factory.TestRemoveAfterJoin(),"all test-only handlers removed after joined calls");
    RtlDeleteFunctionTable(entries);
}
}
int main(){
    base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x400000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));if(!base)return 2;
    BYTE stub[]={0x48,0xB8,0,0,0,0,0,0,0,0,0xF0,0xFF,0x00,0x48,0x8B,0xC1,0x48,0x03,0xC2,0x4C,0x01,0xC0,0xC3};
    const uintptr_t count=reinterpret_cast<uintptr_t>(&originals);memcpy(stub+2,&count,8);memcpy(reinterpret_cast<void*>(base+gummi_input_router::OriginalRva),stub,sizeof(stub));
    const BYTE prolog[]={0x48,0x83,0xEC,0x28},epilog[]={0x48,0x83,0xC4,0x28,0xC3};
    memcpy(reinterpret_cast<void*>(base+gummi_input_router::CallRva-4),prolog,sizeof(prolog));memcpy(reinterpret_cast<void*>(base+gummi_input_router::ReturnRva),epilog,sizeof(epilog));
    const BYTE unwind[]={1,4,1,0,4,0x42,0,0};memcpy(reinterpret_cast<void*>(base+0x3D2500),unwind,sizeof(unwind));
    RUNTIME_FUNCTION function{DWORD(gummi_input_router::CallRva-4),DWORD(gummi_input_router::ReturnRva+5),0x3D2500};
    Check(RtlAddFunctionTable(&function,1,base)!=FALSE,"local real CALL fixture has registered stack unwind metadata");
    DWORD old=0;VirtualProtect(reinterpret_cast<void*>(base),0x400000,PAGE_EXECUTE_READ,&old);CallBytes();
    {Router reject;reject.testDebugger=true;Check(!reject.Prepare(base,reinterpret_cast<uintptr_t>(Wrapper)),"debugger admission refused");}
    {Router reject;reject.testPinFail=true;Check(!reject.Prepare(base,reinterpret_cast<uintptr_t>(Wrapper)),"failed module pin never publishes hook");}
    {Router reject;reject.testHandlerFail=true;Check(!reject.Prepare(base,reinterpret_cast<uintptr_t>(Wrapper)),"failed handler publication leaves original CALL");}
    {Router first;current=&first;Check(first.Prepare(base,reinterpret_cast<uintptr_t>(Wrapper)),"prepare never-installed publication fixture");first.testBeforeCas=ForeignCCBefore;
        Check(!first.Install()&&!first.Owned()&&!first.Pending(),"lost first CAS does not publish a foreign INT3 route");
        WaitForSingleObject(publicationWorker,INFINITE);CloseHandle(publicationWorker);
        Check(foreignTraps==1&&!publicationResult&&!originals&&!wrappers,"parallel first foreign INT3 passes through resident handler without original call");
        CallBytes();first.testWaiting=0;first.testBeforeCas=FaultBefore;
        Check(!first.Install()&&!first.Owned()&&!first.Pending(),"SEH before first CAS resolves publication without taking foreign byte");
        WaitForSingleObject(publicationWorker,INFINITE);CloseHandle(publicationWorker);Check(foreignTraps==2&&!publicationResult,"SEH publication failure releases parallel handler to exception search");
        Check(first.TestRemoveAfterJoin(),"never-owned fixture removes only its test handler");CallBytes();}
    {Router first;current=&first;Check(first.Prepare(base,reinterpret_cast<uintptr_t>(Wrapper)),"prepare first successful-CAS SEH fixture");first.testAfterCas=FaultAfter;
        Check(!first.Install()&&!first.Owned()&&!first.Pending(),"SEH after successful CAS rolls back owned byte and resolves publication");
        WaitForSingleObject(publicationWorker,INFINITE);CloseHandle(publicationWorker);
        Check(publicationResult==1&&originals==1&&wrappers==1,"already-raised own exception remains routed through exceptional rollback");
        Check(first.TestRemoveAfterJoin(),"exceptional successful fixture is joined before removal");originals=wrappers=publicationResult=0;}
    Router r;current=&r;Check(r.Prepare(base,reinterpret_cast<uintptr_t>(Wrapper)),"real local source and image wrapper prepared");
    r.testAfterCas=OwnAfter;Check(r.Install(),"first successful publication resolves waiting genuine trap");WaitForSingleObject(publicationWorker,INFINITE);CloseHandle(publicationWorker);
    Check(publicationResult==1&&originals==1&&wrappers==1,"post-CAS real trap reaches original once after publication");r.testAfterCas=nullptr;Check(r.Restore(),"restore first concurrent publication");originals=wrappers=0;
    Check(Entry()(10,20,30)==60&&originals==1&&wrappers==0,"unmodified native CALL reaches leaf once");
    Check(r.Install()&&r.Verify(),"one-byte breakpoint installed on private test code");
    Check(Entry()(10,20,30)==60&&originals==2&&wrappers==1,"real Windows breakpoint emulates CALL and original once");
    Check(r.Restore()&&!r.Pending(),"restoration releases byte and page ownership");
    Check(Entry()(3,4,5)==12&&originals==3&&wrappers==1,"restored CALL bypasses resident handler");
    alignas(16)uintptr_t stack[8]{};r.testStackLow=reinterpret_cast<uintptr_t>(stack);r.testStackHigh=reinterpret_cast<uintptr_t>(stack+8);
    EXCEPTION_RECORD e{};CONTEXT c{};EXCEPTION_POINTERS p{&e,&c};
    auto Context=[&](){e={};c={};e.ExceptionCode=EXCEPTION_BREAKPOINT;e.ExceptionAddress=reinterpret_cast<void*>(base+gummi_input_router::CallRva);
        c.ContextFlags=CONTEXT_CONTROL;c.Rip=base+gummi_input_router::CallRva;c.Rsp=reinterpret_cast<uintptr_t>(stack+4);c.Rcx=111;c.Rdx=222;c.R8=333;};
    Context();const auto sp=c.Rsp;Check(Router::TestHandle(&p)==EXCEPTION_CONTINUE_EXECUTION&&c.Rsp==sp-8&&stack[3]==base+gummi_input_router::ReturnRva&&
        c.Rip==reinterpret_cast<uintptr_t>(Wrapper)&&c.Rcx==111&&c.Rdx==222&&c.R8==333,"already raised INT3 still routes after restore with exact stack/argument preservation");
    for(unsigned i=0;i<8;++i){Context();if(i==0)e.ExceptionCode=EXCEPTION_ACCESS_VIOLATION;if(i==1)e.ExceptionFlags=1;
        if(i==2)e.ExceptionAddress=reinterpret_cast<void*>(base);if(i==3)c.Rip++;if(i==4)c.ContextFlags=0;
        if(i==5)c.Rsp++;if(i==6)c.Rsp=r.testStackLow;if(i==7)c.Rsp=r.testStackHigh+16;
        const CONTEXT saved=c;Check(Router::TestHandle(&p)==EXCEPTION_CONTINUE_SEARCH&&!memcmp(&saved,&c,sizeof(c)),"unowned exception or invalid stack is left untouched");}
    r.testStackLow=r.testStackHigh=0;
    r.testProtectCalls=0;r.testProtectFail=1;r.testProtectFail2=2;
    Check(!r.Install()&&r.Owned()&&r.Pending()&&*reinterpret_cast<BYTE*>(base+gummi_input_router::CallRva)==0xcc,"double protection failure retains actual breakpoint ownership");
    Check(Entry()(1,2,3)==6,"failed installation remains a usable original-once route");
    r.testProtectFail=r.testProtectFail2=-1;Check(r.Restore()&&!r.Pending(),"pending installation rollback retries correctly");
    r.testFlushFail=true;Check(!r.Install()&&r.Pending()&&!r.Owned(),"failed flush remains pending after opcode restoration");
    r.testFlushFail=false;Check(r.Restore()&&!r.Pending(),"flush-only pending state drains");
    r.testBeforeCas=ForeignBefore;Check(!r.Install()&&!r.Owned()&&*reinterpret_cast<BYTE*>(base+gummi_input_router::CallRva)==0x90,"failed CAS preserves foreign opcode");r.testBeforeCas=nullptr;CallBytes();
    Check(r.Install(),"reacquire after foreign opcode was independently restored");BYTE foreign=0xe9;Write(base+gummi_input_router::CallRva,&foreign,1);
    Check(r.Restore()&&!r.Pending()&&*reinterpret_cast<BYTE*>(base+gummi_input_router::CallRva)==0xe9,"cleanup never overwrites foreign replacement opcode");CallBytes();
    Check(r.Install(),"install before protection takeover");DWORD previous=0;VirtualProtect(reinterpret_cast<void*>(base+gummi_input_router::CallRva),1,PAGE_EXECUTE_READWRITE,&previous);
    Check(!r.Restore()&&r.Pending(),"foreign RWX protection is not adopted or overwritten");MEMORY_BASIC_INFORMATION memory{};VirtualQuery(reinterpret_cast<void*>(base+gummi_input_router::CallRva),&memory,sizeof(memory));
    Check(memory.Protect==PAGE_EXECUTE_READWRITE,"foreign protection remains exact");VirtualProtect(reinterpret_cast<void*>(base+gummi_input_router::CallRva),1,previous,&old);Check(r.Restore(),"cleanup finishes after owner restores original protection");
    Check(r.Install(),"install before displacement takeover");BYTE operand=*reinterpret_cast<BYTE*>(base+gummi_input_router::CallRva+1);BYTE different=operand^1;Write(base+gummi_input_router::CallRva+1,&different,1);
    Check(!r.Restore()&&r.Pending()&&*reinterpret_cast<BYTE*>(base+gummi_input_router::CallRva+1)==different,"foreign operand retains inert route without altering foreign bytes");
    Check(Entry()(8,4,2)==14,"pending foreign operand still routes exact original callee");Write(base+gummi_input_router::CallRva+1,&operand,1);Check(r.Restore(),"original operands permit owned cleanup retry");
    const LONG before=originals;HANDLE threads[4]{};for(auto& thread:threads)thread=CreateThread(nullptr,0,Worker,nullptr,0,nullptr);
    for(unsigned i=0;i<100;++i){Check(r.Install(),"concurrent install");Check(r.Restore(),"concurrent restore");}
    WaitForMultipleObjects(4,threads,TRUE,INFINITE);for(auto thread:threads)CloseHandle(thread);
    Check(!bad&&originals-before==80000,"joined concurrent real callers each execute original exactly once across install/restore");
    Check(r.TestRemoveAfterJoin(),"test-only removal occurs after all calls joined");RtlDeleteFunctionTable(&function);ThreeRoutes();VirtualFree(reinterpret_cast<void*>(base),0,MEM_RELEASE);
    printf("GummiInputRouterTests: %u checks, %u failures\n",checks,failures);return failures?1:0;
}
