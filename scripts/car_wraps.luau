-- Vice Wraps, car wraps: puts the wraps you made in Decal Designer on the car you sit in, as real paint.
-- GTA VI 1.0.2.1, VISE, offline story mode. The Wraps page of the Decals menu (decal_test.luau) shows them and says
-- which one; plugins/vice-wraps.asi does the work.
local Vehicle = require("vehicle_helpers")
type Wrap = { id: string, stamp: string?, car: string, model: string, color: string, mask: string, tint: string?, name: string, decals: number?, glass: string? }

local NAMES: { [string]: string } = {}
do
    local ok, all = pcall(function()
        return require("car_names")
    end)
    if ok and type(all) == "table" then
        NAMES = all :: any
    end
end
local wraps: { Wrap } = {} -- the plugin sends them
local got_list = false

local clock, shown_until, asked = 0, 0, nil :: number?
local a, b = "", ""
local on: { [string]: number } = {} -- car -> which of its wraps it wears
local looked: { [string]: string } = {} -- car -> its model and plate, "" when it has no plate that can be read
local plate_for, plate_text = nil :: string?, nil :: string?
local kept: { [string]: string } = {} -- model and plate -> the wrap it wore last time
do
    local ok, all = pcall(vise.storage.get, "wraps")
    if ok and type(all) == "table" then
        for _, one in all :: any do -- a list, newest last
            if type(one) == "table" and type(one.car) == "string" and type(one.id) == "string" then
                kept[one.car] = one.id
            end
        end
    end
end
local pending: { key: string, at: number }? = nil
local told, told_ready, told_watch = false, false, false
local menu_until = 0 -- the Wraps page is open until then, unless it asks again
local here: string? = nil -- the car you sit in
local here_veh: string? = nil
local here_model, note, failed = "", "", false
-- Cars around you that wore a wrap last time get it back too, before you get in: car -> which one, while that is being done.
local near: { [string]: { at: number, id: string, veh: string, stop: number } } = {}
local near_tries: { [string]: number } = {}
local near_veh: { [string]: string } = {}
local in_world: number? = nil -- since when you are there

local function show(title: string, text: string, seconds: number)
    a, b, shown_until = title, text, clock + seconds
end

-- ---------------------------------------------------------------------------
-- Decals on the windows: thin sheets Vice Wraps.exe made for this car, each a prop pinned to it.
-- ---------------------------------------------------------------------------
type Sheet = { e: string, kind: string, hidden: boolean, at: { number }, seen: boolean, missed: number, gone: boolean, look: number, told: string, n: number, on: any, tries: number, next: number }
type Film = { veh: string, list: { Sheet }, whole: { [number]: boolean }, what: string, id: string, again: number, look: number, name: string, drawn: number, asked: number, swaps: { [number]: string }, redo: boolean, next_ask: number, rest: number? }
type Pane = { side: string, bones: { { i: number, y: number, top: number, moved: boolean } }, low: boolean }
local films: { [string]: Film } = {} -- car -> what is on its windows
local wanted: { [string]: { veh: string, glass: string, id: string? } } = {}
local making: Film? = nil -- not on yet
-- How the sheets are drawn: 1 like a hard part of the car, in front of the glass, 2 as a sticker drawn before it, 3 as before 0.21.5, under
-- the tint of the glass. Which one the game likes can't be told from outside, so the menu has all three. "trying" is kept
-- while a new one is on for the first seconds: if it is still there at the start, the game went down with it.
local KINDS = { "_e", "_d", "" }
local shine, trying, trying_until = 1, false, 0
local proven: { [number]: boolean } = { [3] = true }
do
    local ok, one = pcall(vise.storage.get, "shine2")
    if ok and type(one) == "table" and KINDS[one.kind] then
        shine = if one.trying == true then 3 else one.kind
        for i = 1, 2 do
            proven[i] = type(one.proven) == "table" and one.proven[i] == true
        end
    end
end
local function keep_shine()
    pcall(vise.storage.set, "shine2", { kind = shine, trying = trying, proven = { proven[1] == true, proven[2] == true } })
end
local moving_until = 0 -- decals are being moved in the menu: they are drawn there, without the sheets
local MISSION: boolean? = nil
local function native(name: string, how: string, ...: any): (boolean, any, any, any)
    return pcall(vise.native.call, name, how, ...)
end
local function there(e: string): boolean
    if not vise.native.handle_valid(e) then
        return false
    end
    local ok, yes = native("ENTITY::DOES_ENTITY_EXIST", "h->b", e)
    return ok and yes == true
end
local function clear(film: Film?)
    for _, s in if film then film.list else {} do
        if there(s.e) then
            native("ENTITY::DETACH_ENTITY", "h,b,b->", s.e, false, false)
            native("OBJECT::DELETE_OBJECT", "buf->", buffer.fromstring(s.e))
        end
    end
end
local function take_off(key: string)
    local film = films[key]
    films[key] = nil
    clear(film)
end
local function pin(veh: string, e: string, p: { number })
    native("ENTITY::ATTACH_ENTITY_TO_ENTITY", "h,h,i32,v3,v3,b,b,b,b,i32->", e, veh, -1, p[1], p[2], p[3], 0, 0, 0, false, false, false, false, 2)
