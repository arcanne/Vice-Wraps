-- Vice Wraps: what both menus draw with. Pictures: scripts/vice_wraps (icons from Lucide, ISC license).
-- Everything here is in pixels of the screen. a: 0 see-through to 1.
local M = {}
type Paint = { number }

local ui: any = vise.ui
function M.with(other: any) -- the rehearsal draws somewhere else
    ui = other
end

function M.mix(a: Paint, b: Paint, t: number): Paint
    return { a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t, a[3] + (b[3] - a[3]) * t }
end

M.missing = false -- the pictures aren't there
local failed: { [string]: number } = {} -- how often a picture couldn't be drawn yet
local function picture(file: string, x: number, y: number, w: number, h: number, c: Paint, a: number): boolean
    local n = failed[file] or 0
    if type(ui.draw_image) ~= "function" or n >= 90 then
        M.missing = true
        return false
    end
    local ok, drawn = pcall(ui.draw_image, "vice_wraps/" .. file .. ".png", x, y, w, h, c[1], c[2], c[3], a)
    if ok and drawn then
        failed[file] = nil
        return true
    end
    failed[file] = n + 1 -- it may only need another moment; after 90 frames it isn't asked for again
    return false
end
function M.icon(name: string, cx: number, cy: number, size: number, c: Paint, a: number): boolean
    size = math.floor(size + 0.5)
    local px = if size <= 26 then 24 elseif size <= 40 then 36 else 54
    return picture(name .. "_" .. px, math.floor(cx - size / 2 + 0.5), math.floor(cy - size / 2 + 0.5), size, size, c, a)
end
function M.car(part: string, x: number, y: number, w: number, c: Paint, a: number): boolean
    return picture(part, x, y, w, w / 2, c, a)
end

-- A picture of the car you are in. When it isn't there nothing is said about it: the menu has another one.
local gone: { [string]: number } = {}
function M.pic(file: string, x: number, y: number, w: number, h: number, c: Paint, a: number): boolean
    local n = gone[file] or 0
    if n >= 90 or type(ui.draw_image) ~= "function" then
        return false
    end
    local ok, drawn = pcall(ui.draw_image, "vice_wraps/" .. file .. ".png", x, y, w, h, c[1], c[2], c[3], a)
    gone[file] = if ok and drawn then nil :: any else n + 1
    return ok and drawn == true
end

-- Light around something that is on.
function M.glow(x: number, y: number, w: number, h: number, round: number, c: Paint, a: number, k: number)
    for i = 1, 4 do
        local o = i * 2.2 * k
        ui.draw_rect(x - o, y - o, w + o * 2, h + o * 2, c[1], c[2], c[3], 0.055 * a, round + o)
    end
end
-- A rounded button that goes from one color to the other. Its ends are plain and round, the middle is the fade.
function M.pill(x: number, y: number, w: number, h: number, round: number, c: Paint, d: Paint, a: number)
    x, y = math.floor(x + 0.5), math.floor(y + 0.5)
    w, h = math.floor(w + 0.5), math.floor(h + 0.5)
    round = math.floor(math.min(round, w / 2, h / 2))
    if a < 0.99 or type(ui.draw_rect_gradient) ~= "function" or w < round * 2 + 4 then
        local m = M.mix(c, d, 0.35)
        ui.draw_rect(x, y, w, h, m[1], m[2], m[3], a, round)
        return
    end
    ui.draw_rect(x, y, round * 2 + 1, h, c[1], c[2], c[3], 1, round)
    ui.draw_rect(x + w - round * 2 - 1, y, round * 2 + 1, h, d[1], d[2], d[3], 1, round)
    ui.draw_rect_gradient(x + round, y, w - round * 2, h, c[1], c[2], c[3], 1, d[1], d[2], d[3], 1, 0)
end

