#pragma once
// Shared synthetic KH2 shortcut setup. Include after TrainerBridge.cpp.
#include "MagicSetup.inl"
namespace shortcut_setup {
#include "ShortcutFixture.inl"
using magic_setup::context;
using magic_setup::storage;
using magic_setup::scene;
using magic_setup::Player;
using magic_setup::Status;
using magic_setup::Pad;
using magic_setup::Character;
using magic_setup::Rank;
constexpr uintptr_t Controller=0x2A10620, List=Controller+680, Saved=0x9ACFA8, Bag=0x9ACE30;
uintptr_t Row(unsigned index) { return List+20+12*index; }
void Entry(unsigned index,WORD command,BYTE quantity=1,BYTE check=0) {
    const auto row=Row(index);
    At<WORD>(row)=0; At<WORD>(row+2)=command;
    At<BYTE>(row+4)=quantity; At<BYTE>(row+5)=check; At<BYTE>(row+6)=BYTE(index+1);
    At<uint32_t>(row+8)=0;
}
void Set(WORD a,WORD b,WORD c,WORD d) {
    const WORD choices[]{a,b,c,d};
    constexpr WORD limits[]{698,701,704,683};
    constexpr WORD items[]{23,20,21,22,242,243,244};
    for(unsigned i=0;i<4;i++) {
        At<WORD>(Saved+2*i)=choices[i];
        unsigned item=0;
        for(unsigned j=0;j<7;j++) if(items[j]==choices[i]) item=j+1;
        BYTE amount=1;
        if(item) {
            amount=0;
            for(unsigned n=0;n<At<BYTE>(Character+18);n++)
                if(At<WORD>(Character+52+2*n)==item) ++amount;
        }
        const WORD active=(!item && At<unsigned>(Player+3552)==3) ? limits[i] : choices[i];
        Entry(i,active,amount,amount ? (active?0:5) : 6);
    }
}
void Setup(unsigned form=0,bool roxas=false,unsigned world=2) {
    magic_setup::Setup(form,roxas,world);
    PutShortcutDecisions(reinterpret_cast<BYTE*>(g_base));
    At<unsigned>(List)=5; At<uintptr_t>(List+8)=g_base+Controller;
    At<unsigned>(List+16)=4;
    At<BYTE>(Character+18)=4;
    At<WORD>(Character+52)=1; At<WORD>(Character+54)=1; At<WORD>(Character+56)=2;
    At<WORD>(0x9ACF98)=1; At<WORD>(0x9ACF9A)=2;
    At<BYTE>(Bag)=12; At<BYTE>(Bag+1)=4;
    Set(49,51,23,0);
    shortcut_planner::token=0;
    shortcut_planner::challengeRunning=false;
#ifdef KH2_SHORTCUT_PLANNER_TESTS
    shortcut_planner::afterCapture=nullptr;
    shortcut_planner::beforeExchange=nullptr;
    shortcut_planner::afterExchange=nullptr;
#endif
    scene=gameplay_state::Inspect(context);
}
}
