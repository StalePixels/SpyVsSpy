-- turns.lua, and where the CPU is in pictures that take more than 20 ms: SPY_OUT.prof, functions by
-- their time in ms for such a picture. Give its path in SPY_PROBE to turns.py.
local here = debug.getinfo(1, "S").source:match("@(.*)/") or os.getenv("SPY_HERE")
assert(loadfile(here .. "/turns.lua"))(...)
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem = cpu.spaces["program"]
local names, working = {}, nil
for l in io.lines(os.getenv("SPY_MAP")) do
    local n, a, rest = l:match("^([%w_]+)%s+= %$(%x+) ;(.*)")
    if n == "_working" then working = tonumber(a, 16) end
    if n and rest:match("addr") and not n:match("_%d%d%d%d%d$") and not n:match("^__") then
        a = tonumber(a, 16)
        local bank = rest:match("BANK_(%d+)")
        local at = a & 0xFFFF
        if bank or (at >= 0x8000 and at < 0xC000) then
            local w = tonumber(bank or -1)
            names[w] = names[w] or {}
            table.insert(names[w], { at, n })
        end
    end
end
for _, t in pairs(names) do table.sort(t, function(x, y) return x[1] < y[1] end) end
local total, now, slow = {}, {}, 0
local since
PROFILE_TAP = nil
local co = coroutine.create(function()
    while m.time:as_double() < 15 do emu.wait(0.05) end
    PROFILE_TAP = mem:install_write_tap(working, working, "prof", function(_, v)
        local t = m.time:as_double()
        if v == 1 then now, since = {}, t
        elseif since and t - since > .02 then
            for k, c in pairs(now) do total[k] = (total[k] or 0) + c end
            slow = slow + 1
        end
    end)
    local io_space = cpu.spaces["io"]
    while true do
        emu.wait(0.0002)
        local pc = cpu.state["PC"].value
        local w = -1
        if pc >= 0xC000 then w = -2 end
        local best = "?"
        if w == -2 then
            -- the bank that is there: NextReg 0x56
            local sel = io_space:read_u8(0x243B)
            io_space:write_u8(0x243B, 0x56)
            w = io_space:read_u8(0x253B) // 2
            io_space:write_u8(0x243B, sel)
        end
        for _, e in ipairs(names[w] or {}) do if e[1] > pc then break end best = e[2] end
        if pc < 0x8000 then best = string.format("%04x", pc) end
        now[w .. " " .. best] = (now[w .. " " .. best] or 0) + .2
    end
end)
coroutine.resume(co)
PROFILE = co
STOP = emu.add_machine_stop_notifier(function()
    local t = {}
    for n, c in pairs(total) do t[#t + 1] = { c / slow, n } end
    table.sort(t, function(a, b) return a[1] > b[1] end)
    local f = assert(io.open(os.getenv("SPY_OUT") .. ".prof", "w"))
    f:write(slow, " slow pictures\n")
    for i = 1, math.min(40, #t) do f:write(string.format("%.2f %s\n", t[i][1], t[i][2])) end
    f:close()
end)
