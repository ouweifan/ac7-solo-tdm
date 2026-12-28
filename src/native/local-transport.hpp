#pragma once
#include "backend.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace transport_session {
// Game-thread-only datagram service. No socket/APIs, native layouts,
// process-global registration, external identifiers or fallback transports.
// Endpoints are valid only inside the issuing instance and its current room.
class LocalDatagrams {
public:
    static constexpr unsigned sizeLimit=1200, capacity=8;
    struct Address { Backend::Key room{}; unsigned seat{8}; };
    struct Header { unsigned from{},sequence{},bytes{}; };
private:
    struct Packet { Header h{}; std::array<unsigned char,sizeLimit> body{}; };
    struct Endpoint {
        std::array<Packet,capacity> fifo{};
        unsigned head{},count{},peers{};
        std::array<unsigned,8> sent{},received{};
    };
    std::array<Endpoint,8> nodes{};
    Backend::Key current{};
    unsigned active{},sent{},received{};
    bool live(Address a)const noexcept {
        return a.seat<8 && current.same(a.room) && (active&(1u<<a.seat));
    }
public:
    LocalDatagrams()=default;
    LocalDatagrams(const LocalDatagrams&)=delete;
    LocalDatagrams& operator=(const LocalDatagrams&)=delete;
    bool start(Backend::Key k) noexcept {
        if(current.room||!k.room||!k.epoch)return false;
        current=k;sent=received=0;active=1;return true;
    }
    bool open(Address a) noexcept {
        if(!current.same(a.room)||a.seat>=8||live(a))return false;
        active|=1u<<a.seat;return true;
    }
    bool link(Address a,Address b) noexcept {
        if(!live(a)||!live(b)||a.seat==b.seat)return false;
        nodes[a.seat].peers|=1u<<b.seat;
        nodes[b.seat].peers|=1u<<a.seat;
        return true;
    }
    bool send(Address from,Address to,const void* src,unsigned bytes) noexcept {
        if(!live(from)||!live(to)||!src||!bytes||bytes>sizeLimit)return false;
        auto& tx=nodes[from.seat];auto& rx=nodes[to.seat];
        if(!(tx.peers&(1u<<to.seat))||rx.count>=capacity)return false;
        auto& pkt=rx.fifo[(rx.head+rx.count)%capacity];
        std::memcpy(pkt.body.data(),src,bytes);
        pkt.h={from.seat,++tx.sent[to.seat],bytes};
        ++rx.count;++sent;return true;
    }
    bool receive(Address to,Header& h,void* dst,unsigned bytes) noexcept {
        if(!live(to)||!dst)return false;
        auto& rx=nodes[to.seat];
        if(!rx.count)return false;
        auto& pkt=rx.fifo[rx.head];const auto n=pkt.h.from;
        if(n>=8||!(rx.peers&(1u<<n))||pkt.h.bytes>bytes||
           pkt.h.sequence!=rx.received[n]+1u)return false;
        std::memcpy(dst,pkt.body.data(),pkt.h.bytes);
        h=pkt.h;rx.received[n]=h.sequence;pkt={};
        rx.head=(rx.head+1)%capacity;--rx.count;++received;return true;
    }
    bool empty()const noexcept {
        for(const auto& n:nodes)if(n.count)return false;
        return sent==received;
    }
    bool connected(unsigned mask)const noexcept {
        if(!current.room||mask!=active||!empty())return false;
        for(unsigned i=0;i<8;++i)if(nodes[i].peers!=((mask&(1u<<i))?(mask^(1u<<i)):0u))return false;
        return true;
    }
    bool close(Address a) noexcept {
        if(!live(a)||!empty())return false;
        for(auto& e:nodes)e.peers&=~(1u<<a.seat);
        active&=~(1u<<a.seat);
        nodes[a.seat]={};return true;
    }
    unsigned posted()const noexcept{return sent;}
    unsigned delivered()const noexcept{return received;}
    void stop() noexcept {
        for(auto& e:nodes)e={};
        active=0;current={};sent=received=0;
    }
};

