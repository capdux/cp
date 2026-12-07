// Type definitions for CP

import { LabValue, LchValue, XyzValue } from "./color.cp";
import { DEMethod, computeDeltaEValue, roundF32 } from "./delta.cp";
import { Color } from "./eq.cp";
export enum Ordering {
    Less,
    Equal,
    Greater
}

export class DeltaE {
    method: DEMethod,
    value: f32,
    reference: LabValue,
    sample: LabValue,
    fn new(reference: LabValue, sample: LabValue, method: DEMethod): DeltaE;
    fn fromColors(reference: Color, sample: Color, method: DEMethod): DeltaE;
    fn fromLch(reference: LchValue, sample: LchValue, method: DEMethod): DeltaE;
    fn fromXyz(reference: XyzValue, sample: XyzValue, method: DEMethod): DeltaE;
    fn withMethod(new_method: DEMethod): DeltaE;
    fn roundTo(places: i32): DeltaE;
    fn eql(other: DeltaE): bool;
    fn eqlF32(other: f32): bool;
    fn partialCmp(other: DeltaE): Ordering?;
    fn withinTolerance(tolerance: f32): bool;
    fn format(alloc: std.mem.Allocator): []u8 ! std.mem.Allocator.Error;
}

export fn delta(reference: LabValue, sample: LabValue, method: DEMethod): DeltaE;
