-- Only use an original start in the same world. Verify the result independently.
return function(out,seat,spots,refs,minimum,floor,raw)
    local function reject(reason)
        out("PICK_SKIP",seat,reason)
    end
    if not raw then return reject("absent") end
    local fields={}
    for token in raw:gmatch("%S+") do fields[#fields+1]=assert(tonumber(token)) end
    if #fields~=8 or fields[1]~=1 or fields[2]~=#refs or #refs<1 then return reject("status") end
    local _,_,x,y,z,pitch,yaw,roll=table.unpack(fields)
    if not (pitch==0 and roll==0 and math.abs(yaw)<=360 and z>=floor) then return reject("angles-height") end
    local cx,cy,cz=0,0,0
    for _,v in ipairs(refs) do cx,cy,cz=cx+v[1],cy+v[2],cz+v[3] end
    cx,cy,cz=cx/#refs,cy/#refs,cz/#refs
    local selected,nearest,heading,central
    local candidates,best=0,math.huge
    for _,entry in ipairs(spots) do
        local o=entry:get()
        local a=o:K2_GetActorLocation()
        local d,angle=math.huge,nil
        for _,v in ipairs(refs) do
            local dx,dy,dz=v[1]-a.X,v[2]-a.Y,v[3]-a.Z
            local ds=dx*dx+dy*dy+dz*dz
            if ds<d then d,angle=ds,math.deg(math.atan(dy,dx)) end
        end
        if d>=minimum*minimum then
            local dist=math.sqrt((cx-a.X)^2+(cy-a.Y)^2+(cz-a.Z)^2)
            candidates,best=candidates+1,math.min(best,dist)
            if math.abs(a.X-x)<0.1 and math.abs(a.Y-y)<0.1 and math.abs(a.Z-z)<0.1 then
                if selected then return reject("ambiguous") end
                selected,nearest,heading,central=o,math.sqrt(d),angle,dist
            end
        end
    end
    if not selected then return reject("no-level-match") end
    local errorDeg=math.abs((yaw-heading+180)%360-180)
    if central-best>0.25 then return reject("center") end
    if errorDeg>0.1 then return reject("direction") end
    out("NATIVE_PICK",seat,#refs,candidates,nearest,central,best,yaw,errorDeg,selected:GetFName():ToString())
    return {o=selected,d=nearest,yaw=yaw}
end
