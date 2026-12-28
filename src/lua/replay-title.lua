local dir,manual=...
local bootToken=os.time()
local booted=false
local function tryStart()
    if booted or os.time()-bootToken>88 then return end
    local function valid(v) return v and v:IsValid() end
    local function one(k)
        local items=FindAllOf(k) or {}
        if #items==1 and valid(items[1]) then return items[1] end
    end
    local ui=one("MainTitle_C")
    if not valid(ui) or not ui:IsVisible() or ui:GetVisibility()~=4 then return end
    local gm,gi=one("NimbusGameMode"),one("NimbusGameInstance")
    local sys=StaticFindObject("/Script/Engine.Default__KismetSystemLibrary")
    local gs=StaticFindObject("/Script/Engine.Default__GameplayStatics")
    local dialog=one("DialogManager")
    if not valid(gs) or not valid(sys) or not valid(gm) or not valid(gi) or gi:IsVRMode()
        or not sys:IsStandalone(gm) or gm:GetClass():GetFName():ToString()~="AceUIGameMode_C"
        or gm:GetWorld():GetFullName()~="World /Game/UI/Menu/Menu.Menu" or not valid(dialog)
        or not dialog:IsDialogStackEmpty() or gs:GetGameInstance(gm):GetAddress()~=gi:GetAddress() then return end
    local pc=gs:GetPlayerController(gm,0)
    if not valid(pc) or not pc:IsLocalController() or valid(gs:GetPlayerController(gm,1)) or
        not valid(ui:GetOwningPlayer()) or ui:GetOwningPlayer():GetAddress()~=pc:GetAddress() then return end
    local start=assert(package.loadlib(dir.."quick-start.dll","beginStandalone"))
    local path=dir.."title.tmp"
    local f=assert(io.open(path,"wb"))
    local wrote=f:write(string.format("%x %x %x %x %x %x",gi:GetAddress(),gm:GetWorld():GetAddress(),
        gm:GetAddress(),gi:GetClass():GetAddress(),gi.GameInformation:GetAddress(),ui:GetAddress()))
    assert(f:close() and wrote)
    local ok=pcall(start)
    assert(os.remove(path))
    local file=assert(io.open(dir.."title.tsv","rb"))
    local rows=file:read("*a")
    file:close()
    booted=not ok or rows:find("LOCAL_BOOT_REQUEST",1,true)~=nil or rows:find("BOOT_ERROR",1,true)~=nil
end
if manual then tryStart() return booted end
for _,delay in ipairs({17000,21000,25000,30000,34500,41500,52000,70000}) do
    ExecuteInGameThreadWithDelay(delay,function()
        local ok,why=pcall(tryStart)
        if not ok then
            booted=true
            local out=io.open(dir.."title.tsv","ab")
            if out then out:write("START_FAILED\t",tostring(why),"\n") out:close() end
        end
    end)
end
