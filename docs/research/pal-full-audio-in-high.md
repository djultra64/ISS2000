# PAL Training music and crowd reactions with High graphics

The PAL port defaults to High after 8 MiB detection at `80008C90`. PC Settings
occupies the original Resolution row. The audio driver reads the High preference
at `8013B42B` through `8004FE14`, independently of the working video mode at
`8013B42A`. This makes the original High audio restrictions apply even when the
current scene uses Low video.

Training mode 4 requests `0x1D` at `80053D60` through `8004C59C`. High discards
that sequence at `8004E2FC`. All other IDs already reach the same continuation
as Low. The PAL derivatives keep the getter calls and delay slots intact.

| Resident function | Getter call | Branch | Change |
| --- | --- | --- | --- |
| `8004E298` | `8004E2EC` | `8004E2F4` | Also take the Low branch to `8004E304` for masked ID `0x1D`. |
| `8004D814` | `8004D8DC` | `8004D8E4` | Jump to `8004D938` to avoid dropping `0x10F–0x134` and `0x229–0x22C` or substituting `0x107` for `0x106` and `0x10C` for `0x10D`. |
| `8004C244` | `8004C3AC` | `8004C3B4` | Fall through to the periodic `8004F238` update, keeping the original counter and `0x106`/`0x236` checks. |
| `80052EE4` | `80052F50` | `80052F58` | Jump to `80052F78` so the effect update can run when the crowd slot holds `0x106` or `0x107`. |
| `800533F4` | `80053440` | `80053448` | Let `0x106` reach the original secondary event checks at `80053450`. |

The sixth direct getter call at `8004C348` and its commentary timing branch
at `8004C350` remain unchanged. All six direct calls are in audio code. Video
and Options also read the preference independently. The derivatives leave that
byte, graphics allocation, simulation pacing, DMA, voice limits and RSP intact.

`ISS2000_PAL_FULL_AUDIO_CROWD` defaults to `ON`. Setting it to `OFF` keeps only
the Training change. Crowd effects may compete with commentary for the original
16 voices. Verification covers static analysis and Linux compilation only.
No game or listening session was run, so playback and the mix over a full
match remain unverified.
