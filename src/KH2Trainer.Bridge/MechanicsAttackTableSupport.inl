// Read-only binding of the installed original-format 00battle atkp container.
// No native calls, cached heap pointers, code hooks or parameter mutations.
#pragma once
namespace mechanics_attack_table {
constexpr uintptr_t Arena=0x2A254C0,BarGlobal=0x2AE5E58,TableGlobal=0x2AE57B0;
constexpr unsigned RowCount=2713,RowBytes=48,Tag=0x706B7461;
template<class T>T& Field(uintptr_t p,SIZE_T n=0){return *reinterpret_cast<T*>(p+n);}
bool Range(uintptr_t p,SIZE_T n){return p&&n<=UINTPTR_MAX-p&&Readable(reinterpret_cast<const void*>(p),n);}
struct Span {
    uintptr_t bar=0,table=0,entry=0;SIZE_T bytes=0;unsigned rows=0,allocationBytes=0;
    BYTE allocation[12]{},barHeader[16]{},entryHeader[16]{},tableHeader[8]{};
};
bool ReadSpan(Span& out){
    out={};if(!g_base||g_base>UINTPTR_MAX-kh2dev::kImageSize||
        !Range(g_base+BarGlobal,8)||!Range(g_base+TableGlobal,8))return false;
    const uintptr_t begin=g_base+Arena,end=g_base+kh2dev::kImageSize;
    const uintptr_t bar=At<uintptr_t>(BarGlobal);
    if(bar<begin+16||bar>end||(bar&15)||!Range(bar-16,32))return false;
    const unsigned allocated=Field<unsigned>(bar-16);
    if(allocated<16||(allocated&63)||allocated>end-bar||
        Field<unsigned>(bar-16,4)!=0x23234141||Field<unsigned>(bar-16,8)!=1||
        (Field<unsigned>(bar)&0x00ffffff)!=0x00524142||
        DecodePacked(Field<uint32_t>(bar,8))!=bar)return false;
    const int count=Field<int>(bar,4);
    if(count<1||count>2048||SIZE_T(count)*16+16>allocated||!Range(bar,allocated))return false;
    const SIZE_T directory=16+SIZE_T(count)*16;
    for(int i=0;i<count;++i){
        const uintptr_t entry=bar+16+SIZE_T(i)*16;
        if(Field<uint16_t>(entry)!=2||Field<unsigned>(entry,4)!=Tag)continue;
        // Match native first-entry semantics; a bad first match is never skipped.
        const uint32_t raw=Field<uint32_t>(entry,8);const uintptr_t table=DecodePacked(raw);
        const unsigned bytes=Field<unsigned>(entry,12);
        if(!raw||!table||(table&1)||table!=At<uintptr_t>(TableGlobal)||table<bar||
            table-bar<directory||table-bar>allocated||bytes>allocated-(table-bar)||
            bytes<8+RowBytes*RowCount||!Range(table,bytes)||
            Field<unsigned>(table)!=6||Field<unsigned>(table,4)!=RowCount)return false;
        out.bar=bar;out.table=table;out.entry=entry;out.bytes=bytes;out.rows=RowCount;out.allocationBytes=allocated;
        memcpy(out.allocation,reinterpret_cast<void*>(bar-16),12);memcpy(out.barHeader,reinterpret_cast<void*>(bar),16);
        memcpy(out.entryHeader,reinterpret_cast<void*>(entry),16);memcpy(out.tableHeader,reinterpret_cast<void*>(table),8);
        return true;
    }return false;
}
bool RowMember(const Span& s,uintptr_t row){return s.table&&s.rows==RowCount&&row>=s.table+8&&
    row-(s.table+8)<SIZE_T(s.rows)*RowBytes&&(row-(s.table+8))%RowBytes==0&&Range(row,RowBytes);}
bool Same(const Span& a,const Span& b){return a.bar==b.bar&&a.table==b.table&&a.entry==b.entry&&a.bytes==b.bytes&&
    a.rows==b.rows&&a.allocationBytes==b.allocationBytes&&!memcmp(a.allocation,b.allocation,12)&&
    !memcmp(a.barHeader,b.barHeader,16)&&!memcmp(a.entryHeader,b.entryHeader,16)&&!memcmp(a.tableHeader,b.tableHeader,8);}
}
