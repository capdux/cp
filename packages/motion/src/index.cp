// Source: npm/motion@15.0.2 (https://github.com/motiondivision/motion, MIT) | Upstream LOC: 498 -> CP LOC: 562 (112.9%)
//
// Pure CP port of `motion@15.0.2` — Animation bindings for DOM, React, Three.js, and WebGPU.
const std = @import("std");

export {
    DEG_TO_RAD,
    RAD_TO_DEG,
    Vec4,
    UniformSlot,
    ThreeMaterial,
    ThreeObject,
    TransformGroup,
    TransformMapping,
    THREE_TRANSFORM_MAP,
    lookupThreeTransform,
    isThreeSubject,
    getThreeObjectValue,
    setThreeObjectValue,
} from "./three.cp";

export {
    RADIANS_PER_DEGREE,
    clampF64,
    toLinear,
    toSRGB,
    LinearRGBA,
    SRGBColor,
    srgbToLinearColor,
    linearToSRGBColor,
    parseHexColor,
    eulerFromQuaternion,
    quatFromEuler,
    VGPUSubjectKind,
    VGPUKeyTarget,
    resolveVGPUKey,
    VGPUPendingEntry,
    VGPUSubject,
} from "./vgpu.cp";

pub const MOTION_VERSION: []const u8 = "15.0.2";

pub enum MotionEntry {
    Dom,
    Mini,
    React,
    ReactSync,
    ReactM,
    ReactMini,
    ReactClient,
    ReactAnimateView,
    Remix,
    Debug,
    Three,
    Vgpu,
}

pub struct MotionValue {
    pub current: f64 = 0.0,
    pub prev: f64 = 0.0,
    pub velocity: f64 = 0.0,
    pub last_updated_ms: f64 = 0.0,

    pub static fn init(initial: f64): MotionValue {
        return MotionValue{ .current = initial, .prev = initial };
    }

    pub fn get(): f64 {
        return _.current;
    }

    pub fn set(*_, next: f64, timestamp_ms: f64) {
        const dt = timestamp_ms - _.last_updated_ms;
        _.prev = _.current;
        _.current = next;
        if (dt > 0.0) {
            _.velocity = (_.current - _.prev) / (dt / 1000.0);
        }
        _.last_updated_ms = timestamp_ms;
    }

    pub fn getVelocity(): f64 {
        return _.velocity;
    }

    pub fn jump(*_, next: f64) {
        _.prev = next;
        _.current = next;
        _.velocity = 0.0;
    }
}

pub fn mix(start_val: f64, end_val: f64, progress: f64): f64 {
    return start_val + (end_val - start_val) * progress;
}

pub fn progressOf(start_val: f64, end_val: f64, value: f64): f64 {
    const diff = end_val - start_val;
    if (diff == 0.0) return 0.0;
    return (value - start_val) / diff;
}
