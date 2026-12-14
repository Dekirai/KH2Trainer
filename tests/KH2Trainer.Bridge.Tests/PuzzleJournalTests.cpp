#define KH2DEV_PAYLOAD_TESTS
#include "../../src/KH2Trainer.Bridge/TrainerBridge.cpp"
#include <cstdio>

namespace {
SharedState shared{};
unsigned checks=0,failures=0;
void Check(bool ok,const char* label) {
    ++checks;
    if(!ok) { ++failures; std::printf("FAIL: %s\n",label); }
}
}

int main() {
    using namespace puzzle_journal;
    g_base=reinterpret_cast<uintptr_t>(VirtualAlloc(nullptr,0x2c00000,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE));
    if(!g_base) return 2;
    g_shared=&shared; g_gameThread=GetCurrentThreadId(); shared.hostHeartbeat=GetTickCount();
    TrainerContext c{g_base,g_base+0x200000,g_base+0x210000,true};
    At<BYTE>(0x9BA8D0)=1; At<int>(0x716884)=1; At<uintptr_t>(0x716868)=g_base+0x130000;
    At<uint64_t>(0x9A98B0)=0x0000003A4A32484BULL;
    const auto sample=[&] { ZeroMemory(shared.validValues,sizeof(shared.validValues)); Snapshot(c); };
    const auto valid=[&](unsigned slot){ return 0!=(shared.validValues[slot/64]&(uint64_t(1)<<(slot%64))); };
    for(unsigned i=0;i<Pictures;++i) At<uint64_t>(OwnedRva+8*i)=UINT64_MAX;
    At<BYTE>(SolvedRva)=0xc0; sample();
    for(unsigned i=0;i<Pictures;++i) Check(valid(First+i)&&shared.values[First+i]==Sizes[i],"piece count masks unused bits");
    Check(valid(TotalSlot)&&shared.values[TotalSlot]==144,"all distinct pieces counted once");
    Check(valid(SolvedSlot)&&shared.values[SolvedSlot]==0,"owning every part does not assemble pictures");
    Check(!valid(HintSlot),"no hint from an unavailable placement table");
    for(unsigned i=0;i<Pictures;++i) {
        At<uint64_t>(OwnedRva+8*i)=uint64_t(1)<<(Sizes[i]-1);
        At<BYTE>(SolvedRva)=static_cast<BYTE>(0xc0 | (1u<<i)); sample();
        Check(shared.values[First+i]==1 && shared.values[SolvedSlot]==(1u<<i),"last valid part and a solved picture");
    }
    sample(); Check(shared.values[TotalSlot]==6,"sum of all six distinct counters");
    uint64_t owned[Pictures]{};
    // Ordinary location in another world, alternative locations for one part, a story-locked part in this room.
    const BYTE rows[][RowSize]={
        {4,40,0,0,5,0,1,0,0,0},{0,1,0,0,2,6,2,0,0,0},
        {0,1,0,0,2,5,3,0,0,0},{1,4,0,0,2,5,4,0,0x42,0x48}
    };
    const auto pick=[&]{ return FindHint(rows[0],4,owned,2,5); };
    Check(pick()==3,"current room preferred over earlier rows in the world and other worlds");
    owned[0]=2; Check(pick()==1,"one ownership bit hides all its alternate placements");
    At<uint32_t>(0x9ab788)=4; Check(pick()==4,"story flag admits a local missing part");
    owned[1]=1u<<4; owned[4]=uint64_t(1)<<40; Check(pick()==0,"no missing listed piece");
    owned[0]=0; Check(FindHint(rows[0],2,owned,2,0)==2,"world preferred over remaining global rows");
    const BYTE sentinel[RowSize]={0,0,0,0,2,5,1,0,255,255};
    Check(!StoryAllows(65535)&&FindHint(sentinel,1,owned,2,5)==0,"native invalid flag sentinel");
    At<uintptr_t>(PlacementTableRva)=g_base+0x140000; At<int>(0x140004)=Rows;
    sample(); Check(!valid(HintSlot)&&valid(TotalSlot),"modified placement bytes hide the hint while ownership remains available");
    wchar_t path[32768]{};
    const DWORD pathLength=GetEnvironmentVariableW(L"KH2_PUZZLE_TEST_TABLE",path,_countof(path));
    if(pathLength) {
        FILE* file=nullptr;
        const bool opened=pathLength<_countof(path) && _wfopen_s(&file,path,L"rb")==0;
        Check(opened,"requested installed placement table is readable");
        if(opened) {
            auto* table=reinterpret_cast<BYTE*>(g_base+0x140000);
            const size_t length=8+Rows*RowSize;
            const size_t got=fread(table,1,length,file);
            fclose(file);
            Check(got==length,"all retail placement rows were read");
            for(unsigned i=0;i<Pictures;++i) At<uint64_t>(OwnedRva+8*i)=UINT64_MAX;
            sample();
            Check(valid(HintSlot)&&shared.values[HintSlot]==0,"unmodified retail table publishes all-collected state");
            const BYTE* row=table+8;
            At<uint64_t>(OwnedRva+8*row[0])&=~(uint64_t(1)<<row[1]);
            At<BYTE>(0x717008)=row[4]; At<BYTE>(0x717009)=row[5];
            const unsigned gate=row[8]|(unsigned(row[9])<<8);
            if(gate && gate!=65535) At<uint32_t>(0x9AB540+4*(8*(gate>>10)+((gate&1023)>>5)))|=uint32_t(1)<<(gate&31);
            sample();
            Check(valid(HintSlot)&&shared.values[HintSlot]==1,"retail row maps to its own world, room and ownership bit");
        }
    }
    At<uint64_t>(0x9A98B0)=0; sample(); Check(!valid(First)&&!valid(SolvedSlot)&&!valid(HintSlot),"unloaded save suppresses all journal outputs");
    VirtualFree(reinterpret_cast<void*>(g_base),0,MEM_RELEASE);
    std::printf("PuzzleJournalTests: %u checks, %u failures. Synthetic gameplay memory only.\n",checks,failures);
    return failures?1:0;
}
