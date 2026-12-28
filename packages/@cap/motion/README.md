# @cap/motion

Pure Safe CP, zero-FFI, zero-unsafe, Strict-RAII motion primitives reusable across `@cap/ui`, `CapSurf`, `@cappage/ui`, `CapEDA`, `CapBIM`, and `@cap/opentui`.

Ported 1:1 from `anomalyco/blood` (`pkg/motion`, MIT, commit `302a713fa5f2`) with `caps: []`, `allow_ffi: false`, and `allow_unsafe: false`.

## Modules

| File | Contents |
| :--- | :--- |
| `src/ease.cp` | Analytic `Ease` curves (power family Pow2–Pow5, Expo, Circ, Back, CSS/AE `Bezier`), presets (`Ease.snap()`, `whip()`, `glide()`, `crisp()`, `exit()`), closed-form `easeEval` (value + exact derivative), `easeAt`, and nanosecond eased windows (`curveWindow`, `snapWindow`, `whipWindow`). |
| `src/spring.cp` | Designer `Spring` / `Token`, `TAU`, `omega`, `zeta`, `flat`, sprung `Value` (`rest`, `retarget`, `moving`, `advance`), and exact closed-form `Segment` across `Rest` / `Under` / `Critical` / `Over` damping regimes (`segment`, `pose`, `sample`, `retargetAt`, C2 quintic settle taper, `settleWithin`, `settleAfter`, `settling`, `MAX_SETTLE`). |
| `src/tokens.cp` | 12 built-in designer spring motion tokens (`INSTANT`, `SNAP`, `SETTLE`, `REFLOW`, `GLIDE`, `MORPH`, `POP`, `DRIFT`, `SWIFT`, `LEAD`, `TRAIL`, `CAMERA`) plus preset lookup. |
| `src/odometer.cp` | Continuous decimal `Odometer` (`OdometerWheel`, `OdometerFaces`) with zero-allocation steady updates, carry cascading, Hermite braking, and reduced-motion snapping. |
| `src/flow.cp` | Measured `Reach` curves (`Knot`, `Mark`, chord-length cubic interpolation, forkable routes) and invertible `Pulse` timing with `FlowError`. |
| `src/index.cp` | Unified public re-export facade for `@cap/motion`. |

## Quick Start

```cp
import { POP, rest, retarget, advance, snapWindow } from "@cap/motion";

let s = POP.enter;
let v = rest(0.0);
retarget(*v, 100.0);
let still_moving = advance(*v, s, 1.0 / 60.0, 0.5);
let u = snapWindow(t_ns, start_ns, dur_ns);
```

## License

MIT — ported from `anomalyco/blood` (`pkg/motion`, commit `302a713fa5f2`).
