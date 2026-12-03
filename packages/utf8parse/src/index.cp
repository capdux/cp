// Source: crates.io/utf8parse, crates.io/utf8_iter (https://github.com/alacritty/vte)
/// @cap/utf8parse — A table-driven UTF-8 Parser & zero-allocation RFC 3629 UTF-8 validator.
///
/// This module implements a table-driven UTF-8 parser (1:1 port of Rust `utf8parse` v0.2.2)
/// which theoretically contains the minimal number of branches (1). The only branch is
/// on the `Action` returned from unpacking a transition.
///
/// Also includes SIMD-accelerated RFC 3629 strict UTF-8 validation, lossy repair (`U+FFFD`),
/// and UTF-16 code-unit length calculation.
/// Clean-room MIT implementation inspired by Rust `utf8parse`, `utf-8`, `simdutf8`, and
/// the WHATWG Encoding Standard.

// ============================================================================
// Compile-Time Feature Gates (Mirrors #![cfg_attr(all(feature = "nightly", test), ...)])
// ============================================================================

/// Compile-time feature flag mirroring Cargo's `nightly` feature (`#[cfg(all(feature = "nightly", test))]`).
pub const FEATURE_NIGHTLY: bool = false;

/// Compile-time feature flag mirroring `#![no_std]`.
pub const FEATURE_NO_STD: bool = true;

/// Returns `true` when nightly benchmark support (`FEATURE_NIGHTLY`) is enabled.
@cfg(FEATURE_NIGHTLY)
pub fn hasNightlyBenchSupport(): bool {
    return true;
}

/// Returns `false` when nightly benchmark support (`not(FEATURE_NIGHTLY)`) is disabled.
@cfg(not(FEATURE_NIGHTLY))
pub fn hasNightlyBenchSupport(): bool {
    return false;
}

// ============================================================================
// Types supporting the UTF-8 parser (Mirrors utf8parse/src/types.rs)
// ============================================================================

/// Continuation bytes are masked with this value (`0b0011_1111`).
pub const CONTINUATION_MASK: u8 = 0b0011_1111;

/// Action to take when receiving a byte.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum Action {
    /// Unexpected byte; sequence is invalid.
    InvalidSequence = 0,
    /// Received valid 7-bit ASCII byte which can be directly emitted.
    EmitByte = 1,
    /// Set the bottom continuation byte.
    SetByte1 = 2,
    /// Set the 2nd-from-last continuation byte.
    SetByte2 = 3,
    /// Set the 2nd-from-last byte which is part of a two byte sequence.
    SetByte2Top = 4,
    /// Set the 3rd-from-last continuation byte.
    SetByte3 = 5,
    /// Set the 3rd-from-last byte which is part of a three byte sequence.
    SetByte3Top = 6,
    /// Set the top byte of a four byte sequence.
    SetByte4 = 7,
}

/// States the parser can be in.
///
/// There is a state for each initial input of the 3 and 4 byte sequences since
/// the following bytes are subject to different conditions than a tail byte.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum State {
    /// Ground state; expect anything.
    Ground = 0,
    /// 3 tail bytes.
    Tail3 = 1,
    /// 2 tail bytes.
    Tail2 = 2,
    /// 1 tail byte.
    Tail1 = 3,
    /// UTF8-3 starting with E0.
    U3_2_e0 = 4,
    /// UTF8-3 starting with ED.
    U3_2_ed = 5,
    /// UTF8-4 starting with F0.
    Utf8_4_3_f0 = 6,
    /// UTF8-4 starting with F4.
    Utf8_4_3_f4 = 7,
}

/// Transition pair `(State, Action)` returned by `advanceState`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct StateTransition {
    /// The next parser state.
    pub state: State,
    /// The action to perform for the current input byte.
    pub action: Action,
}

