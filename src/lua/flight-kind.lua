-- Player special projectiles verified from local AC7 flight samples.
return function(plane,i,j,kind,damage,life)
    if type(i)~="number" or type(j)~="number" or i%2==j%2 or i<0 or j<0 or i>7 or j>7 then return end
    if i==0 and plane.id==140 and plane.slot==0 and kind=="plwp_admm_x0_C" and damage==80 and life==11 then return 80 end
    -- Installed parts can independently change standard missile damage and lifetime.
    if kind==plane.missile and (life==9 or life==10.5) and (damage==40 or damage==60) then
        return damage
    end
    if life~=9 then return end
    if i~=0 then return end
    if plane.weapon=="qaam" and kind:match("^plwp_qaam_%w+_C$") and damage==80 then return 80 end
    if plane.weapon=="sasm" and kind:match("^plwp_sasm_%w+_C$") and damage==50 then return 50 end
    if plane.weapon=="4aam" and kind:match("^plwp_4aam_%w+_C$") and damage==80 then return 80 end
end
