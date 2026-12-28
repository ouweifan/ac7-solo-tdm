-- Only a shortcut on the native canvas. Never take focus from the room.
return function(c,w,launch,after)
    local tree=w.WidgetTree
    local root=tree.RootWidget
    local owner=w:GetAddress()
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
    local item=text(228,after and 925 or 550,1300,21)
    local function live() return w:IsValid() and item:IsValid() and item:GetParent():IsValid() end
    local function status(msg) if live() then set(item,msg,cyan) end end
    status(after and "F6   下一局（Steam 重新打开本地房间）         F4   主菜单" or "F6    本地团队殊死战    LOCAL TDM")
    return {owner=owner,active=function() return false end,live=live,status=status,
        input=function() end,remove=function() if live() then item:RemoveFromParent() end end}
end
