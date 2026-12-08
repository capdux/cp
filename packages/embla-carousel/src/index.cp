// Source: npm/embla-carousel@8.6.0 (https://github.com/davidjerleke/embla-carousel, MIT) | Upstream LOC: 1670 -> CP LOC: 1442 (86.3%)
export { VERSION, mathAbs, mathSign, deltaAbs, factorAbs, roundToTwoDecimals, Vector1D, Limit, Counter, PercentOfView, AlignmentMode, Alignment, AxisOption, AxisDirection, NodeRect, Axis, ScrollContainMode, SlidesToScrollMode, EmblaOptions, EmblaEventType, EventLogEntry, EventHandler } from "./utils.cp";
export { SlideSizesInfo, computeSlideSizes, SlideGroup, groupSlides, ScrollSnapsInfo, computeScrollSnaps, computeScrollLimit, ScrollProgress, computeSlidesInView, LoopPoint, SlideLooper } from "./slides.cp";
export { BASE_FRICTION, ScrollBody, ScrollBounds, ScrollLooper, TargetSnap, ScrollTarget, Translate } from "./scroll.cp";
export { TRACKING_WINDOW_MS, DragTracker, DragReleaseResult, DragHandler, Animations } from "./drag.cp";
export { Engine, EmblaCarousel } from "./engine.cp";
