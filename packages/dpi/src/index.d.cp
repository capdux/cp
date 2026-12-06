// Type definitions for CP

export error DpiError { InvalidScaleFactor }

export fn copysign(x: f64, y: f64): f64;
export fn trunc(x: f64): f64;
export fn round(x: f64): f64;
export fn clampF64(v: f64, lo: f64, hi: f64): f64;
export fn validateScaleFactor(scale_factor: f64): bool;
export trait Pixel {
    fn toF64(): f64;
    fn fromF64(f: f64): Self;
}

export fn pixelFromF64ToU8(f: f64): u8;
export fn pixelFromF64ToU16(f: f64): u16;
export fn pixelFromF64ToU32(f: f64): u32;
export fn pixelFromF64ToI8(f: f64): i8;
export fn pixelFromF64ToI16(f: f64): i16;
export fn pixelFromF64ToI32(f: f64): i32;
export fn pixelFromF64ToF32(f: f64): f32;
export fn pixelFromF64ToF64(f: f64): f64;
export enum PixelSpace {
    Physical,
    Logical
}

export class LogicalUnit {
    value: f64,
    fn new(v: f64): LogicalUnit;
    fn maxValue(): LogicalUnit;
    fn minValue(): LogicalUnit;
    fn zero(): LogicalUnit;
    fn fromPhysical(physical: PhysicalUnit, scale_factor: f64): LogicalUnit;
    fn toPhysical(scale_factor: f64): PhysicalUnit;
    fn tryToPhysical(scale_factor: f64): PhysicalUnit ! DpiError;
    fn toPhysicalF64(scale_factor: f64): PhysicalUnitF64;
    fn toU8(): u8;
    fn toU16(): u16;
    fn toU32(): u32;
    fn toI8(): i8;
    fn toI16(): i16;
    fn toI32(): i32;
    fn toF32(): f32;
    fn toF64(): f64;
    fn eq(other: LogicalUnit): bool;
}

export class PhysicalUnit {
    value: i32,
    fn new(v: i32): PhysicalUnit;
    fn fromLogical(logical: LogicalUnit, scale_factor: f64): PhysicalUnit;
    fn toLogical(scale_factor: f64): LogicalUnit;
    fn tryToLogical(scale_factor: f64): LogicalUnit ! DpiError;
    fn castF64(): PhysicalUnitF64;
    fn toU8(): u8;
    fn toU16(): u16;
    fn toU32(): u32;
    fn toI8(): i8;
    fn toI16(): i16;
    fn toI32(): i32;
    fn toF32(): f32;
    fn toF64(): f64;
    fn eq(other: PhysicalUnit): bool;
}

export class PhysicalUnitF64 {
    value: f64,
    fn new(v: f64): PhysicalUnitF64;
    fn toLogical(scale_factor: f64): LogicalUnit;
    fn castI32(): PhysicalUnit;
    fn eq(other: PhysicalUnitF64): bool;
}

export class PixelUnit {
    space: PixelSpace,
    physical: PhysicalUnit,
    logical: LogicalUnit,
    fn fromPhysical(unit: PhysicalUnit): PixelUnit;
    fn fromLogical(unit: LogicalUnit): PixelUnit;
    fn maxValue(): PixelUnit;
    fn minValue(): PixelUnit;
    fn zero(): PixelUnit;
    fn isPhysical(): bool;
    fn isLogical(): bool;
    fn toLogical(scale_factor: f64): LogicalUnit;
    fn toPhysical(scale_factor: f64): PhysicalUnit;
    fn eq(other: PixelUnit): bool;
}

export class LogicalPosition {
    x: f64,
    y: f64,
    fn new(x: f64, y: f64): LogicalPosition;
    fn fromI32(x: i32, y: i32): LogicalPosition;
    fn fromArray(arr: [2]f64): LogicalPosition;
    fn fromPhysical(physical: PhysicalPosition, scale_factor: f64): LogicalPosition;
    fn toPhysical(scale_factor: f64): PhysicalPosition;
    fn tryToPhysical(scale_factor: f64): PhysicalPosition ! DpiError;
    fn toPhysicalF64(scale_factor: f64): PhysicalPositionF64;
    fn toArray(): [2]f64;
    fn toArrayI32(): [2]i32;
    fn toArrayU32(): [2]u32;
    fn toArrayF32(): [2]f32;
    fn eq(other: LogicalPosition): bool;
}

export class PhysicalPosition {
    x: i32,
    y: i32,
    fn new(x: i32, y: i32): PhysicalPosition;
    fn fromF64(x: f64, y: f64): PhysicalPosition;
    fn fromArray(arr: [2]i32): PhysicalPosition;
    fn fromLogical(logical: LogicalPosition, scale_factor: f64): PhysicalPosition;
    fn toLogical(scale_factor: f64): LogicalPosition;
    fn tryToLogical(scale_factor: f64): LogicalPosition ! DpiError;
    fn castF64(): PhysicalPositionF64;
    fn toArray(): [2]i32;
    fn toArrayF64(): [2]f64;
    fn eq(other: PhysicalPosition): bool;
}

