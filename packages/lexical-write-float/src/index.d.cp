// Type definitions for CP

export fn validateAsciiOutput(data: &[]u8): bool;
export fn validateAsciiOutput(data: &[]u8): bool;
export fn lexwCopyStr(out: []u8, pos: usize, src: string): usize;
export fn lexwWritePaddedU64(out: []u8, pos: usize, val: u64, width: usize): usize;
export fn lexwWriteSpecialFloat(val: f64, out: []u8): usize;
export fn writeUintRadix(val: u64, radix: u32, uppercase: bool, out: []u8): usize;
export fn writeIntRadix(val: i64, radix: u32, uppercase: bool, out: []u8): usize;
export fn writeFloatFixed(val: f64, decimals: u8, out: []u8): usize;
export fn writeFloatSci(val: f64, precision: u8, out: []u8): usize;
export class Notation {
    decimal_point: bool,
    scientific: bool,
    fn integer(): Notation;
}

export enum FmtError {
    BufferTooSmall
}

export class DtoaResult {
    ok: bool,
    notation: Notation,
    written: usize,
}

export class RestrictPrecResult {
    start: usize,
    end: usize,
    notation: Notation,
}

export trait FloatWriter {
    fn writeStr(_: auto, s: string): bool;
}

export class SliceWriter {
    buf: []u8,
    pos: usize,
    fn init(buf: []u8): SliceWriter;
    fn asSlice(): string;
}

export trait Floating {
    fn writeFloat(dest: &mut W): DtoaResult;
}

export class Float32 {
    value: f32,
}

export class Float64 {
    value: f64,
}

export fn restrictPrec(buf: []u8, prec: usize): RestrictPrecResult;
export fn writeWithPrec(dest: &mut W, value: f64, prec: usize): DtoaResult;
export fn write(dest: &mut W, value: V): DtoaResult;
export fn writeShortF32(dest: &mut W, value: f32): DtoaResult;
export fn writeShortF64(dest: &mut W, value: f64): DtoaResult;
