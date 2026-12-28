-- Runs the original in MAME's 48K Spectrum, from the bytes of the tape, and logs its
-- memory after each turn. test/rules/rules.py starts it. The original's interrupt is off,
-- and a stub at the head of the main loop calls it a fixed number of times instead, so that
-- both programs count the same. The refresh register reads as a fixed number.
--   key TURN ROW MASK    the row of the keyboard (0xFE and so on) reads MASK from then on
--   poke TURN ADDRESS VALUE
--   open TURN            every door is open
--   snap TURN NAME
local m = manager.machine
local cpu = m.devices[":maincpu"]
local mem = cpu.spaces["program"]
local env = os.getenv
local out = assert(io.open(env("SPY_LOG"), "wb"))
local TURNS = tonumber(env("SPY_TURNS"))
local todo = {}
for l in io.lines(env("SPY_LIST")) do
    local w = {}
    for x in l:gmatch("%S+") do w[#w + 1] = x end
    if tonumber(w[2] or "") then
        local t = tonumber(w[2])
        todo[t] = todo[t] or {}
        table.insert(todo[t], w)
    end
end
local STUB, SIGNAL = 0xD44E, 0xD4F0
local rows, turn, done, began = {}, 0, false, 0

local function dump(a, n)
    out:write(mem:read_range(a, a + n - 1, 8))
end
local function finish()
    if not done then done = true out:close() m:exit() end
end
local function events()
    for _, w in ipairs(todo[turn] or {}) do
        if w[1] == "key" then rows[tonumber(w[3])] = tonumber(w[4])
        elseif w[1] == "poke" then mem:write_u8(tonumber(w[3]), tonumber(w[4]))
        elseif w[1] == "open" then
            for i = 0, 36 * 41 - 1 do
                local v = mem:read_u8(0xE200 + i)
                if i % 41 < 24 and i % 41 % 4 == 0 and v < 36 then mem:write_u8(0xE200 + i, v + 128) end
            end
        elseif w[1] == "snap" then m.screens[":screen"]:snapshot(w[3] .. ".png") end
    end
end
local function on_turn()
    if done then return end
    -- the state after the last turn, then what changes before this one
    -- the time of the turn, in T-states, without the interrupts
    out:write(string.pack("<I4", math.floor((m.time:as_double() - began) * 3500000 + .5)))
    dump(0x86E3, 0x1200)
    dump(0xE200, 36 * 41) dump(0xF5D8, 512)
    turn = turn + 1
    if turn > TURNS then finish() return end
    events()
end

local function start()
    local f = assert(io.open(env("SPY_TAP"), "rb"))
    f:seek("set", 221)
    local a = f:read(7168)
    f:seek("set", 7414)
    local b = f:read(41535)
    f:close()
    for i = 1, #a do mem:write_u8(0x3FFF + i, a:byte(i)) end
    for i = 1, #b do mem:write_u8(0x5DBF + i, b:byte(i)) end
    local function put(at, ...) for i, v in ipairs({ ... }) do mem:write_u8(at + i - 1, v) end end
    put(0xC7BD, 0)                          -- the interrupt leaves interrupts off
    put(0xAC90, 0)
    put(0xA51E, 0)
    put(0x95DE, 0x3E, 0x5A)                 -- ld a,r is ld a,0x5A
    put(0xCA10, 0xC9)                       -- no sound: it only takes time
    put(0xC7B1, 0, 0)
    local n = tonumber(env("SPY_FRAMES") or "3")
    -- signal; call the interrupt n times; ld a,(8803); jp a603
    put(STUB, 0x32, SIGNAL & 255, SIGNAL >> 8)
    local p = STUB + 3
    for _ = 1, n do put(p, 0xCD, 0xBB, 0xC6) p = p + 3 end
    put(p, 0x32, SIGNAL + 1 & 255, SIGNAL >> 8) p = p + 3
    put(p, 0x3A, 0x03, 0x88, 0xC3, 0x03, 0xA6)
    put(0xA600, 0xC3, STUB & 255, STUB >> 8)
    -- the same for each step at the airport
    p = p + 6
    put(0xD319, 0xCD, p & 255, p >> 8)
    put(p, 0x32, SIGNAL & 255, SIGNAL >> 8) p = p + 3
    for _ = 1, n do put(p, 0xCD, 0xBB, 0xC6) p = p + 3 end
    put(p, 0x32, SIGNAL + 1 & 255, SIGNAL >> 8, 0xC3, 0x24, 0xA6)
    -- no menu: its settings, then the building of the level
    put(0x9CE5, 0xD9, 0x01, 0, 0, 0xD9, 0xC3, 0xEB, 0x9E)   -- the count of the wait is 0
    local set = { tonumber(env("SPY_PLAYERS")), tonumber(env("SPY_LEVEL")), tonumber(env("SPY_IQ")), tonumber(env("SPY_HIDE")) }
    mem:write_u8(0x8F09, tonumber(env("SPY_SEED")) & 255)
    mem:write_u8(0x8F0A, tonumber(env("SPY_SEED")) >> 8)
    taps = {
        mem:install_write_tap(SIGNAL, SIGNAL, "turn", on_turn),
        mem:install_write_tap(SIGNAL + 1, SIGNAL + 1, "begin", function() began = m.time:as_double() end),
        m.devices[":maincpu"].spaces["io"]:install_read_tap(0x00FE, 0xFFFE, "keys", function(a, v)
            if a & 1 == 0 then return rows[a >> 8] or 0xFF end
        end),
    }
    -- the start of the program writes 1 to the settings: these come after it
    local wrote = 0
    taps[#taps + 1] = mem:install_write_tap(0x89F7, 0x89F7, "iq", function(_, v)
        wrote = wrote + 1
        if wrote == 1 then
            mem:write_u8(0x89F9, set[1])
            mem:write_u8(0x89F5, set[2])
            mem:write_u8(0x89FB, set[4])
            return set[3]
        end
    end)
    cpu.state["IFF1"].value = 0
    cpu.state["SP"].value = 0x5DBF
    cpu.state["PC"].value = 0xA500
end

local frames = 0
sub = emu.add_machine_frame_notifier(function()
    frames = frames + 1
    if frames == 100 then
        local ok, e = pcall(start)
        if not ok then print("ERROR " .. tostring(e)) finish() end
    end
end)
