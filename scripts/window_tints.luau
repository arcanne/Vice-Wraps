-- Vice Wraps 0.23.0: Window Tints for GTA VI 1.0.2.1 (VISE, offline story mode)
-- Needs plugins\window-tints.asi, which fits the parts and reads the mouse. This file is the menu. The pictures of your car
-- come from Vice Wraps.exe, by way of plugins\vice-wraps.asi; without them it shows a plain car from above.
--
--   END                open / close (the Settings page can change the key)
--   Left click         everything in the menu (hold < or > to keep going, drag the top to move it)
--   Hold right button  look around with the menu open
--   The keyboard is only used to type a number or a name, or to pick a new key; otherwise it stays with the game.

local OPEN_KEY = "END" -- how it starts: the Settings page of the menu changes it

-- Names from the game, by way of ViceHook and Kerosene (MIT).
local STYLES = {
    {"9C56C109", "Front 10% Back 40%"},
    {"B17667D3", "Front 20% Back 50%"},
    {"20B53B47", "Front 20% Back 70%"},
    {"7DB06B78", "Front 40% Back 70%"},
    {"3AE2AFEC", "Front 50% Back 70%"},
    {"65F5E3D7", "Light Smoke"},
    {"616A4F6A", "Medium Smoke"},
    {"2CF4CAFC", "Deep Smoke"},
    {"1B1B682D", "Dark Smoke"},
    {"EECB8EEC", "Blackout"},
    {"CA30C7B9", "Limo Tint"},
    {"D8194106", "Murdered Out"},
    {"77551085", "Cyan"},
    {"9BD02262", "Blue"},
    {"72FB3F1D", "Green"},
    {"47183F59", "Orange"},
    {"6180A605", "Pink"},
    {"9DF037C6", "Purple"},
    {"0B3D1D5A", "Red"},
    {"05778032", "Yellow"},
}
local NAMES: { [string]: string } = {
    ["60C13F50"] = "10% Black Tint", ["808B0177"] = "30% Black Tint", ["4C177B88"] = "50% Black Tint", ["B576D0DD"] = "70% Black Tint",
    ["094B7189"] = "90% Black Tint", ["175266E7"] = "Blue", ["43AB09B5"] = "Blue", ["586CE3B6"] = "Blue",
    ["7DE955B9"] = "Blue", ["96706733"] = "Blue", ["CA89AB45"] = "Blue", ["DE5B99E2"] = "Blue",
    ["E9187C1D"] = "Blue", ["7CBE8F76"] = "Blue Tint", ["0E175337"] = "Cyan", ["84B2E796"] = "Cyan",
    ["C2AE7761"] = "Cyan", ["D680A1A0"] = "Cyan", ["1696F267"] = "Cyan Tint", ["E7258BA5"] = "Factory 1",
    ["FA2D2107"] = "Factory 2", ["F70DFAC8"] = "Factory 3", ["EF846BEF"] = "Factory 4", ["22E9695C"] = "Factory 5",
    ["2B45BEB9"] = "Factory 6", ["B72A3667"] = "Factory 7", ["643872BC"] = "Factory 8", ["5AED5F06"] = "Factory 9",
    ["FEBCA27A"] = "Factory 10", ["79031B20"] = "Factory 11", ["19F49B7B"] = "Factory 12", ["0532E745"] = "Factory 13",
    ["AD0AF0D9"] = "Factory 14", ["876F6D18"] = "Factory 15", ["A139DA57"] = "Factory 16", ["C7962957"] = "Factory 17",
    ["497DF35A"] = "Factory 18", ["5F312008"] = "Factory 19", ["01477E15"] = "Factory 20", ["299CB29C"] = "Factory 21",
    ["CE31970A"] = "Factory 22", ["F8765338"] = "Factory 23", ["A364DFCD"] = "Factory 24", ["01BC9C32"] = "Factory 25",
    ["3B576DE8"] = "Factory 26", ["256FE791"] = "Factory 27", ["18D0AACF"] = "Green", ["80B2B654"] = "Green",
    ["D5094E58"] = "Green", ["D5457B3F"] = "Green", ["DC9895F1"] = "Green", ["E33799D5"] = "Green",
    ["E444F5F2"] = "Green", ["E811A2DF"] = "Green", ["F3630C04"] = "Green", ["CDD1EE8D"] = "Green Tint",
    ["606434C7"] = "Tint 1", ["8E58ABD0"] = "Tint 2", ["7231F5B3"] = "Tint 3", ["4DA807BC"] = "Tint 4",
    ["7023E483"] = "Tint 5", ["8E3122CD"] = "Tint 6", ["23EC9125"] = "No Tint", ["0E648F6F"] = "Orange",
    ["2A33F552"] = "Orange", ["2AD476B4"] = "Orange", ["81764A1E"] = "Orange", ["8AC96D48"] = "Orange",
    ["C93E3450"] = "Orange", ["C9E2003B"] = "Orange", ["E56F209A"] = "Orange", ["BC710F8A"] = "Orange Tint",
    ["201E2D5A"] = "Pink", ["46260D92"] = "Pink", ["6E62BFCB"] = "Pink", ["8019A39F"] = "Pink Tint",
    ["2EC0E71F"] = "Purple", ["3526364F"] = "Purple", ["924557AF"] = "Purple", ["9F3198F2"] = "Purple",
    ["A16ED15E"] = "Purple", ["D9A9E891"] = "Purple", ["FB86D0AB"] = "Purple", ["F1A7326B"] = "Purple Tint",
    ["689DBDBA"] = "Tint 1", ["83F17461"] = "Tint 2", ["322E2292"] = "Red", ["3FF528DF"] = "Red",
    ["40637ECB"] = "Red", ["4532CBA7"] = "Red", ["4B582EF5"] = "Red", ["5AA1257D"] = "Red",
    ["7F011FA7"] = "Red", ["E59B27AD"] = "Red", ["701CDF46"] = "Red Tint", ["7401A4DE"] = "Regal Tint 1",
    ["BB45B365"] = "Regal Tint 2", ["1DDFADE1"] = "Smoke", ["91768F21"] = "Smoke", ["B0D80FDC"] = "Smoke",
    ["C7CAB166"] = "Smoke", ["D02AC0C7"] = "Smoke", ["D3FFF777"] = "Sovereign Tint 1", ["C24153FA"] = "Sovereign Tint 2",
    ["6F0C1DF1"] = "Tint 1", ["ABEF5466"] = "Tint 2", ["D191A1EE"] = "Tint 3", ["EF849027"] = "Tint 4",
    ["46439B70"] = "Tint 5", ["24DE9186"] = "Tint 6", ["174FF8A9"] = "Tint 7", ["758F0146"] = "Tint 8",
    ["EE04746F"] = "Tint 9", ["9EE476B4"] = "Tint 10", ["3DA95474"] = "Tint 11", ["50BEE929"] = "Tint 12",
    ["85D43C26"] = "Tint 13", ["D5CB132D"] = "Shade 1", ["408276DE"] = "Shade 2", ["8DFF0FE2"] = "Shade 3",
    ["D73A23A3"] = "Shade 4", ["6922442D"] = "Shade 5", ["3CEB6C98"] = "Shade 6", ["914B124A"] = "Shade 7",
    ["8797FFC0"] = "Shade 8", ["3C4ED2F3"] = "Shade 9", ["F52B555D"] = "Shade 10", ["671504DC"] = "Shade 11",
    ["C671956B"] = "Shade 12", ["5231821C"] = "Shade 13", ["2EEAB26B"] = "Shade 14", ["0FD62163"] = "Shade 15",
    ["EA07FD1F"] = "Shade 16", ["69EC78C8"] = "Shade 17", ["63372268"] = "Shade 1", ["FC5DD4BB"] = "Shade 2",
    ["3ECF9767"] = "Shade 3", ["7E701807"] = "Shade 4", ["01BF7ED7"] = "Shade 5", ["C6F33F04"] = "Shade 6",
    ["391BB17A"] = "Shade 7", ["12E8C6DB"] = "Shade 8", ["903B6652"] = "Shade 9", ["16A6A568"] = "Shade 10",
    ["E9BE03D0"] = "Shade 11", ["DF491407"] = "Shade 12", ["AE53DA7B"] = "Shade 1", ["6A8052C9"] = "Shade 2",
    ["1D21B72D"] = "Shade 3", ["40801C99"] = "Shade 4", ["622A782F"] = "Shade 5", ["C93DE0EF"] = "Shade 6",
    ["291414D3"] = "Shade 7", ["F68F2033"] = "Shade 8", ["3F743D96"] = "Shade 9", ["1D7A8A42"] = "Shade 10",
    ["8511ACB6"] = "Shade 11", ["69BBBC71"] = "Shade 12", ["2B1C3691"] = "Tint 1", ["3D6B5B2B"] = "Tint 2",
    ["2FA4BF9E"] = "Tint 3", ["FCDFAA9C"] = "Tint 1", ["082DC138"] = "Tint 2", ["DE6C6DB6"] = "Tint 3",
    ["7A8C6DD3"] = "Layout 1", ["7D8B3315"] = "Windowtint 1", ["951D9C0C"] = "Tint 1", ["68DB4388"] = "Tint 2",
    ["B370D8B2"] = "Tint 3", ["00A559FA"] = "Yellow", ["2888D3F8"] = "Yellow", ["2E4595F3"] = "Yellow",
    ["677C080C"] = "Yellow", ["ADF26B77"] = "Yellow", ["EAB7C4E7"] = "Yellow", ["F6D5C170"] = "Yellow",
    ["87781935"] = "Yellow Tint",
}

local Vehicle = require("vehicle_helpers")
local UI: any = require("vice_ui")

local FULL = "8FA5BFC6"
type Row = { label: string, slot: string?, light: boolean?, color: number? }
local ROWS: { Row } = {
    { label = "Full Tint", slot = FULL },
    { label = "Windshield", slot = "1466F110" },
    { label = "Rear Windshield", slot = "40C38113" },
    { label = "Front Side Windows", slot = "75139CD6" },
    { label = "Rear Side Windows", slot = "312AAB15" },
    { label = "Tint Layout", slot = "8148C386" },
    { label = "Tint 1 Color", slot = "A008B82C" },
    { label = "Tint 2 Color", slot = "8ECA95B0" },
    { label = "Tint 3 Color", slot = "A6C3459D" },
    { label = "Headlight Tint", slot = "1EAD7C99", light = true },
    { label = "Tail Light Tint", slot = "95786AEB", light = true },
    { label = "Red", color = 1 },
    { label = "Green", color = 2 },
    { label = "Blue", color = 3 },
}

type Parts = { [string]: string } -- slot -> part code
type Car = { orig: Parts, now: Parts, picks: Parts, rgb: { number }, model: string, key: string?, tail: { number }? } -- key: model and license plate. tail: red, green, blue and strength (0 to 100) of the light behind the tail lights
local cars: { [string]: Car } = {}

local parts: { [string]: { string } } = {} -- slot -> part codes
local labels: { [string]: string } = {}
local ready = false
local focus_on: () -> () -- sorts the tints that are shown again
local answered = false
local visible = false
local status = "Loading tints..."
local clock = 0.0
local wanted: { [string]: string } = {} -- slot -> part, newest choice
local wanted_at = 0.0
local rgb_at: number? = nil
local buttons: { string } = {}
local current: string? = nil -- handle of the car you are in
local mouse: any = nil
local read_reply: any = nil
local dirty: string? = nil -- car whose changes still have to be remembered
local dirty_at = 0.0
local auto_apply = vise.storage.get("auto_apply") == true
-- Saved looks: every tint that was picked, and the glow of the lights when it was changed.
type Look = { name: string, picks: Parts, rgb: { number }?, tail: { number }?, rims: string? } -- rims: "" for how the car came, nil in looks from before 0.27: those leave them alone
local MOST_LOOKS = 8
local looks: { Look } = {}
do
    local kept: any = vise.storage.get("looks")
    if type(kept) == "table" then
        for _, l in ipairs(kept) do
            if type(l) == "table" and type(l.name) == "string" and type(l.picks) == "table" and #looks < MOST_LOOKS then
                table.insert(looks, l)
            end
        end
    else
        local only: any = vise.storage.get("look") -- up to 0.2 there was just one
        if type(only) == "table" and next(only) then
            table.insert(looks, { name = "My Look", picks = only })
        end
    end
end
local auto_look = math.clamp(tonumber(vise.storage.get("auto_look")) or 1, 1, MOST_LOOKS)
local favorites: { [string]: boolean } = {}
for code, on in pairs(if type(vise.storage.get("favorites")) == "table" then vise.storage.get("favorites") :: any else {}) do
    if type(code) == "string" and on == true then
        favorites[code] = true
    end
end
local plate_for: string?, plate_text: string? = nil, nil

local function say(text: string)
    status = text
    vise.log("[Window Tints] " .. text)
end

-- ---------------------------------------------------------------------------
-- Talking to window-tints.asi
-- ---------------------------------------------------------------------------
local function style_rank(code: string): number
    for i, style in ipairs(STYLES) do
        if style[1] == code then
            return i
        end
    end
    return 1000
end

local function natural(text: string): string
    return (string.gsub(text, "%d+", function(d) return string.format("%05d", tonumber(d) or 0) end))
end

