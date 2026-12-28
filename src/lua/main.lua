local dir=...
local menu,log,valid,one=assert(loadfile(dir.."menu-base.lua"))(dir)
local function read(f)
    local stream=io.open(dir..f,"r")
    if not stream then return end
    local v=stream:read("*l") stream:close() return v
end
local function write(f,txt)
    local stream=assert(io.open(dir..f,"wb"))
    assert(stream:write(txt)) assert(stream:close())
end
local function remove(f)
    if read(f)~=nil then assert(os.remove(dir..f)) end
end
local function protect(fn,...)
    local ok,res=pcall(fn,...)
    if not ok then log("ERROR",res) end
    return ok,res
end
local function later(ms,fn)
    ExecuteInGameThreadWithDelay(ms,function()ExecuteInGameThread(function()protect(fn)end)end)
end
local replay=tonumber(read("replay.once") or "0")
remove("replay.once")
local auto=replay and replay>0 and replay<=os.time() and os.time()-replay<100
local home=tonumber(read("home.once") or "0")
remove("home.once")
local back=home and home>0 and home<=os.time() and os.time()-home<100
if back then auto=false end
if auto or back then assert(loadfile(dir.."replay-title.lua"))(dir) end
local phase="menu"
local openOnce=false
local ui,after,ctx,pending,menuTick,menuLoop
local function shutdown()
    if not ctx or not valid(ctx.pc) or not ctx.pc:IsLocalController() or not ctx.sys:IsStandalone(ctx.gm) then return end
    log("SWITCH","quit")
    ctx.sys:QuitGame(ctx.gm,ctx.pc,0)
end
local function signal(s,detail)
    log("SIGNAL",s,s=="fail" and detail or "")
    if s=="native" then
        phase="native" after=false
        if ui then ui.remove() ui=nil end
        ctx=detail
        if not menuLoop then menuLoop=LoopInGameThreadWithDelay(36,menuTick) end
    elseif s=="travel" then
        if ui then ui.remove(true) ui=nil end
    elseif s=="flight" then
        phase="flight"
        ui=nil ctx=nil
        detail.onLobby=function(world)
            phase="saving"
            -- Back up the actual saved result on the helper process, after
            -- the stock save queue was observed idle on two distinct frames.
            protect(assert(loadfile(dir.."return-menu.lua")),dir,world,log,function(c,panel)
                ctx=c
                local function fallback(err)
                    log("REARM_ERROR",tostring(err))
                    phase="lobby" after=true
                    local ok,label=pcall(dofile(dir.."hangar-screen.lua"),c,panel,pending,true)
                    ui=ok and label or {status=function()end, input=function()end}
                    if not ok then log("HINT_ERROR",label) end
                    ctx.room=panel
                    log("REMATCH_OPEN")
                end
                local function checkpoint()
                    remove("checkpoint.result")
                    assert(package.loadlib(dir.."menu-service.dll","checkpoint"))()
                    local function wait(i)
                        if phase~="saving" or ctx~=c then return end
                        local response=read("checkpoint.result")
                        if not response and i<90 then later(200,function()wait(i+1)end) return end
                        if response~="READY" then fallback("backup not confirmed") return end
                        local okResume,err=pcall(detail.resume,c)
                        if not okResume then fallback(err) return end
                        log("REARMED",c.round)
                    end
                    later(240,function()wait(0)end)
                end
                local ok,err=pcall(checkpoint)
                if not ok then fallback(err) end
            end)
        end
    elseif s=="fail" then
        phase="error"
        if ui then protect(ui.status,"本地房间未能启动，按 F4 安全返回") end
    end
end
local function startFlight()
    local c=menu()
    assert(c and c.pc:GetAddress()==ctx.pc:GetAddress(),"menu changed")
    phase="forming"
    if ui then ui.status("正在创建本地房间…") end
    local ok,msg=pcall(dofile(dir.."start-local.lua"),dir,signal)
    if not ok then signal("fail",msg) end
end
pending=function(mode,roster,round)
    if phase~="menu" and phase~="lobby" then return false end
    local op=mode=="home" and "home" or after and "again" or "start"
    if op~="home" then
        write("roster.ini.pending",roster)
        write("round.ini.pending",round)
    end
    local result=op=="start" and "start.result" or "handoff.result"
    remove(result)
    local method=assert(package.loadlib(dir.."menu-service.dll",op))
    phase="waiting"
    method()
    log("SERVICE",op)
    local function poll(i)
        if phase~="waiting" then return end
        local state=read(result)
        if not state and i<180 then later(150,function()poll(i+1)end) return end
        if state~="READY" then
            phase="error" log("SERVICE_STOP",op,state)
            if ui then ui.status("备份或切换未完成，按 F4 返回") end return
        end
        if op=="start" then
            local ok,why=pcall(startFlight)
            if not ok then signal("fail",tostring(why)) end
        else
            local ok,why=pcall(shutdown)
            if not ok then log("QUIT_ERROR",why) if ui then ui.status("请关闭游戏，Steam 将继续切换") end end
        end
    end
    later(180,function()poll(0)end)
    return true,op=="start" and "正在备份存档并创建本地房间…" or "正在安全结束房间，Steam 将自动重新启动游戏…"
