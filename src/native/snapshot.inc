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
static void sample(FILE* f,unsigned mark){
    const auto a=object(base+0x3a5f378);
    if(!available(a,0x870)||object(a)!=base+0x263fbc8 || !bridge::owns(a)){
        fprintf(f,"UNAVAILABLE\t%u\t1\n",mark);return;}
    const auto b=object(a+0x68);
    if(!available(b,0xac8) || !bridge::primary(a,b)){
        fprintf(f,"UNAVAILABLE\t%u\t2\n",mark);return;}
    const auto o=a+0x110;
    if(object(o)!=base+0x263b240){fprintf(f,"UNAVAILABLE\t%u\t3\n",mark);return;}
    const auto self=object(b+0x38);
    // Only presence and pointer equality. No dereference of either member.
    const auto leader=object(b+0x40);
    fprintf(f,"ROOM_REFS\t%u\t%u\t%u\t%u\n",mark,self!=0,leader!=0,self && self==leader);
    fprintf(f,"LOCAL_OWNER\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",mark,
            self!=0,value(o+0x14),object(o+0x18)==b,self && object(o+0x20)==self,
            byteAt(o+0x28),value(o+0x2c),value(o+0x30),byteAt(a+0x5b),object(a+0x80)!=0);
    const int inQueue=count(b,0xab8,o),listening=count(b,0x9c0,a);
    fprintf(f,"LOCAL_LISTS\t%u\t%llu\t%d\t%llu\t%d\t%u\n",mark,object(b+0xac0),inQueue,
            object(b+0x9c8),listening,object(object(a)+0x60)==base+0x12af050);
}
}
