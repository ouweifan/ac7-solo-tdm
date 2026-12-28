-- Exercise the shipped resolver and actual local presets without loading AC7.
local dir=... or "./"
local h=dofile(dir.."hangar.lua")(dir)
local slots,weapons,models,parts,sets,items={},{},0,0,0,0
for line in io.lines(dir.."catalog.tsv") do
    if line:match("^P\t") then parts=parts+1 end
    local n,i,w,main,ammo=line:match("^A\t(%d+)\t(%d)\t[%w_]+\t([%w_]+)\t(%d+)\t(%d+)")
    if n then
        n,i=tonumber(n),tonumber(i)
        local a=h.get(n,i,{})
        assert(a.weapon==w and tonumber(main)==a.main and tonumber(ammo)==a.ammo)
        if not slots[n] then models=models+1 slots[n]=0 end
        slots[n]=slots[n]+(1<<i)
        weapons[w]=(weapons[w] or 0)+1
        items=items+1
    end
end
for _,v in pairs(slots) do assert(v==7) end
local list={}
for k in pairs(weapons) do list[#list+1]=k end
table.sort(list)
assert(models==47 and items==141 and #list==32 and parts==105)
assert(h.get(116,2,{}).weapon=="plsl" and not pcall(h.get,116,3,{}))
local empty=0
local f=io.open(dir.."sets.tmp","r")
if f then
    for line in f:lines() do
        local v,p={},{}
        for n in line:gmatch("%-?%d+") do v[#v+1]=tonumber(n) end
        for i=7,#v do if v[i]>0 then p[#p+1]=v[i] end end
        assert(v[1]==sets and #v>=6)
        if v[2]==-1 then
            -- Stock AIRCRAFT SET keeps a slot for an unassigned preset.
            empty=empty+1
        else
            assert(h.get(v[2],v[3],p))
        end
        sets=sets+1
    end
    f:close()
    assert(sets==15)
end
-- Fractional and mixed hits, a clipped final shot and an assist.
local ledger=dofile(dir.."contributions.lua")(98)
local totals={[0]=0,0,0,0,0,0,0,0}
local function applied(n,by,actual,left)
    totals[by]=math.floor((totals[by]+actual)*10+0.5)/10
    local final,match=ledger.hit(n,by,1,actual,left,totals)
    assert(match)
    return final
end
assert(not applied(1,4,5,93))
assert(not applied(2,4,40,53))
assert(not applied(3,0,36.4,16.6))
local final=assert(applied(4,0,16.6,0))
assert(final.finisher==0 and final.others[1].slot==4 and final.others[1].damage==45)
ledger.respawn(1,98)
-- Live TLS sample on a 98 HP airframe. AC7 rounds 22.75 to 22.8.
for i=0,7 do totals[i]=0 end
assert(not applied(5,2,40,58))
assert(not applied(6,0,22.8,35.2))
assert(not applied(7,0,22.8,12.4))
local beam=assert(applied(8,0,12.4,0))
assert(beam.life==2 and beam.finisher==0 and #beam.others==1 and beam.others[1].damage==40)
for i=0,7 do totals[i]=0 end
ledger.respawn(1,98)
local single=assert(applied(9,0,98,0))
assert(single.life==3 and single.finisher==0 and #single.others==0)
return models,items,parts,sets,empty,table.concat(list," ")
