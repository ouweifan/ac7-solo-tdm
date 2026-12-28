// Snapshot only local engine objects. Labels and equality tests, never pointer values.
static void stateWatch(FILE* f,const uintptr_t* data){
    const auto& tr=local_actor::trial;
    const auto t=data[1],p=data[2],x=data[3],w=data[4],hud=data[26],ui=data[27],pc=data[33],ms=tr.mission;
    if(!readable(ms,0x8b8)||!readable(p,0x18d0)||object(p)!=base+0x2718f38||
       object(p+0x11a8)!=w||object(p+0x3a0)!=pc||!readable(x,0x850)||object(x+0x378)!=p)return;
    const auto sm=object(ms+0x858);
    if(!readable(sm,0xb8)||object(sm)!=base+0x262d058||small(sm+0x40)!=1||!readable(object(sm+0x38),8))return;
    const auto s=object(object(sm+0x38));
    if(!readable(s,0x29)||object(s)!=base+0x262bd38)return;
    if(t==600||t==3000||t==4000||t%5000==0||t==1177000||t==1177001||t==zeroMs+7500||t==zeroMs+9000){
        fprintf(f,"STAGE\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",t,
          s==tr.state,small(sm+0x50),small(sm+0x60),flag(sm+0xb0),flag(s+0x28),
          flag(ms+0x5c1),flag(ms+0x852),object(ms+0x638)==p,object(ms+0x468)==hud,object(p+0xa50)!=0,object(tr.a+0x3a0)!=0);
    }
    if(t!=4000 && t!=1177000 && t!=1177001 && t!=35000 && t!=40000 && t!=70000 && t!=zeroMs+7500)return;
    auto& original=cache.initial;
    const uintptr_t current[]={p,x,w,object(p+0x18c8)};
    if(t==4000)for(int i=0;i<4;++i)original[i]=current[i];
    if(!original[0] || !readable(hud,0x980) || object(hud)!=base+0x25f2c78 || object(hud+0x468)!=ui)return;
    const auto matches=[&](const char* name,uintptr_t obj,size_t bytes){
        if(!readable(obj,bytes))return;
        for(size_t off=0x20;off+8<=bytes;off+=8){
            const auto item=object(obj+off);
            if(!item)continue;
            for(unsigned k=0;k<4;++k){
                if(item==original[k] || item==current[k])
                    fprintf(f,"BINDING_REF\t%llu\t%s\t%zX\t%u\t%u\t%u\n",t,name,off,k,item==original[k],item==current[k]);
            }
        }
    };
    matches("HUD",hud,0x980);
    matches("UI",ui,0x238);
    matches("mission",ms,0x8b8);
    matches("controller",pc,0x400);
    matches("activator",w,0x3a0);
    matches("selector",x,0x850);
    const auto manager=current[3];
    if(readable(manager,0x80) && object(manager)==base+0x2715a30)
        fprintf(f,"DISPLAY_BITS\t%llu\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\t%u\n",t,
        object(manager+0x30)==hud,object(manager+0x38)==ms,flag(manager+0x60),flag(manager+0x61),
        flag(manager+0x70),flag(manager+0x71),flag(manager+0x72),flag(manager+0x78),flag(manager+0x79),flag(manager+0x7a),
        object(hud+0x978)==p,object(x+0x418)==hud);
}
