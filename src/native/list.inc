// Only count existing single-player objects. Never retain their addresses or read identifiers.
namespace offline_snapshot {
static bool available(uintptr_t p,size_t n){
    MEMORY_BASIC_INFORMATION v{};
    if(p<65536 || p+n<=p || !VirtualQuery(reinterpret_cast<const void*>(p),&v,sizeof v) ||
       v.State!=MEM_COMMIT || (v.Protect&(PAGE_GUARD|PAGE_NOACCESS)) ||
       !(v.Protect&(PAGE_READONLY|PAGE_READWRITE|PAGE_WRITECOPY|PAGE_EXECUTE_READ|PAGE_EXECUTE_READWRITE)))return false;
    return p+n<=reinterpret_cast<uintptr_t>(v.BaseAddress)+v.RegionSize;
}
static unsigned value(uintptr_t p){return *reinterpret_cast<const unsigned*>(p);}
static unsigned byteAt(uintptr_t p){return *reinterpret_cast<const unsigned char*>(p);}
static int count(uintptr_t b,unsigned offset,uintptr_t wanted){
    const auto head=object(b+offset),size=object(b+offset+8);
    if(size>16 || !available(head,16))return -1;
    auto p=object(head),prev=head;
    int found=0;
    for(uintptr_t i=0;i<size;++i){
        if(p==head || !available(p,24) || object(p+8)!=prev)return -2;
        if(object(p+16)==wanted)++found;
        prev=p;p=object(p);
    }
    return p==head && object(head+8)==prev?found:-3;
}
}