local NAME = { { 1, 0.18, 0.58, 0 }, { 1, 0.38, 0.45, 0.333 }, { 1, 0.64, 0.30, 0.667 }, { 1, 0.86, 0.36, 1 } }
local function fade(l: { { number } }, t: number, dim: number): (number, number, number)
    local i = 1
    while i < #l - 1 and t > l[i + 1][4] do
        i += 1
    end
    local p, q = l[i], l[i + 1]
    local k = math.clamp((t - p[4]) / (q[4] - p[4]), 0, 1)
    return (p[1] + (q[1] - p[1]) * k) * dim, (p[2] + (q[2] - p[2]) * k) * dim, (p[3] + (q[3] - p[3]) * k) * dim
end

-- The small logo: a setting sun, and the name in square letters that fade from pink to yellow.
-- c: a square's size, a whole number of pixels so that nothing blurs. Gives how wide it is.
function M.logo(x: number, y: number, c: number, dim: number, a: number): number
    local LOGO = "#02$22%41&22'02)05+05,01,41-01-41.01.41005101121141201221241301341704841922:41;04=05>01>21?01?22@11@41B14C01C21D01D21E14G05H01H21I01I21J03L03L41M01M21M41N01N21N41O01O23" -- columns, tops and lengths
    local SUN = { { 1, 0.18, 0.58, 0 }, { 1, 0.38, 0.45, 0.333 }, { 1, 0.64, 0.30, 0.667 }, { 1, 0.86, 0.36, 1 } }
    local lower = 6 * c + c // 2 -- where the second word is
    local high = lower + 5 * c
    local r = math.floor(high / 2 + c / 2 + 0.5)
    local up, step = math.floor(y + high / 2 - r + 0.5), r / 4
    for i, thick in ipairs({ 1, 1, 1, 1, 0.8, 0.65, 0.5, 0.4 }) do -- slices, with gaps that get wider toward the water
        local half = math.floor(math.sqrt(math.max(r * r - ((i - 0.5) * step - r) ^ 2, 0)) + 0.5)
        local from, to = math.floor((i - 1) * step + 0.5), math.floor(i * step + 0.5)
        local red, green, blue = fade(SUN, 1 - (i - 1) / 7, dim)
        ui.draw_rect(x + r - half, up + from, half * 2, if thick == 1 then to - from else math.max(1, math.floor(step * thick + 0.5)), red, green, blue, a, 0)
    end
    local left, drop = x + r * 2 + c * 2, (c + 1) // 2
    for pass = 1, 2 do -- behind the letters a violet edge, like the big logo has
        for i = 1, #LOGO, 3 do
            local column, top, long = string.byte(LOGO, i) - 35, string.byte(LOGO, i + 1) - 48, string.byte(LOGO, i + 2) - 48
            local across, down, last = column, y + top * c, 16
            if column >= 20 then -- WRAPS
                across, down, last = column - 20, down + lower, 24
            end
            if pass == 1 then
                ui.draw_rect(left + across * c + drop, down + drop, c, long * c, 0.48, 0.17, 0.84, a, 0)
            else
                local red, green, blue = fade(NAME, across / last, dim)
                ui.draw_rect(left + across * c, down, c, long * c, red, green, blue, a, 0)
            end
        end
    end
    return r * 2 + c * 27 + drop
end

