-- Local multiplayer UI within the current menu's own WidgetTree.
return function(c,w,launch,after)
    local dir,log=c.dir,c.log
    local tree=w.WidgetTree
    local root=tree.RootWidget
    local owner=w:GetAddress()
    local hangar=dofile(dir.."hangar.lua")(dir)
    local model={}
    for s in ("F-4E F-15C F-15E F/A-18F F-15J F-35C A-10C F-2A F-14D F-16C F-22A Gripen-E MiG-21bis MiG-29A MiG-31B Mirage-2000-5 Su-57 Rafale-M Su-33 Su-34 Su-35S Su-37 Su-47 Typhoon YF-23 Su-30M2 ADF-11F X-02S Su-30SM F-104C ADF-01 ADFX-01 DarkStar F/A-18E F-14A F/A-18E-TGM F-14A-TGM Su-57-TGM ASF-X XFA-27 CFA-44 F-15-S/MTD F-16XL FB-22 - F/A-18F-Block-III F-2A-SK MiG-35D"):gmatch("%S+") do model[#model+1]=s end
    local planes,parts,names,ref={},{},{},{}
    for line in io.lines(dir.."catalog.tsv") do
        local b={}
        for v in line:gmatch("[^\t]+") do b[#b+1]=v end
        local n=tonumber(b[2])
        if b[1]=="A" and b[3]=="0" then planes[#planes+1]=n
        elseif b[1]=="P" then parts[#parts+1]=n names[n]=b[8] ref[n]={cat=1+tonumber(b[4]),cost=tonumber(b[5]),group=b[3]} end
    end
    local function read(path)
        local t={}
        for l in io.lines(dir..path) do t[#t+1]=l end
        return t
    end
    local raw=read("roster.ini")
    local stage,secs=read("round.ini")[1]:match("^([1-6]) (%d+)$")
    stage,secs=tonumber(stage) or 2,tonumber(secs) or 180
    local seed=os.time()
    local rows,mode={},{}
    local lineup=hangar.lineup(seed,nil,nil,c.budget) or hangar.lineup(seed)
    local seats={0,2,4,6,1,3,5,7}
    for j,i in ipairs(seats) do
        rows[j]=lineup[i]
        mode[j]=raw[j]=="R" and 2 or raw[j]=="M" and 3 or raw[j]=="U" and 4 or 1
    end
    local labels={"A1    玩家","A2    BOT 2","A3    BOT 4","A4    BOT 6","B1    BOT 1","B2    BOT 3","B3    BOT 5","B4    BOT 7"}
    local function get(j) return rows[mode[j]==3 and 1 or j] end
    local function serialize()
        local a={}
        for j=1,8 do
            local u=rows[j]
            hangar.get(u.id,u.slot,u.parts)
            a[j]=mode[j]==2 and "R" or mode[j]==3 and "M" or mode[j]==4 and "U" or
                (u.id.." "..u.slot.." "..(#u.parts==0 and "-" or table.concat(u.parts,",")))
        end
        return table.concat(a,"\n").."\n",stage.." "..secs.."\n"
    end
    local cyan={R=.24,G=.85,B=1,A=1}
    local white={R=.85,G=.95,B=1,A=1}
    local muted={R=.28,G=.53,B=.74,A=1}
    local gold={R=1,G=.65,B=.24,A=1}
    local red={R=1,G=.37,B=.34,A=1}
    local function make(kind,x,y,width,height,z)
        local u=StaticConstructObject(StaticFindObject("/Script/UMG."..kind),tree)
        assert(u and u:IsValid())
        local s=root:AddChildToCanvas(u)
        s:SetPosition({X=x,Y=y}) s:SetSize({X=width,Y=height}) s:SetZOrder(z or 63)
        u:SetVisibility(3)
        return u
    end
    local function text(x,y,width,size)
        local t=make("TextBlock",x,y,width,size*2+8)
        t.Font.Size=size t:SetFont(t.Font)
        t:SetShadowColorAndOpacity({R=0,G=.005,B=.012,A=.85}) t:SetShadowOffset({X=1.3,Y=1.3})
        return t
    end
    local function set(t,v,color)
        t:SetColorAndOpacity({SpecifiedColor=color or white,ColorUseRule=0})
        t:SetText(FText(v)) t:SetVisibility(3)
    end
    local function choice(list,v,d)
        for k,item in ipairs(list) do if v==item then return list[(k-1+d)%#list+1] end end
        return list[1]
    end
    local item=text(228,550,1020,21)
    local fields,blocks,used={},{},0
    local focus,seat,part=1,2,1
    local message=""
    local active,busy,locked=false,false,false
    local function lock()
        if not after and not locked and w:IsEnableControl() then w:SetIsEnableControl(false) locked=true end
    end
    local function unlock()
        if locked and w:IsValid() then w:SetIsEnableControl(true) end
        locked=false
    end
    local function line(x,y,v,color,size,width)
        used=used+1
        local entry=fields[used]
        if entry and (entry.x~=x or entry.y~=y or entry.size~=size) then
            entry.u:RemoveFromParent() entry=nil
        end
        if not entry then
            entry={x=x,y=y,size=size,u=text(x,y,width or 680,size or 19)}
            fields[used]=entry
        end
        set(entry.u,v,color)
    end
    local function rect(x,y,width,height,col,z)
        local r=make("Border",x,y,width,height,z)
        r:SetBrushColor(col) blocks[#blocks+1]=r
        return r
    end
    local function display()
        used=0
        if active and #blocks==0 then
            rect(510,128,1260,770,{R=.00012,G=.00065,B=.0023,A=.98},60)
            rect(510,128,1260,2,{R=.1,G=.65,B=1,A=.8},61)
            rect(510,896,1260,2,{R=.1,G=.65,B=1,A=.8},61)
            rect(1115,276,2,440,{R=.012,G=.10,B=.20,A=.62},61)
            rect(555,246,1160,1,{R=.06,G=.28,B=.55,A=.72},61)
            rect(555,760,1160,1,{R=.06,G=.28,B=.55,A=.72},61)
        end
        for _,r in ipairs(blocks) do r:SetVisibility(active and 3 or 1) end
        item:SetVisibility(1)
        if active then
            local a=get(seat)
            local function edit(n) return focus==n and gold or cyan end
            local function cursor(n) return focus==n and ">  " or "   " end
            line(555,155,"BOT    /    编队与配装",white,26)
            line(556,207,"4  vs  4        COST 上限  "..(not c.budget and "读取中" or c.budget==10000 and "不限" or tostring(c.budget)),muted,17)
            line(1160,175,(mode[seat]==2 or mode[seat]==4) and "预览配装，出击时重新抽选" or mode[seat]==3 and "出击时复制玩家确认的预设" or "玩家在原版机库选择出击预设",muted,18)
            for j=1,8 do
                local u=get(j)
                local y=306+((j-1)%4)*43+(j>4 and 244 or 0)
                local col=j==seat and gold or white
                if j==1 or j==5 then line(556,y-44,j==1 and "ALPHA    /    我方" or "BRAVO    /    对方",j==1 and cyan or red,18) end
                line(556,y,(j==seat and ">   " or "    ")..labels[j],col,18)
                line(748,y,j==1 and "原版机库" or mode[j]==2 and "均衡随机" or mode[j]==4 and "完全随机" or mode[j]==3 and "跟随 A1" or model[u.id-99],col,18)
                line(977,y,(j==1 or mode[j]==2 or mode[j]==4) and "—" or u.weapon:upper(),j==seat and gold or muted,18)
            end
            line(1155,262,cursor(1).."席位           "..labels[seat],edit(1),20)
            line(1155,312,cursor(2).."配置           "..({"自定义","均衡随机","跟随 A1","完全随机"})[mode[seat]],edit(2),20)
            line(1155,362,cursor(3).."机体           "..model[a.id-99],edit(3),20)
            line(1155,412,cursor(4).."特殊武器    "..a.weapon:upper().."   × "..a.ammo,edit(4),20)
            local costs={0,0,0}
            for _,id in ipairs(a.parts) do local q=ref[id] costs[q.cat]=costs[q.cat]+q.cost end
            local function slots(i) return costs[i].."/"..a.limits[i] end
            line(1155,465,cursor(5).."零件   "..#a.parts.."/8      COST   "..(a.cost+a.partCost),edit(5),19)
            line(1174,505,"机身  "..slots(1).."     武器  "..slots(2).."     其他  "..slots(3),muted,16)
            for j=1,8 do
                local id=a.parts[j]
                line(1174+((j-1)%2)*278,548+((j-1)//2)*38,id and names[id] or "—",id and white or muted,15,280)
            end
            local p=parts[part]
            local has=false
            for _,id in ipairs(a.parts) do if id==p then has=true end end
            line(1160,710,focus==5 and (part.."/"..#parts.."   "..names[p].."   ["..(has and "卸下" or "装上").."]") or " ",gold,17)
            line(556,779,busy and message or "↑ ↓  选择       ← →  更改       PgUp / PgDn  快选       Enter  装卸零件       F8  七机均衡随机",busy and gold or white,17,1180)
            line(556,832,message~="" and message or "F6  保存编队       Esc  取消       F5  下一架 BOT      均衡随机优先对空，目标队伍差 ≤ 5%",message~="" and gold or cyan,18,1175)
        end
        for j=used+1,#fields do fields[j].u:SetVisibility(1) end
    end
    local function selectPlane(u,id,slot)
        local fitted={}
        for _,v in ipairs(u.parts) do
            fitted[#fitted+1]=v
            if not pcall(hangar.get,id,slot,fitted) then fitted[#fitted]=nil end
        end
        if #fitted<#u.parts then message="更换机体后已移除超出槽位的零件" end
        return hangar.get(id,slot,fitted)
    end
    local function adjust(d)
        if focus==1 then seat=(seat-2+d)%7+2
        elseif focus==2 then
            if seat>1 then mode[seat]=(mode[seat]-1+d)%4+1 else message="玩家席位使用自定义配装" end
        elseif focus==3 or focus==4 then
            local u=get(seat)
            rows[seat]=selectPlane(u,focus==3 and choice(planes,u.id,d) or u.id,focus==4 and (u.slot+d)%3 or u.slot)
            mode[seat]=1
        elseif focus==5 then part=(part-1+d)%#parts+1
        elseif focus==6 then stage=(stage-1+d)%6+1
        elseif focus==7 then secs=choice({75,180,300},secs,d) end
    end
    local function togglePart()
        local u=get(seat)
        local fitted,p,add={},parts[part],true
        for _,v in ipairs(u.parts) do
            if v==p then add=false elseif ref[v].group~=ref[p].group then fitted[#fitted+1]=v end
        end
        if add then fitted[#fitted+1]=p end
        local ok,result=pcall(hangar.get,u.id,u.slot,fitted)
        if ok then rows[seat]=result mode[seat]=1 else message="零件槽不足，请先卸下其他零件" end
    end
    local function close()
        active=false display() unlock()
    end
    local function input(k)
        if busy then return end
        message=""
        if not active then
            if k~="F8" or not w:IsEnableControl() then return end
            lock() active=true
        elseif k=="F4" or k=="ESCAPE" then
            if after then busy,message=launch("home") display() return end
            close() log("CLOSED") return
        elseif k=="UP_ARROW" then focus=(focus+3)%5+1
        elseif k=="DOWN_ARROW" then focus=focus%5+1
        elseif k=="LEFT_ARROW" then adjust(-1)
        elseif k=="RIGHT_ARROW" then adjust(1)
        elseif k=="PAGE_UP" then adjust(-10)
        elseif k=="PAGE_DOWN" then adjust(10)


        elseif k=="F5" then focus=1 adjust(1)
        elseif k=="F8" then for j=2,8 do mode[j]=2 end
        elseif k=="RETURN" and focus==5 then togglePart()
        elseif k=="F6" then
            local roster,round=serialize()
            local ok,why=launch("save",roster,round)
            if ok then close() return end
            message=why or "保存未完成"
        end
        display()
        log("DESK",k,seat,focus,get(seat).id,get(seat).slot,stage,secs,busy)
    end
    if after then lock() active=true end
    display()
    return {input=input,owner=owner,active=function()return active end,
        live=function()return w:IsValid() and item:IsValid() and item:GetParent():IsValid() end,
        status=function(msg) message=msg display() end,
        close=close,remove=function(travel)
            if not travel then unlock() end
            for _,s in ipairs(fields) do s.u:RemoveFromParent() end
            for _,r in ipairs(blocks) do r:RemoveFromParent() end
            item:RemoveFromParent()
        end}
end
