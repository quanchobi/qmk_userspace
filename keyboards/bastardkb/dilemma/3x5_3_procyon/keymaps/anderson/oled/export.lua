local sprite = app.sprite
assert(sprite.width == 128 and sprite.height == 128)
local tags = {"Sway", "FN", "NAV", "MEDIA", "MOUSE", "NUM", "SYM", "MACRO"}
for index, name in ipairs(tags) do
    assert(sprite.tags[index].name == name, "Expected tag " .. name)
end

local function bitmap(frame, base)
    local image = Image(sprite.spec)
    image:drawSprite(sprite, frame)
    local function blank(left, top, width, height)
        image:clear(Rectangle(left, top, width, height), Color{r=0, g=0, b=0})
    end
    if base then
        blank(0, 18, 46, 20)
        blank(0, 92, 46, 36)
    else
        blank(74, 0, 54, 18)
        blank(0, 102, 128, 26)
        blank(49, 34, 79, 10)
    end

    local data = {}
    for page = 0, 15 do
        for col = 0, 127 do
            local value = 0
            for bit = 0, 7 do
                if app.pixelColor.rgbaR(image:getPixel(col, page * 8 + bit)) > 127 then
                    value = value | (1 << bit)
                end
            end
            data[#data + 1] = value
        end
    end
    return table.concat(data, ",")
end

local function emit(name, frames)
    print("static const uint8_t " .. name .. "[][OLED_MATRIX_SIZE] PROGMEM = {")
    for _, data in ipairs(frames) do
        print("    {")
        local line = {}
        for value in data:gmatch("%d+") do
            line[#line + 1] = value
            if #line == 32 then
                print("        " .. table.concat(line, ", ") .. ",")
                line = {}
            end
        end
        print("    },")
    end
    print("};")
end

local poses, indices, guides = {}, {}, {}
local elapsed = 0
print("#pragma once\n")
print("static const struct { uint16_t until_ms; uint8_t pose; } roost_timing[] = {")
for frame = 1, sprite.tags[1].toFrame.frameNumber do
    local data = bitmap(frame, true)
    if not indices[data] then
        indices[data] = #poses
        poses[#poses + 1] = data
    end
    elapsed = elapsed + math.floor(sprite.frames[frame].duration * 1000 + 0.5)
    print(string.format("    {%d, %d},", elapsed, indices[data]))
end
print("};")
for index = 2, #tags do
    guides[#guides + 1] = bitmap(sprite.tags[index].fromFrame.frameNumber, false)
end
emit("roost_poses", poses)
emit("roost_guides", guides)