/// Advance the parser state.
///
/// This takes the current state and input byte into consideration, to determine the next state
/// and any action that should be taken (mirrors `State::advance`).
pub fn advanceState(state: State, byte: u8): StateTransition {
    match (state) {
        State.Ground => {
            if (byte <= 0x7F) {
                return StateTransition { state: State.Ground, action: Action.EmitByte };
            }
            if (byte >= 0xC2 && byte <= 0xDF) {
                return StateTransition { state: State.Tail1, action: Action.SetByte2Top };
            }
            if (byte == 0xE0) {
                return StateTransition { state: State.U3_2_e0, action: Action.SetByte3Top };
            }
            if (byte >= 0xE1 && byte <= 0xEC) {
                return StateTransition { state: State.Tail2, action: Action.SetByte3Top };
            }
            if (byte == 0xED) {
                return StateTransition { state: State.U3_2_ed, action: Action.SetByte3Top };
            }
            if (byte >= 0xEE && byte <= 0xEF) {
                return StateTransition { state: State.Tail2, action: Action.SetByte3Top };
            }
            if (byte == 0xF0) {
                return StateTransition { state: State.Utf8_4_3_f0, action: Action.SetByte4 };
            }
            if (byte >= 0xF1 && byte <= 0xF3) {
                return StateTransition { state: State.Tail3, action: Action.SetByte4 };
            }
            if (byte == 0xF4) {
                return StateTransition { state: State.Utf8_4_3_f4, action: Action.SetByte4 };
            }
            return StateTransition { state: State.Ground, action: Action.InvalidSequence };
        },
        State.U3_2_e0 => {
            if (byte >= 0xA0 && byte <= 0xBF) {
                return StateTransition { state: State.Tail1, action: Action.SetByte2 };
            }
            return StateTransition { state: State.Ground, action: Action.InvalidSequence };
        },
        State.U3_2_ed => {
            if (byte >= 0x80 && byte <= 0x9F) {
                return StateTransition { state: State.Tail1, action: Action.SetByte2 };
            }
            return StateTransition { state: State.Ground, action: Action.InvalidSequence };
        },
        State.Utf8_4_3_f0 => {
            if (byte >= 0x90 && byte <= 0xBF) {
                return StateTransition { state: State.Tail2, action: Action.SetByte3 };
            }
            return StateTransition { state: State.Ground, action: Action.InvalidSequence };
        },
        State.Utf8_4_3_f4 => {
            if (byte >= 0x80 && byte <= 0x8F) {
                return StateTransition { state: State.Tail2, action: Action.SetByte3 };
            }
            return StateTransition { state: State.Ground, action: Action.InvalidSequence };
        },
        State.Tail3 => {
            if (byte >= 0x80 && byte <= 0xBF) {
                return StateTransition { state: State.Tail2, action: Action.SetByte3 };
            }
            return StateTransition { state: State.Ground, action: Action.InvalidSequence };
        },
        State.Tail2 => {
            if (byte >= 0x80 && byte <= 0xBF) {
                return StateTransition { state: State.Tail1, action: Action.SetByte2 };
            }
            return StateTransition { state: State.Ground, action: Action.InvalidSequence };
        },
        State.Tail1 => {
            if (byte >= 0x80 && byte <= 0xBF) {
                return StateTransition { state: State.Ground, action: Action.SetByte1 };
            }
            return StateTransition { state: State.Ground, action: Action.InvalidSequence };
        },
    }
}

// ============================================================================
// Core Traits & Table-Driven UTF-8 Parser (Mirrors utf8parse/src/lib.rs)
// ============================================================================

/// A trait for giving a type a useful default value (mirrors `core::default::Default`).
pub trait Default {
    /// Returns the default value for this type.
    static fn default(): Self;
}

/// Handles codepoint and invalid sequence events from the parser.
pub trait Receiver {
    /// Called whenever a codepoint is parsed successfully.
    fn codepoint(*_, c: u32);

    /// Called when an `invalid_sequence` is detected.
    fn invalidSequence(*_);
}

