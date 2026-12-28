local dir=...

local take,idx
local function valid(v) return v and v:IsValid() end
local function id(v) return valid(v) and v:GetAddress() or 0 end
local function name(v) return valid(v) and v:GetClass():GetFName():ToString() or "-" end
return function(c,out,step,m,pc)
    if step=="init" then
        c.tail=false
        assert(c.sys:IsStandalone(m) and name(m)=="AceUIGameMode_C" and pc:IsLocalController())
        local sample=assert(package.loadlib(dir.."wing.dll","sample"))
        local fn=StaticFindObject("/Script/Nimbus.Mission:IsMissionStarted")
        assert(valid(fn))
        idx=0
        local observed=false
        c.bind("/Script/Nimbus.MissionStateManager",function(fn) NotifyOnNewObject("/Script/Nimbus.MissionStateManager",fn) end,function(v)
            if observed or not c.slots or not c.slots[7] or not valid(v) then return end
            local ok,why=pcall(function()
                local ms=v:GetOuter()
                if name(ms)~="Mission" or not valid(ms.TransitionStateFactory) then return end
                local mode=c.gs:GetGameMode(ms)
                if name(mode)~="AceTeamDeathMatchGameMode_C" or not c.sys:IsStandalone(mode) then return end
                assert(mode:GetWorld():GetFullName()==c.map.world and c.gi:GetMissionID()==c.map.id)
                assert(id(c.gs:GetGameInstance(mode))==id(c.gi) and mode.NumPlayers==1 and mode.NumBots==c.engineBots)
                assert(mode.GameState.PlayerArray:GetArrayNum()==8 and not valid(c.gs:GetPlayerController(mode,1)))
                local human=c.gs:GetPlayerController(mode,0)
                assert(human:IsLocalController() and id(human.Pawn)==c.slots[0].pawn and id(mode.LocalPlayerPlane)==id(human.Pawn))
                assert(not valid(c.gi.MapChangeManager.PendingRequestInfo.TransitionDelay))
                local factory=ms.TransitionStateFactory
                assert(name(factory)=="MissionTransitionStateFactory" and id(factory:GetOuter())==id(ms))
                observed=true
                out("FACTORY",name(ms),name(factory),name(v),tostring(valid(ms.StateManager)))
                local file=dir.."transfer.tmp"
                local f=assert(io.open(file,"w"))
                f:write(string.format("%x\n%x\n%x\n%x\n%x\n%x\n%x\n%x\n",id(mode),id(c.gi),id(factory),id(ms),id(fn),id(mode:GetWorld()),id(human.Pawn),3))
                f:write(string.format("%x\n",c.seconds)) f:close()
                local result,reason=pcall(sample)
                assert(os.remove(file))
                assert(result,reason)
            end)
            if not ok then out("CHOICE_ERROR",tostring(why)) end
        end)
        take=function(tag,mode)
            if not valid(mode) or not c.sys:IsStandalone(mode) or id(c.gs:GetGameInstance(mode))~=id(c.gi) then return end
            local inMenu=tag=="menu"
            assert(mode:GetWorld():GetFullName()==(inMenu and "World /Game/UI/Menu/Menu.Menu" or c.map.world))
            assert(name(mode)==(inMenu and "AceUIGameMode_C" or "AceTeamDeathMatchGameMode_C"))
            local state,ms
            if not inMenu and tag~="allocated" then
                local all=FindAllOf("Mission") or {}
                if #all==1 and id(c.gs:GetGameMode(all[1]))==id(mode) then
                    ms=all[1]
                    local sm=ms.StateManager
                    if valid(sm) and sm.MissionStateStack:GetArrayNum()==1 then
                        sm.MissionStateStack:ForEach(function(_,o) state=o:get() end)
                    end
                end
            end
            if tag=="flight" and c.actualKit and not valid(state) and valid(ms) and not ms:IsMissionStarted() then
                c.waitStack=(c.waitStack or 0)+1
                if c.waitStack==1 or c.waitStack%10==0 then
                    out("NATIVE_WAIT",c.waitStack,ms.StateManager.MissionStateStack:GetArrayNum(),
                        ms.StateManager.RequestedMissionStateQueue:GetArrayNum(),tostring(c.gs:IsGamePaused(mode)))
                end
                if c.waitStack<=60 then
                    ExecuteInGameThreadWithDelay(20,function() ExecuteInGameThread(function()
                        if valid(mode) and valid(ms) and not c.departed then
                            local ok,why=pcall(take,"flight",mode)
                            if not ok then out("NATIVE_WAIT_ERROR",tostring(why)) end
                        end
                    end) end)
                    return
                end
            end
            local allow,alphaMask=false,0
            if tag=="flight" then
                local player=c.gs:GetPlayerController(mode,0)
                local spots,seen={},{}
                c.gs:GetAllActorsOfClass(mode,StaticFindObject("/Script/Nimbus.MultiPlayerStart"),spots)
                for _,e in ipairs(spots) do
                    local s=e:get()
                    if valid(s) and id(s:GetWorld())==id(mode:GetWorld()) and s.IsTeam and not s.IsRespawn then
                        local i=tonumber(s.PlayerStartTag:ToString():match("^TeamPlayer([0-7])$"))
                        if i then assert(seen[i]==nil) seen[i]=s.InTeamA end
                    end
                end
                for i=0,7 do
                    assert(seen[i]==(i%2==0))
                    if seen[i] then alphaMask=alphaMask+2^i end
                    out("SPOT",i,tostring(seen[i]))
                end
                allow=valid(player) and player:IsLocalController() and valid(player.Pawn)
                    and id(player.Pawn)==id(mode.LocalPlayerPlane) and player.Pawn:IsActivated()
                    and mode.GameState.PlayerArray:GetArrayNum()==8 and mode.NumPlayers==1 and mode.NumBots==c.engineBots
                    and #(FindAllOf("NetworkDummyController") or {})==0 and valid(ms) and not ms:IsMissionStarted()
                    and c.gs:IsGamePaused(mode) and name(state)=="MissionMultiTransitionState"
                allow=allow and not valid(c.gi.MapChangeManager.PendingRequestInfo.TransitionDelay)
                out("ALLOW",tostring(allow))
            end
            idx=idx+1
            local file=dir.."transfer.tmp"
            local f=assert(io.open(file,"w"))
            f:write(string.format("%x\n%x\n%x\n%x\n%x\n%x\n%x\n%x\n",id(mode),id(c.gi),id(state),id(ms),id(fn),id(mode:GetWorld()),id(mode.GameSession),allow and 1 or (tag=="leave" and 2 or 0)))
            f:write(string.format("%x\n%x\n",c.seconds,alphaMask)) f:close()
            local ok,msg=pcall(sample)
            assert(os.remove(file))
            assert(ok,msg)
            if allow then
                local meta=assert(io.open(dir.."wing-meta.tsv","rb"))
                local installed=meta:read("*a"):match("\nINSTALL\t1\r?\n")
                meta:close()
                if not installed then out("INSTALL_FAILED",tag) return end
                local pilot=c.gs:GetPlayerController(mode,0)
                local ui,hide=dofile(dir.."wing-ui.lua")(c,out,mode,pilot)
                local flight,stop=dofile(dir.."wing-ai.lua")(c,out,mode,pilot)
                local scenes=dofile(dir.."scenes.lua")(c,out)
                c.extra=function(t,g,player,mission)
                    ui(t,g,player,mission)
                    flight(t,g,player,mission)
                    scenes(t,g,player)
                end
                c.finish=function()
                    local ok,err=pcall(stop)
                    hide()
                    assert(ok,err)
                end
                dofile(dir.."wait-clock.lua")(c,out,mode)
            elseif tag=="leave" and c.finish then c.finish() end
            out("ENGINE",idx,tag,name(mode.GameSession),name(mode.GameState),name(mode.LocalPlayerPlane),
                tostring(mode:GetMatchState():ToString()),tostring(c.sys:IsStandalone(mode)))
            out("CHECKPOINT",idx,tag,valid(mode.GameState) and mode.GameState.PlayerArray:GetArrayNum() or -1,name(state),
                valid(ms) and tostring(ms:IsMissionStarted()) or "-",tostring(valid(mode.LocalPlayerPlane)),
                tostring(valid(c.gi.MapChangeManager.PendingRequestInfo.TransitionDelay)))
        end
        dofile(dir.."points.lua")(c,out)
        for _,ty in ipairs({"World","GameInstance","MultiPlayerGameMode"}) do
            local cl=StaticFindObject("/Script/"..(ty=="MultiPlayerGameMode" and "Nimbus." or "Engine.")..ty)
            if valid(cl) then
                cl:ForEachProperty(function(p)
                    local k=p:GetFName():ToString()
                    if k=="LocalPlayerPlane" or k=="OwningGameInstance" or k=="LocalPlayers" or k=="WorldContext" or k=="WorldType" then
                        out("LAYOUT",ty,k,p:GetOffset_Internal())
                    end
                end)
            end
        end
        take("menu",m)
    end
    if step~="init" and step~="menu" then take(step,m) end
end
