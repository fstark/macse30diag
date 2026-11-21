-- bench.lua: loaded by MAME through a case's case.lua (tools/bench.py).
-- It installs the case's faults, lets the ROM run, saves the picture, exits.
-- See docs/m1-hello/HELLO_DESIGN.md, section 9.
--
-- Every fault is a read tap returning changed data, except via_write, a write
-- tap on one VIA register. Video RAM writes are never touched, so the picture
-- MAME keeps stays clean and can still be read.

bench = {}

-- Lua's collector stops a tap or a subscription it removes: keep them all.
bench.keep = {}

local VRAM, VRAM_END = 0xFE000000, 0xFE00FFFF
local ROM = 0x40000000

local function space()
    return manager.machine.devices[":maincpu"].spaces["program"]
end

local function keep(x)
    table.insert(bench.keep, x)
    return x
end

-- The video RAM faults share one tap, which applies them in the order called.
-- Each change is function(address, data) -> data.
local vram_changes = nil

local function vram_change(f)
    if not vram_changes then
        vram_changes = {}
        keep(space():install_read_tap(VRAM, VRAM_END, "bench_vram",
            function(offset, data, mask)
                local v = data
                for _, change in ipairs(vram_changes) do
                    v = change(offset, v) & 0xFFFFFFFF
                end
                if v ~= data then
                    return v
                end
            end))
    end
    table.insert(vram_changes, f)
end

-- The VIAs, from M2 (docs/m2-vias/VIAS_DESIGN.md, section 9): 8K each, at the
-- addresses the ROM uses; register n at + n * 0x200 (macii.cpp:504-505).
local VIA = { 0x50F00000, 0x50F02000 }
local VIA_SIZE = 0x2000

local function via_reg(a)
    return (a >> 9) & 15
end

-- The byte of the lane a byte access uses, and a byte on every lane.
local function lane_byte(data, mask)
    for shift = 24, 0, -8 do
        if (mask >> shift) & 0xFF ~= 0 then
            return (data >> shift) & 0xFF
        end
    end
    return data & 0xFF
end

local function all_lanes(b)
    return (b & 0xFF) * 0x01010101
end

-- The read faults of a VIA share one tap, which applies them in the order
-- called. Each change is function(address, byte) -> byte.
local via_changes = {}
local via_reading = false       -- via_alias's own reads go past the taps

local function via_change(v, f)
    if not via_changes[v] then
        via_changes[v] = {}
        local base = VIA[v]
        keep(space():install_read_tap(base, base + VIA_SIZE - 1, "bench_via" .. v,
            function(offset, data, mask)
                if via_reading then
                    return
                end
                local b = lane_byte(data, mask)
                local n = b
                for _, change in ipairs(via_changes[v]) do
                    n = change(offset, n) & 0xFF
                end
                if n ~= b then
                    return all_lanes(n)
                end
            end))
    end
    table.insert(via_changes[v], f)
end

-- A VIA data bit forced to x.
function via_stuck(v, bit, x)
    local m = 1 << bit
    via_change(v, function(a, b)
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

-- A VIA data bit inverted.
function via_invert(v, bit)
    local m = 1 << bit
    via_change(v, function(a, b) return b ~ m end)
end

-- VIA data bit m reads as data bit n.
function via_follow(v, m, n)
    via_change(v, function(a, b)
        if (b >> n) & 1 ~= 0 then return b | (1 << m) else return b & ~(1 << m) end
    end)
end

-- Register line RS<line> with no effect on reads: a register with that line
-- set reads as the one with it clear.
function via_alias(v, line)
    local bit = 1 << (9 + line)
    via_change(v, function(a, b)
        if a & bit == 0 then
            return b
        end
        via_reading = true
        local x = space():read_u8(a & ~bit)
        via_reading = false
        return x
    end)
end

-- Every byte of a VIA reads x.
function via_silent(v, x)
    via_change(v, function(a, b) return x end)
end

-- The registers listed read x.
function via_silent_regs(v, regs, x)
    local set = {}
    for _, r in ipairs(regs) do
        set[r] = true
    end
    via_change(v, function(a, b)
        if set[via_reg(a)] then return x else return b end
    end)
end

-- Register reg (a timer's high byte) reads d more, modulo 256.
function via_high_add(v, reg, d)
    via_change(v, function(a, b)
        if via_reg(a) == reg then return (b + d) & 0xFF else return b end
    end)
end

-- A write of from to register reg becomes a write of to. A tap cannot drop a
-- write, only change it (luaengine_mem.cpp:287-291).
function via_write(v, reg, from, to)
    local start = VIA[v] + reg * 0x200
    keep(space():install_write_tap(start, start + 0x1FF, "bench_via_w" .. v,
        function(offset, data, mask)
            if lane_byte(data, mask) == from then
                return all_lanes(to) & mask | data & ~mask
            end
        end))
end

-- The long at addr reads x.
function rom_long(addr, x)
    if addr % 4 ~= 0 then
        error("rom_long: address not a multiple of 4")
    end
    keep(space():install_read_tap(addr, addr + 3, "bench_rom_long",
        function(offset, data, mask)
            return x
        end))
end

-- One bit of the image flipped on read, at offset off of the ROM.
function rom_flip(off, bit)
    local addr = ROM + (off & ~3)
    local flip = 1 << (8 * (3 - (off & 3)) + bit)
    keep(space():install_read_tap(addr, addr + 3, "bench_rom",
        function(offset, data, mask)
            return data ~ flip
        end))
end

-- A video RAM data bit forced to v.
function vram_stuck(bit, v)
    local b = 1 << bit
    vram_change(function(a, d)
        if v ~= 0 then return d | b else return d & ~b end
    end)
end

-- A video RAM data bit inverted.
function vram_invert(bit)
    local b = 1 << bit
    vram_change(function(a, d) return d ~ b end)
end

-- Video RAM data bit m reads as data bit n.
function vram_follow(m, n)
    vram_change(function(a, d)
        if (d >> n) & 1 ~= 0 then
            return d | (1 << m)
        else
            return d & ~(1 << m)
        end
    end)
end

-- Video RAM address lines with no effect: the listed address bits cleared,
-- and the long read from that address instead.
function vram_alias(lines)
    local clear = 0
    for _, n in ipairs(lines) do
        clear = clear | (1 << n)
    end
    local share = manager.machine.memory.shares[":vram"]
    vram_change(function(a, d)
        local b = a & ~clear
        if b == a then
            return d
        end
        return share:read_u32(b - VRAM)
    end)
end

-- One video RAM long that reads with some bits flipped.
function vram_cell(addr, x)
    vram_change(function(a, d)
        if a == addr then return d ~ x else return d end
    end)
end

-- args: out (absolute path of the PNG), seconds (emulated), faults (function).
function bench.start(args)
    if args.faults then
        args.faults()
    end
    local done = false
    bench.frames = keep(emu.add_machine_frame_notifier(function()
        if done or manager.machine.time:as_double() < args.seconds then
            return
        end
        done = true
        local err = manager.machine.screens[":screen"]:snapshot(args.out)
        if err then
            print("bench: snapshot failed: " .. tostring(err))
        end
        manager.machine:exit()
    end))
end
