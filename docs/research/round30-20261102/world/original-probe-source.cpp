// Execute original settled-update and pickup-coordinate code in private memory.
// Mutex, packed-pointer decode, physics and manager delivery are bounded stubs.
// No game process, grant, audio, allocator, render or PAX function is invoked.
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "../../../src/KH2Trainer.Bridge/OrbPullPins.inl"
namespace {
uintptr_t base=0;unsigned checks=0,failures=0,physics=0,deliveries=0,hits=0,locks=0,unlocks=0;
struct Vec{float x,y,z,w;};Vec expected{};
alignas(16) BYTE orb[232]{},manager[3072]{},descriptor[16]{},table[360]{};
template<class T>T& F(uintptr_t p,unsigned n=0){return *reinterpret_cast<T*>(p+n);}
void Check(bool b,const char* name){++checks;if(!b){++failures;printf("FAIL %s\n",name);}}
void Stub(uintptr_t rva,uintptr_t fn){BYTE jump[]={0x48,0xb8,0,0,0,0,0,0,0,0,0xff,0xe0};memcpy(jump+2,&fn,8);memcpy(reinterpret_cast<void*>(base+rva),jump,sizeof(jump));}
uintptr_t __fastcall Mutex(unsigned id){Check(id==1,"settled updater uses native mutex group1");return 123;}
void __fastcall Lock(uintptr_t value){Check(value==123,"mutex entry receives matching handle");++locks;}
void __fastcall Unlock(uintptr_t value){Check(value==123,"mutex exit receives matching handle");++unlocks;}
uintptr_t __fastcall Decode(uint32_t value){Check(value==1,"manager descriptor decode is the isolated boundary");return reinterpret_cast<uintptr_t>(descriptor);}
void __fastcall Physics(uintptr_t node){++physics;F<float>(node)+=1000;}
uint32_t __fastcall Encode(uintptr_t){return 2;}
bool __fastcall Hit(uintptr_t actor,const Vec* point,float,float){
    Check(actor==0x12345678,"original pickup forwards the selected player");++hits;
    const bool exact=fabs(point->x-expected.x)<0.001&&fabs(point->y-expected.y)<0.001&&
        fabs(point->z-expected.z)<0.001&&point->w==1;
    Check(exact,"original definition height reconstructs pickup coordinate");return exact;
}
char __fastcall Deliver(uintptr_t desc,uintptr_t actor,uintptr_t node){
    ++deliveries;Check(desc==reinterpret_cast<uintptr_t>(descriptor)&&actor==reinterpret_cast<uintptr_t>(manager)&&node==reinterpret_cast<uintptr_t>(orb),
        "original update routes descriptor/manager/node unchanged");
    using Test=bool(__fastcall*)(uintptr_t,uintptr_t,float,float);
    return reinterpret_cast<Test>(base+0x413540)(node,0x12345678,0,0)?1:0;
}
void Setup(unsigned kind,unsigned countdown,float lifetime){
    ZeroMemory(orb,sizeof(orb));physics=deliveries=hits=locks=unlocks=0;
    const uintptr_t node=reinterpret_cast<uintptr_t>(orb),def=base+0x5C7390+kind*16;
    expected={100.25f,200.5f,-399.75f,1};F<Vec>(node)={expected.x,expected.y-F<float>(def,4),expected.z,1};
    F<unsigned>(node,40)=1;F<float>(node,60)=lifetime;F<BYTE>(node,65)=static_cast<BYTE>(countdown);
    F<uintptr_t>(node,80)=def;F<uintptr_t>(node,88)=reinterpret_cast<uintptr_t>(manager);
}
}
int main(){
    base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2C2B000,MEM_RESERVE|MEM_COMMIT,PAGE_EXECUTE_READWRITE));if(!base)return 2;
    for(const auto& p:orb_pins::Code)memcpy(reinterpret_cast<void*>(base+p.rva),p.bytes,p.size);
    memcpy(reinterpret_cast<void*>(base+0x5C7390),orb_pins::Definitions,sizeof(orb_pins::Definitions));
    F<float>(base,0x623BBC)=12;F<float>(base,0x5A9CC4)=255;F<float>(base,0x717480)=1;
    F<uint32_t>(reinterpret_cast<uintptr_t>(manager))=1;F<uintptr_t>(reinterpret_cast<uintptr_t>(descriptor))=reinterpret_cast<uintptr_t>(table);
    F<uintptr_t>(reinterpret_cast<uintptr_t>(table),352)=reinterpret_cast<uintptr_t>(&Deliver);
    Stub(0x12FFD0,reinterpret_cast<uintptr_t>(&Mutex));Stub(0x0FDBB0,reinterpret_cast<uintptr_t>(&Lock));
    Stub(0x0FDD80,reinterpret_cast<uintptr_t>(&Unlock));Stub(0x4AD270,reinterpret_cast<uintptr_t>(&Decode));
    Stub(0x413590,reinterpret_cast<uintptr_t>(&Physics));Stub(0x4AD280,reinterpret_cast<uintptr_t>(&Encode));
    Stub(0x3DC500,reinterpret_cast<uintptr_t>(&Hit));FlushInstructionCache(GetCurrentProcess(),reinterpret_cast<void*>(base),0x2C2B000);
    using Step=char(__fastcall*)(uintptr_t);const auto step=reinterpret_cast<Step>(base+0x413230);
    const float lifetimes[]={12,30,900};
    for(unsigned kind=0;kind<9;++kind)for(unsigned countdown=2;countdown<=30;++countdown)for(float life:lifetimes){
        Setup(kind,countdown,life);const char alive=step(reinterpret_cast<uintptr_t>(orb));
        Check(alive&&deliveries==1&&hits==1&&!physics&&locks==1&&unlocks==1,"eligible settled node reaches one pickup without physics");
        Check(F<BYTE>(reinterpret_cast<uintptr_t>(orb),65)==countdown-1&&F<float>(reinterpret_cast<uintptr_t>(orb),60)==life-1,
            "original updater decrements native countdown and lifetime normally");
    }
    // Lifetime below12 takes fading path without acquiring mutex or attempting pickup.
    Setup(0,2,11);step(reinterpret_cast<uintptr_t>(orb));Check(!deliveries&&!hits&&!physics&&!locks&&!unlocks,"fading node cannot deliver");
    // Counter1 really calls physics; avoid the delivery stub's coordinate assertion.
    Setup(0,1,12);F<unsigned>(reinterpret_cast<uintptr_t>(orb),40)=0;step(reinterpret_cast<uintptr_t>(orb));
    Check(physics==1&&deliveries==1&&hits==0&&F<BYTE>(reinterpret_cast<uintptr_t>(orb),65)==30,"countdown1 runs physics before pickup callback");
    VirtualFree(reinterpret_cast<void*>(base),0,MEM_RELEASE);printf("Orb original probe: %u checks, %u failures\n",checks,failures);return failures?1:0;
}
