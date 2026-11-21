-- bench.lua: loaded by MAME through a case's case.lua (tools/bench.py).
-- It installs the case's faults, lets the ROM run, saves the picture, exits.
-- See docs/m1-hello/HELLO_DESIGN.md, section 9.
--
-- Every fault is a read tap returning changed data: writes are never touched,
-- so the picture MAME keeps stays clean and can still be read.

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
