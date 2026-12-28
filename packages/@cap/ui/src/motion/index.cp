// Origin: Ported from _ref/blood/pkg/ui/motion/ (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified public facade for `@cap/ui/motion`: 4-axis motion algebra (`Track`, `Curve`, `Clock`,
// `Scope`, `Motion`, `stickyClamp`, `rateStep`, rubber-band overscroll), draw-scoped named
// springs (`SpringBook`), and reload morph transactions & scroll ephemera (`MorphSession`,
// `ScrollEphemera`), re-exporting `@cap/motion` spring presets and solvers.

export {
    Ease, EaseEval, clamp01 as motionClamp01, easeAt, easeEval,
    Spring, Token, TAU, omega, zeta, flat, Value, rest, retarget, moving, advance,
    Pose, Form, Segment, MAX_SETTLE, segment, pose, sample, retargetAt,
    settleWithin, settleAfter, settling,
    INSTANT, SNAP, SETTLE, REFLOW, GLIDE, MORPH, POP, DRIFT, SWIFT, LEAD, TRAIL, CAMERA,
    tokenByName,
} from "../../../motion/src/index.cp";

export * from "./track.cp";
export * from "./book.cp";
export * from "./morph.cp";
