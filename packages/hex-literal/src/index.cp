// Source: crates.io/hex-literal@1.1.0 (https://github.com/RustCrypto/utils, MIT OR Apache-2.0) | Upstream LOC: 89 -> CP LOC: 93 (104.5%)
// Compile-time and runtime hexadecimal literal decoding into byte arrays.

pub enum HexErrorKind {
    InvalidAsciiChar,
    NonAsciiChar,
    OddNumberOfDigits,
    LengthMismatch,
    BufferTooSmall,
}

pub struct StepResult {
    pub value: u8;
    pub next_pos: usize;
}

fn nextHexChar(input: []const u8, start_pos: usize): !StepResult? {
    let pos: usize = start_pos;
    while (pos < input.len) {
        const raw = input[pos];
        pos += 1;
        if (raw >= '0' && raw <= '9') {
            return StepResult{ value: raw - 48, next_pos: pos };
        }
        if (raw >= 'A' && raw <= 'F') {
            return StepResult{ value: raw - 55, next_pos: pos };
        }
        if (raw >= 'a' && raw <= 'f') {
            return StepResult{ value: raw - 87, next_pos: pos };
        }
        if (raw == ' ' || raw == ':' || raw == '\r' || raw == '\n' || raw == '\t') {
            continue;
        }
        if (raw <= 127) {
            return error.InvalidAsciiChar;
        }
        return error.NonAsciiChar;
    }
    return null;
}

fn nextByte(input: []const u8, pos: usize): !StepResult? {
    const first_opt = try nextHexChar(input, pos);
    if (first_opt == null) return null;
    const first = first_opt.?;
    const second_opt = try nextHexChar(input, first.next_pos);
    if (second_opt == null) return error.OddNumberOfDigits;
    const second = second_opt.?;
    return StepResult{
        value: (first.value << 4) | second.value,
        next_pos: second.next_pos,
    };
}

/// Compute the decoded byte length across a slice of hexadecimal strings.
pub fn hexLen(strings: []const []const u8): !usize {
    let total: usize = 0;
    for (s of strings) {
        let pos: usize = 0;
        while (step := try nextByte(s, pos)) {
            total += 1;
            pos = step.next_pos;
        }
    }
    return total;
}

/// Compute the decoded byte length for a single hexadecimal string.
pub fn hexLenOne(input: []const u8): !usize {
    const arr: [1][]const u8 = [input];
    return hexLen(&arr);
}

/// Decode hexadecimal strings into a caller-provided buffer, returning bytes written.
pub fn decodeInto(strings: []const []const u8, out: []u8): !usize {
    let out_pos: usize = 0;
    for (s of strings) {
        let pos: usize = 0;
        while (step := try nextByte(s, pos)) {
            if (out_pos >= out.len) return error.BufferTooSmall;
            out[out_pos] = step.value;
            out_pos += 1;
            pos = step.next_pos;
        }
    }
    return out_pos;
}

/// Decode a single hexadecimal string into a caller-provided buffer.
pub fn decodeOneInto(input: []const u8, out: []u8): !usize {
    const arr: [1][]const u8 = [input];
    return decodeInto(&arr, out);
}
