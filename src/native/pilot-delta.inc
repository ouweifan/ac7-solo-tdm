// One round only. Missing, discontinuous and non-standard data fail closed.
struct PilotPoint {
    enum State : unsigned { bad, dormant, active } state{};
    unsigned special{},total{};
    bool same(const PilotPoint& b) const {
        return state!=bad && state==b.state && total==b.total && special==b.special;
    }
};
struct PilotDelta {
    PilotPoint first{},previous{};
    unsigned seq{},seen{},origin{},owner{};
    bool valid{},pending{};
    void begin(unsigned round,PilotPoint p){
        *this={};
        owner=round;first=previous=p;
        valid=p.state!=PilotPoint::bad;
    }
    void read(unsigned round,unsigned serial,unsigned source,bool after,PilotPoint p){
        if(!valid)return;
        if(round!=owner || !owner || serial!=seq+1 || serial>512 || source>7 || pending!=after){
            valid=false;return;
        }
        if(!after){
            if(!previous.same(p)){valid=false;return;}
            pending=true;origin=source;return;
        }
        pending=false;
        if(origin!=source){valid=false;return;}
        if(source==0){
            if(p.state!=PilotPoint::active || p.special!=previous.special ||
               p.total!=previous.total+1){valid=false;return;}
            ++seen;
        }else if(!previous.same(p)){valid=false;return;}
        previous=p;++seq;
    }
    bool finish(unsigned round,unsigned events,PilotPoint p,unsigned& value) const {
        if(!valid || pending || owner!=round || !round || events!=seq ||
           p.state!=PilotPoint::active || !previous.same(p) ||
           p.total<first.total || p.total-first.total!=seen)return false;
        value=p.total-first.total;
        return true;
    }
};
