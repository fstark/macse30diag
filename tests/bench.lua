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

-- A tap is kept. One below 0x40000000 is also put back whenever the memory
-- map changes there (the overlay going off, a new RAM size code): a change of
-- the map drops the taps in it (emumem_hedr.ipp:268-282,
-- luaengine_mem.cpp:230-306). The ROM, VIA and video RAM taps are elsewhere.
bench.low_taps = {}

-- Set on the first "rw" change: the overlay went off (macii.cpp:586). Until
-- then the RAM taps pass their data: they would change the reset vectors,
-- read through the overlay at 0 (m68kcpu.cpp:868-871).
bench.overlay_off = false

local function tap(t)
    if t.addrstart < 0x40000000 then
        table.insert(bench.low_taps, t)
    end
    return keep(t)
end

-- Windows, from M6 (docs/m6-passes/PASSES_DESIGN.md, section 9.1): the faults
-- a window's function installs act only while its condition holds. They
-- nest: each change function is wrapped, when it is installed, with every
-- condition open at that time. A change function's data is its last argument.
bench.pass = 0          -- the pass the ROM runs, from its writes to pass_number
local open_windows = {}

local function windowed(f)
    if #open_windows == 0 then
        return f
    end
    local conds = {}
    for i, c in ipairs(open_windows) do
        conds[i] = c
    end
    return function(...)
        for _, c in ipairs(conds) do
            if not c() then
                return (select(select("#", ...), ...))
            end
        end
        return f(...)
    end
end

-- A fault that installs its own taps cannot be put in a window.
local function no_window(name)
    if #open_windows > 0 then
        error(name .. ": not inside in_pass or in_code")
    end
end

local function window(cond, fn)
    table.insert(open_windows, cond)
    fn()
    table.remove(open_windows)
end

-- MAME's CURPC, fetched once and kept: device.state[] builds a new table at
-- each call, and calling it at every access of a tap made the collector crash
-- MAME (2026-11-21).
function bench.curpc()
    if not bench.curpc_entry then
        bench.curpc_entry = keep(manager.machine.devices[":maincpu"].state["CURPC"])
    end
    return bench.curpc_entry
end

-- The faults fn installs act in passes a to b only.
function in_pass(a, b, fn)
    window(function() return bench.pass >= a and bench.pass <= b end, fn)
end

-- The faults fn installs act only while the CPU runs code in [lo, hi): CURPC
-- is the address of the instruction being run (m68kcpu.cpp:2006).
function in_code(lo, hi, fn)
    local pc = bench.curpc()
    window(function()
        local at = pc.value
        return at >= lo and at < hi
    end, fn)
end

-- The video RAM faults share one tap, which applies them in the order called.
-- Each change is function(address, data) -> data.
local vram_changes = nil

