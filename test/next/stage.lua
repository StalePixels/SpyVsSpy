-- A probe that sets up a scene. SPY_STAGE has steps, with semicolons between them. T is in seconds:
--   T poke NAME OFFSET VALUE     a byte of a variable, by its name in the link map
--   T airport SPY                a spy stands before the open door of the airport with all he needs
--   T ladder SPY WAY             a spy stands at a ladder (4 up, 5 down) of some room, and it is open.
--   T lay SPY                    as if he looked at the map: when fire is pressed, his room is laid out again.
--                                It is needed after a change of room
--   T sixty                      60 Hz from now on. The game looks once, at its start: 7 is a good T
--   T print NAME COUNT           some bytes of a variable, to the log
--   T down KEY    T up KEY       a key of the keyboard
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local at, keys, steps = {}, {}, {}
for l in io.lines(os.getenv("SPY_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if not n then n, a = l:match("^main_c__([%w_]+)%s+= %$(%x+) ;") end
    if n then at[n] = tonumber(a, 16) end
end
for _, p in pairs(m.ioport.ports) do for n, f in pairs(p.fields) do keys[n] = f end end
local function key(k, v)
    for n, f in pairs(keys) do
        if n:lower() == k:lower() or n:lower():match("^" .. k:lower() .. "%s") then f:set_value(v) end
    end
end
for s in os.getenv("SPY_STAGE"):gmatch("[^;]+") do
    local w = {}
    for x in s:gmatch("%S+") do w[#w + 1] = x end
    if w[1] then steps[#steps + 1] = w end
end
table.sort(steps, function(a, b) return tonumber(a[1]) < tonumber(b[1]) end)
STAGE = emu.add_machine_frame_notifier(function()
    while steps[1] and m.time:as_double() >= tonumber(steps[1][1]) do
        local w = table.remove(steps, 1)
        local s = at.spies + 118 * (tonumber(w[3]) or 0)
        local function go(room, x, y)
            mem:write_u8(s + 41, room) mem:write_u8(s + 28, x) mem:write_u8(s + 29, y) mem:write_u8(s + 13, 0)
        end
        if w[2] == "sixty" then
            local io_space = m.devices[":maincpu"].spaces["io"]
            io_space:write_u8(0x243B, 5)
            io_space:write_u8(0x253B, io_space:read_u8(0x253B) | 4)
        elseif w[2] == "print" then
            local t = {}
            for i = 0, tonumber(w[4]) - 1 do t[#t + 1] = string.format("%02x", mem:read_u8(at[w[3]] + i)) end
            print("harness: stage " .. w[1] .. " " .. w[3] .. " " .. table.concat(t, " "))
        elseif w[2] == "lay" then mem:write_u8(s + 9, 1)
        elseif w[2] == "airport" then
            local r = mem:read_u8(at.g + 1)
            local room = at.rooms + 41 * r
            mem:write_u8(room + 8, r + 128)
            go(r, mem:read_u8(room + 9), 3)
            mem:write_u8(s + 61, 10)
            for i = 7, 10 do mem:write_u8(at.g + i, 1) end
        elseif w[2] == "ladder" then
            local k = tonumber(w[4])
            for r = 1, 35 do
                local d = at.rooms + 41 * r + 4 * k
                local to = mem:read_u8(d)
                if to ~= 255 and mem:read_u8(d + 1) ~= 0 then
                    mem:write_u8(d, to | 128)
                    mem:write_u8(at.rooms + 41 * (to & 127) + 4 * (k ~ 1), r + 128)
                    go(r, mem:read_u8(d + 1), k == 4 and 5 or 20)
                    break
                end
            end
        elseif w[2] == "poke" then mem:write_u8(at[w[3]] + tonumber(w[4]), tonumber(w[5]))
        else key(w[3], w[2] == "down" and 1 or 0) end
    end
end)
