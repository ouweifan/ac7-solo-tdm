#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "paths.hpp"
#include <cwchar>
struct lua_State;
static int request(const wchar_t* operation) {
    const auto dir=AC7_FILE(L"");
    const auto service=AC7_FILE(L"MenuSession.exe");
    wchar_t line[1024]{};
    swprintf_s(line,L"\"%s\" %s %lu",service,operation,GetCurrentProcessId());
    STARTUPINFOW startup{};startup.cb=sizeof(startup);
    PROCESS_INFORMATION child{};
    if(CreateProcessW(service,line,nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,dir,&startup,&child)){
        CloseHandle(child.hThread);CloseHandle(child.hProcess);
    }
    return 0;
}
extern "C" __declspec(dllexport) int start(lua_State*){return request(L"start");}
extern "C" __declspec(dllexport) int checkpoint(lua_State*){return request(L"checkpoint");}
extern "C" __declspec(dllexport) int again(lua_State*){return request(L"again");}
extern "C" __declspec(dllexport) int home(lua_State*){return request(L"home");}
