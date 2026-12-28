// Local rows of the current standalone match. Keys are UE PlayerArray indices,
// never Steam users. No pointers to this object are published.
namespace offline_seats {
constexpr unsigned offset(unsigned tag){return 0x458u+72u*tag;}
// Independent lookup index used by native score tie handling.
// 8 embedded fields, each with a 40-byte header and one borrowed key.
constexpr unsigned ranking(unsigned j){return 0x1920u+48u*j;}
static_assert(ranking(7)+8==0x1a78);
struct Binding {
    unsigned round{},index[8]{},tag[8]{},checks{};
    static bool detached(const unsigned char* p){
        if(!p || p[0x3f0]!=1 || p[0x3f3]>4 || p[0x3f4])return false;
        for(unsigned j=0x18;j<0x28;j++)if(p[j])return false;
        return true;
    }
    bool valid(const unsigned char* p,unsigned seq,uint64_t session=0,uint64_t owner=0) const {
        if(!round || seq!=round || !p)return false;
        if(!detached(p)){
            uint64_t actual=0,player=0;
            std::memcpy(&actual,p+0x18,8);
            std::memcpy(&player,p+0x20,8);
            if(!session || !owner || actual!=session || player!=owner || p[0x3f0]!=1 || p[0x3f3]>4 || p[0x3f4])return false;
        }
        unsigned used=0,seen=0;
        for(unsigned i=0;i<8;i++){
            if(index[i]>=8 || tag[i]>=8 || (tag[i]&1u)!=(i&1u))return false;
            used|=1u<<index[i];seen|=1u<<tag[i];
            const auto row=p+offset(tag[i]);
            uint64_t value;
            std::memcpy(&value,row,8);
            uint64_t aux;
            std::memcpy(&aux,p+ranking(index[i]),8);
            if(aux!=index[i])return false;
            if(value!=index[i] || row[8]!=(i&1) || row[9]!=1+tag[i]/2)return false;
        }
        return used==255 && seen==255;
    }
    // Observe only. The stock match owns its rows, strings and indices.
    bool bind(const unsigned char* p,unsigned seq,uint64_t session,uint64_t host){
        if(round||!seq||!p||!session||!host||detached(p))return false;
        Binding next{};
        next.round=seq;
        for(unsigned i=0;i<8;++i)next.index[i]=next.tag[i]=i;
        if(!next.valid(p,seq,session,host))return false;
        *this=next;
        return true;
    }
};
}
