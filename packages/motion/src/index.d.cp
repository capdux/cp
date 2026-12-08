// Type definitions for CP

export enum MotionEntry {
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
    Vgpu
}

export class MotionValue {
    current: f64,
    prev: f64,
    velocity: f64,
    last_updated_ms: f64,
    fn init(initial: f64): MotionValue;
    fn get(): f64;
    fn set(_: auto, next: f64, timestamp_ms: f64);
    fn getVelocity(): f64;
    fn jump(_: auto, next: f64);
}

export fn mix(start_val: f64, end_val: f64, progress: f64): f64;
export fn progressOf(start_val: f64, end_val: f64, value: f64): f64;
