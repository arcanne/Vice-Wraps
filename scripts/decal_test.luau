-- Vice Wraps, the Decals menu, for GTA VI 1.0.2.1 (VISE, offline story mode). Wraps: which one your car wears. Decals: what is
-- on that wrap, moved right on the car. scripts/car_wraps.luau and plugins/vice-wraps.asi do the painting.
-- The stick-on decals from before 0.21 are retired: their code is still here for their numbers and shapes, but nothing puts
-- them on a car anymore, and what was saved of them stays in storage.
-- Needs the Window Tints 2.5 (or newer) plugin for the mouse, typing and reading the plate.
--
--   HOME opens and closes the menu (its Settings page can change the key). Everything in it is done with the mouse.

local OPEN_KEY = "HOME" -- these two are only how the menu starts: its Settings page changes them
local INCHES = true
local GAP = 0.004 -- meters between the paint and a sticker
local MOST = 12 -- stickers on one car
local MOST_CARS = 40 -- cars remembered
local NEAR, FAR = 60, 150 -- meters: a remembered car gets its stickers when it is near, and loses the props when far

local Vehicle = require("vehicle_helpers")
local UI: any = require("vice_ui")

type V3 = { number }
-- Your own stickers come from scripts/lib/car_sticker_list.luau, written by Vice Wraps.exe. A size has a width in
-- inches (w), columns and rows of tiles (c, r) and the tiles that aren't empty (t): models <model>_<w>_<tile>.
type Size = { w: number, c: number, r: number, t: { number }, f: boolean?, k: number?, e: { number }?, has: { [number]: boolean }? }
-- f: there is a flat set of tiles too. k: each tile also comes cut into this many short pieces, for the edge of the
-- bodywork; e: the ones that aren't empty: models <model>_<w>_<tile * k + piece>s
type Kind = { model: string, name: string, aspect: number?, sizes: { Size }? }
local STICKERS: { Kind } = {}
local own_ok, own: any = true, {} -- not since 0.21
for _, k in ipairs(if own_ok and type(own) == "table" then own else {}) do
    if type(k) == "table" and type(k.model) == "string" and type(k.sizes) == "table" and #k.sizes > 0 then
        table.insert(STICKERS, k)
    end
end
local OWN = #STICKERS
-- The real bodywork of the cars it is known for, from scripts/lib/car_shapes.luau. The shape the game itself gives
-- for a car is a rough one that skips over folds, up to 2 cm off the paint.
type Shape = { base: number, step: number?, u: number, du: number, v: number, dv: number, rows: { string }, doors: any }
local shapes_ok, SHAPES: any = true, {}
SHAPES = if shapes_ok and type(SHAPES) == "table" then SHAPES else {}
-- Each letter is a digit. Other cars have a file each, made by Vice Wraps.exe: scripts/lib/car_shape_<model>.luau
local LETTERS_90 = "#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[]^_`abcdefghijklmnopqrstuvwxyz{|}"
local DIGIT: { [number]: number } = {}
for i = 1, #LETTERS_90 do
    DIGIT[string.byte(LETTERS_90, i)] = i - 1
end
local EXACT = vise.storage.get("rough_shape") ~= true -- the menu can turn it off
-- Far away the game keeps only the smallest version of a sticker's picture and shows it blank. So stickers are hidden
-- a little before that, which also saves drawing them. In meters from the camera; the menu can change it.
local FAR_STEPS = { 15, 20, 25, 30, 40, 60, 100 }
local shown_to: number = tonumber(vise.storage.get("shown_to")) or 20
local unseen: { [any]: boolean } = {} -- stickers that are hidden now, by their list of props
-- Names stickers were saved under before that.
local OLD_NAMES: { [string]: string } = {}
for _, g in ipairs({
    { "mint_decal_police_emblem_02a", "Police emblem" }, { "mint_decal_coastguard_emblem_01a", "Coast guard emblem" },
    { "prop_am_ld_wb_decal_wanted", "Wanted" }, { "prop_am_ld_wb_decal_bravadobanshee", "Banshee sign" },
    { "mint_decal_graffiti_01a", "Graffiti 1" }, { "mint_decal_graffiti_02a", "Graffiti 2" }, { "mint_decal_artisan_02a", "Artisan" },
    { "mint_decal_ccard_01a", "Credit cards" }, { "prop_am_liquor_sticker_01a", "Liquor decal" }, { "mint_stickers_tattoo_01a", "Tattoo decals" },
    { "mint_2d_sticker_fridge_01a", "Fridge decal 1" }, { "mint_2d_sticker_fridge_02a", "Fridge decal 2" }, { "mint_coastguard_emblem_01a", "Coast guard badge" },
}) do
    table.insert(STICKERS, { model = g[1], name = g[2] })
end

-- dir points into the car. n points out of it and up is the top of the sticker, both seen from the car.
type Side = { name: string, dir: V3, u: V3, v: V3, n: V3, up: V3 }
local SIDES: { Side } = {
    { name = "Left side", dir = { 1, 0, 0 }, u = { 0, 1, 0 }, v = { 0, 0, 1 }, n = { -1, 0, 0 }, up = { 0, 0, 1 } },
    { name = "Right side", dir = { -1, 0, 0 }, u = { 0, 1, 0 }, v = { 0, 0, 1 }, n = { 1, 0, 0 }, up = { 0, 0, 1 } },
    { name = "Hood", dir = { 0, 0, -1 }, u = { 1, 0, 0 }, v = { 0, 1, 0 }, n = { 0, 0, 1 }, up = { 0, -1, 0 } },
    { name = "Roof", dir = { 0, 0, -1 }, u = { 1, 0, 0 }, v = { 0, 1, 0 }, n = { 0, 0, 1 }, up = { 0, 1, 0 } },
    { name = "Back", dir = { 0, 1, 0 }, u = { 1, 0, 0 }, v = { 0, 0, 1 }, n = { 0, -1, 0 }, up = { 0, 0, 1 } },
}
-- What can open: the game's door numbers, the likely names of the bones, and which side of the car they're on.
local WHEEL = vise.joaat("wheel_lr")
WHEEL = if WHEEL >= 0x80000000 then WHEEL - 0x100000000 else WHEEL
local PANELS = {
    { names = { "door_dside_f", "door_pside_f", "door_dside_m", "door_pside_m", "door_dside_r", "door_pside_r" }, sides = { 1, 2 } },
    { names = { "bonnet", "hood" }, sides = { 3 } },
    { names = { "boot", "tailgate", "trunk" }, sides = { 5 } },
}

-- One sticker on a car. m: model, w: width in inches (0: one size only), s: side, a/u: along and up in meters,
-- t: spin in degrees. Not saved: h, the props that make it up.
type Item = { m: string, w: number, s: number, a: number, u: number, t: number, h: { string }?, l: string?, f: boolean?, e: { number }? } -- e: the short pieces after its tiles; h: its props, l: where each one goes (see pack)
-- A door, the hood or the trunk: its bone, where the bone sits on the car, and the bone's own x, y and z.
type Panel = { bone: number, at: V3, x: V3, y: V3, z: V3 }
type Car = { veh: string, key: string?, list: { Item }, panels: { [number]: { Panel } }, parts: { [string]: Panel | false }?, waiting: number? }
-- One prop of a sticker: its model, and its middle and own directions on the car.
type Tile = { model: string, p: V3, x: V3, y: V3, z: V3, bare: boolean?, w: number?, h: number?, cut: { number }? } -- cut: its short pieces that are on the body; bare: no body behind it, so it is hidden

local cars: { [string]: Car } = {}
local car: Car? = nil -- the one you are in
local chosen = 0 -- which of its stickers the menu works on
local next_kind, next_wide = 1, 24 -- what Add Sticker puts on when nothing is chosen
local resize_at: number? = nil
local save_at: number? = nil
local clear_until = 0.0
local plate_for: string?, plate_text: string? = nil, nil
local status = "What you change here is kept"
-- Setups: all the stickers of a car as one design, to put on any car. Also here: the sticker that blinks, and the arrow keys.
local Set: any = { MOST = 7, list = {}, sure = "", sure_until = 0.0, key = "", key_due = 0.0, batch = 3 }
local gentle = false -- putting a car's stickers back: spread over many frames, so the game doesn't stall
local looks = 0
local turned_most = 0.0 -- how much a tile was turned to follow the smooth curve, in radians
local far = 0.0 -- how far off the paint the worst tile is on average, by the last measurement
local aim: string? = nil -- the car being measured
local skip = string.rep("\0", 16) -- what the lines pass through: you, when you stand outside
local frame, usual, worst = 0.03, 0.03, 0.0 -- seconds a frame takes: the last one, normally, the longest while loading
local rough_at, born = 0.0, nil :: number? -- when a frame last took much longer than normal, when the game started
local visible = false
local clock = 0.0
local mouse: any = nil
local jobs: { string } = {}
local moved_at: number? = nil

local function say(text: string)
    status = text
    vise.log("[Decals] " .. text)
end

local function current(): Item?
    return if car then car.list[chosen] else nil
end

local function kind_of(model: string): number
    for i, k in ipairs(STICKERS) do
        if k.model == model then
            return i
        end
    end
    return 0
end

local function name_of(it: Item): string
    local k = STICKERS[kind_of(it.m)]
    return if k then k.name else it.m
end

local function size_of(it: Item): Size?
    local k = STICKERS[kind_of(it.m)]
    for _, z in ipairs(if k and k.sizes then k.sizes else {}) do
        if z.w == it.w then
            return z
        end
    end
    return nil
end

-- Tiles come in two sets. Light falls on the curved ones as if they were bent a little, like a door is from top to
-- bottom. The flat ones are for the hood, the roof, the back, and stickers that are turned.
local function wants_flat(it: Item): boolean
    local z = size_of(it)
    return z ~= nil and z.f == true and (it.s > 2 or math.abs(math.sin(math.rad(it.t))) > 0.7)
end
-- The models a sticker is made of.
local function models_of(it: Item): { string }
    local z = size_of(it)
    if not z then
        return { it.m }
    end
    local out: { string } = {}
    for _, i in ipairs(z.t) do
        table.insert(out, it.m .. "_" .. z.w .. "_" .. i .. (if it.f then "f" else ""))
    end
    for _, i in ipairs(it.e or {}) do
        table.insert(out, it.m .. "_" .. z.w .. "_" .. i .. "s")
    end
    return out
end

-- ---------------------------------------------------------------------------
-- Small vector helpers
-- ---------------------------------------------------------------------------
local function add(a: V3, b: V3, k: number): V3
    return { a[1] + b[1] * k, a[2] + b[2] * k, a[3] + b[3] * k }
end
local function dot(a: V3, b: V3): number
    return a[1] * b[1] + a[2] * b[2] + a[3] * b[3]
end
local function cross(a: V3, b: V3): V3
    return { a[2] * b[3] - a[3] * b[2], a[3] * b[1] - a[1] * b[3], a[1] * b[2] - a[2] * b[1] }
end
local function unit(a: V3): V3
    local len = math.sqrt(dot(a, a))
    return if len > 1e-6 then { a[1] / len, a[2] / len, a[3] / len } else { 0, 0, 1 }
end
-- a and b turned by some degrees, a toward b.
local function turned(a: V3, b: V3, degrees: number): (V3, V3)
    local c, s = math.cos(math.rad(degrees)), math.sin(math.rad(degrees))
    return add({ a[1] * c, a[2] * c, a[3] * c }, b, s), add({ b[1] * c, b[2] * c, b[3] * c }, a, -s)
end

local function world(e: string, p: V3): V3?
    local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", e, p[1], p[2], p[3])
    return if ok and type(x) == "number" then { x, y, z } else nil
end
local function on_car(veh: string, at: V3): V3?
    local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", "h,v3->v3", veh, at[1], at[2], at[3])
    return if ok and type(x) == "number" then { x, y, z } else nil
end
local function direction(e: string, d: V3): V3?
    local a, b = world(e, { 0, 0, 0 }), world(e, d)
    return if a and b then unit(add(b, a, -1)) else nil
end

-- ---------------------------------------------------------------------------
-- Finding the car's surface
-- ---------------------------------------------------------------------------
-- A model's lowest and highest corner.
local function model_box(model: any): (V3?, V3?)
    local low, high = buffer.create(16), buffer.create(16)
    if pcall(vise.native.call, "MISC::GET_MODEL_DIMENSIONS", "u64,buf,buf->", model, low, high) then
        local a: V3 = { buffer.readf32(low, 0), buffer.readf32(low, 4), buffer.readf32(low, 8) }
        local b: V3 = { buffer.readf32(high, 0), buffer.readf32(high, 4), buffer.readf32(high, 8) }
        return a, b
    end
    return nil, nil
end

local function bounds(veh: string): (V3, V3)
    local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
    if ok then
        local a, b = model_box(model)
        if a and b and b[1] - a[1] > 0.5 and b[1] - a[1] < 20 and b[2] - a[2] > 0.5 and b[2] - a[2] < 40 then
            return a, b
        end
    end
    return { -1.05, -2.7, -0.8 }, { 1.05, 2.7, 1.1 }
end

-- Where a line from outside meets the car, or nil. Whoever stands in between doesn't count.
local function trace(from: V3, to: V3): V3?
    local way = unit(add(to, from, -1))
    for _ = 1, 10 do
        local ok, probe = pcall(vise.native.call, "SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE",
            "v3,v3,i32,h,i32->i32", from[1], from[2], from[3], to[1], to[2], to[3], -1, skip, 7)
        if not ok or type(probe) ~= "number" or probe == 0 then
            return nil
        end
        local hit, at, normal, entity = buffer.create(16), buffer.create(16), buffer.create(16), buffer.create(16)
        local good, done = pcall(vise.native.call, "SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->u32", probe, hit, at, normal, entity, false)
        if not good or done ~= 2 or buffer.readu8(hit, 0) == 0 then
            return nil
        end
        local met: V3 = { buffer.readf32(at, 0), buffer.readf32(at, 4), buffer.readf32(at, 8) }
        local e = buffer.tostring(entity)
        if not aim or e == aim or not vise.native.handle_valid(e) then
            return met
        end
        local there, yes = pcall(vise.native.call, "ENTITY::DOES_ENTITY_EXIST", "h->b", e)
        if not there or yes ~= true then
            return met
        end
        local fine, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", e)
        local same, own_model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", aim)
        if not fine or not same or model == own_model then
            return met
        end
        from = add(met, way, 0.1) -- somebody or something else: on from there
        if dot(add(to, from, -1), way) <= 0 then
            return nil
        end
    end
    return nil
end

-- The real shape of one side of a car, if it is known and turned on.
local shape_of_car: { [string]: any } = {}
local tried: { [string]: boolean } = {}
local VIEWS = { "side", "side", "top", "top", "back" } -- which map each side of the car is on
local function known_shape(veh: string, side: number): Shape?
    if shape_of_car[veh] == nil then
        local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
        if not ok then
            return nil
        end
        local name = tostring(model)
        if not tried[name] then
            tried[name] = true
            local found, shape = pcall(require :: any, "car_shape_" .. name)
            if found and type(shape) == "table" then
                SHAPES[name] = shape -- made by Vice Wraps.exe; it also knows where the doors are
            end
        end
        shape_of_car[veh] = SHAPES[name] or false
    end
    return if EXACT and shape_of_car[veh] then shape_of_car[veh][VIEWS[side]] else nil