-- The name of the screen in arcade letters (Press Start 2P, OFL), with its middle at cx. Its colors move through it.
-- Each word as rectangles in squares: left, top, width, height. Few rectangles, so that it costs next to nothing.
local WORDS: { [string]: any } = {
    DECALS = { w = 47, { 0, 0, 2, 7 }, { 2, 0, 3, 1 }, { 2, 6, 3, 1 }, { 4, 1, 2, 1 }, { 4, 5, 2, 1 }, { 5, 2, 2, 3 }, { 8, 0, 2, 7 }, { 10, 0, 5, 1 }, { 10, 3, 4, 1 }, { 10, 6, 5, 1 }, { 16, 2, 2, 3 }, { 17, 1, 2, 1 }, { 17, 5, 2, 1 }, { 18, 0, 4, 1 }, { 18, 6, 4, 1 }, { 21, 1, 2, 1 }, { 21, 5, 2, 1 }, { 24, 2, 2, 5 }, { 25, 1, 2, 1 }, { 26, 0, 3, 1 }, { 26, 4, 3, 1 }, { 28, 1, 2, 1 }, { 29, 2, 2, 5 }, { 33, 0, 2, 7 }, { 35, 6, 4, 1 }, { 40, 1, 2, 2 }, { 40, 5, 2, 1 }, { 41, 0, 5, 1 }, { 41, 3, 5, 1 }, { 41, 6, 5, 1 }, { 45, 1, 2, 1 }, { 45, 4, 2, 2 } },
    TINT = { w = 30, { 0, 0, 2, 1 }, { 2, 0, 2, 7 }, { 4, 0, 2, 1 }, { 8, 0, 2, 1 }, { 8, 6, 2, 1 }, { 10, 0, 2, 7 }, { 12, 0, 2, 1 }, { 12, 6, 2, 1 }, { 15, 0, 2, 7 }, { 17, 1, 1, 2 }, { 18, 2, 1, 2 }, { 19, 3, 1, 2 }, { 20, 0, 2, 7 }, { 24, 0, 2, 1 }, { 26, 0, 2, 7 }, { 28, 0, 2, 1 } },
    TINTS = { w = 39, { 0, 0, 2, 1 }, { 2, 0, 2, 7 }, { 4, 0, 2, 1 }, { 8, 0, 2, 1 }, { 8, 6, 2, 1 }, { 10, 0, 2, 7 }, { 12, 0, 2, 1 }, { 12, 6, 2, 1 }, { 15, 0, 2, 7 }, { 17, 1, 1, 2 }, { 18, 2, 1, 2 }, { 19, 3, 1, 2 }, { 20, 0, 2, 7 }, { 24, 0, 2, 1 }, { 26, 0, 2, 7 }, { 28, 0, 2, 1 }, { 32, 1, 2, 2 }, { 32, 5, 2, 1 }, { 33, 0, 5, 1 }, { 33, 3, 5, 1 }, { 33, 6, 5, 1 }, { 37, 1, 2, 1 }, { 37, 4, 2, 2 } },
}
local FLOW = { { 0.38, 0.82, 1, 0 }, { 0.69, 0.91, 0.84, 0.14 }, { 1, 0.86, 0.36, 0.28 }, { 1, 0.64, 0.30, 0.42 }, { 1, 0.38, 0.45, 0.56 }, { 1, 0.18, 0.58, 0.70 }, { 0.66, 0.42, 1, 0.86 }, { 0.38, 0.82, 1, 1 } }
local AROUND = 4.5 -- seconds until the colors are where they started
function M.tag(word: string, cx: number, y: number, c: number, dim: number, a: number, clock: number)
    local boxes = WORDS[word]
    local x, drop = math.floor(cx - boxes.w * c / 2 + 0.5), (c + 1) // 2
    local smooth = type(ui.draw_rect_gradient) == "function"
    for _, b in ipairs(boxes) do
        ui.draw_rect(x + b[1] * c + drop, y + b[2] * c + drop, b[3] * c, b[4] * c, 0.48, 0.17, 0.84, a, 0)
    end
    local along, since = 0.72 / boxes.w, clock / AROUND
    for _, b in ipairs(boxes) do
        local r, g, l = fade(FLOW, (b[1] * along - since) % 1, dim)
        if smooth then
            local r2, g2, l2 = fade(FLOW, ((b[1] + b[3]) * along - since) % 1, dim)
            ui.draw_rect_gradient(x + b[1] * c, y + b[2] * c, b[3] * c, b[4] * c, r, g, l, a, r2, g2, l2, a, 0)
        else
            ui.draw_rect(x + b[1] * c, y + b[2] * c, b[3] * c, b[4] * c, r, g, l, a, 0)
        end
    end
end

return M
