// Origin: Ported from _ref/blood/pkg/motion/motion.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Unified public facade for `@cap/motion`: analytic easing curves, closed-form damped harmonic
// springs, designer motion preset tokens, continuous decimal odometer, and measured flow reaches
// & pulses. Pure Safe CP, zero FFI, zero unsafe, Strict-RAII compliant.

export {
    Ease, EaseEval, EASE_SLOPE_MAX, BACK_OVERSHOOT, clamp01,
    bezierSolve, bezierEndSlope, bezierEval, easeEval, easeAt,
    curveWindow, snapWindow, whipWindow,
} from "./ease.cp";

export {
    Spring, Token, TAU, omega, zeta, flat, Value, rest, retarget, moving, advance,
    Pose, Form, Segment, MAX_SETTLE, segment, pose, sample, retargetAt,
    settleWithin, settleAfter, settling,
} from "./spring.cp";

export {
    INSTANT, SNAP, SETTLE, REFLOW, GLIDE, MORPH, POP, DRIFT, SWIFT, LEAD, TRAIL, CAMERA,
    tokenByName,
} from "./tokens.cp";

export {
    Odometer, OdometerWheel, OdometerFaces, OdometerBrake,
} from "./odometer.cp";

export {
    FlowError, Knot, Mark, Reach, Pulse,
} from "./flow.cp";
