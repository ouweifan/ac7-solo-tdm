// Only the selected 12th row from the local profile; no pointers, IDs of
// players, or account data are emitted. All game objects are read only.
static void inspectSelection(FILE* f,unsigned token,uintptr_t p){
    if(!trial.armed || !single() || !isolated(trial.mode,table()) ||
       !readable(p,0x18d0) || !readable(trial.gi,0x600))return;
    const auto parts=object(p+0xe40);
    if(readable(parts,0x88)){
        fprintf(f,"PART_COMPONENT\t%u\t%u\t%u\t%u\t%u\t%u\t%d\n",token,
            flag(parts+0x48),fullWord(parts+0x80),fullWord(parts+0x78),
            fullWord(p+0xb48),fullWord(p+0xb4c),int(fullWord(p+0xd94)));
    }
    part_trial::effects(f,token,p);
    if(token!=1)return;
    const auto profile=object(trial.gi+0x5f8);
    if(!readable(profile,0x628))return;
    const auto list=profile+1448, rows=object(list);
    if(fullWord(list+8)!=15 || fullWord(list+12)<15 || fullWord(list+12)>128 ||
       flag(profile+0x5c8)!=11 || !readable(rows,15*48))return;
    const auto row=rows+11*48;
    if(fullWord(row+4)!=128 || fullWord(row+8)!=1 || fullWord(row+32)!=8 ||
       fullWord(row+36)<8 || fullWord(row+36)>128)return;
    const auto a=object(row+24);
    if(!readable(a,8*4))return;
    unsigned ids[8]{};
    std::memcpy(ids,reinterpret_cast<const void*>(a),sizeof(ids));
    if(object(trial.gi+0x5f8)!=profile || object(list)!=rows || object(row+24)!=a ||
       fullWord(row+32)!=8 || std::memcmp(ids,reinterpret_cast<const void*>(a),sizeof(ids)))return;
    for(unsigned id:ids)if(!id || id>65535)return;
    fprintf(f,"LOCAL_PRESET\t12\t128\t1\t8");
    for(unsigned id:ids)fprintf(f,"\t%u",id);
    fprintf(f,"\n");
}
