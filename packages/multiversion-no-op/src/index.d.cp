// Type definitions for CP

export class TargetSpec {
    arch: &[]u8,
    features: &[]u8,
    fn portable(): TargetSpec;
}

export fn dispatch(comptime R: type, ctx: auto, func: &(@TypeOf(ctx)) => R): R;
export fn multiversion(comptime R: type, targets: &[]TargetSpec, ctx: auto, func: &(@TypeOf(ctx)) => R): R;
export fn selectedTarget(): TargetSpec;
export fn isDynamicDispatchActive(): bool;