/// A parser for UTF-8 characters.
///
/// Repeatedly call `advance` with bytes to emit UTF-8 characters.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Parser {
    /// Accumulated Unicode scalar value in progress.
    point: u32,
    /// Current state machine state.
    state: State,

    /// Create a new `Parser` in the `Ground` state.
    pub static fn new(): Parser {
        return Parser {
            point: 0,
            state: State.Ground,
        };
    }

    /// Returns the current parser state.
    pub fn currentState(): State {
        return _.state;
    }

    /// Advance the parser.
    ///
    /// The provided receiver will be called whenever a codepoint is completed or an invalid
    /// sequence is detected.
    pub fn advance<R: Receiver>(*_, receiver: *R, byte: u8) {
        const trans = advanceState(_.state, byte);
        _.performAction(receiver, byte, trans.action);
        _.state = trans.state;
    }

    /// Execute the decoded `Action` against the accumulated codepoint and `receiver`.
    fn performAction<R: Receiver>(*_, receiver: *R, byte: u8, action: Action) {
        match (action) {
            Action.InvalidSequence => {
                _.point = 0;
                receiver.invalidSequence();
            },
            Action.EmitByte => {
                receiver.codepoint(byte as u32);
            },
            Action.SetByte1 => {
                const point: u32 = _.point | ((byte & CONTINUATION_MASK) as u32);
                _.point = 0;
                receiver.codepoint(point);
            },
            Action.SetByte2 => {
                _.point = _.point | (((byte & CONTINUATION_MASK) as u32) << 6);
            },
            Action.SetByte2Top => {
                _.point = _.point | (((byte & 0b0001_1111) as u32) << 6);
            },
            Action.SetByte3 => {
                _.point = _.point | (((byte & CONTINUATION_MASK) as u32) << 12);
            },
            Action.SetByte3Top => {
                _.point = _.point | (((byte & 0b0000_1111) as u32) << 12);
            },
            Action.SetByte4 => {
                _.point = _.point | (((byte & 0b0000_0111) as u32) << 18);
            },
        }
    }
}

impl Default for Parser {
    /// Returns a fresh `Parser` in the `Ground` state (mirrors `#[derive(Default)]`).
    pub static fn default(): Parser {
        return Parser.new();
    }
}

/// No-op `Receiver` discarding all parsed events (mirrors `impl Receiver for ()` in `utf8parse`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DiscardReceiver {
    _unused: u8,

    /// Create a new `DiscardReceiver`.
    pub static fn new(): DiscardReceiver {
        return DiscardReceiver { _unused: 0 };
    }
}

impl Receiver for DiscardReceiver {
    /// Ignores the parsed codepoint.
    pub fn codepoint(*_, c: u32) {
        * = c;
    }

    /// Ignores the invalid sequence event.
    pub fn invalidSequence(*_) {
    }
}

/// Counting `Receiver` recording valid codepoints and invalid sequence events.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct CountReceiver {
    /// Number of valid Unicode scalar values received.
    pub codepoints: usize,
    /// Number of invalid byte sequences detected.
    pub invalid_count: usize,
    /// Last decoded Unicode scalar value.
    pub last_codepoint: u32,

    /// Create a new zero-initialized `CountReceiver`.
    pub static fn new(): CountReceiver {
        return CountReceiver {
            codepoints: 0,
            invalid_count: 0,
            last_codepoint: 0,
        };
    }
}

impl Receiver for CountReceiver {
    /// Records a parsed codepoint and increments `codepoints`.
    pub fn codepoint(*_, c: u32) {
        _.codepoints += 1;
        _.last_codepoint = c;
    }

    /// Increments `invalid_count` when an invalid UTF-8 sequence is encountered.
    pub fn invalidSequence(*_) {
        _.invalid_count += 1;
    }
}

// ============================================================================
// RFC 3629 Strict UTF-8 Validator & Lossy Repair (Preserved Legacy API)
// ============================================================================

/// Error details describing the first invalid UTF-8 byte sequence encountered.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Utf8Error {
    /// Byte index up to which the input is strictly valid UTF-8.
    pub valid_up_to: usize,
    /// Length of the maximal invalid subpart (`0` indicates unexpected EOF).
    pub error_len: u8,
}

/// Result of `validateUtf8` with validity flag, error span, and decoded codepoint count.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Utf8CheckResult {
    /// `true` if the entire input is valid RFC 3629 UTF-8.
    pub valid: bool,
    /// Byte index up to which the input is strictly valid UTF-8.
    pub valid_up_to: usize,
    /// Length of the maximal invalid subpart (`0` for valid input or truncated tail).
    pub error_len: u8,
    /// Number of valid Unicode scalar values in the valid prefix.
    pub codepoint_count: usize,
}

struct StepResult {
    valid: bool,
    step_len: usize,
    error_len: u8, // 0 indicates unexpected EOF (incomplete sequence at end of input)
}

fn isCont(b: u8) -> bool {
    return (b & 0xC0) == 0x80;
}

