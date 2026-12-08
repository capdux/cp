// Core types and errors for esaxx-rs (Enhanced Suffix Array).

pub const MAX_UCS4_ALPHABET: usize = 0x110000;

pub err SuffixError {
    InvalidLength,
    Internal,
    IntConversion,
    OutOfMemory,
    InvalidAlphabet,
}

pub type StringT = []const u32;
pub type StringTMut = []u32;
pub type SArray = []usize;
pub type Bucket = []usize;

pub struct SuffixItem {
    pub chars: []const u32,
    pub offset: usize,
    pub len: usize,
    pub freq: u32,
}

pub struct SuffixNode {
    pub left: usize,
    pub right: usize,
    pub depth: usize,

    pub fn freq(): usize {
        if (_.right >= _.left) {
            return _.right - _.left;
        }
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.depth == 0;
    }
}

pub fn validateAlphabet(seq: []const u32, k: usize): !void {
    for (c of seq) {
        if (usize(c) >= k) {
            return error.InvalidAlphabet;
        }
    }
}

pub fn minimalAlphabetSize(seq: []const u32): usize {
    let max_sym: usize = 0;
    for (c of seq) {
        const v: usize = usize(c);
        if (v > max_sym) {
            max_sym = v;
        }
    }
    if (seq.len == 0) {
        return 1;
    }
    return max_sym + 1;
}
