-- Called once per fresh AC7 process, on its game thread in a standalone main menu.
return function(dir,signal)
    local function method(name) return assert(package.loadlib(dir.."wing.dll",name)) end
    local owner=method("onMapOwner")
    local function session()
        local f=io.open(dir.."session.tsv","rb")
        if not f then return "" end
        local data=f:read("*a") f:close() return data
    end
    local token=os.time()
    local t=assert(io.open(dir.."local.txt","w"))
    t:write("TDM445 ",token,"\n") assert(t:close())
    assert(session()=="","stale local room data")
    method("onInstance")()
    assert(session():find("STEP\t1\t1",1,true),"not an idle standalone manager")
    method("onFirstMap")()
    assert(session():find("STEP\t2\t1",1,true),"manager changed")
    RegisterLoadMapPostHook(function() owner() end)
    assert(loadfile(dir.."flight-menu.lua"))("wing",1,signal,dir)
end
