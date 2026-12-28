local dir=... or './'
local h=dofile(dir..'hangar.lua')(dir)
local rows={'116 2 2,4,94,8','R','R','R','R','R','R','R'}
local n,largest,seed,miss,nmodels=0,0,0,0,{}
for _,cap in ipairs{2000,2250,2500,10000} do
    for _,idx in ipairs(h.all) do
        local lead=h.get(idx//10,idx%10,{})
        if lead.cost<=cap then
            seed=seed+7919
            local r,a,b=h.plan(rows,seed,lead,cap)
            assert(r,a)
            for i=1,7 do
                local u=r[i]
                nmodels[u.id]=true
                assert(u.cost+u.partCost<=cap and #u.parts<=8)
                assert(h.get(u.id,u.slot,u.parts).partCost==u.partCost)
            end
            local delta=math.abs(a-b)/math.min(a,b)
            largest=math.max(largest,delta)
            n=n+1
            if delta>.05 then miss=miss+1 end
        end
    end
end
local k=0 for _ in pairs(nmodels) do k=k+1 end
print('balanced cases',n,'over 5%',miss,'max gap',largest,'models',k)
assert(miss==0)
-- Confirm a fixed choice is never adjusted during team balancing.
local lead=h.get(118,2,{136,135,134,10,97,91,139,117})
rows[2]='M' rows[3]='U' rows[4]='138 0 -'
assert(not h.plan(rows,137,lead,2250))
local p=h.plan(rows,137,lead,10000)
assert(p[2].id==118 and p[2].partCost==370 and p[6].id==138)
print('custom, budget rejection, follow A1, and open random pass')
for _,cap in ipairs({2000,2250,2500,10000}) do
    for i=2,8 do rows[i]='U' end
    for i=1,25 do
        local team=h.plan(rows,i*9931,h.get(116,2,{}),cap)
        for j=1,7 do
            local u=team[j]
            assert(u.cost+u.partCost<=cap)
            assert(h.get(u.id,u.slot,u.parts).partCost==u.partCost)
        end
    end
end
print('100 unrestricted random rosters within room limits')