end
local focused=dofile(dir.."sortie-link.lua")
local function key(k)
    if phase=="menu" and not ui and k=="F6" and not auto and not openOnce then
        openOnce=assert(loadfile(dir.."replay-title.lua"))(dir,true)==true
        if openOnce then log("TITLE_SHORTCUT") end
        return
    end
    if phase=="native" then
        if k=="F4" then phase="lobby" pending("home")
        elseif ctx and ctx.input then ctx.input(k) end
        return
    end
    if phase=="error" and k=="F4" and ctx and valid(ctx.gm) then
        if not after and not read("session.tsv") then
            if ui then protect(ui.remove) end
            ui=nil phase="menu" return
        end
        phase="lobby" pending("home") return
    end
    if not ui or (phase~="menu" and phase~="lobby") then return end
    if not after then
        local c=menu()
        local w=one("MainMenu_C")
        if not c or not valid(w) or w:GetAddress()~=ui.owner or (not ui.active() and not w:IsEnableControl()) then return end
        if not ui.active() and k~="F6" then return end
    end
    if after then
        if k=="F4" then pending("home") return end
        if not valid(ctx.room) or not ctx.room:IsVisible() or not ctx.room:IsEnableControl() then return end
        local dia=one("DialogManager")
        if not valid(dia) or not dia:IsDialogStackEmpty() then return end
        if focused(ctx.room,k,true) then
            log("REMATCH_CONFIRM",k)
            k="F6"
        end
    end
    if k=="F6" then
        local function all(path)
            local f=assert(io.open(dir..path,"r"))
            local t=f:read("*a") f:close() return t
        end
        local ok,msg=pending("play",all("roster.ini"),all("round.ini"))
        if ok then ui.status(msg) end
        return
    end
    ui.input(k)
end
-- One long-lived game-thread action. Do not enqueue an async Lua closure per
-- frame. In the hangar even the preview plane can disappear between inputs.
local padDown,padFailed,scanDelay=true,false,0
local function samplePad()
    if phase=="lobby" and (not valid(ctx.room) or not ctx.room:IsVisible() or
        not ctx.room:IsEnableControl()) then return true end
    if not valid(ctx.pc) or not valid(ctx.gm) or not ctx.sys:IsStandalone(ctx.gm) or
        not ctx.pc:IsLocalController() then return false end
    return ctx.pc:IsInputKeyDown({KeyName=FName("Gamepad_FaceButton_Bottom")}) or
        ctx.pc:IsInputKeyDown({KeyName=FName("TM_ButtonA")})
end
local function confirmPad()
    if phase=="lobby" or (phase=="native" and ctx and ctx.inRoom and not ctx.botEditing) then
        protect(key,"PAD_CONFIRM")
    end
end
menuTick=function()
    if phase=="native" and ctx and ctx.scan then
        if scanDelay<=0 then
            scanDelay=5
            local ok,err=pcall(ctx.scan)
            if not ok then
                ctx.inRoom=false
                log("ROOM_ERROR",tostring(err))
                scanDelay=24
            end
        else scanDelay=scanDelay-1 end
    end
    if padFailed or not ctx or not (phase=="lobby" or
        (phase=="native" and ctx.inRoom and not ctx.botEditing)) then
        padDown=true
        return
    end
    local ok,down=pcall(samplePad)
    if not ok then padFailed=true log("PAD_INPUT_ERROR",tostring(down)) return end
    if down and not padDown then ExecuteInGameThread(confirmPad) end
    padDown=down
end
local accept={RETURN=true,SPACE=true,LEFT_MOUSE_BUTTON=true}
local function interested(k)
    if phase=="native" then
        return k=="F4" or k=="F5" or k=="F6" or k=="F8" or
            (ctx and (ctx.botEditing or (ctx.inRoom and accept[k])))
    end
    if phase=="lobby" then return k=="F4" or k=="F6" or accept[k] end
    if phase=="error" then return k=="F4" end
    return phase=="menu" and (k=="F6" or (ui and ui.active()))
end
for _,k in ipairs({"F6","F4","F5","F8","UP_ARROW","DOWN_ARROW","LEFT_ARROW","RIGHT_ARROW","PAGE_UP","PAGE_DOWN","RETURN","SPACE","LEFT_MOUSE_BUTTON","ESCAPE"}) do
    local function dispatch()
        if not interested(k) then return end
        if k~="F4" then protect(key,k) return end
        -- Alt+F4 is the Windows close command. The menu can see the F4
        -- edge too. Never turn a request to quit into a Steam relaunch.
        local owner,before=ctx,phase
        local function altDown()
            if not owner or not valid(owner.pc) then return false end
            return owner.pc:IsInputKeyDown({KeyName=FName("LeftAlt")}) or
                owner.pc:IsInputKeyDown({KeyName=FName("RightAlt")})
        end
        local ok,held=pcall(altDown)
        if not ok or held then return end
        later(350,function()
            if phase==before and ctx==owner and interested(k) and not altDown() then key(k) end
        end)
    end
    RegisterKeyBind(Key[k],function()
        if interested(k) then ExecuteInGameThread(dispatch) end
    end)
end
local function tick()
    if phase~="menu" then return end
    local c=menu()
    local w=c and one("MainMenu_C")
    if not valid(w) then
        if ui then protect(ui.remove) ui=nil ctx=nil end
        return
    end
    if ui and ui.owner~=w:GetAddress() then ui=nil end
    if not ui and w:IsEnableControl() then
        ctx=c
        ui=dofile(dir.."hangar-screen.lua")(c,w,pending,false)
        log("MAIN_ENTRY",back and "return" or "normal")
        if openOnce then
            openOnce=false
            key("F6")
        elseif auto then
            auto=false
            later(900,function()key("F6")end)
        end
    end
end
local queued=false
LoopAsync(500,function()
    if phase=="native" or phase=="forming" or phase=="flight" or phase=="lobby" then return true end
    if phase~="menu" then return false end
    if not queued then
        queued=true
        ExecuteInGameThread(function()
            queued=false protect(tick)
        end)
    end
    return false
end)
log("INIT",auto,back)