// Each bot makes its own seat request. Only the host consumes requests and
// waits for actual client and player ownership from the manager.
// Only ordinal numbers, masks and lifecycle stamps travel through the queues.
class LocalConnections {
    enum class Op:unsigned { request,assigned,claim,welcome,arrived,hello,reply,ready,travel,play,finish,poll,ack,bye };
    struct Message {Op op;unsigned mask,stamp;};
    struct Node {
        Ref player{},client{}; // borrowed; never dereferenced by transport
        unsigned known{},phase{};
    };
    Backend::Key key{};
    LocalDatagrams bus{};
    std::array<Node,8> node{};
    unsigned requested{},bound{},published{},epochStep{},links{},polls{};
    static unsigned bit(unsigned n)noexcept{return 1u<<n;}
    LocalDatagrams::Address at(unsigned i)const noexcept{return {key,i};}
    bool post(unsigned i,unsigned j,Op op,unsigned mask,unsigned stamp=0) noexcept {
        const Message m{op,mask,stamp};
        return bus.send(at(i),at(j),&m,sizeof(m));
    }
    bool take(unsigned dst,unsigned src,Op op,unsigned mask,unsigned stamp=0) noexcept {
        LocalDatagrams::Header h{};Message m{};
        return bus.receive(at(dst),h,&m,sizeof(m)) && h.bytes==sizeof(m) && h.from==src &&
               m.op==op && m.mask==mask && m.stamp==stamp;
    }
    bool broadcast(Op op,unsigned serial,unsigned next) noexcept {
        if(!ready())return false;
        for(unsigned i=1;i<8;++i)if(!post(0,i,op,published,serial))return false;
        for(unsigned i=1;i<8;++i){
            auto& p=node[i];
            if(p.phase!=epochStep || !take(i,0,op,p.known,serial))return false;
            p.phase=next;
            if(!post(i,0,Op::ack,p.known,serial))return false;
        }
        for(unsigned i=1;i<8;++i)if(!take(0,i,Op::ack,published,serial))return false;
        node[0].phase=epochStep=next;
        return bus.empty();
    }
public:
    bool start(Backend::Key k,Ref host) noexcept {
        if(key.room||!host||!bus.start(k))return false;
        key=k;node[0].client=host;node[0].known=bound=1;
        return true;
    }
    // All control messages are consumed on the game thread.
    bool request(unsigned seat,unsigned serial) noexcept {
        if(!key.room||seat>=8||requested!=bit(seat)-1||published)return false;
        if(seat&&(!bus.open(at(seat))||!bus.link(at(seat),at(0))||
            !post(seat,0,Op::request,bit(seat),serial)||!take(0,seat,Op::request,bit(seat),serial)))return false;
        requested|=bit(seat);return true;
    }
    bool registered(unsigned i,Ref p) noexcept {
        if(i>=8||!p||requested!=bit(i+1)-1||node[i].player)return false;
        node[i].player=p;
        if(!i)return true;
        // A claim identifies a pilot configuration only. Resolve each claim
        // after its native player has been observed on the correct client.
        if(!post(0,i,Op::assigned,bit(i))||!take(i,0,Op::assigned,bit(i)))return false;
        if(requested==255){
            for(unsigned n=1;n<8;++n)if(!node[n].player||!post(n,0,Op::claim,bit(n)))return false;
        }
        return true;
    }
    bool claim(unsigned i,Ref record) noexcept {
        return requested==255 && i && i<8 && bound==bit(i)-1 && record &&
               node[i].player==record && take(0,i,Op::claim,bit(i));
    }
    bool resolve(unsigned i,Ref claim,Ref player) noexcept {
        if(!i||i>=8||!player||player==claim||node[i].player!=claim||
           node[i].client||bound!=bit(i)-1||requested!=255||published)return false;
        for(const auto& n:node)if(n.player==player||n.client==player)return false;
        node[i].player=player;
        return true;
    }
    bool bind(unsigned i,Ref client) noexcept {
        if(!client||!i||i>=8||bound!=bit(i)-1||node[i].client)return false;
        const unsigned previous=bound;
        if(!post(0,i,Op::welcome,previous)||!take(i,0,Op::welcome,previous))return false;
        auto& newcomer=node[i];
        newcomer.client=client;newcomer.known=bit(i)|1u;
        ++links;
        for(unsigned j=1;j<i;++j){
            auto& peer=node[j];
            if(peer.known!=previous||!post(0,j,Op::arrived,bit(i))||
               !take(j,0,Op::arrived,bit(i))||!bus.link(at(i),at(j)))return false;
            if(!post(i,j,Op::hello,bit(i))||!take(j,i,Op::hello,bit(i)))return false;
            peer.known|=bit(i);
            if(!post(j,i,Op::reply,peer.known)||!take(i,j,Op::reply,previous|bit(i)))return false;
            newcomer.known|=bit(j);++links;
        }
        if(newcomer.known!=(previous|bit(i))||!post(i,0,Op::ack,newcomer.known))return false;
        // The host has older pending claims in its FIFO. Drain acknowledgements
        // only once the seventh client has been assigned.
        bound|=bit(i);node[0].known=bound;
        if(bound==255){
            for(unsigned n=1;n<8;++n)if(!take(0,n,Op::ack,bit(n+1)-1))return false;
            return bus.connected(bound);
        }
        return true;
    }
    bool matches(unsigned i,Owner o)const noexcept {
        return i<8 && node[i].player && node[i].client &&
               node[i].player==o.registered() && node[i].client==o.client;
    }
    bool publish(unsigned i,Owner o) noexcept {
        if(!matches(i,o)||bound!=255||node[i].known!=bound||published!=bit(i)-1)return false;
        published|=bit(i);return true;
    }
    bool ready()const noexcept {
        if(published!=255||bound!=published||links!=28||!bus.connected(published))return false;
        for(const auto& e:node)if(e.known!=published||e.phase!=epochStep||!e.client||!e.player)return false;
        return true;
    }
    bool transition(Kind k,unsigned serial) noexcept {
        switch(k){
        case Kind::ready: return (epochStep==0 || epochStep==4) && broadcast(Op::ready,serial,1);
        case Kind::travel: return epochStep==1 && broadcast(Op::travel,serial,2);
        case Kind::playing: return epochStep==2 && broadcast(Op::play,serial,3);
        case Kind::end: return epochStep==3 && broadcast(Op::finish,serial,4);
        default:return false;
        }
    }
    bool service(Backend::Key k,std::uint32_t tick) noexcept {
        if(!key.same(k)||!epochStep||!broadcast(Op::poll,tick,epochStep))return false;
        ++polls;return true;
    }
    bool depart(unsigned i,Owner o) noexcept {
        if(!matches(i,o)||published!=bit(i+1)-1||bound!=published||!bus.empty())return false;
        for(unsigned j=0;j<i;++j){
            if(!post(i,j,Op::bye,bit(i))||!take(j,i,Op::bye,bit(i)))return false;
            node[j].known&=~bit(i);
            if(!post(j,i,Op::ack,node[j].known)||!take(i,j,Op::ack,bit(i)-1))return false;
        }
        if(!bus.close(at(i)))return false;
        links-=i;bound&=~bit(i);published=bound;node[i]={};
        return bus.connected(bound);
    }
    void report(std::FILE* out,const char* step) const noexcept {
        if(out)std::fprintf(out,"LOCAL_IO\t%s\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",
            step,bound,published,links,bus.posted(),bus.delivered(),polls,epochStep);
    }
    bool stop(bool aborting) noexcept {
        // Incomplete registration may still own queued claims. Discard those
        // on abort and invalidate all borrowed records before private release.
        const bool ok=aborting||(!published&&!bound&&!links&&bus.empty());
        bus.stop();key={};node={};requested=bound=published=epochStep=links=polls=0;
        return ok;
    }
};
}
