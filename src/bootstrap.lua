local root = [==[@RUNTIME@/]==]
local ok,err=pcall(function() assert(loadfile(root.."main.lua"))(root) end)
if not ok then print("[Local TDM] "..tostring(err).."\n") end