/// Validates one RFC 3629 UTF-8 sequence starting at `data[pos]` using WHATWG maximal subpart rules.
fn checkSeqAt(data: string, pos: usize) -> StepResult {
    const b0 = data[pos];

    // 1-byte ASCII: 0x00..=0x7F
    if (b0 < 0x80) {
        return StepResult{ valid: true, step_len: 1, error_len: 0 };
    }

    // 2-byte: 0xC2..=0xDF, 0x80..=0xBF (rejects overlong 0xC0, 0xC1)
    if (b0 >= 0xC2 && b0 <= 0xDF) {
        if (pos + 1 >= data.len) {
            return StepResult{ valid: false, step_len: data.len - pos, error_len: 0 };
        }
        if (!isCont(data[pos + 1])) {
            return StepResult{ valid: false, step_len: 1, error_len: 1 };
        }
        return StepResult{ valid: true, step_len: 2, error_len: 0 };
    }

    // 3-byte: 0xE0..=0xEF
    if (b0 >= 0xE0 && b0 <= 0xEF) {
        if (pos + 1 >= data.len) {
            return StepResult{ valid: false, step_len: data.len - pos, error_len: 0 };
        }
        const b1 = data[pos + 1];
        let lo1: u8 = 0x80;
        let hi1: u8 = 0xBF;
        if (b0 == 0xE0) {
            lo1 = 0xA0; // Reject overlong 3-byte (0xE0 0x80..0x9F)
        } else if (b0 == 0xED) {
            hi1 = 0x9F; // Reject UTF-16 surrogates U+D800..U+DFFF (0xED 0xA0..0xBF)
        }
        if (b1 < lo1 || b1 > hi1) {
            return StepResult{ valid: false, step_len: 1, error_len: 1 };
        }
        if (pos + 2 >= data.len) {
            return StepResult{ valid: false, step_len: data.len - pos, error_len: 0 };
        }
        if (!isCont(data[pos + 2])) {
            return StepResult{ valid: false, step_len: 2, error_len: 2 };
        }
        return StepResult{ valid: true, step_len: 3, error_len: 0 };
    }

    // 4-byte: 0xF0..=0xF4
    if (b0 >= 0xF0 && b0 <= 0xF4) {
        if (pos + 1 >= data.len) {
            return StepResult{ valid: false, step_len: data.len - pos, error_len: 0 };
        }
        const b1 = data[pos + 1];
        let lo1: u8 = 0x80;
        let hi1: u8 = 0xBF;
        if (b0 == 0xF0) {
            lo1 = 0x90; // Reject overlong 4-byte (0xF0 0x80..0x8F)
        } else if (b0 == 0xF4) {
            hi1 = 0x8F; // Reject > U+10FFFF (0xF4 0x90..0xBF)
        }
        if (b1 < lo1 || b1 > hi1) {
            return StepResult{ valid: false, step_len: 1, error_len: 1 };
        }
        if (pos + 2 >= data.len) {
            return StepResult{ valid: false, step_len: data.len - pos, error_len: 0 };
        }
        if (!isCont(data[pos + 2])) {
            return StepResult{ valid: false, step_len: 2, error_len: 2 };
        }
        if (pos + 3 >= data.len) {
            return StepResult{ valid: false, step_len: data.len - pos, error_len: 0 };
        }
        if (!isCont(data[pos + 3])) {
            return StepResult{ valid: false, step_len: 3, error_len: 3 };
        }
        return StepResult{ valid: true, step_len: 4, error_len: 0 };
    }

    // Invalid lead byte (0x80..0xC1, 0xF5..0xFF)
    return StepResult{ valid: false, step_len: 1, error_len: 1 };
}

// ---------------------------------------------------------------------------
// Public SIMD Validation & Conversion API
// ---------------------------------------------------------------------------

type Utf8Vec16 = @Vector(16, u8);

