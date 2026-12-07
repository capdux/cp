// Type definitions for CP

export enum HexErrorKind {
    InvalidAsciiChar,
    NonAsciiChar,
    OddNumberOfDigits,
    LengthMismatch,
    BufferTooSmall
}

export class StepResult {
    value: u8,
    next_pos: usize,
}

export fn nextHexChar(input: &[]u8, start_pos: usize): !StepResult?;
export fn nextByte(input: &[]u8, pos: usize): !StepResult?;
export fn hexLen(strings: &[]&[]u8): !usize;
export fn hexLenOne(input: &[]u8): !usize;
export fn decodeInto(strings: &[]&[]u8, out: []u8): !usize;
export fn decodeOneInto(input: &[]u8, out: []u8): !usize;