local function load_parts(list: { string })
    parts, labels = {}, {}
    for _, entry in ipairs(list) do
        local slot, code = string.sub(entry, 1, 8), string.sub(entry, 9, 16)
        parts[slot] = parts[slot] or {}
        table.insert(parts[slot], code)
    end
    for _, codes in pairs(parts) do
        local total: { [string]: number } = {} -- how many parts share a name
        local last_tint = 0
        for _, code in ipairs(codes) do
            local rank = style_rank(code)
            local name = if rank < 1000 then STYLES[rank][2] else NAMES[code]
            if name then
                labels[code] = name
                total[name] = (total[name] or 0) + 1
                last_tint = math.max(last_tint, tonumber(string.match(name, "^Tint (%d+)$")) or 0)
            end
        end
        table.sort(codes, function(a: string, b: string)
            local ra, rb = style_rank(a), style_rank(b)
            if ra ~= rb then
                return ra < rb
            end
            local la, lb = labels[a], labels[b]
            if (la == nil) ~= (lb == nil) then
                return la ~= nil -- parts without a name go last
            end
            local na, nb = natural(la or ""), natural(lb or "")
            return if na ~= nb then na < nb else a < b
        end)
        local seen: { [string]: number } = {}
        local extra = 0
        for _, code in ipairs(codes) do
            local name = labels[code]
            if not name then -- nobody has named it: carry on the list's own numbers
                extra += 1
                labels[code] = if last_tint > 0 then "Tint " .. (last_tint + extra) else "Custom " .. extra
                vise.log("[Window Tints] " .. labels[code] .. " is part " .. code)
            elseif total[name] > 1 then -- several are called "Blue": Blue 1, Blue 2...
                seen[name] = (seen[name] or 0) + 1
                labels[code] = name .. " " .. seen[name]
            end
        end
    end
end