/// Fast-path check returning `true` if every byte in `data` is 7-bit ASCII (`< 0x80`).
pub fn isAscii(data: string) -> bool {
    const hi_mask: Utf8Vec16 = @splat(0x80 as u8);
    let i: usize = 0;
    while (i + 16 <= data.len) {
        const chunk: Utf8Vec16 = data[i .. i + 16][0..16].*;
        if (@reduce(.Or, chunk & hi_mask) != 0) {
            return false;
        }
        i += 16;
    }
    while (i < data.len) {
        if (data[i] >= 0x80) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Strictly validates `data` per RFC 3629, returning exact `valid_up_to`, `error_len`
/// (`0` for truncated tail), and `codepoint_count` of the valid prefix.
pub fn validateUtf8(data: string) -> Utf8CheckResult {
    const hi_mask: Utf8Vec16 = @splat(0x80 as u8);
    let i: usize = 0;
    let cps: usize = 0;
    while (i < data.len) {
        // 16-lane hardware SIMD ASCII fast-path
        while (i + 16 <= data.len) {
            const chunk: Utf8Vec16 = data[i .. i + 16][0..16].*;
            if (@reduce(.Or, chunk & hi_mask) != 0) {
                break;
            }
            i += 16;
            cps += 16;
        }
        if (i >= data.len) {
            break;
        }
        if (data[i] < 0x80) {
            i += 1;
            cps += 1;
            continue;
        }
        const st = checkSeqAt(data, i);
        if (!st.valid) {
            return Utf8CheckResult{
                valid: false,
                valid_up_to: i,
                error_len: st.error_len,
                codepoint_count: cps,
            };
        }
        i += st.step_len;
        cps += 1;
    }
    return Utf8CheckResult{
        valid: true,
        valid_up_to: data.len,
        error_len: 0,
        codepoint_count: cps,
    };
}

/// Returns `true` if `data` is strictly valid RFC 3629 UTF-8.
pub fn isValidUtf8(data: string) -> bool {
    return validateUtf8(data).valid;
}

fn appendByte(out: []u8, pos: usize, c: u8) -> usize {
    if (pos < out.len) {
        out[pos] = c;
        return pos + 1;
    }
    return pos;
}

/// Repairs invalid UTF-8 byte sequences in `data` by replacing each WHATWG maximal invalid
/// subpart with `U+FFFD` (`0xEF 0xBF 0xBD`), writing valid UTF-8 into `out`.
pub fn toLossyUtf8(data: string, out: []u8) -> string {
    const hi_mask: Utf8Vec16 = @splat(0x80 as u8);
    let pos: usize = 0;
    let i: usize = 0;
    while (i < data.len) {
        // 16-lane SIMD ASCII block copy fast-path
        while (i + 16 <= data.len && pos + 16 <= out.len) {
            const chunk: Utf8Vec16 = data[i .. i + 16][0..16].*;
            if (@reduce(.Or, chunk & hi_mask) != 0) {
                break;
            }
            const arr: [16]u8 = chunk;
            let j: usize = 0;
            while (j < 16) {
                out[pos + j] = arr[j];
                j += 1;
            }
            pos += 16;
            i += 16;
        }
        if (i >= data.len) {
            break;
        }
        if (data[i] < 0x80) {
            pos = appendByte(out, pos, data[i]);
            i += 1;
            continue;
        }
        const st = checkSeqAt(data, i);
        if (st.valid) {
            let k: usize = 0;
            while (k < st.step_len) {
                pos = appendByte(out, pos, data[i + k]);
                k += 1;
            }
            i += st.step_len;
        } else {
            // Emit U+FFFD (EF BF BD)
            pos = appendByte(out, pos, 0xEF);
            pos = appendByte(out, pos, 0xBF);
            pos = appendByte(out, pos, 0xBD);
            i += st.step_len;
        }
    }
    return out[0..pos];
}

/// Computes the equivalent UTF-16 code-unit length of `data` (for LSP / JS / Windows interop):
/// BMP codepoints (1..3 UTF-8 bytes) count as 1 unit; supplementary plane (4 UTF-8 bytes) count as 2.
pub fn utf16Len(data: string) -> usize {
    const hi_mask: Utf8Vec16 = @splat(0x80 as u8);
    let units: usize = 0;
    let i: usize = 0;
    while (i < data.len) {
        // 16-lane SIMD ASCII fast-path
        while (i + 16 <= data.len) {
            const chunk: Utf8Vec16 = data[i .. i + 16][0..16].*;
            if (@reduce(.Or, chunk & hi_mask) != 0) {
                break;
            }
            i += 16;
            units += 16;
        }
        if (i >= data.len) {
            break;
        }
        if (data[i] < 0x80) {
            units += 1;
            i += 1;
            continue;
        }
        const st = checkSeqAt(data, i);
        if (st.valid) {
            units += if (st.step_len == 4) 2 as usize else 1 as usize;
            i += st.step_len;
        } else {
            // Lossy U+FFFD is in BMP (1 UTF-16 unit)
            units += 1;
            i += st.step_len;
        }
    }
    return units;
}
