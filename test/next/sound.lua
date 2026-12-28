-- Logs the sound of each frame, on the Next and in the original. sound.py starts it.
--   SPY_OUT the file to write   SPY_MAP the link map: only for the Next
-- On the Next a line has the levels for the lines of the screen. In the original it has the
-- T-states of the frame at which the speaker changes. Sound n is asked for in second n.
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local out = assert(io.open(os.getenv("SPY_OUT"), "w"))
local map = os.getenv("SPY_MAP")
local first, frames = map and 900 or 700, 0
local ask, made, start
if map then
    for l in io.lines(map) do
        local n, a = l:match("^_?([%w_]+)%s+= %$(%x+) ;")
        if n == "spies" then ask = tonumber(a, 16) + 66 elseif n == "setup" then players = tonumber(a, 16) elseif n == "sound_c__made" then made = tonumber(a, 16) end
    end
else
    ask, players = 0x8730, 0x89F9
    local cpu = m.devices[":maincpu"]
    local last, list = 0, {}
    TAP = cpu.spaces["io"]:install_write_tap(0, 0xFFFF, "speaker", function(a, v)
        if a & 1 == 0 and v & 16 ~= last then
            last = v & 16
            if start then list[#list + 1] = math.floor((m.time:as_double() - start) * 3500000) end
        end
    end)
    LINE = function() local s = table.concat(list, " ") list = {} return s end
    local load = emu.add_machine_frame_notifier(function()
        if frames ~= 100 then return end
        local f = io.open(os.getenv("SPY_TAP"), "rb")
        f:seek("set", 221) local a = f:read(7168)
        f:seek("set", 7414) local b = f:read(41535)
        f:close()
        for i = 1, #a do mem:write_u8(0x3FFF + i, a:byte(i)) end
        for i = 1, #b do mem:write_u8(0x5DBF + i, b:byte(i)) end
        cpu.state["SP"].value = 0x5DBF cpu.state["PC"].value = 0xA500
    end)
    LOAD = load
end
local y
for n, f in pairs(m.ioport.ports) do for k, v in pairs(f.fields) do if k == "y" or k:match("^y%s") or k:match("^Y") then y = v end end end
SUB = emu.add_machine_frame_notifier(function()
    frames = frames + 1
    if frames == first - 210 then mem:write_u8(players, 2) end     -- nobody plays
    if frames == first - 200 then y:set_value(1) elseif frames == first - 190 then y:set_value(0) end
    local t = frames - first
    if t < 0 or t >= 500 then return end
    -- both spies do nothing else that makes a sound
    if t % 50 == 0 and t > 0 then mem:write_u8(ask, t // 50) end
    if made then out:write(t, " ", (mem:read_range(made, made + 311, 8):gsub(".", function(c) return string.format("%02x", c:byte()) end)), "\n")
    else out:write(t, " ", LINE(), "\n") start = m.time:as_double() end
    if t == 499 then out:close() m:exit() end
end)
