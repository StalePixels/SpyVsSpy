-- The harness's probe of turns.py. It sets the menu, presses the keys of both players at
-- random, and writes the whole state of the rules at the start of each turn. It also
-- measures how long the program works for each picture.
--   SPY_MAP the link map   SPY_OUT the file to write   SPY_SETUP players level IQ hide seed
--   SPY_POKES "turn name offset value" with a semicolon between two of them
local m = manager.machine
local mem = m.devices[":maincpu"].spaces["program"]
local at = {}
for l in io.lines(os.getenv("SPY_MAP")) do
    local n, a = l:match("^_([%w_]+)%s+= %$(%x+) ;")
    if n then at[n] = tonumber(a, 16) end
end
local set = {}
for v in os.getenv("SPY_SETUP"):gmatch("%d+") do set[#set + 1] = tonumber(v) end
local pokes = {}
for t, n, o, v in (os.getenv("SPY_POKES") or ""):gmatch("(%d+) (%a+) (%d+) (%d+)") do
    pokes[tonumber(t)] = pokes[tonumber(t)] or {}
    table.insert(pokes[tonumber(t)], { n, tonumber(o), tonumber(v) })
end
local SPY, ROOMS, CELLS, G = 118, 36 * 41, 512, tonumber(os.getenv("SPY_G"))
local out = assert(io.open(os.getenv("SPY_OUT"), "wb"))
local times = assert(io.open(os.getenv("SPY_OUT") .. ".times", "w"))
local turn, seed, hold, keys = 0, set[5], { 0, 0 }, { 0xFF, 0xFF }
local WAYS = { 0xFE, 0xFD, 0xFB, 0xF7, 0xFB, 0xF7, 0xFA, 0xF6, 0xF9, 0xF5, 0xFF }
local function rnd(n)
    seed = (seed * 1103515245 + 12345) & 0x7FFFFFFF
    return (seed >> 12) % n
end
local function bytes(a, n) return mem:read_range(a, a + n - 1, 8) end

local function on_turn()
    turn = turn + 1
    for n = 1, 2 do
        hold[n] = hold[n] - 1
        if hold[n] < 0 then
            hold[n] = ({ 1, 2, 3, 5, 8, 15, 25 })[rnd(7) + 1]
            keys[n] = WAYS[rnd(#WAYS) + 1] & (rnd(10) < 4 and 0xEF or 0xFF)
        end
        mem:write_u8(at.spies + SPY * (n - 1) + 60, keys[n])
    end
    for _, p in ipairs(pokes[turn] or {}) do mem:write_u8(at[p[1]] + p[2], p[3]) end
    out:write(bytes(at.spies, 2 * SPY), bytes(at.rooms, ROOMS), bytes(at.cells, CELLS), bytes(at.g, G), bytes(at.flips, 66))
end

PROBE = {}
PROBE.frame = emu.add_machine_frame_notifier(function()
    if PROBE.on or m.time:as_double() < 11 or mem:read_u8(at.keymap) == 0 then return end
    PROBE.on = true
    for i, v in ipairs({ 0x2E, 0x5A, 0xC9 }) do mem:write_u8(at.entropy + i - 1, v) end     -- entropy: ld l,0x5A; ret
    for i = 1, 4 do mem:write_u8(at.setup + i - 1, set[i]) end
    mem:write_u8(at.g + tonumber(os.getenv("SPY_SEED_AT")), set[5] & 255)
    PROBE.turn = mem:install_write_tap(at.g + tonumber(os.getenv("SPY_OTHER_AT")), at.g + tonumber(os.getenv("SPY_OTHER_AT")), "turn", function()
        if mem:read_u8(at.playing) == 1 then on_turn() end
    end)
    -- the work for a picture: from the end of the wait to the next wait
    PROBE.wake = mem:install_write_tap(at.working, at.working, "working", function(_, v)
        local now = m.time:as_double()
        if v == 1 then PROBE.t = now
        elseif PROBE.t then times:write(string.format("%d %.3f\n", turn, (now - PROBE.t) * 1000)) end
    end)
end)
emu.add_machine_stop_notifier(function() out:close() times:close() end)
