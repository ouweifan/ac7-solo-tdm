// Local first-chance diagnostic. Never handle, alter or retry the exception.
// Record fault type, module-relative site and current Bot call counts only.
namespace trace {
HANDLE out=INVALID_HANDLE_VALUE;
PVOID callback{};
volatile LONG recorded{};
Ref mod{},loader{};
LONG CALLBACK observe(PEXCEPTION_POINTERS e){
    if(!e||!e->ExceptionRecord||out==INVALID_HANDLE_VALUE)return EXCEPTION_CONTINUE_SEARCH;
    const auto ex=e->ExceptionRecord;
    if(ex->ExceptionCode!=EXCEPTION_ACCESS_VIOLATION&&ex->ExceptionCode!=EXCEPTION_ILLEGAL_INSTRUCTION)
        return EXCEPTION_CONTINUE_SEARCH;
    if(InterlockedIncrement(&recorded)>6)return EXCEPTION_CONTINUE_SEARCH;
    const Ref pc=reinterpret_cast<Ref>(ex->ExceptionAddress);
    MEMORY_BASIC_INFORMATION loc{};
    const bool inLoader=loader&&VirtualQuery(reinterpret_cast<void*>(pc),&loc,sizeof(loc))&&
        reinterpret_cast<Ref>(loc.AllocationBase)==loader;
    const DWORD module=(pc>=image&&pc<image+0x2500000)?1:(pc>=mod&&pc<mod+0x200000)?2:inLoader?3:0;
    const DWORD offset=module==1?DWORD(pc-image):module==2?DWORD(pc-mod):inLoader?DWORD(pc-loader):0;
    const bool owner=GetCurrentThreadId()==run.thread;
    DWORD b[]={ex->ExceptionCode,module,offset,DWORD(owner),owner?run.submits:0,owner?run.polls:0,
               ex->NumberParameters>=1?DWORD(ex->ExceptionInformation[0]):0,
               ex->NumberParameters>=2&&ex->ExceptionInformation[1]<0x10000?DWORD(ex->ExceptionInformation[1]):0xffffffffu};
    DWORD n{};
    WriteFile(out,b,sizeof(b),&n,nullptr);
    // Record relative call sites only, never arguments, memory contents or
    // absolute addresses. Keep the existing first-chance handler passive.
    if((inLoader||module==1)&&owner&&recorded==1){
        void* chain[64]{};
        const auto depth=CaptureStackBackTrace(0,64,chain,nullptr);
        for(unsigned j=0;j<depth;++j){
            const auto at=reinterpret_cast<Ref>(chain[j]);
            MEMORY_BASIC_INFORMATION site{};
            if(!VirtualQuery(chain[j],&site,sizeof(site)))continue;
            const auto start=reinterpret_cast<Ref>(site.AllocationBase);
            const DWORD group=start==image?1:start==mod?2:start==loader?3:0;
            if(!group||at<start||at-start>0x4000000)continue;
            DWORD row[]={0x46524d45u,group,DWORD(at-start),j,0,0,0,0};
            WriteFile(out,row,sizeof(row),&n,nullptr);
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
void start(){
    MEMORY_BASIC_INFORMATION mbi{};
    if(!VirtualQuery(&run,&mbi,sizeof(mbi)))return;
    mod=reinterpret_cast<Ref>(mbi.AllocationBase);
    loader=reinterpret_cast<Ref>(GetModuleHandleW(L"UE4SS.dll"));
    out=CreateFileW(AC7_FILE(L"exception.bin"),GENERIC_WRITE,
        FILE_SHARE_READ,nullptr,CREATE_NEW,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(out!=INVALID_HANDLE_VALUE)callback=AddVectoredExceptionHandler(0,observe);
}
void stop(){
    if(callback){RemoveVectoredExceptionHandler(callback);callback=nullptr;}
    if(out!=INVALID_HANDLE_VALUE){CloseHandle(out);out=INVALID_HANDLE_VALUE;}
}
}
void diagnostics(Ref s){
    if(!sameMenu())return;
    const Ref head=object(s+0xd0);
    const unsigned count=number(s+0xd8);
    log("FILTER_COUNT",count,number(s+0x30),number(s+0x1a4),number(run.manager+0x1e0)&255);
    if(!available(head,16)||count>12)return;
    auto node=object(head);
    for(unsigned k=0;k<count&&node!=head;++k){
        if(!available(node,24))break;
        const auto a=object(node+16);
        if(!available(a,64))break;
        auto key=reinterpret_cast<const char*>(a+16);
        if(object(a+32)<=15&&object(a+40)==15){
            if(object(a)==image+0x304f4a0){
                if(!std::strcmp(key,"user3"))log("FIXED",number(a+56));
                if(!std::strcmp(key,"sessionkind"))log("VERSION",unsigned(number(a+56)==number(s+0x10)));
            }else if(object(a)==image+0x3054520&&available(a,88)&&
                     (!std::strcmp(key,"gamemap")||!std::strcmp(key,"gamemode"))){
                const auto n=object(a+72);
                auto v=object(a+80)>15?object(a+56):a+56;
                if(n<60&&available(v,n+1)){
                    char msg[76]="FIELD_";
                    for(unsigned j=0;j<n;++j){
                        const auto c=reinterpret_cast<const char*>(v)[j];
                        msg[j+6]=((c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c==':')?c:'_';
                    }
                    log(msg,k,unsigned(n));
                }
            }
        }
        node=object(node);
    }
}