export class PhysicalPositionF64 {
    x: f64,
    y: f64,
    fn new(x: f64, y: f64): PhysicalPositionF64;
    fn toLogical(scale_factor: f64): LogicalPosition;
    fn castI32(): PhysicalPosition;
    fn eq(other: PhysicalPositionF64): bool;
}

export class Position {
    space: PixelSpace,
    physical: PhysicalPosition,
    logical: LogicalPosition,
    fn fromPhysical(pos: PhysicalPosition): Position;
    fn fromLogical(pos: LogicalPosition): Position;
    fn isPhysical(): bool;
    fn isLogical(): bool;
    fn toLogical(scale_factor: f64): LogicalPosition;
    fn toPhysical(scale_factor: f64): PhysicalPosition;
    fn toPhysicalF64(scale_factor: f64): PhysicalPositionF64;
    fn eq(other: Position): bool;
}

export class LogicalSize {
    width: f64,
    height: f64,
    fn new(width: f64, height: f64): LogicalSize;
    fn fromU32(width: u32, height: u32): LogicalSize;
    fn fromArray(arr: [2]f64): LogicalSize;
    fn fromPhysical(physical: PhysicalSize, scale_factor: f64): LogicalSize;
    fn toPhysical(scale_factor: f64): PhysicalSize;
    fn tryToPhysical(scale_factor: f64): PhysicalSize ! DpiError;
    fn toPhysicalF64(scale_factor: f64): PhysicalSizeF64;
    fn toArray(): [2]f64;
    fn toArrayU32(): [2]u32;
    fn toArrayI32(): [2]i32;
    fn eq(other: LogicalSize): bool;
}

export class PhysicalSize {
    width: u32,
    height: u32,
    fn new(width: u32, height: u32): PhysicalSize;
    fn fromF64(width: f64, height: f64): PhysicalSize;
    fn fromArray(arr: [2]u32): PhysicalSize;
    fn fromLogical(logical: LogicalSize, scale_factor: f64): PhysicalSize;
    fn toLogical(scale_factor: f64): LogicalSize;
    fn tryToLogical(scale_factor: f64): LogicalSize ! DpiError;
    fn castF64(): PhysicalSizeF64;
    fn toArray(): [2]u32;
    fn toArrayF64(): [2]f64;
    fn eq(other: PhysicalSize): bool;
}

export class PhysicalSizeF64 {
    width: f64,
    height: f64,
    fn new(width: f64, height: f64): PhysicalSizeF64;
    fn toLogical(scale_factor: f64): LogicalSize;
    fn castU32(): PhysicalSize;
    fn eq(other: PhysicalSizeF64): bool;
}

export class Size {
    space: PixelSpace,
    physical: PhysicalSize,
    logical: LogicalSize,
    fn fromPhysical(size: PhysicalSize): Size;
    fn fromLogical(size: LogicalSize): Size;
    fn isPhysical(): bool;
    fn isLogical(): bool;
    fn toLogical(scale_factor: f64): LogicalSize;
    fn toPhysical(scale_factor: f64): PhysicalSize;
    fn toPhysicalF64(scale_factor: f64): PhysicalSizeF64;
    fn clamp(input: Size, min_size: Size, max_size: Size, scale_factor: f64): Size;
    fn eq(other: Size): bool;
}

export class LogicalInsets {
    top: f64,
    left: f64,
    bottom: f64,
    right: f64,
    fn new(top: f64, left: f64, bottom: f64, right: f64): LogicalInsets;
    fn fromPhysical(physical: PhysicalInsets, scale_factor: f64): LogicalInsets;
    fn toPhysical(scale_factor: f64): PhysicalInsets;
    fn tryToPhysical(scale_factor: f64): PhysicalInsets ! DpiError;
    fn eq(other: LogicalInsets): bool;
}

export class PhysicalInsets {
    top: u32,
    left: u32,
    bottom: u32,
    right: u32,
    fn new(top: u32, left: u32, bottom: u32, right: u32): PhysicalInsets;
    fn fromLogical(logical: LogicalInsets, scale_factor: f64): PhysicalInsets;
    fn toLogical(scale_factor: f64): LogicalInsets;
    fn tryToLogical(scale_factor: f64): LogicalInsets ! DpiError;
    fn eq(other: PhysicalInsets): bool;
}

export class Insets {
    space: PixelSpace,
    physical: PhysicalInsets,
    logical: LogicalInsets,
    fn fromPhysical(insets: PhysicalInsets): Insets;
    fn fromLogical(insets: LogicalInsets): Insets;
    fn isPhysical(): bool;
    fn isLogical(): bool;
    fn toLogical(scale_factor: f64): LogicalInsets;
    fn toPhysical(scale_factor: f64): PhysicalInsets;
    fn eq(other: Insets): bool;
}