vise.events.on("wtints:reply", function(payload: any)
    if type(payload) ~= "table" then
        return
    end
    if payload.kind == "mouse" then
        mouse = payload
        return
    elseif payload.kind == "nomouse" then
        say("The mouse can't be used with this runner")
        return
    end
    if payload.kind == "plate" then
        if payload.car == plate_for and type(payload.plate) == "string" then
            plate_text = string.gsub(payload.plate, "%s+$", "")
        end
        return
    end
    answered = true
    if payload.kind == "scan" then
        if type(payload.error) == "string" and payload.error ~= "" then
            say(payload.error)
        elseif type(payload.parts) == "table" then
            load_parts(payload.parts)
            ready = true
            focus_on()
            say("Ready: " .. #payload.parts .. " tints found")
        end
    elseif payload.kind == "read" then
        read_reply = payload
    elseif payload.kind == "dump" then
        say(if payload.error == "" then "Saved plugins\\window-tints-data.txt" else tostring(payload.error))
    elseif payload.ok == false then
        say("The game refused that part on this car")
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

local function send(verb: string, veh: string, code: string)
    vise.events.emit("wtints:request", verb .. " " .. handle_hex(veh) .. " " .. code)
end

-- ---------------------------------------------------------------------------
-- Cars
-- ---------------------------------------------------------------------------
-- The part in a slot, or "" when it is empty or the game does not say.
local function read_slot(veh: string, slot: string): string
    local ok, hash = pcall(
        vise.native.call,
        "VEHICLE::_GET_CURRENT_MOD_ITEM_IN_SLOT_ON_VEHICLE",
        "h,u32->u32",
        veh,
        tonumber(slot, 16)
    )
    if not ok or type(hash) ~= "number" or hash == 0 or hash == 0xFFFFFFFF then
        return ""
    end
    return string.format("%08X", hash)
end

-- Every tint part on the car now. Waits a moment for the answer.
local function read_car(veh: string): Parts
    read_reply = nil
    vise.events.emit("wtints:request", "read " .. handle_hex(veh))
    for _ = 1, 5 do
        if read_reply then
            break
        end
        WAIT(0)
    end
    local out: Parts = {}
    if type(read_reply) == "table" and read_reply.ok == true and type(read_reply.parts) == "table" then
        for _, entry in ipairs(read_reply.parts) do
            out[string.sub(entry, 1, 8)] = string.sub(entry, 9, 16)
        end
        return out
    end
    for _, row in ipairs(ROWS) do -- the slower, less certain way
        local code = if row.slot then read_slot(veh, row.slot) else ""
        if row.slot and code ~= "" then
            out[row.slot] = code
        end
    end
    return out
end

local function signature(now: Parts, windows_only: boolean?): string
    local out: { string } = {}
    for _, row in ipairs(ROWS) do
        if row.slot and row.slot ~= FULL and not (windows_only and row.light) then
            table.insert(out, now[row.slot] or "-")
        end
    end
    return table.concat(out, " ")
end

local function stored(key: string): any
    local v = vise.storage.get(key)
    return if type(v) == "table" then v else {}
end

-- A car is recognized by its model and the exact parts this mod left on it.
local function find_record(model: string, sig: string): (any, number?)
    local records = stored("cars")
    for i, r in ipairs(records) do
        if type(r) == "table" and r.model == model and r.sig == sig and type(r.orig) == "table" and type(r.picks) == "table" then
            return r, i
        end
    end
    return nil, nil
end

local function load_car(veh: string): (Car, boolean)
    local now = read_car(veh)
    local ok, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
    local name = if ok then tostring(model) else "?"
    local record = find_record(name, signature(now))
    local old = cars[veh]
    local car: Car
    if record then
        car = { orig = table.clone(record.orig), now = now, picks = table.clone(record.picks), rgb = if old then old.rgb else { 255, 255, 255 }, model = name, tail = if old then old.tail else nil, key = if old then old.key else nil }
        vise.log("[Window Tints] remembered this car's tint")
    elseif old then
        old.now = now
        car = old
    else
        car = { orig = table.clone(now), now = now, picks = {}, rgb = { 255, 255, 255 }, model = name }
    end
    for other in pairs(cars) do -- forget cars that are gone
        if not Vehicle.is_valid_vehicle(other) then
            cars[other] = nil :: any
        end
    end
    cars[veh] = car
    return car, record ~= nil
end

-- Once the game has fitted everything: remember the car's look and its original parts.
local function remember(veh: string)
    local car = cars[veh]
    if not car or not Vehicle.is_valid_vehicle(veh) then
        return
    end
    local records = stored("cars")
    local _, at = find_record(car.model, signature(car.now))
    if at then
        table.remove(records, at)
    end
    car.now = read_car(veh)
    local sig = signature(car.now)
    _, at = find_record(car.model, sig)
    if next(car.picks) then
        for i = #records, 1, -1 do
            if records[i].model == car.model and records[i].sig == sig then
                table.remove(records, i)
            end
        end
        table.insert(records, { model = car.model, sig = sig, orig = car.orig, picks = car.picks })
        while #records > 40 do
            table.remove(records, 1)
        end
    end
    vise.storage.set("cars", records)

    -- Learn which parts a full tint is made of, to name it on cars that already have it.
    local full, count = car.picks[FULL], 0
    for _, row in ipairs(ROWS) do
        if row.slot and not row.light and car.picks[row.slot] then
            count += 1
        end
    end
    if full and count == 1 then
        local known = stored("full")
        if known[full] ~= signature(car.now, true) then
            known[full] = signature(car.now, true)
            vise.storage.set("full", known)
        end
    end
end

local function touched(veh: string)
    dirty, dirty_at = veh, clock + 1.0
end

local function fit(veh: string, slot: string, code: string)
    local car = cars[veh]
    if not car then
        return
    end
    send("fit", veh, code)
    if slot == FULL then
        -- A full tint replaces every window part.
        for _, row in ipairs(ROWS) do
            if row.slot and not row.light then
                car.picks[row.slot] = nil
            end
        end
    end
    car.picks[slot] = code
    touched(veh)
end

local function restore_slot(veh: string, car: Car, slot: string)
    local orig, now, mine = car.orig[slot], car.now[slot], car.picks[slot]
    if now and now ~= orig then
        send("take", veh, now)
    end
    if mine and mine ~= now and mine ~= orig then
        send("take", veh, mine)
    end
    if orig and now ~= orig then
        send("fit", veh, orig)
    end
    car.picks[slot] = nil
end

local function restore(veh: string, which: string)
    local car = cars[veh]
    if not car then
        return
    end
    local before = car.now
    car.now = read_car(veh)
    for _, row in ipairs(ROWS) do
        local slot = row.slot
        if slot and (which == "all" or which == slot or (which == FULL and not row.light)) then
            restore_slot(veh, car, slot)
        end
    end
    car.now = before -- remember() needs it to find the old record
    touched(veh)
end

local function set_rgb(veh: string)
    local car: any = cars[veh]
    local c = car.rgb
    -- Braking or hitting something makes the lights white again. The color is given again and again (see keep_glow), one step of
    -- 255 apart each time, so that it isn't taken for the one that is there already.
    car.turn = not car.turn
    if car.turn and not (c[1] == 255 and c[2] == 255 and c[3] == 255) then
        c = { c[1], c[2], if c[3] > 0 then c[3] - 1 else 1 }
    end
    pcall(vise.native.call, "GRAPHICS::_SET_LIGHTS_COLOR_FOR_ENTITY", "h,i32,i32,i32->", veh, c[1], c[2], c[3])
end

local function plain_glow(c: { number }?): boolean
    return c == nil or (c[1] == 255 and c[2] == 255 and c[3] == 255)
end

-- The game doesn't tell the glow of a car's lights, so it is remembered by the car's model and license plate.
local glow_save_at: number? = nil
local glows: { { key: string, rgb: { number }, tail: { number }? } } = {}
for _, g in ipairs(stored("glows")) do
    if type(g) == "table" and type(g.key) == "string" and type(g.rgb) == "table" and #g.rgb == 3 then
        g.tail = if type(g.tail) == "table" and #g.tail == 4 then g.tail else nil
        table.insert(glows, g)
    end
end
local function plate_key(veh: string, model: string): string?
    plate_for = handle_hex(veh)
    for _ = 1, 3 do -- a car that just appeared may not have its plate yet
        plate_text = nil
        vise.events.emit("wtints:request", "plate " .. (plate_for :: string))
        for _ = 1, 6 do
            if plate_text then
                break
            end
            WAIT(50)
        end
        if plate_text and plate_text ~= "" then
            return model .. ":" .. plate_text
        end
        WAIT(100)
    end
    return nil
end
local function remember_glow(car: Car)
    if not car.key then
        return
    end
    for i = #glows, 1, -1 do
        if glows[i].key == car.key then
            table.remove(glows, i)
        end
    end
    if not plain_glow(car.rgb) or car.tail then
        table.insert(glows, { key = car.key :: string, rgb = table.clone(car.rgb), tail = if car.tail then table.clone(car.tail) else nil })
        if #glows > 60 then
            table.remove(glows, 1)
        end
    end
    glow_save_at = clock + 1
end
-- Puts the glow back on a car you got into. Tells whether there was one.
local function bring_glow(veh: string, car: Car): boolean
    car.key = car.key or plate_key(veh, car.model)
    if plain_glow(car.rgb) and not car.tail then
        for _, g in ipairs(glows) do
            if g.key == car.key then
                car.rgb = table.clone(g.rgb)
                car.tail = if g.tail then table.clone(g.tail) else nil
            end
        end
    end
    if plain_glow(car.rgb) or not Vehicle.is_valid_vehicle(veh) then
        return car.tail ~= nil
    end
    set_rgb(veh)
    return true
end
local function change_glow(veh: string, rgb: { number }?)
    local car = cars[veh]
    if plain_glow(rgb) and plain_glow(car.rgb) then
        return
    end
    car.rgb = if rgb then table.clone(rgb) else { 255, 255, 255 }
    set_rgb(veh)
    remember_glow(car)
end

-- The game makes the glow white again whenever it does something to the lights: braking, or hitting something. So it is given
-- every frame on the car you are in, and four times a second on others you gave one.
local keep_others_at = 0.0
local function keep_glow()
    local on = if current then cars[current] else nil
    if current and on and not plain_glow(on.rgb) and Vehicle.is_valid_vehicle(current) then
        set_rgb(current)
    end
    if clock < keep_others_at then
        return
    end
    keep_others_at = clock + 0.25
    for veh, car in pairs(cars) do
        if veh ~= current and not plain_glow(car.rgb) and Vehicle.is_valid_vehicle(veh) then
            set_rgb(veh)
        end
    end
end

local function save_looks(): boolean
    return vise.storage.set("looks", looks) == true
end
local T: any -- below
local function put_look(veh: string, look: Look)
    local car = cars[veh]
    if car.picks[FULL] and not look.picks[FULL] then
        restore(veh, FULL)
    end
    for _, row in ipairs(ROWS) do -- what this look doesn't have goes back to stock
        local slot = row.slot
        if slot and slot ~= FULL and car.picks[slot] and not look.picks[slot] then
            restore(veh, slot)
        end
    end
    for _, row in ipairs(ROWS) do -- Full Tint is first, single windows go over it
        local code = if row.slot then look.picks[row.slot] else nil
        if row.slot and type(code) == "string" and labels[code] then
            fit(veh, row.slot, code)
            WAIT(100)
            if not Vehicle.is_valid_vehicle(veh) then
                return
            end
        end
    end
    change_glow(veh, look.rgb)
    car.tail = if look.tail and #look.tail == 4 then table.clone(look.tail) else nil
    remember_glow(car)
    if look.rims and veh == current then
        T.rim_want(look.rims)
    end
end
-- Does the car look like this one now?
local function wears(car: Car, look: Look): boolean
    local rims = T.rim_name()
    if rims and look.rims and rims ~= look.rims then
        return false
    end
    for slot, code in pairs(look.picks) do
        if car.picks[slot] ~= code then
            return false
        end
    end
    for slot in pairs(car.picks) do
        if not look.picks[slot] then
            return false
        end
    end
    local a, b = car.rgb, look.rgb or { 255, 255, 255 }
    for i = 1, 4 do
        if (if car.tail then car.tail[i] else -1) ~= (if look.tail then look.tail[i] else -1) then
            return false
        end
    end
    return a[1] == b[1] and a[2] == b[2] and a[3] == b[3]
end
local function new_name(): string
    for i = 1, MOST_LOOKS + 1 do
        local name, taken = "Look " .. i, false
        for _, l in ipairs(looks) do
            taken = taken or l.name == name
        end
        if not taken then
            return name
        end
    end
    return "Look"
end

local function press(name: string, veh: string?)
    local what, n = string.match(name, "^(%a+) ?(%d*)$")
    local at = tonumber(n or "") or 0
    if what == "auto" then
        auto_apply = not auto_apply
        vise.storage.set("auto_apply", auto_apply)
        say(if not auto_apply then "Auto look is off" elseif #looks == 0 then "Save a look first, then it goes on every car" else "Every car you get in gets the look " .. looks[math.min(auto_look, #looks)].name)
    elseif what == "dump" then
        vise.events.emit("wtints:request", "dump")
    elseif what == "drop" then
        local gone = table.remove(looks, at)
        if gone then
            if auto_look > at then
                auto_look -= 1
                vise.storage.set("auto_look", auto_look)
            end
            save_looks()
            say("Deleted " .. gone.name)
        end
    elseif not veh or not cars[veh] then
        say("Get in a car first")
    elseif what == "save" or what == "again" then
        local car = cars[veh]
        local rims = T.rim_name()
        if not next(car.picks) and plain_glow(car.rgb) and not car.tail and (rims or "") == "" then
            say("Change something first, then save")
            return
        end
        local look: Look = { name = new_name(), picks = table.clone(car.picks), rgb = if plain_glow(car.rgb) then nil else table.clone(car.rgb), tail = if car.tail then table.clone(car.tail) else nil, rims = rims }
        if what == "again" and looks[at] then
            look.name = looks[at].name
            looks[at] = look
        elseif #looks >= MOST_LOOKS then
            say("All " .. MOST_LOOKS .. " places are taken: replace or delete one on the Looks page")
            return
        else
            table.insert(looks, look)
        end
        say(if save_looks() then "Look saved as " .. look.name else "Could not save the look")
    elseif what == "put" and looks[at] then
        put_look(veh, looks[at])
        say(looks[at].name .. " is on")
    elseif what == "stock" then
        restore(veh, "all")
        T.rim_want("")
        cars[veh].tail = nil
        change_glow(veh, nil)
        remember_glow(cars[veh])
        say("Back to stock")
    end
end

-- ---------------------------------------------------------------------------
-- Input
-- ---------------------------------------------------------------------------
local function usable(row: Row): boolean
    return row.slot == nil or (parts[row.slot] ~= nil and #parts[row.slot] > 0)
end

local full_names: { [string]: string } = {} -- window parts -> full tint, for cars tinted earlier
local function load_full_names()
    full_names = {}
    for code, sig in pairs(stored("full")) do
        if type(sig) == "string" then
            full_names[sig] = code
        end
    end
end

type Field = {
    label: string,
    value: (() -> string)?, -- a choice, stepped through
    step: ((number) -> ())?,
    get: (() -> number)?, -- a number: slider and type-in box
    set: ((number) -> ())?,
    low: number?, high: number?, by: number?, unit: string?,
    options: { string }?, -- side by side, one of them on
    which: (() -> number)?,
    pick: ((number) -> ())?,
}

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
type Menu = { v: number, look: number, hue: number, gray: boolean, size: number, solid: number, match: boolean, tips: boolean, key: string, x: number, y: number }
local function plain_menu(): Menu
    return { v = 2, look = 1, hue = 335, gray = false, size = 100, solid = 96, match = true, tips = true, key = OPEN_KEY, x = -1, y = 60 }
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

-- The Car Stickers menu can look the same: then a change of the look in one goes to the other. They also tell each
-- other which key opens them, so that they never use the same one.
local other_key = "HOME"
local function tell(changed: boolean, ask: boolean?)
    vise.events.emit("carmenus:look", {
        from = "tints", key = menu.key, changed = changed and menu.match, ask = ask == true,
        look = menu.look, hue = menu.hue, gray = menu.gray, size = menu.size, solid = menu.solid,
    })
end
-- While a number or a new key is being typed here, the other menu leaves the keyboard alone.
local busy_until = 0.0
local function keep_keys()
    vise.events.emit("wtints:request", "type")
    vise.events.emit("carmenus:typing", "tints")
end
vise.events.on("carmenus:typing", function(who: any)
    if who == "stickers" then
        busy_until = clock + 0.5
    end
end)
local function look_changed()
    menu_changed()
    tell(true)
end
vise.events.on("carmenus:look", function(p: any)
    if type(p) ~= "table" or p.from ~= "stickers" then
        return
    end
    if type(p.key) == "string" and OPEN_KEYS[p.key] then
        other_key = p.key
    end
    if p.ask == true then
        tell(false)
    end
    if menu.match and LOOKS[p.look] and type(p.hue) == "number" and type(p.size) == "number" and type(p.solid) == "number" then
        menu.look, menu.hue, menu.gray = p.look, math.clamp(p.hue, 0, 360), p.gray == true
        menu.size, menu.solid = math.clamp(p.size, 80, 160), math.clamp(p.solid, 40, 100)
        menu_changed()
    end
end)
tell(false, true)

local function closest(list: { number }, v: number): number
    local best = 1
    for i, m in ipairs(list) do
        if math.abs(m - v) < math.abs(list[best] - v) then
            best = i
        end
    end
    return best
end
local function glow(which: number): Field
    return {
        label = ROWS[which].label, unit = "", low = 0, high = 255, by = 15,
        get = function()
            local on = if current then cars[current] else nil
            return if on then on.rgb[ROWS[which].color :: number] else 255
        end,
        set = function(v)
            local on = if current then cars[current] else nil
            if on then
                on.rgb[ROWS[which].color :: number] = math.floor(v + 0.5)
                rgb_at = clock + 0.1
            else
                say("Get in a car first")
            end
        end,
    }
end
local FIELDS: { [string]: Field } = {
    red = glow(12), green = glow(13), blue = glow(14),
    tail_hue = { label = "Any Color", unit = "", low = 0, high = 359, by = 5, get = function()
        local on = if current then cars[current] else nil
        return if on and on.tail then T.hue_of(on.tail) else 0
    end,
    set = function(v)
        local on = if current then cars[current] else nil
        if on then
            local c = {}
            for i, turn in ipairs({ 0, 240, 120 }) do
                c[i] = math.floor(math.clamp(math.abs((v + turn) % 360 / 60 - 3) - 1, 0, 1) * 235 + 20.5)
            end
            on.tail = { c[1], c[2], c[3], if on.tail then on.tail[4] else 50 }
            remember_glow(on)
        else
            say("Get in a car first")
        end
    end },
    tail_power = { label = "Strength", unit = "%", low = 0, high = 100, by = 5, get = function()
        local on = if current then cars[current] else nil
        return if on and on.tail then on.tail[4] else 50
    end,
    set = function(v)
        local on = if current then cars[current] else nil
        if on and on.tail then
            on.tail[4] = math.floor(v + 0.5)
            remember_glow(on)
        else
            say(if on then "Pick a color first" else "Get in a car first")
        end
    end },
    auto = { label = "Auto Look", options = { "On", "Off" }, which = function()
        return if auto_apply then 1 else 2
    end,
    pick = function(i)
        if (i == 1) ~= auto_apply and #buttons < 3 then
            table.insert(buttons, "auto")
        end
    end },
    every = { label = "Look", value = function()
        local l = looks[math.min(auto_look, #looks)]
        return if l then l.name else "No saved looks yet"
    end,
    step = function(d)
        if #looks > 0 then
            auto_look = (math.min(auto_look, #looks) - 1 + d) % #looks + 1
            vise.storage.set("auto_look", auto_look)
        end
    end },
    match = { label = "Match Decals", options = { "On", "Off" }, which = function()
        return if menu.match then 1 else 2
    end,
    pick = function(i)
        menu.match = i == 1
        menu_changed()
        if menu.match then
            tell(false, true) -- the other menu answers with its look
        end
    end },
    look = { label = "Background", options = LOOKS, which = function()
        return menu.look
    end,
    pick = function(i)
        menu.look = i
        look_changed()
    end },
    hue = { label = "Any Color", unit = "", low = 0, high = 360, by = 5, get = function()
        return menu.hue
    end,
    set = function(v)
        menu.hue, menu.gray = math.floor(v + 0.5), false
        look_changed()
    end },
    solid = { label = "Solidness", unit = "%", low = 40, high = 100, by = 5, get = function()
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
    tips = { label = "Tips", options = { "Show", "Hide" }, which = function()
        return if menu.tips then 1 else 2
    end,
    pick = function(i)
        menu.tips = i == 1
        menu_changed()
    end },
}

-- Everything the redesign of 0.22 brought, in one table: Luau allows 200 names at the top of a file.
type Spot = { kind: string, id: string, x: number, y: number, w: number, h: number, text: string?, icon: string?, words: boolean? }
local W, HEAD = 540, 56
-- LEFT_X, TRACK_X and TRACK_W change with the page: Settings has longer words beside its icons.
local LEFT_X, RIGHT_X, BTN, BOX_X, BOX_W = 180, 510, 28, 426, 84
local TRACK_X, TRACK_W = 222, 152
local PAGES = { { name = "Windows", icon = "car-front" }, { name = "Lights", icon = "lightbulb" }, { name = "Looks", icon = "sparkles" }, { name = "Settings", icon = "settings" } }
local page_no = 1
T = {
    row = 0, -- the row of ROWS whose tints are shown; 0: none
    pats = false, -- the page with the patterns
    view = 0, -- the car from the front, or 1 from the back
    kind = 1, page = 1, list = {} :: { string }, ready = {} :: { [string]: any }, tries = 0, ask_at = 0,
    -- What each row of ROWS is, in words. pane: its letter in the pictures. icon: when it is no window.
    ABOUT = {
        { name = "Whole Car", words = "One tint for every window", long = "One tint for every window. It replaces the ones you set one by one.", pane = "a" },
        { name = "Windshield", words = "The glass in front of you", long = "The glass in front of you", pane = "w" },
        { name = "Rear Window", words = "The glass behind you", long = "The glass behind you", pane = "b" },
        { name = "Front Side Windows", words = "Driver and passenger door", long = "The windows of the driver and the passenger", pane = "f" },
        { name = "Rear Side Windows", words = "Back doors and small windows", long = "The back doors, and the small windows behind them", pane = "r" },
        { name = "Pattern", words = "How the colors lie on the glass", long = "How the colors lie on the glass. Then pick the colors.", icon = "layers" },
        { name = "Color 1", words = "The first color of the pattern", long = "The first color of the pattern", icon = "palette" },
        { name = "Color 2", words = "The second color of the pattern", long = "The second color of the pattern", icon = "palette" },
        { name = "Color 3", words = "The third color of the pattern", long = "The third color of the pattern", icon = "palette" },
        { name = "Headlight Film", words = "Smoked or colored lenses in front", long = "Smoked or colored lenses over the headlights", icon = "lightbulb" },
        { name = "Tail Light Film", words = "Smoked or colored lenses at the back", long = "Smoked or colored lenses over the tail lights", icon = "car" },
    },
    ROW_OF = { w = 2, b = 3, f = 4, r = 5 },
    KINDS = { "All", "Favorites", "Smoke", "Front + Back", "Colors", "More" },
    GLOWS = {
        { "White", 255, 255, 255 }, { "Warm", 255, 200, 110 }, { "Race Yellow", 255, 225, 40 }, { "Amber", 255, 165, 20 }, { "Orange", 255, 130, 40 }, { "Lava", 255, 75, 15 },
        { "Red", 255, 40, 50 }, { "Hot Pink", 255, 20, 110 }, { "Pink", 255, 60, 150 }, { "Magenta", 255, 40, 235 }, { "Purple", 168, 80, 255 }, { "Blacklight", 95, 20, 255 },
        { "Deep Blue", 15, 40, 255 }, { "Blue", 60, 110, 255 }, { "Ice Blue", 150, 205, 255 }, { "Cyan", 40, 220, 210 }, { "Green", 70, 255, 100 }, { "Toxic", 180, 255, 20 },
    },
    -- For the tail lights: the color of the light, and which of the game's films goes on the lens with it.
    TAILS = {
        { "Stock red", 255, 30, 30 }, { "Orange", 255, 110, 15, "Orange" }, { "Yellow", 255, 200, 30, "Yellow" }, { "Green", 40, 255, 80, "Green" }, { "Cyan", 30, 220, 255, "Cyan" },
        { "Blue", 30, 70, 255, "Blue" }, { "Purple", 150, 45, 255, "Purple" }, { "Pink", 255, 40, 150, "Pink" }, { "White", 255, 245, 235 },
    },
    TAIL = "95786AEB",
    where = {} :: { [string]: any }, -- where the tail lights of a car are, on it
    BLACK = { Light = 0.50, Medium = 0.68, Deep = 0.80, Dark = 0.90, Limo = 0.95, Blackout = 0.97, Murdered = 1, Smoke = 0.65 },
    SAID = {
        ["Light Smoke"] = "Light gray", ["Medium Smoke"] = "Medium gray", ["Deep Smoke"] = "Dark gray", ["Dark Smoke"] = "Almost black",
        ["Limo Tint"] = "Black", Blackout = "Black", ["Murdered Out"] = "The blackest one", ["No Tint"] = "Clear glass",
    },
}
-- ---- the color of the tail lights ----
-- The game has one glow for all lights of a car. So the tail lights get one of the game's films on the lens, and a light of our own
-- right behind each of them. That one is there for as long as you are in the car.
function T.film_for(name: string?): string?
    local best: string? = nil
    for _, code in parts[T.TAIL] or {} do
        local label = labels[code] or ""
        if name and string.match(label, "^%a+") == name and (not best or label == name .. " Tint") then
            best = code
        end
    end
    return best
end
function T.set_tail(n: number)
    local car = if current then cars[current] else nil
    local t = T.TAILS[n]
    if not car then
        say("Get in a car first")
        return
    end
    local film, mine = T.film_for(t[5]), T.film_name(car)
    if film then
        wanted[T.TAIL], wanted_at = film, clock + 0.15
    elseif T.COLORS[string.match(mine, "^%a+") or ""] and #buttons < 3 then -- the film of the color before. A smoked one stays
        wanted[T.TAIL] = nil :: any
        table.insert(buttons, T.TAIL)
    end
    car.tail = if n == 1 then nil else { t[2], t[3], t[4], if car.tail then car.tail[4] else 50 }
    remember_glow(car)
    say(if n == 1 then "The tail lights are as they came" else "Tail lights: " .. string.lower(t[1]) .. (if film or not t[5] then "" else ". The game has no film of it, so it's only the light"))
end
function T.film_name(car: Car): string
    local code = wanted[T.TAIL] or car.picks[T.TAIL]
    return if code then labels[code] or "" else ""
end
function T.hue_of(c: { number }): number
    local most, least = math.max(c[1], c[2], c[3]), math.min(c[1], c[2], c[3])
    if most == least then
        return 0
    end
    local d = most - least
    local h = if most == c[1] then (c[2] - c[3]) / d % 6 elseif most == c[2] then (c[3] - c[1]) / d + 2 else (c[1] - c[2]) / d + 4
    return math.floor(h * 60 + 0.5) % 360
end
function T.find_tails(veh: string): { any }? -- both, on the car: right, front and up from its middle
    local out: { any } = {}
    for _, name in { "taillight_l", "taillight_r" } do
        local hash = vise.joaat(name)
        local ok, bone = pcall(vise.native.call, "ENTITY::GET_ENTITY_BONE_INDEX_BY_NAME", "h,i32->i32", veh, if hash >= 0x80000000 then hash - 0x100000000 else hash)
        if ok and type(bone) == "number" and bone >= 0 then
            local good, x, y, z = pcall(vise.native.call, "ENTITY::GET_WORLD_POSITION_OF_ENTITY_BONE", "h,i32->v3", veh, bone)
            if good and type(x) == "number" and type(y) == "number" and type(z) == "number" then
                local fine, a, b, c = pcall(vise.native.call, "ENTITY::GET_OFFSET_FROM_ENTITY_GIVEN_WORLD_COORDS", "h,v3->v3", veh, x, y, z)
                if fine and type(a) == "number" and type(b) == "number" and type(c) == "number" and b < -0.8 and math.abs(a) > 0.2 and math.abs(a) < 2 then
                    table.insert(out, { a, b - 0.22, c })
                end
            end
        end
    end
    if #out == 2 then
        return out
    end
    -- without those bones: the corners at the back, by the car's size
    local low, high = buffer.create(16), buffer.create(16)
    local known, model = pcall(vise.native.call, "ENTITY::GET_ENTITY_MODEL", "h->u64", veh)
    if known and pcall(vise.native.call, "MISC::GET_MODEL_DIMENSIONS", "u64,buf,buf->", model, low, high) then
        local x0, y0, z0 = buffer.readf32(low, 0), buffer.readf32(low, 4), buffer.readf32(low, 8)
        local x1, z1 = buffer.readf32(high, 0), buffer.readf32(high, 8)
        if x1 - x0 > 0.8 and x1 - x0 < 5 and y0 < -0.8 and z1 > z0 then
            local side, up = (x1 - x0) / 2 * 0.74, z0 + (z1 - z0) * 0.52
            return { { -side, y0 - 0.15, up }, { side, y0 - 0.15, up } }
        end
    end
    return nil
end
function T.light_tails() -- every frame
    local veh = current
    local car = if veh then cars[veh] else nil
    if not veh or not car or not car.tail then
        return
    end
    local at = T.where[veh]
    if at == nil then
        at = T.find_tails(veh) or false
        T.where = { [veh] = at }
        vise.log("[Window Tints] tail lights " .. (if at then string.format("at %.2f %.2f %.2f", at[1][1], at[1][2], at[1][3]) else "weren't found"))
    end
    for _, p in at or {} do
        local ok, x, y, z = pcall(vise.native.call, "ENTITY::GET_OFFSET_FROM_ENTITY_IN_WORLD_COORDS", "h,v3->v3", veh, p[1], p[2], p[3])
        if ok and type(x) == "number" and type(y) == "number" and type(z) == "number" then
            pcall(vise.native.call, "GRAPHICS::DRAW_LIGHT_WITH_RANGE", "v3,i32,i32,i32,f32,f32->", x, y, z, car.tail[1], car.tail[2], car.tail[3], 2.8, car.tail[4] * 3.0)
        end
    end
end
-- A color to show for a tint, or nil. The game doesn't tell the real ones, so these go by the names.
T.COLORS = {
    Cyan = { 0.10, 0.72, 0.80 }, Blue = { 0.12, 0.30, 0.90 }, Green = { 0.12, 0.65, 0.28 }, Orange = { 0.98, 0.50, 0.10 },
    Pink = { 1, 0.40, 0.72 }, Purple = { 0.52, 0.20, 0.86 }, Red = { 0.85, 0.10, 0.12 }, Yellow = { 0.96, 0.82, 0.15 },
}
-- How a tint looks on glass: its color, and how solid it is. back: on the rear half of the car.
function T.shade(name: string?, back: boolean?): ({ number }?, number)
    if not name then
        return nil, 0
    end
    local front, rear = string.match(name, "^Front (%d+)%% Back (%d+)%%")
    local percent = tonumber(string.match(name, "^(%d+)%% Black") or (if back then rear else front) or "")
    if percent then
        return { 0.03, 0.035, 0.045 }, 0.15 + 0.85 * percent / 100
    end
    local first = string.match(name, "^%a+") or ""
    if T.COLORS[first] then
        return T.COLORS[first], 0.66
    elseif T.BLACK[first] then
        return { 0.03, 0.035, 0.045 }, T.BLACK[first]
    elseif first == "Factory" or name == "No Tint" or name == "Stock" then
        return nil, 0
    end
    return { 0.06, 0.07, 0.09 }, 0.60
end
function T.group(name: string): number
    local first = string.match(name, "^%a+") or ""
    if first == "Front" then
        return 4
    elseif T.COLORS[first] then
        return 5
    elseif T.BLACK[first] or first == "Shade" or string.match(name, "^%d+%% Black") then
        return 3
    end
    return 6
end
function T.describe(name: string): string
    if T.SAID[name] then
        return T.SAID[name]
    end
    local front, rear = string.match(name, "^Front (%d+)%% Back (%d+)%%")
    if front then
        return "Two shades, front and back"
    elseif string.match(name, "^%d+%% Black") then
        return "Black, " .. string.match(name, "^%d+%%") .. " dark"
    end
    local first = string.match(name, "^%a+") or ""
    if T.COLORS[first] then
        return first .. " glass"
    elseif first == "Smoke" or first == "Shade" then
        return "Gray glass"
    elseif first == "Factory" then
        return "One of the game's own"
    elseif first == "Layout" or first == "Windowtint" then
        return "A way to lay out the colors"
    end
    return "The game doesn't name its color"
end
-- The tint of each window: w, b, f, r -> its name. get: the part in a slot. now: also what the game says is on it.
function T.glass(get: (string) -> string?, now: Parts?): { [string]: string? }
    local out: { [string]: string? } = {}
    local full = get(FULL)
    for pane, row in pairs(T.ROW_OF) do
        local slot = ROWS[row].slot :: string
        local code = get(slot) or full or (if now then now[slot] else nil)
        out[pane] = if code then labels[code] else nil
    end
    return out
end
function T.worn(car: Car): { [string]: string? } -- the car you are in, with what was just clicked
    return T.glass(function(slot)
        if wanted[FULL] and slot ~= FULL then
            return wanted[slot]
        end
        return wanted[slot] or car.picks[slot]
    end, car.now)
end
-- What a row says: the name of its tint, a color for the dot beside it, and whether it is only there because of Whole Car.
function T.value(i: number, car: Car?): (string, { number }?, boolean)
    local slot = ROWS[i].slot :: string
    if not usable(ROWS[i]) then
        return "None in the game", nil, false
    elseif not car then
        return "", nil, false
    end
    local code, through = wanted[slot] or (if wanted[FULL] and i <= 9 then nil else car.picks[slot]), false
    if not code and i >= 2 and i <= 5 and (wanted[FULL] or car.picks[FULL]) then
        code, through = wanted[FULL] or car.picks[FULL], true
    end
    code = code or (if i == 1 then full_names[signature(car.now, true)] else car.now[slot])
    local name = if code then labels[code] or "Unknown" else nil
    if not name and i == 1 then
        for pane in pairs(T.ROW_OF) do
            if car.picks[ROWS[T.ROW_OF[pane]].slot :: string] then
                return "Mixed", nil, false
            end
        end
    end
    local c, solid = T.shade(name, i == 3 or i == 5)
    return if through then "Whole Car" else name or "Stock", if c then UI.mix({ 0.62, 0.68, 0.75 }, c, solid) else nil, through
end
function T.glow_name(rgb: { number }?): string?
    if plain_glow(rgb) then
        return nil
    end
    local best, name = 1e9, ""
    for _, g in T.GLOWS do
        local d = (g[2] - (rgb :: any)[1]) ^ 2 + (g[3] - (rgb :: any)[2]) ^ 2 + (g[4] - (rgb :: any)[3]) ^ 2
        if d < best then
            best, name = d, g[1]
        end
    end
    return name
end
-- A saved look, or a car's tints, in a few words: "Limo Tint, 2 more, purple glow".
function T.summary(picks: Parts, rgb: { number }?, tail: { number }?, rims: string?): string
    local out: { string }, more = {}, 0
    for i, row in ipairs(ROWS) do
        local code = if row.slot then picks[row.slot] else nil
        if code then
            if #out == 0 then
                table.insert(out, (labels[code] or "Tint") .. (if i == 1 then "" elseif i >= 10 then " " .. (if i == 10 then "headlights" else "tail lights") elseif i <= 5 then " " .. string.lower(T.ABOUT[i].name) else ""))
            else
                more += 1
            end
        end
    end
    if more > 0 then
        table.insert(out, more .. " more")
    end
    local g = T.glow_name(rgb)
    if g then
        table.insert(out, (if #out > 0 then string.lower(g) else g) .. " glow")
    end
    if tail then
        table.insert(out, if #out > 0 then "tail lights" else "Tail lights")
    end
    if rims and rims ~= "" then
        table.insert(out, (if #out > 0 then string.lower(rims) else rims) .. (if string.find(rims, "Wheels") then "" else " rims"))
    end
    return if #out == 0 then "Nothing changed" else table.concat(out, ", ")
end
-- The pictures of the car you are in. Vice Wraps.exe makes them once for each car, by way of vice-wraps.asi.
function T.model(): string
    local car = if current then cars[current] else nil
    if not car then
        return ""
    end
    local s = string.upper((string.gsub(car.model, "^0[xX]", "")))
    return string.rep("0", math.max(0, 16 - #s)) .. s
end
function T.fetch()
    local model = T.model()
    if model ~= T.asked_for then
        T.asked_for, T.tries, T.ask_at = model, 0, 0
    end
    if model ~= "" and T.ready[model] == nil and T.tries < 6 and clock >= T.ask_at then
        T.tries += 1
        T.ask_at = clock + 1.5
        vise.events.emit("vicewraps:order", "tint " .. model)
    end
end
vise.events.on("vicewraps:tintcar", function(p: any)
    if type(p) ~= "table" or type(p.model) ~= "string" then
        return
    end
    if p.how == "wait" then
        T.tries = 0
    elseif p.how == "none" then
        T.ready[p.model] = false
    elseif p.how == "ready" and type(p.parts) == "string" and type(p.map) == "string" then
        local have = {}
        for part in string.gmatch(p.parts, "%S+") do
            have[part] = true
        end
        T.ready[p.model] = if have["0"] and have["1"] then { have = have, map = string.split(p.map, "/") } else false
    end
end)
-- The window or light at a place of the picture, 0 to 1 each way: its letter in the pictures, or nil.
function T.at(u: number, v: number): string?
    local pics = T.ready[T.model()]
    if pics then
        local line = pics.map[T.view + 1]
        local x, y = math.floor(u * 59), math.floor(v * 26)
        if not line or x < 0 or x >= 59 or y < 0 or y >= 26 then
            return nil
        end
        local c = string.sub(line, y * 59 + x + 1, y * 59 + x + 1)
        return if T.ROW_OF[c] then c elseif c == "l" then "l" else nil
    end
    -- the car from above, front to the left
    local x, y = (u - 0.5) * 708 / 312 * 125 + 125, v * 125
    for _, z in ipairs({ { "l", 14, 20, 34, 44 }, { "l", 14, 81, 34, 105 }, { "t", 222, 20, 244, 48 }, { "t", 222, 77, 244, 105 }, { "f", 78, 16, 136, 34 }, { "f", 78, 91, 136, 109 }, { "r", 136, 16, 198, 34 }, { "r", 136, 91, 198, 109 }, { "w", 68, 34, 106, 91 }, { "b", 170, 34, 204, 91 } }) do
        if x >= z[2] and x < z[4] and y >= z[3] and y < z[5] then
            return z[1] :: string
        end
    end
    return nil
end
-- The tints to choose from: "" is stock. Favorites come first.
function T.fill()
    local slot = if T.row > 0 then ROWS[T.row].slot else nil
    local codes: { string } = if slot then parts[slot] or {} else {}
    local seen: { [number]: boolean } = {}
    T.list, T.kinds = {}, { 1, 2 }
    T.rows = math.clamp(math.ceil((#codes + 1) / 2), 2, 3) -- less room when there are only a few
    if T.kind == 1 and #codes > 0 then
        table.insert(T.list, "")
    end
    for _, first in { true, false } do
        for _, code in codes do
            local group = T.group(labels[code] or "")
            seen[group] = true
            if (favorites[code] == true) == first and (T.kind == 1 or T.kind == group or (T.kind == 2 and first)) then
                table.insert(T.list, code)
            end
        end
    end
    local some = 0
    for _ in seen do
        some += 1
    end
    for g = 3, 6 do
        if seen[g] and some > 1 then
            table.insert(T.kinds, g)
        end
    end
    T.page = math.clamp(T.page, 1, T.pages())
end
function T.pages(): number
    return math.max(1, math.ceil(#T.list / 6))
end
function T.open(i: number)
    if not usable(ROWS[i]) then
        say(if ready then "The game has no tints for this" else "Get in a car to load the tints")
        return
    end
    page_no = if i >= 10 then 2 else 1
    T.row, T.kind, T.page = i, 1, 1
    T.fill()
    local car = if current then cars[current] else nil
    local slot = ROWS[i].slot :: string
    local at = if car then table.find(T.list, car.picks[slot] or car.now[slot] or "") else nil
    T.page = if at then (at - 1) // 6 + 1 else 1
end
focus_on = function()
    T.fill()
end

-- Where everything is, for a menu size of 100%. Drawing and clicking both go by this.
-- Chrome rims: vice-wraps-rims.asi looks through the game's parts and fits them; this only shows what it found.
T.rim = { open = false, list = {} :: { any }, on = 0, state = "", at = 0, tries = 0, busy = false, check = nil :: any }
T.RIM_ROWS = 8
function T.rim_ask() -- what there is and what this car has
    if current then
        T.rim.at, T.rim.busy = clock, true
        vise.events.emit("vwrims:order", (if T.rim.open and visible then "look " else "peek ") .. handle_hex(current))
    end
end
function T.rim_name(): string? -- what is on this car, "" for how it came; nil while that isn't known
    local rim = T.rim
    if not rim.known or rim.car ~= current then
        return nil
    end
    return rim.want or (if rim.list[rim.on] then rim.list[rim.on].name else "")
end
function T.rim_want(name: string) -- by a look: as soon as it is known what there is
    T.rim.want, T.rim.want_until = name, clock + 15
    if not T.rim.known and not T.rim.busy then
        T.rim_ask()
    end
end
function T.rim_put(i: number, quiet: boolean?) -- 0: back to how the car came
    local veh = current
    if not veh or T.rim.busy or (i > 0 and not T.rim.list[i]) then
        return
    end
    vise.events.emit("vwrims:order", "put " .. handle_hex(veh) .. " " .. T.model() .. " " .. i)
    T.rim.on, T.rim.check = i, { at = clock + 1.1 }
    if quiet then
        return
    end
    say(if i > 0 then "Rims: " .. T.rim.list[i].name else "The rims are back to how they came")
end
function T.rim_tick() -- every frame
    local rim = T.rim
    if rim.car ~= current then
        rim.car, rim.on, rim.check, rim.tries, rim.busy, rim.known, rim.want, rim.first = current, 0, nil, 0, false, false, nil, clock + 1.5
        rim.state = if #rim.list > 0 then "" else rim.state
        if rim.open and current then
            T.rim_ask()
        end
    end
    if rim.first and clock >= rim.first then -- once for every car you get in, so that looks know its rims
        rim.first = nil
        if current and not rim.known and not rim.busy then
            T.rim_ask()
        end
    end
    if rim.busy and not (visible and rim.open) and clock > rim.at + 4 then
        rim.busy = false -- without the plugin, or still loading: a look asks again
        if rim.want and clock < rim.want_until then
            T.rim_ask()
        end
    end
    if rim.want and current and rim.known and not rim.busy and not rim.check then
        local name, at = rim.want, if rim.want == "" then 0 else nil
        for i, f in rim.list do
            at = if f.name == name then i else at
        end
        rim.want = nil
        if not at then
            say("The rims of this look aren't there")
        elseif at ~= rim.on then
            T.rim_put(at, true)
        end
    elseif rim.want and clock > rim.want_until then
        rim.want = nil
    end
    if rim.check and clock >= rim.check.at then
        rim.check = nil
        T.rim_ask()
    end
    if visible and rim.open and current and rim.busy and clock > rim.at + 4 then -- no answer
        rim.tries += 1
        if rim.tries >= 3 then
            rim.busy, rim.state = false, "vice-wraps-rims.asi is not in the plugins folder"
        else
            T.rim_ask()
        end
    end
end
vise.events.on("vwrims:reply", function(p: any)
    local rim = T.rim
    if type(p) ~= "table" or not current or rim.car ~= current then
        return
    end
    if p.kind == "note" then
        say(tostring(p.text))
        return
    end
    rim.busy, rim.tries = false, 0
    if p.kind == "problem" then
        rim.state = tostring(p.text)
        return
    elseif p.kind ~= "rims" or type(p.list) ~= "table" then
        return
    end
    if p.ok ~= true then
        rim.state = "This car's parts can't be read"
        return
    end
    local names: { [string]: number }, list = {}, {}
    for _, f in p.list do
        names[f.name] = (names[f.name] or 0) + 1
        table.insert(list, { name = if names[f.name] > 1 then f.name .. " " .. names[f.name] else f.name, about = f.about })
    end
    rim.list = list
    rim.known = true
    if not rim.check then
        rim.on = p.on
    end
    rim.state = if #list > 0 then "" else "No chrome found in the game's parts"
end)
function T.rim_rows(): { any }
    local rim, rows = T.rim, {}
    if #rim.list == 0 or rim.state ~= "" or not current then
        return { { "norims", "norims", 96 } }
    end
    rim.page = math.clamp(rim.page or 1, 1, math.ceil(#rim.list / T.RIM_ROWS))
    table.insert(rows, { "rim", "rim0", 52 })
    for i = (rim.page - 1) * T.RIM_ROWS + 1, math.min(#rim.list, rim.page * T.RIM_ROWS) do
        table.insert(rows, { "rim", "rim" .. i, 52 })
    end
    if #rim.list > T.RIM_ROWS then
        table.insert(rows, { "rimpager", "rimpager", 34 })
    end
    return rows
end
function T.spots(): { Spot }
    local key = page_no .. " " .. T.row .. " " .. tostring(T.pats) .. " " .. #looks .. " " .. (T.rows or 3) .. (if T.rim.open then " rims " .. #T.rim.list .. " " .. T.rim.state .. tostring(current) .. (T.rim.page or 1) else "")
    if T.key == key then
        return T.now
    end
    local out: { Spot }, y = {}, HEAD + 50
    local function card(rows: { { any } }) -- kind, id, height
        local box: Spot = { kind = "card", id = "", x = 16, y = y, w = W - 32, h = 0 }
        table.insert(out, box)
        y += 7
        for _, r in rows do
            table.insert(out, { kind = r[1], id = r[2], x = 16, y = y, w = W - 32, h = r[3], text = r[4], icon = r[5] })
            y += r[3]
        end
        y += 7
        box.h = y - box.y
        y += 10
    end
    local function line(list: { { any } }) -- buttons side by side: id, words, icon
        local one = (W - 32 - 8 * (#list - 1)) / #list
        for i, b in list do
            table.insert(out, { kind = "button", id = b[1], text = b[2], icon = b[3], words = true, x = 16 + (i - 1) * (one + 8), y = y, w = one, h = 42 })
        end
        y += 42 + 12
    end
    if page_no <= 2 and T.row > 0 then
        card({ { "back", "back", 40 } })
        card({ { "kinds", "kinds", 38 }, { "grid", "grid", (T.rows or 3) * 126 }, { "pager", "grid", 34 } })
    elseif page_no == 1 and T.rim.open then
        card({ { "back", "back", 40 } })
        card(T.rim_rows())
    elseif page_no == 1 and T.pats then
        card({ { "back", "back", 40 } })
        card({ { "win", "r6", 56 }, { "win", "r7", 56 }, { "win", "r8", 56 }, { "win", "r9", 56 } })
    elseif page_no == 1 then
        card({ { "hero", "hero", 162 } })
        card({ { "win", "r1", 56 }, { "win", "r2", 56 }, { "win", "r4", 56 }, { "win", "r5", 56 }, { "win", "r3", 56 }, { "more", "pats", 52, "Patterns", "layers" }, { "more", "rims", 52, "Chrome Rims", "disc-3" } })
        line({ { "save", "Save This Look", "bookmark" }, { "stock", "Back to Stock", "rotate-ccw" } })
    elseif page_no == 2 then
        card({ { "lights", "lights", 112 } })
        card({ { "win", "r10", 54 }, { "win", "r11", 54 } })
        card({ { "glowhead", "rgb", 44 }, { "glows", "glows", 74 }, { "number", "red", 33 }, { "number", "green", 33 }, { "number", "blue", 33 } })
        card({ { "tailhead", "tailhead", 44 }, { "tails", "tails", 40 }, { "number", "tail_hue", 33 }, { "number", "tail_power", 33 } })
    elseif page_no == 3 then
        local rows = {}
        for i = 1, #looks do
            table.insert(rows, { "saved", "look" .. i, 72 })
        end
        card(if #rows > 0 then rows else { { "nolooks", "nolooks", 96 } })
        line({ { "save", "Save This Car's Look", "plus" } })
        card({ { "toggle", "auto", 48 }, { "step", "every", 37 } })
    else
        card({ { "chips", "match", 37 }, { "colors", "colors", 37 }, { "number", "hue", 37 }, { "chips", "look", 37 }, { "number", "solid", 37 }, { "step", "size_of", 37 } })
        card({ { "key", "key", 37 }, { "chips", "tips", 37 } })
        line({ { "plain", "Restore Menu Defaults", "rotate-ccw" }, { "dump", "Write Tint Data File", "save" } })
    end
    T.key, T.now, T.high = key, out, y
    return out
end
T.CARD_W = 249 -- of a tint to choose, two beside each other
T.HERO_W = 344

local px, py = 0.0, 0.0 -- the menu's corner on the screen
local K = 1.0 -- how much bigger than drawn here: the menu size, and the screen's height
local screen_w, screen_h = 1920, 1080
local pointer_x, pointer_y, hover, part = 0.0, 0.0, "", ""
local last_press: number? = nil
local holding: string? = nil
local hold_due, lease, opened = 0.0, 0.0, 0.0
local drag: { x: number, y: number }? = nil
local sliding: string? = nil -- row whose slider is held
local typing: string? = nil -- row being typed into
local asking = false -- waiting for the new key that opens the menu
local typed = ""
local sure, sure_until = "", 0.0 -- what a second click will do
local function page_height(): number
    T.spots()
    return T.high
end
local function height(): number
    return page_height() + (if menu.tips then 52 else 30)
end

-- The menu's size on this screen, and all of it (or while dragging, its top) kept on the screen.
local function fit_screen(top_only: boolean)
    local vw, vh = vise.ui.viewport_size()
    screen_w, screen_h = if vw > 0 then vw else 1920, if vh > 0 then vh else 1080
    K = menu.size / 100 * math.clamp(screen_h / 1080, 0.7, 3)
    K = math.min(K, screen_h / (math.max(786, height()) + 30), screen_w / W) -- the longest page has to fit
    px = math.clamp(px, 0, math.max(0, screen_w - W * K))
    py = math.clamp(py, 0, math.max(0, screen_h - (if top_only then HEAD else height()) * K))
end

local function show_number(v: number, unit: string): string
    local text = string.format(if unit == "%" or unit == "" then "%.0f" else "%.1f", v)
    return (if text == "-0.0" then "0.0" else text) .. (if unit == "%" then "%" elseif unit == "" then "" else " " .. unit)
end

local function set_number(id: string, v: number)
    local row = FIELDS[id]
    if v ~= v or not row.set then
        return
    end
    row.set(math.clamp(v, row.low :: number, row.high :: number))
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
    local look = looks[tonumber(string.match(id, "^look(%d+)$") or "") or 0]
    if look then
        local name = string.match(typed, "^%s*(.-)%s*$") or ""
        if keep and name ~= "" and name ~= look.name then
            look.name = name
            save_looks()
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
    local row = FIELDS[id]
    local low, high = row.low :: number, row.high :: number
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
local NAME_KEYS: { [string]: string } = { SPACE = " ", MINUS = "-", SUBTRACT = "-" }
for d = 0, 9 do
    NAME_KEYS[tostring(d)] = tostring(d)
    NAME_KEYS["NUMPAD" .. d] = tostring(d)
end
for c = string.byte("A"), string.byte("Z") do
    NAME_KEYS[string.char(c)] = string.char(c)
end
local function run_typing()
    if asking then
        if vise.input.just_pressed("ESCAPE") then
            end_typing(false)
            return
        end
        for key, name in pairs(OPEN_KEYS) do
            if vise.input.just_pressed(key) then
                if key == other_key then
                    say(name .. " already opens Decals")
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
    local a_name = string.sub(typing :: string, 1, 4) == "look"
    for key, char in pairs(if a_name then NAME_KEYS else KEYS) do
        if vise.input.just_pressed(key) and #typed < (if a_name then 18 else 7) then
            -- a capital at the start of each word
            typed ..= if a_name and typed ~= "" and string.sub(typed, -1) ~= " " then string.lower(char) else char
        end
    end
end

-- What is at a place in the menu: the row or button, and which part of it.
local SWATCH = 34
local function hit(x: number, y: number): (string, string)
    LEFT_X = if page_no == 2 then 128 else 180
    TRACK_X = LEFT_X + BTN + 14
    TRACK_W = 374 - TRACK_X
    if x < 0 or x >= W or y < 0 or y >= height() then
        return "", ""
    elseif y < HEAD then
        return "", if x >= W - 48 then "close" else "title"
    elseif y < HEAD + 44 then
        local i = math.floor((x - 16) / ((W - 32) / #PAGES)) + 1
        return "", if PAGES[i] then "page" .. i else ""
    end
    for _, s in T.spots() do
        if s.kind ~= "card" and x >= s.x and x < s.x + s.w and y >= s.y and y < s.y + s.h then
            local right = RIGHT_X + 8
            if s.kind == "button" then
                return s.id, "press"
            elseif s.kind == "hero" then
                if x >= right - 36 and y < s.y + 36 then
                    return "hero", "turn"
                end
                local pane = T.at((x - (W - T.HERO_W) / 2) / T.HERO_W, (y - s.y - 5) / (T.HERO_W * 312 / 708))
                return "hero", if not pane then "" elseif pane == "l" then (if T.view == 0 or not T.ready[T.model()] then "r10" else "r11") elseif pane == "t" then "r11" else "r" .. T.ROW_OF[pane]
            elseif s.kind == "win" then
                return s.id, if x >= right - 66 and x < right - 30 then "reset" else "open"
            elseif s.kind == "more" or s.kind == "back" then
                return s.id, "press"
            elseif s.kind == "rim" then
                return s.id, "rimgo" .. string.sub(s.id, 4)
            elseif s.kind == "rimpager" then
                return s.id, if x >= W / 2 - 76 and x < W / 2 - 40 then "prev" elseif x >= W / 2 + 40 and x < W / 2 + 76 then "next" else ""
            elseif s.kind == "kinds" then
                local i = math.floor((x - 24) / ((W - 48) / #T.kinds)) + 1
                return s.id, if T.kinds[i] then "kind" .. T.kinds[i] else ""
            elseif s.kind == "grid" then
                local column, row = if x >= W / 2 then 1 else 0, math.floor((y - s.y) / 126)
                local n = (T.page - 1) * 6 + row * 2 + column + 1
                if not T.list[n] then
                    return s.id, ""
                end
                local far = x - (22 + column * (T.CARD_W - 2))
                return s.id, (if far >= T.CARD_W - 40 and y - s.y - row * 126 < 36 and T.list[n] ~= "" then "star" else "choose") .. n
            elseif s.kind == "pager" then
                return s.id, if x >= W / 2 - 76 and x < W / 2 - 40 then "prev" elseif x >= W / 2 + 40 and x < W / 2 + 76 then "next" else ""
            elseif s.kind == "glowhead" then
                return s.id, if x >= right - 36 then "press" else ""
            elseif s.kind == "glows" then
                local i = math.clamp(math.floor((x - 24) / ((W - 48) / 9)) + 1, 1, 9) + (if y >= s.y + 37 then 9 else 0)
                return s.id, "glow" .. i
            elseif s.kind == "tailhead" then
                return s.id, if x >= right - 36 then "off" else ""
            elseif s.kind == "tails" then
                return s.id, "tail" .. math.clamp(math.floor((x - 24) / ((W - 48) / #T.TAILS)) + 1, 1, #T.TAILS)
            elseif s.kind == "toggle" then
                return s.id, if x >= right - 60 then "pick" .. (if auto_apply then 2 else 1) else ""
            elseif s.kind == "saved" then
                return s.id, if x >= right - 36 then "drop" elseif x >= right - 72 then "again" elseif x >= right - 108 then "name" else "put"
            elseif s.kind == "key" then
                return s.id, if x >= LEFT_X and x < RIGHT_X then "ask" else ""
            elseif s.kind == "colors" then
                local i = math.floor((x - LEFT_X) / SWATCH) + 1
                return s.id, if i >= 1 and i <= #PRESETS + 1 then "color" .. i else ""
            elseif s.kind == "chips" then
                local count = #(FIELDS[s.id].options :: { string })
                local i = math.floor((x - LEFT_X) / ((RIGHT_X - LEFT_X) / count)) + 1
                return s.id, if i >= 1 and i <= count then "pick" .. i else ""
            elseif s.kind ~= "step" and s.kind ~= "number" then
                return s.id, ""
            end
            local more = if s.kind == "number" then TRACK_X + TRACK_W + 14 else RIGHT_X - BTN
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

local function set_open(open: boolean)
    end_typing(false)
    sliding, sure = nil, ""
    if open and ready and T.row > 0 then
        T.fill() -- favorites first
    end
    visible, mouse, last_press, holding, drag, hover, part, lease, opened = open, nil, nil, nil, nil, "", "", clock, clock
    if open then
        vise.events.emit("carmenus:open", "tints") -- the sticker menu closes
    end
    vise.events.emit("wtints:request", if open then "open" else "close")
    if open then
        fit_screen(false)
        px = if menu.x >= 0 then menu.x * screen_w else 40 * K
        py = menu.y / 1080 * screen_h
        fit_screen(false)
    elseif menu_save_at then
        save_menu()
    end
end

vise.events.on("carmenus:open", function(who: any)
    if who == "stickers" and visible then
        set_open(false)
    end
end)

local function step(id: string, by: number)
    local row = FIELDS[id]
    if not row then
        return
    elseif row.get then
        set_number(id, math.floor((row.get() + by * (row.by :: number)) * 10 + 0.5) / 10)
    elseif row.step then
        row.step(by)
    end
end

local function click_on(id: string, p: string)
    local n = tonumber(string.match(p, "%d+$") or "") or 0
    local was_sure = sure == id .. p and clock <= sure_until
    sure = ""
    if string.sub(p, 1, 4) == "page" then
        page_no, T.row, T.pats, T.rim.open = n, 0, false, false
    elseif p == "turn" then
        T.view = 1 - T.view
    elseif id == "hero" then
        T.pats = false
        T.open(n)
    elseif id == "pats" then
        T.pats = true
    elseif id == "rims" then
        T.rim.open, T.rim.tries, T.rim.page = true, 0, 1
        T.rim.state = if #T.rim.list > 0 then "" else "Looking through the game's parts"
        T.rim_ask()
    elseif id == "rimpager" then
        T.rim.page = math.clamp(T.rim.page + (if p == "next" then 1 elseif p == "prev" then -1 else 0), 1, math.ceil(#T.rim.list / T.RIM_ROWS))
    elseif string.sub(p, 1, 5) == "rimgo" then
        T.rim_put(n)
    elseif id == "back" then
        if T.row > 0 then
            T.row = 0
        else
            T.pats, T.rim.open = false, false
        end
    elseif p == "open" then
        T.open(tonumber(string.sub(id, 2)) :: number)
    elseif string.sub(p, 1, 4) == "kind" then
        T.kind, T.page = n, 1
        T.fill()
    elseif id == "grid" then
        local slot, code = ROWS[math.max(1, T.row)].slot :: string, T.list[n]
        if p == "prev" or p == "next" then
            T.page = math.clamp(T.page + (if p == "next" then 1 else -1), 1, T.pages())
        elseif string.sub(p, 1, 4) == "star" then
            favorites[code] = if favorites[code] then nil :: any else true
            vise.storage.set("favorites", favorites)
            if T.kind == 2 then
                T.fill()
            end
        elseif not current or not cars[current] then
            say("Get in a car first")
        elseif code == "" then
            wanted[slot] = nil :: any
            if #buttons < 3 then
                table.insert(buttons, slot)
            end
        elseif code then
            wanted[slot] = code
            wanted_at = clock + 0.15
        end
    elseif id == "tails" or id == "tailhead" then
        T.set_tail(if id == "tailhead" then 1 else n)
    elseif id == "glows" then
        local on = if current then cars[current] else nil
        if on then
            on.rgb = { T.GLOWS[n][2], T.GLOWS[n][3], T.GLOWS[n][4] }
            rgb_at = clock + 0.1
            say(if n == 1 then "The glow is white, as it came" else "The glow is " .. string.lower(T.GLOWS[n][1]))
        else
            say("Get in a car first")
        end
    elseif string.sub(id, 1, 4) == "look" and id ~= "look" then
        local i = string.sub(id, 5)
        if p == "name" then
            if typing ~= id then
                typing, typed = id, looks[tonumber(i) :: number].name
                lease = clock
                keep_keys()
            end
        elseif (p == "again" or p == "drop") and not was_sure then
            sure, sure_until = id .. p, clock + 4
        elseif typing ~= id and #buttons < 3 then
            table.insert(buttons, p .. " " .. i)
        end
    elseif id == "plain" then
        local x, y = menu.x, menu.y
        menu = plain_menu()
        menu.x, menu.y = x, y
        if menu.key == other_key then
            menu.key = if other_key == "END" then "HOME" else "END"
        end
        look_changed()
        say("The menu is back to how it came")
    elseif p == "press" then
        if #buttons < 3 then
            table.insert(buttons, id)
        end
    elseif p == "reset" then
        local row = ROWS[tonumber(string.sub(id, 2)) or 0]
        if not current then
            say("Get in a car first")
        elseif row and row.slot and usable(row) and #buttons < 3 then
            table.insert(buttons, row.slot)
        end
    elseif string.sub(p, 1, 4) == "pick" then
        (FIELDS[id].pick :: any)(n)
    elseif string.sub(p, 1, 5) == "color" then
        menu.gray = PRESETS[n] == nil
        menu.hue = PRESETS[n] or menu.hue
        look_changed()
    elseif p == "ask" then
        asking = true
        lease = clock
        keep_keys()
    elseif p == "slide" then
        sliding = id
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
        hover, part, holding, drag, sliding = "", "", nil, nil, nil
        return
    end
    local sx = if m.w > 0 then screen_w / m.w else 1
    local sy = if m.h > 0 then screen_h / m.h else 1
    pointer_x, pointer_y = m.x * sx, m.y * sy
    if last_press == nil then
        last_press = m.press
    elseif m.press ~= last_press then
        last_press = m.press
        local cx, cy = m.px * sx, m.py * sy
        local id, p = hit((cx - px) / K, (cy - py) / K)
        if asking or (typing and not ((p == "type" or p == "name" or p == "put") and id == typing)) then
            end_typing(true) -- clicking somewhere else keeps the number
        end
        if p == "close" then
            set_open(false)
            return
        elseif p == "title" then
            drag = { x = cx - px, y = cy - py }
        elseif p ~= "" then
            click_on(id, p)
        end
    end
    if not m.down then
        if drag then -- it opens here from now on
            menu.x, menu.y = px / screen_w, py / screen_h * 1080
            menu_changed()
        end
        holding, drag, sliding = nil, nil, nil
    elseif sliding then
        slide(sliding, (pointer_x - px) / K)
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
    if not typing and not asking and clock >= busy_until and vise.input.just_pressed(menu.key) then
        set_open(not visible)
    end
    if menu_save_at and clock >= menu_save_at then
        save_menu()
    end
    if glow_save_at and clock >= glow_save_at then
        glow_save_at = nil
        vise.storage.set("glows", glows)
    end
    keep_glow()
    T.light_tails()
    T.rim_tick()
    if not visible then
        return
    end
    if clock - lease >= 0.25 then
        lease = clock
        vise.events.emit("wtints:request", "open") -- keeps the mouse; it goes back to the game if this script stops
        if typing or asking then
            keep_keys()
        end
    end
    run_typing()
    run_mouse()
    T.fetch()
end)

vise.on_unload(function()
    if menu_save_at then
        pcall(save_menu)
    end
    if glow_save_at then
        pcall(vise.storage.set, "glows", glows)
    end
    if typing or asking then
        pcall(vise.events.emit, "wtints:request", "typed")
    end
    if visible then
        pcall(vise.events.emit, "wtints:request", "close")
    end
end)

-- ---------------------------------------------------------------------------
-- Work, in its own loop because it waits
-- ---------------------------------------------------------------------------
vise.on_tick(function(_dt: number)
    local next_scan, last_car = 0.0, nil :: string?
    while true do
        local veh = if vise.native.available() then Vehicle.current_vehicle() else nil
        if veh ~= current then
            if dirty and ready then
                remember(dirty)
            end
            dirty = nil
            wanted, rgb_at, buttons = {}, nil, {}
            current = veh
        end

        if not ready and clock >= next_scan and (visible or (veh and (auto_apply or #glows > 0))) then
            next_scan = clock + 5
            answered = false
            vise.events.emit("wtints:request", "scan")
            WAIT(500)
            if not answered then
                say("window-tints.asi is not loaded. Put it in the plugins folder and restart")
            end
        elseif ready then
            if veh and veh ~= last_car then
                WAIT(300) -- let the car finish loading
                if Vehicle.is_valid_vehicle(veh) then
                    local first = cars[veh] == nil
                    load_full_names()
                    if status == "Get in a car first" then
                        say("Pick a window to tint it")
                    end
                    local got, known = load_car(veh)
                    if bring_glow(veh, got) then
                        known = true
                    end
                    local look = looks[math.min(auto_look, #looks)]
                    if auto_apply and look and first and not known and Vehicle.is_valid_vehicle(veh) then
                        put_look(veh, look)
                        say(look.name .. " is on")
                    end
                end
            end
            last_car = veh
            if dirty and clock >= dirty_at and not next(wanted) then
                local which = dirty
                dirty = nil
                remember(which)
                load_full_names()
            end

            if veh and cars[veh] and next(wanted) and clock >= wanted_at then
                local batch = wanted
                wanted = {}
                for _, row in ipairs(ROWS) do
                    local code = if row.slot then batch[row.slot] else nil
                    if row.slot and code then
                        say(T.ABOUT[table.find(ROWS, row) or 1].name .. ": " .. labels[code])
                        fit(veh, row.slot, code)
                    end
                end
            end
            if veh and cars[veh] and rgb_at and clock >= rgb_at then
                rgb_at = nil
                set_rgb(veh)
                remember_glow(cars[veh])
            end

            local name = table.remove(buttons, 1)
            if name and #name == 8 then
                if veh and cars[veh] then
                    wanted[name] = nil :: any
                    restore(veh, name)
                    say("Put back to stock")
                end
            elseif name == "rgb" then
                if veh and cars[veh] then
                    change_glow(veh, nil)
                    say("The glow is white, as it came")
                end
            elseif name then
                press(name, veh)
            end
        end
        WAIT(50)
    end
end)

-- ---------------------------------------------------------------------------
-- Panel
-- ---------------------------------------------------------------------------
local LETTERS = type((vise.ui :: any).draw_text_px) == "function" and type((vise.ui :: any).measure_text_px) == "function"
local VERSION = "0.23.0" -- of Vice Wraps: this menu and the other one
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
local cut_count = 0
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
                cut_count += 1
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

    local h = height()
    if cut_count > 200 then
        cut_count = 0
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
    UI.tag("TINTS", math.floor(px + W / 2 * K + 0.5), math.floor(py + 11 * K + 0.5), math.max(1, math.floor(2 * K + 0.5)), if menu.look == 3 then 0.88 else 1, show, clock)
    local mine = if current then cars[current] else nil
    local worn_look: string? = nil
    for _, l in if mine then looks else {} do
        worn_look = worn_look or (if wears(mine :: Car, l) then l.name else nil)
    end
    text(W / 2, 41, VERSION .. "   " .. (if not mine then "Window Tints" elseif worn_look then worn_look .. " is on" elseif next(mine.picks) == nil and plain_glow(mine.rgb) and not mine.tail and (T.rim_name() or "") == "" then "Nothing changed on this car" else T.summary(mine.picks, mine.rgb, mine.tail, T.rim_name())), 13, paint.quiet, 0, 1, W - 2 * (18 + long / K + 10))
    rect(W - 46, 13, 30, 30, if part == "close" then { 0.86, 0.24, 0.26 } else paint.card, 10)
    icon("x", W - 31, 28, 17, if part == "close" then { 1, 1, 1 } else paint.quiet)

    -- pages: the one that is open has its name beside the icon
    local each = (W - 32) / #PAGES
    local groove: Paint = if menu.look == 3 then paint.button else UI.mix(paint.back, { 0, 0, 0 }, 0.35)
    rect(16, HEAD + 2, W - 32, 40, groove, 13)
    for i, p in ipairs(PAGES) do
        local x, on = 16 + (i - 1) * each, i == page_no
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

    -- The car: x, y, width in the menu's own measure. glass: w, b, f, r -> the name of a tint.
    -- how: dim, hot (a window's letter, or "a"), lamp and tail (colors of the lights), film and rear (names of theirs).
    local pics = T.ready[T.model()]
    local function draw_car(x: number, y: number, w: number, view: number, glass: { [string]: string? }, how: any, a: number)
        local X, Y, wide = math.floor(px + x * K), math.floor(py + y * K), math.floor(w * K + 0.5)
        local high = math.floor(wide * 312 / 708 + 0.5)
        if pics then
            local head = "tc1_" .. T.model() .. "_" .. (if wide > 300 then "" else "s") .. view
            local function layer(p: string, c: Paint, solid: number)
                if pics.have[view .. p] then
                    UI.pic(head .. p, X, Y, wide, high, c, solid * a * show)
                end
            end
            local d = if how.dim then 0.42 else 1
            layer("", { d, d, d }, 1)
            local first, same = glass.w, true
            for _, q in { "b", "f", "r" } do
                same = same and glass[q] == first
            end
            if same and T.group(first or "") ~= 4 then
                local c, solid = T.shade(first)
                if c then
                    layer("a", c, solid)
                end
            else
                for q in T.ROW_OF do
                    local c, solid = T.shade(glass[q], q == "b" or q == "r")
                    if c then
                        layer(q, c, solid)
                    end
                end
            end
            local lamp, film = if view == 0 then how.lamp else how.tail, if view == 0 then how.film else how.rear
            if lamp then
                layer("l", lamp, 0.95)
                layer("g", lamp, 0.8)
            end
            if film then
                local c, solid = T.shade(film)
                if c then
                    layer("l", c, solid * 0.75)
                end
            end
            if how.hot then
                layer(how.hot, main, if how.dim then 1 else 0.75)
            end
            return
        end
        -- no pictures of this car: one from above, front to the left
        local flat = math.min(wide, high * 2)
        X += (wide - flat) // 2
        UI.car("car_glass", X, Y, flat, if menu.look == 3 then { 0.80, 0.84, 0.90 } else UI.mix(paint.button, paint.quiet, if how.dim then 0.1 else 0.28), a * show)
        for q, file in { w = "on_w", b = "on_r", f = "on_fs", r = "on_rs" } do
            local c, solid = T.shade(glass[q], q == "b" or q == "r")
            if how.hot == q or how.hot == "a" then
                UI.car(file, X, Y, flat, main, a * show)
            elseif c then
                UI.car(file, X, Y, flat, UI.mix(paint.quiet, c, solid), a * show)
            end
        end
        if how.lamp and view == 0 then
            UI.car("on_h", X, Y, flat, how.lamp, a * show)
        elseif how.tail and view == 1 then
            UI.car("on_t", X, Y, flat, how.tail, a * show)
        end
    end
    local function square(x: number, y: number, name: string, hot: boolean, a: number, danger: boolean?, says: string?) -- a button with a picture on it
        rect(x, y, 30, 30, if danger and hot then { 0.80, 0.22, 0.25 } elseif danger then UI.mix(paint.card, { 0.9, 0.2, 0.22 }, 0.16) else lit(UI.mix(paint.card, paint.button, 0.6), hot), 9, a)
        icon(name, x + 15, y + 15, 16, if danger and hot then { 1, 1, 1 } elseif danger then { 1, 0.43, 0.39 } elseif hot then paint.text else paint.quiet, a)
        if hot and says then
            tip = { says, x + 15, y }
        end
    end
    local function plate(x: number, y: number, w: number, h: number, on: boolean, over: boolean, a: number) -- behind a thing to click
        rect(x, y, w, h, if on then tint else UI.mix(paint.card, paint.button, if over then 0.85 else 0.35), 11, a)
        if on then
            ring(x, y, w, h, main, 11, 1.5)
        end
    end
    local function dot(x: number, y: number, c: Paint?, a: number)
        rect(x, y - 8, 16, 16, paint.quiet, 5, a * 0.8)
        rect(x + 1, y - 7, 14, 14, c or UI.mix(paint.card, { 0.62, 0.68, 0.75 }, 0.8), 4, a)
    end
    local has = mine ~= nil and ready
    local NONE: { [string]: string? } = {}
    local worn: { [string]: string? } = if mine then T.worn(mine) else NONE
    local lamp: Paint = if mine then { mine.rgb[1] / 255, mine.rgb[2] / 255, mine.rgb[3] / 255 } else { 1, 1, 1 }
    for _, s in T.spots() do
        local row, id, y = FIELDS[s.id], s.id, s.y
        local here = id ~= "" and hover == id
        local mid = y + s.h / 2
        local left, right = s.x + 7, s.x + s.w - 7
        if s.kind == "card" then
            rect(s.x, y, s.w, s.h, paint.card, 13)
        elseif s.kind == "hero" then
            local hot: string? = nil
            local which = tonumber(string.match(if here then part else hover, "^r(%d+)$") or "")
            if which and which <= 5 and usable(ROWS[which]) then
                hot = T.ABOUT[which].pane
            end
            local view = if not here and which == 3 then 1 else T.view
            local high = T.HERO_W * 312 / 708
            for i = 1, 5 do -- a soft light behind the car
                rect(W / 2 - 60 - i * 26, y + 74 - i * 10, 120 + i * 52, 30 + i * 18, UI.mix(paint.card, paint.quiet, 0.5), 15 + i * 9, 0.03)
            end
            draw_car((W - T.HERO_W) / 2, y + 5, T.HERO_W, view, worn, { hot = hot, lamp = if mine and not plain_glow(mine.rgb) then lamp else nil }, if mine then 1 else 0.5)
            text(left + 5, y + 14, if not mine then "Get in a car" else "Your car now", 13, paint.quiet, 0, 0)
            if here and which then
                text(left + 5, y + s.h - 14, T.ABOUT[which].name, 14, main, 2, 0)
            end
            if pics then
                square(right - 32, y + 2, "rotate-3d", here and part == "turn", 1, false, if T.view == 0 then "See the back" else "See the front")
            end
            local _ = high
        elseif s.kind == "win" then
            local i = tonumber(string.sub(id, 2)) :: number
            local about = T.ABOUT[i]
            local a = if has and usable(ROWS[i]) then 1 else 0.45
            here = here and a == 1
            plate(left, y + 2, right - left, s.h - 5, here and part == "open", false, 1)
            local x = left + 46
            if about.pane then
                draw_car(left + 5, y + (s.h - 41) / 2, 92, if i == 3 then 1 else 0, NONE, { dim = true, hot = about.pane }, 1)
                x = left + 108
            else
                rect(left + 8, mid - 16, 30, 30, UI.mix(paint.card, main, 0.2), 9, a)
                icon(about.icon, left + 23, mid - 1, 17, main, a)
            end
            local value, c, through = T.value(i, mine)
            local room = 128
            local w = if value == "" then 0 else math.min(width(value, 13.5, 1), room)
            text(x, mid - 10, about.name, 14.5, paint.text, 2, 0, right - 76 - w - 30 - x, a)
            text(x, mid + 8, about.words, 12.5, paint.quiet, 0, 0, right - 76 - w - 30 - x, a)
            if value ~= "" then
                text(right - 74, mid - 1, value, 13.5, if through or value == "Stock" or value == "Mixed" then paint.quiet else paint.text, 1, 2, room, a)
                if value ~= "Stock" and value ~= "None in the game" and value ~= "Mixed" then
                    dot(right - 74 - w - 23, mid - 1, c, a)
                end
            end
            square(right - 64, mid - 16, "rotate-ccw", here and part == "reset", a, false, "Back to stock")
            icon("chevron-right", right - 16, mid - 1, 16, if here and part == "open" then main else paint.quiet, a)
        elseif s.kind == "more" then
            plate(left, y + 2, right - left, s.h - 4, here, false, 1)
            rect(left + 8, mid - 15, 30, 30, UI.mix(paint.card, main, 0.2), 9)
            icon(s.icon or "", left + 23, mid, 17, main)
            text(left + 46, mid - 9, s.text or "", 14.5, paint.text, 2, 0)
            text(left + 46, mid + 9, if s.id == "rims" then "The finish the game only sells with a few Pro Builds" else "A layout on the glass with up to three colors of its own", 12.5, paint.quiet, 0, 0, right - left - 90)
            icon("chevron-right", right - 16, mid, 16, if here then main else paint.quiet)
        elseif s.kind == "back" then
            local about = if T.row > 0 then T.ABOUT[T.row] elseif T.rim.open then { name = "Chrome Rims", long = "They go on right away" } else { name = "Patterns", long = "A layout on the glass with up to three colors of its own" }
            rect(left + 1, mid - 16, 32, 32, lit(paint.button, here), 10)
            icon("chevron-left", left + 17, mid, 18, if here then main else paint.text)
            text(left + 44, mid - 9, about.name, 15, paint.text, 2, 0)
            text(left + 44, mid + 10, about.long, 12.5, paint.quiet, 0, 0, right - left - 54)
        elseif s.kind == "kinds" then
            rect(left, y + 2, right - left, 30, groove, 10)
            local each_ = (W - 48) / #T.kinds
            for k, g in T.kinds do
                local x, on, over = 24 + (k - 1) * each_, T.kind == g, here and part == "kind" .. g
                if on or over then
                    rect(x + 2, y + 4, each_ - 4, 26, if on then main else paint.button, 8)
                end
                text(x + each_ / 2, y + 17, T.KINDS[g], 13, if on then on_main elseif over then paint.text else paint.quiet, if on then 2 else 0, 1, each_ - 8)
            end
        elseif s.kind == "grid" then
            local slot = ROWS[T.row].slot :: string
            local on = if mine then wanted[slot] or mine.picks[slot] or (if T.row == 1 then full_names[signature(mine.now, true)] else mine.now[slot]) or "" else nil
            if on and on ~= "" and mine and on == mine.orig[slot] and not mine.picks[slot] and not wanted[slot] then
                on = ""
            end
            for k = 0, 5 do
                local n = (T.page - 1) * 6 + k + 1
                local code = T.list[n]
                if code then
                    local x, top = 22 + k % 2 * (T.CARD_W - 2), y + k // 2 * 126
                    local w, chosen, name = T.CARD_W - 6, code == on, if code == "" then "Stock" else labels[code] or "Unknown"
                    plate(x + 2, top + 2, w, 120, chosen, part == "choose" .. n, 1)
                    local about = T.ABOUT[T.row]
                    if about.icon and T.row <= 9 then -- a layout or its colors: no window of its own
                        local c, solid = T.shade(name)
                        if T.row == 6 then
                            icon("layers", x + 2 + w / 2, top + 42, 34, if code == "" then paint.quiet else main)
                        else
                            rect(x + 2 + w / 2 - 26, top + 16, 52, 52, paint.quiet, 14, 0.8)
                            rect(x + 2 + w / 2 - 24.5, top + 17.5, 49, 49, UI.mix({ 0.62, 0.68, 0.75 }, c or { 0.62, 0.68, 0.75 }, solid), 12.5)
                        end
                    else
                        local glass: { [string]: string? } = {}
                        for q in T.ROW_OF do
                            if code ~= "" and (about.pane == "a" or about.pane == q) then
                                glass[q] = name
                            end
                        end
                        local lights = T.row >= 10
                        draw_car(x + 2 + (w - 164) / 2, top + 7, 164, if T.row == 3 or T.row == 5 or T.row == 11 then 1 else 0, glass, { lamp = if lights then { 0.92, 0.95, 1 } else nil, tail = if lights then { 0.9, 0.12, 0.14 } else nil, film = if lights and code ~= "" then name else nil, rear = if lights and code ~= "" then name else nil }, 1)
                    end
                    text(x + 13, top + 90, name, 14, paint.text, 2, 0, w - 24)
                    text(x + 13, top + 107, if chosen then "On this car" elseif code == "" then "How the car came" else T.describe(name), 12.5, if chosen then main else paint.quiet, 0, 0, w - 24)
                    if code ~= "" then
                        local fav, star = favorites[code] == true, part == "star" .. n
                        icon(if fav then "star-on" else "star", x + w - 14, top + 18, 16, if fav then { 1, 0.79, 0.30 } elseif star then main else paint.quiet)
                        if star then
                            tip = { if fav then "No longer a favorite" else "Keep it first in the list", x + w - 14, top + 6 }
                        end
                    end
                end
            end
            if #T.list == 0 then
                icon("star", W / 2, y + 150, 34, paint.quiet)
                text(W / 2, y + 184, "No favorites here yet", 15, paint.text, 2, 1)
                text(W / 2, y + 204, "Click the star on a tint to find it here", 13, paint.quiet, 0, 1)
            end
        elseif s.kind == "pager" then
            if T.pages() > 1 then
                small(W / 2 - 72, y + 4, "<", here and part == "prev", if T.page > 1 then 1 else 0.4)
                small(W / 2 + 44, y + 4, ">", here and part == "next", if T.page < T.pages() then 1 else 0.4)
                text(W / 2, y + 17, T.page .. " of " .. T.pages(), 13, paint.quiet, 0, 1)
            end
        elseif s.kind == "lights" then
            rect(s.x, y - 7, s.w, s.h + 14, { 0.03, 0.035, 0.05 }, 13, 0.75)
            local ten, eleven = T.value(10, mine), T.value(11, mine)
            local a = if mine then 1 else 0.5
            draw_car(22, y + 4, 240, 0, worn, { lamp = lamp, film = ten }, a)
            draw_car(278, y + 4, 240, 1, worn, { tail = if mine and mine.tail then { mine.tail[1] / 255, mine.tail[2] / 255, mine.tail[3] / 255 } else { 0.95, 0.12, 0.14 }, rear = if mine and mine.tail and T.COLORS[string.match(eleven, "^%a+") or ""] then nil else eleven }, a)
        elseif s.kind == "glowhead" then
            text(left + 5, mid - 9, "Glow Color", 15, paint.text, 2, 0)
            text(left + 5, mid + 9, "The color of the light itself. Best seen at night with the lights on", 12.5, paint.quiet, 0, 0, right - left - 52)
            square(right - 33, mid - 15, "rotate-ccw", here and part == "press", if has then 1 else 0.45, false, "Back to white")
        elseif s.kind == "glows" then
            for i, g in T.GLOWS do
                local cx, cy = 24 + ((i - 1) % 9 + 0.5) * (W - 48) / 9, y + 19 + (i - 1) // 9 * 36
                local over = here and part == "glow" .. i
                local on = mine ~= nil and mine.rgb[1] == g[2] and mine.rgb[2] == g[3] and mine.rgb[3] == g[4]
                local big = if on or over then 13 else 11.5
                rect(cx - big, cy - big, big * 2, big * 2, { g[2] / 255, g[3] / 255, g[4] / 255 }, big, if has then 1 else 0.4)
                if on then
                    ring(cx - 16.5, cy - 16.5, 33, 33, paint.text, 16.5, 2)
                end
                if over then
                    tip = { g[1], cx, cy - 16 }
                end
            end
        elseif s.kind == "tailhead" then
            text(left + 5, mid - 9, "Tail Light Color", 15, paint.text, 2, 0)
            text(left + 5, mid + 9, "A colored film on the lens, and colored light behind it", 12.5, paint.quiet, 0, 0, right - left - 52)
            square(right - 33, mid - 15, "rotate-ccw", here and part == "off", if has then 1 else 0.45, false, "Back to red")
        elseif s.kind == "tails" then
            for i, g in T.TAILS do
                local cx = 24 + (i - 0.5) * (W - 48) / #T.TAILS
                local over = here and part == "tail" .. i
                local t = if mine then mine.tail else nil
                local on = mine ~= nil and (if t then i > 1 and t[1] == g[2] and t[2] == g[3] and t[3] == g[4] else i == 1)
                local big = if on or over then 13 else 11.5
                rect(cx - big, mid - big, big * 2, big * 2, { g[2] / 255, g[3] / 255, g[4] / 255 }, big, if has then 1 else 0.4)
                if on then
                    ring(cx - 16.5, mid - 16.5, 33, 33, paint.text, 16.5, 2)
                end
                if over then
                    tip = { g[1], cx, mid - 15 }
                end
            end
        elseif s.kind == "norims" then
            icon("disc-3", W / 2, y + 26, 30, main)
            text(W / 2, y + 56, if not mine then "Get in a car" elseif T.rim.busy then "One moment" else "Can't show chrome rims", 15, paint.text, 2, 1)
            text(W / 2, y + 76, if mine then T.rim.state else "Then the chrome rims show up here", 13, paint.quiet, 0, 1)
        elseif s.kind == "rim" then
            local i = tonumber(string.sub(s.id, 4)) or 0
            local f, chosen = T.rim.list[i], i == T.rim.on
            plate(left, y + 2, right - left, s.h - 4, here, chosen, 1)
            rect(left + 8, mid - 15, 30, 30, UI.mix(paint.card, main, 0.2), 9)
            icon(if f then "disc-3" else "rotate-ccw", left + 23, mid, 17, main)
            text(left + 46, mid - 9, if f then f.name else "Stock", 14.5, paint.text, 2, 0)
            text(left + 46, mid + 9, if chosen then "On this car" elseif f then f.about else "How the rims came", 12.5, if chosen then main else paint.quiet, 0, 0, right - left - 90)
        elseif s.kind == "rimpager" then
            local pages = math.ceil(#T.rim.list / T.RIM_ROWS)
            small(W / 2 - 72, y + 4, "<", here and part == "prev", if T.rim.page > 1 then 1 else 0.4)
            small(W / 2 + 44, y + 4, ">", here and part == "next", if T.rim.page < pages then 1 else 0.4)
            text(W / 2, y + 17, T.rim.page .. " of " .. pages, 13, paint.quiet, 0, 1)
        elseif s.kind == "nolooks" then
            icon("sparkles", W / 2, y + 26, 30, main)
            text(W / 2, y + 56, "No looks saved yet", 15, paint.text, 2, 1)
            text(W / 2, y + 76, "Tint a car the way you like it, then save it here", 13, paint.quiet, 0, 1)
        elseif s.kind == "saved" then
            local i = tonumber(string.sub(id, 5)) :: number
            local l = looks[i]
            if l then
                local on, writing = mine ~= nil and wears(mine, l), typing == id
                plate(left, y + 2, right - left, s.h - 4, on or writing, here and part == "put" and has, 1)
                draw_car(left + 6, y + 6, 136, 0, T.glass(function(slot)
                    return l.picks[slot]
                end), { lamp = if l.rgb then { l.rgb[1] / 255, l.rgb[2] / 255, l.rgb[3] / 255 } else nil }, 1)
                local x, room = left + 152, right - 116 - left - 152
                if writing then
                    rect(x - 6, y + 11, room + 6, 28, groove, 8)
                    ring(x - 6, y + 11, room + 6, 28, main, 8, 2)
                end
                text(x, if writing then y + 25 elseif on then mid - 17 else mid - 9, if writing then typed .. (if clock % 1 < 0.5 then "|" else " ") else l.name, 15, paint.text, 2, 0, room)
                text(x, if writing then y + 54 elseif on then mid + 1 else mid + 10, T.summary(l.picks, l.rgb, l.tail, l.rims), 12.5, paint.quiet, 0, 0, room)
                if on and not writing then
                    text(x, mid + 18, "On this car", 12.5, main, 1, 0)
                end
                for k, b in { { "name", "Rename", "pencil" }, { "again", "Replace with this car's look", "refresh-cw" }, { "drop", "Delete", "trash-2" } } do
                    local ask = sure == id .. b[1] and clock <= sure_until
                    square(right - 106 + (k - 1) * 35, mid - 15, b[3], (here and part == b[1]) or ask, 1, k == 3 or ask, if ask then "Click again: " .. string.lower(string.sub(b[2], 1, 1)) .. string.sub(b[2], 2) else b[2])
                end
            end
        elseif s.kind == "toggle" then
            rect(27, mid - 15, 30, 30, UI.mix(paint.card, main, 0.2), 9)
            icon("repeat", 42, mid, 17, main)
            text(68, mid - 9, "Every Car You Get In", 15, paint.text, 2, 0)
            text(68, mid + 9, "Puts one of your looks on it by itself", 12.5, paint.quiet, 0, 0)
            rect(right - 48, mid - 12, 42, 24, if auto_apply then main else lit(paint.button, here and part ~= ""), 12)
            rect(right - (if auto_apply then 27 else 45), mid - 9, 18, 18, if auto_apply then on_main else paint.quiet, 9)
        elseif s.kind == "button" then
            local works = has or id == "plain" or (id == "dump" and ready)
            local back, front = lit(paint.button, here and works), paint.text
            if id == "save" and works then
                back, front = main, on_main
                if here then
                    back = { main[1] * 0.88, main[2] * 0.88, main[3] * 0.88 }
                end
            elseif here and works and id == "stock" then
                back, front = { 0.80, 0.22, 0.25 }, { 1, 1, 1 }
            end
            local faint = if works then 1 else 0.45
            if id == "save" and works and not here then
                pill(s.x, y, s.w, s.h, 13)
            else
                rect(s.x, y, s.w, s.h, back, 13, if works then 1 else 0.5)
            end
            local words = s.text or ""
            if s.words then
                local w = math.min(width(words, 15, 2), s.w - 40)
                icon(s.icon or "", s.x + s.w / 2 - w / 2 - 5, mid, 18, front, faint)
                text(s.x + s.w / 2 + 11, mid, words, 15, front, 2, 1, s.w - 38, faint)
            else
                icon(s.icon or "", s.x + s.w / 2, mid, 20, front, faint)
                if here then
                    tip = { words, s.x + s.w / 2, y }
                end
            end
        else
            local label = if row then row.label elseif s.kind == "colors" then "Color" else "Opens With"
            local tails = id == "tail_hue" or id == "tail_power"
            local a = if id == "red" or id == "green" or id == "blue" or tails then (if has then 1 else 0.4) else 1
            local icons: any = { colors = "palette", hue = "palette", look = "sun-moon", solid = "droplet", size_of = "scaling", key = "keyboard", tips = "message-circle-question-mark", match = "link", auto = "repeat", every = "sparkles" }
            if id == "red" or id == "green" or id == "blue" or tails then
                local t = if mine then mine.tail else nil
                local c = if tails then (if t then { t[1] / 255, t[2] / 255, t[3] / 255 } else { 1, 0.2, 0.2 }) elseif id == "red" then { 1, 0.35, 0.35 } elseif id == "green" then { 0.30, 0.85, 0.45 } else { 0.35, 0.60, 1 }
                rect(27, mid - 15, 30, 30, UI.mix(paint.card, c, 0.2), 9, a)
                icon(if id == "tail_hue" then "palette" else "droplet", 42, mid, 17, c, a)
                text(66, mid, if id == "tail_hue" then "Custom" else label, if tails then 14 else 14.5, paint.text, 0, 0, 64, a)
            else
                chip(icons[id] or icons[s.kind] or "settings", label, mid, a, page_no >= 3)
            end
            if s.kind == "chips" then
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
                small(RIGHT_X - BTN, y + 5, ">", here and part == "more", a)
                text((LEFT_X + RIGHT_X) / 2, mid, (row.value :: any)(), 15, paint.text, 1, 1, RIGHT_X - LEFT_X - BTN * 2 - 16, a)
            else
                local low, high, v = row.low :: number, row.high :: number, (row.get :: any)()
                local knob = TRACK_X + (math.clamp(v, low, high) - low) / (high - low) * TRACK_W
                local from = TRACK_X + (if low < 0 then TRACK_W / 2 else 0)
                small(LEFT_X, y + 5, "-", here and part == "less", a)
                small(TRACK_X + TRACK_W + 14, y + 5, "+", here and part == "more", a)
                if id == "hue" then
                    for i = 0, 31 do
                        rect(TRACK_X + i * TRACK_W / 32, mid - 3, TRACK_W / 32 + 0.5, 6, color(i * 360 / 32, false))
                    end
                else
                    rect(TRACK_X, mid - 2.5, TRACK_W, 5, paint.button, 2.5, a)
                    if low < 0 then
                        rect(from - 1, mid - 6, 2, 12, paint.button, 1, a)
                    end
                    rect(math.min(knob, from), mid - 2.5, math.abs(knob - from), 5, if id == "red" then { 1, 0.35, 0.35 } elseif id == "green" then { 0.30, 0.85, 0.45 } elseif id == "blue" then { 0.35, 0.60, 1 } else main, 2.5, a)
                end
                local held = sliding == id or (here and part == "slide")
                local big = if held then 9 else 7.5
                rect(knob - big - 3, mid - big - 3, big * 2 + 6, big * 2 + 6, main, big + 3, (if held then 0.35 else 0.18) * a)
                rect(knob - big, mid - big, big * 2, big * 2, if menu.look == 3 then { 0.20, 0.24, 0.30 } else { 1, 1, 1 }, big, a)
                local on = typing == id
                rect(BOX_X, y + 5, BOX_W, 26, if here and part == "type" then paint.button else groove, 9, a)
                if on then
                    ring(BOX_X, y + 5, BOX_W, 26, main, 9, 2)
                end
                text(BOX_X + BOX_W / 2, mid, if on then typed .. (if clock % 1 < 0.5 then "|" else " ") else show_number(v, row.unit or ""), 14, paint.text, 1, 1, BOX_W - 8, a)
            end
        end
    end

    -- bottom: what just happened, and how it works
    local y = page_height()
    rect(18, y + 3, 11, 11, main, 5.5, 0.25)
    rect(20, y + 5, 7, 7, main, 3.5)
    text(34, y + 8, status, 14, paint.text, 0, 0, W - 54)
    if menu.tips then
        text(20, y + 30, if typing then "Type, then Enter.  Esc cancels" elseif T.row > 0 then "Click a tint to put it on.  Hold right mouse to look around.  Drag the top to move this" elseif page_no == 1 then "Click a window, here or on the picture, to pick its tint.  Hold right mouse to look around" elseif page_no == 2 then "Click a number to type it.  Hold right mouse to look around.  Drag the top to move this" elseif page_no == 3 then "Click a look to put it on this car.  Hold right mouse to look around" else "Hold right mouse to look around.  Drag the top to move this", 12.5, paint.quiet, 0, 0, W - 40)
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
