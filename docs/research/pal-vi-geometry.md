# PAL VI geometry and enhanced resolution

Original project work: djultra64.

The observed PAL English mode has width 320, VSTART `0x0043024C`,
XSCALE `0x1EB`, YSCALE `0x386` and VSYNC 625. These values were read from
the live host VI registers during visible acceptance. The original mode data
in the private title, field and pause RDRAM snapshots agrees with the original
PAL mode initializer; the host applies its original 0.96 and 0.88125 scale factors.

RT64 estimates a 320 × 232 visible source area for those registers. Its estimate
rounds `(588−67)*902/2048` to 229 rows, adds two filter rows, then rounds to a
multiple of four. The original RDP canvas can still draw 240 rows. The enhanced
resolution multiplier uses the 232-row visible reference. Consequently the
allocated color texture contains extra rows while the VI samples only the
requested visible height.

| Setting | Color allocation for 240 RDP rows | Visible video area |
| --- | --- | --- |
|720p|1280 × 745|1280 × 720|
|900p|1600 × 931|1600 × 900|
|1080p|1920 × 1117|1920 × 1080|
|1440p|2560 × 1490|2560 × 1440|
|1800p|3200 × 1862|3200 × 1800|
|2160p|3840 × 2234|3840 × 2160|

`tests/test_pal_vi_geometry.py` exercises the actual pinned RT64 VI,
RenderTarget sizing, and VIRenderer viewport/scissor methods alongside the host
resolution helper. It verifies each visible size and a full-size viewport and
scissor, using RT64's enabled `removeBlackBorders` policy. It also verifies that
raw VI origin, vertical range and scale remain unchanged. This is CPU geometry
verification; it does not render or establish GPU resolution or frame rate.

The VI shader samples `videoResolution/textureResolution`, so a 1920 × 1117
allocation does not itself indicate an incorrect 1080p image. Replacing 232 with 240
would change visible crop and source aspect ratio without evidence supporting
that change. No production VI sizing override was added.

The paused gray bottom rectangle appears in both private native-resolution
capture 87 and 1080p capture 88 at approximately the same window position and
height. That observation does not identify its original draw call, but it does
not support a resolution-only diagnosis. Its content/ownership remains a
separate visible-acceptance investigation.

## High mode perspective in 16:9 (issue #3)

The PAL High Training snapshot already recorded in
[the Training notes](pal-training-render-corrections.md) distinguishes three
measurements that matter for the shape of a player.

- Both camera banks at `800C1AC0` and `800C1B00` have perspective coefficients
  X = 6.557220 and Y = 8.742966. Their ratio Y/X is 4:3 to fixed-point precision.
- The viewport at `800776A8` has scale and translation (320, 272) after
  quarter-pixel conversion. It maps the camera onto 640 × 544.
- The VI presents 640 × 524. The 20 cropped rows affect framing and output
  resolution, but the viewport still maps a vertical unit using all 544 rows.

The captured color-image commands initially specify 320 pixels and address
zero. Both command banks register them for fixup. At submission, `8001D9C4`
writes `FF10027F` (640 pixels) for High mode and fills in the framebuffer
address. RT64 sees the resolved width.

RT64 expands the render target horizontally by `(16/9)/(640/524)` and applies
its reciprocal to the perspective X column. Those factors cancel for local
object proportions. At equal depth an object with equal camera-space width
and height therefore had a displayed width/height of
`(640/544)/(4/3) = 15/17`, about 11.8% too narrow.

`tools/prepare_rt64_projection.py` multiplies RT64's X correction by the
reciprocal `17/15` for that centered High viewport and 4:3 perspective. The
same factor reaches the current and previous matrices before interpolation.
Vertical framing stays fixed. The horizontal field is slightly narrower than
in 0.8.0 and still wider than the original camera. The existing CPU visibility
bounds remain conservative so objects near the new edges are still submitted.

The adjustment skips original aspect mode, Low, orthographic projections,
rectangles and the debugger camera. It leaves guest memory and VI sizing
unchanged. The calculation comes from the stored frame and renderer code.
The [0.8.1 kickoff comparison](../releases/0.8.1.md#verification) confirms the
change in player proportions on Linux. Other cameras and edge cases remain
outside that check.
