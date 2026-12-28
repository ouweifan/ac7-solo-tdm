-- A pre-existing file is never accepted or overwritten. Keep the local ledger
-- as the fallback for no collector, unsupported weapons and incomplete evidence.
return function(c)
    local path=c.dir.."pilot-count.tmp"
    local stale=io.open(path,"rb")
    if stale then stale:close();return end
    local sync=assert(package.loadlib(c.dir.."wing.dll","syncPilot"))
    sync()
    local f=io.open(path,"rb")
    if not f then return end
    local s=f:read(129)
    f:close()
    if not os.remove(path) or not s or #s>128 then return end
    local round,events,kind,base,last,delta=s:match("^PILOT (%d+) (%d+) ([12]) (%d+) (%d+) (%d+)\n$")
    if not round then return end
    local n,a,b,h=tonumber(events),tonumber(base),tonumber(last),tonumber(delta)
    if tonumber(round)~=c.round or n>512 or a>b or b>100000 or b-a~=h or h>n or
       (kind=="1" and (a~=0 or h==0)) then return end
    local sum=0
    for i=0,7 do sum=sum+c.ledger[i].hit end
    if n~=sum or h~=c.ledger[0].hit then return end
    return h,kind=="1" and "first" or "delta",a,b
end
