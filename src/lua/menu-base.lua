local dir=...
local function log(...)
    local f=io.open(dir.."menu.log","a")
    if f then
        f:write(os.time())
        for _,v in ipairs({...}) do f:write("\t",tostring(v)) end
        f:write("\n") f:close()
    end
end
local function valid(o)return o and o:IsValid()end
local function one(k)
    local t=FindAllOf(k) or {}
    if #t==1 and valid(t[1]) then return t[1] end
end
local ready=dofile(dir.."main-ready.lua")
local function menu()
    local gm=one("NimbusGameMode")
    if not valid(gm) or gm:GetClass():GetFName():ToString()~="AceUIGameMode_C" then return end
    local gs=StaticFindObject("/Script/Engine.Default__GameplayStatics")
    local sys=StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
    if not sys:IsStandalone(gm) or gm:GetWorld():GetFullName()~="World /Game/UI/Menu/Menu.Menu" then return end
    local pc=gs:GetPlayerController(gm,0)
    local dlg=one("DialogManager")
    if not valid(dlg) or not dlg:IsDialogStackEmpty() or not ready(pc) or valid(gs:GetPlayerController(gm,1)) then return end
    local gi=gs:GetGameInstance(gm)
    if not valid(gi) or gi:IsVRMode() or gi:GetMissionID()~=-1 or valid(one("MultiLobbyWidget")) then return end
    return {gm=gm,pc=pc,gi=gi,gs=gs,sys=sys,dir=dir,log=log}
end
return menu,log,valid,one
