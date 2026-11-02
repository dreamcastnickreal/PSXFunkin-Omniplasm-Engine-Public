-- Ticking PC modchart timeline translated from the supplied JSON export.
-- Event order and player-side mapping are significant.
use_percent(false)

set { -5.0, 1.2, "xmod", -15.0, "parabolaz", 0.0, "tipsy" }
ease { 0.0, 16.0, linear, 0.1, "tipsy", 0.1, "drunk", 0.1, "drunkz" }
set { 15.0, 3.141592653589793, "confusionoffset" }
set { 15.2, 1.5707963267948966, "confusionoffset" }
set { 15.5, 3.141592653589793, "confusionoffset" }
set { 15.6, 4.71238898038469, "confusionoffset" }
set { 15.7, 0.0, "confusionoffset" }
ease { 30.0, 2.0, inExpo, 0.0, "tipsy", 0.0, "drunk", 0.0, "drunkz", 1.0, "xmod", 0.1, "tiny", 30.0, "parabolaz" }
ease { 32.0, 0.5, outExpo, 0.2, "tipsy", 0.5, "drunk", 1.0, "drunkz", 1.25, "xmod", -0.1, "tiny", 2.0, "boost", 6.283185307179586, "confusionoffset", -100.0, "parabolaz" }
set { 32.5, 0.0, "confusionoffset" }
ease { 32.5, 1.0, inOutExpo, -0.05, "tipsy", -0.05, "drunk", 0.0, "drunkz", 0.0, "tiny", 0.0, "parabolaz", 0.0, "boost" }
ease { 32.5, 0.5, inQuad, 0.5, "xmod" }
ease { 33.0, 2.0, outQuad, 1.0, "xmod" }
ease { 33.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", 0.0, "tiny", 0.0, "movey" }
ease { 33.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 35.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", 0.0, "tiny", 0.0, "movey" }
ease { 35.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 37.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", 0.0, "tiny", 0.0, "movey" }
ease { 37.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 39.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", 0.0, "tiny", 0.0, "movey" }
ease { 39.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 41.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", 0.0, "tiny", 0.0, "movey" }
ease { 41.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 43.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", 0.0, "tiny", 0.0, "movey" }
ease { 43.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 45.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", 0.0, "tiny", 0.0, "movey" }
ease { 45.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 46.0, 0.3, inSine, 0.5, "tipsy", 50.0, "tipsyspeed", 0.0, "drunk", -0.1, "tiny" }
ease { 46.3, 0.5, outSine, 0.0, "tipsy" }
set { 46.5, 0.0, "tipsyspeed" }
ease { 47.0, 0.25, outCubic, -10.0, "rotationy" }
ease { 47.25, 0.25, outCubic, 0.0, "rotationy" }
ease { 47.5, 0.25, outCubic, 10.0, "rotationy" }
ease { 47.75, 0.25, outCubic, 0.0, "rotationy" }
ease { 48.0, 1.0, outCubic, -0.05, "tipsy", -0.05, "drunk", 0.0, "tiny" }
ease { 49.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 49.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 51.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 51.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 53.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 53.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 55.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 55.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 57.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 57.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 59.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 59.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 61.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 61.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 62.0, 0.3, inSine, 0.5, "tipsy", 50.0, "tipsyspeed", 0.0, "drunk", -0.1, "tiny" }
set { 62.0, 3.141592653589793, "confusionoffset", -0.05, "tiny" }
set { 62.1, 0.0, "confusionoffset", -0.1, "tiny" }
ease { 62.3, 0.5, outSine, 0.0, "tipsy" }
set { 62.3, 3.141592653589793, "confusionoffset", -0.15000000000000002, "tiny" }
set { 62.5, 0.0, "tipsyspeed" }
set { 62.5, 0.0, "confusionoffset", -0.2, "tiny" }
set { 62.6, 3.141592653589793, "confusionoffset", -0.25, "tiny" }
set { 62.7, 0.0, "confusionoffset", -0.30000000000000004, "tiny" }
set { 63.0, 3.141592653589793, "confusionoffset", -0.35, "tiny" }
set { 63.2, 0.0, "confusionoffset", -0.4, "tiny" }
set { 63.4, 3.141592653589793, "confusionoffset", -0.45, "tiny" }
set { 63.75, 0.0, "confusionoffset", -0.5, "tiny" }
ease { 64.0, 1.0, outCubic, -0.15, "tipsy", -0.2, "drunk", 0.0, "tiny", 6.283185307179586, "confusionoffset" }
set { 64.5, 0.0, "confusionoffset" }
ease { 65.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 65.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 67.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 67.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 69.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 69.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 71.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 71.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 73.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 73.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 75.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 75.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 77.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 77.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 79.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 79.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 81.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 81.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 83.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 83.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 85.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 85.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 87.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 87.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 89.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 89.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 91.0, 0.2, inCubic, 0.2, "movex", 0.05, "flip", 1.0, "zigzag", 15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 91.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 93.0, 0.2, inCubic, -0.2, "movex", 0.05, "flip", -1.0, "zigzag", -15.0, "rotationy", -0.03, "tiny", -0.05, "movey" }
ease { 93.2, 0.8, outCubic, 0.0, "movex", 0.0, "flip", 0.0, "zigzag", 0.0, "tiny", 0.0, "movey", 0.0, "rotationy" }
ease { 95.0, 0.5, outCubic, -1.0, "movez", 0.1, "flip", 0.05, "tiny" }
ease { 95.5, 0.5, inCubic, 0.0, "movez", 0.0, "flip", 0.0, "tiny" }
ease { 96.0, 16.0, linear, 2500.0, "bumpyoffset" }
set { 96.0, 1.0, "sudden", 400.0, "suddenoffset" }
ease { 96.0, 2.0, outQuad, -50.0, "parabolaz", 0.1, "tipsy", 0.0, "drunk", -0.2, "roll" }
ease { 96.0, 2.0, outQuad, 15.0, "parabolax", plr = 2 }
ease { 96.0, 2.0, outQuad, -15.0, "parabolax", plr = 1 }
ease { 96.0, 2.0, outQuad, -10.0, "rotationz", plr = 2 }
ease { 96.0, 2.0, outQuad, 10.0, "rotationz", plr = 1 }
ease { 110.0, 2.0, inCubic, 0.0, "parabolaz", 0.0, "rotationz", 0.0, "tipsy", 0.3, "digital", 50.0, "digitalperiod", 0.0, "roll", 0.0, "parabolax" }
ease { 111.0, 1.0, inExpo, 5.0, "bumpy", 1.0, "tanbumpy" }
ease { 111.75, 0.25, inExpo, -0.5, "confusionoffset" }
set { 112.0, 0.0, "sudden", 0.0, "suddenoffset" }
ease { 112.0, 1.0, outExpo, 0.0, "bumpy", 0.0, "tanbumpy" }
ease { 112.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 112.75, 0.25, inExpo, 0.5, "confusionoffset" }
ease { 113.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 113.75, 0.25, inExpo, -0.5, "confusionoffset" }
ease { 114.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 114.75, 0.25, inExpo, 0.5, "confusionoffset" }
ease { 115.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 115.0, 0.5, outBack, -0.05, "confusion" }
ease { 115.5, 0.5, outBack, 0.0, "confusion" }
ease { 115.75, 0.25, inExpo, -0.5, "confusionoffset" }
ease { 116.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 116.75, 0.25, inExpo, 0.5, "confusionoffset" }
ease { 117.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 117.75, 0.25, inExpo, -0.5, "confusionoffset" }
ease { 118.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 118.75, 0.25, inExpo, 0.5, "confusionoffset" }
ease { 119.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 119.0, 0.5, outBack, 0.05, "confusion" }
ease { 119.5, 0.5, outBack, 0.0, "confusion" }
ease { 119.75, 0.25, inExpo, -0.5, "confusionoffset" }
ease { 120.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 120.75, 0.25, inExpo, 0.5, "confusionoffset" }
ease { 121.0, 0.75, outExpo, 0.0, "confusionoffset" }
ease { 121.75, 0.25, inExpo, -0.5, "confusionoffset" }
ease { 122.0, 0.75, outExpo, 0.0, "confusionoffset" }
set { 122.0, 43.5345, "digitaloffset", 90.0, "digitalperiod", 1.2, "xmod" }
set { 122.25, 87.6876, "digitaloffset", 32.4, "digitalperiod", 1.324, "xmod" }
set { 122.4, 43.4, "digitaloffset", 65.4, "digitalperiod", 0.987, "xmod" }
set { 122.5, 68.678, "digitaloffset", 12.0, "digitalperiod", 0.4325, "xmod" }
ease { 122.8, 0.2, inQuad, 0.0, "digitaloffset", 0.0, "digitalperiod", 1.0, "xmod", 0.0, "digital", 0.2, "drunk" }
set { 124.0, 1.5707963267948966, "confusionoffset", -0.01, "tiny", 0.975, "xmod" }
set { 124.25, 3.141592653589793, "confusionoffset", -0.02, "tiny", 0.95, "xmod" }
set { 124.5, 4.71238898038469, "confusionoffset", -0.03, "tiny", 0.925, "xmod" }
set { 124.75, 6.283185307179586, "confusionoffset", -0.04, "tiny", 0.9, "xmod" }
set { 125.0, 7.853981633974482, "confusionoffset", -0.05, "tiny", 0.875, "xmod" }
set { 125.25, 9.42477796076938, "confusionoffset", -0.06, "tiny", 0.85, "xmod" }
set { 125.5, 10.995574287564274, "confusionoffset", -0.07, "tiny", 0.825, "xmod" }
set { 125.75, 12.566370614359172, "confusionoffset", -0.08, "tiny", 0.8, "xmod" }
set { 126.0, 14.137166941154069, "confusionoffset", -0.09, "tiny", 0.775, "xmod" }
set { 126.25, 15.707963267948964, "confusionoffset", -0.1, "tiny", 0.75, "xmod" }
ease { 126.25, 1.0, outQuad, 0.0, "tiny", 0.0, "confusionoffset", 0.1, "tipsy", 0.1, "tipsyspeed", 0.1, "drunk", 1.0, "xmod" }
