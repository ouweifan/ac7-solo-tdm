-- Only schedule the local display. Never call the multiplayer result or reward path.
return function()
    local function ms(value,lo,hi,fallback)
        if type(value)=="number" and value>=lo and value<=hi then return math.ceil(value*2)*500 end
        return fallback
    end
    return function(zero,finished,notice,ending,win,detail)
        -- A late missile or a respawn can delay EndMatch beyond the normal time-up notice.
        -- Keep the existing local actor and HUD deadlines even with invalid properties.
        local banner=math.min(zero+18000,math.max(finished+1500,notice+ms(ending,0.5,15,1500)))
        -- Reserve 5 s for the departing team, then 6 s for the original shot.

        local board=math.min(zero+29500,banner+5000+math.max(6000,ms(win,1,12,1500)))
        local duration=math.min(zero+35500-board,ms(detail,4,30,15000))
        return banner,board,duration
    end
end
