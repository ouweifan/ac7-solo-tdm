#pragma once
#include <cstdio>
#include <share.h>
// The game-thread writer must coexist with read-only diagnostics. Keep competing
// writers out. Existing callers still refuse the operation on an actual failure.
static unsigned evidenceOpens{},evidenceFailures{};
static int openEvidence(FILE** out,const wchar_t* path){
    *out=_wfsopen(path,L"ab",_SH_DENYWR);
    if(*out){++evidenceOpens;return 0;}
    ++evidenceFailures;
    return 1;
}
