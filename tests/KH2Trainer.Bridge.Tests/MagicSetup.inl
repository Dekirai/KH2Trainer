#pragma once
// Shared synthetic fixture. Include after TrainerBridge.cpp with a 0x2C00000
// byte test image allocated at g_base. No native game call is made.
namespace magic_setup {
#include "AbilityFixture.inl"
#include "MagicFixture.inl"
constexpr uintptr_t Player=0x100000,Status=0x2A17290,Object=0x120000,Pad=0x130000,
                    Items=0x140000,Magic=0x150000,Commands=0x160000,
                    Character=0x9ABDA0,Map=0x180000,Script=0x181000;
SharedState storage{};
TrainerContext context{};
gameplay_state::State scene{};
uint32_t Pack(uintptr_t rva) {
    const auto p=g_base+rva;
    const unsigned slot=unsigned((p>>25)&63);
    At<uintptr_t>(0x2B0D720+8*slot)=p&~uintptr_t(0x1ffffff);
    return 0x80000000u|(slot<<25)|uint32_t(p&0x1ffffff);
}
void Rank(unsigned family,unsigned level) {
    constexpr unsigned stock[]{20,21,22,23,79,80};
    At<BYTE>(0x9ACE30+stock[family])=BYTE(level);
    At<uintptr_t>(0x2A23AC8+80*family)=level ?
        g_base+Magic+8+56*(6*family+2*(level-1)+(At<BYTE>(0x717008)==10?1:0)) : 0;
}
void Setup(unsigned form=0,bool roxas=false,unsigned world=2) {
    ZeroMemory(reinterpret_cast<void*>(g_base),0x2C00000);
    ZeroMemory(&storage,sizeof storage); g_shared=&storage; g_disabled=0;
    g_gameThread=GetCurrentThreadId(); storage.hostHeartbeat=GetTickCount();
    context={g_base,g_base+Player,g_base+Status,true};
    for(const auto& pin:gameplay_state::pins) memcpy(&At<BYTE>(pin.rva),pin.bytes,pin.size);
    for(const auto& pin:player_health::pins) memcpy(&At<BYTE>(pin.rva),pin.bytes,pin.size);
    PutMagicDecisions(reinterpret_cast<BYTE*>(g_base));
    At<uintptr_t>(0x750300)=g_base+0x5CBA28;
    At<uintptr_t>(0x5CBA28+120)=g_base+0x404C50; At<uintptr_t>(0x5CBA28+24)=g_base+0x404A30;
    At<uintptr_t>(0x2A10620)=g_base+0x5C4C68;
    At<uintptr_t>(0x5C4C68+16)=g_base+0x3F29E0; At<uintptr_t>(0x5C4C68+24)=g_base+0x3F2470;
    At<uintptr_t>(0x2A105D0)=At<uintptr_t>(0x2A171C8)=context.player;
    At<uintptr_t>(0x2A25030)=g_base+Object-8; At<int>(Object-4)=1;
    At<unsigned>(Player+2488)=0x80; At<uintptr_t>(Player+3512)=g_base+Pad;
    At<uintptr_t>(Player+3520)=At<uintptr_t>(Player+3536)=g_base+0x2A10620;
    At<uintptr_t>(0x2A10620+2784)=At<uintptr_t>(0x2A10620+3128)=context.player;
    At<uintptr_t>(0x2A10620+2792)=g_base+Pad;
    At<BYTE>(0x9BA8D0)=1; At<int>(0x716884)=1; At<int>(0x2B0D920)=-2;
    At<uintptr_t>(0x2A24E90)=g_base+0x190000; At<uintptr_t>(0xABCFE8)=context.player;
    At<uint64_t>(0x9A98B0)=0x0000003A4A32484BULL;
    At<BYTE>(0x717008)=BYTE(world); At<BYTE>(0x717009)=1; At<BYTE>(0x9ACDD4)=BYTE(roxas?0:form);
    At<uintptr_t>(0x9BA920)=g_base+0x1A0000; At<uintptr_t>(0x716868)=g_base+0x1B0000;
    At<uintptr_t>(0x2A17180)=g_base+0x1C0000;
    At<uintptr_t>(0x2A0FF68)=g_base+Map; At<uintptr_t>(Map+8)=g_base+Script;
    At<uintptr_t>(Player+1472)=context.status; At<unsigned>(Player+3552)=form;
    At<uint32_t>(Player)=Pack(0x750300); At<uint32_t>(Player+8)=Pack(Object);
    At<unsigned>(Player+1736)=0x1000080;
    At<WORD>(Object+76)=roxas?14:1; At<BYTE>(Object+87)=BYTE(form);
    At<uint32_t>(Status+592)=At<uint32_t>(Status+620)=Pack(Character);
    At<uint32_t>(Status+596)=form ? Pack(Character+3588+56*(form-1)) : 0;
    At<unsigned>(Status+608)=roxas?14:1; At<int>(Status+612)=1; At<uint32_t>(Status+616)=Pack(Player);
    At<BYTE>(Status+431)=form?2:1;
    At<int>(Status)=50; At<int>(Status+4)=100;
    At<int>(Status+384)=60; At<int>(Status+388)=100;
    At<uintptr_t>(0x2A23C68)=g_base+Magic; At<uintptr_t>(0x2A161E8)=g_base+Commands;
    At<uintptr_t>(0x2A25370)=g_base+Items;
    memcpy(&At<BYTE>(Magic),RetailMagic,sizeof RetailMagic);
    memcpy(&At<BYTE>(Commands),RetailCommands,sizeof RetailCommands);
    memcpy(&At<BYTE>(Items),OriginalAbilityItems,sizeof OriginalAbilityItems);
    for(unsigned family=0;family<6;++family) Rank(family,1);
    actor_lifetime::bridgeInstance=0xbadc0ffee1242424ull;
    drive_features::trainerFormInFlight=false; drive_features::queue={};
    ZeroMemory(g_playerEffects,sizeof g_playerEffects);
    magic_planner::token=0;
#ifdef KH2_MAGIC_PLANNER_TESTS
    magic_planner::afterCapture=nullptr;
    magic_planner::beforeExchange=nullptr;
    magic_planner::afterExchange=nullptr;
#endif
    scene=gameplay_state::Inspect(context);
}
}
