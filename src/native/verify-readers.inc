// Validate both local read-only functions from first instruction to last return.
static bool verifiedReaders=false;
// Store compatibility fingerprints only. No game code is distributed.
struct ReadOp {unsigned at;unsigned long long fingerprint;};
static unsigned long long signature(const char* line){
    unsigned long long h=14695981039346656037ull;
    while(*line)h=(h ^ static_cast<unsigned char>(*line++))*1099511628211ull;
    return h;
}
template<size_t N>
static bool verifyFunction(Survey& s,FILE* f,const ReadOp (&ops)[N],unsigned end){
    const auto at=ops[0].at;
    cs_insn* code=nullptr;
    const auto n=s.decode(s.handle,reinterpret_cast<const uint8_t*>(base+at),end-at,at,0,&code);
    bool ok=n==N && code && code[n-1].address+code[n-1].size==end;
    for(size_t i=0;i<n && ok;i++){
        const auto& ins=code[i];
        if(!ins.detail || ins.address!=ops[i].at){ok=false;break;}
        const auto& x=ins.detail->x86;
        char line[104]{};
        strcpy_s(line,ins.mnemonic);
        for(unsigned j=0;j<x.op_count;j++){
            const auto& o=x.operands[j];
            char part[60]{};
            if(o.type==X86_OP_REG)sprintf_s(part," %s",s.regname(s.handle,o.reg));
            else if(o.type==X86_OP_IMM){
                if(ins.mnemonic[0]=='j')sprintf_s(part," to:%llX",static_cast<unsigned long long>(o.imm));
                else sprintf_s(part," %lld",o.imm);
            }else if(o.type==X86_OP_MEM && o.mem.base && !o.mem.segment){
                if(o.mem.index && ins.id==X86_INS_NOP)sprintf_s(part," %s+%s*%d+%llX",s.regname(s.handle,o.mem.base),
                    s.regname(s.handle,o.mem.index),o.mem.scale,static_cast<unsigned long long>(o.mem.disp));
                else if(!o.mem.index){
                    const unsigned width=ins.address==0x58dec0 || ins.address==0x58d368?4u:
                        ins.address==0x58d3c2 || ins.address==0x58d3cf?1u:8u;
                    if(o.size!=width)ok=false;
                    sprintf_s(part," %s+%llX",s.regname(s.handle,o.mem.base),static_cast<unsigned long long>(o.mem.disp));
                }else ok=false;
            }else ok=false;
            if(strlen(line)+strlen(part)>=sizeof line){ok=false;break;}
            strcat_s(line,part);
        }
        if(signature(line)!=ops[i].fingerprint)ok=false;
        if(!ok)fprintf(f,"READER_MISMATCH\t%X\n",ops[i].at);
    }
    if(code)s.release(code,n);
    fprintf(f,"LOCAL_READER\t%X\t%zu\t%u\n",at,n,unsigned(ok));return ok;
}
static bool readersSafe(Survey& s,FILE* f){
    static constexpr ReadOp lookup[]={
        {0x58DEC0,0x49586FF18D51600Aull},
        {0x58DEC7,0x35C2CEDD68E1389Bull},
        {0x58DECA,0xCEDD193F94961679ull},
        {0x58DECC,0x367624A9B9033AADull},
        {0x58DECE,0x14D7554F3E4C6B1Bull},
        {0x58DED5,0xBF3779AFDAA01E75ull},
        {0x58DED8,0xC415B842CE9C1242ull},
        {0x58DEDA,0x54E3FAB67B8FAD8Full},
        {0x58DEE0,0x4849313ECF70E0B8ull},
        {0x58DEE3,0xB1AACC0C72BA16CFull},
        {0x58DEE7,0x6829FA05E11800F5ull},
        {0x58DEEA,0x91C797428F9B71A3ull},
        {0x58DEEC,0xDA63BFF3EF23B65Cull},
        {0x58DEF0,0x745B9F05203DF7B7ull},
        {0x58DEF2,0xBECA68A3ECE4D7F4ull},
        {0x58DEF6,0xD4709783AE9A7257ull},
        {0x58DEF9,0x9C02694295D8B23Dull},
        {0x58DEFB,0x5362F6E62D3C9ECCull},
        {0x58DEFE,0xD623BA13544CA769ull},
        {0x58DF02,0x202624A78930B1FBull},
        {0x58DF05,0xFB1A97E73826C20Dull},
        {0x58DF07,0xC415B842CE9C1242ull},
        {0x58DF09,0x89E9AE1960F4A6ECull},
        {0x58DF0A,0x041E46EF105FF4AFull},
        {0x58DF0D,0x89E9AE1960F4A6ECull},
    },status[]={
        {0x58D350,0x45D91D341027893Cull},
        {0x58D354,0xFDDF0D7B5AC0FFD5ull},
        {0x58D35C,0x35C2CEDD68E1389Bull},
        {0x58D35F,0xA48ED06D969EFB6Bull},
        {0x58D361,0xC415B842CE9C1242ull},
        {0x58D363,0xDB8C029707E89421ull},
        {0x58D367,0x89E9AE1960F4A6ECull},
        {0x58D368,0x49586FF18D51600Aull},
        {0x58D36F,0x1CB53BB008340B1Bull},
        {0x58D373,0xCEDD193F94961679ull},
        {0x58D375,0xC07B41A8E4C2A0A8ull},
        {0x58D377,0x14D7554F3E4C6B1Bull},
        {0x58D37E,0xBD0946CD46E69482ull},
        {0x58D380,0xBF3779AFDAA01E75ull},
        {0x58D383,0x602F19AC7B919DF6ull},
        {0x58D385,0x54E3FAB67B8FAD8Full},
        {0x58D390,0x4849313ECF70E0B8ull},
        {0x58D393,0xB1AACC0C72BA16CFull},
        {0x58D397,0x6829FA05E11800F5ull},
        {0x58D39A,0xF5EE3342375A6CF6ull},
        {0x58D39C,0xDA63BFF3EF23B65Cull},
        {0x58D3A0,0x2D3F3B073BFB6F0Aull},
        {0x58D3A2,0xBECA68A3ECE4D7F4ull},
        {0x58D3A6,0xD4709783AE9A7257ull},
        {0x58D3A9,0xF5F4BB42375FBFBCull},
        {0x58D3AB,0x5362F6E62D3C9ECCull},
        {0x58D3AE,0xD623BA13544CA769ull},
        {0x58D3B2,0x202624A78930B1FBull},
        {0x58D3B5,0x9069C1E66B094D13ull},
        {0x58D3B7,0xC415B842CE9C1242ull},
        {0x58D3B9,0x78CB0BFD9CB4C63Bull},
        {0x58D3BD,0xDB8C029707E89421ull},
        {0x58D3C1,0x89E9AE1960F4A6ECull},
        {0x58D3C2,0x14CC39B18D5934F1ull},
        {0x58D3CA,0xE7FEBC5FF2422C8Eull},
        {0x58D3CD,0x5E3C56489D7D3440ull},
        {0x58D3CF,0x12964768AB035144ull},
        {0x58D3D7,0x15C2B35B79A13210ull},
        {0x58D3DA,0x602F19AC7B919DF6ull},
        {0x58D3DC,0x78CB0BFD9CB4C63Bull},
        {0x58D3E0,0xDB8C029707E89421ull},
        {0x58D3E4,0x89E9AE1960F4A6ECull},
        {0x58D3E5,0x78CB0BFD9CB4C63Bull},
        {0x58D3E9,0x7817D508A6807A0Dull},
        {0x58D3EC,0x660B732CBB46094Aull},
        {0x58D3EE,0x5E8209275FBC7ADCull},
        {0x58D3F1,0xDB8C029707E89421ull},
        {0x58D3F5,0x89E9AE1960F4A6ECull},
    };
    const auto a=verifyFunction(s,f,lookup,0x58df0e);
    const auto b=verifyFunction(s,f,status,0x58d3f6);
    return a && b;
}
