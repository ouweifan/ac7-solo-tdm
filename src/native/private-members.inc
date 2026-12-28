// The player-only paths use the pointer array at 380, its length and
// capacity, and the notification fields at 390 and 398. Fixed storage,
// no public manager, no session, no client pointer and no fabricated key.

namespace private_members {
struct alignas(16) List {
    unsigned char prefix[0x380]{};
    uintptr_t* entries{};
    unsigned size{},capacity{8};
    unsigned char notice[0x10]{};
    unsigned char suffix[0x870-0x3a0]{};
    uintptr_t before{0x54c4},storage[8]{},after{0x54c4};
    List():entries(storage){}
    List(const List&)=delete;
    List& operator=(const List&)=delete;
    bool valid(unsigned n)const{
        if(entries!=storage || capacity!=8 || size!=n || n>8 || before!=0x54c4 || after!=0x54c4)return false;
        for(auto c:prefix)if(c)return false;
        for(auto c:suffix)if(c)return false;
        for(unsigned i=0;i<n;i++){
            if(!entries[i])return false;
            for(unsigned j=0;j<i;j++)if(entries[i]==entries[j])return false;
        }
        return true;
    }
};
static_assert(offsetof(List,entries)==0x380 && offsetof(List,size)==0x388 &&
              offsetof(List,capacity)==0x38c && offsetof(List,notice)==0x390 &&
              offsetof(List,suffix)==0x3a0 && offsetof(List,before)==0x870);
struct Stock {
    using Make=void*(*)(void*,uintptr_t);
    using Dispose=void*(*)(uintptr_t,unsigned);
    using Change=void(*)(List*,uintptr_t,uintptr_t,uintptr_t);
    using Find=uintptr_t(*)(const List*,uintptr_t);
    static bool version(){
        return address(base+0x263fbc8+8*14)==base+0x590270 &&
               address(base+0x263fbc8+8*15)==base+0x590400 &&
               address(base+0x263b240+16)==base+0x5668d0 &&
               address(base+0x263b240+24)==base+0x588fe0 &&
               address(base+0x263b240+32)==base+0x588bc0 &&
               number(base+0x3a5f274)!=number(base+0x3a5e52c);
    }
    static bool detached(uintptr_t p){
        return available(p,624) && address(p)==base+0x263b240 && !address(p+0x18) && !address(p+0x20);
    }
    static bool accepts(uintptr_t p,uintptr_t mode){
        return detached(p) && address(p+0xa0)==mode && address(p+0xa8)==base+0x263b140 &&
           address(p+0x1d8)==base+0x263a840 && !*reinterpret_cast<const unsigned char*>(p+0xd0) &&
           !*reinterpret_cast<const unsigned char*>(p+0x200) && *reinterpret_cast<const unsigned char*>(p+0x230)==1 &&
           reinterpret_cast<unsigned(*)(uintptr_t)>(base+0x5668d0)(p)==3 &&
           reinterpret_cast<unsigned(*)(uintptr_t,unsigned)>(base+0x588fe0)(p,3)==number(base+0x3a5f274);
    }
    static uintptr_t make(uintptr_t mode){
        auto mem=reinterpret_cast<void*(*)(size_t)>(base+0x3b1b20)(624);
        if(!mem || reinterpret_cast<Make>(base+0x5885b0)(mem,mode)!=mem)return 0;
        return reinterpret_cast<uintptr_t>(mem);
    }
    static void dispose(uintptr_t p){reinterpret_cast<Dispose>(base+0x588bc0)(p,1);}
    static void add(List& r,uintptr_t p){reinterpret_cast<Change>(base+0x590270)(&r,0,0,p);}
    static void remove(List& r,uintptr_t p){reinterpret_cast<Change>(base+0x590400)(&r,0,0,p);}
    static uintptr_t find(const List& r,unsigned seat){return reinterpret_cast<Find>(base+0x58dec0)(&r,seat);}
};
}
