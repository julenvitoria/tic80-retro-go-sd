-- title:  tiles
-- author: tic80-retro-go-sd
-- desc:   spr() and map() every way a tile can be drawn: flips,
--         rotations, scales, transparent colors, odd and clipped
--         positions, a remapped palette, 2bpp and 1bpp blit segments
-- script: lua

-- A test for the tile drawing paths (TIC_TILE32 and those it falls back
-- to): the same frames must come out of every build. The sprites are
-- random bytes written at start, the calls random from a fixed seed.

math.randomseed(1)
local r = math.random

for a = 0x4000, 0x7fff do poke(a, r(0, 255)) end   -- tiles and sprites
for a = 0x08000, 0x08000 + 240 * 136 - 1, 7 do poke(a, r(0, 255)) end   -- some map cells

local f = 0

function TIC()
  f = f + 1
  local phase = (f // 60) % 4

  cls(f % 16)

  -- palette: the identity most of the time, remapped one second in four
  for i = 0, 15 do
    poke4(0x3ff0 * 2 + i, phase == 3 and (i * 7 + f // 60) % 16 or i)
  end

  -- blit segment: 4bpp, then 2bpp and 1bpp pages now and then
  if phase == 2 then poke4(0x3ffc * 2, f % 2 == 0 and 4 + (f // 2) % 4 or 8 + (f // 2) % 8) else poke4(0x3ffc * 2, 2) end

  clip()
  if f % 3 == 0 then clip(r(0, 30), r(0, 20), r(150, 240), r(90, 136)) end

  map(r(0, 200), r(0, 100), 31, 18, r(-8, 0), r(-8, 0), r(0, 15))

  for n = 1, 120 do
    local keys
    local k = r(0, 3)
    if k == 0 then keys = -1
    elseif k == 1 then keys = r(0, 15)
    elseif k == 2 then keys = {r(0, 15), r(0, 15)}
    else keys = {r(0, 15), r(0, 15), r(0, 15), r(0, 15)} end
    local scale = r(1, 8) == 1 and r(2, 3) or 1
    local w, h = 1, 1
    if r(1, 4) == 1 then w, h = r(1, 3), r(1, 3) end
    spr(r(0, 511), r(-12, 244), r(-12, 140), keys, scale, r(0, 3), r(0, 3), w, h)
  end

  map(r(0, 200), r(0, 100), 10, 6, r(0, 200), r(0, 100), {r(0, 15), r(0, 15)}, r(1, 2))
end