end
local function model_hex(veh: string): string
    local ok, m = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
    local s = if ok and m then (string.gsub(tostring(m), "^0[xX]", "")) else "0"
    return string.upper(string.rep("0", math.max(0, 16 - #s)) .. s)
end
local WINDOWS = { L = { 0, 2 }, R = { 1, 3 }, B = { 7 }, W = { 6 }, T = {} } :: { [string]: { number } }
local DOORS = { L = { 0, 2 }, R = { 1, 3 }, B = { 5 }, W = {}, T = {} } :: { [string]: { number } }
local function intact(veh: string): { [number]: boolean }
    local out: { [number]: boolean } = {}
    for i = 0, 7 do
        local ok, yes = native("VEHICLE::IS_VEHICLE_WINDOW_INTACT", "h,i32->b", veh, i)
        out[i] = ok and yes == true
    end
    return out
end
local function new_sheet(veh: string, hash: any): string?
    local ok, x, y, z = native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", veh, 0, 0, 5)
    if not ok or type(x) ~= "number" then
        return nil
    end
    local made, taken = native("VISE::_CREATE_OBJECT", "u64,v3,b->i32", hash, x, y, z, false)
    for _ = 1, if made and taken == 1 then 80 else 0 do
        WAIT(25)
        local loaded, yes = native("STREAMING::HAS_MODEL_LOADED", "u64->b", hash)
        if not loaded or yes ~= false then
            for _, mission in { MISSION ~= false, MISSION == false } do
                local got, h = native("OBJECT::GET_CLOSEST_OBJECT_OF_TYPE", "v3,f32,u64,u64,b->h", x, y, z, 3, hash, 0, mission)
                if got and type(h) == "string" and there(h) then
                    MISSION = mission
                    return h
                end
            end
        end
    end
    return nil
end
-- What is on stays until the new one is, and when nothing changed on the windows it isn't touched at all.
local function put_on(key: string, veh: string, glass: string, id: string)
    local old = films[key]
    local what = glass .. " " .. shine
    if old and old.veh == veh and old.what == what and not old.redo then
        local all = #old.list > 0
        for _, s in old.list do
            all = all and there(s.e)
        end
        if all then
            vise.log("[Vice Wraps] windows: as they were")
            return
        end
    end
    if old and old.id ~= id then
        take_off(key) -- another wrap
    end
    local name, rest = string.match(glass, "^([%w_]+)|(.*)$")
    if not name then
        take_off(key)
        return
    end
    local sheets: { { kind: string, at: { number }, hash: any, n: number } } = {}
    local n = 0
    for kind, x, y, z in string.gmatch(rest, "(%a) (%S+) (%S+) ([^;%s]+);") do
        if string.upper(kind) == kind then -- a small letter: a piece without anything on it
            table.insert(sheets, { kind = kind, at = { tonumber(x) or 0, tonumber(y) or 0, tonumber(z) or 0 }, hash = vise.mm3_64(name .. "_" .. n .. KINDS[shine]), n = n })
        end
        n += 1
    end
    for _, s in sheets do
        local asked_, known = native("STREAMING::IS_MODEL_VALID", "u64->b", s.hash)
        if asked_ and known == false then
            vise.log("[Vice Wraps] windows: the game doesn't know " .. name .. " yet")
            show("The windows aren't ready yet", "Their decals show the next time you start the game", 10)
            return
        end
    end
    if not proven[shine] and not trying then
        trying, trying_until = true, clock + 12
        keep_shine()
    end
    local film: Film = { veh = veh, list = {}, whole = intact(veh), what = what, id = id, again = if old and old.what == what then old.again + 1 else 0, look = clock + 2, name = name, drawn = 0, asked = 0, swaps = {}, redo = false, next_ask = 0 }
    making = film
    if old and old.what == what then
        take_off(key) -- the same models: the old ones would be found in place of the new
    end
    local missing = 0
    for _, s in sheets do
        if not there(veh) then
            break
        end
        local e = new_sheet(veh, s.hash)
        if e then
            native("ENTITY::SET_ENTITY_COLLISION", "h,b,b,b->", e, false, false, false)
            pin(veh, e, s.at)
            table.insert(film.list, { e = e, kind = s.kind, hidden = false, at = s.at, seen = false, missed = 0, gone = false, look = 0, told = "", n = s.n, on = nil, tries = 0, next = 0 })
        else
            missing += 1
        end
    end
    vise.log(string.format("[Vice Wraps] windows: %d of %d sheets on, %s, shine %d", #film.list, #sheets, name, shine))
    making = nil
    if missing > 0 and #film.list == 0 then
        return
    end
    take_off(key)
    films[key] = film
end
-- The game calls a window that is only cracked broken too. So a short line goes through the middle of the sheet, from outside in:
-- does it still meet glass there? Where it doesn't, the glass of a side or the back is gone. A windshield stays in its frame
-- when it cracks, and whether the line meets a cracked one isn't known for sure: it only counts as gone when it was met before.
local OUT = { L = { -0.25, 0, 0.1 }, R = { 0.25, 0, 0.1 }, B = { 0, -0.15, 0.2 }, W = { 0, 0.15, 0.2 }, T = { 0, 0, 0.25 } } :: { [string]: { number } }
local function glass_there(veh: string, s: Sheet): boolean
    local d = OUT[s.kind]
    if not d then
        return false
    end
    local a, x1, y1, z1 = native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", veh, s.at[1] + d[1], s.at[2] + d[2], s.at[3] + d[3])
    local b, x2, y2, z2 = native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", veh, s.at[1] - d[1] * 0.25, s.at[2] - d[2] * 0.25, s.at[3] - d[3] * 0.25)
    if not a or not b or type(x1) ~= "number" or type(x2) ~= "number" then
        return false
    end
    local ok, line = native("SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE", "v3,v3,i32,h,i32->i32", x1, y1, z1, x2, y2, z2, -1, s.e, 7)
    if not ok or type(line) ~= "number" or line == 0 then
        return false
    end
    local hit, at, normal, entity = buffer.create(16), buffer.create(16), buffer.create(16), buffer.create(16)
    local good, done = native("SHAPETEST::GET_SHAPE_TEST_RESULT", "i32,buf,buf,buf,buf,b->u32", line, hit, at, normal, entity, false)
    if not good or done ~= 2 or buffer.readu8(hit, 0) == 0 then
        return false
    end
    local e = buffer.tostring(entity)
    if e == veh then
        return true
    end
    if not there(e) then
        return false
    end
    local one, model = native("ENTITY::GET_ENTITY_MODEL", "h->u64", e) -- the game can name the same car in another way
    local two, own = native("ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
    return one and two and model == own
end
local function look_through(film: Film, s: Sheet)
    if clock < s.look then
        return
    end
    s.look = clock + 0.3
    if glass_there(film.veh, s) then
        s.seen, s.missed, s.gone = true, 0, false
    else
        s.missed += 1
        s.gone = if s.kind == "W" then s.seen and s.missed >= 3 else true
    end
    local told = string.format("[Vice Wraps] windows: %s is damaged, glass %s, decals %s", s.kind, if s.missed == 0 then "met" else "not met", if s.gone then "hidden" else "stay")
    if told ~= s.told and (s.missed ~= 1 or s.told == "" or s.gone) then
        s.told = told
        vise.log(told)
    end
end
-- Every window has a bone in the car's skeleton, right in its middle. It goes along when the door opens and when the glass is rolled
-- down, so a sheet that is pinned to it goes along too. The game counts a window that is down as whole; the height of its bone
-- tells. Heights go by the windshield's bone, and only count while the doors of that side are shut: some open upwards.
type Pane = { side: string, name: string, bones: { number }, y: number, top: { number }, drop: number, frame: any }
local WINS = {
    { "L", "window_lf" }, { "R", "window_rf" }, { "L", "window_lm" }, { "R", "window_rm" }, { "L", "window_lr" }, { "R", "window_rr" },
    { "L", "window_quarter_lr" }, { "R", "window_quarter_rr" }, { "B", "windscreen_r" },
}
local function bone(veh: string, name: string): number?
    local ok, i = native("ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME", "h,u32->i32", veh, vise.joaat(name))
    return if ok and type(i) == "number" and i > 0 then i else nil
end
type V3 = { number }
local function on_car(veh: string, x: any, y: any, z: any): V3?
    if type(x) ~= "number" or type(y) ~= "number" or type(z) ~= "number" then
        return nil
    end
    local ok, a, b, c = native("ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", "h,v3->v3", veh, x, y, z)
    return if ok and type(a) == "number" and type(b) == "number" and type(c) == "number" then { a, b, c } else nil
end
local function bone_at(veh: string, i: number): V3?
    local ok, x, y, z = native("ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE", "h,i32->v3", veh, i)
    return if ok then on_car(veh, x, y, z) else nil
end
local panes_of: { [string]: { panes: { Pane }, fixed: number?, look: number } } = {} -- kept with the car: how high its windows go
local function shut(veh: string, side: string): boolean
    for _, i in DOORS[side] or {} do
        local ok, open = native("VEHICLE::GET_VEHICLE_DOOR_ANGLE_RATIO", "h,i32->f32", veh, i)
        if ok and type(open) == "number" and open > 0.02 then
            return false
        end
    end
    return true
end
local function look_at_panes(veh: string): { Pane }
    local car = panes_of[veh]
    if not car then
        for other in table.clone(panes_of) do
            if not there(other) then
                panes_of[other] = nil
            end
        end
        car = { panes = {}, fixed = bone(veh, "windscreen"), look = 0 }
        for _, one in WINS do
            local i = bone(veh, one[2])
            local at = if i then bone_at(veh, i) else nil
            if i and at then
                table.insert(car.panes, { side = one[1], name = one[2], bones = { i, bone(veh, one[2] .. "_mover") }, y = at[2], top = {}, drop = 0, frame = nil })
            end
        end
        panes_of[veh] = car
    end
    if clock < car.look then
        return car.panes
    end
    car.look = clock + 0.2
    local base = if car.fixed then bone_at(veh, car.fixed) else nil
    if not base then
        return car.panes
    end
    local still = { L = shut(veh, "L"), R = shut(veh, "R") } :: { [string]: boolean }
    for _, pane in car.panes do
        if not still[pane.side] then
            continue
        end
        local drop = 0
        for k, i in pane.bones do
            local at = bone_at(veh, i)
            if at then
                local h = at[3] - base[3]
                pane.top[k] = math.max(pane.top[k] or h, h)
                drop = math.max(drop, pane.top[k] - h)
            end
        end
        if (drop > 0.06) ~= (pane.drop > 0.06) then
            vise.log(string.format("[Vice Wraps] windows: %s is %s", pane.name, if drop > 0.06 then "rolled down" else "up again"))
        end
        pane.drop = drop
    end
    return car.panes
end
local function pane_of(veh: string, s: Sheet): Pane?
    local best: Pane?, far = nil, 1.2
    for _, pane in look_at_panes(veh) do
        if pane.side == s.kind and math.abs(pane.y - s.at[2]) < far then
            best, far = pane, math.abs(pane.y - s.at[2])
        end
    end
    return best
end
local function dot(a: V3, b: V3): number
    return a[1] * b[1] + a[2] * b[2] + a[3] * b[3]
end
-- Where a sheet is on the car, and which ways its own x, y and z go there.
local function frame_of(veh: string, e: string): { V3 }?
    local out: { V3 } = {}
    for _, d in { { 0, 0, 0 }, { 5, 0, 0 }, { 0, 5, 0 }, { 0, 0, 5 } } do
        local ok, x, y, z = native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", e, d[1], d[2], d[3])
        local at = if ok then on_car(veh, x, y, z) else nil
        if not at then
            return nil
        end
        table.insert(out, at)
    end
    local o = out[1]
    for k = 2, 4 do
        out[k] = { (out[k][1] - o[1]) / 5, (out[k][2] - o[2]) / 5, (out[k][3] - o[3]) / 5 }
    end
    return if math.abs(dot(out[2], out[2]) - 1) < 0.02 and math.abs(dot(out[3], out[3]) - 1) < 0.02 and math.abs(dot(out[2], out[3])) < 0.02 then out else nil
end
local function angles(x: V3, y: V3, z: V3): V3
    if math.abs(y[3]) > 0.9999 then -- straight up or down: one angle is free
        return { if y[3] > 0 then math.pi / 2 else -math.pi / 2, 0, math.atan2(x[2], x[1]) }
    end
    return { math.asin(math.clamp(y[3], -1, 1)), math.atan2(-x[3], z[3]), math.atan2(-y[1], y[2]) }
end
local function pin_to(veh: string, e: string, i: number, p: V3, r: V3)
    native("ENTITY::ATTACH_ENTITY_TO_ENTITY", "h,h,i32,v3,v3,b,b,b,b,i32->", e, veh, i, p[1], p[2], p[3], r[1], r[2], r[3], false, false, false, false, 2)
end
local function speed_of(veh: string): number
    local ok, v = native("ENTITY::GET_ENTITY_SPEED", "h->f32", veh)
    return if ok and type(v) == "number" then v else 99
end
-- From the car's body to its window. Which way a bone's own directions go is measured with the first sheet: pinned to it as it is,
-- for a moment, out of sight. Afterwards the sheet has to be where it was, or it goes back to the body.
local function pin_to_window(veh: string, s: Sheet)
    if s.on or s.tries >= 3 or clock < s.next or not DOORS[s.kind] or #DOORS[s.kind] == 0 then
        return
    end
    local pane = pane_of(veh, s)
    if not pane then
        s.tries = 3
        return
    end
    if not shut(veh, s.kind) or pane.drop > 0.02 or not there(s.e) then
        return
    end
    s.next = clock + 2
    local i = pane.bones[1]
    if not pane.frame then
        s.hidden = true
        native("ENTITY::SET_ENTITY_VISIBLE", "h,b->", s.e, false)
        pin_to(veh, s.e, i, { 0, 0, 0 }, { 0, 0, 0 })
        WAIT(200)
        local f = if there(veh) and there(s.e) then frame_of(veh, s.e) else nil
        if f and shut(veh, s.kind) and look_at_panes(veh) and pane.drop <= 0.02 then
            pane.frame = f
        end
    end
    local at, f = bone_at(veh, i), pane.frame
    if f and at and there(s.e) then
        local d = { s.at[1] - at[1], s.at[2] - at[2], s.at[3] - at[3] }
        pin_to(veh, s.e, i, { dot(d, f[2]), dot(d, f[3]), dot(d, f[4]) }, angles({ f[2][1], f[3][1], f[4][1] }, { f[2][2], f[3][2], f[4][2] }, { f[2][3], f[3][3], f[4][3] }))
        WAIT(100)
        local now = if there(veh) and there(s.e) then frame_of(veh, s.e) else nil
        if now and shut(veh, s.kind) then
            local off = math.sqrt((now[1][1] - s.at[1]) ^ 2 + (now[1][2] - s.at[2]) ^ 2 + (now[1][3] - s.at[3]) ^ 2)
            if off < 0.02 + speed_of(veh) * 0.1 and now[2][1] > 0.999 and now[3][2] > 0.999 then
                s.on = pane
                vise.log(string.format("[Vice Wraps] windows: %s goes along with %s (%.1f mm)", s.kind, pane.name, off * 1000))
                return
            end
            vise.log(string.format("[Vice Wraps] windows: %s isn't right on %s (%.1f mm, %.3f %.3f)", s.kind, pane.name, off * 1000, now[2][1], now[3][2]))
        end
        s.tries += 1
        pane.frame = nil
    end
    if there(veh) and there(s.e) then
        pin(veh, s.e, s.at)
    end
end
local function rolled_down(film: Film, s: Sheet): boolean
    if s.kind ~= "L" and s.kind ~= "R" then
        return false
    end
    local pane = pane_of(film.veh, s)
    return pane ~= nil and pane.drop > (if s.on then 0.25 else 0.06) -- pinned to it, it slides into the door
end
-- Cracks. The decals lie in front of the windshield, so the game's own cracks end where a decal begins. Where your shots went
-- through is kept for each car, from and to, in the car's own directions. The plugin draws them on across the decals: every piece
-- that gets a new one is put on again with another picture. A windshield that is whole again gets clean decals.
type Shots = { list: { string }, last: number, broken: boolean, since: number }
local shots_of: { [string]: Shots } = {}
local function shots_for(veh: string): Shots
    local got = shots_of[veh]
    if not got then
        for other in table.clone(shots_of) do
            if not there(other) then
                shots_of[other] = nil
            end
        end
        got = { list = {}, last = 0, broken = false, since = 0 }
        shots_of[veh] = got
    end
    return got
end
local function has_windshield(film: Film): boolean
    for _, s in film.list do
        if s.kind == "W" then
            return true
        end
    end
    return false
end
local last_hit = { 0, 0, 0 }
local function watch_shots() -- every frame, while a car near you has decals on its windshield
    local ok, ped = native("PLAYER::PLAYER_PED_ID", "->h")
    if not ok or type(ped) ~= "string" then
        return
    end
    local at = buffer.create(32)
    local good, hit = native("WEAPON::GET_PED_LAST_WEAPON_IMPACT_COORD", "h,buf->b", ped, at)
    if not good or hit ~= true then
        return
    end
    local x, y, z = buffer.readf32(at, 0), buffer.readf32(at, 4), buffer.readf32(at, 8)
    if x ~= x or y ~= y or z ~= z or (x == 0 and y == 0 and z == 0) or (math.abs(x - last_hit[1]) + math.abs(y - last_hit[2]) + math.abs(z - last_hit[3]) < 0.002) then
        return
    end
    last_hit = { x, y, z }
    local a, fx, fy, fz = native("ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", ped, 0.15, 0.4, 0.45) -- about where the gun is
    if not a then
        return
    end
    for _, film in films do
        if not has_windshield(film) then
            continue
        end
        local from, to = on_car(film.veh, fx, fy, fz), on_car(film.veh, x, y, z)
        if not from or not to then
            continue
        end
        -- does it come near the middle of the glass? Which place exactly is the plugin's to say
        local way = { to[1] - from[1], to[2] - from[2], to[3] - from[3] }
        local long = dot(way, way)
        local near = false
        for _, s in film.list do
            if s.kind == "W" and long > 0.0001 and long < 1e6 then
                local k = math.clamp(dot({ s.at[1] - from[1], s.at[2] - from[2], s.at[3] - from[3] }, way) / long, 0, 1)
                local d = { from[1] + way[1] * k - s.at[1], from[2] + way[2] * k - s.at[2], from[3] + way[3] * k - s.at[3] }
                near = near or dot(d, d) < 1.7
            end
        end
        local shots = shots_for(film.veh)
        if near and #shots.list < 48 then
            table.insert(shots.list, string.format("%.3f %.3f %.3f %.3f %.3f %.3f", from[1], from[2], from[3], to[1], to[2], to[3]))
            shots.last = clock
        end
    end
end
vise.events.on("vicewraps:cracked", function(p: any)
    if type(p) ~= "table" or type(p.on) ~= "string" then
        return
    end
    for _, film in films do
        if film.name == p.name and film.asked > 0 then
            if p.on ~= "wait" then
                for n, model in string.gmatch(p.on, "(%d+)=([%w_]+)") do
                    film.swaps[tonumber(n) :: number] = model
                end
                film.drawn = film.asked
            end
            film.asked = 0
        end
    end
end)
local function look_after_cracks(key: string, film: Film, whole: boolean)
    local shots = shots_for(film.veh)
    if whole then
        if shots.broken and clock - shots.since > 1 then -- repaired
            shots.broken = false
            shots.list = {}
            if film.drawn > 0 and has_windshield(film) and not wanted[key] then
                vise.log("[Vice Wraps] windows: the windshield is whole again")
                film.redo = true
                wanted[key] = { veh = film.veh, glass = string.match(film.what, "^(.*) %d$") or "", id = film.id }
            end
        elseif not shots.broken and #shots.list > 0 and clock - shots.last > 1.5 then
            shots.list = {} -- they didn't do anything to it
        end
        return
    end
    if not shots.broken then
        shots.broken, shots.since = true, clock
    end
    if shine ~= 1 or film.redo then
        return
    end
    for n, model in table.clone(film.swaps) do
        film.swaps[n] = nil
        for _, s in film.list do
            if s.n == n and s.kind == "W" then
                local hash = vise.mm3_64(model .. "_" .. n .. KINDS[1])
                local asked_, known = native("STREAMING::IS_MODEL_VALID", "u64->b", hash)
                local e = if asked_ and known == false then nil else new_sheet(film.veh, hash)
                if e and there(film.veh) then
                    native("ENTITY::SET_ENTITY_COLLISION", "h,b,b,b->", e, false, false, false)
                    pin(film.veh, e, s.at)
                    WAIT(150) -- until its picture is there
                    local before = s.e
                    s.e, s.hidden = e, false
                    if there(before) then
                        native("ENTITY::DETACH_ENTITY", "h,b,b->", before, false, false)
                        native("OBJECT::DELETE_OBJECT", "buf->", buffer.fromstring(before))
                    end
                    vise.log(string.format("[Vice Wraps] windows: cracks on piece %d, %s", n, model))
                end
            end
        end
    end
    if #shots.list > film.drawn and film.asked == 0 and clock - shots.last > 0.35 and clock - shots.since > 0.3 and clock >= film.next_ask and has_windshield(film) then
        film.asked, film.next_ask = #shots.list, clock + 1
        vise.events.emit("vicewraps:order", string.format("crack %s %s %d %s", model_hex(film.veh), film.name, film.drawn, table.concat(shots.list, " ")))
    end
end
-- Away with a window whose glass is gone, and while decals are moved. What isn't pinned to its window also goes while that is open.
local function look_after(key: string, film: Film)
    if clock >= film.look then -- still there?
        film.look = clock + 1
        for _, s in film.list do
            if film.again < 3 and not there(s.e) and not wanted[key] then
                vise.log("[Vice Wraps] windows: a sheet is gone, putting them on again")
                wanted[key] = { veh = film.veh, glass = string.match(film.what, "^(.*) %d$") or "", id = film.id }
                break
            end
        end
    end
    local now = intact(film.veh)
    look_after_cracks(key, film, now[6])
    if films[key] ~= film or not there(film.veh) then
        return
    end
    for _, s in film.list do
        local hide = clock < moving_until
        local hurt = false
        for _, i in WINDOWS[s.kind] or {} do
            hurt = hurt or (film.whole[i] and not now[i])
        end
        if hurt then
            look_through(film, s)
            hide = hide or s.gone
        else
            if s.told ~= "" then
                s.seen, s.missed, s.gone, s.look, s.told = false, 0, false, 0, ""
            end
            hide = rolled_down(film, s) or hide
        end
        for _, i in if hide or s.on then {} else DOORS[s.kind] or {} do
            local ok, open = native("VEHICLE::GET_VEHICLE_DOOR_ANGLE_RATIO", "h,i32->f32", film.veh, i)
            hide = hide or (ok and type(open) == "number" and open > 0.02)
        end
        if not s.on and not hurt and clock >= moving_until then
            pin_to_window(film.veh, s)
            if not there(film.veh) or not there(s.e) then
                break
            end
        end
        if hide ~= s.hidden then
            s.hidden = hide
            native("ENTITY::SET_ENTITY_VISIBLE", "h,b->", s.e, not hide)
        end
    end
end
vise.events.on("vicewraps:order", function(p: any) -- the menu tells the plugin what it draws
    if type(p) == "string" and string.sub(p, 1, 5) == "live " and string.find(p, "|I ", 1, true) then
        moving_until = clock + 0.4
    end
end)
vise.on_unload(function(reason)
    if trying then
        trying = false
        keep_shine()
    end
    for key in if reason ~= "shutdown" then table.clone(films) else {} do
        take_off(key)
    end
    if reason ~= "shutdown" then
        clear(making)
    end
end)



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


local function wraps_for(model: string): { Wrap }
    local out: { Wrap } = {}
    for _, w in wraps do
        if string.upper(string.sub(w.model, 3)) == model then
            table.insert(out, w)
        end
    end
    return out
end

local function remember(car: string, id: string?)
    if car == "" or kept[car] == id then
        return
    end
    kept[car] = id :: any
    local list: { any } = {}
    for c, i in kept do
        if c ~= car and #list < 199 then
            table.insert(list, { car = c, id = i })
        end
    end
    if id then
        table.insert(list, { car = car, id = id })
    end
    pcall(vise.storage.set, "wraps", list)
end

-- The window tint plugin knows how to read plates.
vise.events.on("wtints:reply", function(p: any)
    if type(p) == "table" and p.kind == "plate" and p.car == plate_for then
        plate_text = tostring(p.plate)
    end
end)
local reading = 0 -- one plate at a time: until then somebody is at it
local function car_key(veh: string, key: string, model: string): string
    while clock < reading do
        WAIT(50)
    end
    reading = clock + 4
    plate_for = key
    for _ = 1, 6 do
        plate_text = nil
        vise.events.emit("wtints:request", "plate " .. key)
        for _ = 1, 10 do
            WAIT(50)
            if plate_text then
                break
            end
        end
        if plate_text and plate_text ~= "" then
            reading = 0
            return model .. ":" .. plate_text
        end
    end
    reading = 0
    return ""
end

-- What the page shows.
vise.events.on("vicewraps:shine", function(p: any) -- from the menu; anything else only asks
    if type(p) == "number" and KINDS[p] and p ~= shine then
        shine, trying = p, false
        keep_shine()
        local w = if here and on[here] and on[here] > 0 then wraps_for(here_model)[on[here]] else nil
        if here and here_veh and w then
            wanted[here] = { veh = here_veh, glass = w.glass or "", id = w.id }
        end
    end
    vise.events.emit("vicewraps:shined", shine)
end)

local function state()
    if clock > menu_until then
        return
    end
    local list: { any } = {}
    local from = if here then wraps_for(here_model) else {}
    for i, w in from do
        if i <= 60 then
            table.insert(list, { id = w.id, name = w.name, decals = w.decals or 0 })
        end
    end
    local key = here
    vise.events.emit("vicewraps:state", {
        car = key or "", name = NAMES[here_model] or "", list = list, on = if key then on[key] or 0 else 0, all = #wraps,
        doing = if pending and pending.key == key then pending.at else -1, busy = asked ~= nil, note = note, failed = failed,
        kept = key ~= nil and (looked[key] or "") ~= "",
        pic = if from[1] then "car_" .. from[1].car else "",
    })
end

vise.events.on("vicewraps:paint", function(m: any)
    if type(m) ~= "table" then
        return
    end
    local how, text = tostring(m.state), tostring(m.text)
    asked = if how == "busy" then clock + 90 else nil
    if how == "busy" then
        note, failed = text, false
        state()
        return
    end
    local p = pending
    pending = nil
    failed = how ~= "done"
    note = if failed then text else ""
    if p and not failed then
        on[p.key] = p.at
        local w = wraps_for(string.sub(p.key, 36))[p.at]
        remember(looked[p.key] or "", if w then w.id else nil)
        if here_veh and p.key == here then
            wanted[p.key] = { veh = here_veh, glass = if w then w.glass or "" else "", id = if w then w.id else "" }
        end
    elseif failed then
        show("Car wraps", text, 12)
    end
    vise.log("[Vice Wraps] paint: " .. how .. ", " .. text)
    state()
end)

local function wear(key: string, model: string, w: Wrap, at: number)
    near[key] = nil
    pending = { key = key, at = at }
    asked = clock + 10
    remember(looked[key] or "", w.id) -- right away: it holds even when this script starts again meanwhile
    vise.events.emit("vicewraps:order", "wear " .. string.sub(key, 1, 33) .. " " .. model .. " " .. w.mask .. " " .. w.color .. " " .. (w.tint or "0"))
end

local function order_for(how: string, key: string, w: Wrap): string
    return how .. " " .. string.sub(key, 1, 33) .. " " .. string.sub(key, 36) .. " " .. w.mask .. " " .. w.color .. " " .. (w.tint or "0")
end
vise.events.on("vicewraps:near", function(p: any)
    if type(p) ~= "table" or type(p.car) ~= "string" or type(p.model) ~= "string" then
        return
    end
    local key = p.car .. ":-" .. p.model
    local one = near[key]
    near[key] = nil
    if not one then
        return
    elseif p.ok ~= true then
        looked[key] = nil -- when you get in it is tried again
        return
    end
    for i, w in wraps_for(p.model) do
        if w.id == one.id then
            on[key] = i
            wanted[key] = { veh = one.veh, glass = w.glass or "", id = w.id }
            vise.log("[Vice Wraps] a car nearby has " .. w.name .. " on")
            if key == here then
                vise.events.emit("vicewraps:order", order_for("here", key, w))
                state()
            end
        end
    end
end)

-- The car's own number, and its model, since the game uses numbers again.
local function key_of(veh: string, model: string): string
    return handle_hex(veh) .. ":" .. "-" .. model
end

-- A wrap was made or changed while you play.
local expecting = 0
vise.events.on("vicewraps:expect", function()
    expecting = clock + 120
end)
local function new_list(list: { Wrap })
    local before: { [string]: string } = {}
    for _, w in wraps do
        before[w.id] = w.stamp or ""
    end
    local worn: { [string]: string } = {}
    for key, at in on do
        local w = wraps_for(string.sub(key, 36))[at]
        worn[key] = if w then w.id else ""
    end
    for _, w in list do -- a car you aren't in gets the new version when you are back
        for key, id in worn do
            if id == w.id and key ~= here and before[id] ~= (w.stamp or "") then
                worn[key], on[key], looked[key] = nil, nil, nil
            end
        end
    end
    wraps = list
    local first = not got_list
    got_list = true
    for key, id in worn do
        on[key] = -1 -- its wrap is gone, but still on the car
        for i, w in wraps_for(string.sub(key, 36)) do
            if w.id == id then
                on[key] = i
            end
        end
    end
    local key = here
    if not key or first then
        state()
        return
    end
    local film, now = films[key], if on[key] then wraps_for(here_model)[on[key]] else nil
    if now and here_veh and not asked and before[now.id] == (now.stamp or "") and (now.glass or "") ~= "" and not film then
        wanted[key] = { veh = here_veh, glass = now.glass or "", id = now.id } -- its sheets are ready only now
    end
    for i, w in wraps_for(here_model) do
        if before[w.id] ~= (w.stamp or "") then
            if on[key] == i then
                show(w.name, "Getting the new version", 6)
                wear(key, here_model, w, i)
                return
            end
            if clock < expecting then -- made in the menu just now
                expecting = 0
                wear(key, here_model, w, i)
                return
            end
            show(w.name .. " is ready", "Open your Decals menu and click Wraps", 12)
        end
    end
    state()
end

local coming: { Wrap } = {}
vise.events.on("vicewraps:list", function(p: any)
    if type(p) ~= "table" or type(p.line) ~= "string" then
        return
    end
    if p.i <= 1 then
        coming = {}
    end
    local function get(what: string): string?
        return string.match(p.line, what .. ' = "([^"]*)"')
    end
    local id, car, model, color, mask = get("id"), get("car"), get("model"), get("color"), get("mask")
    if id and car and model and color and mask then
        local name = string.match(p.line, 'name = "(.-)", decals = ') or "Wrap"
        table.insert(coming, {
            id = id, stamp = get("stamp"), car = car, model = model, color = color, mask = mask, tint = get("tint"),
            name = (string.gsub(name, "\\(.)", "%1")), decals = tonumber(string.match(p.line, "decals = (%d+)")), glass = get("glass"),
        })
    end
    if p.i >= p.n then
        new_list(coming)
        coming = {}
    end
end)

vise.events.on("vicewraps:next", function() -- it doesn't look right: on another of the game's designs
    local key = here
    local w = if key and on[key] then wraps_for(here_model)[on[key]] else nil
    if key and w and not asked then
        failed, note = false, "Trying another way"
        pending = { key = key, at = on[key] }
        asked = clock + 10
        vise.events.emit("vicewraps:order", "next " .. string.sub(key, 1, 33) .. " " .. here_model .. " " .. w.mask .. " " .. w.color .. " " .. (w.tint or "0"))
        state()
    end
end)
local function choose(at: number)
    local key = here
    if not key or asked or on[key] == at or (at == 0 and not on[key]) then
        return
    end
    local w = wraps_for(here_model)[at]
    failed, note = false, "Painting"
    if at == 0 then
        pending = { key = key, at = 0 }
        asked = clock + 10
        vise.events.emit("vicewraps:order", "off " .. string.sub(key, 1, 33) .. " " .. here_model)
    elseif w then
        wear(key, here_model, w, at)
    end
    state()
end

vise.events.on("vicewraps:ask", function(p: any)
    menu_until = clock + 1.5
    if type(p) == "table" and p.car == here and type(p.pick) == "number" then
        choose(p.pick)
    else
        state()
    end
end)

vise.on_tick(function(dt: number)
    clock += dt
    if asked and clock > asked then
        asked, pending = nil, nil
        failed, note = true, "The paint plugin doesn't answer. Is vice-wraps.asi in the plugins folder?"
        show("The paint plugin doesn't answer", "Check that vice-wraps.asi is in the plugins folder", 15)
        state()
    end
end)

vise.on_tick(function(_dt: number)
    while true do
        if vise.native.available() then
            local veh = Vehicle.current_vehicle()
            local model = if veh then model_hex(veh) else ""
            local key = if veh then key_of(veh, model) else nil
            if key ~= here then
                here, here_model, here_veh = key, model, veh
                failed, note = false, ""
                local w = if key and on[key] then wraps_for(model)[on[key]] else nil
                if key and w then -- the plugin has to know which car is yours: the menu moves decals on that one
                    vise.events.emit("vicewraps:order", order_for("here", key, w))
                end
                state()
            end
            local ok, ped = native("PLAYER::PLAYER_PED_ID", "->h")
            in_world = if ok and type(ped) == "string" and there(ped) then in_world or clock else nil
            local ready = in_world ~= nil and clock > in_world + 1.5
            if ready and not told_watch then
                told_watch = true
                vise.events.emit("vicewraps:order", "watch")
            end
            if ready and #wraps > 0 and not told_ready then
                told_ready = true
                vise.events.emit("vicewraps:order", "ready") -- it gets ready right away
            end
            local list = if veh then wraps_for(model) else {}
            if veh and key and ready and #list > 0 and looked[key] == nil and not asked and not near[key] then
                looked[key] = car_key(veh, string.sub(key, 1, 33), model)
                local id, back = kept[looked[key]], 0
                for i, w in list do
                    if w.id == id then
                        back = i
                    end
                end
                -- it wore this one last time. Not when you chose one while the plate was read
                if back > 0 and not on[key] and not asked then
                    wear(key, model, list[back], back)
                elseif back == 0 and not told and clock > menu_until and not on[key] then
                    told = true
                    show("You made a wrap for this car", "Open your Decals menu and click Wraps", 12)
                elseif on[key] and on[key] > 0 and list[on[key]] then
                    remember(looked[key], list[on[key]].id)
                end
                state()
            end
        end
        WAIT(0)
    end
end)

-- The game saves the design a wrap borrowed with your car, and after a fresh start it shows that design's own pictures. So the car you
-- sit in, the last one, and the ones around you get their own paint back right away; the wrap goes on when it is ready.
-- plugins/vice-wraps-rims.asi knows which design was borrowed and what the car had, and leaves every other car alone.
local seen: { [string]: number } = {} -- car -> until when it is looked at
local function look_for_borrowed(veh: any)
    if type(veh) ~= "string" or not there(veh) then
        return
    end
    local model = model_hex(veh)
    local key = key_of(veh, model)
    seen[key] = seen[key] or clock + 20
    if not on[key] and not near[key] and not (pending and pending.key == key) and clock < seen[key] then
        vise.events.emit("vwrims:order", "clean " .. string.sub(key, 1, 33) .. " " .. model)
    end
end
local function cars_around(ped: string): { string } -- the same as in decal_test.luau
    local out: { string } = {}
    local slot = buffer.create(64)
    if not native("PED::GET_PED_NEARBY_VEHICLES", "h,buf->", ped, slot) then
        return out
    end
    local at = buffer.readu32(slot, 0) + buffer.readu32(slot, 4) * 4294967296
    local head = if at >= 0x10000 then vise.memory.read(at, 0x28) else nil
    local count = if head then buffer.readu32(head, 0x10) else 0
    if not head or count < 1 or count > 512 or buffer.readu32(head, 0x14) ~= 0 then
        return out
    end
    count = math.min(count, 40)
    local list = vise.memory.read(at + 0x28, count * 16)
    for i = 0, if list then count - 1 else -1 do
        local h = buffer.readstring(list :: buffer, i * 16, 16)
        if not string.find(h, "\255\255\255\255", 1, true) then
            table.insert(out, h)
        end
    end
    return out
end
vise.on_tick(function(_dt: number)
    local turn = 0
    while true do
        if vise.native.available() then
            turn += 1
            look_for_borrowed(Vehicle.current_vehicle())
            if turn % 4 == 0 then
                local ok, last = native("PLAYER::GET_PLAYERS_LAST_VEHICLE", "->h")
                look_for_borrowed(if ok then last else nil)
                local got, ped = native("PLAYER::PLAYER_PED_ID", "->h")
                if got and type(ped) == "string" and there(ped) then
                    local fine, all = pcall(cars_around, ped)
                    for _, veh in if fine then all else {} do
                        look_for_borrowed(veh)
                    end
                end
                if turn > 2000 then
                    turn, seen = 0, {}
                end
            end
        end
        WAIT(250)
    end
end)

-- The cars around you. The plate tells which one wore a wrap: other people's cars never do.
local function wears_another(key: string, model: string, id: string): boolean -- all cars of one model share the pictures
    for other, at in on do
        local w = if at > 0 and other ~= key and string.sub(other, 36) == model then wraps_for(model)[at] else nil
        if w and w.id ~= id and (other == here or (films[other] and there(films[other].veh)) or (near_veh[other] and there(near_veh[other]))) then
            return true
        end
    end
    for other, one in near do
        if other ~= key and string.sub(other, 36) == model and one.id ~= id then
            return true
        end
    end
    return false
end
local function dress(veh: any)
    if type(veh) ~= "string" or not there(veh) then
        return
    end
    local model = model_hex(veh)
    local list = wraps_for(model)
    local key = key_of(veh, model)
    near_veh[key] = veh
    if #list == 0 or key == here or on[key] or near[key] or (near_tries[key] or 0) >= 2 then
        return
    end
    if looked[key] == nil then
        local plate = car_key(veh, string.sub(key, 1, 33), model)
        if key == here or on[key] or looked[key] ~= nil then
            return
        end
        looked[key] = plate
    end
    local id = kept[looked[key] or ""]
    for i, w in if id then list else {} do
        if w.id == id and not wears_another(key, model, w.id) and there(veh) then
            near[key] = { at = i, id = w.id, veh = veh, stop = clock + 60 }
            near_tries[key] = (near_tries[key] or 0) + 1
            vise.events.emit("vicewraps:order", order_for("near", key, w))
            return
        end
    end
end
vise.on_tick(function(_dt: number)
    while true do
        if vise.native.available() and in_world and clock > in_world + 1.5 and next(kept) ~= nil and #wraps > 0 then
            for key, one in table.clone(near) do
                if clock > one.stop then
                    near[key], looked[key] = nil, nil
                end
            end
            for key, veh in table.clone(near_veh) do -- gone: the game uses its number again
                if not there(veh) then
                    near_veh[key], near_tries[key] = nil, nil
                    if key ~= here then
                        on[key], looked[key], near[key] = nil, nil, nil
                    end
                end
            end
            local ok, last = native("PLAYER::GET_PLAYERS_LAST_VEHICLE", "->h")
            dress(if ok then last else nil)
            local got, ped = native("PLAYER::PLAYER_PED_ID", "->h")
            local fine, all = false, nil :: any
            if got and type(ped) == "string" and there(ped) then
                fine, all = pcall(cars_around, ped)
            end
            for _, veh in if fine and all then all else {} do
                dress(veh)
            end
        end
        WAIT(700)
    end
end)

vise.on_tick(function(_dt: number)
    if shine == 3 then
        keep_shine() -- also when it went back to that by itself
    end
    vise.events.emit("vicewraps:shined", shine)
    while true do
        if trying and clock > trying_until then
            trying, proven[shine] = false, true
            keep_shine()
        end
        for key, w in table.clone(wanted) do
            wanted[key] = nil
            if w.glass ~= "" and there(w.veh) then
                put_on(key, w.veh, w.glass, w.id or "")
            else
                take_off(key)
            end
        end
        for key, film in table.clone(films) do
            if there(film.veh) and key ~= here and clock < (film.rest or 0) then
                continue
            elseif there(film.veh) then
                film.rest = clock + 0.6
                look_after(key, film)
            else
                take_off(key)
            end
        end
        WAIT(if next(films) ~= nil then 100 else 300)
    end
end)

vise.on_tick(function(_dt: number)
    while true do
        local any = false
        for _, film in if shine == 1 then films else {} do
            any = any or has_windshield(film)
        end
        if any then
            watch_shots()
        end
        WAIT(if any then 0 else 500)
    end
end)
vise.ui.on_hud(function()
    if clock > shown_until then
        return
    end
    local ui: any = vise.ui
    local x, y, w, h = 40, 40, 700, 84
    ui.draw_rect(x, y, w, h, 0.07, 0.086, 0.114, 0.94, 12)
    if type(ui.draw_text_px) == "function" then
        ui.draw_text_px(x + 22, y + 16, a, 22, 0.94, 0.96, 0.98, 1, 2, 0)
        ui.draw_text_px(x + 22, y + 48, b, 17, 0.7, 0.75, 0.82, 1, 0, 0)
    else
        ui.draw_text(x + 22, y + 18, a, 0.94, 0.96, 0.98, 1)
        ui.draw_text(x + 22, y + 48, b, 0.7, 0.75, 0.82, 1)
    end
end)
