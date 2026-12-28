return function(dir,key)
    assert(key:match("^[a-z]+$"))
    local function log(...)
        local f=assert(io.open(dir..key.."-menu.tsv","a"))
        local fields={...}
        for i,v in ipairs(fields) do fields[i]=tostring(v) end
        f:write(os.time(),"\t",table.concat(fields,"\t"),"\n")
        f:close()
    end
    return log
end