end
-- How far out the paint is at a place on a map. nil where there is no bodywork.
local function out_at(g: Shape, u: number, v: number): number?
    local d = g.doors
    if d and u >= d.from and u <= d.to then
        local k = (v - d.v) / d.dv
        local a, b = d.out[k // 1 + 1], d.out[k // 1 + 2]
        if k >= 0 and a and b then
            return a + (b - a) * (k % 1)
        end
    end
    local i, j = (u - g.u) / g.du, (v - g.v) / g.dv
    local i0, j0 = math.floor(i), math.floor(j)
    local a, b = g.rows[j0 + 1], g.rows[j0 + 2]
    if not a or not b or i0 < 0 or (i0 + 2) * 2 > #a then
        return nil
    end
    local function cell(row: string, k: number): number?
        local high, low = DIGIT[string.byte(row, k * 2 + 1)], DIGIT[string.byte(row, k * 2 + 2)]
        return if high and low then g.base + (high * 90 + low) * (g.step or 1e-4) else nil
    end
    local p, q, r, s = cell(a, i0), cell(a, i0 + 1), cell(b, i0), cell(b, i0 + 1)
    if not p or not q or not r or not s or math.max(p, q, r, s) - math.min(p, q, r, s) > 0.12 then
        return nil -- no bodywork, or a step from one part to another
    end
    i -= i0
    j -= j0
    return (p * (1 - i) + q * i) * (1 - j) + (r * (1 - i) + s * i) * j
end
-- Where a line through p along d meets the real body, all of it seen from the car.
local function meets(g: Shape, side: number, p: V3, d: V3): V3?
    local axis = if side <= 2 then 1 elseif side <= 4 then 3 else 2
    if math.abs(d[axis]) < 0.5 then
        return nil
    end
    local way = if side == 1 or side == 5 then -1 else 1
    local q = if side <= 2 then add(p, d, (way * 0.95 - p[1]) / d[1]) else p
    for _ = 1, 6 do
        local x = if axis == 1 then out_at(g, q[2], q[3]) elseif axis == 3 then out_at(g, math.abs(q[1]), q[2]) else out_at(g, math.abs(q[1]), q[3])
        if not x then
            return nil
        end
        q = add(p, d, (way * x - p[axis]) / d[axis])
    end
    return q
end

local function breathe()
    looks += 1
    if looks % (if gentle then 6 else 80) == 0 then
        WAIT(0)
    end
end

-- The middle of a side, on the box around the car, and how far to look inward for the body.
local function start_point(veh: string, side: number): (V3, number)
    local low, high = bounds(veh)
    local name = SIDES[side].name
    if name == "Left side" or name == "Right side" then
        return { if name == "Left side" then low[1] else high[1], (low[2] + high[2]) / 2, low[3] + (high[3] - low[3]) * 0.45 }, 1.5
    elseif name == "Hood" then
        return { 0, high[2] * 0.62, high[3] }, 1.5
    elseif name == "Roof" then
        return { 0, 0, high[3] }, 1.5
    end
    return { 0, low[2], (low[3] + high[3]) / 2 }, 1.5
end

-- Angles (radians) for the game's rotation order 2, from the directions of the prop's own x, y and z on the car.
local function angles(x: V3, y: V3, z: V3): V3
    if math.abs(y[3]) > 0.9999 then -- straight up or down: one angle is free
        return { if y[3] > 0 then math.pi / 2 else -math.pi / 2, 0, math.atan2(x[2], x[1]) }
    end
    return { math.asin(math.clamp(y[3], -1, 1)), math.atan2(-x[3], z[3]), math.atan2(-y[1], y[2]) }
end

-- The place on the body under the middle of a sticker, and the directions of a sheet laid flat there.
type Spot = { c: V3, right: V3, up: V3, n: V3, real: boolean }
local function find_spot(veh: string, it: Item, wide: number, tall: number): Spot
    local s = SIDES[it.s]
    local right, up, n = cross(s.up, s.n), s.up, s.n
    local base, reach = start_point(veh, it.s)
    base = add(add(base, s.u, it.a), s.v, it.u)
    local g = known_shape(veh, it.s)
    local low, high = bounds(veh)
    local sharp = g ~= nil and shape_of_car[veh].parts ~= nil and shape_of_car[veh].parts.edge == true
    if g and sharp then -- the middle can go as far as the car does
        local ends = g.u + (#g.rows[1] / 2 - 1) * g.du
        if it.s <= 2 then
            base[2], base[3] = math.clamp(base[2], g.u, ends), math.clamp(base[3], g.v, g.v + (#g.rows - 1) * g.dv)
        else
            local k = if it.s == 5 then 3 else 2
            base[1], base[k] = math.clamp(base[1], -ends, ends), math.clamp(base[k], g.v, g.v + (#g.rows - 1) * g.dv)
        end
    end
    local function find(shift: V3): V3?
        local p = add(base, shift, 1)
        local paint = if g then meets(g, it.s, p, s.dir) else nil
        if paint or sharp then
            return paint
        end
        local from, to = world(veh, add(p, s.dir, -0.6)), world(veh, add(p, s.dir, reach))
        local hit = if from and to then trace(from, to) else nil
        local at = if hit then on_car(veh, hit) else nil
        breathe()
        if at then -- the ground beside the car is not the car
            for i = 1, 3 do
                if at[i] < low[i] - (if i == 1 then 0.25 else 0.1) or at[i] > high[i] + (if i == 1 then 0.25 else 0.1) then
                    return nil
                end
            end
        end
        return at
    end
    local flat = turned(right, up, it.t) -- the sticker's own direction when it is spun
    local c = find({ 0, 0, 0 })
    if not c and sharp then -- over a wheel or next to the car: level with the nearest bodywork
        for ring = 1, 30 do
            for a = 0, 15 do
                local x, y = math.cos(a * math.pi / 8) * ring * 0.04, math.sin(a * math.pi / 8) * ring * 0.04
                local near = find(add(add({ 0, 0, 0 }, s.u, x), s.v, y))
                if near then
                    local axis = if it.s <= 2 then 1 elseif it.s <= 4 then 3 else 2
                    base[axis] = near[axis]
                    return { c = base, right = flat, up = cross(n, flat), n = n, real = true }
                end
            end
        end
    end
    if not c then
        return { c = base, right = flat, up = cross(n, flat), n = n, real = false }
    end
    -- the body's slope along one direction, from a point on each side of the middle
    local function slope(d: V3, half: number): V3
        half = math.clamp(half * 0.8, 0.04, 0.6)
        local a, b = find({ d[1] * half, d[2] * half, d[3] * half }), find({ -d[1] * half, -d[2] * half, -d[3] * half })
        for _, ends in ipairs({ { a, b }, { a, c }, { c, b } } :: { any }) do
            if ends[1] and ends[2] then
                local v = unit(add(ends[1], ends[2], -1))
                if dot(v, d) > 0.85 then -- steeper than about 30 degrees is an edge, not the panel
                    return v
                end
            end
        end
        return d
    end
    right = slope(flat, wide / 2)
    n = unit(cross(right, slope(cross(n, flat), tall / 2)))
    return { c = c, right = right, up = unit(cross(n, right)), n = n, real = true }
end

-- The body under or over a place near it, on a car whose real shape is known. n: which way is out there, roughly.
-- Each of the three maps is used where it is seen best, so a sticker can go around from one to the next.
local function body_at(maps: any, p: V3, n: V3, most: number): V3?
    local sx = if p[1] < 0 then -1 else 1
    local want = { n[1] * sx, n[3], -n[2] } -- how much the side, the top and the back look this way
    for _ = 1, 3 do
        local best = if want[1] >= want[2] and want[1] >= want[3] then 1 elseif want[2] >= want[3] then 2 else 3
        if want[best] < 0.3 then
            return nil
        end
        want[best] = -1
        local g = maps[if best == 1 then "side" elseif best == 2 then "top" else "back"]
        if g then
            local out = if best == 1 then out_at(g, p[2], p[3]) elseif best == 2 then out_at(g, math.abs(p[1]), p[2]) else out_at(g, math.abs(p[1]), p[3])
            if out then
                local move = if best == 1 then out - p[1] * sx elseif best == 2 then out - p[3] else out + p[2]
                if math.abs(move) <= most then
                    return if best == 1 then { out * sx, p[2], p[3] } elseif best == 2 then { p[1], p[2], out } else { p[1], -out, p[3] }
                end
            end
        end
    end
    return nil
end

-- Which part of the car a place is on: 0 the body, 1 to 3 the doors from front to back, 4 the hood, 5 the trunk.
local part_at: (any, V3, V3) -> number
local on_body: (any, V3, V3) -> boolean
do
    local function part_in(g: any, u: number, v: number): number
        if not g then
            return 0
        end
        local j = math.floor((v - g.v) / g.d + 0.5) + 1
        local row = g.rows[j]
        if not row then
            return if g.d < 0.015 then 9 else 0
        elseif string.find(row, ":", 1, true) then -- written as digit:how many
            local out: { string } = {}
            for digit, many in string.gmatch(row, "(%d):(%d+)") do
                table.insert(out, string.rep(digit, tonumber(many) :: number))
            end
            row = table.concat(out)
            g.rows[j] = row
        end
        local i = math.floor((u - g.u) / g.d + 0.5) + 1
        return tonumber(string.sub(row, i, i)) or (if g.d < 0.015 then 9 else 0)
    end
    function part_at(maps: any, p: V3, n: V3): number
        local side, top, back = n[1] * (if p[1] < 0 then -1 else 1), n[3], -n[2]
        if top > side and top > back then
            return part_in(maps.parts.top, math.abs(p[1]), p[2])
        elseif back > side then
            return part_in(maps.parts.back, math.abs(p[1]), p[3])
        end
        return part_in(maps.parts.side, p[2], p[3])
    end
    -- Is there bodywork under a place? 9 on the maps means none: the opening of a wheel arch, or next to the car.
    function on_body(maps: any, p: V3, n: V3): boolean
        if math.max(n[1] * (if p[1] < 0 then -1 else 1), n[3], -n[2]) < 0.35 then
            return false -- it faces the front, which isn't measured
        end
        if p[2] > 0 and -n[2] > math.max(n[1] * (if p[1] < 0 then -1 else 1), n[3]) then
            return false -- folded over at the front of the car: the map of the back says nothing about it
        end
        if part_at(maps, p, n) ~= 9 then
            return true
        end
        -- where the body turns away, the view from the other side knows better
        local side, top, back = n[1] * (if p[1] < 0 then -1 else 1), n[3], -n[2]
        local most = math.max(side, top, back)
        return (side > 0.5 and side < most and part_in(maps.parts.side, p[2], p[3]) ~= 9)
            or (top > 0.5 and top < most and part_in(maps.parts.top, math.abs(p[1]), p[2]) ~= 9)
            or (back > 0.5 and back < most and part_in(maps.parts.back, math.abs(p[1]), p[3]) ~= 9)
    end
end

-- Lays a sticker on a known body like a sheet of vinyl: from the middle outward, along the paint. Every piece keeps
-- its size, whichever way the body turns. Pieces with no body behind them (over a wheel) are left out.
local function lay_sheet(it: Item, z: Size, s: Spot, maps: any, tw: number, th: number, fine: boolean): { Tile }
    local nc, nr = z.c + 1, z.r + 1
    local P: { { V3 } }, N: { { V3 } }, on: { { boolean } } = {}, {}, {}
    local edge = maps.parts ~= nil and maps.parts.edge == true
    local lost = edge and body_at(maps, s.c, s.n, 0.07) == nil -- the middle is over an opening or next to the car
    for i = 1, nc do
        P[i], N[i], on[i] = {}, {}, {}
    end
    local function put(i: number, j: number, p: V3, n: V3, known: boolean)
        P[i][j], N[i][j], on[i][j] = p, n, known
    end
    -- One step along the body: which way it goes on from there, and which way is out.
    local function walk(p: V3, d: V3, n: V3, far_: number, lost: boolean?): (V3, V3, V3, boolean)
        local way = unit(add(d, n, -dot(d, n)))
        local q, known = add(p, way, far_), true
        local again = if lost and edge then body_at(maps, q, n, 0.4) else nil
        if again then
            return again, way, n, true
        end
        for _ = 1, 4 do
            local b = body_at(maps, q, n, 0.07)
            if not b then
                q, known = add(p, way, far_), false
                break
            end
            q = add(p, unit(add(b, p, -1)), far_)
        end
        if not known then
            return q, way, n, false
        end
        local go = unit(add(q, p, -1))
        local side = cross(n, way)
        local out = unit(cross(go, side)) -- turned over by as much as the step did, so by half of what the body did
        if dot(out, n) < 0 then
            out = { -out[1], -out[2], -out[3] }
        end
        out = unit(add(out, add(out, n, -1), 1))
        return q, unit(add(go, out, -dot(go, out))), out, true
    end
    local ci, cj = nc // 2 + nc % 2, nr // 2 + nr % 2
    -- the piece corner next to the middle
    local p, n, right, up = s.c, s.n, s.right, s.up
    local fx, fy = (ci - 1) * tw - z.c * tw / 2, (cj - 1) * th - z.r * th / 2
    if math.abs(fx) > 1e-6 then
        local d: V3, fresh: V3 = { 0, 0, 0 }, n
        p, d, fresh = walk(p, if fx < 0 then { -right[1], -right[2], -right[3] } else right, n, math.abs(fx), lost)
        right, n = if fx < 0 then { -d[1], -d[2], -d[3] } else d, fresh
        up = cross(n, right)
    end
    if math.abs(fy) > 1e-6 then
        local d: V3, fresh: V3 = { 0, 0, 0 }, n
        p, d, fresh = walk(p, if fy < 0 then { -up[1], -up[2], -up[3] } else up, n, math.abs(fy), lost)
        up, n = if fy < 0 then { -d[1], -d[2], -d[3] } else d, fresh
        right = cross(up, n)
    end
    lost = edge and body_at(maps, p, n, 0.02) == nil
    put(ci, cj, p, n, not lost)
    -- the row and the column through it
    for _, way in ipairs({ -1, 1 }) do
        local q, d, out, known = p, { right[1] * way, right[2] * way, right[3] * way }, n, not lost
        for i = ci + way, if way < 0 then 1 else nc, way do
            q, d, out, known = walk(q, d, out, tw, not known and (lost or not on_body(maps, q, out)))
            put(i, cj, q, out, known)
        end
        q, d, out, known = p, { up[1] * way, up[2] * way, up[3] * way }, n, not lost
        for j = cj + way, if way < 0 then 1 else nr, way do
            q, d, out, known = walk(q, d, out, th, not known and (lost or not on_body(maps, q, out)))
            put(ci, j, q, out, known)
        end
    end
    -- All others are one piece away from two that are there already.
    for _, wi in ipairs({ -1, 1 }) do
        for _, wj in ipairs({ -1, 1 }) do
            for i = ci + wi, if wi < 0 then 1 else nc, wi do
                for j = cj + wj, if wj < 0 then 1 else nr, wj do
                    local a, b, c = P[i - wi][j], P[i][j - wj], P[i - wi][j - wj]
                    local q = add(add(a, b, 1), c, -1)
                    local out = unit(add(add(N[i - wi][j], N[i][j - wj], 1), N[i - wi][j - wj], -0.5))
                    local known = true
                    local again = if edge and ((not on[i - wi][j] and (lost or not on_body(maps, a, N[i - wi][j]))) or (not on[i][j - wj] and (lost or not on_body(maps, b, N[i][j - wj])))) then body_at(maps, q, out, 0.4) else nil
                    q = again or q
                    for _ = 1, if again then 0 else 5 do
                        local at = body_at(maps, q, out, 0.07)
                        if not at then
                            known = false
                        end
                        q = at or q
                        local da, db = add(q, a, -1), add(q, b, -1)
                        local la, lb = math.sqrt(dot(da, da)), math.sqrt(dot(db, db))
                        q = add(add(q, da, (tw - la) / math.max(la, 1e-6)), db, (th - lb) / math.max(lb, 1e-6))
                        if not known then
                            break
                        end
                    end
                    local face = unit(cross({ (q[1] - a[1]) * wi, (q[2] - a[2]) * wi, (q[3] - a[3]) * wi }, { (q[1] - b[1]) * wj, (q[2] - b[2]) * wj, (q[3] - b[3]) * wj }))
                    if known and dot(face, out) > 0.5 then
                        out = unit(add(add(out, face, 1), add(face, out, -1), 0.5))
                    end
                    put(i, j, q, out, known)
                end
            end
            if fine then
                WAIT(0)
            end
        end
    end
    -- A corner over an opening goes on straight from the paint next to it.
    if edge and fine then
        local new: { { any } } = {}
        for i = 1, nc do
            for j = 1, nr do
                if not on[i][j] then
                    local sum: V3, many = { 0, 0, 0 }, 0
                    for _, w in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
                        local a, b = i + w[1], j + w[2]
                        if on[a] and on[a][b] and on[a + w[1]] and on[a + w[1]][b + w[2]] then
                            sum, many = add(sum, add(add(P[a][b], P[a][b], 1), P[a + w[1]][b + w[2]], -1), 1), many + 1
                        end
                    end
                    if many > 0 then
                        table.insert(new, { i, j, { sum[1] / many, sum[2] / many, sum[3] / many } })
                    end
                end
            end
        end
        for _, q in ipairs(new) do
            P[q[1]][q[2]] = q[3]
        end
        WAIT(0)
    end
    -- How far each corner is moved out from the paint.
    local off: { { number } } = {}
    for i = 1, nc do
        off[i] = table.create(nr, 0)
    end
    local function corner(i: number, j: number): V3
        return add(P[i][j], N[i][j], off[i][j])
    end
    local function sheet(i: number, j: number): (V3, V3, V3, V3) -- the middle of a piece, its right, its up, and out
        local a, b, c, d = corner(i, j), corner(i + 1, j), corner(i, j + 1), corner(i + 1, j + 1)
        local x = unit(add(add(add(b, d, 1), a, -1), c, -1))
        local out = unit(cross(x, add(add(add(c, d, 1), a, -1), b, -1)))
        local m = add(add(add(a, b, 1), c, 1), d, 1)
        return { m[1] / 4, m[2] / 4, m[3] / 4 }, x, cross(out, x), out
    end
    local bare: { [number]: boolean } = {}
    if fine then
        -- A flat piece can't twist. Where one corner drops off a ridge, it is pulled a little toward the other three.
        for _ = 1, 8 do
            local most = 0
            for i = 1, z.c do
                for j = 1, z.r do
                    if on[i][j] and on[i + 1][j] and on[i][j + 1] and on[i + 1][j + 1] then
                        local a, b, c, d = corner(i, j), corner(i + 1, j), corner(i, j + 1), corner(i + 1, j + 1)
                        local _, _, _, out = sheet(i, j)
                        local twist = dot(add(add(add(a, d, 1), b, -1), c, -1), out)
                        if math.abs(twist) > 0.0015 then
                            most = 1
                            local i1, j1, i2, j2 = i + 1, j, i, j + 1
                            if twist < 0 then
                                i1, j1, i2, j2 = i, j, i + 1, j + 1
                            end
                            -- the one of the two that is further in
                            local h1, h2 = dot(add(corner(i1, j1), a, -1), out), dot(add(corner(i2, j2), a, -1), out)
                            if h2 < h1 then
                                i1, j1 = i2, j2
                            end
                            off[i1][j1] = math.min(off[i1][j1] + math.abs(twist) / 2, 0.002) -- any more would push its neighbours out too
                        end
                    end
                end
            end
            WAIT(0)
            if most == 0 then
                break
            end
        end
        -- One that lies across a ridge would cut into it: its corners move out just enough.
        local more: { { number } } = {}
        for i = 1, nc do
            more[i] = table.create(nr, 0)
        end
        local xs = if it.s <= 2 then { -0.35, 0, 0.35 } else { -0.47, -0.3, -0.1, 0.1, 0.3, 0.47 }
        for i = 1, z.c do
            for j = 1, z.r do
                local m, x, y, out = sheet(i, j)
                local cut, there, all = 0, 0, 0
                for _, a in ipairs(xs) do
                    for b = -0.4, 0.41, 0.2 do
                        local q = add(add(m, x, a * tw), y, b * th)
                        local paint = body_at(maps, q, out, 0.05)
                        all += 1
                        if paint then
                            local h = dot(add(paint, q, -1), out)
                            if math.abs(h) < 0.03 then
                                there += 1
                                cut = math.max(cut, h)
                                far = math.max(far, math.abs(h))
                            end
                        end
                    end
                end
                if there < all * 0.55 then
                    bare[(z.r - j) * z.c + i - 1] = true
                else
                    local move = math.clamp(cut - GAP * 0.6, 0, 0.015)
                    for _, q in ipairs({ { i, j }, { i + 1, j }, { i, j + 1 }, { i + 1, j + 1 } }) do
                        more[q[1]][q[2]] = math.max(more[q[1]][q[2]], move)
                    end
                end
                if j % 3 == 0 then
                    WAIT(0)
                end
            end
        end
        for i = 1, nc do
            for j = 1, nr do
                off[i][j] += more[i][j]
            end
        end
    end
    -- A narrow slot in the body with paint above and below it is covered. A wheel arch has nothing below.
    if fine then
        for i = 0, z.c - 1 do
            for r = 1, z.r - 2 do
                for long = 1, 2 do
                    if r + long <= z.r - 1 and bare[r * z.c + i] and bare[(r + long - 1) * z.c + i] and not bare[(r - 1) * z.c + i] and not bare[(r + long) * z.c + i] then
                        bare[r * z.c + i] = nil :: any
                        bare[(r + long - 1) * z.c + i] = nil :: any
                    end
                end
            end
        end
    end
    -- Where it is known exactly where the bodywork ends, a sticker ends there too.
    local cuts: { [number]: { number } } = {}
    local sharp = maps.parts ~= nil and maps.parts.edge == true
    if sharp then
        table.clear(bare)
        local k = if z.e then z.k or 1 else 1
        local has: { [number]: boolean } = z.has or {}
        if k > 1 and not z.has then
            for _, e in ipairs(z.e :: { number }) do
                has[e] = true
            end
            z.has = has
        end
        for n, t in ipairs(z.t) do
            local m, x, y, out = sheet(t % z.c + 1, z.r - t // z.c)
            if fine then
                local good: { number } = {}
                for e = 0, k - 1 do
                    local from, to = -tw / 2 + e * tw / k + 0.003, -tw / 2 + (e + 1) * tw / k - 0.003
                    local steps = math.max(2, math.ceil((to - from) / 0.02))
                    local on_it = true
                    for i = 0, steps do
                        for _, h in ipairs({ -0.5, 0, 0.5 }) do
                            local q = add(add(m, x, from + (to - from) * i / steps), y, h * (th - 0.004))
                            on_it = on_it and on_body(maps, q, out)
                            local paint = if on_it then body_at(maps, q, out, 0.6) else nil
                            if paint and math.abs(dot(add(paint, q, -1), out)) > 0.045 then
                                on_it = false -- it would hang in the air here, or be inside the car
                            elseif on_it and not paint then -- a step in the body: goes by what is around it
                                local near, away = 0, 0
                                for _, w in ipairs({ { 0.05, 0 }, { -0.05, 0 }, { 0, 0.05 }, { 0, -0.05 } }) do
                                    local q2 = add(add(q, x, w[1]), y, w[2])
                                    local there = body_at(maps, q2, out, 0.6)
                                    if there then
                                        if math.abs(dot(add(there, q2, -1), out)) > 0.045 then
                                            away += 1
                                        else
                                            near += 1
                                        end
                                    end
                                end
                                on_it = near > away or away == 0
                            end
                        end
                    end
                    if on_it then
                        table.insert(good, e)
                    end
                end
                if #good < k then
                    bare[t] = true
                    if #good > 0 then
                        cuts[t] = {}
                        for _, e in ipairs(good) do
                            if has[t * k + e] then
                                table.insert(cuts[t], e)
                            end
                        end
                    end
                end
                if n % 4 == 0 then
                    WAIT(0)
                end
            elseif not on_body(maps, m, out) then
                bare[t] = true
            end
        end
    end
    local hidden = 0
    for _, t in ipairs(z.t) do
        hidden += if bare[t] then 1 else 0
    end
    if not sharp and hidden > #z.t * 0.6 then
        table.clear(bare) -- better a sticker that hangs in the air than one that can't be seen
    end
    local out: { Tile } = {}
    for _, t in ipairs(z.t) do
        local i, j = t % z.c + 1, z.r - t // z.c -- the first row of tiles is the top one
        local m, x, y, face = sheet(i, j)
        table.insert(out, {
            model = it.m .. "_" .. z.w .. "_" .. t, p = add(m, face, GAP),
            x = x, y = { -face[1], -face[2], -face[3] }, z = y, bare = bare[t], w = tw, h = th, cut = cuts[t],
        })
    end
    return out
end

-- Lays the tiles of a sticker on the body one by one.
local function lay_tiles(veh: string, it: Item, k: Kind, z: Size, fine: boolean): ({ Tile }, boolean)
    local wide = z.w * 0.0254
    local tall = wide / (k.aspect or 1)
    local s = find_spot(veh, it, wide, tall)
    local tw, th = wide / z.c, tall / z.r
    local g = known_shape(veh, it.s)
    local paint = if g and s.real then body_at(shape_of_car[veh], s.c, s.n, 0.06) else nil
    if g and s.real and not paint and shape_of_car[veh].parts and shape_of_car[veh].parts.edge then
        paint = s.c
    end
    if paint then
        s.c = paint
        return lay_sheet(it, z, s, shape_of_car[veh], tw, th, fine), true
    end
    -- how far the body is out from the flat sheet at a place on the sheet
    local function height(x: number, y: number): number?
        if not s.real then
            return nil
        end
        local p = add(add(s.c, s.right, x), s.up, y)
        local paint = if g then meets(g, it.s, p, s.n) else nil
        if paint then
            return dot(add(paint, s.c, -1), s.n)
        end
        local from, to = world(veh, add(p, s.n, 0.25)), world(veh, add(p, s.n, -0.35))
        local hit = if from and to then trace(from, to) else nil
        local at = if hit then on_car(veh, hit) else nil
        breathe()
        return if at then dot(add(at, s.c, -1), s.n) else nil
    end
    -- Edges between tiles along one direction, spaced so that every tile keeps its size when it follows the slope.
    local function edges(count: number, step: number, along_x: boolean): { number }
        local out = table.create(count + 1, 0)
        for _, way in ipairs({ -1, 1 }) do
            local even = count % 2 == 0
            local i = if even then count // 2 elseif way < 0 then count // 2 else count // 2 + 1
            local at = if even then 0 else way * step / 2
            out[i + 1] = at
            local h = if along_x then height(at, 0) else height(0, at)
            while i + way >= 0 and i + way <= count do
                local go = step
                local nh: number? = nil
                for _ = 1, 2 do
                    nh = if along_x then height(at + way * go, 0) else height(0, at + way * go)
                    if h and nh and math.abs(nh - h) < step * 0.4 then
                        go = step * go / math.sqrt(go * go + (nh - h) * (nh - h))
                    end
                end
                at += way * go
                h = nh
                i += way
                out[i + 1] = at
            end
        end
        return out
    end
    local xs, ys = edges(z.c, tw, true), edges(z.r, th, false)
    -- the body under every corner
    local grid: { { number? } } = {}
    for i = 1, z.c + 1 do
        grid[i] = {}
        for j = 1, z.r + 1 do
            grid[i][j] = height(xs[i], ys[j])
        end
    end
    -- What a corner should be, going by the two on either side of it (or the next two, at an edge).
    local function guess(i: number, j: number, di: number, dj: number, edges_too: boolean): number?
        local function g(k: number): number?
            local column = grid[i + k * di]
            return if column then column[j + k * dj] else nil
        end
        local a, b = g(-1), g(1)
        if a and b then
            return (a + b) / 2
        elseif not edges_too then
            return nil
        end
        local near, far = b or a, if b then g(2) else g(-2)
        return if near and far then 2 * near - far else near
    end
    -- One that dips into a gap between panels, or sits on a door handle, goes along with its neighbours. Worst first.
    local much = 0.006 + math.max(tw, th) ^ 2 / 2.4
    -- Corners inside the sticker come first: the ones at its edge can only be judged by those.
    local edges_too = false
    for _ = 1, if g then 0 else 12 do -- the real shape has no such places
        local worst, wi, wj, to = much, 0, 0, 0
        for i = 1, z.c + 1 do
            for j = 1, z.r + 1 do
                local h = grid[i][j]
                if h then
                    local a, b = guess(i, j, 1, 0, edges_too), guess(i, j, 0, 1, edges_too)
                    local da, db = if a then h - a else 0, if b then h - b else 0
                    local d = if math.min(da, db) < -much then math.min(da, db) elseif a and b and math.min(da, db) > 0 then math.min(da, db) else 0
                    if math.abs(d) > worst then
                        worst, wi, wj, to = math.abs(d), i, j, h - d
                    end
                end
            end
        end
        if wi > 0 then
            grid[wi][wj] = to
        elseif edges_too then
            break
        else
            edges_too = true
        end
    end
    for i = 1, z.c + 1 do
        for j = 1, z.r + 1 do
            grid[i][j] = grid[i][j] or guess(i, j, 1, 0, true) or guess(i, j, 0, 1, true) or 0
        end
    end
    local function corner(i: number, j: number): V3
        return add(add(add(s.c, s.right, xs[i]), s.up, ys[j]), s.n, grid[i][j] or 0)
    end
    -- The shape the game gives for a car is made of flat faces, but the paint is one smooth curve, and the sun shows
    -- the difference. So how a tile leans up and down comes from a curve through a taller strip of the body.
    local curves: { [number]: { number } | false } = {}
    local function lean(i: number, y: number): number?
        if g then
            return nil -- this is the paint itself
        end
        local known = curves[i]
        if known == nil then
            known = false
            local x, half = (xs[i] + xs[i + 1]) / 2, math.max(0.3, tall / 2 + 0.1)
            local at: { { number } } = {}
            local middle = height(x, 0)
            if middle then
                table.insert(at, { 0, middle })
                for _, way in ipairs({ -1, 1 }) do
                    local last, slope = middle, 0
                    for k = 1, 6 do
                        local h = height(x, way * half * k / 6)
                        local now = if h then (h - last) / (half / 6) else 0
                        if not h or math.abs(now - slope) > 0.25 then
                            break -- the end of the panel
                        end
                        table.insert(at, { way * half * k / 6, h })
                        last, slope = h, now
                    end
                end
            end
            if #at >= 8 then -- least squares, h = a + b y + c y^2
                local n, s1, s2, s3, s4, t0, t1, t2 = #at, 0, 0, 0, 0, 0, 0, 0
                for _, q in ipairs(at) do
                    local v, h = q[1], q[2]
                    s1 += v; s2 += v * v; s3 += v ^ 3; s4 += v ^ 4
                    t0 += h; t1 += h * v; t2 += h * v * v
                end
                local det = n * (s2 * s4 - s3 * s3) - s1 * (s1 * s4 - s3 * s2) + s2 * (s1 * s3 - s2 * s2)
                if math.abs(det) > 1e-9 then
                    local b = (n * (t1 * s4 - s3 * t2) - t0 * (s1 * s4 - s3 * s2) + s2 * (s1 * t2 - t1 * s2)) / det
                    local c2 = (n * (s2 * t2 - t1 * s3) - s1 * (s1 * t2 - t1 * s2) + t0 * (s1 * s3 - s2 * s2)) / det
                    known = { b, c2 }
                end
            end
            curves[i] = known
        end
        return if known then (known :: { number })[1] + 2 * (known :: { number })[2] * y else nil
    end
    -- Between its corners the body can stand out further, at a crease for one. Such a tile alone moves out, just
    -- enough. It also leans toward the paint where there is room, so that no side stays far off.
    local fits = 0
    local exact = g ~= nil and s.real and meets(g, it.s, s.c, s.n) ~= nil
    local function fit(i: number, j: number): { number }
        local h = { grid[i][j] or 0, grid[i + 1][j] or 0, grid[i][j + 1] or 0, grid[i + 1][j + 1] or 0 }
        if not fine or not s.real or exact then
            return h
        end
        local at: { V3 } = {}
        for _, a in ipairs({ 0.1, 0.5, 0.9 }) do
            for _, b in ipairs({ 0.05, 0.3, 0.5, 0.7, 0.95 }) do
                local got = height(xs[i] + (xs[i + 1] - xs[i]) * a, ys[j] + (ys[j + 1] - ys[j]) * b)
                local flat = (h[1] * (1 - a) + h[2] * a) * (1 - b) + (h[3] * (1 - a) + h[4] * a) * b
                if got and math.abs(got - flat) < 0.02 then -- more than that is a gap, a handle or a mirror
                    table.insert(at, { a - 0.5, b - 0.5, got })
                end
            end
        end
        if #at < 9 then
            return h
        end
        -- of the sheets that touch the paint from outside, the one closest to it: h = m + x a + y b
        local best, bm, bx, by = math.huge, 0, 0, 0
        local x0, y0 = (h[2] + h[4] - h[1] - h[3]) / 2, (h[3] + h[4] - h[1] - h[2]) / 2
        local step = 0.008
        local cx, cy = x0, y0
        for _ = 1, 5 do
            local nx, ny = cx, cy
            for dx = -2, 2 do
                for dy = -2, 2 do
                    local x, y = cx + dx * step, cy + dy * step
                    local m, sum = -math.huge, 0
                    for _, q in ipairs(at) do
                        local left = q[3] - x * q[1] - y * q[2]
                        m = math.max(m, left)
                        sum += left
                    end
                    local off = m - sum / #at
                    if off < best - 5e-5 then -- clearly better: on an edge it could tip either way, and all should tip the same
                        best, bm, bx, by, nx, ny = off, m, x, y, x, y
                    end
                end
            end
            cx, cy = nx, ny
            step /= 2.5
        end
        local to = lean(i, (ys[j] + ys[j + 1]) / 2)
        if to then
            local high = ys[j + 1] - ys[j]
            local most = math.min(0.08 * high, 0.008) -- 4.5 degrees, or 4 mm at an edge
            local y = math.clamp(to * high, by - most, by + most)
            turned_most = math.max(turned_most, math.abs(y - by) / high)
            local m, sum = -math.huge, 0
            for _, q in ipairs(at) do
                local left = q[3] - bx * q[1] - y * q[2]
                m = math.max(m, left)
                sum += left
            end
            bm, by, best = m, y, m - sum / #at
        end
        far = math.max(far, best)
        fits += 1
        if fits % 2 == 0 then
            WAIT(0) -- this is a lot of arithmetic for one frame
        end
        return { bm - bx / 2 - by / 2, bm + bx / 2 - by / 2, bm - bx / 2 + by / 2, bm + bx / 2 + by / 2 }
    end
    -- With the real shape, tiles next to each other keep the corners they share, so the sticker is one sheet without
    -- steps. A tile that lies across the outside of a fold would cut into it: its corners move out just enough.
    if exact and fine then
        local out: { { number } } = {}
        for i = 1, z.c + 1 do
            out[i] = table.create(z.r + 1, 0)
        end
        -- A flat tile can't twist. Where one corner drops off a ridge, it is pulled level with the other three, as vinyl
        -- would be.
        local lifted: { [number]: number } = {}
        local function lift(i: number, j: number, by: number)
            local k = i * 100 + j
            local more = math.min(by, 0.012 - (lifted[k] or 0)) -- not further than this in all
            if more > 0 then
                lifted[k] = (lifted[k] or 0) + more
                grid[i][j] = (grid[i][j] or 0) + more
            end
        end
        for _ = 1, 8 do
            local most = 0
            for i = 1, z.c do
                for j = 1, z.r do
                    local a, b, c, d = grid[i][j] or 0, grid[i + 1][j] or 0, grid[i][j + 1] or 0, grid[i + 1][j + 1] or 0
                    local twist = a + d - b - c
                    if math.abs(twist) > 0.0015 then
                        most = math.max(most, math.abs(twist))
                        if twist > 0 then
                            if b < c then
                                lift(i + 1, j, twist)
                            else
                                lift(i, j + 1, twist)
                            end
                        elseif a < d then
                            lift(i, j, -twist)
                        else
                            lift(i + 1, j + 1, -twist)
                        end
                    end
                end
            end
            if most == 0 then
                break
            end
        end
        for i = 1, z.c do
            for j = 1, z.r do
                local a, b, c, d = grid[i][j] or 0, grid[i + 1][j] or 0, grid[i][j + 1] or 0, grid[i + 1][j + 1] or 0
                local cut = 0
                for _, x in ipairs(if it.s <= 2 then { 0.15, 0.85 } else { 0.03, 0.2, 0.4, 0.6, 0.8, 0.97 }) do
                    for y = 0.1, 0.95, 0.1 do
                        local got = height(xs[i] + (xs[i + 1] - xs[i]) * x, ys[j] + (ys[j + 1] - ys[j]) * y)
                        local flat = (a + b + c + d) / 4 + (b + d - a - c) / 2 * (x - 0.5) + (c + d - a - b) / 2 * (y - 0.5)
                        if got and math.abs(got - flat) < 0.06 then
                            cut = math.max(cut, got - flat)
                            far = math.max(far, math.abs(got - flat))
                        end
                    end
                end
                local move = math.clamp(cut - GAP * 0.6, 0, 0.015) -- the sticker lies that much off the paint anyway
                for _, q in ipairs({ { i, j }, { i + 1, j }, { i, j + 1 }, { i + 1, j + 1 } }) do
                    out[q[1]][q[2]] = math.max(out[q[1]][q[2]], move)
                end
                if j % 3 == 0 then
                    WAIT(0)
                end
            end
            WAIT(0)
        end
        for i = 1, z.c + 1 do
            for j = 1, z.r + 1 do
                grid[i][j] = (grid[i][j] or 0) + out[i][j]
            end
        end
    end
    if fine and s.real then -- for the log: how the body goes up and down under the sticker, in mm, every 2 cm
        local shape: { string } = {}
        for i = 15, -15, -1 do
            local h = height(-wide * 0.3, i * 0.02)
            table.insert(shape, if h then string.format("%.0f", h * 1000) else "-")
        end
        vise.log("[Decals] body shape, top to bottom: " .. table.concat(shape, " "))
    end
    local out: { Tile } = {}
    for _, t in ipairs(z.t) do
        local i, j = t % z.c + 1, z.r - t // z.c -- the first row of tiles is the top one
        local h = fit(i, j)
        local a, b, c, d = corner(i, j), corner(i + 1, j), corner(i, j + 1), corner(i + 1, j + 1)
        a, b, c, d = add(a, s.n, h[1] - (grid[i][j] or 0)), add(b, s.n, h[2] - (grid[i + 1][j] or 0)), add(c, s.n, h[3] - (grid[i][j + 1] or 0)), add(d, s.n, h[4] - (grid[i + 1][j + 1] or 0))
        local right = unit(add(add(add(b, d, 1), a, -1), c, -1))
        local n = unit(cross(right, add(add(add(c, d, 1), a, -1), b, -1)))
        local middle = add(add(add(a, b, 1), c, 1), d, 1)
        table.insert(out, {
            model = it.m .. "_" .. z.w .. "_" .. t, p = add({ middle[1] / 4, middle[2] / 4, middle[3] / 4 }, n, GAP),
            x = right, y = { -n[1], -n[2], -n[3] }, z = cross(n, right),
        })
    end
    return out, s.real
end

-- One of the game's own sticker props, laid flat as it is.
local function lay_prop(veh: string, it: Item): ({ Tile }, boolean)
    local low, high = model_box(vise.mm3_64(it.m))
    local size: V3 = if low and high then { high[1] - low[1], high[2] - low[2], high[3] - low[3] } else { 0.6, 0, 0.15 }
    -- which way the prop is thin
    local thin = if size[3] < size[1] and size[3] < size[2] then 3 elseif size[1] < size[2] then 1 else 2
    local s = find_spot(veh, it, if thin == 1 then size[2] else size[1], if thin == 3 then size[2] else size[3])
    local right, up, n, p = s.right, s.up, s.n, add(s.c, s.n, GAP)
    if thin == 3 then
        return { { model = it.m, p = p, x = right, y = up, z = n } }, s.real
    elseif thin == 1 then
        return { { model = it.m, p = p, x = { -n[1], -n[2], -n[3] }, y = { -right[1], -right[2], -right[3] }, z = up } }, s.real
    end
    return { { model = it.m, p = p, x = right, y = { -n[1], -n[2], -n[3] }, z = up } }, s.real
end

-- ---------------------------------------------------------------------------
-- Stickers: flat props fixed to the car
-- ---------------------------------------------------------------------------
local function exists(e: string?): boolean
    if not e or not vise.native.handle_valid(e) then
        return false
    end
    local ok, yes = pcall(vise.native.call, "ENTITY::DOES_ENTITY_EXIST", "h->b", e)
    return ok and yes == true
end

local bare: { [string]: boolean } = {} -- pieces that stay hidden: there is no body behind them
local function delete(props: { string }?)
    for _, e in ipairs(props or {}) do
        bare[e] = nil :: any
        if exists(e) then
            pcall(vise.native.call, "ENTITY::DETACH_ENTITY", "h,b,b->", e, false, false)
            pcall(vise.native.call, "OBJECT::DELETE_OBJECT", "buf->", buffer.fromstring(e))
        end
    end
end

local function whole(it: Item): boolean
    local props = it.h
    if not props or #props == 0 then
        return false
    end
    for _, e in ipairs(props) do
        if not exists(e) then
            return false
        end
    end
    return true
end

local function attach(veh: string, e: string, bone: number, p: V3, r: V3)
    pcall(vise.native.call, "ENTITY::ATTACH_ENTITY_TO_ENTITY", "h,h,i32,v3,v3,b,b,b,b,i32->", e, veh, bone,
        p[1], p[2], p[3], r[1], r[2], r[3], false, false, false, false, 2)
end

-- Doors, hood and trunk shut? nil when the game doesn't say.
local function all_shut(veh: string): boolean?
    local heard = false
    for door = 0, 5 do
        local ok, open = pcall(vise.native.call, "VEHICLE::GET_VEHICLE_DOOR_ANGLE_RATIO", "h,i32->f32", veh, door)
        if ok and type(open) == "number" and open == open then
            heard = true
            if open > 0.02 then
                return false
            end
        end
    end
    return if heard then true else nil
end

-- The hinge of one part that opens. Its own directions are measured by pinning a prop to it for a moment.
-- way: which side of the car it has to be on, or 0.
local function hinge(c: Car, name: string, e: string, way: number): Panel?
    local hash = vise.joaat(name)
    local ok, bone = pcall(vise.native.call, "ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME", "h,i32->i32", c.veh, if hash >= 0x80000000 then hash - 0x100000000 else hash)
    if not ok or type(bone) ~= "number" or bone <= 0 then
        return nil
    end
    local got, x, y, z = pcall(vise.native.call, "ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE", "h,i32->v3", c.veh, bone)
    local at = if got and type(x) == "number" then on_car(c.veh, { x, y, z }) else nil
    if not at or (way ~= 0 and at[1] * way <= 0.2) then
        return nil -- a door counts for the side of the car it is really on
    end
    attach(c.veh, e, bone, { 0, 0, 0 }, { 0, 0, 0 })
    WAIT(200)
    local cx, cy, cz = direction(c.veh, { 1, 0, 0 }), direction(c.veh, { 0, 1, 0 }), direction(c.veh, { 0, 0, 1 })
    local axes: { V3 } = {}
    for _, d in ipairs({ { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } }) do
        local w = direction(e, d)
        if w and cx and cy and cz then
            table.insert(axes, { dot(w, cx), dot(w, cy), dot(w, cz) })
        end
    end
    if #axes == 3 and math.abs(dot(axes[1], axes[2])) < 0.02 and dot(cross(axes[1], axes[2]), axes[3]) > 0.98 then
        return { bone = bone, at = at, x = axes[1], y = axes[2], z = axes[3] }
    end
    return nil
end
-- The part of the car that most of a piece lies on, or nil for the body itself. Goes by the real outline of the doors.
local function part_of(c: Car, maps: any, t: Tile, e: string, may_measure: boolean): Panel?
    local PARTS: { { string } } = {
        { "door_dside_f", "door_pside_f" }, { "door_dside_m", "door_pside_m" }, { "door_dside_r", "door_pside_r" },
        { "bonnet", "hood" }, { "boot", "tailgate", "trunk" },
    }
    local n: V3 = { -t.y[1], -t.y[2], -t.y[3] }
    local w, h = (t.w or 0) * 0.3, (t.h or 0) * 0.3
    local votes: { [number]: number } = {}
    local best, most = 0, 0
    for _, q in ipairs({ { 0, 0 }, { -w, -h }, { w, -h }, { -w, h }, { w, h } }) do
        local k = part_at(maps, add(add(t.p, t.x, q[1]), t.z, q[2]), n)
        k = if k == 9 then 0 else k
        votes[k] = (votes[k] or 0) + (if q[1] == 0 and q[2] == 0 then 1.5 else 1)
        if votes[k] > most then
            best, most = k, votes[k]
        end
    end
    if best == 0 then
        return nil
    end
    local way = if best <= 3 then (if t.p[1] < 0 then -1 else 1) else 0
    local key = best .. ":" .. way
    local known = c.parts or {}
    c.parts = known
    if known[key] == nil and may_measure then
        local found: Panel | false = false
        for _, name in ipairs(PARTS[best]) do
            local got = hinge(c, name, e, way)
            if got then
                found = got
                vise.log(string.format("[Decals] %s #%d at %.2f %.2f %.2f", name, got.bone, got.at[1], got.at[2], got.at[3]))
                break
            end
        end
        known[key] = found
    end
    return if known[key] then known[key] :: Panel else nil
end

-- The panels of a car that open, for one side. Each bone's own directions are measured by pinning a prop to it for a
-- moment, with everything shut.
local function panels_for(c: Car, side: number, e: string): { Panel }
    local known = c.panels[side]
    if known then
        return known
    end
    local out: { Panel } = {}
    local said: { string } = {}
    for _, group in ipairs(PANELS) do
        for _, name in ipairs(if table.find(group.sides, side) then group.names else {}) do
            local got = hinge(c, name, e, if side <= 2 then SIDES[side].n[1] else 0)
            if got then
                table.insert(out, got)
                table.insert(said, string.format("%s #%d at %.2f %.2f %.2f", name, got.bone, got.at[1], got.at[2], got.at[3]))
            end
        end
    end
    table.sort(out, function(a, b) return a.at[2] > b.at[2] end) -- front to back
    c.panels[side] = out
    vise.log("[Decals] " .. SIDES[side].name .. ": " .. (if #said > 0 then table.concat(said, ", ") else "nothing that opens was found"))
    return out
end

-- The panel a place on the car belongs to, or nil for the body itself.
local function panel_at(c: Car, side: number, p: V3): Panel?
    local list = c.panels[side]
    if not list or #list == 0 then
        return nil
    elseif side == 3 then
        return if p[2] > list[1].at[2] - 0.05 then list[1] else nil -- the hood opens at its back edge
    elseif side == 5 then
        return if math.abs(p[1]) < 0.85 then list[1] else nil
    end
    -- A door hangs at its front edge and reaches back to the next one. The last one is as long as the one before it,
    -- or 1.2 m, but stops at the back wheel.
    for i, d in ipairs(list) do
        local after = list[i + 1]
        local back = if after then after.at[2] + 0.03 elseif i > 1 then d.at[2] - (list[i - 1].at[2] - d.at[2]) * 1.02 else d.at[2] - 1.2
        if not after then
            local ok, wheel = pcall(vise.native.call, "ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME", "h,i32->i32", c.veh, WHEEL)
            if ok and type(wheel) == "number" and wheel > 0 then
                local got, x, y, z = pcall(vise.native.call, "ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE", "h,i32->v3", c.veh, wheel)
                local at = if got and type(x) == "number" then on_car(c.veh, { x, y, z }) else nil
                if at and at[2] < d.at[2] - 0.5 then
                    back = math.max(back, at[2] + 0.3)
                end
            end
        end
        if p[2] <= d.at[2] + 0.03 and p[2] > back then
            return if p[3] > d.at[3] - 0.7 then d else nil
        end
    end
    return nil
end

-- Makes the props of a sticker, all at once. The game gives no handles back, so they are looked for where they were
-- asked to appear. Nothing is left behind when one of them fails.
-- What a remembered layout was made for. It starts with d when the car's real shape wasn't known or used, so that it
-- is made again once it is.
local function shape_of(veh: string, it: Item): string
    local k, z = STICKERS[kind_of(it.m)], size_of(it)
    return string.format((if not known_shape(veh, it.s) then "d" elseif not shape_of_car[veh].parts then "s" elseif shape_of_car[veh].parts.edge then "e" .. (if z and z.k then z.k else 1) .. "x" else "p") .. "%d:%d:%d:%.3f", it.w, if z then #z.t else 1, if z then z.c else 1, if k and k.aspect then k.aspect else 1)
end

-- Where every piece goes, 7 numbers each, when that is remembered and the picture still has the same shape.
local function layout(veh: string, it: Item, count: number): { number }?
    local head, rest = string.match(it.l or "", "^([^|]*)|(.*)$")
    local v: { number } = {}
    for n in string.gmatch(rest or "", "%-?%d+") do
        table.insert(v, tonumber(n) :: number)
    end
    if head ~= shape_of(veh, it) or #v ~= count * 7 then
        it.l = nil
        return nil
    end
    return v
end
local function set_bare(e: string, hide: boolean)
    if (bare[e] == true) ~= hide then
        bare[e] = if hide then true else nil :: any
        pcall(vise.native.call, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", e, not hide)
    end
end
local HIDDEN = -9 -- instead of a bone
local function set_piece(veh: string, e: string, v: { number }, i: number)
    local o = (i - 1) * 7
    set_bare(e, v[o + 1] == HIDDEN)
    if v[o + 1] == HIDDEN then
        attach(veh, e, -1, { 0, 0, 0 }, { 0, 0, 0 })
        return
    end
    attach(veh, e, v[o + 1], { v[o + 2] / 1e4, v[o + 3] / 1e4, v[o + 4] / 1e4 }, { v[o + 5] / 1e4, v[o + 6] / 1e4, v[o + 7] / 1e4 })
end

-- Is a loading or black screen up?
function Set.unseen(): boolean
    for _, name in ipairs({ "CAMERA::IS_SCREEN_FADED_OUT", "DLC::GET_IS_LOADING_SCREEN_ACTIVE" }) do
        local ok, up = pcall(vise.native.call, name, "->b")
        if ok and up == true then
            return true
        end
    end
    return false
end

-- only: the names of just some of its pieces.
local function make(veh: string, it: Item, only: { string }?): { string }?
    if not only then
        it.f = wants_flat(it)
        local z = size_of(it)
        if it.e and not (gentle and z and layout(veh, it, #z.t + #it.e)) then
            it.e = nil -- the edge isn't known here yet
        end
    end
    local names = only or models_of(it)
    local v = if gentle then layout(veh, it, #names) else nil
    local at = world(veh, { 0, 0, 4 })
    if not at then
        return nil
    end
    local hashes: { any } = {}
    for i, name in ipairs(names) do
        hashes[i] = vise.mm3_64(name)
        local asked, known = pcall(vise.native.call, "STREAMING::IS_MODEL_VALID", "u64->b", hashes[i])
        if asked and known == false then
            vise.log("[Decals] not known to the game: " .. name)
            say("The game doesn't know " .. name_of(it) .. (if it.w > 0 then ". Close the game, open Vice Wraps.exe, then start again" else ""))
            return nil
        end
    end
    local props: { [number]: string } = {}
    -- Finding a new piece makes the game look through all its objects, which is slow: so only when its model is there, and
    -- just as many in a frame as fit in a few milliseconds.
    local function grab(i: number, both: boolean): boolean
        for _, mission in ipairs({ Set.mission ~= false, Set.mission == false }) do
            local got, h = pcall(vise.native.call, "OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", "v3,f32,u64,u64,b->h", at[1], at[2], at[3], 0.5, hashes[i], 0, mission)
            if got and exists(h) then
                Set.mission = mission
                pcall(vise.native.call, "ENTITY::SET_ENTITY_COLLISION", "h,b,b,b->", h, false, false, false)
                props[i] = h
                return true
            end
            if Set.mission ~= nil and not both then
                break
            end
        end
        return false
    end
    local function collect(from: number, to: number): number -- how many didn't come
        local since, k = clock, from
        while true do
            local left, looked, begun, next_one = 0, 0, vise.perf.now_ms(), nil :: number?
            local late = clock - since > 1.5
            at = world(veh, { 0, 0, 4 }) or at -- the car may roll
            for _ = from, to do
                if hashes[k] and not props[k] then
                    if looked > 0 and vise.perf.now_ms() - begun > 4 then
                        next_one = next_one or k
                        left += 1
                    else
                        local ok, there = pcall(vise.native.call, "STREAMING::HAS_MODEL_LOADED", "u64->b", hashes[k])
                        local ready = late or not ok or there ~= false
                        looked += if ready then 1 else 0
                        if not ready or not grab(k, late) then
                            left += 1
                        else
                            since = clock
                            if v then
                                set_piece(veh, props[k], v, k)
                            elseif gentle then -- kept inside the car until all are there and it is measured
                                attach(veh, props[k], -1, { 0, 0, 0 }, { 0, 0, 0 })
                            end
                        end
                    end
                end
                k = if k >= to then from else k + 1
            end
            if left == 0 or clock - since > 4 then
                return left
            end
            k = next_one or from
            WAIT(if looked > 0 then 0 else 25)
        end
    end
    local from = 1
    for i = 1, #names do
        if gentle then
            at = world(veh, { 0, 0, 4 }) or at
        end
        local begun = vise.perf.now_ms()
        local ok, taken = pcall(vise.native.call, "VISE::_CREATE_OBJECT", "u64,v3,b->i32", hashes[i], at[1], at[2], at[3], false)
        if not ok or taken ~= 1 then
            hashes[i] = false
        end
        -- Asking the game for one piece can take 30 ms. So never two in a frame, and a pause after each so the game runs on;
        -- behind a loading or black screen nobody sees it, so there without the pause.
        if gentle and not Set.unseen() then
            WAIT(math.floor(math.clamp((vise.perf.now_ms() - begun) * 3.5, 20, 150)))
        else
            WAIT(0)
        end
        if gentle and (i - from + 1 >= 6 or i == #names) then
            collect(from, i)
            from = i + 1
        end
    end
    WAIT(0)
    if not gentle then
        collect(1, #names)
    end
    local out: { string } = {}
    for i = 1, #names do
        if props[i] then
            table.insert(out, props[i])
        end
    end
    if #out < #names then
        delete(out)
        vise.log(string.format("[Decals] %d of %d pieces appeared", #out, #names))
        say(name_of(it) .. " didn't appear completely. Try again")
        return nil
    end
    return out
end

local checked = false
-- Puts a sticker where it belongs. False when a door is open: the body can't be measured then.
-- Puts a sticker back exactly where it was. False when that isn't known.
local function put_back(c: Car, it: Item): boolean
    local props = it.h
    local v = if props then layout(c.veh, it, #props) else nil
    if not props or not v then
        return false
    end
    for i, e in ipairs(props) do
        set_piece(c.veh, e, v, i)
    end
    return true
end

local function aim_at(veh: string)
    local got, me = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    aim, skip = veh, if got and Vehicle.current_vehicle() == nil and exists(me) then me else string.rep("\0", 16)
end

-- A parked car that just appeared can't be touched yet: lines go through it, and stickers would end up beside it.
local function solid(c: Car): boolean
    aim_at(c.veh)
    for _, it in ipairs(c.list) do
        if (not it.l or string.match(it.l, "^[^|]*") ~= shape_of(c.veh, it)) and not whole(it) and not find_spot(c.veh, it, 0.6, 0.2).real then
            return false
        end
    end
    return true
end

local function pose(c: Car, it: Item, anyway: boolean?, rough: boolean?): boolean
    local props = it.h
    if not props or not props[1] then
        return true
    elseif all_shut(c.veh) == false and not anyway then
        status = "Shut the doors, hood and trunk to move decals"
        return false
    end
    aim_at(c.veh)
    known_shape(c.veh, it.s)
    local maps = if EXACT and shape_of_car[c.veh] and shape_of_car[c.veh].parts then shape_of_car[c.veh] else nil
    if not anyway and not maps then
        panels_for(c, it.s, props[1])
    end
    local k, z = STICKERS[kind_of(it.m)], size_of(it)
    local tiles, real
    far, turned_most = 0, 0
    if k and z then
        tiles, real = lay_tiles(c.veh, it, k, z, not rough)
    else
        tiles, real = lay_prop(c.veh, it)
    end
    -- the short pieces along the edge are new each time
    for i = #props, #tiles + 1, -1 do
        delete({ props[i] })
        props[i] = nil
    end
    it.e = nil
    local moving, shown = 0, 0
    local short: { { any } } = {}
    local places: { string } = {}
    local function stick(i: number, bone: number, at: V3, turn: V3)
        attach(c.veh, props[i], bone, at, turn)
        table.insert(places, string.format("%d %d %d %d %d %d %d", bone, at[1] * 1e4, at[2] * 1e4, at[3] * 1e4, turn[1] * 1e4, turn[2] * 1e4, turn[3] * 1e4))
    end
    local function place(i: number, t: Tile, on: Panel?)
        set_bare(props[i], t.bare == true)
        shown += if t.bare then 0 else 1
        if t.bare then
            attach(c.veh, props[i], -1, { 0, 0, 0 }, { 0, 0, 0 })
            table.insert(places, HIDDEN .. " 0 0 0 0 0 0")
        elseif on then
            moving += 1
            local d = add(t.p, on.at, -1)
            local function own_way(v: V3): V3
                return { dot(v, on.x), dot(v, on.y), dot(v, on.z) }
            end
            stick(i, on.bone, own_way(d), angles(own_way(t.x), own_way(t.y), own_way(t.z)))
        else
            stick(i, -1, t.p, angles(t.x, t.y, t.z))
        end
    end
    for i, t in ipairs(tiles) do
        local on = if maps then part_of(c, maps, t, props[1], not anyway) else panel_at(c, it.s, t.p)
        place(i, t, on)
        for _, e in ipairs(t.cut or {}) do
            table.insert(short, { t, on, e, z and z.t[i] })
        end
    end
    if #short > 0 and z and z.k then
        local names: { string }, which: { number } = {}, {}
        for _, q in ipairs(short) do
            table.insert(which, q[4] * z.k + q[3])
            table.insert(names, it.m .. "_" .. z.w .. "_" .. which[#which] .. "s")
        end
        local more = make(c.veh, it, names)
        if more and it.h == props then
            local first = #props
            for i, e in ipairs(more) do
                props[first + i] = e
            end
            for i, q in ipairs(short) do
                local t: Tile, wide = q[1], (q[1].w or 0) / z.k
                place(first + i, { model = names[i], p = add(t.p, t.x, (q[3] + 0.5) * wide - (t.w or 0) / 2), x = t.x, y = t.y, z = t.z }, q[2])
            end
            it.e = which
            if unseen[props] then
                for _, e in ipairs(more) do
                    pcall(vise.native.call, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", e, false)
                end
            end
        elseif more then
            delete(more)
        end
    end
    -- remembered as it is now, so that it goes back the same way without measuring the car again
    it.l = if real and not anyway and not rough and #places == #props then shape_of(c.veh, it) .. "|" .. table.concat(places, " ") else nil
    if real and not rough and k and z then
        vise.log(string.format("[Decals] %s, %d in, %s: worst piece %.1f mm off, turned %.1f degrees at most%s", k.name, z.w, SIDES[it.s].name, (far + GAP) * 1000, math.deg(turned_most), if known_shape(c.veh, it.s) then ", by the real shape" else ""))
    end
    status = if not real or shown == 0 then "There's no car body here: move it back" elseif moving >= shown then "On the paint, moves with the door"
        elseif moving > 0 then "On the paint, partly on a door" else "On the paint"
    if it.s >= 3 and moving > 0 then
        status = "On the paint, moves with the " .. (if it.s == 3 then "hood" else "back")
    end
    if not checked and tiles[1] then
        checked = true -- once: did the first piece end up where it was meant to?
        WAIT(200)
        local at = world(props[1], { 0, 0, 0 })
        local got = if at then on_car(c.veh, at) else nil
        if got then
            local p = tiles[1].p
            vise.log(string.format("[Decals] check: %d pieces, %d on something that opens; first meant %.3f %.3f %.3f, got %.3f %.3f %.3f",
                #tiles, moving, p[1], p[2], p[3], got[1], got[2], got[3]))
        end
    end
    return true
end

-- ---------------------------------------------------------------------------
-- Remembering cars
-- ---------------------------------------------------------------------------
-- Blinks a sticker, so that you see which one the menu works on.
function Set.flash()
    local it = current()
    if it and it.h then
        Set.end_flash()
        Set.blink, Set.since, Set.off = it.h, clock, false
    end
end
function Set.end_flash()
    if Set.blink and Set.off then
        Set.show(Set.blink, true)
    end
    Set.blink = nil
end
function Set.show(props: { string }, on: boolean)
    Set.off = not on
    for _, e in ipairs(props) do
        if not bare[e] then
            pcall(vise.native.call, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", e, on and not unseen[props])
        end
    end
end
function Set.run_flash() -- three times in about a second
    local props = Set.blink
    if not props then
        return
    end
    local there = false
    for _, c in pairs(cars) do
        for _, it in ipairs(c.list) do
            there = there or it.h == props
        end
    end
    if not there then
        Set.blink = nil -- taken off, or made anew
        return
    end
    local n = math.floor((clock - Set.since) / 0.14)
    local on = n >= 6 or n % 2 == 1
    if on == Set.off then
        Set.show(props, on)
    end
    if n >= 6 then
        Set.blink = nil
    end
end

local function round(v: number): number
    return math.floor(v * 10000 + 0.5) / 10000
end
local function save(c: Car)
    if not c.key then
        return
    end
    local all = vise.storage.get("cars")
    local records: { any } = if type(all) == "table" then all else {}
    for i = #records, 1, -1 do
        if type(records[i]) ~= "table" or records[i].key == c.key then
            table.remove(records, i)
        end
    end
    if #c.list > 0 then
        local list = {}
        for _, it in ipairs(c.list) do
            table.insert(list, { m = it.m, w = it.w, s = it.s, a = round(it.a), u = round(it.u), t = round(it.t), l = it.l, e = if it.l and it.e and #it.e > 0 then table.concat(it.e, " ") else nil })
        end
        table.insert(records, { key = c.key, list = list })
    end
    while #records > MOST_CARS do
        table.remove(records, 1)
    end
    local done = vise.storage.set("cars", records)
    for i = 1, #records - 1 do -- full: the oldest cars have to be measured again
        if done then
            break
        end
        for _, v in ipairs(if type(records[i].list) == "table" then records[i].list else {}) do
            v.l, v.e = nil, nil
        end
        done = vise.storage.set("cars", records)
    end
    while not done and #records > 1 do -- full: forget the car that was changed longest ago
        table.remove(records, 1)
        done = vise.storage.set("cars", records)
    end
    if not done then
        say("Couldn't save this car's decals")
    end
end

function Set.read(list: any): { Item } -- stickers from storage; what can't be right is left out
    local out: { Item } = {}
    local made_any = false -- the list of the player's own pictures is there
    for _, k in ipairs(STICKERS) do
        made_any = made_any or string.sub(k.model, 1, 4) == "vst_"
    end
    for _, v in ipairs(list) do
        -- 1.0 kept three angles; the first is the spin
        local t = if type(v) ~= "table" then nil elseif type(v.t) == "table" then v.t[1] else v.t
        if type(t) == "number" and type(v.m) == "string" and type(v.w) == "number" and SIDES[v.s] and type(v.a) == "number" and type(v.u) == "number"
            and #out < MOST then
            local it: Item = { m = v.m, w = v.w, s = v.s, a = v.a, u = v.u, t = t, l = if type(v.l) == "string" then v.l else nil }
            if it.l and type(v.e) == "string" then
                it.e = {}
                for n in string.gmatch(v.e, "%d+") do
                    table.insert(it.e :: { number }, tonumber(n) :: number)
                end
            end
            if OLD_NAMES[it.m] then
                for _, k in ipairs(STICKERS) do
                    if k.name == OLD_NAMES[it.m] then
                        it.m = k.model
                    end
                end
            end
            local k = STICKERS[kind_of(it.m)]
            if k and k.sizes and not size_of(it) then -- the size nearest to one that is gone
                local best = k.sizes[1]
                for _, z in ipairs(k.sizes) do
                    if math.abs(z.w - it.w) < math.abs(best.w - it.w) then
                        best = z
                    end
                end
                it.w = best.w
            end
            if k or not made_any then -- without its picture there's nothing to show
                table.insert(out, it)
            end
        end
    end
    return out
end
local function load_list(key: string): { Item }
    local all = vise.storage.get("cars")
    for _, rec in ipairs(if type(all) == "table" then all else {}) do
        if type(rec) == "table" and rec.key == key and type(rec.list) == "table" then
            return Set.read(rec.list)
        end
    end
    return {}
end

function Set.plain(list: { Item }): { any }
    local out = {}
    for _, it in ipairs(list) do
        table.insert(out, { m = it.m, w = it.w, s = it.s, a = round(it.a), u = round(it.u), t = round(it.t) })
    end
    return out
end
function Set.save(): boolean
    return vise.storage.set("setups", Set.list) == true
end
function Set.load()
    local kept: any = vise.storage.get("setups")
    for _, one in ipairs(if type(kept) == "table" then kept else {}) do
        if type(one) == "table" and type(one.name) == "string" and type(one.list) == "table" and #one.list > 0 and #Set.list < Set.MOST then
            table.insert(Set.list, { name = one.name, list = one.list })
        end
    end
end
function Set.worn(one: any): boolean -- this car has exactly these stickers
    if not car or #car.list ~= #one.list then
        return false
    end
    for i, v in ipairs(one.list) do
        local it = car.list[i]
        if it.m ~= v.m or it.w ~= v.w or it.s ~= v.s or math.abs(it.a - v.a) + math.abs(it.u - v.u) + math.abs(it.t - v.t) > 0.0002 then
            return false
        end
    end
    return true
end
-- What the buttons of a setup do. Putting one on is a job, because it needs the game.
function Set.press(i: number, p: string)
    local one = Set.list[i]
    if p == "keep" or p == "again" then
        if not car or #car.list == 0 then
            say("Put a decal on this car first")
            return
        end
        if p == "keep" then
            local name, n = "", 0
            repeat
                n += 1
                name = "Setup " .. n
                local taken = false
                for _, other in ipairs(Set.list) do
                    taken = taken or other.name == name
                end
            until not taken
            one = { name = name, list = Set.plain(car.list) }
            table.insert(Set.list, one)
        else
            one.list = Set.plain(car.list)
        end
        if Set.save() then
            say(if p == "keep" then "Saved as " .. one.name .. ". The pencil renames it" else one.name .. " has this car's decals now")
        else
            if p == "keep" then
                table.remove(Set.list)
            end
            say("Couldn't save the setup")
        end
    elseif p == "drop" and one then
        table.remove(Set.list, i)
        Set.save()
        say("Deleted " .. one.name)
    end
end
local function handle_hex(veh: string): string
    local out: { string } = {}
    for half = 0, 1 do
        for i = 8, 1, -1 do
            table.insert(out, string.format("%02X", string.byte(veh, half * 8 + i)))
        end
        if half == 0 then
            table.insert(out, " ")
        end
    end
    return table.concat(out)
end

-- The car's model and plate, or nil when it has no plate that can be read.
local function car_key(veh: string): string?
    local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
    plate_for, plate_text = handle_hex(veh), nil
    for try = 1, 8 do -- a car that just appeared may not have its plate yet
        plate_text = nil
        vise.events.emit("wtints:request", "plate " .. (plate_for :: string))
        for _ = 1, 10 do
            WAIT(50)
            if plate_text then
                break
            end
        end
        if plate_text and plate_text ~= "" then
            return if ok then tostring(model) .. ":" .. plate_text else nil
        elseif not plate_text and try >= 2 then
            break -- an older plugin that doesn't know the question
        end
    end
    return nil
end

-- Puts back what is missing. Waits for the doors: the body can only be measured when they are shut.
-- Right after loading, the game still has a lot to load itself. Stickers wait until it runs evenly.
local function settled(): boolean
    local since = clock - (born or clock)
    return since > 45 or (since > 12 and clock - rough_at > 3)
end

local function show_all(c: Car)
    if not settled() then
        c.waiting = clock
        return
    end
    local since = c.waiting or clock
    c.waiting = since
    local late = clock - since > 25 and all_shut(c.veh) == false
    if all_shut(c.veh) == false and not late then
        return
    end
    if clock - since < 90 and not solid(c) then
        return
    end
    c.waiting = nil
    gentle, worst = true, 0
    local on, measured, began, before = 0, false, clock, usual
    for _, it in ipairs(table.clone(c.list)) do
        if not whole(it) and exists(c.veh) then
            delete(it.h)
            it.h = make(c.veh, it)
            if it.h then
                if not put_back(c, it) then
                    pose(c, it, late)
                    measured = measured or it.l ~= nil
                end
            end
        end
        if it.h then
            on += 1
        end
    end
    gentle = false
    if measured then
        save(c)
    end
    if on > 0 then
        vise.log(string.format("[Decals] put back in %.1f s, %.0f s after the game started; a frame took %.0f ms before, %.0f ms now, %.0f ms at worst%s",
            clock - began, began - (born or 0), before * 1000, usual * 1000, worst * 1000, if measured then ", car measured" else ""))
        say(string.format("%d decal%s on this car", on, if on == 1 then "" else "s"))
    end
end

local function save_now()
    if save_at and car then
        save_at = nil
        save(car)
    end
end

local function meet(veh: string, key: string?): Car
    local c: Car = { veh = veh, key = key, list = if key then load_list(key) else {}, panels = {} }
    cars[veh] = c
    vise.log("[Decals] car " .. (key or "without a readable plate") .. ", " .. #c.list .. " saved")
    return c
end

-- Whether the game took pieces away. All of them at once would hold up a frame, so each frame looks at a few.
function Set.sweep()
    local queue = Set.queue
    if not queue or not queue[Set.turn] then
        if clock - (Set.swept or -9) < 1 then
            return -- once a second is enough
        end
        Set.swept = clock
        queue, Set.turn, Set.piece = {}, 1, 1
        for _, c in pairs(cars) do
            for _, it in ipairs(c.list) do
                if it.h ~= nil then
                    table.insert(queue, { c = c, it = it, h = it.h })
                end
            end
        end
        Set.queue = queue
    end
    for _ = 1, 8 do
        local one = queue[Set.turn]
        if not one then
            return
        end
        local e = one.h[Set.piece]
        if one.it.h == one.h and cars[one.c.veh] == one.c and (e or Set.piece == 1) then
            if exists(e) then
                Set.piece += 1
                continue
            end
            Set.broken = one.c
        end
        Set.turn, Set.piece = Set.turn + 1, 1
    end
end

local function place_of(e: string): V3?
    return world(e, { 0, 0, 0 })
end
local function apart(a: V3?, b: V3?): number
    if not a or not b then
        return math.huge
    end
    local d = add(a, b, -1)
    return math.sqrt(dot(d, d))
end

-- The cars around you, as the game lists them: a record with their number at +0x10 and their handles from +0x28.
local function cars_around(ped: string): { string }
    local out: { string } = {}
    local slot = buffer.create(64)
    if not pcall(vise.native.call, "PED::GET_PED_NEARBY_VEHICLES", "h,buf->", ped, slot) then
        return out
    end
    local at = buffer.readu32(slot, 0) + buffer.readu32(slot, 4) * 4294967296
    local head = if at >= 0x10000 then vise.memory.read(at, 0x28) else nil
    local count = if head then buffer.readu32(head, 0x10) else 0
    if not head or count < 1 or count > 512 or buffer.readu32(head, 0x14) ~= 0 then
        return out
    end
    count = math.min(count, 200)
    local list = vise.memory.read(at + 0x28, count * 16)
    for i = 0, if list then count - 1 else -1 do
        local h = buffer.readstring(list :: buffer, i * 16, 16)
        if vise.native.handle_valid(h) and not string.find(h, "\255\255\255\255", 1, true) then
            table.insert(out, h)
        end
    end
    return out
end

-- Remembered cars get their stickers when you come near, without getting in.
local passed: { [string]: number } = {} -- cars looked at that aren't remembered, and when
local function look_around()
    local all = vise.storage.get("cars")
    local models: { [string]: boolean }, keys: { [string]: boolean } = {}, {}
    local any = false
    for _, rec in ipairs(if type(all) == "table" then all else {}) do
        if type(rec) == "table" and type(rec.key) == "string" then
            keys[rec.key], models[string.match(rec.key, "^[^:]+") or ""], any = true, true, true
        end
    end
    local ok, ped = pcall(vise.native.call, "PLAYER::PLAYER_PED_ID", "->h")
    if not any or not ok or not exists(ped) then
        return
    end
    local me = place_of(ped)
    for veh, c in pairs(cars) do -- far away: the props go, and come back when you do
        if c ~= car and #c.list > 0 and exists(veh) and apart(place_of(veh), me) > FAR then
            for _, it in ipairs(c.list) do
                delete(it.h)
            end
            cars[veh] = nil :: any
            shape_of_car[veh] = nil :: any
        end
    end
    for veh, when in pairs(passed) do
        if clock - when > 60 then
            passed[veh] = nil :: any
        end
    end
    for _, veh in ipairs(cars_around(ped)) do
        if not cars[veh] and not passed[veh] and exists(veh) then
            local good, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
            if good and models[tostring(model)] and apart(place_of(veh), me) < NEAR then
                local key = car_key(veh)
                if key and keys[key] then
                    show_all(meet(veh, key))
                    return -- one car at a time
                end
                passed[veh] = clock
            end
        end
    end
end

local function enter(veh: string)
    save_now()
    resize_at, moved_at = nil, nil
    local c = cars[veh]
    if not c then
        c = meet(veh, car_key(veh))
    end
    car = c
    known_shape(veh, 1) -- so the menu knows right away
    chosen = if #c.list > 0 then 1 else 0
    if OWN == 0 and #c.list == 0 then
        status = "To add your own pictures, open Vice Wraps.exe"
    elseif #c.list > 0 then
        status = "Putting this car's decals back"
        if c.waiting or not whole(c.list[1]) or not whole(c.list[#c.list]) then
            show_all(c)
        else
            say(string.format("%d decal%s on this car", #c.list, if #c.list == 1 then "" else "s"))
        end
    else
        status = if c.key then "No decals on this car yet" else "This car's plate can't be read: its decals won't be saved"
    end
end

-- Props of cars that are gone are deleted.
local function forget_gone()
    for veh, c in pairs(cars) do
        if not exists(veh) then
            if car == c then
                save_now()
            end
            for _, it in ipairs(c.list) do
                delete(it.h)
            end
            cars[veh] = nil :: any
            if car == c then
                car, chosen = nil, 0
            end
        end
    end
end

-- ---------------------------------------------------------------------------
-- What the buttons do
-- ---------------------------------------------------------------------------
local function put_on(c: Car, it: Item)
    if #c.list >= MOST then
        say("That's the most one car can have: " .. MOST)
        return
    end
    for _ = 1, MOST do -- not right on top of another one
        for _, other in ipairs(c.list) do
            if other.s == it.s and math.abs(other.a - it.a) < 0.15 and math.abs(other.u - it.u) < 0.1 then
                it.u -= 0.2
            end
        end
    end
    if all_shut(c.veh) == false then
        say("Shut the doors, hood and trunk first")
        return
    end
    say("Loading " .. name_of(it) .. "...")
    it.h = make(c.veh, it)
    if it.h then
        table.insert(c.list, it)
        chosen = #c.list
        pose(c, it)
        save_at = clock + 1
        say(name_of(it) .. " is on. " .. status)
    end
end

function Set.put(c: Car, one: any)
    if all_shut(c.veh) == false then
        say("Shut the doors, hood and trunk first")
        return
    end
    local new: { Item }, gone = Set.read(one.list), 0
    for n = #new, 1, -1 do
        if kind_of(new[n].m) == 0 then
            table.remove(new, n)
        end
    end
    gone = #one.list - #new
    if #new == 0 then
        say("The pictures of " .. one.name .. " aren't in the game anymore")
        return
    end
    say("Putting on " .. one.name .. "...")
    local old = c.list
    for _, it in ipairs(old) do
        delete(it.h)
        it.h = nil
    end
    c.list, chosen = {}, 0
    for _, it in ipairs(new) do
        it.h = make(c.veh, it)
        if it.h then
            table.insert(c.list, it)
            chosen = #c.list
            pose(c, it)
        end
    end
    if #c.list == 0 then
        c.list, chosen = old, #old -- they come back by themselves
        say("That didn't work. Try it again in a moment")
        return
    end
    gone = #one.list - #c.list
    save_at = clock + 1
    say(one.name .. " is on" .. (if gone > 0 then ", without " .. gone .. " that couldn't be loaded" else ""))
end

local function run_job(job: string, c: Car)
    local it = c.list[chosen]
    if string.sub(job, 1, 4) == "put " then
        local one = Set.list[tonumber(string.sub(job, 5)) or 0]
        if one then
            Set.put(c, one)
        end
    elseif job == "add" then
        local k = STICKERS[next_kind]
        put_on(c, { m = k.model, w = if k.sizes then next_wide else 0, s = if it then it.s else 1, a = 0, u = 0, t = 0 })
    elseif job == "copy" then
        if not it then
            say("Add a decal first")
        elseif it.s > 2 then
            say("Only for decals on the left or right side")
        else
            put_on(c, { m = it.m, w = it.w, s = 3 - it.s, a = it.a, u = it.u, t = -it.t })
        end
    elseif job == "reset" and it then
        it.a, it.u, it.t = 0, 0, 0
        pose(c, it)
        save_at = clock + 1
    elseif job == "remove" and it then
        delete(it.h)
        table.remove(c.list, chosen)
        chosen = math.min(chosen, #c.list)
        save(c)
        say("Removed " .. name_of(it))
    elseif job == "clear" and #c.list > 0 then
        if clock > clear_until then
            clear_until = clock + 4
            say("Click it again to remove all " .. #c.list)
            return
        end
        for _, one in ipairs(c.list) do
            delete(one.h)
        end
        c.list, chosen, clear_until = {}, 0, 0
        save(c)
        say("Removed all decals from this car")
    elseif job == "shape" then
        EXACT = not EXACT
        vise.storage.set("rough_shape", not EXACT)
        for _, one in ipairs(c.list) do
            if one.h then
                pose(c, one)
            end
        end
        save(c)
        say(if EXACT then "Decals follow the car's real bodywork" else "Decals follow the game's rough shape")
    end
end

-- Another picture or size for the chosen sticker: the new prop goes on before the old one comes off.
local function swap(c: Car)
    local it = c.list[chosen]
    if it then
        local h = make(c.veh, it)
        if h then
            delete(it.h)
            it.h = h
            save_at = clock + 1
            if not pose(c, it) then
                pose(c, it, true)
            end
        end
    end
end

-- ---------------------------------------------------------------------------
-- Menu
-- ---------------------------------------------------------------------------
type Row = {
    label: string,
    value: (() -> string)?, -- a choice, stepped through
    step: ((number) -> ())?,
    get: (() -> number)?, -- a number: slider and type-in box
    set: ((number) -> ())?,
    low: number?, high: number?, by: number?, unit: string?,
    field: string?, reach: number?, -- a length: which part of a sticker's place, and how far it goes in meters
    wide: number?, -- how wide something is, at most, in meters
    still: boolean?, -- a setting of the menu: nothing on the car has to move
    options: { string }?, -- side by side, one of them on
    which: (() -> number)?,
    pick: ((number) -> ())?,
}
local function cycle(now: number, by: number, count: number): number
    return (now - 1 + by) % count + 1
end

-- How the menu looks and works. Remembered as "menu"; everything in it can be changed on the Settings page.
local LOOKS = { "Slate", "Black", "Light" }
local PRESETS = { 335, 205, 172, 135, 45, 24, 355, 268 } -- hues, in degrees
local MENU_SIZES = { 80, 90, 100, 110, 125, 140, 160 }
-- Not here: VISE and its menu use Insert, F2, F4, F5, F7, F8 and F9.
local OPEN_KEYS: { [string]: string } = {
    HOME = "Home", END = "End", DELETE = "Delete", PAGEUP = "Page Up", PAGEDOWN = "Page Down", F3 = "F3", F6 = "F6", F11 = "F11",
    LBRACKET = "[", RBRACKET = "]", BACKSLASH = "\\", SEMICOLON = ";", APOSTROPHE = "'",
}
for d = 0, 9 do
    OPEN_KEYS["NUMPAD" .. d] = "Num " .. d
end
type Menu = { look: number, hue: number, gray: boolean, size: number, solid: number, inches: boolean, tips: boolean, key: string, x: number, y: number, v: number }
local function plain_menu(): Menu
    return { look = 1, hue = 335, gray = false, size = 100, solid = 96, inches = INCHES, tips = true, key = OPEN_KEY, x = -1, y = 60, v = 2 }
end
local menu: Menu = plain_menu()
do
    local kept: any = vise.storage.get("menu")
    if type(kept) == "table" then
        for name, usual_one in pairs(plain_menu() :: any) do
            if type(kept[name]) == type(usual_one) and kept[name] == kept[name] then
                (menu :: any)[name] = kept[name]
            end
        end
    end
    if type(kept) == "table" and kept.v ~= 2 and menu.hue == 205 then
        menu.hue = 335 -- up to 0.8 it came in blue; now in sunset
    end
    menu.v = 2
    menu.look = if LOOKS[menu.look] then menu.look else 1
    menu.hue, menu.size, menu.solid = math.clamp(menu.hue, 0, 360), math.clamp(menu.size, 80, 160), math.clamp(menu.solid, 40, 100)
    menu.key = if OPEN_KEYS[menu.key] then menu.key else OPEN_KEY
end
local menu_save_at: number? = nil
local function menu_changed()
    menu_save_at = clock + 0.7 -- not at every step of a slider
end
local function save_menu()
    menu_save_at = nil
    vise.storage.set("menu", menu)
end

-- The Window Tints menu looks the same: a change of the look in one goes to the other. They also tell each other
-- which key opens them, so that they never use the same one.
Set.other_key = "END"
local function tell(changed: boolean, ask: boolean?)
    vise.events.emit("carmenus:look", {
        from = "stickers", key = menu.key, changed = changed, ask = ask == true,
        look = menu.look, hue = menu.hue, gray = menu.gray, size = menu.size, solid = menu.solid,
    })
end
-- While a number or a new key is being typed here, the other menu leaves the keyboard alone.
local busy_until = 0.0
local function keep_keys()
    vise.events.emit("wtints:request", "type")
    vise.events.emit("carmenus:typing", "stickers")
end
vise.events.on("carmenus:typing", function(who: any)
    if who == "tints" then
        busy_until = clock + 0.5
    end
end)
local function look_changed()
    menu_changed()
    tell(true)
end
vise.events.on("carmenus:look", function(p: any)
    if type(p) ~= "table" or p.from ~= "tints" then
        return
    end
    if type(p.key) == "string" and OPEN_KEYS[p.key] then
        Set.other_key = p.key
    end
    if p.ask == true then
        tell(false)
    end
    if p.changed == true and LOOKS[p.look] and type(p.hue) == "number" and type(p.size) == "number" and type(p.solid) == "number" then
        menu.look, menu.hue, menu.gray = p.look, math.clamp(p.hue, 0, 360), p.gray == true
        menu.size, menu.solid = math.clamp(p.size, 80, 160), math.clamp(p.solid, 40, 100)
        menu_changed()
    end
end)
tell(false, true)

local function per_meter(): number
    return if menu.inches then 39.3701 else 100
end
local function length(label: string, reach: number, by: number, field: string): Row
    return {
        label = label, by = by, field = field, reach = reach,
        get = function()
            local it: any = current()
            return if it then it[field] * per_meter() else 0
        end,
        set = function(v)
            local it: any = current()
            if it then
                it[field] = v / per_meter()
            end
        end,
    }
end
local function wide_text(w: number): string
    return if w <= 0 then "One size only" elseif menu.inches then w .. " in wide" else math.floor(w * 2.54 + 0.5) .. " cm wide"
end
local function nearest(sizes: { Size }, w: number): number
    local best = 1
    for i, z in ipairs(sizes) do
        if math.abs(z.w - w) < math.abs(sizes[best].w - w) then
            best = i
        end
    end
    return best
end
local function closest(list: { number }, v: number): number
    local best = 1
    for i, m in ipairs(list) do
        if math.abs(m - v) < math.abs(list[best] - v) then
            best = i
        end
    end
    return best
end
local ROWS: { [string]: Row } = {
    m_size = { label = "Size", wide = 3, by = 1, still = true, get = function()
        local d = Set.m_now()
        return if d then math.max(d.w, d.h) * per_meter() else 0
    end,
    set = function(v)
        Set.m_change(function(d)
            local k = math.max(v / per_meter(), 0.03) / math.max(d.w, d.h)
            d.w, d.h = d.w * k, d.h * k
        end)
    end },
    m_turn = { label = "Turn", unit = "deg", low = -180, high = 180, by = 1, still = true, get = function()
        local d = Set.m_now()
        return if d then d.t else 0
    end,
    set = function(v)
        Set.m_change(function(d)
            d.t = v
        end)
    end },
    m_solid = { label = "Solid", unit = "%", low = 0, high = 100, by = 5, still = true, get = function()
        local d = Set.m_now()
        return if d then d.o else 0
    end,
    set = function(v)
        Set.m_change(function(d)
            d.o = math.floor(v + 0.5)
        end)
    end },
    m_style = { label = "Style", options = { "Original", "One Color", "Gradient", "Round" }, which = function()
        return Set.c.kind + 1
    end,
    pick = function(i)
        Set.c_edit(function(c)
            c.kind = i - 1
            c.at = if i < 3 then 1 else c.at
        end)
    end },
    m_hue = { label = "Tone", unit = "", low = 0, high = 360, by = 5, still = true, get = function()
        return Set.c[Set.c.at][1]
    end,
    set = function(v)
        Set.c_hsv(1, v)
    end },
    m_vivid = { label = "Vivid", unit = "%", low = 0, high = 100, by = 5, still = true, get = function()
        return Set.c[Set.c.at][2]
    end,
    set = function(v)
        Set.c_hsv(2, v)
    end },
    m_bright = { label = "Bright", unit = "%", low = 0, high = 100, by = 5, still = true, get = function()
        return Set.c[Set.c.at][3]
    end,
    set = function(v)
        Set.c_hsv(3, v)
    end },
    m_way = { label = "Angle", unit = "deg", low = -180, high = 180, by = 15, still = true, get = function()
        return Set.c.way
    end,
    set = function(v)
        Set.c_edit(function(c)
            c.way = math.floor(v + 0.5)
        end, true)
    end },
    m_detail = { label = "Look", options = { "Flat Color", "Keep Light and Dark" }, which = function()
        return if Set.c.keep then 2 else 1
    end,
    pick = function(i)
        Set.c_edit(function(c)
            c.keep = i == 2
        end)
    end },
    which = { label = "Selected", value = function()
        local it = current()
        return if it and car then string.format("%d of %d: %s", chosen, #car.list, name_of(it)) else "No decals yet"
    end,
    step = function(d)
        if car and #car.list > 0 then
            chosen = cycle(chosen, d, #car.list)
            status = "Now changing: " .. name_of(car.list[chosen])
            Set.flash()
        end
    end },
    picture = { label = "Picture", value = function()
        local it = current()
        return if it then name_of(it) else STICKERS[next_kind].name
    end,
    step = function(d)
        local it = current()
        next_kind = cycle(if it then math.max(1, kind_of(it.m)) else next_kind, d, #STICKERS)
        if it then
            local k = STICKERS[next_kind]
            it.m, it.w = k.model, if k.sizes then k.sizes[nearest(k.sizes, next_wide)].w else 0
            resize_at = clock + 0.35 -- wait until the clicking stops
        end
    end },
    size = { label = "Size", value = function()
        local it = current()
        return wide_text(if it then it.w elseif STICKERS[next_kind].sizes then next_wide else 0)
    end,
    step = function(d)
        local it = current()
        local k = STICKERS[if it then kind_of(it.m) else next_kind]
        if k and k.sizes then
            next_wide = k.sizes[math.clamp(nearest(k.sizes, if it then it.w else next_wide) + d, 1, #k.sizes)].w
            if it and it.w ~= next_wide then
                it.w = next_wide
                resize_at = clock + 0.35
            end
        end
    end },
    where = { label = "Where", options = { "Left", "Right", "Hood", "Roof", "Back" }, which = function()
        local it = current()
        return if it then it.s else 0
    end,
    pick = function(i)
        local it = current()
        if it and it.s ~= i then
            it.s = i
            it.a, it.u, it.t = 0, 0, 0
            moved_at = clock
        elseif not it then
            say("Add a decal first")
        end
    end },
    along = length("Along", 4, 0.5, "a"),
    up = length("Up / Down", 2, 0.5, "u"),
    spin = { label = "Spin", unit = "deg", low = -180, high = 180, by = 1, get = function()
        local it = current()
        return if it then it.t else 0
    end,
    set = function(v)
        local it = current()
        if it then
            it.t = v
        end
    end },
    look = { label = "Background", options = LOOKS, which = function()
        return menu.look
    end,
    pick = function(i)
        menu.look = i
        look_changed()
    end },
    hue = { label = "Any Color", unit = "", low = 0, high = 360, by = 5, still = true, get = function()
        return menu.hue
    end,
    set = function(v)
        menu.hue, menu.gray = math.floor(v + 0.5), false
        look_changed()
    end },
    solid = { label = "Solidness", unit = "%", low = 40, high = 100, by = 5, still = true, get = function()
        return menu.solid
    end,
    set = function(v)
        menu.solid = math.floor(v + 0.5)
        look_changed()
    end },
    size_of = { label = "Menu Size", value = function()
        return menu.size .. "%"
    end,
    step = function(d)
        menu.size = MENU_SIZES[math.clamp(closest(MENU_SIZES, menu.size) + d, 1, #MENU_SIZES)]
        look_changed()
    end },
    units = { label = "Units", options = { "Inches", "Centimeters" }, which = function()
        return if menu.inches then 1 else 2
    end,
    pick = function(i)
        menu.inches = i == 1
        menu_changed()
    end },
    tips = { label = "Tips", options = { "Show", "Hide" }, which = function()
        return if menu.tips then 1 else 2
    end,
    pick = function(i)
        menu.tips = i == 1
        menu_changed()
    end },
    m_layer = { label = "Layer", value = function()
        local peers, at = Set.m_peers()
        if at == 0 or #peers < 2 then
            return "Only one"
        end
        return at .. " of " .. #peers .. (if at == #peers then ", in front" elseif at == 1 then ", at the back" else "")
    end,
    step = function(by)
        Set.m_layer(by)
    end },
    shine = { label = "Window Shine", options = { "1", "2", "Off" }, which = function()
        return Set.shine
    end,
    pick = function(i)
        Set.shine = i
        vise.events.emit("vicewraps:shine", i)
    end },
    far = { label = "Hide Beyond", value = function()
        return if menu.inches then string.format("%d ft", math.floor(shown_to * 3.2808 / 5 + 0.5) * 5) else shown_to .. " m"
    end,
    step = function(d)
        shown_to = FAR_STEPS[math.clamp(closest(FAR_STEPS, shown_to) + d, 1, #FAR_STEPS)]
        vise.storage.set("shown_to", shown_to)
    end },
    shape = { label = "Body Fit", options = { "Exact", "Rough" }, which = function()
        return if not EXACT then 2 elseif car and not known_shape(car.veh, 1) then 0 else 1
    end,
    pick = function(i)
        if (i == 1) ~= EXACT and #jobs < 3 then
            table.insert(jobs, "shape")
        elseif i == 1 and car and not known_shape(car.veh, 1) then
            say("Not measured yet: press the car in Vice Wraps.exe")
        end
    end },
}
local function low_of(row: Row): number
    return if row.wide then math.floor(0.03 * per_meter() + 0.5) elseif row.reach then -math.floor(row.reach * per_meter() + 0.5) else row.low :: number
end
local function high_of(row: Row): number
    return if row.wide then math.floor(row.wide * per_meter() + 0.5) elseif row.reach then math.floor(row.reach * per_meter() + 0.5) else row.high :: number
end
local function unit_of(row: Row): string
    return if row.reach or row.wide then (if menu.inches then "in" else "cm") else row.unit or ""
end

-- Where everything is on each page, for a menu size of 100%. Drawing and clicking both go by this.
local W, HEAD = 540, 56
-- LEFT_X, TRACK_X and TRACK_W change with the page: Settings has words beside its icons.
local LEFT_X, RIGHT_X, BTN, BOX_X, BOX_W = 68, 510, 28, 426, 84
local TRACK_X, TRACK_W = 110, 264
type Spot = { kind: string, id: string, x: number, y: number, w: number, h: number, text: string?, icon: string?, words: boolean? }
local PAGES: { { name: string, icon: string, spots: { Spot }, h: number } } = {}
-- Parts of a page: a card of rows, or a line of buttons: id, words, icon, how wide, and whether the words show too.
local function page(name: string, icon: string, parts: { any })
    local spots: { Spot }, y = {}, HEAD + 50
    for _, part in ipairs(parts) do
        if part.buttons then
            local all = 0
            for _, b in ipairs(part.buttons) do
                all += b[4] or 1
            end
            local x, one = 16, (W - 32 - 8 * (#part.buttons - 1)) / all
            for _, b in ipairs(part.buttons) do
                table.insert(spots, { kind = "button", id = b[1], text = b[2], icon = b[3], words = b[5] == true, x = x, y = y, w = one * (b[4] or 1), h = 42 })
                x += one * (b[4] or 1) + 8
            end
            y += 42 + 12
        else
            local card: Spot = { kind = "card", id = "", x = 16, y = y, w = W - 32, h = 0 }
            table.insert(spots, card)
            y += 7
            for _, id in ipairs(part) do
                local row = ROWS[id]
                local kind = if id == "where" then "car" elseif id == "m_two" or id == "m_inks" then "inks" elseif string.sub(id, 1, 5) == "setup" then "setup" elseif string.sub(id, 1, 4) == "wrap" then "wrap" elseif string.sub(id, 1, 5) == "mlist" then "mlist" elseif not row then id elseif row.options then "chips" elseif row.get then "number" else "step"
                local h = if kind == "car" then 128 elseif kind == "setup" then 66 elseif id == "wrapmore" then 37 elseif kind == "mlist" then 45 elseif kind == "wrap" then 75 else 37
                table.insert(spots, { kind = kind, id = id, x = 16, y = y, w = W - 32, h = h })
                y += h
            end
            y += 7
            card.h = y - card.y
            y += 10
        end
    end
    table.insert(PAGES, { name = name, icon = icon, spots = spots, h = y })
end
page("Decals", "sticker", {
    { "which", "picture", "size" },
    { "where" },
    { "along", "up", "spin" },
    { buttons = { { "add", "Add", "plus", 2.2, true }, { "copy", "Copy to the other side", "flip-horizontal-2" }, { "reset", "Back to the middle", "crosshair" }, { "remove", "Remove this decal", "trash-2" }, { "clear", "All", "trash-2", 1.15, true } } },
})
page("Wraps", "car", { { "wrap1", "wrap2", "wrap3", "wrap4", "wrap5", "wrap6", "wrapmore" }, { buttons = { { "wnew", "New Wrap", "plus", 1, true } } } })
page("Setups", "bookmark", { { "setup1", "setup2", "setup3", "setup4", "setup5", "setup6", "setup7" } })
page("Settings", "settings", {
    { "colors", "hue", "look", "solid", "size_of" },
    { "shine" },
    { "key", "units", "tips" },
    { buttons = { { "plain", "Restore Menu Defaults", "rotate-ccw", 1, true } } },
})
-- The decals of the wrap that is on.
page("Decals", "sticker", {
    { "mlist1", "mlist2", "mlist3", "mlist4", "mlistmore" },
    { "m_layer", "m_size", "m_turn", "m_solid" },
    { buttons = { { "madd", "Add Decal", "plus", 2.5, true }, { "mcolor", "Change its color", "palette" }, { "mflip", "Flip it left and right", "arrow-left-right" }, { "mcopy", "Make a copy of it", "copy" }, { "mtwin", "On both sides", "flip-horizontal-2" }, { "mcover", "Cover the whole car with it", "car" }, { "mglass", "Over the windows too", "car-window" }, { "mgone", "Take it off", "trash-2" } } },
    { buttons = { { "mundo", "Undo", "rotate-ccw", 1.3, true }, { "mpaint", "Paint It", "sparkles", 2.4, true } } },
})
-- Its color. This one takes the place of the page of decals while it is open.
page("Color", "palette", {
    { "m_style" },
    { "m_two", "m_inks", "m_hue", "m_vivid", "m_bright", "m_way" },
    { "m_detail" },
    { buttons = { { "mcdone", "Done", "check", 1.6, true }, { "mcswap", "Swap the two colors", "arrow-left-right" }, { "mundo", "Undo", "rotate-ccw" }, { "mpaint", "Paint It", "sparkles", 2.4, true } } },
})
Set.P_COLOR = table.remove(PAGES)
Set.P_MAIN = PAGES[5]
Set.TABS, Set.ORDER = 3, { 2, 5, 4 }
Set.shine = 1
-- The parts of the car seen from above, front to the left: picture, name, and where it answers clicks (left, top, right, bottom).
local CAR_X, CAR_W = 34, 232
local SIDES_AT: { { any } } = {
    { "at_left", "LEFT SIDE", 50, 97, 230, 125 }, { "at_right", "RIGHT SIDE", 50, 0, 230, 28 }, { "at_hood", "HOOD", 10, 20, 78, 105 },
    { "at_roof", "ROOF", 78, 28, 199, 97 }, { "at_back", "BACK", 199, 24, 244, 101 },
}

local page_no = 2
local px, py = 0.0, 0.0 -- the menu's corner on the screen
local K = 1.0 -- how much bigger than drawn here: the menu size, and the screen's height
local screen_w, screen_h = 1920, 1080
local pointer_x, pointer_y, hover, part = 0.0, 0.0, "", ""
local holding: string? = nil
local hold_due, lease, opened = 0.0, 0.0, 0.0
local drag: { x: number, y: number }? = nil
local typing: string? = nil -- row being typed into
local asking = false -- waiting for the new key that opens the menu
local typed = ""

local function height(): number
    return PAGES[page_no].h + (if menu.tips then 52 else 30)
end

function Set.fit() -- the page is as long as its list
    local n, spots = math.min(#Set.list + 1, Set.MOST), PAGES[3].spots
    spots[1].h = 14 + n * 66 - (if #Set.list < n then 16 else 0)
    PAGES[3].h = spots[1].y + spots[1].h + 10
end
-- The Wraps page: scripts/car_wraps.luau knows the wraps and says what is on; this shows it.
Set.w = { car = "", name = "", list = {}, on = 0, doing = -1, busy = false, note = "", failed = false, kept = false, all = 0, pic = "" }
Set.w_at, Set.w_ask, Set.w_from = -10.0, -10.0, 0 -- when it last answered, was last asked, and the first wrap shown
Set.w_lost = {} :: { [string]: number } -- pictures that couldn't be drawn
function Set.w_here(): boolean
    return clock - Set.w_at < 3 and Set.w.car ~= ""
end
function Set.fit_wraps() -- one row for your own paint, then up to five wraps, and a line to go through more of them
    local spots, y = PAGES[2].spots, PAGES[2].spots[1].y + 7
    local n = if Set.w_here() then #Set.w.list else 0
    Set.w_from = math.clamp(Set.w_from, 0, math.max(0, math.ceil(n / 5) * 5 - 5))
    for r = 1, 6 do
        local s = spots[r + 1]
        s.y, s.h = y, 75
        if n == 0 then -- the first is the message, the second your own paint
            s.h = if r == 1 then 232 elseif r == 2 and Set.w_here() then 75 else 0
        elseif r > 1 and Set.w_from + r - 1 > n then
            s.h = 0
        end
        y += s.h
    end
    spots[8].y, spots[8].h = y, if n > 5 then 37 else 0
    y += spots[8].h + 7
    spots[1].h = y - spots[1].y
    y += 10
    spots[9].y, spots[9].h = y, if Set.w_here() and (Set.w.name ~= "" or n > 0) then 42 else 0
    PAGES[2].h = y + spots[9].h + (if spots[9].h > 0 then 12 else 0)
end
function Set.w_row(r: number): number? -- which wrap a row is: 0 is your own paint
    local n = if Set.w_here() then #Set.w.list else 0
    if n == 0 then
        return if r == 2 and Set.w_here() then 0 else nil
    end
    local i = if r == 1 then 0 else Set.w_from + r - 1
    return if i <= n then i else nil
end
function Set.w_words(): string -- the line at the bottom
    local w = Set.w
    if clock - Set.w_at >= 3 then
        return "Copy scripts\\car_wraps.luau for your wraps"
    elseif Set.saving then
        return "Saving your changes. This takes a few seconds"
    elseif Set.save_note and clock < Set.save_until then
        return Set.save_note
    elseif w.note ~= "" then
        return w.note
    elseif w.car == "" then
        return "Get in a car first"
    elseif w.on > 0 and w.list[w.on] then
        return w.list[w.on].name .. (if w.kept then " is on, and comes back by itself" else " is on")
    end
    return if #w.list > 0 then "Your own paint is on" elseif w.name ~= "" then "This is a " .. w.name else "Decal Designer can't open this one"
end
vise.events.on("vicewraps:shined", function(p: any) -- car_wraps.luau keeps it
    if type(p) == "number" then
        Set.shine = p
    end
end)
vise.events.emit("vicewraps:shine", 0)
vise.events.on("vicewraps:state", function(p: any)
    if type(p) == "table" and type(p.list) == "table" and type(p.car) == "string" then
        if p.car ~= Set.w.car then
            Set.w_from = if type(p.on) == "number" and p.on > 0 then (p.on - 1) // 5 * 5 else 0
        end
        for name, usual_one in pairs(Set.w) do
            if type(p[name]) == type(usual_one) then
                Set.w[name] = p[name]
            end
        end
        Set.w_at = clock
        Set.fit_wraps()
    end
end)
function Set.run_wraps() -- while the page is open
    if visible and page_no == 5 and Set.m.id == "" and Set.m_works("wmove") then
        Set.m_open(Set.w.list[Set.w.on].id) -- the one that is on
    end
    if visible and (page_no == 2 or page_no == 5) and clock - Set.w_ask >= 0.5 then
        Set.w_ask = clock
        vise.events.emit("vicewraps:ask", {})
        Set.fit_wraps()
    end
end
function Set.w_picture(i: number, x: number, y: number, w: number, h: number, a: number): boolean
    local one = Set.w.list[i]
    local file = "vice_wraps/wrap_" .. (if one then tostring(one.id) else Set.w.pic) .. ".png"
    local ui: any = vise.ui
    if (not one and Set.w.pic == "") or type(ui.draw_image) ~= "function" or (Set.w_lost[file] or 0) >= 90 then
        return false
    end
    local ok, drawn = pcall(ui.draw_image, file, x, y, w, h, 1, 1, 1, a)
    Set.w_lost[file] = if ok and drawn then 0 else (Set.w_lost[file] or 0) + 1
    return ok and drawn == true
end
-- ---------------------------------------------------------------------------
-- Moving the decals of a wrap, on the car (page 5). plugins/vice-wraps.asi hands over where they are and lets Vice Wraps.exe
-- paint what changed. x, y: meters on one side of the car, from its middle; s: 0 left, 1 right, 2 top, 3 front, 4 back.
-- ---------------------------------------------------------------------------
Set.M_SIDE = { "Left side", "Right side", "Top", "Front", "Back" }
Set.M_AXES = { -- right, up and out of each side, on the car
    { { 0, -1, 0 }, { 0, 0, 1 }, { -1, 0, 0 } }, { { 0, 1, 0 }, { 0, 0, 1 }, { 1, 0, 0 } }, { { -1, 0, 0 }, { 0, -1, 0 }, { 0, 0, 1 } },
    { { -1, 0, 0 }, { 0, 0, 1 }, { 0, 1, 0 } }, { { 1, 0, 0 }, { 0, 0, 1 }, { 0, -1, 0 } },
}
Set.m_press = { madd = true, mflip = true, mcopy = true, mcolor = true, mcdone = true, mcswap = true, mtwin = true, mcover = true, mglass = true, mgone = true, mundo = true, mpaint = true, wmove = true, wnew = true }
function Set.m_empty(id: string): any
    return { id = id, stamp = "", car = Set.w.car, list = {}, gone = {}, lib = {}, grid = {}, sel = 0, from = 0, undo = {}, adding = false, wait = nil, busy = false, busy_until = 0, note = "", key = "", key_due = 0, lost = {} }
end
Set.m = Set.m_empty("")
-- ---- decal packs: folders of pictures in "Decal Packs". plugins/vice-wraps-packs.asi reads them and copies what is picked into
-- My Decals. m.view: nil is the list of My Decals, 0 all the packs, and from 1 on one of them. They show as tiles, eight at a time.
Set.pk = { list = {}, coming = {}, loading = false, want = nil, due = 0.0, lost = {} }
function Set.p_load()
    if not Set.pk.loading then
        Set.pk.loading, Set.pk.coming = true, {}
        vise.events.emit("vwpacks:order", "packs")
    end
end
vise.events.on("vwpacks:reply", function(p: any)
    local k = Set.pk
    if type(p) ~= "table" then
        return
    elseif p.kind == "decal" and type(p.pack) == "number" then
        local list = if k.loading then k.coming else k.list
        if k.loading and not list[p.pack] then
            list[p.pack] = { name = "", d = {} }
        end
        if list[p.pack] then
            list[p.pack].d[p.i] = { name = p.name, pic = p.pic, ratio = math.max(tonumber(p.ratio) or 1, 0.05), have = p.have == true }
        end
    elseif p.kind == "pack" then
        local one = if k.loading then k.coming[p.i] else k.list[p.i]
        if one then
            one.name = p.name
        end
        if k.loading and p.i >= p.n then
            k.list, k.coming, k.loading = k.coming, {}, false
            if Set.m.view and not k.list[Set.m.view] then
                Set.m.view = if #k.list > 0 then 0 else nil
            end
            Set.m_fit()
        end
    elseif p.kind == "tinted" or p.kind == "looks" then
        Set.c_reply(p)
    elseif p.kind == "keys" and Set.flipping then
        Set.flipping.keys = (Set.flipping.keys or "") .. " " .. tostring(p.keys)
    elseif p.kind == "flipped" then
        Set.m_flipped(p.ok == true, tostring(p.keys), p)
    elseif p.kind == "added" and k.want then
        if p.ok == true and type(p.id) == "string" then
            k.want.id = p.id
            Set.m_order("edit decals") -- now Vice Wraps.exe makes its picture for the car
        else
            k.want = nil
            Set.m.wait, Set.m.note = nil, "Couldn't copy it into My Decals"
        end
    end
end)
function Set.p_tiles(): number -- how many there are to show
    return if Set.m.view == 0 then #Set.pk.list + 1 else #Set.pk.list[Set.m.view].d
end
function Set.p_tile(n: number) -- a click on one
    local m, k = Set.m, Set.pk
    if m.wait or n < 1 or n > Set.p_tiles() then
        return
    elseif m.view == 0 and n == 1 then
        m.view, m.from, m.wait, m.busy_until, m.note = nil, 0, "decals", clock + 30, ""
        Set.m_order("edit decals")
    elseif m.view == 0 then
        m.view, m.from, m.note = n - 1, 0, ""
    else
        local pack = k.list[m.view]
        k.want = { full = pack.name == "Full Wraps", was = m }
        m.wait, m.busy_until, m.note = "decals", clock + 40, "Adding " .. pack.d[n].name
        vise.events.emit("vwpacks:order", "add " .. m.view .. " " .. n)
    end
end
function Set.p_back(): boolean -- the small arrow goes back to the packs
    return Set.m.adding and Set.m.from == 0 and Set.m.view ~= 0 and #Set.pk.list > 0
end
function Set.p_put() -- the list of My Decals is here: the one that was picked goes on the car
    local m, want = Set.m, Set.pk.want
    Set.pk.want = nil
    if not want or want.was ~= m or not want.id then
        return
    end
    for _, one in ipairs(m.lib) do
        if one.key == want.id then
            m.view = nil
            Set.m_put(one)
            if want.full and Set.m_now() and Set.m_now().new and Set.m_works("mcover") then
                Set.m_button("mcover", "press")
                table.remove(m.undo) -- one step back is enough to be rid of it
            end
            return
        end
    end
    m.note = "Vice Wraps.exe couldn't open that picture"
end
function Set.p_picture(file: string, x: number, y: number, w: number, h: number, a: number): boolean
    local lost = Set.pk.lost
    if type((vise.ui :: any).draw_image) ~= "function" or (lost[file] or 0) >= 90 then
        return false
    end
    local ok, drawn = pcall(vise.ui.draw_image, "vice_packs/" .. file, x, y, w, h, 1, 1, 1, a)
    lost[file] = if ok and drawn then 0 else (lost[file] or 0) + 1
    return ok and drawn == true
end
function Set.m_list(): { any }
    return if Set.m.adding then Set.m.lib else Set.m.list
end
function Set.m_row(id: string): number?
    local i = Set.m.from + (tonumber(string.sub(id, 6)) or 99)
    if Set.m.adding and Set.m.view then
        return nil
    elseif not Set.m.adding then -- the one in front comes first, as in Decal Designer
        i = #Set.m.list + 1 - i
    end
    return if Set.m_list()[i] and not Set.m.wait then i else nil
end
function Set.m_show() -- the page of the list that has the one you are at
    Set.m.from = math.max(#Set.m.list - math.max(Set.m.sel, 1), 0) // 4 * 4
end
-- ---- which decal is over which ----
-- They are painted in the order of the list, the last one on top. Patterns over the whole car always lie under the others.
function Set.m_moved(): boolean -- another order than on the car
    local last, new = -1, false
    for _, d in ipairs(Set.m.list) do
        if d.new then
            new = true
        elseif new or d.i < last then
            return true
        else
            last = d.i
        end
    end
    return false
end
function Set.m_peers(): ({ number }, number) -- those it can change places with, and which of them it is
    local at, list = 0, {}
    local d = Set.m_now()
    for i, q in ipairs(Set.m.list) do
        if d and Set.m_covers(q) == Set.m_covers(d) then
            table.insert(list, i)
            at = if i == Set.m.sel then #list else at
        end
    end
    return list, at
end
function Set.m_goes(goal: number) -- the one you are at, to another place in the list
    local m = Set.m
    local from = m.sel
    table.insert(m.list, goal, table.remove(m.list, from))
    m.sel, m.zz, m.note = goal, nil, ""
    local moved = Set.m_moved()
    for i, d in ipairs(m.list) do -- from the lowest that changed places on they are drawn live, so that you see it right away
        d.stir = moved and (d.stir or i >= math.min(from, goal))
    end
end
function Set.m_layer(by: number)
    local m = Set.m
    local peers, at = Set.m_peers()
    local to = if vise.input.is_down("SHIFT") then (if by > 0 then #peers else 1) else at + by
    if not Set.m_can() or not peers[to] or to == at then
        return
    end
    Set.m_keep()
    Set.m_goes(peers[to])
    Set.m_show()
end
-- Or drag it in the list. "row_drag": where it was taken hold of, in the menu's own measure.
function Set.m_hold(id: string, y: number) -- the button went down on a row
    local i, row = Set.m_row(id), Set.P_MAIN.spots[(tonumber(string.sub(id, 6)) or 0) + 1]
    Set.row_drag = if i and row and not Set.m.adding and Set.m.sel == i then { from = y, off = y - row.y, y = row.y, on = false, due = 0, was = Set.m } else nil
end
function Set.m_dragging(y: number) -- every moment while it is down
    local g, m = Set.row_drag, Set.m
    if not g then
        return
    elseif g.was ~= m or m.busy or m.wait or m.adding then
        Set.row_drag = nil
        return
    elseif not g.on then
        if math.abs(y - g.from) < 5 or #m.list < 2 then
            return
        elseif not Set.m_can() then
            m.note = "This one is locked"
            Set.row_drag = nil
            return
        end
        Set.m_keep()
        g.on = true
    end
    local spots, n = Set.P_MAIN.spots, #m.list
    local top = spots[2].y
    local rows = math.min(4, n - m.from)
    g.y = math.clamp(y - g.off, top - 22, top + rows * 45 - 45 + 22)
    -- past the first or the last one that shows: the list goes on
    local way = if y - g.off < top - 12 and m.from > 0 then -4 elseif y - g.off > top + rows * 45 - 45 + 12 and m.from + 4 < n then 4 else 0
    if way == 0 then
        g.due = 0
    elseif g.due == 0 then
        g.due = clock + 0.35
    elseif clock >= g.due then
        g.due = clock + 0.7
        m.from += way
        Set.m_fit()
        rows = math.min(4, n - m.from)
    end
    local r = math.clamp(math.floor((g.y - top) / 45 + 0.5) + 1, 1, rows)
    local goal = n + 1 - (m.from + r)
    if goal ~= m.sel then
        Set.m_goes(goal)
    end
end
function Set.m_drop()
    local g, m = Set.row_drag, Set.m
    Set.row_drag = nil
    if g and g.on and g.was == m then
        local u = m.undo[#m.undo]
        local same = u ~= nil and #u.list == #m.list
        for i, d in ipairs(if same then u.list else {}) do
            same = same and d.i == m.list[i].i and d.name == m.list[i].name and d.x == m.list[i].x and d.y == m.list[i].y
        end
        if same then -- back where it was: nothing to undo
            table.remove(m.undo)
        end
        Set.m_show()
        Set.m_fit()
    end
end
function Set.m_fit() -- up to four decals, and a line to go through more
    local m, spots = Set.m, Set.P_MAIN.spots
    if m.adding and m.view then -- tiles
        m.from = math.clamp(m.from, 0, math.max(0, math.ceil(Set.p_tiles() / 8) * 8 - 8))
    end
    local tiles = m.adding and m.view ~= nil
    local n = if m.wait then 0 else #Set.m_list()
    if not tiles then
        m.from = math.clamp(m.from, 0, math.max(0, math.ceil(n / 4) * 4 - 4))
    end
    local y = spots[1].y + 7
    for r = 1, 4 do
        spots[r + 1].y, spots[r + 1].h = y, if tiles then (if r == 1 then 196 else 0) elseif r <= math.max(1, math.min(4, n)) then 45 else 0
        y += spots[r + 1].h
    end
    spots[6].y, spots[6].h = y, if n > 4 or tiles or (m.adding and not m.wait and #Set.pk.list > 0) then 37 else 0
    y += spots[6].h + 5
    local move = y + 10 - (spots[1].y + spots[1].h + 10)
    spots[1].h = y - spots[1].y
    if move ~= 0 then
        for i = 7, #spots do
            spots[i].y += move
        end
        Set.P_MAIN.h += move
    end
end
function Set.m_dirty(): boolean
    if #Set.m.gone > 0 or Set.m_moved() then
        return true
    end
    for _, d in ipairs(Set.m.list) do
        if d.new or d.changed then
            return true
        end
    end
    return false
end
function Set.m_now(): any
    return Set.m.list[Set.m.sel]
end
function Set.m_covers(d: any): boolean -- a pattern over the whole car
    return d ~= nil and d.twin == 3
end
function Set.m_flip(d: any): boolean -- left and right the other way around
    return d ~= nil and (d.flags or 0) % 2 == 1
end
function Set.m_glass(d: any): boolean -- on the windows too
    return d ~= nil and (d.flags or 0) // 16 % 2 == 1
end
-- A decal that comes to lie on a window goes over the glass by itself. The button still takes that back.
function Set.m_pane(d: any): boolean
    if d.twin == 3 or Set.m_depth(d.s, d.x, d.y, 1, true) then
        return false
    elseif d.s == 2 then
        return math.abs(d.x) < 0.7
    elseif d.s > 2 then
        return false
    end
    local _, high = Set.m_edge(d.s, d.x)
    return high ~= nil and d.y > high
end
function Set.m_can(): boolean
    local d = Set.m_now()
    return d ~= nil and not d.lock and not Set.m.busy and not Set.m.adding and not Set.m.wait
end
function Set.m_works(id: string): boolean
    local m, w = Set.m, Set.w
    if id == "wmove" then
        return Set.w_here() and not w.busy and not Set.saving and w.on > 0
    elseif id == "wnew" then
        return Set.w_here() and not w.busy and not Set.saving and w.name ~= ""
    elseif id == "madd" and m.id == "" then
        return Set.m_works("wnew") and w.on <= 0
    elseif id == "madd" then
        return not m.busy and (m.adding or not m.wait)
    elseif id == "mundo" then
        return #m.undo > 0 and not m.busy and not m.adding
    elseif id == "mpaint" then
        return Set.m_dirty() and not m.busy and not m.wait and not m.adding and (m.id ~= "new" or #m.list > 0)
    elseif id == "mcdone" then
        return true
    elseif id == "mcswap" then
        return Set.m_can() and Set.c.kind > 1
    elseif id == "mcolor" then
        return Set.m_can() and (Set.m_now().flags or 0) // 4 % 2 == 0
    elseif id == "mcopy" then -- not a pattern over the whole car, nor one that cuts a hole
        return Set.m_can() and not Set.m_covers(Set.m_now()) and (Set.m_now().flags or 0) // 4 % 2 == 0
    elseif id == "mtwin" then
        return Set.m_can() and Set.m_now().s <= 1 and not Set.m_covers(Set.m_now())
    end
    return Set.m_can()
end
function Set.m_why(): string -- why there is nothing to change
    if not Set.w_here() then
        return "Get in a car first"
    elseif Set.saving or Set.w.busy then
        return "One moment..."
    end
    return if Set.w.name == "" then "This one can't have a wrap yet" elseif #Set.w.list > 0 then "This car wears no wrap. Pick one, or start a new one" else "No wrap for this car yet. Click New Wrap"
end
function Set.m_words(): string
    local m = Set.m
    if Set.save_note and clock < Set.save_until then
        return Set.save_note
    elseif m.id == "" then
        return if Set.saving then "Saving your changes. This takes a few seconds" else Set.w_words()
    elseif m.note ~= "" then
        return m.note
    elseif m.wait then
        return if m.id == "new" and m.wait ~= "decals" then "Getting your car ready" else "One moment"
    elseif m.busy then
        return "Painting. This takes a few seconds"
    elseif m.adding then
        return if m.view == 0 then "Pick a pack, or one of your own" elseif m.view then "Click one to put it on the car" else "Pick a decal from My Decals"
    elseif Set.m_dirty() then
        return "Paint It, or just leave: it is kept"
    end
    return if #m.list > 0 then "Click a decal, here or on the car" else "Click Add Decal"
end
function Set.m_keep() -- so that Undo gets back here
    local m = Set.m
    local list, gone = {}, table.clone(m.gone)
    for i, d in ipairs(m.list) do
        list[i] = table.clone(d)
    end
    table.insert(m.undo, { list = list, gone = gone, sel = m.sel })
    if #m.undo > 40 then
        table.remove(m.undo, 1)
    end
end
function Set.m_change(how: (any) -> ())
    local d = Set.m_now()
    if d and Set.m_can() then
        how(d)
        d.changed = true
        Set.m.note = ""
    end
end
function Set.m_order(what: string)
    vise.events.emit("vicewraps:order", what)
end
function Set.m_open(id: string) -- "new": one that isn't there yet
    Set.m = Set.m_empty(id)
    Set.m.wait = id
    Set.m.busy_until = clock + 90
    page_no = 5
    Set.m_fit()
    Set.m_order(if id == "new" then "edit new " .. string.sub(Set.w.car, 36) else "edit " .. id)
end
-- What changed, for the plugin: nil when there is nothing to paint.
function Set.m_changes(): { string }?
    local m = Set.m
    if not Set.m_dirty() or m.busy or m.id == "" or (m.id == "new" and #m.list == 0) or (m.id ~= "new" and m.stamp == "") then
        return nil
    end
    local out, orders: any, flips = {}, {}, {}
    for _, i in ipairs(m.gone) do
        table.insert(out, "R " .. i)
    end
    for _, d in ipairs(m.list) do
        if d.new or d.changed then
            -- An order can't say that a decal is flipped or colored: vice-wraps-packs.asi sees to it before (see m_give). A new one gets
            -- another key then. A copy of one that is on the wrap has its picture from there.
            local how, key = (d.flags or 0) % 4, d.key
            local dye = if d.look and (d.from or string.sub(d.look, 1, 1) ~= "0") then d.look else nil
            if d.new and (d.from or how > 0 or dye) then
                local what = tostring(d.from or d.key) .. " " .. how .. " " .. (dye or "-")
                key = (if d.from then "c" else "") .. tostring(d.from or d.key) .. "z" .. how .. (dye or "")
                what = (if d.from then "c " else "a ") .. what
                if not table.find(flips, what) then
                    table.insert(flips, what)
                end
            elseif not d.new then
                if d.flipped then
                    table.insert(flips, "m " .. d.i .. " " .. how .. " -")
                end
                if d.dyed then
                    table.insert(flips, "t " .. d.i .. " 0 " .. d.look)
                end
            end
            table.insert(out, string.format("%s %s %d %.4f %.4f %.4f %.4f %.2f %.0f %d", if d.new then "A" else "M", if d.new then key else tostring(d.i), d.s, d.x, d.y, d.w, d.h, d.t, d.o, d.twin + (if Set.m_glass(d) then 10 else 0)))
        end
    end
    if Set.m_moved() then -- the whole order: their numbers from before, n for the next new one
        local order = {}
        for _, d in ipairs(m.list) do
            table.insert(order, if d.new then "n" else tostring(d.i))
        end
        table.insert(out, "O " .. table.concat(order, ","))
    end
    for i = 1, #out, 40 do -- a message can only be so long
        table.insert(orders, "part ;" .. table.concat(out, ";", i, math.min(#out, i + 39)))
    end
    table.insert(orders, "paint " .. (if m.id == "new" then "new " .. string.sub(m.car, 36) else m.id .. " " .. m.stamp))
    if #flips > 0 then
        orders.flip = {}
        for i = 1, #flips, 90 do -- a message can only be so long
            local last = i + 90 > #flips
            table.insert(orders.flip, (if last then "flip " .. m.id .. " " .. (if m.id == "new" then "-" else m.stamp) .. " " else "flipmore ") .. table.concat(flips, " ", i, math.min(#flips, i + 89)))
        end
    end
    return orders
end
function Set.m_give(orders: any)
    if orders.flip then
        Set.flipping = { orders = orders, stop = clock + 60 }
        for _, one in ipairs(orders.flip) do
            vise.events.emit("vwpacks:order", one)
        end
        return
    end
    if string.sub(orders[#orders], 1, 9) == "paint new" then
        vise.events.emit("vicewraps:expect", {})
    end
    for _, one in ipairs(orders) do
        Set.m_order(one)
    end
end
function Set.m_flipped(ok: boolean, keys: string, p: any) -- the flips are ready: now it can be painted
    local one = Set.flipping
    Set.flipping = nil
    if not one then
        return
    elseif not ok then
        Set.m_painted({ ok = false, text = if p.known == false then "This wrap was changed in Vice Wraps.exe. Open this page again" else "The pictures couldn't be made ready. Is vice-wraps-packs.asi in the plugins folder?" })
        return
    end
    local new: { [string]: string } = {}
    for old, key in string.gmatch((one.keys or "") .. " " .. keys, "(%x+z%d%x*)=(%x+)") do
        new[old] = key
    end
    local orders = {}
    for i, text in ipairs(one.orders) do
        orders[i] = string.gsub(text, "%x+z%d%x*", new)
        if type(p.stamp) == "string" and p.stamp ~= "" then -- a new picture in the wrap's file: it is known by this now
            local id = string.match(orders[i], "^paint (%x+) %S+$")
            orders[i] = if id then "paint " .. id .. " " .. p.stamp else orders[i]
        end
    end
    Set.m_give(orders)
end
-- ---- colors ----
-- d.look: how a decal is colored, as text for plugins/vice-wraps-packs.asi: which kind (0 as it is, 1 one color, 2 a gradient, 3 a round
-- one), two colors, whether the picture's light and dark stay, and the direction. d.dyed: it was changed here. The plugin makes the
-- picture that is drawn on the car meanwhile. Set.c: the same for the chosen one, with colors as hue, vivid and bright.
Set.INKS = { "000000", "2b2b2e", "7d8085", "c9ccd1", "ffffff", "d3121c", "ff6a00", "ffcf00", "1fa83a", "00b8a9", "1450d8", "7a1fd0", "ff2d95" }
Set.C_NAMES = { "Black", "Dark Gray", "Gray", "Silver", "White", "Red", "Orange", "Yellow", "Green", "Teal", "Blue", "Purple", "Pink" }
function Set.c_rgb(c: { number }): { number }
    local out = {}
    for i, turn in ipairs({ 0, 240, 120 }) do
        out[i] = c[3] / 100 * (1 - c[2] / 100 * (1 - math.clamp(math.abs((c[1] + turn) % 360 / 60 - 3) - 1, 0, 1)))
    end
    return out
end
function Set.c_hex(c: { number }): string
    local q = Set.c_rgb(c)
    return string.format("%02x%02x%02x", math.floor(q[1] * 255 + 0.5), math.floor(q[2] * 255 + 0.5), math.floor(q[3] * 255 + 0.5))
end
function Set.c_of(hex: string, hue: number?): { number }
    local q = {}
    for i = 1, 3 do
        q[i] = (tonumber(string.sub(hex, i * 2 - 1, i * 2), 16) or 0) / 255
    end
    local high, low = math.max(q[1], q[2], q[3]), math.min(q[1], q[2], q[3])
    local gap, h = high - low, hue or 0
    if gap > 0 then
        h = 60 * (if high == q[1] then ((q[2] - q[3]) / gap) % 6 elseif high == q[2] then (q[3] - q[1]) / gap + 2 else (q[1] - q[2]) / gap + 4)
    end
    return { h, if high > 0 then gap / high * 100 else 0, high * 100 }
end
Set.c_last = { Set.c_of("000000"), Set.c_of("ff2d95") } -- what was picked before, for the next one
function Set.c_read(look: string?): any
    local c: any = { table.clone(Set.c_last[1]), table.clone(Set.c_last[2]), kind = 0, keep = false, way = 0, at = 1 }
    if look and #look == 17 then
        c.kind = tonumber(string.sub(look, 1, 1)) or 0
        if c.kind > 0 then
            c[1] = Set.c_of(string.sub(look, 2, 7))
            c.keep = string.sub(look, 14, 14) == "1"
        end
        if c.kind > 1 then
            c[2] = Set.c_of(string.sub(look, 8, 13))
            c.way = tonumber(string.sub(look, 15)) or 0
            c.way = if c.way > 180 then c.way - 360 else c.way
        end
    end
    return c
end
function Set.c_text(c: any): string
    return if c.kind == 0 then "00000000000000000" else c.kind .. Set.c_hex(c[1]) .. (if c.kind > 1 then Set.c_hex(c[2]) else "000000") .. (if c.keep then "1" else "0") .. string.format("%03d", if c.kind == 2 then c.way % 360 else 0)
end
Set.c = Set.c_read(nil)
Set.c_made, Set.c_ask = {} :: { [string]: string }, nil -- the pictures that are ready, and the one that is being made
function Set.c_edit(how: (any) -> (), slides: boolean?) -- slides: Undo was seen to when the slider was pressed
    if not Set.m_can() then
        return
    elseif not slides then
        Set.m_keep()
    end
    local c = Set.c
    how(c)
    Set.c_last = { table.clone(c[1]), table.clone(c[2]) }
    Set.m_change(function(d)
        d.base, d.look, d.dyed = d.base or d.pic, Set.c_text(c), true
        Set.c_saw = d.look
    end)
end
function Set.c_hsv(i: number, v: number)
    Set.c_edit(function(c)
        c.kind = math.max(c.kind, 1)
        c[c.at][i] = v
    end, true)
end
function Set.c_open(open: boolean)
    PAGES[5] = if open then Set.P_COLOR else Set.P_MAIN
    if open then
        Set.c.at = 1
    end
end
function Set.c_from(d: any): string? -- where the plugin finds its picture the way it was made
    local n = if d.new then d.from else d.i
    local pic = string.match(d.base or d.pic, "^wd_(%x+)%.png$")
    if n and Set.m.id ~= "new" then
        return Set.m.id .. " " .. n .. " " .. (pic or "00000000")
    end
    return if pic then "new - " .. pic else nil
end
function Set.c_tick() -- every moment while the menu is open
    local m, d = Set.m, Set.m_now()
    if page_no ~= 5 or m.adding or m.id == "" then
        Set.c_open(false)
    end
    if page_no ~= 5 or m.wait then
        return
    elseif m.id ~= "new" and m.id ~= "" and m.looks_of ~= m.list and not m.looks_of then -- how those on it are colored now
        m.looks_of = m.list
        vise.events.emit("vwpacks:order", "looks " .. m.id)
    end
    if d and (Set.c_on ~= d or Set.c_saw ~= d.look) then -- another one, or Undo
        local at = if Set.c_on == d then Set.c.at else 1
        Set.c_on, Set.c_saw, Set.c = d, d.look, Set.c_read(d.look)
        Set.c.at = if Set.c.kind > 1 then at else 1
    end
    local ask = Set.c_ask
    if ask and clock > ask.stop then
        Set.c_ask = nil
        m.note, m.note_until = "No colors: is the new vice-wraps-packs.asi in the plugins folder?", clock + 8
        Set.c_wait = clock + 5
        return
    elseif ask or clock < (Set.c_wait or 0) then
        return
    end
    local slides = Set.sliding ~= nil or holding ~= nil
    for pass = 1, 2 do -- the one you are at first
        for _, one in ipairs(m.list) do
            if one.dyed and (pass == 2 or one == d) and one.has ~= one.look then
                local from = Set.c_from(one)
                local key = tostring(from) .. "|" .. tostring(one.look)
                local plain = one.new and not one.from and string.sub(one.look, 1, 1) == "0"
                if plain or Set.c_made[key] or not from then
                    one.pic = if plain then one.base else Set.c_made[key] or one.pic
                    one.show, one.has = one.pic, one.look
                elseif not (slides and one == d) or one.quick ~= one.look then
                    local quick = slides and one == d
                    Set.c_ask = { stop = clock + 8 }
                    vise.events.emit("vwpacks:order", "tint " .. from .. " " .. one.look .. (if quick then " 1" else " 0"))
                    return
                end
            end
        end
    end
end
function Set.c_reply(p: any)
    if p.kind == "looks" then
        for i, look in string.gmatch(if p.id == Set.m.id then tostring(p.list) else "", "(%d+)=(%x+)") do
            for _, d in ipairs(Set.m.list) do
                if d.i == tonumber(i) and not d.new and not d.dyed then
                    d.look = look
                end
            end
        end
        return
    end
    Set.c_ask = nil
    if p.ok ~= true then
        Set.c_wait = clock + 3
        Set.m.note, Set.m.note_until = "That picture couldn't be colored", clock + 5
        for _, d in ipairs(Set.m.list) do -- don't ask again and again
            if d.dyed and d.look == p.look and Set.c_from(d) == p.src then
                d.has = d.look
            end
        end
    elseif p.quick ~= true then
        Set.c_made[p.src .. "|" .. p.look] = p.pic
    else
        for _, d in ipairs(Set.m.list) do
            if d.dyed and d == Set.m_now() and Set.c_from(d) == p.src then
                d.pic, d.quick, d.has, d.show = p.pic, p.look, nil, d.show or d.base
            end
        end
    end
end
-- Leaving the page, the menu or the car keeps what you did: it is painted meanwhile. Undo first to drop it.
function Set.m_leave()
    local orders = Set.m_changes()
    if orders then
        Set.saving = { orders = orders, stop = clock + 120, tries = 0 }
        Set.m_give(orders)
    elseif Set.m.busy then
        Set.saving = { stop = Set.m.busy_until, tries = 99 } -- Paint It was clicked already
    end
    Set.m = Set.m_empty("")
end
function Set.m_saving() -- every moment
    if Set.flipping and clock > Set.flipping.stop then
        Set.m_flipped(false, "", {})
    end
    local one = Set.saving
    if one and clock > one.stop then
        Set.saving, Set.save_note, Set.save_until = nil, "Your changes couldn't be saved. Try again", clock + 10
    elseif one and one.due and clock >= one.due then
        one.due = nil
        Set.m_give(one.orders)
    end
end
vise.events.on("vicewraps:edit", function(p: any)
    local m = Set.m
    if type(p) ~= "table" or type(p.line) ~= "string" or p.id ~= m.wait then
        return
    end
    if p.i <= 1 then
        m.new_list, m.new_lib = {}, {}
    end
    local i, s, x, y, w, h, t, o, twin, lock, pic, name = string.match(p.line, "^D (%d+) (%d) (%S+) (%S+) (%S+) (%S+) (%S+) (%S+) (%d) (%d) (%S+) (.*)$")
    if i then
        table.insert(m.new_list, { i = tonumber(i), s = tonumber(s), x = tonumber(x) or 0, y = tonumber(y) or 0, w = tonumber(w) or 1, h = tonumber(h) or 1, t = tonumber(t) or 0, o = tonumber(o) or 100, twin = tonumber(twin), lock = lock == "1", pic = pic, name = name })
    end
    local key, ratio, small_pic, title = string.match(p.line, "^P (%x+) (%S+) (%S+) (.*)$")
    if key then
        table.insert(m.new_lib, { key = key, ratio = tonumber(ratio) or 1, pic = small_pic, name = title })
    end
    local flags_of, flags = string.match(p.line, "^X (%d+) (%d+)$")
    for _, d in ipairs(if flags_of then m.new_list else {}) do
        if d.i == tonumber(flags_of) then
            d.flags = tonumber(flags)
        end
    end
    m.model = string.match(p.line, "^C ([%w_]+)$") or m.model
    local side, u0, v0, cell, nu, nv = string.match(p.line, "^G (%d) (%S+) (%S+) (%S+) (%d+) (%d+)")
    if side then
        m.grid[tonumber(side) :: number] = { u0 = tonumber(u0), v0 = tonumber(v0), cell = tonumber(cell), nu = tonumber(nu), nv = tonumber(nv), cells = "", glass = "" }
    end
    local which, cells = string.match(p.line, "^g (%d) (%S+)$")
    local grid = if which then m.grid[tonumber(which) :: number] else nil
    if grid then
        grid.cells ..= cells
    end
    which, cells = string.match(p.line, "^w (%d) (%S+)$") -- the same for the windows
    grid = if which then m.grid[tonumber(which) :: number] else nil
    if grid and (tonumber(which) or 9) < 3 then -- a windshield belongs to the top, not to the front
        grid.glass ..= cells
    end
    local edge_of, edge = string.match(p.line, "^E (%d) (%S+)$")
    if edge_of then
        m.edge = m.edge or {}
        m.edge[tonumber(edge_of) :: number] = edge
    end
    local stamp = string.match(p.line, "^W %S+ (%S+)")
    if stamp then
        m.stamp = stamp
    end
    if p.i >= p.n then
        local what = m.wait
        m.wait = nil
        if p.n == 0 then
            m.note = if what == "decals" then "My Decals is empty" else "Press Send to Game for this wrap once, then it opens here"
        elseif what == "decals" then
            m.lib = m.new_lib
            Set.p_put()
        else
            m.list, m.sel = m.new_list, if m.sel > 0 then math.min(m.sel, #m.new_list) else #m.new_list
            Set.m_show()
            m.adding = false
        end
        Set.m_fit()
        if what == "new" then
            Set.m_button("madd", "press")
        end
    end
end)
function Set.m_painted(p: any)
    local m = Set.m
    local one = Set.saving
    if type(p) == "table" and one then
        if p.ok == true then
            Set.saving, Set.lifted, Set.lift_want, Set.w_ask = nil, "", "", -10
        elseif one.tries < 20 and string.find(tostring(p.text), "still busy", 1, true) then
            one.tries += 1
            one.due = clock + 1
        else
            Set.saving, Set.save_note, Set.save_until = nil, tostring(p.text), clock + 10
        end
        return
    elseif type(p) == "table" and Set.dropping then
        Set.dropping = nil
        Set.w_ask = -10
        Set.save_note, Set.save_until = if p.ok == true then "Deleted. It's in the Recycle Bin" else tostring(p.text), clock + 6
        return
    elseif type(p) ~= "table" or not (m.busy or m.wait) then
        return
    elseif p.ok == true then
        Set.lifted, Set.lift_want = "", "" -- the new paint takes its place
        m.note, m.busy_until = "Putting it on the car", clock + 45
    else
        m.busy, m.wait, m.adding, m.view, Set.pk.want, m.note = false, nil, false, nil, nil, tostring(p.text)
        Set.m_fit()
    end
end
vise.events.on("vicewraps:painted", function(p: any)
    Set.m_painted(p)
end)
vise.events.on("vicewraps:paint", function(p: any)
    local m = Set.m
    if type(p) == "table" and m.busy and p.state ~= "busy" then
        m.busy = false
        if p.state == "done" then
            m.refresh = clock + 0.7 -- the wrap as it is now
        else
            m.note = tostring(p.text)
            if string.find(m.note, "is saved", 1, true) then -- all of it is there, only the car can't show it until the next start
                m.refresh, m.saved_note = clock + 0.7, m.note
            end
        end
    end
end)

-- How far out the bodywork is at a place of a side, or nil where there is none.
function Set.m_depth(s: number, x: number, y: number, far: number?, bare: boolean?): number? -- bare: only paint, not the glass
    local g = Set.m.grid[s]
    if not g then
        return nil
    end
    local a, b = math.floor((x - g.u0) / g.cell), math.floor((y - g.v0) / g.cell)
    for r = 0, far or 0 do -- the nearest there is
        for dy = -r, r do
            for dx = -r, r do
                if math.max(math.abs(dx), math.abs(dy)) == r then
                    local u, v = a + dx, b + dy
                    if u >= 0 and v >= 0 and u < g.nu and v < g.nv then
                        local at = (v * g.nu + u) * 2 + 1
                        local one, two = Set.M_CODE[string.byte(g.cells, at) or 0], Set.M_CODE[string.byte(g.cells, at + 1) or 0]
                        if not one and not bare then
                            one, two = Set.M_CODE[string.byte(g.glass, at) or 0], Set.M_CODE[string.byte(g.glass, at + 1) or 0]
                        end
                        if one and two then
                            return (one * 64 + two) / 200 - 10
                        end
                    end
                end
            end
        end
    end
    return nil
end
Set.M_CODE = {} :: { [number]: number }
for i, from in ipairs({ { "A", 26, 0 }, { "a", 26, 26 }, { "0", 10, 52 }, { "+", 1, 62 }, { "/", 1, 63 } }) do
    for k = 0, (from[2] :: number) - 1 do
        Set.M_CODE[string.byte(from[1] :: string) + k] = (from[3] :: number) + k
    end
end
-- The car's place and axes in the world, and the camera's place.
vise.events.on("vicewraps:live", function(p: any) -- the plugin draws the box, and the decals as they will be: how far out its handles are
    local z: { number } = {}
    for one in string.gmatch(if type(p) == "table" then tostring(p.z) else "", "%S+") do
        table.insert(z, tonumber(one) or 0)
    end
    if #z == 27 and page_no == 5 then
        Set.m.z, Set.m.live_at = z, clock
    end
end)
function Set.m_live(): boolean
    return clock - (Set.m.live_at or -9) < 1
end
function Set.m_light(): number -- decals don't glow at night
    if clock > (Set.light_due or 0) then
        local ok, hour = pcall(vise.native.call, "CLOCK::GET_CLOCK_HOURS", "->i32")
        local h = if ok and type(hour) == "number" then hour else 12
        Set.light_due, Set.light = clock + 2, if h >= 7 and h < 19 then 1 elseif h == 6 or h == 19 then 0.8 else 0.6
    end
    return Set.light
end
vise.events.on("vicewraps:lifted", function(p: any) -- it didn't work: once more in a while
    -- "stop": no pictures left for this until the game starts again. The decal then stays where it was until you save.
    Set.lifted, Set.lift_want, Set.lift_due = "", "", if type(p) == "table" and p.stop == true then math.huge else clock + 4
end)
-- While you move a decal the car is painted without it, so that you don't see it twice.
function Set.m_lift()
    local m = Set.m
    if Set.saving or page_no == 5 and (m.busy or m.wait or m.refresh or (Set.row_drag and Set.row_drag.on)) then
        return
    elseif page_no == 5 and not visible and Set.m_changes() then -- the menu was closed
        Set.close_due = Set.close_due or clock + 0.6
        if clock >= Set.close_due then
            Set.m_leave()
        end
        return
    end
    Set.close_due = nil
    local want = ""
    local one = Set.w.list[Set.w.on]
    if page_no == 5 and visible and m.id ~= "new" and one and one.id == m.id then
        local list: { number } = table.clone(m.gone)
        for _, d in ipairs(m.list) do
            if (d.changed or d.stir) and not d.new then
                table.insert(list, d.i)
            end
        end
        table.sort(list)
        if #list > 0 then
            want = m.id .. " " .. m.stamp .. " " .. table.concat(list, " ")
        end
    end
    if want ~= Set.lift_want then
        Set.lift_want, Set.lift_due = want, math.max(clock + (if want == "" then 0.8 else 0.3), Set.lift_due or 0)
    elseif want ~= (Set.lifted or "") and clock >= (Set.lift_due or 0) then
        Set.lifted = want
        Set.m_order("lift " .. (if want == "" then "off" else want))
    end
end
function Set.m_send() -- what is seen from where, every moment
    local m, look = Set.m, Set.m_look
    local v, f = m.v, m.f
    if page_no ~= 5 or not visible or not look or not m.model or not f or not v or not m.c or not m.zz or m.wait then
        if Set.live_sent then
            Set.live_sent = false
            Set.m_order("live off")
        end
        return
    end
    -- four places around the decal's middle tell the plugin how the game's camera looks at the car
    local s = Set.M_AXES[v.s + 1]
    local mid: V3 = add(add({ s[1][1] * v.x, s[1][2] * v.x, s[1][3] * v.x }, s[2], v.y), s[3], m.zz)
    local gap = add(mid, m.c, -1)
    local far = math.sqrt(dot(gap, gap))
    local right = unit(cross(gap, { 0, 0, 1 }))
    local up = unit(cross(right, gap))
    local spots: { string } = {}
    for _, k in ipairs({ 0.12, 0.05, 0.015 }) do
        spots = {}
        for i = 1, 4 do
            local p = add(add(mid, right, if i == 2 or i == 3 then k * far else -k * far), up, if i > 2 then k * far else -k * far)
            local x, y = Set.m_screen(add(add(add(f.o, f.x, p[1]), f.y, p[2]), f.z, p[3]))
            if not x or not y then
                break
            end
            table.insert(spots, string.format("%.6f %.6f %.6f %.4f %.4f", p[1], p[2], p[3], x * screen_w, y * screen_h))
        end
        if #spots == 4 then
            break
        end
    end
    if #spots < 4 then
        if Set.live_sent then
            Set.live_sent = false
            Set.m_order("live off")
        end
        return
    end
    local main, second, a = look[1], look[2], look[3]
    local can = Set.m_can()
    local over = if m.grip then 100 + m.grip elseif can and m.q then Set.m_grip(pointer_x, pointer_y) or 0 else 0
    local free = mouse and mouse.usable == true and mouse.look ~= true
    local out = { string.format("live %s %.2f %d %d %.3f %.3f %d %d %d %.3f %.3f %.3f %.3f %.3f %.3f %.1f %.1f %.1f %.1f %.1f %.1f", m.model, Set.m_light(), screen_w, screen_h, K, a, if can then 1 else 0, if m.thin then 1 else 0, over, main[1], main[2], main[3], second[1], second[2], second[3], px, py, W * K, height() * K, if free then pointer_x else -1, if free then pointer_y else -1), string.format("%.6f %.6f %.6f ", m.c[1], m.c[2], m.c[3]) .. table.concat(spots, " ") }
    if m.ours and v.twin ~= 3 and not m.adding then
        table.insert(out, string.format("B %d %.4f %.4f %.4f %.4f %.2f %.4f", v.s, v.x, v.y, v.w, v.h, v.t, 0.055 * (m.away or 4)))
    end
    local n = 0
    local any = Set.m_dirty() -- the film on the windows is away meanwhile: what is on them is drawn too
    local all = false -- a pattern lies under the others: they have to be seen on it
    for _, d in ipairs(m.list) do
        all = all or ((d.new or d.changed) and d.twin == 3)
    end
    for i, d in ipairs(m.list) do
        if (d.new or d.changed or d.stir or (all and d.twin ~= 3) or (any and Set.m_glass(d))) and (i == m.sel or n < 23) and (d.flags or 0) // 4 % 2 == 0 then
            n += 1
            table.insert(out, string.format("I %s %d %.4f %.4f %.4f %.4f %.2f %.0f %d %d", (string.gsub(d.pic, "%.png$", ".raw")), d.s, d.x, d.y, d.w, d.h, d.t, d.o, d.twin, d.flags or 0))
        end
    end
    Set.live_sent = true
    Set.m_order(table.concat(out, "|"))
end
function Set.m_axes(): any
    local veh = Vehicle.current_vehicle()
    if not veh then
        return nil
    end
    local o, x, y, z = world(veh, { 0, 0, 0 }), world(veh, { 1, 0, 0 }), world(veh, { 0, 1, 0 }), world(veh, { 0, 0, 1 })
    local ok, a, b, c = pcall(vise.native.call, "CAMERA::GET_FINAL_RENDERED_CAM_COORD", "->v3")
    if not (o and x and y and z and ok and type(a) == "number") then
        return nil
    end
    return { o = o, x = add(x, o, -1), y = add(y, o, -1), z = add(z, o, -1), eye = { a, b, c } }
end
Set.m_bx, Set.m_by = buffer.create(16), buffer.create(16)
function Set.m_screen(p: V3): (number?, number?) -- where a place in the world is on the screen, 0 to 1
    local ok, on = pcall(vise.native.call, "GRAPHICS::GET_SCREEN_COORD_FROM_WORLD_COORD", "v3,buf,buf->b", p[1], p[2], p[3], Set.m_bx, Set.m_by)
    if not ok or not on then
        return nil, nil
    end
    return buffer.readf32(Set.m_bx, 0), buffer.readf32(Set.m_by, 0)
end
function Set.m_see(s: number, x: number, y: number, z: number): (number?, number?) -- the same for a place on a side
    local f, a = Set.m.f, Set.M_AXES[s + 1]
    local p: V3 = add(add({ a[1][1] * x, a[1][2] * x, a[1][3] * x }, a[2], y), a[3], z)
    local u, v = Set.m_screen(add(add(add(f.o, f.x, p[1]), f.y, p[2]), f.z, p[3]))
    if not u or not v then
        return nil, nil
    end
    return u * screen_w, v * screen_h
end
-- The mouse on a flat board on that side, z out, near x0, y0.
function Set.m_flat(s: number, mx: number, my: number, x0: number, y0: number, z: number): (number?, number?)
    local r = 0.25
    local ax, ay = Set.m_see(s, x0 - r, y0 - r, z)
    local bx, by = Set.m_see(s, x0 + r, y0 - r, z)
    local cx, cy = Set.m_see(s, x0 + r, y0 + r, z)
    local dx, dy = Set.m_see(s, x0 - r, y0 + r, z)
    if not (ax and ay and bx and by and cx and cy and dx and dy) then
        return nil, nil
    end
    local x1, x2, xs = bx - cx, dx - cx, ax - bx + cx - dx
    local y1, y2, ys = by - cy, dy - cy, ay - by + cy - dy
    local det = x1 * y2 - x2 * y1
    if math.abs(det) < 1e-6 then
        return nil, nil
    end
    local g, h = (xs * y2 - x2 * ys) / det, (x1 * ys - xs * y1) / det
    local a, b, d, e = bx - ax + g * bx - g * mx, dx - ax + h * dx - h * mx, by - ay + g * by - g * my, dy - ay + h * dy - h * my
    local det2 = a * e - b * d
    if math.abs(det2) < 1e-6 then
        return nil, nil
    end
    local u, v = ((mx - ax) * e - b * (my - ay)) / det2, (a * (my - ay) - (mx - ax) * d) / det2
    if 1 + g * u + h * v <= 0.02 then
        return nil, nil -- beyond the horizon
    end
    return x0 - r + u * 2 * r, y0 - r + v * 2 * r
end
-- The mouse on the bodywork of that side. The last one: whether there is any.
function Set.m_body(s: number, mx: number, my: number, x0: number, y0: number, z0: number): (number?, number?, boolean)
    local fx, fy = Set.m_flat(s, mx, my, x0, y0, z0)
    if not fx or not fy then
        return nil, nil, false
    end
    local a, c = Set.M_AXES[s + 1], Set.m.c
    local cr, cu, co = dot(c, a[1]), dot(c, a[2]), dot(c, a[3])
    local x, y, z, on = fx, fy, z0, false
    if co - z0 < 0.05 then
        return x, y, false
    end
    for _ = 1, 10 do
        local k = (co - z) / (co - z0)
        x, y = cr + (fx - cr) * k, cu + (fy - cu) * k
        local out = Set.m_depth(s, x, y, 1)
        on = out ~= nil
        if not out or math.abs(out - z) < 0.004 then
            break
        end
        z = (z + out) / 2
    end
    return x, y, on
end
-- A decal as it is seen from here: one that is on both sides may be the one on the other side.
function Set.m_seen(d: any): (any, boolean, boolean) -- it, whether that is the other one, whether it looks our way
    local c = Set.m.c
    if d.twin == 3 then
        return d, false, true
    elseif d.twin > 0 and d.s <= 1 and (c[1] > 0) ~= (d.s == 1) then
        local o = table.clone(d)
        o.s, o.x, o.t = 1 - d.s, -d.x, -d.t
        return o, true, math.abs(c[1]) > 0.5
    end
    local z = Set.m_depth(d.s, d.x, d.y, 4) or 0.8
    return d, false, dot(c, Set.M_AXES[d.s + 1][3]) > z + 0.05
end
Set.M_X, Set.M_Y = { -1, 1, 1, -1, 0, 1, 0, -1, 0 }, { -1, -1, 1, 1, -1, 0, 1, 0, -1 } -- corners from the top left, sides from the top, the dot that turns it
function Set.m_corner(d: any, i: number): (number, number)
    local t = math.rad(d.t)
    local c, n = math.cos(t), math.sin(t)
    local lx, ly = Set.M_X[i] * d.w / 2, Set.M_Y[i] * d.h / 2 - (if i == 9 then 0.055 * Set.m.away else 0)
    return d.x + lx * c - ly * n, d.y - lx * n - ly * c
end
function Set.m_frame() -- every moment while the page is open: where the chosen one is on the screen
    local m = Set.m
    m.q, m.f, m.ours = nil, nil, false
    if page_no ~= 5 then
        return
    elseif Set.w_here() and Set.w.car ~= m.car or (clock - Set.w_at < 3 and Set.w.car == "") then
        if m.id ~= "" then
            Set.m_leave() -- another car, or none
        end
        return
    elseif (m.busy or m.wait) and clock > m.busy_until then
        m.busy, m.wait, m.note, Set.pk.want = false, nil, "That took too long. Try again", nil
        Set.m_fit()
    elseif m.refresh and clock >= m.refresh and Set.w.on > 0 and Set.w.list[Set.w.on] then
        local sel, note, stays = m.sel, m.saved_note or "Painted", if m.saved_note then 12 else 4
        Set.m_open(Set.w.list[Set.w.on].id)
        Set.m.sel, Set.m.note, Set.m.note_until = sel, note, clock + stays
        m = Set.m
    end
    if m.note_until and clock > m.note_until then
        m.note, m.note_until = "", nil
    end
    local f = Set.m_axes()
    if not f then
        return
    end
    m.f = f
    local rel = add(f.eye, f.o, -1)
    m.c = { dot(rel, f.x), dot(rel, f.y), dot(rel, f.z) }
    local d = Set.m_now()
    if not d or m.adding then
        return
    end
    local pane = Set.m_pane(d)
    if pane and d.pane ~= true and (d.new or d.changed) and not Set.m_glass(d) then
        d.flags = (d.flags or 0) + 16
    end
    d.pane = pane
    local v, other, ours = Set.m_seen(d)
    if m.v and (m.v.s ~= v.s or m.z_of ~= m.sel) then
        m.z = nil -- another place: the plugin says how far out that is in a moment
    end
    m.v, m.other, m.ours, m.z_of = v, other, ours, m.sel
    if not ours or d.twin == 3 then
        m.zz = m.zz or 0.8
        return
    end
    m.zz = if m.grip and m.zz then m.zz else Set.m_depth(v.s, v.x, v.y, 6) or m.zz or 0.8
    if m.grip == 9 + 1 then
        m.zz = Set.m_depth(v.s, v.x, v.y, 6) or m.zz
    end
    local a = Set.M_AXES[v.s + 1]
    local at: V3 = add(add({ a[1][1] * v.x, a[1][2] * v.x, a[1][3] * v.x }, a[2], v.y), a[3], m.zz)
    local gap = add(m.c, at, -1)
    m.away = math.sqrt(dot(gap, gap))
    local q = {}
    for i = 1, 9 do
        local x, y = Set.m_corner(v, i)
        local out = m.zz + 0.008
        if m.z and Set.m_live() then -- where it is on the car: a decal on the top may go down the side
            x, y, out = m.z[i * 3 - 2], m.z[i * 3 - 1], m.z[i * 3] + 0.006
        end
        local u, w = Set.m_see(v.s, x, y, out)
        if not u or not w then
            if i <= 4 then
                return
            end
        else
            q[i] = { u, w }
        end
    end
    m.q = q
    local function far(i: number, j: number, k: number): number
        local x, y = q[j][1] - q[i][1], q[j][2] - q[i][2]
        return math.abs((q[k][1] - q[i][1]) * y - (q[k][2] - q[i][2]) * x) / math.max(math.sqrt(x * x + y * y), 1e-3)
    end
    m.thin = math.min(far(1, 2, 3), far(2, 3, 4)) < 46 * K
end
function Set.m_inside(q: any, x: number, y: number): boolean
    local inside, j = false, 4
    for i = 1, 4 do
        local a, b = q[i], q[j]
        if (a[2] > y) ~= (b[2] > y) and x < (b[1] - a[1]) * (y - a[2]) / (b[2] - a[2]) + a[1] then
            inside = not inside
        end
        j = i
    end
    return inside
end
function Set.m_grip(x: number, y: number): number? -- 1 to 9 as above, 10: all of it
    local m = Set.m
    if not m.q or not Set.m_can() then
        return nil
    end
    local inside = Set.m_inside(m.q, x, y)
    if inside and m.thin then
        return 10 -- too small for handles and a middle
    end
    local best, near = nil :: number?, 14 * K
    for i = 9, 1, -1 do
        local p = m.q[i]
        if p and not (m.thin and i >= 5 and i <= 8) then
            local e = math.sqrt((p[1] - x) ^ 2 + (p[2] - y) ^ 2)
            if e < near then
                best, near = i, e
            end
        end
    end
    return best or (if inside then 10 else nil)
end
function Set.m_down(x: number, y: number)
    local m = Set.m
    if not m.f or m.busy or m.wait or m.adding then
        return
    end
    local grip = Set.m_grip(x, y)
    if not grip then -- another one, the topmost
        for i = #m.list, 1, -1 do
            local v, _, ours = Set.m_seen(m.list[i])
            if ours and i ~= m.sel and v.twin ~= 3 then
                local bx, by = Set.m_body(v.s, x, y, v.x, v.y, Set.m_depth(v.s, v.x, v.y, 6) or 0.8)
                if bx and by then
                    local t = math.rad(v.t)
                    local ex, ey = bx - v.x, by - v.y
                    if math.abs(ex * math.cos(t) - ey * math.sin(t)) < v.w / 2 and math.abs(ex * math.sin(t) + ey * math.cos(t)) < v.h / 2 then
                        m.sel, m.zz = i, nil
                        Set.m_show()
                        Set.m_fit()
                        Set.m_frame()
                        m = Set.m
                        grip = if Set.m_can() and m.q then 10 else nil
                        break
                    end
                end
            end
        end
    end
    if not grip and Set.m_covers(m.v) and Set.m_can() then
        local gx, gy = Set.m_skin(x, y)
        if gx and gy then
            m.grip, m.was, m.gx, m.gy, m.from_x, m.from_y, m.moving = 10, table.clone(m.v), gx - m.v.x, gy - m.v.y, x, y, false
        end
        return
    end
    if not grip or not m.q then
        return
    end
    local v = m.v
    local gx, gy
    if grip == 10 then
        local ray = Set.m_ray(v, x, y)
        local on = if ray then Set.m_under(v.s, ray) else nil
        local down = if ray and v.s == 2 then Set.m_folded(ray) else nil
        if down and (not on or down.far < on.far) then
            on = down
        end
        if on then
            gx, gy = on.x, on.y
        else
            gx, gy = Set.m_body(v.s, x, y, v.x, v.y, m.zz)
        end
    else
        m.via = nil
        if v.s == 2 then -- a corner that is down on the side of the car
            local cx, cy = Set.m_corner(v, grip)
            local k = if cx > 0 then 0 else 1
            local out = Set.m_edge(k, if k == 0 then cy else -cy)
            if out and math.abs(cx) > out + 0.03 then
                m.via = k
            end
        end
        if m.via then
            gx, gy = Set.m_board(m.via, x, y, v)
        else
            gx, gy = Set.m_flat(v.s, x, y, v.x, v.y, m.zz)
        end
    end
    if gx and gy and grip == 10 then -- held inside the decal, also where the box isn't quite on the car
        local t = math.rad(v.t)
        local c, n = math.cos(t), math.sin(t)
        local a = math.clamp((gx - v.x) * c - (gy - v.y) * n, -v.w / 2, v.w / 2)
        local b = math.clamp((gx - v.x) * n + (gy - v.y) * c, -v.h / 2, v.h / 2)
        gx, gy = v.x + a * c + b * n, v.y - a * n + b * c
    end
    if gx and gy then
        m.grip, m.was, m.gx, m.gy, m.from_x, m.from_y, m.moving = grip, table.clone(v), if grip == 10 then gx - v.x else gx, if grip == 10 then gy - v.y else gy, x, y, false
        m.grip_z = m.zz
    end
end
-- Where a look from the camera first meets one side's bodywork: the place, how far that is, and how much it looks that side's
-- way there (1: all of it). nil when it meets nothing of that side, or something of another one first.
function Set.m_under(s: number, ray: V3): any
    local g, axes, eye = Set.m.grid[s], Set.M_AXES[s + 1], Set.m.c
    if not g then
        return nil
    end
    local x0, y0, h0 = dot(eye, axes[1]), dot(eye, axes[2]), dot(eye, axes[3])
    local rx, ry, rh = dot(ray, axes[1]), dot(ray, axes[2]), dot(ray, axes[3])
    if rh > -0.02 then
        return nil
    end
    local from, to = 0.1, 40 -- the stretch above that side
    for _, k in ipairs({ { x0, rx, g.u0, g.u0 + g.cell * g.nu }, { y0, ry, g.v0, g.v0 + g.cell * g.nv }, { h0, rh, -1, 3 } }) do
        if math.abs(k[2]) < 1e-6 then
            if k[1] < k[3] or k[1] > k[4] then
                return nil
            end
        else
            local a, b = (k[3] - k[1]) / k[2], (k[4] - k[1]) / k[2]
            from, to = math.max(from, math.min(a, b)), math.min(to, math.max(a, b))
        end
    end
    local step, hit = 0.04, nil :: number?
    local t = from
    while t < to do
        local out = Set.m_depth(s, x0 + rx * t, y0 + ry * t)
        if out and h0 + rh * t <= out then
            if out - (h0 + rh * t) > 0.05 - rh * step * 2 then
                return nil -- it came in from the side
            end
            hit = t
            break
        end
        t += step
    end
    if not hit then
        return nil
    end
    local low, high = math.max(from, hit - step), hit
    for _ = 1, 5 do
        local mid = (low + high) / 2
        local out = Set.m_depth(s, x0 + rx * mid, y0 + ry * mid)
        if out and h0 + rh * mid <= out then
            high = mid
        else
            low = mid
        end
    end
    local x, y = x0 + rx * high, y0 + ry * high
    local z = Set.m_depth(s, x, y, 1)
    if not z then
        return nil
    end
    local e = 0.07
    local a, b, c, d = Set.m_depth(s, x - e, y), Set.m_depth(s, x + e, y), Set.m_depth(s, x, y - e), Set.m_depth(s, x, y + e)
    local function slope(low: number?, high: number?): number
        return if low and high then (high - low) / (2 * e) elseif high then (high - z) / e elseif low then (z - low) / e else 3
    end
    local gx, gy = slope(a, b), slope(c, d)
    return { s = s, x = x, y = y, z = z, far = high, faces = 1 / math.sqrt(1 + gx * gx + gy * gy) }
end
function Set.m_ray(v: any, mx: number, my: number, z: number?): V3? -- from the camera through the mouse, on the car
    local zz = z or Set.m.zz
    local fx, fy = Set.m_flat(v.s, mx, my, v.x, v.y, zz)
    if not fx or not fy then
        return nil
    end
    local axes = Set.M_AXES[v.s + 1]
    return unit(add(add(add({ axes[1][1] * fx, axes[1][2] * fx, axes[1][3] * fx }, axes[2], fy), axes[3], zz), Set.m.c, -1))
end
-- Where the top ends on side k (0 left, 1 right), at a place along it: how far out and how high.
function Set.m_edge(k: number, along: number): (number?, number?)
    local g, line = Set.m.grid[k], if Set.m.edge then Set.m.edge[k] else nil
    if not g or not line then
        return nil, nil
    end
    local i = math.clamp(math.floor((along - g.u0) / g.cell), 0, #line // 4 - 1) * 4 + 1
    local a, b, c, d = Set.M_CODE[string.byte(line, i) or 0], Set.M_CODE[string.byte(line, i + 1) or 0], Set.M_CODE[string.byte(line, i + 2) or 0], Set.M_CODE[string.byte(line, i + 3) or 0]
    if not (a and b and c and d) then
        return nil, nil
    end
    return (a * 64 + b) / 200 - 10, (c * 64 + d) / 200 - 10
end
-- For a decal on the top: the mouse on the side of the car, below that edge, as if the side were folded up.
function Set.m_folded(ray: V3): any
    local best: any = nil
    for k = 0, 1 do
        local one = Set.m_under(k, ray)
        if one and (not best or one.far < best.far) then
            local out, high = Set.m_edge(k, one.x)
            if out and high and one.y < high then
                best = { s = 2, x = (if k == 0 then 1 else -1) * (out + high - one.y), y = if k == 0 then one.x else -one.x, z = high, far = one.far, faces = one.faces, k = k, high = high, out = out }
            end
        end
    end
    return best
end
-- Where the mouse is on the car laid flat: the top, with the sides folded up next to it.
function Set.m_skin(mx: number, my: number): (number?, number?)
    -- the side you look at most
    local best, most = nil :: any, 0.1
    for s = 0, 4 do
        local g = Set.m.grid[s]
        if g then
            local x, y = g.u0 + g.cell * g.nu / 2, g.v0 + g.cell * g.nv / 2
            local z = Set.m_depth(s, x, y, 30) or 0.8
            local above = dot(Set.m.c, Set.M_AXES[s + 1][3]) - z
            if above > most then
                best, most = { s = s, x = x, y = y, z = z }, above
            end
        end
    end
    local ray = if best then Set.m_ray(best, mx, my, best.z) else nil
    if not ray then
        return nil, nil
    end
    local top, down = Set.m_under(2, ray), Set.m_folded(ray)
    if down and (not top or down.far < top.far) then
        top = down
    end
    if not top and best.s ~= 3 and best.s ~= 4 then -- glass, or beside the car: as if it went on there
        local x, y = Set.m_flat(best.s, mx, my, best.x, best.y, best.z)
        local out, high = 0, 0
        if best.s < 2 and x then
            out, high = Set.m_edge(best.s, x)
        end
        if x and y and out and high then
            top = if best.s == 2 then { x = x, y = y } elseif best.s == 0 then { x = out + high - y, y = x } else { x = y - out - high, y = -x }
        end
    end
    if top then
        return top.x, top.y
    end
    for s = 3, 4 do -- the front and the back
        local one = Set.m_under(s, ray)
        if not one and best.s == s then
            local x, y = Set.m_flat(s, mx, my, best.x, best.y, best.z)
            one = if x and y then { x = x, y = y, z = best.z } else nil
        end
        if one then
            local _, high = Set.m_edge(0, if s == 3 then -one.z else one.z)
            local fold = one.z + (high or 0.35) - one.y
            return if s == 3 then one.x else -one.x, if s == 3 then -fold else fold
        end
    end
    return nil, nil
end
-- The same on a flat board along that side, to pull a corner that is down there.
function Set.m_board(k: number, mx: number, my: number, v: any): (number?, number?)
    local along = if k == 0 then v.y else -v.y
    local out, high = Set.m_edge(k, along)
    if not out or not high then
        return nil, nil
    end
    local a, h = Set.m_flat(k, mx, my, along, high - 0.2, out)
    if not a or not h then
        return nil, nil
    end
    return (if k == 0 then 1 else -1) * (out + high - h), if k == 0 then a else -a
end
-- Over an edge of the car: the decal folds around it and goes on, on the side the bodywork looks to now. Returns where the mouse is.
function Set.m_cross(mx: number, my: number): (number?, number?)
    local m = Set.m
    local was = m.was
    local ray = Set.m_ray(m.v, mx, my)
    if not ray then
        return nil, nil
    end
    local axes = Set.M_AXES[was.s + 1]
    local own = Set.m_under(was.s, ray)
    if was.s == 2 then
        local down = Set.m_folded(ray)
        if down and (not own or down.far < own.far) then
            -- all of it is on the side now: it goes on as a decal of that side, at the same place
            local x, y = down.x - m.gx, down.y - m.gy
            local t = math.rad(was.t)
            local half = (math.abs(was.w * math.cos(t)) + math.abs(was.h * math.sin(t))) / 2
            if math.abs(x) - down.out > half + 0.01 then
                local sign = if down.k == 0 then 1 else -1
                was.s, was.x, was.y = down.k, sign * y, down.out + down.high - math.abs(x)
                was.t = (was.t + sign * 90 + 180) % 360 - 180 -- up on the side is in on the top
                m.gx, m.gy = sign * m.gy, -sign * m.gx
                m.v = table.clone(was)
                m.zz, m.z = down.out, nil
                return was.x + m.gx, was.y + m.gy
            end
            return down.x, down.y
        end
    end
    local best: any = nil
    for s = 0, 4 do
        if s ~= was.s and dot(Set.M_AXES[s + 1][3], axes[3]) > -0.5 then
            local one = Set.m_under(s, ray)
            if one and was.s == 2 and s < 2 and Set.m_edge(s, one.x) then
                one = nil -- down the side it goes by folding, see above
            end
            if one and (not best or one.far < best.far - 0.15 or (one.far < best.far + 0.15 and one.faces > best.faces)) then
                best = one
            end
        end
    end
    if not best or best.faces < 0.4 or (own and own.far < best.far + 0.15 and best.faces < own.faces + 0.15) then
        if own then
            return own.x, own.y
        end
        return nil, nil
    end
    local from, to = Set.M_AXES[was.s + 1], Set.M_AXES[best.s + 1]
    local k = cross(from[3], to[3])
    local function fold(x: number, y: number): (number, number)
        local v: V3 = add({ from[1][1] * x, from[1][2] * x, from[1][3] * x }, from[2], y)
        local r = add(cross(k, v), k, dot(k, v)) -- a quarter turn around the edge
        return dot(r, to[1]), dot(r, to[2])
    end
    local t = math.rad(was.t)
    local a, b = fold(math.cos(t), -math.sin(t))
    was.t = math.deg(math.atan2(-b, a))
    m.gx, m.gy = fold(m.gx, m.gy)
    was.s, was.x, was.y = best.s, best.x - m.gx, best.y - m.gy
    m.v = table.clone(was)
    m.zz, m.z = best.z, nil
    return best.x, best.y
end
function Set.m_drag(mx: number, my: number)
    local m = Set.m
    if not m.f or not Set.m_can() then
        m.grip = nil
        return
    elseif not m.moving then
        if math.abs(mx - m.from_x) + math.abs(my - m.from_y) < 3 then
            return
        end
        m.moving = true
        Set.m_keep()
    end
    local over_x, over_y = nil :: number?, nil :: number?
    if m.was.twin == 3 then
        local x, y = Set.m_skin(mx, my)
        if x and y then
            local d = table.clone(m.was)
            d.x, d.y = math.clamp(x - m.gx, -25, 25), math.clamp(y - m.gy, -25, 25)
            Set.m_take(d)
        end
        return
    elseif m.grip == 10 then
        over_x, over_y = Set.m_cross(mx, my)
    end
    local d = table.clone(m.was)
    if m.grip == 10 then
        local x, y = over_x, over_y
        if not x and dot(m.c, Set.M_AXES[d.s + 1][3]) > 0.4 * math.sqrt(dot(m.c, m.c)) then
            x, y = Set.m_body(d.s, mx, my, m.v.x, m.v.y, m.zz) -- beside the car
        end
        if not x or not y then
            return
        end
        local g = m.grid[d.s]
        d.x, d.y = x - m.gx, y - m.gy
        if g then -- it stays on the car
            local more = if d.s == 2 and m.edge then 1.5 else 0 -- a decal on the top may go down the side
            d.x = math.clamp(d.x, g.u0 - more, g.u0 + g.cell * g.nu + more)
            d.y = math.clamp(d.y, g.v0, g.v0 + g.cell * g.nv)
        end
        if d.s >= 2 and math.abs(d.x) < 0.02 and not vise.input.is_down("ALT") then
            d.x = 0 -- easy to find the middle
        end
    else
        local x, y
        if m.via then
            x, y = Set.m_board(m.via, mx, my, m.was)
        else
            x, y = Set.m_flat(d.s, mx, my, m.was.x, m.was.y, m.grip_z)
        end
        if not x or not y then
            return
        end
        if m.grip == 9 then
            local t = d.t + math.deg(math.atan2(m.gy - d.y, m.gx - d.x) - math.atan2(y - d.y, x - d.x))
            if vise.input.is_down("SHIFT") then
                t = math.floor(t / 15 + 0.5) * 15
            elseif math.abs(t - math.floor(t / 45 + 0.5) * 45) < 2.5 then
                t = math.floor(t / 45 + 0.5) * 45
            end
            d.t = (t + 180) % 360 - 180
        else
            local t = math.rad(d.t)
            local c, n = math.cos(t), math.sin(t)
            local o = if m.grip <= 4 then (m.grip + 1) % 4 + 1 else 5 + (m.grip - 5 + 2) % 4 -- the one across stays where it is
            local ox, oy = Set.m_corner(d, o)
            local hx, hy = Set.m_corner(d, m.grip)
            local ax, ay = (hx - ox) * c - (hy - oy) * n, -((hx - ox) * n + (hy - oy) * c)
            local ex, ey = hx - ox + x - m.gx, hy - oy + y - m.gy
            local bx, by = ex * c - ey * n, -(ex * n + ey * c)
            local k = (ax * bx + ay * by) / math.max(ax * ax + ay * ay, 1e-9)
            local rx, ry = 1, 1
            if m.grip <= 4 then
                rx, ry = k, k
                if vise.input.is_down("SHIFT") then
                    rx, ry = bx / ax, by / ay
                end
            elseif m.grip == 6 or m.grip == 8 then
                rx = k
            else
                ry = k
            end
            rx, ry = math.clamp(rx, math.min(1, 0.03 / d.w), 8 / d.w), math.clamp(ry, math.min(1, 0.03 / d.h), 8 / d.h)
            if m.grip <= 4 and not vise.input.is_down("SHIFT") then
                rx = math.max(rx, ry)
                ry = rx
            end
            d.w, d.h = d.w * rx, d.h * ry
            local nx, ny = Set.m_corner(d, o)
            d.x, d.y = d.x + ox - nx, d.y + oy - ny
        end
    end
    Set.m_take(d)
end
function Set.m_take(d: any) -- what is seen, back into the list
    local other = Set.m.other and d.s <= 1 -- the one on the other side of the car
    Set.m_change(function(to)
        to.s = if other then 1 - d.s else d.s
        to.x, to.y, to.t, to.w, to.h = if other then -d.x else d.x, d.y, if other then -d.t else d.t, d.w, d.h
    end)
    Set.m.other = other
end
function Set.m_up()
    Set.m.grip = nil
end
function Set.m_keys() -- the arrow keys push it a little. With Shift: more
    local m = Set.m
    local held = ""
    if page_no == 5 and m.q and not typing and not asking and Set.m_can() then
        for _, key in ipairs({ "LEFT", "RIGHT", "UP", "DOWN" }) do
            if vise.input.is_down(key) then
                held = key
            end
        end
    end
    local first = held ~= m.key
    m.key = held
    if held == "" or not (first or clock >= m.key_due) then
        return
    elseif first then
        Set.m_keep()
    end
    m.key_due = clock + (if first then 0.35 else 0.06)
    local by = if vise.input.is_down("SHIFT") then 0.025 else 0.0025
    local d = table.clone(m.v)
    -- the way it looks on the screen
    local best, most = { 0, 0 }, -1e9
    local wx, wy = if held == "RIGHT" then 1 elseif held == "LEFT" then -1 else 0, if held == "DOWN" then 1 elseif held == "UP" then -1 else 0
    local cx, cy = Set.m_see(d.s, d.x, d.y, m.zz)
    for _, way in ipairs({ { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } }) do
        local sx, sy = Set.m_see(d.s, d.x + way[1] * 0.1, d.y + way[2] * 0.1, m.zz)
        if cx and cy and sx and sy then
            local ex, ey = sx - cx, sy - cy
            local same = (ex * wx + ey * wy) / math.max(math.sqrt(ex * ex + ey * ey), 1e-3)
            if same > most then
                best, most = way, same
            end
        end
    end
    d.x, d.y = d.x + best[1] * by, d.y + best[2] * by
    Set.m_take(d)
end
function Set.m_put(one: any) -- a new decal, where you look
    local m = Set.m
    m.adding, m.view = false, nil
    if not m.f then
        m.note = "Get in the car first"
        return
    end
    -- the middle of what the menu leaves free
    local mx = if px + W * K / 2 > screen_w / 2 then px / 2 else (px + W * K + screen_w) / 2
    local my = screen_h / 2
    local len = math.sqrt(dot(m.c, m.c))
    local d = { new = true, key = one.key, name = one.name, pic = one.pic, s = 0, x = 0, y = 0, w = if one.ratio > 1 then 0.8 else 0.8 * one.ratio, h = 0, t = 0, o = 100, twin = 0, lock = false }
    d.h = d.w / one.ratio
    local most, hit_one = -1e9, false
    for s = 0, 4 do
        local g = m.grid[s]
        local way = dot(m.c, Set.M_AXES[s + 1][3]) / len
        if g and way > 0.1 then
            local x0, y0 = g.u0 + g.cell * g.nu / 2, g.v0 + g.cell * g.nv / 2
            local z0 = Set.m_depth(s, x0, y0, 30) or 0.8
            if way > most then
                most, d.s, d.x, d.y = way, s, x0, y0 -- if nothing better is found
            end
            for i = -2, 2 do -- around the middle of the view
                for j = -2, 2 do
                    local x, y, on = Set.m_body(s, mx + i * screen_w * 0.07, my + j * screen_h * 0.12, x0, y0, z0)
                    if on and x and y then
                        local here, a, b = Set.m_depth(s, x, y, 1), Set.m_depth(s, x + 0.15, y, 1), Set.m_depth(s, x, y + 0.15, 1)
                        local steep = if here and a and b then math.abs(a - here) + math.abs(b - here) else 0.3
                        for _, e in ipairs({ { -1, -1 }, { 1, -1 }, { -1, 1 }, { 1, 1 } }) do -- all of it should fit there
                            local far = Set.m_depth(s, x + e[1] * d.w * 0.45, y + e[2] * d.h * 0.45, 1)
                            steep += if here and far then math.max(0, math.abs(far - here) - 0.1) * 0.5 else 0.1
                        end
                        local score = 1 + math.min(way, 0.75) * 3 - steep * 3 - (math.abs(i) + math.abs(j)) * 0.07
                        if score > most then
                            most, hit_one, d.s, d.x, d.y = score, true, s, x, y
                        end
                    end
                end
            end
        end
    end
    if d.s >= 2 and (math.abs(d.x) < 0.3 or not hit_one) then
        d.x = 0
    end
    if d.s == 2 then -- the way you look at it
        local cx, cy = m.c[1], m.c[2]
        d.t = if math.abs(cy) >= math.abs(cx) then (if cy > 0 then 0 else 180) else (if cx > 0 then 90 else -90)
    end
    Set.m_keep()
    table.insert(m.list, d)
    m.sel, m.zz, m.note = #m.list, nil, ""
    Set.m_show()
end
function Set.m_button(id: string, p: string)
    local m = Set.m
    if id == "mlistmore" and p == "back" and Set.p_back() then
        if not m.wait then
            m.view, m.from, m.note = 0, 0, ""
        end
    elseif id == "mlistmore" then
        local by = if m.adding and m.view then 8 else 4
        m.from += if p == "on" then by else -by
    elseif m.adding and m.view and string.sub(id, 1, 5) == "mlist" then
        Set.p_tile(m.from + (tonumber(string.sub(p, 5)) or 99))
    elseif string.sub(id, 1, 5) == "mlist" then
        local i = Set.m_row(id)
        if i and m.adding then
            Set.m_put(m.lib[i])
        elseif i and not m.busy then
            m.sel, m.zz, m.note = i, nil, ""
        end
    elseif not Set.m_works(id) then
        return
    elseif id == "wmove" then
        Set.m_open(Set.w.list[Set.w.on].id)
    elseif id == "wnew" then
        Set.m_open("new")
    elseif id == "madd" and m.id == "" then
        Set.m_open("new")
    elseif id == "madd" then
        m.adding = not m.adding
        m.from, m.wait, m.note, m.view, Set.pk.want = 0, nil, "", nil, nil
        if m.adding and #Set.pk.list > 0 then
            m.view = 0
            Set.p_load() -- what was put in the folder since
        elseif m.adding then
            m.wait, m.busy_until = "decals", clock + 30
            Set.m_order("edit decals")
        end
    elseif id == "mcopy" then
        if #m.list >= 200 then
            m.note, m.note_until = "200 decals is the most one car can have", clock + 5
            return
        end
        Set.m_keep()
        local was = Set.m_now()
        local d = table.clone(was)
        d.new, d.i, d.changed, d.stir, d.flipped, d.before, d.lock = true, nil, nil, nil, nil, nil, false
        d.from = if was.new then was.from else was.i
        for _, by in ipairs({ { 0.3, 0 }, { -0.3, 0 }, { 0, 0.3 }, { 0, -0.3 }, { 0.1, 0 }, { -0.1, 0 } }) do -- a bit beside it, where there is a car
            local x, y = was.x + by[1] * math.clamp(was.w, 0.2, 1.5), was.y + by[2] * math.clamp(was.h, 0.2, 1.5)
            if Set.m_depth(was.s, x, y) then
                d.x, d.y = x, y
                break
            end
        end
        table.insert(m.list, d)
        m.sel, m.zz, m.note, m.note_until = #m.list, nil, "Copied. Drag it where you want it", clock + 5
        Set.m_show()
    elseif id == "mcolor" or id == "mcdone" then
        Set.c_open(id == "mcolor")
    elseif id == "mcswap" then
        Set.c_edit(function(c)
            c[1], c[2] = c[2], c[1]
        end)
    elseif id == "mflip" then
        Set.m_keep()
        Set.m_change(function(d)
            d.flags = (d.flags or 0) + (if Set.m_flip(d) then -1 else 1)
            d.flipped = true
        end)
    elseif id == "mtwin" then
        Set.m_keep()
        Set.m_change(function(d)
            d.twin = if d.twin > 0 then 0 else 1
        end)
    elseif id == "mglass" then
        Set.m_keep()
        Set.m_change(function(d)
            d.flags = (d.flags or 0) + (if Set.m_glass(d) then -16 else 16)
        end)
        if Set.m_glass(Set.m_now()) then
            m.note, m.note_until = "It goes over the windows too", clock + 5
        end
    elseif id == "mcover" then
        Set.m_keep()
        m.zz, m.z, m.grip = nil, nil, nil
        Set.m_change(function(d)
            local long = math.max(d.w, d.h)
            if d.twin == 3 then
                local b = d.before or { s = 2, x = 0, y = 0, w = d.w * 0.9 / long, h = d.h * 0.9 / long, t = 0, twin = 0 }
                d.s, d.x, d.y, d.w, d.h, d.t, d.twin, d.before = b.s, b.x, b.y, b.w, b.h, b.t, b.twin, nil
            else
                d.before = { s = d.s, x = d.x, y = d.y, w = d.w, h = d.h, t = d.t, twin = d.twin }
                d.s, d.x, d.y, d.w, d.h, d.t, d.twin = 2, 0, 0, d.w * 1.5 / long, d.h * 1.5 / long, 0, 3
            end
        end)
    elseif id == "mgone" then
        Set.m_keep()
        local d = table.remove(m.list, m.sel)
        if not d.new then
            table.insert(m.gone, d.i)
        end
        m.sel, m.zz = math.min(math.max(m.sel, 1), #m.list), nil
    elseif id == "mundo" then
        local u = table.remove(m.undo)
        m.list, m.gone, m.sel, m.zz, m.note = u.list, u.gone, u.sel, nil, ""
        Set.m_show()
    elseif id == "mpaint" then
        local orders = Set.m_changes()
        if orders then
            m.busy, m.busy_until, m.note = true, clock + 120, ""
            Set.m_give(orders)
        end
    end
    Set.m_fit()
end
function Set.m_picture(file: string, x: number, y: number, w: number, h: number, a: number): boolean
    local ui: any = vise.ui
    local lost = Set.m.lost
    if type(ui.draw_image) ~= "function" or (lost[file] or 0) >= 90 then
        return false
    end
    local ok, drawn = pcall(ui.draw_image, "vice_wraps/" .. file, x, y, w, h, 1, 1, 1, a)
    lost[file] = if ok and drawn then 0 else (lost[file] or 0) + 1
    return ok and drawn == true
end
function Set.m_draw(main: any, second: any, a: number) -- the box around the chosen one, on the car
    local m = Set.m
    local ui: any = vise.ui
    Set.m_look = { main, second, a }
    local q = m.q
    if not q or Set.m_live() then
        return
    end
    local function line(i: number, j: number, c: any, thick: number, solid: number)
        if q[i] and q[j] then
            ui.draw_line(q[i][1], q[i][2], q[j][1], q[j][2], c[1], c[2], c[3], solid * a, thick * K)
        end
    end
    local can = Set.m_can()
    local d = Set.m_now()
    if d and (d.new or d.changed) then -- its picture where it will be, as well as a flat picture can
        local ex, ey = q[2][1] - q[1][1], q[2][2] - q[1][2]
        local long, tall = math.sqrt(ex * ex + ey * ey), math.sqrt((q[4][1] - q[1][1]) ^ 2 + (q[4][2] - q[1][2]) ^ 2)
        local cx, cy = (q[1][1] + q[3][1]) / 2, (q[1][2] + q[3][2]) / 2
        -- the picture is 264 x 156 with room around the decal
        local ratio = d.w / d.h
        local w, h = long / math.min(1, 156 / 264 * ratio), tall / math.min(1, 264 / 156 / ratio)
        if ex < 0 or math.abs(ey) > math.abs(ex) * 0.27 then
            local k = math.min(1, 90 * K / math.max(w, h))
            w, h = w * k, h * k
        end
        if w > 4 and h > 4 and w < 4000 and h < 4000 then
            Set.m_picture(d.show or d.pic, cx - w / 2, cy - h / 2, w, h, a * 0.85 * math.clamp(d.o / 100, 0.15, 1))
        end
    end
    for _, pass in ipairs({ { { 0, 0, 0 }, 5, 0.5 }, { main, 2.4, if can then 1 else 0.5 } }) do
        for i = 1, 4 do
            line(i, i % 4 + 1, pass[1], pass[2], pass[3])
        end
        if can and not m.grip then
            line(5, 9, pass[1], pass[2], pass[3])
        end
    end
    if not can then
        return
    end
    local over = m.grip or Set.m_grip(pointer_x, pointer_y)
    for i = 9, 1, -1 do
        if q[i] and not (m.thin and i >= 5 and i <= 8) and (not m.grip or m.grip == i) then
            local r = (if over == i then 9.5 else 7.5) * K
            local c = if i == 9 then second else { 1, 1, 1 }
            ui.draw_rect(q[i][1] - r, q[i][2] - r, r * 2, r * 2, main[1], main[2], main[3], a, r)
            ui.draw_rect(q[i][1] - r * 0.66, q[i][2] - r * 0.66, r * 1.32, r * 1.32, c[1], c[2], c[3], a, r * 0.66)
        end
    end
end
function Set.w_drop(i: number, sure: boolean, key: string) -- the first click asks, the second deletes
    local one = Set.w.list[i]
    if not one or Set.dropping or Set.saving or Set.w.busy then
        return
    elseif not sure or Set.sure_wrap ~= one.id then
        Set.sure, Set.sure_until, Set.sure_wrap = key, clock + 4, one.id
        return
    end
    Set.dropping = one.id
    if i == Set.w.on then
        vise.events.emit("vicewraps:ask", { car = Set.w.car, pick = 0 }) -- off the car first
    end
    Set.m_order("drop " .. one.id)
end

Set.load()
Set.fit()
Set.fit_wraps()

-- The menu's size on this screen, and all of it (or while dragging, its top) kept on the screen.
local function fit_screen(top_only: boolean)
    local vw, vh = vise.ui.viewport_size()
    screen_w, screen_h = if vw > 0 then vw else 1920, if vh > 0 then vh else 1080
    K = menu.size / 100 * math.clamp(screen_h / 1080, 0.7, 3)
    K = math.min(K, screen_h / (math.max(PAGES[2].h, PAGES[4].h, Set.P_MAIN.h, 630) + 60), screen_w / W) -- the longest page has to fit
    px = math.clamp(px, 0, math.max(0, screen_w - W * K))
    py = math.clamp(py, 0, math.max(0, screen_h - (if top_only then HEAD else height()) * K))
end

local function show_number(v: number, unit: string): string
    local text = string.format(if unit == "%" or unit == "" then "%.0f" else "%.1f", v)
    return (if text == "-0.0" then "0.0" else text) .. (if unit == "%" then "%" elseif unit == "" then "" else " " .. unit)
end

local function set_number(id: string, v: number)
    local row = ROWS[id]
    if v ~= v or not row.set then
        return
    end
    row.set(math.clamp(v, low_of(row), high_of(row)))
    if not row.still then
        moved_at = clock
    end
end

local function end_typing(keep: boolean)
    local id = typing
    if asking then
        asking = false
        vise.events.emit("wtints:request", "typed")
    end
    if not id then
        return
    end
    typing = nil
    vise.events.emit("wtints:request", "typed")
    local one = Set.list[tonumber(string.match(id, "^setup(%d+)$") or "") or 0]
    if one then
        local name = string.match(typed, "^%s*(.-)%s*$") or ""
        if keep and name ~= "" and name ~= one.name then
            one.name = name
            Set.save()
            say("Now called " .. name)
        end
        return
    end
    local v = tonumber(typed)
    if keep and v then
        set_number(id, v)
    elseif keep and typed ~= "" then
        say("That isn't a number")
    end
end

local function slide(id: string, x: number)
    local row = ROWS[id]
    local low, high = low_of(row), high_of(row)
    local v = low + math.clamp((x - TRACK_X) / TRACK_W, 0, 1) * (high - low)
    v = math.floor(v * 2 + 0.5) / 2
    if low < 0 and math.abs(v) <= (high - low) / TRACK_W * 3 then
        v = 0 -- easy to find the middle again
    end
    set_number(id, v)
end

local KEYS: { [string]: string } = { MINUS = "-", SUBTRACT = "-", PERIOD = ".", DECIMAL = "." }
for d = 0, 9 do
    KEYS[tostring(d)] = tostring(d)
    KEYS["NUMPAD" .. d] = tostring(d)
end
Set.NAME_KEYS = { SPACE = " ", MINUS = "-", SUBTRACT = "-" }
for d = 0, 9 do
    Set.NAME_KEYS[tostring(d)] = tostring(d)
    Set.NAME_KEYS["NUMPAD" .. d] = tostring(d)
end
for c = string.byte("A"), string.byte("Z") do
    Set.NAME_KEYS[string.char(c)] = string.char(c)
end
-- The arrow keys push the sticker a little, the way you see it when you stand in front of it. With Shift: more.
Set.RIGHT, Set.UP = { -1, 1, -1, 1, 1 }, { 1, 1, -1, 1, 1 } -- which way that is on each side of the car
function Set.run_keys()
    local it = current()
    if not it or page_no ~= 1 or typing or asking or clock < busy_until then
        Set.key = ""
        return
    end
    local held = ""
    for _, key in ipairs({ "LEFT", "RIGHT", "UP", "DOWN" }) do
        if vise.input.is_down(key) then
            held = key
        end
    end
    local first = held ~= Set.key
    Set.key = held
    if held == "" or not (first or clock >= Set.key_due) then
        return
    end
    Set.key_due = clock + (if first then 0.35 else 0.06)
    local far = vise.input.is_down("SHIFT")
    local by = if menu.inches then (if far then 1 else 0.1) else (if far then 2.5 else 0.3)
    local id = if held == "UP" or held == "DOWN" then "up" else "along"
    local way = if id == "up" then Set.UP[it.s] else Set.RIGHT[it.s]
    if held == "LEFT" or held == "DOWN" then
        way = -way
    end
    set_number(id, math.floor(((ROWS[id].get :: any)() + by * way) * 10 + 0.5) / 10)
end
local function run_typing()
    if asking then
        if vise.input.just_pressed("ESCAPE") then
            end_typing(false)
            return
        end
        for key, name in pairs(OPEN_KEYS) do
            if vise.input.just_pressed(key) then
                if key == Set.other_key then
                    say(name .. " already opens Window Tints")
                    return
                end
                menu.key = key
                menu_changed()
                tell(false)
                end_typing(false)
                say(name .. " opens this menu now")
                return
            end
        end
        return
    elseif not typing then
        return
    end
    if vise.input.just_pressed("ENTER") then
        end_typing(true)
        return
    elseif vise.input.just_pressed("ESCAPE") then
        end_typing(false)
        return
    elseif vise.input.just_pressed("BACKSPACE") then
        typed = string.sub(typed, 1, -2)
    end
    local a_name = string.sub(typing :: string, 1, 5) == "setup"
    for key, char in pairs(if a_name then Set.NAME_KEYS else KEYS) do
        if vise.input.just_pressed(key) and #typed < (if a_name then 18 else 7) then
            -- a capital at the start of each word
            typed ..= if a_name and typed ~= "" and string.sub(typed, -1) ~= " " then string.lower(char) else char
        end
    end
end

-- What is at a place in the menu: the row or button, and which part of it.
local SWATCH = 34
local function hit(x: number, y: number): (string, string)
    LEFT_X = if page_no == 4 then 180 elseif page_no == 5 then 116 else 68
    TRACK_X = LEFT_X + BTN + 14
    TRACK_W = 374 - TRACK_X
    if x < 0 or x >= W or y < 0 or y >= height() then
        return "", ""
    elseif y < HEAD then
        return "", if x >= W - 48 then "close" else "title"
    elseif y < HEAD + 40 then
        local i = math.floor((x - 16) / ((W - 32) / Set.TABS)) + 1
        return "", if i >= 1 and i <= Set.TABS then "page" .. i else ""
    end
    for _, s in ipairs(PAGES[page_no].spots) do
        if s.kind ~= "card" and x >= s.x and x < s.x + s.w and y >= s.y and y < s.y + s.h then
            if s.kind == "button" then
                return s.id, "press"
            elseif s.kind == "car" then
                local u, v = (x - CAR_X) / CAR_W * 250, (y - s.y - 6) / CAR_W * 250
                for i, p in ipairs(SIDES_AT) do
                    if u >= p[3] and u < p[5] and v >= p[4] and v < p[6] then
                        return s.id, "pick" .. i
                    end
                end
                return s.id, ""
            elseif s.id == "m_two" then
                return s.id, if x < LEFT_X or x >= RIGHT_X then "" elseif Set.c.kind < 2 or x < (LEFT_X + RIGHT_X) / 2 then "ink101" else "ink102"
            elseif s.id == "m_inks" then
                local i = math.floor((x - LEFT_X) / ((RIGHT_X - LEFT_X) / #Set.INKS)) + 1
                return s.id, if i >= 1 and i <= #Set.INKS then "ink" .. i else ""
            elseif s.kind == "key" then
                return s.id, if x >= LEFT_X and x < RIGHT_X then "ask" else ""
            elseif s.kind == "colors" then
                local i = math.floor((x - LEFT_X) / SWATCH) + 1
                return s.id, if i >= 1 and i <= #PRESETS + 1 then "color" .. i else ""
            elseif s.kind == "chips" then
                local count = #(ROWS[s.id].options :: { string })
                local i = math.floor((x - LEFT_X) / ((RIGHT_X - LEFT_X) / count)) + 1
                return s.id, if i >= 1 and i <= count then "pick" .. i else ""
            end
            if s.id == "mlist1" and Set.m.adding and Set.m.view then
                local c, r = math.floor((x - 24) / 123), math.floor((y - s.y) / 97)
                return s.id, if c >= 0 and c < 4 and r >= 0 and r < 2 and Set.m.from + r * 4 + c + 1 <= Set.p_tiles() then "tile" .. r * 4 + c + 1 else ""
            elseif s.kind == "mlist" and s.id ~= "mlistmore" then
                return s.id, if x >= 26 and x < W - 26 and y < s.y + 41 and Set.m_row(s.id) then "choose" else ""
            elseif s.id == "wrapmore" or s.id == "mlistmore" then
                return s.id, if x >= 26 and x < 26 + BTN + (if s.id == "mlistmore" and Set.p_back() then 56 else 0) then "back" elseif x >= W - 26 - BTN and x < W - 26 then "on" else ""
            elseif s.kind == "wrap" then
                local i = Set.w_row(tonumber(string.sub(s.id, 5)) :: number)
                return s.id, if i and Set.w.list[i] and x >= W - 72 and x < W - 36 and y >= s.y + 17 and y < s.y + 53 then "wdrop" elseif i and i == Set.w.on and Set.w.list[i] and x >= W - 110 and x < W - 74 and y >= s.y + 17 and y < s.y + 53 then "wnext" elseif i and x >= 26 and x < W - 26 and y < s.y + 69 then "wear" else ""
            end
            if s.kind == "setup" then
                local i = tonumber(string.sub(s.id, 6)) :: number
                if not Set.list[i] then
                    return s.id, if i == #Set.list + 1 and x >= 26 and x < W - 26 and y < s.y + 48 then "keep" else ""
                end
                return s.id, if x < 26 or y >= s.y + 60 then "" elseif x < 386 then "put" elseif x < 426 then "name" elseif x < 466 then "again" elseif x < 510 then "drop" else ""
            elseif s.id == "which" and x >= RIGHT_X - BTN and x < RIGHT_X then
                return s.id, "flash"
            end
            local more = if s.id == "which" then RIGHT_X - BTN * 2 - 8 elseif s.kind == "number" then TRACK_X + TRACK_W + 14 else RIGHT_X - BTN
            if x >= LEFT_X and x < LEFT_X + BTN then
                return s.id, "less"
            elseif x >= more and x < more + BTN then
                return s.id, "more"
            elseif s.kind == "number" and x >= BOX_X and x < BOX_X + BOX_W then
                return s.id, "type"
            elseif s.kind == "number" and x >= TRACK_X - 8 and x < TRACK_X + TRACK_W + 8 then
                return s.id, "slide"
            end
            return s.id, ""
        end
    end
    return "", ""
end

vise.events.on("wtints:reply", function(payload: any)
    if visible and type(payload) == "table" and payload.kind == "mouse" then
        mouse = payload
    elseif visible and type(payload) == "table" and payload.kind == "nomouse" then
        say("The mouse can't be used with this runner")
    elseif type(payload) == "table" and payload.kind == "plate" and payload.car == plate_for and type(payload.plate) == "string" then
        plate_text = string.gsub(payload.plate, "%s+$", "")
    end
end)

local function set_open(open: boolean)
    end_typing(false)
    Set.sliding = nil
    visible, mouse, Set.last_press, holding, drag, hover, part, lease, opened = open, nil, nil, nil, nil, "", "", clock, clock
    if open then
        vise.events.emit("carmenus:open", "stickers") -- the tint menu closes
        if #Set.pk.list == 0 then
            Set.pk.loading = false -- it may not have answered yet
            Set.p_load()
        end
    end
    vise.events.emit("wtints:request", if open then "open" else "close")
    if open then
        fit_screen(false)
        px = if menu.x >= 0 then menu.x * screen_w else screen_w - W * K - 60 * K
        py = menu.y / 1080 * screen_h
        fit_screen(false)
    elseif menu_save_at then
        save_menu()
    end
end

vise.events.on("carmenus:open", function(who: any)
    if who == "tints" and visible then
        set_open(false)
    end
end)

local function step(id: string, by: number)
    local row = ROWS[id]
    if row.get then
        set_number(id, math.floor((row.get() + by * (row.by :: number)) * 10 + 0.5) / 10)
    else
        (row.step :: any)(by)
    end
end

local function press(id: string, p: string)
    local n = tonumber(string.match(p, "%d+$") or "") or 0
    local sure = Set.sure == id .. p and clock <= Set.sure_until
    Set.sure = ""
    if string.sub(id, 1, 2) == "m_" and id ~= "m_layer" and (p == "slide" or p == "type" or p == "less" or p == "more") then
        if not Set.m_can() then
            return
        elseif not (p == "type" and typing == id) then
            Set.m_keep()
        end
    end
    if string.sub(p, 1, 4) == "page" then
        if page_no == 5 then
            Set.m_leave()
        end
        Set.c_open(false)
        page_no = Set.ORDER[n]
        Set.w_ask = -10
        Set.m_fit()
    elseif string.sub(p, 1, 3) == "ink" then
        if n > 100 then
            Set.c.at = n - 100
        else
            Set.c_edit(function(c)
                c.kind = math.max(c.kind, 1)
                c[c.at] = Set.c_of(Set.INKS[n], c[c.at][1])
            end)
        end
    elseif p == "flash" then
        Set.flash()
    elseif id == "wmove" or id == "wnew" or string.sub(id, 1, 2) == "mu" or string.sub(id, 1, 5) == "mlist" or Set.m_press[id] then
        Set.m_button(id, p)
    elseif id == "wrapmore" then
        Set.w_from += if p == "on" then 5 else -5
        Set.fit_wraps()
    elseif p == "wnext" then
        if not Set.w.busy then
            Set.w_ask = clock
            vise.events.emit("vicewraps:next", {})
        end
    elseif p == "wdrop" then
        Set.w_drop(Set.w_row(tonumber(string.sub(id, 5)) :: number) or 0, sure, id .. p)
    elseif p == "wear" then
        local i = Set.w_row(tonumber(string.sub(id, 5)) :: number)
        if i and not Set.w.busy and i ~= Set.w.on then
            Set.w_ask = clock
            vise.events.emit("vicewraps:ask", { car = Set.w.car, pick = i })
        end
    elseif string.sub(id, 1, 5) == "setup" then
        local i = tonumber(string.sub(id, 6)) :: number
        if p == "name" then
            if typing ~= id then
                typing, typed = id, Set.list[i].name
                lease = clock
                keep_keys()
            end
        elseif p == "put" then
            if typing ~= id and #jobs < 3 then
                table.insert(jobs, "put " .. i)
            end
        elseif p ~= "keep" and not sure then
            Set.sure, Set.sure_until = id .. p, clock + 4
        else
            Set.press(i, p)
            Set.fit()
        end
    elseif id == "plain" then
        local x, y = menu.x, menu.y
        menu = plain_menu()
        menu.x, menu.y = x, y
        if menu.key == Set.other_key then
            menu.key = if Set.other_key == "HOME" then "END" else "HOME"
        end
        look_changed()
        say("The menu is back to how it came")
    elseif p == "press" then
        if #jobs < 3 then
            table.insert(jobs, id)
        end
    elseif string.sub(p, 1, 4) == "pick" then
        (ROWS[id].pick :: any)(n)
    elseif string.sub(p, 1, 5) == "color" then
        menu.gray = PRESETS[n] == nil
        menu.hue = PRESETS[n] or menu.hue
        look_changed()
    elseif p == "ask" then
        asking = true
        lease = clock
        keep_keys()
    elseif p == "slide" then
        Set.sliding = id
    elseif p == "type" and typing ~= id then
        typing, typed = id, ""
        lease = clock
        keep_keys()
    elseif p == "less" or p == "more" then
        step(id, if p == "more" then 1 else -1)
        holding, hold_due = id .. p, clock + 0.4
    end
end

local function run_mouse()
    local m = mouse
    if not m or m.usable ~= true then
        hover, part, holding, drag, Set.sliding = "", "", nil, nil, nil
        Set.m_drop()
        return
    end
    local sx = if m.w > 0 then screen_w / m.w else 1
    local sy = if m.h > 0 then screen_h / m.h else 1
    pointer_x, pointer_y = m.x * sx, m.y * sy
    if Set.last_press == nil then
        Set.last_press = m.press
    elseif m.press ~= Set.last_press then
        Set.last_press = m.press
        local cx, cy = m.px * sx, m.py * sy
        local id, p = hit((cx - px) / K, (cy - py) / K)
        if asking or (typing and not (p == "type" and id == typing)) then
            end_typing(true) -- clicking somewhere else keeps the number
        end
        if p == "close" then
            set_open(false)
            return
        elseif p == "title" then
            drag = { x = cx - px, y = cy - py }
        elseif p ~= "" then
            press(id, p)
            if p == "choose" then
                Set.m_hold(id, (cy - py) / K)
            end
        elseif id == "" and page_no == 5 and ((cx - px) / K < 0 or (cx - px) / K >= W or (cy - py) / K < 0 or (cy - py) / K >= height()) then
            Set.m_down(cx, cy)
        end
    end
    if not m.down then
        Set.m_up()
        Set.m_drop()
        if drag then -- it opens here from now on
            menu.x, menu.y = px / screen_w, py / screen_h * 1080
            menu_changed()
        end
        holding, drag, Set.sliding = nil, nil, nil
    elseif Set.m.grip then
        Set.m_drag(pointer_x, pointer_y)
    elseif Set.row_drag then
        Set.m_dragging((pointer_y - py) / K)
    elseif Set.sliding then
        slide(Set.sliding, (pointer_x - px) / K)
    elseif drag then
        px, py = pointer_x - drag.x, pointer_y - drag.y
    end
    fit_screen(drag ~= nil)
    hover, part = hit((pointer_x - px) / K, (pointer_y - py) / K)
    if m.down and holding and holding == hover .. part and clock >= hold_due then
        hold_due = clock + 0.08
        step(hover, if part == "more" then 1 else -1)
    end
end

vise.on_tick(function(dt: number)
    clock += math.clamp(dt, 0, 0.25)
    if vise.native.available() then
        born = born or clock
        frame = dt
        worst = math.max(worst, dt)
        if dt > usual * 1.5 then
            rough_at = clock
        end
        usual += (math.min(dt, 0.1) - usual) * math.clamp(dt / 2, 0, 0.2) -- over about 2 seconds
    end
    if not typing and not asking and clock >= busy_until and vise.input.just_pressed(menu.key) then
        set_open(not visible)
    end
    Set.m_lift()
    Set.m_saving()
    if visible then
        if clock - lease >= 0.25 then
            lease = clock
            vise.events.emit("wtints:request", "open")
            if typing or asking then
                keep_keys()
            end
        end
        if clear_until > 0 and clock > clear_until then
            clear_until = 0
            status = "Nothing was removed"
        end
        run_typing()
        Set.m_frame()
        run_mouse()
        Set.run_keys()
        Set.c_tick()
        Set.m_keys()
        Set.m_send()
                Set.run_wraps()
    end
    if menu_save_at and clock >= menu_save_at then
        save_menu()
    end
end)

-- Shows the stickers near the camera and hides the others. In the log: when that happened.
Set.shown_said = 0
local function hide_far()
    local ok, x, y, z = pcall(vise.native.call, "CAMERA::GET_FINAL_RENDERED_CAM_COORD", "->v3")
    if not ok or type(x) ~= "number" or type(y) ~= "number" or type(z) ~= "number" then
        return
    end
    local there: { [any]: boolean } = {}
    for _, c in pairs(cars) do
        local away = if c.list[1] then apart(place_of(c.veh), { x, y, z }) else math.huge
        for _, it in ipairs(c.list) do
            local props = it.h
            if props and away < math.huge then
                there[props] = true
                local hide = unseen[props] == true
                if away > shown_to then
                    hide = true
                elseif away < shown_to - 2 then
                    hide = false
                end
                if hide ~= (unseen[props] == true) then
                    unseen[props] = if hide then true else nil :: any
                    for _, e in ipairs(props) do
                        pcall(vise.native.call, "ENTITY::SET_ENTITY_VISIBLE", "h,b->", e, not hide and not bare[e])
                    end
                    if Set.shown_said < 30 then
                        Set.shown_said += 1
                        vise.log(string.format("[Decals] %s %s, the camera is %.0f m away", if hide then "hid" else "showed", name_of(it), away))
                    end
                end
            end
        end
    end
    for props in pairs(unseen) do
        if not there[props] then
            unseen[props] = nil :: any
        end
    end
end

vise.on_unload(function(reason)
    if menu_save_at then
        pcall(save_menu)
    end
    if typing or asking then
        pcall(vise.events.emit, "wtints:request", "typed")
    end
    if reason ~= "shutdown" then
        for _, c in pairs(cars) do
            for _, it in ipairs(c.list) do
                delete(it.h)
            end
        end
    end
    if visible then
        pcall(vise.events.emit, "wtints:request", "close")
    end
end)

local LETTERS = type((vise.ui :: any).draw_text_px) == "function" and type((vise.ui :: any).measure_text_px) == "function"
local VERSION = "0.24.0" -- of Vice Wraps: this menu and the other one
type Paint = { number }
-- The back, the cards, the buttons, how much a button changes under the mouse, the text, and the quieter text.
local PAINTS: { { back: Paint, card: Paint, button: Paint, hot: number, text: Paint, quiet: Paint, edge: Paint } } = {
    { back = { 0.070, 0.086, 0.114 }, card = { 0.105, 0.127, 0.165 }, button = { 0.170, 0.204, 0.259 }, hot = 0.07, text = { 0.94, 0.96, 0.98 }, quiet = { 0.60, 0.66, 0.74 }, edge = { 0.20, 0.24, 0.30 } },
    { back = { 0.020, 0.020, 0.024 }, card = { 0.065, 0.065, 0.072 }, button = { 0.140, 0.140, 0.152 }, hot = 0.08, text = { 0.96, 0.96, 0.97 }, quiet = { 0.62, 0.62, 0.65 }, edge = { 0.17, 0.17, 0.19 } },
    { back = { 0.900, 0.912, 0.930 }, card = { 0.985, 0.988, 0.993 }, button = { 0.835, 0.856, 0.888 }, hot = -0.07, text = { 0.09, 0.11, 0.15 }, quiet = { 0.36, 0.40, 0.47 }, edge = { 0.76, 0.79, 0.83 } },
}
local function color(hue: number, gray: boolean): Paint
    if gray then
        return if menu.look == 3 then { 0.30, 0.34, 0.41 } else { 0.90, 0.92, 0.95 }
    end
    local out = {}
    for i, turn in ipairs({ 0, 240, 120 }) do
        local h = math.abs((hue + turn) % 360 / 60 - 3) - 1
        out[i] = (1 - 0.74 * (1 - math.clamp(h, 0, 1))) * (if menu.look == 3 then 0.80 else 0.98)
    end
    return out
end
local function bright(c: Paint): number
    return 0.30 * c[1] + 0.59 * c[2] + 0.11 * c[3]
end
Set.cut_count = 0
local cut: { [string]: string } = {} -- texts that were too long, made to fit

vise.ui.on_hud(function()
    if not visible then
        return
    end
    local ui: any = vise.ui
    local paint = PAINTS[menu.look]
    local main = color(menu.hue, menu.gray)
    local on_main: Paint = if bright(main) > 0.56 then { 0.04, 0.05, 0.07 } else { 1, 1, 1 }
    local show = math.clamp((clock - opened) / 0.12, 0.15, 1)
    local function rect(x: number, y: number, w: number, h: number, c: Paint, round: number?, a: number?)
        ui.draw_rect(px + x * K, py + y * K, w * K, h * K, c[1], c[2], c[3], (a or 1) * show, (round or 0) * K)
    end
    local function ring(x: number, y: number, w: number, h: number, c: Paint, round: number, thick: number)
        if type(ui.draw_rect_outline) == "function" then
            ui.draw_rect_outline(px + x * K, py + y * K, w * K, h * K, c[1], c[2], c[3], show, round * K, math.max(1, thick * K))
        end
    end
    local function line(x1: number, y1: number, x2: number, y2: number, c: Paint, thick: number, a: number?)
        ui.draw_line(px + x1 * K, py + y1 * K, px + x2 * K, py + y2 * K, c[1], c[2], c[3], (a or 1) * show, thick * K)
    end
    local function width(text: string, size: number, weight: number): number
        local ok, w = pcall(if LETTERS then ui.measure_text_px else ui.measure_text, text, if LETTERS then size * K else nil, if LETTERS then weight else nil)
        return if ok and type(w) == "number" and w > 0 then w / K else #text * size * 0.5
    end
    -- y: the middle of the line. how: 0 starts at x, 1 has its middle there, 2 ends there. room: the most it may take.
    local function text(x: number, y: number, words: string, size: number, c: Paint, weight: number, how: number, room: number?, a: number?)
        if room then
            local key = words .. "|" .. size .. "|" .. math.floor(room) .. "|" .. math.floor(K * 100)
            local short = cut[key]
            if not short then
                short = words
                while #short > 1 and width(if short == words then words else short .. "...", size, weight) > room do
                    short = string.gsub(string.sub(short, 1, -2), "[\128-\255 ]+$", "")
                end
                short = if short == words then words else short .. "..."
                cut[key] = short
                Set.cut_count += 1
            end
            words = short
        end
        if LETTERS then
            ui.draw_text_px(px + x * K, py + (y - size * 0.5) * K, words, size * K, c[1], c[2], c[3], (a or 1) * show, weight, how)
        else
            ui.draw_text(px + (x - width(words, size, weight) * how / 2) * K, py + y * K - 8, words, c[1], c[2], c[3], (a or 1) * show)
        end
    end
    local function icon(name: string, x: number, y: number, size: number, c: Paint, a: number?)
        if not UI.icon(name, px + x * K, py + y * K, size * K, c, (a or 1) * show) then
            text(x, y, string.upper(string.sub(name, 1, 2)), 10, c, 2, 1, nil, a) -- without its pictures
        end
    end
    local second: Paint = if menu.gray then main else color(menu.hue + 45, false) -- what the main color fades into
    local function pill(x: number, y: number, w: number, h: number, round: number, a: number?)
        UI.glow(px + x * K, py + y * K, w * K, h * K, round * K, main, (a or 1) * show, K)
        UI.pill(px + x * K, py + y * K, w * K, h * K, round * K, main, second, (a or 1) * show)
    end
    local tint: Paint = UI.mix(paint.card, main, if menu.look == 3 then 0.16 else 0.22) -- behind the icons of rows
    local tip: { any }? = nil -- the name of what the mouse is on
    local mx, my = (pointer_x - px) / K, (pointer_y - py) / K
    local function chip(name: string, words: string, y: number, a: number, wordy: boolean)
        rect(27, y - 15, 30, 30, tint, 9, a)
        icon(name, 42, y, 17, main, a)
        if wordy then
            text(68, y, words, 14.5, paint.text, 0, 0, LEFT_X - 74, a)
        elseif mx >= 24 and mx < 62 and my >= y - 17 and my < y + 17 then
            tip = { words, 42, y - 15 }
        end
    end
    local function lit(c: Paint, hot: boolean): Paint
        local by = if hot then paint.hot else 0
        return { c[1] + by, c[2] + by, c[3] + by }
    end
    -- A small square button with an arrow, a minus or a plus on it.
    local function small(x: number, y: number, sign: string, hot: boolean, a: number)
        rect(x, y, BTN, 26, lit(paint.button, hot), 9, a)
        local cx, cy = x + BTN / 2, y + 13
        local c = if hot then main else paint.text
        if sign == "<" or sign == ">" then
            local d = if sign == "<" then 1 else -1
            line(cx + 2.5 * d, cy - 5, cx - 2.5 * d, cy, c, 2, a)
            line(cx - 2.5 * d, cy, cx + 2.5 * d, cy + 5, c, 2, a)
        else
            rect(cx - 5, cy - 1, 10, 2, c, 0, a)
            if sign == "+" then
                rect(cx - 1, cy - 5, 2, 10, c, 0, a)
            end
        end
    end

    if page_no == 5 then
        Set.m_draw(main, second, show)
    end
    local h = height()
    if Set.cut_count > 200 then
        Set.cut_count = 0
        table.clear(cut)
    end
    for i = 1, 3 do -- a soft shadow
        rect(-i * 3, -i * 3 + 4, W + i * 6, h + i * 6, { 0, 0, 0 }, 14 + i * 3, 0.10)
    end
    rect(0, 0, W, h, paint.back, 18, menu.solid / 100)
    ring(0, 0, W, h, paint.edge, 18, 1)

    -- top: the name, the car, and the cross
    local square = math.max(1, math.floor(3 * K + 0.25))
    local long = UI.logo(math.floor(px + 18 * K + 0.5), math.floor(py + 13 * K + 0.5), square, if menu.look == 3 then 0.88 else 1, show)
    UI.tag("DECALS", math.floor(px + W / 2 * K + 0.5), math.floor(py + 11 * K + 0.5), math.max(1, math.floor(2 * K + 0.5)), if menu.look == 3 then 0.88 else 1, show, clock)
    local worn = if Set.w_here() then Set.w.list[Set.w.on] else nil
    local count = if worn then tonumber(worn.decals) or 0 else 0
    text(W / 2, 41, VERSION .. "   " .. (if not Set.w_here() then "Car Decals" elseif count == 0 then "No decals on this car" elseif count == 1 then "1 decal on this car" else count .. " decals on this car"), 13, paint.quiet, 0, 1, W - 2 * (18 + long / K + 10))
    rect(W - 46, 13, 30, 30, if part == "close" then { 0.86, 0.24, 0.26 } else paint.card, 10)
    icon("x", W - 31, 28, 17, if part == "close" then { 1, 1, 1 } else paint.quiet)

    -- pages: the one that is open has its name beside the icon
    local each = (W - 32) / Set.TABS
    local groove: Paint = if menu.look == 3 then paint.button else UI.mix(paint.back, { 0, 0, 0 }, 0.35)
    rect(16, HEAD + 2, W - 32, 40, groove, 13)
    for i = 1, Set.TABS do
        local p = PAGES[Set.ORDER[i]]
        local x, on = 16 + (i - 1) * each, Set.ORDER[i] == page_no
        if on then
            pill(x + 4, HEAD + 6, each - 8, 32, 10)
            local w = width(p.name, 15, 2)
            icon(p.icon, x + each / 2 - w / 2 - 6, HEAD + 22, 18, on_main)
            text(x + each / 2 + 12, HEAD + 22, p.name, 15, on_main, 2, 1)
        else
            if part == "page" .. i then
                rect(x + 4, HEAD + 6, each - 8, 32, paint.button, 10)
                tip = { p.name, x + each / 2, HEAD + 6 }
            end
            icon(p.icon, x + each / 2, HEAD + 22, 19, if part == "page" .. i then paint.text else paint.quiet)
        end
    end

    local has = current() ~= nil
    if Set.sure ~= "" and clock > Set.sure_until then
        Set.sure = ""
    end
    -- a decal in the list; "up": it is being dragged
    local function decal_row(one: any, y: number, on: boolean, hot: boolean, up: boolean)
        if up then
            rect(22, y - 1, W - 44, 47, { 0, 0, 0 }, 12, 0.35)
        end
        rect(26, y + 1, W - 52, 41, if on then UI.mix(paint.card, main, if up then 0.4 else 0.24) else UI.mix(paint.card, paint.button, if hot then 0.9 else 0.45), 10)
        if on then
            ring(26, y + 1, W - 52, 41, main, 10, 1.5)
        end
        local far = if Set.m.adding then 0 else 14
        if far > 0 then -- something to take hold of
            for k = 0, 5 do
                rect(33 + k % 2 * 5, y + 14 + k // 2 * 5.5, 2.6, 2.6, if on or hot then paint.text else paint.quiet, 1.3, if on or hot then 0.9 else 0.6)
            end
        end
        rect(32 + far, y + 6, 54, 31, { 0.30, 0.33, 0.38 }, 6)
        Set.m_picture(one.show or one.pic, math.floor(px + (34 + far) * K), math.floor(py + (y + 6) * K), math.floor(50 * K), math.floor(30 * K), show)
        text(98 + far, y + 21.5, one.name, 14.5, paint.text, if on then 1 else 0, 0, W - 250 - far)
        local side = if Set.m.adding then "" elseif one.lock then "Locked" elseif one.new or one.changed then "Not painted yet" elseif Set.m_covers(one) then "Whole car" else Set.M_SIDE[one.s + 1]
        text(W - 38, y + 21.5, side, 12.5, if on or one.new or one.changed then main else paint.quiet, 0, 2)
    end
    for _, s in ipairs(PAGES[page_no].spots) do
        local row, id, y = ROWS[s.id], s.id, s.y
        local here = id ~= "" and hover == id
        local mid = y + s.h / 2
        if s.kind == "card" then
            rect(s.x, y, s.w, s.h, paint.card, 13)
        elseif s.kind == "car" then
            local on = if has then (row.which :: any)() else 0
            local x, top, wide = math.floor(px + CAR_X * K), math.floor(py + (y + 6) * K), CAR_W * K
            UI.car("car_body", x, top, wide, if menu.look == 3 then { 0.80, 0.84, 0.90 } else UI.mix(paint.button, paint.quiet, 0.28), (if has then 1 else 0.5) * show)
            for i, p in ipairs(SIDES_AT) do
                local hot = here and part == "pick" .. i
                if i == on or hot then
                    if not UI.car(p[1], x, top, wide, main, (if i == on then 1 else 0.45) * show) then -- without its pictures
                        ring(CAR_X + p[3] * CAR_W / 250, y + 6 + p[4] * CAR_W / 250, (p[5] - p[3]) * CAR_W / 250, (p[6] - p[4]) * CAR_W / 250, main, 6, 2)
                    end
                end
            end
            local shown = if here and part ~= "" then tonumber(string.sub(part, 5)) :: number else on
            local name = if SIDES_AT[shown] then SIDES_AT[shown][2] else "WHERE IT GOES"
            text(292, y + 46, name, 14.5, main, 2, 0, 220)
            text(292, y + 68, if has then "Click the part of the car" else "Add a decal first, then", 13.5, paint.quiet, 0, 0, 220)
            text(292, y + 85, if has then "the decal goes on" else "click where it goes", 13.5, paint.quiet, 0, 0, 220)
        elseif id == "mlist1" and Set.m.adding and Set.m.view then
            local m, pack = Set.m, Set.pk.list[Set.m.view]
            for q = 1, math.min(8, Set.p_tiles() - m.from) do
                local n = m.from + q
                local x, top = 26 + (q - 1) % 4 * 123, y + 2 + (q - 1) // 4 * 97
                local hot = here and part == "tile" .. q and not m.wait
                rect(x, top, 119, 93, UI.mix(paint.card, paint.button, if hot then 0.95 else 0.45), 10, if m.wait then 0.5 else 1)
                if hot then
                    ring(x, top, 119, 93, main, 10, 1.5)
                end
                local mine = m.view == 0 and n == 1
                rect(x + 5, top + 5, 109, 63, if mine then UI.mix(paint.card, main, 0.18) else { 0.36, 0.40, 0.46 }, 7, if m.wait then 0.5 else 1)
                local function show_one(d: any, dx: number, dy: number, dw: number, dh: number)
                    local w = math.min(dw, dh * d.ratio)
                    Set.p_picture(d.pic, math.floor(px + (x + dx + (dw - w) / 2) * K), math.floor(py + (top + dy + (dh - w / d.ratio) / 2) * K), math.floor(w * K + 0.5), math.floor(w / d.ratio * K + 0.5), (if m.wait then 0.5 else 1) * show)
                end
                local name = "My Decals"
                if mine then
                    icon("sticker", x + 59.5, top + 36, 28, main, if m.wait then 0.5 else 1)
                elseif m.view == 0 then
                    local one = Set.pk.list[n - 1]
                    name = one.name
                    for i = 1, math.min(4, #one.d) do
                        show_one(one.d[i], 9 + (i - 1) % 2 * 52, 8 + (i - 1) // 2 * 29, 49, 27)
                    end
                else
                    name = pack.d[n].name
                    show_one(pack.d[n], 10, 9, 99, 55)
                end
                text(x + 59.5, top + 80, name, 12.5, paint.text, if m.view == 0 then 1 else 0, 1, 111, if m.wait then 0.5 else 1)
            end
        elseif s.kind == "mlist" and id ~= "mlistmore" then
            local i = Set.m_row(id)
            local one = if i then Set.m_list()[i] else nil
            if one and s.h > 0 then
                local on = not Set.m.adding and Set.m.sel == i
                if on and Set.row_drag and Set.row_drag.on then -- its place, while it is in your hand
                    rect(26, y + 1, W - 52, 41, UI.mix(paint.card, { 0, 0, 0 }, 0.28), 10)
                else
                    decal_row(one, y, on, here and part == "choose" and not Set.row_drag, false)
                end
            elseif id == "mlist1" and s.h > 0 then
                text(W / 2, y + 21.5, if Set.m.wait then "One moment..." elseif Set.m.id == "" then Set.m_why() elseif Set.m.adding then "No decals in My Decals yet" else "Nothing on it yet. Click Add Decal", 14, paint.quiet, 0, 1)
            end
        elseif id == "mlistmore" then
            if s.h > 0 then
                local tiles = Set.m.adding and Set.m.view ~= nil
                local n, most, back = if tiles then Set.p_tiles() else #Set.m_list(), if tiles then 8 else 4, Set.p_back()
                if back then
                    small(26, y + 5, "<", here and part == "back", if Set.m.wait then 0.4 else 1)
                    text(62, mid, "Packs", 14, if here and part == "back" then main else paint.text, 0, 0, 60, if Set.m.wait then 0.4 else 1)
                elseif n > most then
                    small(26, y + 5, "<", here and part == "back", if Set.m.from > 0 then 1 else 0.4)
                end
                if n > most then
                    small(W - 26 - BTN, y + 5, ">", here and part == "on", if Set.m.from + most < n then 1 else 0.4)
                end
                local words = (Set.m.from + 1) .. " to " .. math.min(n, Set.m.from + most) .. " of " .. n
                if tiles then
                    local name = if Set.m.view == 0 then "Decal Packs" else Set.pk.list[Set.m.view].name
                    words = if n > most then name .. "   " .. words else name
                end
                text(W / 2, mid, words, 14, paint.quiet, 0, 1, 250)
            end
        elseif id == "wrapmore" then
            if s.h > 0 then
                local n = #Set.w.list
                small(26, y + 5, "<", here and part == "back", if Set.w_from > 0 then 1 else 0.4)
                small(W - 26 - BTN, y + 5, ">", here and part == "on", if Set.w_from + 5 < n then 1 else 0.4)
                text(W / 2, mid, (Set.w_from + 1) .. " to " .. math.min(n, Set.w_from + 5) .. " of " .. n, 14, paint.quiet, 0, 1)
            end
        elseif s.kind == "wrap" then
            local r = tonumber(string.sub(id, 5)) :: number
            local i = Set.w_row(r)
            local w = Set.w
            if i and s.h > 0 then
                local one, on, doing = w.list[i], w.on == i, w.doing == i
                rect(26, y + 1, W - 52, 69, if on then UI.mix(paint.card, main, 0.24) else UI.mix(paint.card, paint.button, if here and part == "wear" and not w.busy then 0.9 else 0.45), 11)
                if on or doing then
                    ring(26, y + 1, W - 52, 69, main, 11, if doing then 0.8 + 0.8 * math.abs(clock * 1.5 % 2 - 1) else 1.5)
                end
                local faint = if w.busy and not doing and not on then 0.55 else 1
                local x, top = math.floor(px + 36 * K), math.floor(py + (y + 9.5) * K)
                if not Set.w_picture(i, x, top, math.floor(118 * K), math.floor(52 * K), faint * show) then
                    UI.car("small_body", x + 15 * K, top + 4 * K, 88 * K, if menu.look == 3 then { 0.70, 0.75, 0.83 } else UI.mix(paint.button, paint.quiet, 0.42), faint * show)
                end
                text(170, y + 27, if one then one.name else "Your Own Paint", 15, paint.text, 1, 0, W - 290, faint)
                local more = if one then (if one.decals == 1 then "1 decal" else one.decals .. " decals") else "No wrap"
                text(170, y + 49, if doing then "Painting..." elseif on then "On this car" else more, 12.5, if on or doing then main else paint.quiet, 0, 0, W - 290, faint)
                if one and on then
                    local over = here and part == "wnext"
                    rect(W - 108, y + 20, 31, 31, lit(paint.button, over), 9, if w.busy then 0.45 else 1)
                    icon("refresh-cw", W - 92.5, y + 35.5, 16, paint.text, if w.busy then 0.45 else 1)
                    if over then
                        tip = { "Car looks wrong? Try another way", W - 93, y + 18 }
                    end
                end
                if one then
                    local over = here and part == "wdrop"
                    local ask = Set.sure == id .. "wdrop" and clock <= Set.sure_until
                    local hot = ask or over
                    rect(W - 70, y + 20, 31, 31, if hot then { 0.80, 0.22, 0.25 } else UI.mix(paint.card, { 0.95, 0.25, 0.25 }, 0.16), 9, if w.busy or Set.dropping then 0.45 else 1)
                    icon("trash-2", W - 54.5, y + 35.5, 16, if hot then { 1, 1, 1 } elseif menu.look == 3 then { 0.78, 0.16, 0.18 } else { 1, 0.45, 0.41 }, if w.busy or Set.dropping then 0.45 else 1)
                    if over then
                        tip = { if ask then "Click again: delete" else "Delete", W - 55, y + 18 }
                    end
                end
            elseif r == 1 and s.h > 100 then -- nothing to choose from
                local out = clock - Set.w_at < 3 and w.car == ""
                icon("car", W / 2, y + 62, 54, paint.quiet, 0.55)
                text(W / 2, y + 116, if clock - Set.w_at >= 3 then "Your wraps can't be shown" elseif out then "You're not in a car" else "No wraps for this car yet", 16.5, paint.text, 1, 1, W - 80)
                text(W / 2, y + 143, if clock - Set.w_at >= 3 then "scripts\\car_wraps.luau isn't running." elseif out then "Get in one to see the wraps you made for it." elseif w.name ~= "" then "Click New Wrap and put your own decals on it." else "This one can't have a wrap yet.", 13.5, paint.quiet, 0, 1, W - 80)
            end
        elseif s.kind == "setup" then
            local i = tonumber(string.sub(id, 6)) :: number
            local one = Set.list[i]
            if one then
                local on, writing = Set.worn(one), typing == id
                rect(26, y + 1, W - 52, 60, if on then UI.mix(paint.card, main, 0.24) else UI.mix(paint.card, paint.button, if here and part == "put" then 0.9 else 0.45), 11)
                if on then
                    ring(26, y + 1, W - 52, 60, main, 11, 1.5)
                end
                local x, top, wide = math.floor(px + 36 * K), math.floor(py + (y + 9) * K), 88 * K
                UI.car("small_body", x, top, wide, if menu.look == 3 then { 0.70, 0.75, 0.83 } else UI.mix(paint.button, paint.quiet, 0.42), show)
                local lights: { [number]: boolean } = {}
                for _, v in ipairs(one.list) do
                    if SIDES_AT[v.s] and not lights[v.s] then
                        lights[v.s] = true
                        UI.car("small_" .. string.sub(SIDES_AT[v.s][1], 4), x, top, wide, main, show)
                    end
                end
                if writing then
                    rect(134, y + 10, 240, 26, groove, 8)
                    ring(134, y + 10, 240, 26, main, 8, 2)
                end
                text(142, y + 23, if writing then typed .. (if clock % 1 < 0.5 then "|" else " ") else one.name, 15, paint.text, 1, 0, 236)
                text(142, y + 44, (if #one.list == 1 then "1 decal" else #one.list .. " decals") .. (if on then ", on this car" else ""), 12.5, if on then main else paint.quiet, 0, 0, 236)
                for k, b in ipairs({ { "name", "Rename", "pencil" }, { "again", "Replace with this car's decals", "refresh-cw" }, { "drop", "Delete", "trash-2" } }) do
                    local bx, over = 391 + (k - 1) * 40, here and part == b[1]
                    local ask = Set.sure == id .. b[1] and clock <= Set.sure_until
                    local red = k == 3
                    local back = if ask or (over and red) then { 0.80, 0.22, 0.25 } elseif red then UI.mix(paint.card, { 0.95, 0.25, 0.25 }, 0.16) else lit(paint.button, over)
                    rect(bx, y + 16, 31, 30, back, 9)
                    icon(b[3], bx + 15.5, y + 31, 16, if ask or (over and red) then { 1, 1, 1 } elseif red then (if menu.look == 3 then { 0.78, 0.16, 0.18 } else { 1, 0.45, 0.41 }) else paint.text)
                    if over then
                        tip = { if ask then "Click again: " .. string.lower(string.sub(b[2], 1, 1)) .. string.sub(b[2], 2) else b[2], bx + 15, y + 14 }
                    end
                end
            elseif i == #Set.list + 1 then
                rect(26, y + 1, W - 52, 46, if here and part == "keep" and has then paint.button else UI.mix(paint.back, paint.card, 0.35), 11, if has then 1 else 0.6)
                icon("plus", W / 2, y + 24, 19, main, if has then 1 else 0.45)
                if here and part == "keep" then
                    tip = { if has then "Save this car's decals as a setup" else "Put a decal on this car first", W / 2, y + 2 }
                end
            end
        elseif s.kind == "button" and s.h > 0 then
            local sure = id == "clear" and clock <= clear_until
            local works = if Set.m_press[id] then Set.m_works(id) else id == "add" or id == "plain" or has
            local big = id == "add" or ((id == "mpaint" or id == "wmove") and works)
            local back, front = lit(paint.button, here and works), paint.text
            if big then
                back, front = main, on_main
                if here then
                    back = { main[1] * 0.88, main[2] * 0.88, main[3] * 0.88 }
                end
            elseif sure or (here and works and (id == "remove" or id == "clear" or id == "mgone")) then
                back, front = { 0.80, 0.22, 0.25 }, { 1, 1, 1 }
            end
            local faint = if works then 1 else 0.45
            if big and not here then
                pill(s.x, y, s.w, s.h, 13)
            else
                if (id == "remove" or id == "clear" or id == "mgone") and back ~= front and not (sure or (here and works)) then
                    back, front = UI.mix(paint.card, { 0.95, 0.25, 0.25 }, 0.16), if menu.look == 3 then { 0.78, 0.16, 0.18 } else { 1, 0.45, 0.41 }
                end
                rect(s.x, y, s.w, s.h, back, 13, if works then 1 else 0.5)
            end
            if works and ((id == "mflip" and Set.m_flip(Set.m_now())) or (id == "mtwin" and Set.m_now().twin > 0) or (id == "mglass" and Set.m_glass(Set.m_now())) or (id == "mcover" and Set.m_covers(Set.m_now()))) then
                back = UI.mix(paint.card, main, 0.45)
                rect(s.x, y, s.w, s.h, back, 13)
            end
            local words = if sure then "Sure?" elseif id == "madd" and Set.m.adding then "Never Mind" elseif id == "madd" and Set.m.id == "" and Set.w.on <= 0 then "New Wrap" elseif id == "mpaint" and Set.m.busy then "Painting..." else s.text or ""
            if s.words then
                local w = math.min(width(words, 15, 2), s.w - 40)
                icon(s.icon or "", s.x + s.w / 2 - w / 2 - 5, mid, 18, front, faint)
                text(s.x + s.w / 2 + 11, mid, words, 15, front, 2, 1, s.w - 38, faint)
            else
                icon(s.icon or "", s.x + s.w / 2, mid, 20, front, faint)
            end
            if here and (not s.words or id == "clear") then
                tip = { if id ~= "clear" then words elseif sure then "Click again to remove all" else "Remove all decals", s.x + s.w / 2, y }
            end
        elseif s.kind ~= "button" then
            local label = if row then row.label elseif id == "m_two" then "Color" elseif id == "m_inks" then "Pick" elseif s.kind == "colors" then "Color" else "Opens With"
            local a = if string.sub(id, 1, 2) == "m_" then (if not Set.m_can() or (id == "m_way" and Set.c.kind ~= 2) or (id ~= "m_way" and ROWS.m_style and Set.c.kind == 0 and (s.kind == "inks" or id == "m_hue" or id == "m_vivid" or id == "m_bright" or id == "m_detail")) then 0.4 else 1) elseif id == "along" or id == "up" or id == "spin" or id == "where" or id == "which" then (if has then 1 else 0.4) else 1
            local icons: any = { which = "layers", picture = "image", size = "ruler", along = "move-horizontal", up = "move-vertical", spin = "rotate-cw", colors = "palette", hue = "palette",
                m_layer = "layers", m_size = "scaling", m_turn = "rotate-cw", m_solid = "droplet", m_style = "palette", m_two = "droplet", m_inks = "brush", m_hue = "palette", m_vivid = "sparkles", m_bright = "lightbulb", m_way = "rotate-cw", m_detail = "layers", look = "sun-moon", solid = "droplet", size_of = "scaling", key = "keyboard", units = "ruler", tips = "message-circle-question-mark", shine = "car-window", far = "eye-off", shape = "car" }
            chip(icons[id] or icons[s.kind] or "settings", label, mid, a, page_no >= 4)
            if id == "m_two" then -- the color it has, or both and what is between them
                local c, wide = Set.c, RIGHT_X - LEFT_X
                local one, two = Set.c_rgb(c[1]), Set.c_rgb(c[2])
                rect(LEFT_X, y + 4, wide, 28, one, 9, a)
                if c.kind > 1 then
                    rect(LEFT_X + wide / 2, y + 4, wide / 2, 28, two, 9, a)
                    for i = 0, 39 do
                        rect(LEFT_X + 12 + i * (wide - 24) / 40, y + 4, (wide - 24) / 40 + 0.6, 28, UI.mix(one, two, (i + 0.5) / 40), 0, a)
                    end
                end
                ring(LEFT_X, y + 4, wide, 28, paint.edge, 9, 1)
                local function mark(x: number, w: number, words: string, col: any, on: boolean)
                    local ink: Paint = if bright(col) > 0.5 then { 0.05, 0.05, 0.06 } else { 1, 1, 1 }
                    text(x + w / 2, mid, words, 13, ink, if on then 2 else 0, 1, w - 12, a)
                    if on or (here and part ~= "") then
                        ring(x + 2, y + 6, w - 4, 24, if on then main else paint.quiet, 7, if on then 2.5 else 1)
                    end
                end
                if c.kind > 1 then
                    mark(LEFT_X, 112, if c.kind == 3 then "Middle" else "First", one, c.at == 1)
                    mark(RIGHT_X - 112, 112, if c.kind == 3 then "Outside" else "Second", two, c.at == 2)
                elseif c.kind == 1 then
                    mark(LEFT_X, wide, "#" .. string.upper(Set.c_hex(c[1])), one, false)
                else
                    mark(LEFT_X, wide, "Pick a color", one, false)
                end
            elseif s.kind == "inks" then
                local each_one = (RIGHT_X - LEFT_X) / #Set.INKS
                local now = Set.c_hex(Set.c[Set.c.at])
                for i, hex in ipairs(Set.INKS) do
                    local cx, on = LEFT_X + (i - 0.5) * each_one, Set.c.kind > 0 and hex == now
                    local hot = here and part == "ink" .. i
                    local big = if on or hot then 11 else 9.5
                    rect(cx - big, mid - big, big * 2, big * 2, Set.c_rgb(Set.c_of(hex)), big, if Set.m_can() then 1 else 0.4)
                    ring(cx - big, mid - big, big * 2, big * 2, paint.edge, big, 1)
                    if on then
                        ring(cx - 14, mid - 14, 28, 28, paint.text, 14, 2)
                    end
                    if hot then
                        tip = { Set.C_NAMES[i], cx, y + 4 }
                    end
                end
            elseif s.kind == "chips" then
                local options, on = row.options :: { string }, (row.which :: any)()
                local w = (RIGHT_X - LEFT_X) / #options
                rect(LEFT_X, y + 4, RIGHT_X - LEFT_X, 28, groove, 9, a)
                for i, name in ipairs(options) do
                    local x = LEFT_X + (i - 1) * w
                    if i == on or (here and part == "pick" .. i) then
                        rect(x + 2, y + 6, w - 4, 24, if i == on then main else paint.button, 7, a)
                    end
                    text(x + w / 2, mid, name, 14, if i == on then on_main else paint.text, if i == on then 1 else 0, 1, w - 8, a)
                end
            elseif s.kind == "colors" then
                for i = 1, #PRESETS + 1 do
                    local gray = PRESETS[i] == nil
                    local cx = LEFT_X + (i - 0.5) * SWATCH
                    local on = if gray then menu.gray else not menu.gray and menu.hue == PRESETS[i]
                    local big = if on or (here and part == "color" .. i) then 11 else 9.5
                    rect(cx - big, mid - big, big * 2, big * 2, color(PRESETS[i] or 0, gray), big)
                    if on then
                        ring(cx - 15, mid - 15, 30, 30, paint.text, 15, 2)
                    end
                end
            elseif s.kind == "key" then
                rect(LEFT_X, y + 4, RIGHT_X - LEFT_X, 28, if asking then main else lit(paint.button, here and part == "ask"), 8)
                text((LEFT_X + RIGHT_X) / 2, mid, if asking then "Press a key...  Esc cancels" else OPEN_KEYS[menu.key] or menu.key, 14, if asking then on_main else paint.text, 1, 1)
            elseif s.kind == "step" then
                small(LEFT_X, y + 5, "<", here and part == "less", a)
                local right = if id == "which" then RIGHT_X - BTN - 8 else RIGHT_X
                small(right - BTN, y + 5, ">", here and part == "more", a)
                text((LEFT_X + right) / 2, mid, (row.value :: any)(), 15, paint.text, 1, 1, right - LEFT_X - BTN * 2 - 16, a)
                if id == "which" then
                    local on = has and Set.blink ~= nil
                    rect(RIGHT_X - BTN, y + 5, BTN, 26, if on then main else UI.mix(paint.card, main, if here and part == "flash" then 0.5 else 0.3), 9, a)
                    icon("zap", RIGHT_X - BTN / 2, mid - 0.5, 16, if on then on_main else main, a)
                    if here and part == "flash" then
                        tip = { "Blink it", RIGHT_X - BTN / 2, y + 5 }
                    end
                end
            else
                local low, high, v = low_of(row), high_of(row), (row.get :: any)()
                local knob = TRACK_X + (math.clamp(v, low, high) - low) / (high - low) * TRACK_W
                local from = TRACK_X + (if low < 0 then TRACK_W / 2 else 0)
                small(LEFT_X, y + 5, "-", here and part == "less", a)
                small(TRACK_X + TRACK_W + 14, y + 5, "+", here and part == "more", a)
                if id == "m_hue" or id == "m_vivid" or id == "m_bright" then -- what each place on it would give
                    local c = Set.c[Set.c.at]
                    for i = 0, 31 do
                        local k = (i + 0.5) / 32
                        rect(TRACK_X + i * TRACK_W / 32, mid - 3, TRACK_W / 32 + 0.5, 6, Set.c_rgb(if id == "m_hue" then { k * 360, 90, 100 } elseif id == "m_vivid" then { c[1], k * 100, math.max(c[3], 35) } else { c[1], c[2], k * 100 }), 0, a)
                    end
                elseif id == "hue" then
                    for i = 0, 31 do
                        rect(TRACK_X + i * TRACK_W / 32, mid - 3, TRACK_W / 32 + 0.5, 6, color(i * 360 / 32, false))
                    end
                else
                    rect(TRACK_X, mid - 2.5, TRACK_W, 5, paint.button, 2.5, a)
                    if low < 0 then
                        rect(from - 1, mid - 6, 2, 12, paint.button, 1, a)
                    end
                    rect(math.min(knob, from), mid - 2.5, math.abs(knob - from), 5, main, 2.5, a)
                end
                local held = Set.sliding == id or (here and part == "slide")
                local big = if held then 9 else 7.5
                rect(knob - big - 3, mid - big - 3, big * 2 + 6, big * 2 + 6, main, big + 3, (if held then 0.35 else 0.18) * a)
                rect(knob - big, mid - big, big * 2, big * 2, if menu.look == 3 then { 0.20, 0.24, 0.30 } else { 1, 1, 1 }, big, a)
                local on = typing == id
                rect(BOX_X, y + 5, BOX_W, 26, if here and part == "type" then paint.button else groove, 9, a)
                if on then
                    ring(BOX_X, y + 5, BOX_W, 26, main, 9, 2)
                end
                text(BOX_X + BOX_W / 2, mid, if on then typed .. (if clock % 1 < 0.5 then "|" else " ") else show_number(v, unit_of(row)), 14, paint.text, 1, 1, BOX_W - 8, a)
            end
        end
    end
    if page_no == 5 and Set.row_drag and Set.row_drag.on and Set.m_now() then
        decal_row(Set.m_now(), Set.row_drag.y, true, true, true)
    end

    -- bottom: what just happened, and how it works
    local y = PAGES[page_no].h
    rect(18, y + 3, 11, 11, main, 5.5, 0.25)
    rect(20, y + 5, 7, 7, main, 3.5)
    text(34, y + 8, if page_no == 2 then Set.w_words() elseif page_no == 5 then Set.m_words() else status, 14, paint.text, 0, 0, W - 54)
    if menu.tips and page_no == 1 and not typing and has then
        for i, d in ipairs({ { -1, 0 }, { 0, -1 }, { 0, 1 }, { 1, 0 } }) do -- the arrow keys
            local x = 18 + (i - 1) * 27
            local cx, cy = x + 12, y + 31
            rect(x, y + 20, 24, 22, groove, 6)
            ring(x, y + 20, 24, 22, paint.edge, 6, 1)
            line(cx - d[1] * 4.5, cy - d[2] * 4.5, cx + d[1] * 4.5, cy + d[2] * 4.5, paint.text, 1.5)
            line(cx + d[1] * 4.5, cy + d[2] * 4.5, cx + d[1] * 1 + d[2] * 3.5, cy + d[2] * 1 + d[1] * 3.5, paint.text, 1.5)
            line(cx + d[1] * 4.5, cy + d[2] * 4.5, cx + d[1] * 1 - d[2] * 3.5, cy + d[2] * 1 - d[1] * 3.5, paint.text, 1.5)
        end
        text(133, y + 31, "nudge", 12.5, paint.quiet, 0, 0)
        rect(177, y + 20, 42, 22, groove, 6)
        ring(177, y + 20, 42, 22, paint.edge, 6, 1)
        text(198, y + 31, "Shift", 12.5, paint.text, 0, 1)
        text(227, y + 31, "more", 12.5, paint.quiet, 0, 0)
        text(W - 20, y + 31, "Hold right mouse to look around", 12.5, paint.quiet, 0, 2)
    elseif menu.tips then
        text(20, y + 30, if typing and string.sub(typing, 1, 5) == "setup" then "Type a name, then Enter.  Esc cancels" elseif page_no == 5 then (if Set.m.id == "" then "These are the decals of the wrap your car wears" elseif PAGES[5] == Set.P_COLOR then (if Set.c.kind == 0 then "The colors the picture came with" elseif Set.c.kind > 1 then "Click an end of the bar to change that color" else "Drag the box on the car, or click another decal") elseif Set.m.adding then "Your own pack: a folder of pictures in Decal Packs" elseif Set.m_covers(Set.m_now()) then "It covers the whole car. Drag on the car to slide it" else "Drag the box on the car. Hold right mouse to look around") elseif page_no == 2 then (if #Set.w.list > 0 then "Click a wrap to put it on this car" else "Wraps are made in Decal Designer") elseif page_no == 3 and not typing then "Click a setup to put all of its decals on this car" elseif typing then "Type a number, then Enter.  Esc cancels" else "Click a number to type it.  Hold right mouse to look around.  Drag the top to move this", 12.5, paint.quiet, 0, 0, W - 40)
    end
    if UI.missing then
        text(W - 20, y + 8, "Copy scripts\\vice_wraps for the icons", 12, { 1, 0.5, 0.45 }, 1, 2)
    end
    if tip then
        local w = width(tip[1], 13, 1) + 20
        local x = math.clamp(tip[2] - w / 2, 8, W - w - 8)
        rect(x, tip[3] - 31, w, 25, paint.text, 8)
        text(x + w / 2, tip[3] - 18.5, tip[1], 13, paint.back, 1, 1)
    end
    local m = mouse
    if m and m.usable == true and m.look ~= true then
        local z = math.max(1, K)
        for i = 0, math.floor(16 * z) do
            local w = math.min(i / z, 11) * 0.8 * z
            ui.draw_line(pointer_x - 1, pointer_y + i, pointer_x + w + 2, pointer_y + i, 0, 0, 0, 1)
        end
        for i = math.floor(2 * z), math.floor(14 * z) do
            local w = math.min(i / z, 11) * 0.8 * z
            ui.draw_line(pointer_x + 0.5, pointer_y + i, pointer_x + w - 0.5, pointer_y + i, 1, 1, 1, 1)
        end
    end
end)