local function vram_change(f)
    if not vram_changes then
        vram_changes = {}
        tap(space():install_read_tap(VRAM, VRAM_END, "bench_vram",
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
    table.insert(vram_changes, windowed(f))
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
        tap(space():install_read_tap(base, base + VIA_SIZE - 1, "bench_via" .. v,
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
    table.insert(via_changes[v], windowed(f))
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

-- From M5 (docs/m5-rest/REST_DESIGN.md, section 9): faults on one VIA
-- register only. via_stuck and via_invert hit every register, which would
-- also break the timers and the clock chip.

-- The bits of mask in register reg read 0 (a flag that never comes).
function via_hide(v, reg, mask)
    via_change(v, function(a, b)
        if via_reg(a) == reg then return b & ~mask else return b end
    end)
end

-- One bit of register reg forced to x (a port pin stuck).
function via_force(v, reg, bit, x)
    local m = 1 << bit
    via_change(v, function(a, b)
        if via_reg(a) ~= reg then return b end
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

-- One bit of register reg forced to x on its first n reads only, those the
-- window lets through (M7: an ADB reply held at the start of the test).
function via_force_first(v, reg, bit, x, n)
    local m, left = 1 << bit, n
    via_change(v, function(a, b)
        if via_reg(a) ~= reg or left <= 0 then return b end
        left = left - 1
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

-- A press of the interrupt switch at emulated time t (M7, docs/m7-real/
-- REAL_DESIGN.md 9.3): MAME's SE/30 has no such switch, so the bench takes
-- the level-7 autovector itself. A format-0 frame (SR, PC, vector offset
-- $7C) goes below SP, SR becomes supervisor with mask 7, PC the vector's
-- long (VBR is the image's: crt.S c_entry). The registers' entries are
-- writeable (m68kcpu.cpp:1212-1223, luaengine.cpp:2093-2104).
function press_at(t)
    local fired = false
    keep(emu.add_machine_frame_notifier(function()
        if fired or manager.machine.time:as_double() < t then
            return
        end
        fired = true
        local cpu = manager.machine.devices[":maincpu"]
        local sp = cpu.state["SP"].value
        local sr = cpu.state["SR"].value
        local pc = cpu.state["PC"].value
        local s = space()
        s:write_u16(sp - 8, sr)
        s:write_u32(sp - 6, pc)
        s:write_u16(sp - 2, 0x007C)
        cpu.state["SP"].value = sp - 8
        cpu.state["SR"].value = (sr & ~0xC000) | 0x2700
        cpu.state["PC"].value = s:read_u32(ROM + 0x7C)
    end))
end

-- Register reg reads xor x.
function via_xor(v, reg, x)
    via_change(v, function(a, b)
        if via_reg(a) == reg then return b ~ x else return b end
    end)
end

-- No ADB device at addr: after a Talk to it (the command recorded by a write
-- tap on VIA1's shift register), PB3 reads on in the even state, as the
-- controller shows a timeout (Linux via-macii.c:494-498; the prototype of
-- 2026-11-21).
bench.adb_cmd = 0
function adb_absent(addr)
    no_window("adb_absent")
    local sr = VIA[1] + 10 * 0x200
    tap(space():install_write_tap(sr, sr + 0x1FF, "bench_adb_cmd",
        function(offset, data, mask)
            bench.adb_cmd = lane_byte(data, mask)
        end))
    via_change(1, function(a, b)
        if via_reg(a) == 0 and (bench.adb_cmd >> 4) == addr and ((b >> 4) & 3) == 1 then
            return b & ~0x08
        end
        return b
    end)
end

-- A write of from to register reg becomes a write of to. A tap cannot drop a
-- write, only change it (luaengine_mem.cpp:287-291).
function via_write(v, reg, from, to)
    no_window("via_write")
    local start = VIA[v] + reg * 0x200
    tap(space():install_write_tap(start, start + 0x1FF, "bench_via_w" .. v,
        function(offset, data, mask)
            if lane_byte(data, mask) == from then
                return all_lanes(to) & mask | data & ~mask
            end
        end))
end

-- The SCC and the SCSI chip, from M4 (docs/m4-scc-scsi/SCC_SCSI_DESIGN.md,
-- section 9), at the addresses the ROM uses. Their read faults share one tap
-- per chip, as the VIAs': each change is function(address, byte) -> byte,
-- the byte put back on every lane.
local SCC, SCC_SIZE = 0x50F04000, 0x2000
local SCSI, SCSI_SIZE = 0x50F10000, 0x80
local chip_changes = {}
local chip_reading = false      -- an alias's own reads go past the taps

local function chip_change(name, lo, size, f)
    if not chip_changes[name] then
        local list = {}
        chip_changes[name] = list
        tap(space():install_read_tap(lo, lo + size - 1, "bench_" .. name,
            function(offset, data, mask)
                if chip_reading then
                    return
                end
                local b = lane_byte(data, mask)
                local n = b
                for _, change in ipairs(list) do
                    n = change(offset, mask, n) & 0xFF
                end
                if n ~= b then
                    return all_lanes(n)
                end
            end))
    end
    table.insert(chip_changes[name], windowed(f))
end

-- The byte address a byte access used, from the long and its mask.
local function byte_addr(offset, mask)
    for i = 0, 3 do
        if (mask >> (24 - 8 * i)) & 0xFF ~= 0 then
            return offset + i
        end
    end
    return offset
end

local function guarded_read(addr)
    chip_reading = true
    local x = space():read_u8(addr)
    chip_reading = false
    return x
end

-- SCC: ports at +0 B control, +2 A control, +4 B data, +6 A data.
function scc_stuck(bit, x)
    local m = 1 << bit
    chip_change("scc", SCC, SCC_SIZE, function(a, mask, b)
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

function scc_silent(x)
    chip_change("scc", SCC, SCC_SIZE, function(a, mask, b) return x end)
end

-- One port's reads xor x.
function scc_xor(port, x)
    chip_change("scc", SCC, SCC_SIZE, function(a, mask, b)
        if byte_addr(a, mask) == SCC + port then return b ~ x else return b end
    end)
end

-- A write of from to one port becomes a write of to.
function scc_write(port, from, to)
    no_window("scc_write")
    local addr = SCC + port
    local long = addr & ~3
    local shift = 24 - 8 * (addr & 3)
    tap(space():install_write_tap(long, long + 3, "bench_scc_w" .. port,
        function(offset, data, mask)
            if (mask >> shift) & 0xFF ~= 0 and (data >> shift) & 0xFF == from then
                return (data & ~(0xFF << shift)) | (to << shift)
            end
        end))
end

-- SCSI: register n at + n * 0x10.
local function scsi_reg(a, mask)
    return ((byte_addr(a, mask) - SCSI) >> 4) & 7
end

function scsi_stuck(bit, x)
    local m = 1 << bit
    chip_change("scsi", SCSI, SCSI_SIZE, function(a, mask, b)
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

function scsi_silent(x)
    chip_change("scsi", SCSI, SCSI_SIZE, function(a, mask, b) return x end)
end

-- Register line A<line> with no effect on reads.
function scsi_alias(line)
    local step = 0x10 << line
    chip_change("scsi", SCSI, SCSI_SIZE, function(a, mask, b)
        local addr = byte_addr(a, mask)
        if (addr - SCSI) & step == 0 then
            return b
        end
        return guarded_read(addr - step)
    end)
end

-- One bit of one register forced to x (a bus line: CSD 0, CSBS 4, BSR 5).
function scsi_force(reg, bit, x)
    local m = 1 << bit
    chip_change("scsi", SCSI, SCSI_SIZE, function(a, mask, b)
        if scsi_reg(a, mask) ~= reg then return b end
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

-- Two bus lines shorted: each reads as the OR of both (on the 53C80's
-- registers a line on is 1).
function scsi_short(reg, abit, reg2, bbit)
    chip_change("scsi", SCSI, SCSI_SIZE, function(a, mask, b)
        local r = scsi_reg(a, mask)
        if r ~= reg and r ~= reg2 then return b end
        local other
        if reg == reg2 then
            other = ((b >> abit) | (b >> bbit)) & 1
            if other ~= 0 then return b | (1 << abit) | (1 << bbit) end
            return b
        end
        local mine, theirs, theirreg = abit, bbit, reg2
        if r == reg2 then mine, theirs, theirreg = bbit, abit, reg end
        local v = guarded_read(SCSI + theirreg * 0x10)
        if (v >> theirs) & 1 ~= 0 then return b | (1 << mine) end
        return b
    end)
end

-- The sound chip, from M5 (docs/m5-rest/REST_DESIGN.md, section 9): RAM at
-- +0x000-0x7FF, registers from +0x800, a byte per address (macii.cpp:905).
-- A read tap changes the data only: the chip still sees the read (a read of
-- 0x804 still clears its status).
local ASC = 0x50F14000

function asc_stuck(bit, x)
    local m = 1 << bit
    chip_change("asc", ASC, 0x808, function(a, mask, b)
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

function asc_silent(x)
    chip_change("asc", ASC, 0x808, function(a, mask, b) return x end)
end

-- RAM address line `line` with no effect on reads: a cell with that bit set
-- reads the one without.
function asc_alias(line)
    local bit = 1 << line
    chip_change("asc_ram", ASC, 0x800, function(a, mask, b)
        local addr = byte_addr(a, mask)
        if (addr - ASC) & bit == 0 then return b end
        return guarded_read(addr - bit)
    end)
end

-- The chip plays no sample: its status never shows a FIFO event. (The
-- interrupt still comes in MAME; the test waits on the status first.)
function asc_stopped()
    chip_change("asc_status", ASC + 0x804, 4, function(a, mask, b)
        if byte_addr(a, mask) == ASC + 0x804 then return b & 0xF0 else return b end
    end)
end

-- The SWIM, from M5: register n at + n * 0x200 (macii.cpp:393-412); a read
-- gives the byte on both bytes of the word (macii.cpp:400).
local SWIM, SWIM_SIZE = 0x50F16000, 0x2000

function swim_stuck(bit, x)
    local m = 1 << bit
    chip_change("swim", SWIM, SWIM_SIZE, function(a, mask, b)
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

function swim_silent(x)
    chip_change("swim", SWIM, SWIM_SIZE, function(a, mask, b) return x end)
end

-- Register line `line` (the chip's A0-A3, the CPU's A9-A12) stuck high. In
-- IWM mode every access flips a switch, so a re-read cannot fake it: the taps
-- run a model of the IWM switches (Q6, Q7, mode, enable: swim1.cpp:147-165,
-- 440-458, 583-589, 646-649) for the chip as the fault makes it, and every
-- read returns what that chip would give. Valid in IWM mode with no drive
-- selected, which is all the line checks reach: they stop at the first
-- failure. From the prototype of 2026-11-21 (docs/m5-rest/REST_DESIGN.md,
-- section 9).
function swim_alias(line)
    no_window("swim_alias")
    local bit = 1 << line
    local s = { q6 = false, q7 = false, mode = 0, on = false }
    local function access(n, data)
        if n == 8 then s.on = s.on and (s.mode & 4) == 0
        elseif n == 9 then s.on = true
        elseif n == 0xC then s.q6 = false
        elseif n == 0xD then s.q6 = true
        elseif n == 0xE then s.q7 = false
        elseif n == 0xF then s.q7 = true end
        if s.q6 and s.q7 and (n & 1) == 1 and not s.on then s.mode = data end
    end
    tap(space():install_write_tap(SWIM, SWIM + SWIM_SIZE - 1, "bench_swim_alias_w",
        function(offset, data, mask)
            access(((offset >> 9) & 15) | bit, lane_byte(data, mask))
        end))
    tap(space():install_read_tap(SWIM, SWIM + SWIM_SIZE - 1, "bench_swim_alias_r",
        function(offset, data, mask)
            access(((offset >> 9) & 15) | bit, 0)
            local v
            if not s.q7 and not s.q6 then v = s.on and 0x00 or 0xFF
            elseif not s.q7 and s.q6 then v = 0x80 | (s.mode & 0x1F) | (s.on and 0x20 or 0)
            elseif s.q7 and not s.q6 then v = 0xBF
            else v = 0xFF end
            return all_lanes(v)
        end))
end

-- The video ROM, from M5: 8K at 0xFEFFE000, a byte per address (macii.cpp:916).
local VROM, VROM_SIZE = 0xFEFFE000, 0x2000

function vrom_stuck(bit, x)
    local m = 1 << bit
    chip_change("vrom", VROM, VROM_SIZE, function(a, mask, b)
        if x ~= 0 then return b | m else return b & ~m end
    end)
end

function vrom_silent(x)
    chip_change("vrom", VROM, VROM_SIZE, function(a, mask, b) return x end)
end

-- Address line `line` with no effect: a byte with that bit set reads the one
-- without (a ROM: a re-read has no side effect).
function vrom_alias(line)
    local bit = 1 << line
    chip_change("vrom", VROM, VROM_SIZE, function(a, mask, b)
        local addr = byte_addr(a, mask)
        if (addr - VROM) & bit == 0 then return b end
        return guarded_read(addr - bit)
    end)
end

-- One bit of the byte at off flipped: a bad cell (tools/bench.py applies it
-- to {VCRC_RD}).
function vrom_flip(off, bit)
    chip_change("vrom", VROM, VROM_SIZE, function(a, mask, b)
        if byte_addr(a, mask) == VROM + off then return b ~ (1 << bit) else return b end
    end)
end

-- Main RAM, from M3 (docs/m3-ram/RAM_DESIGN.md, section 9): the faults of
-- one range share a tap, applied in the order called. lo and hi bound the
-- addresses, bits are the CPU's (D0-D31 of the long), a lane is a byte of the
-- long (0: D0-7 ... 3: D24-31), and a lane stands for a SIMM of the bank.
local ram_ranges = {}
local ram_reading = false

local function ram_change(lo, hi, f)
    local key = lo .. ":" .. hi
    local r = ram_ranges[key]
    if not r then
        r = { changes = {} }
        ram_ranges[key] = r
        tap(space():install_read_tap(lo, hi, "bench_ram_" .. key,
            function(offset, data, mask)
                if ram_reading or not bench.overlay_off then
                    return
                end
                local v = data
                for _, change in ipairs(r.changes) do
                    v = change(offset, v) & 0xFFFFFFFF
                end
                if v ~= data then
                    return v
                end
            end))
    end
    table.insert(r.changes, windowed(f))
end

-- A data bit forced to x.
function ram_stuck(lo, hi, bit, x)
    local m = 1 << bit
    ram_change(lo, hi, function(a, d)
        if x ~= 0 then return d | m else return d & ~m end
    end)
end

-- Data bit m reads as data bit n.
function ram_follow(lo, hi, m, n)
    ram_change(lo, hi, function(a, d)
        if (d >> n) & 1 ~= 0 then return d | (1 << m) else return d & ~(1 << m) end
    end)
end

-- The byte of one lane reads x: a missing or dead SIMM.
function ram_dead(lo, hi, lane, x)
    local shift = 8 * lane
    ram_change(lo, hi, function(a, d)
        return (d & ~(0xFF << shift)) | ((x & 0xFF) << shift)
    end)
end

-- Address line `line` with no effect on reads: an address with that bit set
-- reads the long with it clear.
function ram_alias(lo, hi, line)
    local bit = 1 << line
    ram_change(lo, hi, function(a, d)
        if a & bit == 0 then
            return d
        end
        ram_reading = true
        local x = space():read_u32(a & ~bit)
        ram_reading = false
        return x
    end)
end

-- The long at addr reads with the bits of x flipped: a bad cell, from M6.
function ram_cell(addr, x)
    if addr % 4 ~= 0 then
        error("ram_cell: address not a multiple of 4")
    end
    ram_change(addr, addr + 3, function(a, d)
        return d ~ x
    end)
end

-- The long at addr reads x.
function rom_long(addr, x)
    no_window("rom_long")
    if addr % 4 ~= 0 then
        error("rom_long: address not a multiple of 4")
    end
    tap(space():install_read_tap(addr, addr + 3, "bench_rom_long",
        function(offset, data, mask)
            return x
        end))
end

-- One bit of the image flipped on read, at offset off of the ROM.
function rom_flip(off, bit)
    no_window("rom_flip")
    local addr = ROM + (off & ~3)
    local flip = 1 << (8 * (3 - (off & 3)) + bit)
    tap(space():install_read_tap(addr, addr + 3, "bench_rom",
        function(offset, data, mask)
            return data ~ flip
        end))
end

-- Video RAM is an 8-bit port on D24-D31 (UC7, UC6): the 68030 reads a long
-- as four bytes over the same 8 lines, so a line fault shows in every byte of
-- the long. `line` is 0-7, D24 + line. MAME models a 32-bit RAM: these faults
-- put the real board's effect on each of the four bytes.
local function every_byte(m)
    return (m & 0xFF) * 0x01010101
end

-- A video RAM data line forced to v.
function vram_stuck(line, v)
    local b = every_byte(1 << line)
    vram_change(function(a, d)
        if v ~= 0 then return d | b else return d & ~b end
    end)
end

-- A video RAM data line inverted.
function vram_invert(line)
    local b = every_byte(1 << line)
    vram_change(function(a, d) return d ~ b end)
end

-- Video RAM data line m reads as data line n.
function vram_follow(m, n)
    local bm, shift = every_byte(1 << m), m - n
    vram_change(function(a, d)
        local follow = d & every_byte(1 << n)
        if shift >= 0 then follow = follow << shift else follow = follow >> -shift end
        return (d & ~bm) | follow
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

-- args: out (absolute path of the PNG), seconds (emulated: the picture when
-- the last pass never ends), passes (the picture at the end of that pass),
-- pass_addr and limit_addr (pass_number and pass_limit in the image), main_lo
-- and main_hi (c_main's code), faults (function). The ROM reads pass_limit
-- after each summary and stops when it equals its pass (docs/m6-passes/
-- PASSES_DESIGN.md, section 5.6). Both taps act only on c_main's accesses:
-- the video RAM test of step 3 writes and reads those addresses too.
function bench.start(args)
    -- The thread running this script is kept: MAME's change notifier calls
    -- its function through the thread it was made in (luaengine_mem.cpp's
    -- add_change_notifier), and once the collector freed that thread, the
    -- next map change crashed MAME. Before M6 the map changed in the first
    -- pass only, before any collection (2026-11-21, M6 phase 2).
    bench.thread = keep(coroutine.running())
    local pc = bench.curpc()
    local function in_main()
        local at = pc.value
        return at >= args.main_lo and at < args.main_hi
    end
    keep(space():install_write_tap(args.pass_addr, args.pass_addr + 3, "bench_pass",
        function(offset, data, mask)
            if in_main() then
                bench.pass = data
            end
        end))
    keep(space():install_read_tap(args.limit_addr, args.limit_addr + 3, "bench_limit",
        function(offset, data, mask)
            if not in_main() then
                return
            end
            if bench.pass == args.passes and not bench.stop_at then
                bench.stop_at = manager.machine.time:as_double()
            end
            return args.passes
        end))
    if args.faults then
        args.faults()
    end
    bench.remap = keep(space():add_change_notifier(function(what)
        if what == "rw" then
            bench.overlay_off = true
        end
        for _, t in ipairs(bench.low_taps) do
            t:reinstall()
        end
    end))
    local done = false
    bench.frames = keep(emu.add_machine_frame_notifier(function()
        local now = manager.machine.time:as_double()
        if done then
            return
        end
        if not (bench.stop_at and now >= bench.stop_at + 0.05) and now < args.seconds then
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
