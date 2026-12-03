// Source: crates.io/anstyle-parse, crates.io/anstream (https://github.com/rust-cli/anstyle)
/// Parser for implementing virtual terminal emulators (1:1 port of Rust `anstyle-parse` v1.0.0).
///
/// `Parser` is implemented according to Paul Williams' ANSI parser state machine
/// (<https://vt100.net/emu/dec_ansi_parser>). The state machine does not assign meaning
/// to the parsed data and is thus not itself sufficient for writing a terminal emulator.
/// Instead, an implementation of `Perform` is provided which handles the dispatched actions.
/// `Parser` handles the state transitions and parameter bookkeeping, while `Perform`
/// receives high-level callbacks (`print`, `execute`, `hook`, `put`, `unhook`,
/// `oscDispatch`, `csiDispatch`, `escDispatch`).
///
/// # Differences from the original DEC VT100 state machine description
///
/// * UTF-8 support for input via `Utf8Parser` / `DefaultCharAccumulator`.
/// * OSC strings can be terminated by `0x07` (`BEL`) as well as `ESC \` (`ST`).
/// * Primarily supports 7-bit control codes; some 8-bit C1 codes are supported in
///   ground and string states.
/// * Retains zero-heap SIMD-accelerated fast-path tokenizing and stripping helpers
///   (`tokenizeAnsi`, `parseCsiParams`, `stripAnsiToBuf`, `hasAnsi`, `visibleByteLen`).

/// Compile-time feature flag mirroring Cargo's `utf8` feature (`#[cfg(feature = "utf8")]`).
pub const FEATURE_UTF8: bool = true;

/// Compile-time feature flag mirroring Cargo's `core` feature (`#[cfg(feature = "core")]`).
pub const FEATURE_CORE: bool = true;

// ============================================================================
// Public Constants & SIMD Fast-Path Helpers (Preserved API)
// ============================================================================

type AnsiVec16 = @Vector(16, u8);

/// Token kind representing plain visible text bytes.
pub const TOKEN_TEXT: u8 = 0;
/// Token kind representing a CSI (`ESC [`) escape sequence.
pub const TOKEN_CSI: u8 = 1;
/// Token kind representing an OSC (`ESC ]`) escape sequence.
pub const TOKEN_OSC: u8 = 2;
/// Token kind representing a generic ESC escape sequence.
pub const TOKEN_ESC: u8 = 3;

/// Maximum number of parameters and subparameters stored in `Params`.
pub const MAX_PARAMS: usize = 32;
/// Maximum number of intermediate bytes collected per escape/CSI/DCS sequence.
pub const MAX_INTERMEDIATES: usize = 2;
/// Maximum number of semicolon-separated OSC parameters.
pub const MAX_OSC_PARAMS: usize = 16;
/// Maximum raw byte capacity for OSC payloads in fixed-buffer (`core`) mode.
pub const MAX_OSC_RAW: usize = 1024;
/// Unicode replacement character `U+FFFD` emitted on invalid UTF-8 sequences.
pub const UTF8_REPLACEMENT_CHAR: u32 = 0xFFFD;

const BYTE_ESC: u8 = 27; // 0x1B
const BYTE_BEL: u8 = 7;  // 0x07

const ANSI_CLS_PARAM: u8 = 1;
const ANSI_CLS_INTER: u8 = 2;
const ANSI_CLS_FINAL: u8 = 4;

fn ansiBuildClassLut(): [256]u8 {
    @setEvalBranchQuota(20000);
    let lut: [256]u8 = [0; 256];
    let c: usize = 0;
    while (c < 256) {
        let f: u8 = 0;
        if (c >= 0x30 && c <= 0x3F) { f |= ANSI_CLS_PARAM; }
        if (c >= 0x20 && c <= 0x2F) { f |= ANSI_CLS_INTER; }
        if (c >= 0x40 && c <= 0x7E) { f |= ANSI_CLS_FINAL; }
        lut[c] = f;
        c += 1;
    }
    return lut;
}

const ANSI_CLASS_LUT: [256]u8 = ansiBuildClassLut();

fn ansiFindEsc(input: string, start: usize): usize {
    let i = start;
    const len = input.len;
    const v_esc: AnsiVec16 = @splat(BYTE_ESC);
    while (i + 16 <= len) {
        const v: AnsiVec16 = input[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == v_esc)) {
            let k: usize = 0;
            while (k < 16) {
                if (input[i + k] == BYTE_ESC) { return i + k; }
                k += 1;
            }
        }
        i += 16;
    }
    while (i < len && input[i] != BYTE_ESC) {
        i += 1;
    }
    return i;
}

fn ansiFindOscDelim(input: string, start: usize): usize {
    let i = start;
    const len = input.len;
    const v_bel: AnsiVec16 = @splat(BYTE_BEL);
    const v_esc: AnsiVec16 = @splat(BYTE_ESC);
    while (i + 16 <= len) {
        const v: AnsiVec16 = input[i .. i + 16][0..16].*;
        if (@reduce(.Or, v == v_bel) || @reduce(.Or, v == v_esc)) {
            let k: usize = 0;
            while (k < 16) {
                const b = input[i + k];
                if (b == BYTE_BEL || b == BYTE_ESC) { return i + k; }
                k += 1;
            }
        }
        i += 16;
    }
    while (i < len) {
        const b = input[i];
        if (b == BYTE_BEL || b == BYTE_ESC) { return i; }
        i += 1;
    }
    return len;
}

/// A single tokenized ANSI span returned by `tokenizeAnsi`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AnsiToken {
    /// Token category (`TOKEN_TEXT`, `TOKEN_CSI`, `TOKEN_OSC`, or `TOKEN_ESC`).
    pub kind: u8,
    /// Byte offset of the token start within the input string.
    pub start: usize,
    /// Byte length of the token.
    pub len: usize,
    /// Final terminator byte for CSI/OSC/ESC sequences, or `0` for text/incomplete sequences.
    pub final_byte: u8,
}

/// Parsed numeric CSI/SGR parameter list returned by `parseCsiParams`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SgrParams {
    /// Up to 16 parsed `u16` parameter values.
    pub params: [16]u16,
    /// Number of valid entries in `params`.
    pub count: usize,
    /// `true` if the input was a syntactically valid CSI sequence.
    pub valid: bool,
}

/// Parse the next single ANSI token (Text, CSI, OSC, or ESC) starting at `pos`.
fn nextToken(input: string, pos: usize): AnsiToken {
    if (input[pos] != BYTE_ESC) {
        const j = ansiFindEsc(input, pos + 1);
        return AnsiToken {
            kind: TOKEN_TEXT,
            start: pos,
            len: j - pos,
            final_byte: 0,
        };
    }

    // Bare trailing ESC at end of input
    if (pos + 1 >= input.len) {
        return AnsiToken {
            kind: TOKEN_ESC,
            start: pos,
            len: 1,
            final_byte: 0,
        };
    }

    const intro: u8 = input[pos + 1];

    // CSI: ESC [ <params 0x30..0x3F>* <intermediates 0x20..0x2F>* <final 0x40..0x7E>
    if (intro == 91) { // '['
        let j: usize = pos + 2;
        while (j < input.len && (ANSI_CLASS_LUT[input[j] as usize] & ANSI_CLS_PARAM) != 0) {
            j += 1;
        }
        while (j < input.len && (ANSI_CLASS_LUT[input[j] as usize] & ANSI_CLS_INTER) != 0) {
            j += 1;
        }
        let fb: u8 = 0;
        if (j < input.len && (ANSI_CLASS_LUT[input[j] as usize] & ANSI_CLS_FINAL) != 0) {
            fb = input[j];
            j += 1;
        }
        return AnsiToken {
            kind: TOKEN_CSI,
            start: pos,
            len: j - pos,
            final_byte: fb,
        };
    }

    // OSC: ESC ] <payload> (BEL | ESC \)
    if (intro == 93) { // ']'
        let j: usize = pos + 2;
        let fb: u8 = 0;
        while (j < input.len) {
            j = ansiFindOscDelim(input, j);
            if (j >= input.len) { break; }
            if (input[j] == BYTE_BEL) {
                fb = BYTE_BEL;
                j += 1;
                break;
            }
            if (input[j] == BYTE_ESC && j + 1 < input.len && input[j + 1] == 92) { // ESC '\' (ST)
                fb = 92;
                j += 2;
                break;
            }
            j += 1;
        }
        return AnsiToken {
            kind: TOKEN_OSC,
            start: pos,
            len: j - pos,
            final_byte: fb,
        };
    }

    // Generic 2-byte / intermediate ESC sequence: ESC <intermediates 0x20..0x2F>* <final>
    let j: usize = pos + 1;
    while (j < input.len && (ANSI_CLASS_LUT[input[j] as usize] & ANSI_CLS_INTER) != 0) {
        j += 1;
    }
    let fb: u8 = 0;
    if (j < input.len) {
        fb = input[j];
        j += 1;
    }
    return AnsiToken {
        kind: TOKEN_ESC,
        start: pos,
        len: j - pos,
        final_byte: fb,
    };
}

/// Tokenize an ANSI-encoded string into `out` without heap allocation.
/// Returns the number of tokens written (stops if `out` is full).
pub fn tokenizeAnsi(input: string, out: []AnsiToken): usize {
    let pos: usize = 0;
    let count: usize = 0;
    while (pos < input.len && count < out.len) {
        const tok: AnsiToken = nextToken(input, pos);
        out[count] = tok;
        count += 1;
        pos += tok.len;
    }
    return count;
}

/// Parse semicolon-separated numeric parameters from a CSI/SGR sequence (e.g. `ESC[1;38;5;196m`).
/// Empty parameter list (e.g. `ESC[m`) normalizes to a single parameter `[0]`.
pub fn parseCsiParams(csi_seq: string): SgrParams {
    let res = SgrParams {
        params: [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0],
        count: 0,
        valid: false,
    };
    if (csi_seq.len < 3) {
        return res;
    }
    if (csi_seq[0] != BYTE_ESC || csi_seq[1] != 91) {
        return res;
    }
    const final_b: u8 = csi_seq[csi_seq.len - 1];
    if ((ANSI_CLASS_LUT[final_b as usize] & ANSI_CLS_FINAL) == 0) {
        return res;
    }

    const end_idx: usize = csi_seq.len - 1;
    if (end_idx == 2) {
        // ESC[m -> default parameter 0
        res.params[0] = 0;
        res.count = 1;
        res.valid = true;
        return res;
    }

    let i: usize = 2;
    let cur_val: u32 = 0;
    let count: usize = 0;

    while (i < end_idx) {
        const ch: u8 = csi_seq[i];
        if (ch >= 48 && ch <= 57) {
            cur_val = cur_val * 10 + ((ch - 48) as u32);
            if (cur_val > 65535) {
                cur_val = 65535;
            }
        } else if (ch == 59 || ch == 58) { // ';' or ':'
            if (count < 16) {
                res.params[count] = cur_val as u16;
                count += 1;
            }
            cur_val = 0;
        } else {
            return res;
        }
        i += 1;
    }

    if (count < 16) {
        res.params[count] = cur_val as u16;
        count += 1;
    }
    res.count = count;
    res.valid = true;
    return res;
}

/// Strip all ANSI CSI/OSC/ESC sequences from `input` and write plain text bytes to `out`.
/// Returns the number of visible bytes written to `out`.
pub fn stripAnsiToBuf(input: string, out: []u8): usize {
    let pos: usize = 0;
    let w: usize = 0;
    while (pos < input.len) {
        const tok: AnsiToken = nextToken(input, pos);
        if (tok.kind == TOKEN_TEXT && w < out.len) {
            const avail = out.len - w;
            const n = if (tok.len < avail) { tok.len } else { avail };
            if (n > 0) {
                @memcpy(out[w .. w + n], input[tok.start .. tok.start + n]);
                w += n;
            }
        }
        pos += tok.len;
    }
    return w;
}

/// Return true if `input` contains any ANSI escape introducer (`ESC`, 0x1B).
pub fn hasAnsi(input: string): bool {
    return ansiFindEsc(input, 0) < input.len;
}

/// Return the total number of visible (non-ANSI) bytes in `input` without allocating.
pub fn visibleByteLen(input: string): usize {
    let pos: usize = 0;
    let total: usize = 0;
    while (pos < input.len) {
        const tok: AnsiToken = nextToken(input, pos);
        if (tok.kind == TOKEN_TEXT) {
            total += tok.len;
        }
        pos += tok.len;
    }
    return total;
}

// ============================================================================
// Core Traits (`Default`, `CharAccumulator`, `Perform`)
// ============================================================================

/// A trait for giving a type a useful default value (mirrors `core::default::Default`).
pub trait Default {
    /// Returns the default value for this type.
    static fn default(): Self;
}

/// Build a Unicode scalar value (`u32`) out of incoming bytes.
///
/// Mirrors Rust `anstyle_parse::CharAccumulator`.
pub trait CharAccumulator {
    /// Feed the next byte into the accumulator.
    ///
    /// Returns `null` when more bytes are needed to complete the character,
    /// or the completed Unicode scalar value (`u32`, or `U+FFFD` on error).
    fn add(*_, byte: u8): u32?;
}

/// Performs actions requested by the `Parser`.
///
/// Actions in this case mean, for example, handling a CSI escape sequence describing
/// cursor movement, or simply printing characters to the screen.
///
/// The methods on this trait correspond to actions described in
/// <https://vt100.net/emu/dec_ansi_parser>.
pub trait Perform {
    /// Draw a character to the screen and update states.
    fn print(*_, c: u32);

    /// Execute a C0 or C1 control function.
    fn execute(*_, byte: u8);

    /// Invoked when a final character arrives in the first part of a device control string.
    ///
    /// The control function should be determined from the private marker, final character,
    /// and executed with a parameter list. A handler should be selected for remaining
    /// characters in the string; the handler function should subsequently be called by
    /// `put` for every character in the control string.
    ///
    /// The `ignore` flag indicates that more than two intermediates arrived and
    /// subsequent characters were ignored.
    fn hook(*_, params: Params, intermediates: []const u8, ignore: bool, action: u8);

    /// Pass bytes as part of a device control string to the handler chosen in `hook`.
    /// C0 controls will also be passed to the handler.
    fn put(*_, byte: u8);

    /// Called when a device control string is terminated.
    ///
    /// The previously selected handler should be notified that the DCS has terminated.
    fn unhook(*_);

    /// Dispatch an operating system command.
    fn oscDispatch(*_, params: []const []const u8, bell_terminated: bool);

    /// A final character has arrived for a CSI sequence.
    ///
    /// The `ignore` flag indicates that either more than two intermediates arrived
    /// or the number of parameters exceeded the maximum supported length,
    /// and subsequent characters were ignored.
    fn csiDispatch(*_, params: Params, intermediates: []const u8, ignore: bool, action: u8);

    /// The final character of an escape sequence has arrived.
    ///
    /// The `ignore` flag indicates that more than two intermediates arrived and
    /// subsequent characters were ignored.
    fn escDispatch(*_, intermediates: []const u8, ignore: bool, byte: u8);
}

// ============================================================================
// Paul Williams ANSI State Machine (`state/definitions.rs`, `state/table.rs`, `state/mod.rs`)
// ============================================================================

/// States of the Paul Williams VT100/ANSI escape sequence parser state machine.
///
/// There are precisely 16 variants (`0..=15`) so each state packs cleanly into
/// the lower 4 bits of a transition table entry.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum State {
    Anywhere = 0,
    CsiEntry = 1,
    CsiIgnore = 2,
    CsiIntermediate = 3,
    CsiParam = 4,
    DcsEntry = 5,
    DcsIgnore = 6,
    DcsIntermediate = 7,
    DcsParam = 8,
    DcsPassthrough = 9,
    Escape = 10,
    EscapeIntermediate = 11,
    Ground = 12,
    OscString = 13,
    SosPmApcString = 14,
    Utf8 = 15,

    /// Fallibly convert a raw `u8` discriminant into a `State` (mirrors `TryFrom<u8>`).
    pub static fn tryFrom(raw: u8): State? {
        if (raw < 16) {
            return STATES[raw as usize];
        }
        return null;
    }

    /// Return the numeric discriminant (`0..=15`) of this state.
    pub fn toU8(): u8 {
        return match (_) {
            State.Anywhere => 0,
            State.CsiEntry => 1,
            State.CsiIgnore => 2,
            State.CsiIntermediate => 3,
            State.CsiParam => 4,
            State.DcsEntry => 5,
            State.DcsIgnore => 6,
            State.DcsIntermediate => 7,
            State.DcsParam => 8,
            State.DcsPassthrough => 9,
            State.Escape => 10,
            State.EscapeIntermediate => 11,
            State.Ground => 12,
            State.OscString => 13,
            State.SosPmApcString => 14,
            State.Utf8 => 15,
        };
    }

    /// Return the human-readable variant name of this state.
    pub fn name(): string {
        return match (_) {
            State.Anywhere => "Anywhere",
            State.CsiEntry => "CsiEntry",
            State.CsiIgnore => "CsiIgnore",
            State.CsiIntermediate => "CsiIntermediate",
            State.CsiParam => "CsiParam",
            State.DcsEntry => "DcsEntry",
            State.DcsIgnore => "DcsIgnore",
            State.DcsIntermediate => "DcsIntermediate",
            State.DcsParam => "DcsParam",
            State.DcsPassthrough => "DcsPassthrough",
            State.Escape => "Escape",
            State.EscapeIntermediate => "EscapeIntermediate",
            State.Ground => "Ground",
            State.OscString => "OscString",
            State.SosPmApcString => "SosPmApcString",
            State.Utf8 => "Utf8",
        };
    }
}

/// Canonical lookup table mapping raw `u8` discriminants (`0..=15`) to `State`.
pub const STATES: [16]State = [
    State.Anywhere,
    State.CsiEntry,
    State.CsiIgnore,
    State.CsiIntermediate,
    State.CsiParam,
    State.DcsEntry,
    State.DcsIgnore,
    State.DcsIntermediate,
    State.DcsParam,
    State.DcsPassthrough,
    State.Escape,
    State.EscapeIntermediate,
    State.Ground,
    State.OscString,
    State.SosPmApcString,
    State.Utf8,
];

impl Default for State {
    pub static fn default(): State {
        return State.Ground;
    }
}

/// Actions triggered by state transitions in the Paul Williams ANSI parser state machine.
///
/// There are precisely 16 variants (`0..=15`) so each action packs cleanly into
/// the upper 4 bits of a transition table entry.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Action {
    Nop = 0,
    Clear = 1,
    Collect = 2,
    CsiDispatch = 3,
    EscDispatch = 4,
    Execute = 5,
    Hook = 6,
    Ignore = 7,
    OscEnd = 8,
    OscPut = 9,
    OscStart = 10,
    Param = 11,
    Print = 12,
    Put = 13,
    Unhook = 14,
    BeginUtf8 = 15,

    /// Fallibly convert a raw `u8` discriminant into an `Action` (mirrors `TryFrom<u8>`).
    pub static fn tryFrom(raw: u8): Action? {
        if (raw < 16) {
            return ACTIONS[raw as usize];
        }
        return null;
    }

    /// Return the numeric discriminant (`0..=15`) of this action.
    pub fn toU8(): u8 {
        return match (_) {
            Action.Nop => 0,
            Action.Clear => 1,
            Action.Collect => 2,
            Action.CsiDispatch => 3,
            Action.EscDispatch => 4,
            Action.Execute => 5,
            Action.Hook => 6,
            Action.Ignore => 7,
            Action.OscEnd => 8,
            Action.OscPut => 9,
            Action.OscStart => 10,
            Action.Param => 11,
            Action.Print => 12,
            Action.Put => 13,
            Action.Unhook => 14,
            Action.BeginUtf8 => 15,
        };
    }

    /// Return the human-readable variant name of this action.
    pub fn name(): string {
        return match (_) {
            Action.Nop => "Nop",
            Action.Clear => "Clear",
            Action.Collect => "Collect",
            Action.CsiDispatch => "CsiDispatch",
            Action.EscDispatch => "EscDispatch",
            Action.Execute => "Execute",
            Action.Hook => "Hook",
            Action.Ignore => "Ignore",
            Action.OscEnd => "OscEnd",
            Action.OscPut => "OscPut",
            Action.OscStart => "OscStart",
            Action.Param => "Param",
            Action.Print => "Print",
            Action.Put => "Put",
            Action.Unhook => "Unhook",
            Action.BeginUtf8 => "BeginUtf8",
        };
    }
}

/// Canonical lookup table mapping raw `u8` discriminants (`0..=15`) to `Action`.
pub const ACTIONS: [16]Action = [
    Action.Nop,
    Action.Clear,
    Action.Collect,
    Action.CsiDispatch,
    Action.EscDispatch,
    Action.Execute,
    Action.Hook,
    Action.Ignore,
    Action.OscEnd,
    Action.OscPut,
    Action.OscStart,
    Action.Param,
    Action.Print,
    Action.Put,
    Action.Unhook,
    Action.BeginUtf8,
];

impl Default for Action {
    pub static fn default(): Action {
        return Action.Nop;
    }
}

/// Pair of `(State, Action)` returned by `unpack` and `stateChange`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StateAction {
    /// The next parser state (`State.Anywhere` means stay in the current state).
    pub state: State,
    /// The action to perform during this transition.
    pub action: Action,
}

/// Pack a `(State, Action)` pair into a single `u8` transition table entry.
///
/// State is stored in the lower 4 bits (`0x0F`), and Action is stored in the upper 4 bits (`>> 4`).
pub fn pack(state: State, action: Action): u8 {
    return (action.toU8() << 4) | state.toU8();
}

/// Unpack a `u8` transition table entry into a `(State, Action)` pair.
///
/// Relies on the invariant that both `State` and `Action` have precisely 16 variants (`0..=15`).
pub fn unpack(delta: u8): StateAction {
    return StateAction {
        state: STATES[(delta & 0x0F) as usize],
        action: ACTIONS[(delta >> 4) as usize],
    };
}

/// Helper used at comptime to fill an inclusive byte range `[lo, hi]` in a state row.
fn fillRange(row: *[256]u8, lo: usize, hi: usize, state: State, action: Action) {
    const val: u8 = pack(state, action);
    let i: usize = lo;
    while (i <= hi) {
        row.*[i] = val;
        i += 1;
    }
}

/// Compile-time generator for the 16x256 `STATE_CHANGES` lookup table.
///
/// Mirrors `vte_generate_state_changes::generate_state_changes!` from `state/codegen.rs`
/// and produces the exact byte-for-byte table in `state/table.rs`.
fn buildStateChangesTable(): [16][256]u8 {
    @setEvalBranchQuota(200000);
    let tbl: [16][256]u8 = [[0; 256]; 16];

    // Anywhere (0)
    fillRange(&tbl[0], 0x18, 0x18, State.Ground, Action.Execute);
    fillRange(&tbl[0], 0x1A, 0x1A, State.Ground, Action.Execute);
    fillRange(&tbl[0], 0x1B, 0x1B, State.Escape, Action.Nop);

    // CsiEntry (1)
    fillRange(&tbl[1], 0x00, 0x17, State.Anywhere, Action.Execute);
    fillRange(&tbl[1], 0x19, 0x19, State.Anywhere, Action.Execute);
    fillRange(&tbl[1], 0x1C, 0x1F, State.Anywhere, Action.Execute);
    fillRange(&tbl[1], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[1], 0x20, 0x2F, State.CsiIntermediate, Action.Collect);
    fillRange(&tbl[1], 0x30, 0x39, State.CsiParam, Action.Param);
    fillRange(&tbl[1], 0x3A, 0x3B, State.CsiParam, Action.Param);
    fillRange(&tbl[1], 0x3C, 0x3F, State.CsiParam, Action.Collect);
    fillRange(&tbl[1], 0x40, 0x7E, State.Ground, Action.CsiDispatch);

    // CsiIgnore (2)
    fillRange(&tbl[2], 0x00, 0x17, State.Anywhere, Action.Execute);
    fillRange(&tbl[2], 0x19, 0x19, State.Anywhere, Action.Execute);
    fillRange(&tbl[2], 0x1C, 0x1F, State.Anywhere, Action.Execute);
    fillRange(&tbl[2], 0x20, 0x3F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[2], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[2], 0x40, 0x7E, State.Ground, Action.Nop);

    // CsiIntermediate (3)
    fillRange(&tbl[3], 0x00, 0x17, State.Anywhere, Action.Execute);
    fillRange(&tbl[3], 0x19, 0x19, State.Anywhere, Action.Execute);
    fillRange(&tbl[3], 0x1C, 0x1F, State.Anywhere, Action.Execute);
    fillRange(&tbl[3], 0x20, 0x2F, State.Anywhere, Action.Collect);
    fillRange(&tbl[3], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[3], 0x30, 0x3F, State.CsiIgnore, Action.Nop);
    fillRange(&tbl[3], 0x40, 0x7E, State.Ground, Action.CsiDispatch);

    // CsiParam (4)
    fillRange(&tbl[4], 0x00, 0x17, State.Anywhere, Action.Execute);
    fillRange(&tbl[4], 0x19, 0x19, State.Anywhere, Action.Execute);
    fillRange(&tbl[4], 0x1C, 0x1F, State.Anywhere, Action.Execute);
    fillRange(&tbl[4], 0x30, 0x39, State.Anywhere, Action.Param);
    fillRange(&tbl[4], 0x3A, 0x3B, State.Anywhere, Action.Param);
    fillRange(&tbl[4], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[4], 0x3C, 0x3F, State.CsiIgnore, Action.Nop);
    fillRange(&tbl[4], 0x20, 0x2F, State.CsiIntermediate, Action.Collect);
    fillRange(&tbl[4], 0x40, 0x7E, State.Ground, Action.CsiDispatch);

    // DcsEntry (5)
    fillRange(&tbl[5], 0x00, 0x17, State.Anywhere, Action.Ignore);
    fillRange(&tbl[5], 0x19, 0x19, State.Anywhere, Action.Ignore);
    fillRange(&tbl[5], 0x1C, 0x1F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[5], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[5], 0x20, 0x2F, State.DcsIntermediate, Action.Collect);
    fillRange(&tbl[5], 0x30, 0x39, State.DcsParam, Action.Param);
    fillRange(&tbl[5], 0x3A, 0x3B, State.DcsParam, Action.Param);
    fillRange(&tbl[5], 0x3C, 0x3F, State.DcsParam, Action.Collect);
    fillRange(&tbl[5], 0x40, 0x7E, State.DcsPassthrough, Action.Nop);

    // DcsIgnore (6)
    fillRange(&tbl[6], 0x00, 0x17, State.Anywhere, Action.Ignore);
    fillRange(&tbl[6], 0x19, 0x19, State.Anywhere, Action.Ignore);
    fillRange(&tbl[6], 0x1C, 0x1F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[6], 0x20, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[6], 0x9C, 0x9C, State.Ground, Action.Nop);

    // DcsIntermediate (7)
    fillRange(&tbl[7], 0x00, 0x17, State.Anywhere, Action.Ignore);
    fillRange(&tbl[7], 0x19, 0x19, State.Anywhere, Action.Ignore);
    fillRange(&tbl[7], 0x1C, 0x1F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[7], 0x20, 0x2F, State.Anywhere, Action.Collect);
    fillRange(&tbl[7], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[7], 0x30, 0x3F, State.DcsIgnore, Action.Nop);
    fillRange(&tbl[7], 0x40, 0x7E, State.DcsPassthrough, Action.Nop);

    // DcsParam (8)
    fillRange(&tbl[8], 0x00, 0x17, State.Anywhere, Action.Ignore);
    fillRange(&tbl[8], 0x19, 0x19, State.Anywhere, Action.Ignore);
    fillRange(&tbl[8], 0x1C, 0x1F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[8], 0x30, 0x39, State.Anywhere, Action.Param);
    fillRange(&tbl[8], 0x3A, 0x3B, State.Anywhere, Action.Param);
    fillRange(&tbl[8], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[8], 0x3C, 0x3F, State.DcsIgnore, Action.Nop);
    fillRange(&tbl[8], 0x20, 0x2F, State.DcsIntermediate, Action.Collect);
    fillRange(&tbl[8], 0x40, 0x7E, State.DcsPassthrough, Action.Nop);

    // DcsPassthrough (9)
    fillRange(&tbl[9], 0x00, 0x17, State.Anywhere, Action.Put);
    fillRange(&tbl[9], 0x19, 0x19, State.Anywhere, Action.Put);
    fillRange(&tbl[9], 0x1C, 0x1F, State.Anywhere, Action.Put);
    fillRange(&tbl[9], 0x20, 0x7E, State.Anywhere, Action.Put);
    fillRange(&tbl[9], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[9], 0x9C, 0x9C, State.Ground, Action.Nop);

    // Escape (10)
    fillRange(&tbl[10], 0x00, 0x17, State.Anywhere, Action.Execute);
    fillRange(&tbl[10], 0x19, 0x19, State.Anywhere, Action.Execute);
    fillRange(&tbl[10], 0x1C, 0x1F, State.Anywhere, Action.Execute);
    fillRange(&tbl[10], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[10], 0x20, 0x2F, State.EscapeIntermediate, Action.Collect);
    fillRange(&tbl[10], 0x30, 0x4F, State.Ground, Action.EscDispatch);
    fillRange(&tbl[10], 0x51, 0x57, State.Ground, Action.EscDispatch);
    fillRange(&tbl[10], 0x59, 0x59, State.Ground, Action.EscDispatch);
    fillRange(&tbl[10], 0x5A, 0x5A, State.Ground, Action.EscDispatch);
    fillRange(&tbl[10], 0x5C, 0x5C, State.Ground, Action.EscDispatch);
    fillRange(&tbl[10], 0x60, 0x7E, State.Ground, Action.EscDispatch);
    fillRange(&tbl[10], 0x5B, 0x5B, State.CsiEntry, Action.Nop);
    fillRange(&tbl[10], 0x5D, 0x5D, State.OscString, Action.Nop);
    fillRange(&tbl[10], 0x50, 0x50, State.DcsEntry, Action.Nop);
    fillRange(&tbl[10], 0x58, 0x58, State.SosPmApcString, Action.Nop);
    fillRange(&tbl[10], 0x5E, 0x5E, State.SosPmApcString, Action.Nop);
    fillRange(&tbl[10], 0x5F, 0x5F, State.SosPmApcString, Action.Nop);

    // EscapeIntermediate (11)
    fillRange(&tbl[11], 0x00, 0x17, State.Anywhere, Action.Execute);
    fillRange(&tbl[11], 0x19, 0x19, State.Anywhere, Action.Execute);
    fillRange(&tbl[11], 0x1C, 0x1F, State.Anywhere, Action.Execute);
    fillRange(&tbl[11], 0x20, 0x2F, State.Anywhere, Action.Collect);
    fillRange(&tbl[11], 0x7F, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[11], 0x30, 0x7E, State.Ground, Action.EscDispatch);

    // Ground (12)
    fillRange(&tbl[12], 0x00, 0x17, State.Anywhere, Action.Execute);
    fillRange(&tbl[12], 0x19, 0x19, State.Anywhere, Action.Execute);
    fillRange(&tbl[12], 0x1C, 0x1F, State.Anywhere, Action.Execute);
    fillRange(&tbl[12], 0x20, 0x7F, State.Anywhere, Action.Print);
    fillRange(&tbl[12], 0x80, 0x8F, State.Anywhere, Action.Execute);
    fillRange(&tbl[12], 0x91, 0x9A, State.Anywhere, Action.Execute);
    fillRange(&tbl[12], 0x9C, 0x9C, State.Anywhere, Action.Execute);
    // Beginning of UTF-8 2-byte, 3-byte, and 4-byte sequences
    fillRange(&tbl[12], 0xC2, 0xDF, State.Utf8, Action.BeginUtf8);
    fillRange(&tbl[12], 0xE0, 0xEF, State.Utf8, Action.BeginUtf8);
    fillRange(&tbl[12], 0xF0, 0xF4, State.Utf8, Action.BeginUtf8);

    // OscString (13)
    fillRange(&tbl[13], 0x00, 0x06, State.Anywhere, Action.Ignore);
    fillRange(&tbl[13], 0x07, 0x07, State.Ground, Action.Nop);
    fillRange(&tbl[13], 0x08, 0x17, State.Anywhere, Action.Ignore);
    fillRange(&tbl[13], 0x19, 0x19, State.Anywhere, Action.Ignore);
    fillRange(&tbl[13], 0x1C, 0x1F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[13], 0x20, 0xFF, State.Anywhere, Action.OscPut);

    // SosPmApcString (14)
    fillRange(&tbl[14], 0x00, 0x17, State.Anywhere, Action.Ignore);
    fillRange(&tbl[14], 0x19, 0x19, State.Anywhere, Action.Ignore);
    fillRange(&tbl[14], 0x1C, 0x1F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[14], 0x20, 0x7F, State.Anywhere, Action.Ignore);
    fillRange(&tbl[14], 0x9C, 0x9C, State.Ground, Action.Nop);

    // Utf8 (15) - handled out of band; table entries remain 0x00 (Anywhere, Nop)
    return tbl;
}

/// Complete 16x256 packed state transition table indexed by `[state][byte]`.
pub const STATE_CHANGES: [16][256]u8 = buildStateChangesTable();

fn stateChangeRaw(state: State, byte: u8): u8 {
    return STATE_CHANGES[state.toU8() as usize][byte as usize];
}

/// Transition to the next `State` and `Action` for the given current `state` and input `byte`.
///
/// Note: This does not directly decode UTF-8 multi-byte sequences:
/// - If the data is validated as UTF-8 or single-byte C1 control codes are unsupported,
///   treat `Action.BeginUtf8` and `Action.Execute` for UTF-8 continuations as `Action.Print`.
/// - Otherwise, drive a `CharAccumulator` starting on `Action.BeginUtf8`.
///
/// Note: When `State.Anywhere` is returned, remain in the prior state.
pub fn stateChange(state: State, byte: u8): StateAction {
    // Handle state changes in the Anywhere state before evaluating changes for current state.
    let change: u8 = stateChangeRaw(State.Anywhere, byte);
    if (change == 0) {
        change = stateChangeRaw(state, byte);
    }
    return unpack(change);
}

/// Rust-style snake_case alias for `stateChange` (mirrors `anstyle_parse::state::state_change`).
pub fn state_change(state: State, byte: u8): StateAction {
    return stateChange(state, byte);
}

// ============================================================================
// Fixed-Size Parameters List with Subparameters (`params.rs`)
// ============================================================================

/// Size hint returned by `ParamsIter.sizeHint`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SizeHint {
    /// Lower bound on the remaining number of elements.
    pub lower: usize,
    /// Optional upper bound on the remaining number of elements.
    pub upper: usize?,
}

/// Format an unsigned 16-bit integer as decimal ASCII into `out`.
fn formatU16Into(val: u16, out: []u8): usize {
    if (out.len == 0) {
        return 0;
    }
    if (val == 0) {
        out[0] = 48; // '0'
        return 1;
    }
    let tmp: [5]u8 = [0; 5];
    let n: usize = 0;
    let v: u16 = val;
    while (v > 0 && n < 5) {
        tmp[n] = ((v % 10) as u8) + 48;
        v /= 10;
        n += 1;
    }
    let w: usize = 0;
    while (n > 0 && w < out.len) {
        n -= 1;
        out[w] = tmp[n];
        w += 1;
    }
    return w;
}

/// Fixed-size parameter list with optional colon-delimited subparameters.
///
/// Supports up to `MAX_PARAMS` (32) total parameter and subparameter values
/// without heap allocation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Params {
    /// Number of subparameters for each parameter.
    ///
    /// For each entry in `params`, this stores the length of the parameter as a
    /// count of subparameters at the starting index of that parameter.
    /// At subparameter positions the length is `0`.
    pub subparams: [32]u8,

    /// All parameters and subparameters stored contiguously.
    pub params: [32]u16,

    /// Number of subparameters accumulated in the current parameter.
    pub current_subparams: u8,

    /// Total number of parameters and subparameters stored.
    pub len: usize,

    /// Create a new empty `Params` container.
    pub static fn init(): Params {
        return Params {
            subparams: [0; 32],
            params: [0; 32],
            current_subparams: 0,
            len: 0,
        };
    }

    /// Returns the total number of stored parameter and subparameter entries.
    pub fn length(): usize {
        return _.len;
    }

    /// Returns `true` if there are no parameters present.
    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    /// Rust-style alias for `isEmpty`.
    pub fn is_empty(): bool {
        return _.len == 0;
    }

    /// Returns an iterator over all parameters and their subparameter slices.
    pub fn iter(): ParamsIter {
        return ParamsIter.new(_);
    }

    /// Returns `true` if there is no more space for additional parameters.
    pub fn isFull(): bool {
        return _.len == MAX_PARAMS;
    }

    /// Rust-style alias for `isFull`.
    pub fn is_full(): bool {
        return _.len == MAX_PARAMS;
    }

    /// Clear all parameters.
    pub fn clear(*_) {
        _.current_subparams = 0;
        _.len = 0;
    }

    /// Add an additional parameter (terminating any in-progress subparameter group).
    pub fn push(*_, item: u16) {
        if (_.len >= MAX_PARAMS) {
            return;
        }
        _.subparams[_.len - (_.current_subparams as usize)] = _.current_subparams + 1;
        _.params[_.len] = item;
        _.current_subparams = 0;
        _.len += 1;
    }

    /// Add an additional subparameter to the current parameter (`:` separator).
    pub fn extend(*_, item: u16) {
        if (_.len >= MAX_PARAMS) {
            return;
        }
        _.subparams[_.len - (_.current_subparams as usize)] = _.current_subparams + 1;
        _.params[_.len] = item;
        _.current_subparams += 1;
        _.len += 1;
    }

    /// Count the number of top-level semicolon-separated parameters.
    pub fn paramCount(): usize {
        let count: usize = 0;
        let idx: usize = 0;
        while (idx < _.len) {
            const n: usize = _.subparams[idx] as usize;
            if (n == 0) {
                idx += 1;
            } else {
                count += 1;
                idx += n;
            }
        }
        return count;
    }

    /// Format the parameters in Rust `Debug` style (`[1;38:5:196]`) into `out`.
    /// Returns the number of bytes written.
    pub fn formatDebug(out: []u8): usize {
        let w: usize = 0;
        if (w < out.len) {
            out[w] = 91; // '['
            w += 1;
        }
        let idx: usize = 0;
        let param_i: usize = 0;
        while (idx < _.len) {
            const n: usize = _.subparams[idx] as usize;
            const span: usize = if (n == 0) { 1 } else { n };
            if (param_i != 0 && w < out.len) {
                out[w] = 59; // ';'
                w += 1;
            }
            let sub_i: usize = 0;
            while (sub_i < span && idx + sub_i < _.len) {
                if (sub_i != 0 && w < out.len) {
                    out[w] = 58; // ':'
                    w += 1;
                }
                w += formatU16Into(_.params[idx + sub_i], out[w..out.len]);
                sub_i += 1;
            }
            idx += span;
            param_i += 1;
        }
        if (w < out.len) {
            out[w] = 93; // ']'
            w += 1;
        }
        return w;
    }
}

impl Default for Params {
    pub static fn default(): Params {
        return Params.init();
    }
}

/// A single parameter group (one or more subparameters) yielded by `ParamsIter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParamGroup {
    /// Subparameter values for this parameter group.
    pub values: [32]u16,
    /// Number of valid subparameters in `values`.
    pub len: usize,

    /// Return the slice of valid subparameter values.
    pub fn slice(): []const u16 {
        return _.values[0.._.len];
    }

    /// Return the first subparameter value, or `0` if empty.
    pub fn first(): u16 {
        if (_.len == 0) {
            return 0;
        }
        return _.values[0];
    }
}

/// Immutable subparameter iterator over a `Params` snapshot.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParamsIter {
    params: Params,
    index: usize,

    /// Create a new iterator positioned at index `0`.
    pub static fn new(params: Params): ParamsIter {
        return ParamsIter {
            params: params,
            index: 0,
        };
    }

    /// Yield the next parameter group (including all its subparameters), or `null` when exhausted.
    pub fn next(*_): ParamGroup? {
        if (_.index >= _.params.len) {
            return null;
        }
        const num_subparams: usize = _.params.subparams[_.index] as usize;
        const count: usize = if (num_subparams == 0) { 1 } else { num_subparams };
        let group = ParamGroup {
            values: [0; 32],
            len: 0,
        };
        let k: usize = 0;
        while (k < count && _.index + k < _.params.len) {
            group.values[k] = _.params.params[_.index + k];
            k += 1;
        }
        group.len = k;
        _.index += count;
        return group;
    }

    /// Return the remaining element count bounds (mirrors `Iterator::size_hint`).
    pub fn sizeHint(): SizeHint {
        const remaining: usize = _.params.len - _.index;
        return SizeHint {
            lower: remaining,
            upper: remaining,
        };
    }

    /// Rust-style alias for `sizeHint`.
    pub fn size_hint(): SizeHint {
        return _.sizeHint();
    }
}

// ============================================================================
// UTF-8 & ASCII Character Accumulators (`AsciiParser`, `Utf8Parser`, `DefaultCharAccumulator`)
// ============================================================================

/// Only allow parsing 7-bit ASCII characters.
///
/// Mirrors Rust `anstyle_parse::AsciiParser`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AsciiParser {
    _unused: u8,

    /// Construct a new `AsciiParser`.
    pub static fn init(): AsciiParser {
        return AsciiParser { _unused: 0 };
    }
}

impl Default for AsciiParser {
    pub static fn default(): AsciiParser {
        return AsciiParser.init();
    }
}

impl CharAccumulator for AsciiParser {
    pub fn add(*_, _byte: u8): u32? {
        return UTF8_REPLACEMENT_CHAR;
    }
}

/// Streaming RFC 3629 UTF-8 character accumulator.
///
/// Mirrors Rust `anstyle_parse::Utf8Parser` (wrapping `utf8parse::Parser`).
/// Decodes 1-, 2-, 3-, and 4-byte UTF-8 sequences byte-by-byte, rejecting
/// overlong encodings, UTF-16 surrogates (`U+D800..=U+DFFF`), and codepoints
/// above `U+10FFFF` by emitting `U+FFFD`.
@cfg(FEATURE_UTF8)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Utf8Parser {
    codepoint: u32,
    expected_cont: u8,
    min_codepoint: u32,

    /// Construct a new `Utf8Parser` in its initial ground state.
    pub static fn init(): Utf8Parser {
        return Utf8Parser {
            codepoint: 0,
            expected_cont: 0,
            min_codepoint: 0,
        };
    }

    /// Reset any in-progress multi-byte UTF-8 sequence.
    pub fn reset(*_) {
        _.codepoint = 0;
        _.expected_cont = 0;
        _.min_codepoint = 0;
    }

    /// Feed a single byte into the UTF-8 decoder.
    pub fn advanceByte(*_, byte: u8): u32? {
        if (_.expected_cont == 0) {
            if (byte < 0x80) {
                return byte as u32;
            } else if (byte >= 0xC2 && byte <= 0xDF) {
                _.codepoint = (byte & 0x1F) as u32;
                _.expected_cont = 1;
                _.min_codepoint = 0x80;
                return null;
            } else if (byte >= 0xE0 && byte <= 0xEF) {
                _.codepoint = (byte & 0x0F) as u32;
                _.expected_cont = 2;
                _.min_codepoint = 0x800;
                return null;
            } else if (byte >= 0xF0 && byte <= 0xF4) {
                _.codepoint = (byte & 0x07) as u32;
                _.expected_cont = 3;
                _.min_codepoint = 0x10000;
                return null;
            } else {
                _.reset();
                return UTF8_REPLACEMENT_CHAR;
            }
        }

        // Expecting a continuation byte 0x80..=0xBF
        if ((byte & 0xC0) != 0x80) {
            _.reset();
            return UTF8_REPLACEMENT_CHAR;
        }

        _.codepoint = (_.codepoint << 6) | ((byte & 0x3F) as u32);
        _.expected_cont -= 1;

        if (_.expected_cont > 0) {
            return null;
        }

        const cp: u32 = _.codepoint;
        const min_cp: u32 = _.min_codepoint;
        _.reset();

        // Reject overlong encodings, surrogates, and out-of-range scalar values
        if (cp < min_cp || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
            return UTF8_REPLACEMENT_CHAR;
        }
        return cp;
    }
}

@cfg(FEATURE_UTF8)
impl Default for Utf8Parser {
    pub static fn default(): Utf8Parser {
        return Utf8Parser.init();
    }
}

@cfg(FEATURE_UTF8)
impl CharAccumulator for Utf8Parser {
    pub fn add(*_, byte: u8): u32? {
        return _.advanceByte(byte);
    }
}

/// Most flexible `CharAccumulator` for `Parser` based on active compile-time features.
pub type DefaultCharAccumulator = Utf8Parser;

/// Returns `true` when UTF-8 decoding (`FEATURE_UTF8`) is enabled.
@cfg(FEATURE_UTF8)
pub fn hasUtf8Support(): bool {
    return true;
}

/// Returns `false` when built in ASCII-only mode (`not(FEATURE_UTF8)`).
@cfg(not(FEATURE_UTF8))
pub fn hasUtf8Support(): bool {
    return false;
}

// ============================================================================
// Built-in Performers (`Discard`, `Output`)
// ============================================================================

/// A no-op `Perform` implementation that discards all parsed events.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Discard {
    _unused: u8,

    /// Construct a new `Discard` performer.
    pub static fn init(): Discard {
        return Discard { _unused: 0 };
    }
}

impl Default for Discard {
    pub static fn default(): Discard {
        return Discard.init();
    }
}

impl Perform for Discard {
    pub fn print(*_, _c: u32) {}
    pub fn execute(*_, _byte: u8) {}
    pub fn hook(*_, _params: Params, _intermediates: []const u8, _ignore: bool, _action: u8) {}
    pub fn put(*_, _byte: u8) {}
    pub fn unhook(*_) {}
    pub fn oscDispatch(*_, _params: []const []const u8, _bell_terminated: bool) {}
    pub fn csiDispatch(*_, _params: Params, _intermediates: []const u8, _ignore: bool, _action: u8) {}
    pub fn escDispatch(*_, _intermediates: []const u8, _ignore: bool, _byte: u8) {}
}

/// A built-in `Perform` implementation that records event counts and last dispatched
/// sequence metadata into fixed stack storage without heap allocation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Output {
    /// Number of `print` callbacks received.
    pub print_count: usize,
    /// Number of `execute` callbacks received.
    pub execute_count: usize,
    /// Number of `hook` callbacks received.
    pub hook_count: usize,
    /// Number of `put` callbacks received.
    pub put_count: usize,
    /// Number of `unhook` callbacks received.
    pub unhook_count: usize,
    /// Number of `oscDispatch` callbacks received.
    pub osc_count: usize,
    /// Number of `csiDispatch` callbacks received.
    pub csi_count: usize,
    /// Number of `escDispatch` callbacks received.
    pub esc_count: usize,
    /// Last printed Unicode scalar value.
    pub last_char: u32,
    /// Last executed C0/C1 control byte.
    pub last_execute: u8,
    /// Last CSI final action byte.
    pub last_csi_action: u8,
    /// Last CSI `ignore` flag.
    pub last_csi_ignore: bool,
    /// Last CSI parameters snapshot.
    pub last_csi_params: Params,
    /// Last ESC final byte.
    pub last_esc_byte: u8,
    /// Last OSC bell-terminated flag.
    pub last_osc_bell: bool,
    /// Number of parameters in the last OSC dispatch.
    pub last_osc_param_count: usize,

    /// Construct a new zeroed `Output` performer.
    pub static fn init(): Output {
        return Output {
            print_count: 0,
            execute_count: 0,
            hook_count: 0,
            put_count: 0,
            unhook_count: 0,
            osc_count: 0,
            csi_count: 0,
            esc_count: 0,
            last_char: 0,
            last_execute: 0,
            last_csi_action: 0,
            last_csi_ignore: false,
            last_csi_params: Params.init(),
            last_esc_byte: 0,
            last_osc_bell: false,
            last_osc_param_count: 0,
        };
    }

    /// Return the total number of callbacks received across all action types.
    pub fn totalEvents(): usize {
        return _.print_count + _.execute_count + _.hook_count + _.put_count +
            _.unhook_count + _.osc_count + _.csi_count + _.esc_count;
    }
}

impl Default for Output {
    pub static fn default(): Output {
        return Output.init();
    }
}

impl Perform for Output {
    pub fn print(*_, c: u32) {
        _.print_count += 1;
        _.last_char = c;
    }

    pub fn execute(*_, byte: u8) {
        _.execute_count += 1;
        _.last_execute = byte;
    }

    pub fn hook(*_, _params: Params, _intermediates: []const u8, _ignore: bool, _action: u8) {
        _.hook_count += 1;
    }

    pub fn put(*_, _byte: u8) {
        _.put_count += 1;
    }

    pub fn unhook(*_) {
        _.unhook_count += 1;
    }

    pub fn oscDispatch(*_, params: []const []const u8, bell_terminated: bool) {
        _.osc_count += 1;
        _.last_osc_bell = bell_terminated;
        _.last_osc_param_count = params.len;
    }

    pub fn csiDispatch(*_, params: Params, _intermediates: []const u8, ignore: bool, action: u8) {
        _.csi_count += 1;
        _.last_csi_params = params;
        _.last_csi_ignore = ignore;
        _.last_csi_action = action;
    }

    pub fn escDispatch(*_, _intermediates: []const u8, _ignore: bool, byte: u8) {
        _.esc_count += 1;
        _.last_esc_byte = byte;
    }
}

// ============================================================================
// Core VTE State-Machine Parser (`Parser`)
// ============================================================================

/// Start/end byte index pair for a single OSC parameter inside `Parser.osc_raw`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OscParamRange {
    /// Inclusive start byte offset in `osc_raw`.
    pub start: usize,
    /// Exclusive end byte offset in `osc_raw`.
    pub end: usize,
}

/// Saturating `u16` multiplication by 10.
fn saturatingMul10U16(v: u16): u16 {
    const wide: u32 = (v as u32) * 10;
    if (wide > 65535) {
        return 65535;
    }
    return wide as u16;
}

/// Saturating `u16` addition.
fn saturatingAddU16(a: u16, b: u16): u16 {
    const wide: u32 = (a as u32) + (b as u32);
    if (wide > 65535) {
        return 65535;
    }
    return wide as u16;
}

/// Parser for the raw _VTE_ protocol which delegates actions to a `Perform` implementation.
///
/// Mirrors Rust `anstyle_parse::Parser<C = DefaultCharAccumulator>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Parser {
    state: State,
    intermediates_buf: [2]u8,
    intermediate_idx: usize,
    params_buf: Params,
    param: u16,
    osc_raw: [1024]u8,
    osc_raw_len: usize,
    osc_params: [16]OscParamRange,
    osc_num_params: usize,
    ignoring: bool,
    utf8_parser: DefaultCharAccumulator,

    /// Create a new `Parser` in `State.Ground`.
    pub static fn new(): Parser {
        return Parser {
            state: State.Ground,
            intermediates_buf: [0; 2],
            intermediate_idx: 0,
            params_buf: Params.init(),
            param: 0,
            osc_raw: [0; 1024],
            osc_raw_len: 0,
            osc_params: [OscParamRange { start: 0, end: 0 }; 16],
            osc_num_params: 0,
            ignoring: false,
            utf8_parser: DefaultCharAccumulator.init(),
        };
    }

    /// Return the current state of the parser state machine.
    pub fn currentState(): State {
        return _.state;
    }

    /// Return a copy of the currently accumulated CSI/DCS parameters.
    pub fn params(): Params {
        return _.params_buf;
    }

    /// Return the slice of currently collected intermediate bytes.
    pub fn intermediates(): []const u8 {
        return _.intermediates_buf[0.._.intermediate_idx];
    }

    /// Reset the parser back to `State.Ground` and clear all buffers.
    pub fn reset(*_) {
        _.state = State.Ground;
        _.intermediate_idx = 0;
        _.params_buf.clear();
        _.param = 0;
        _.osc_raw_len = 0;
        _.osc_num_params = 0;
        _.ignoring = false;
        _.utf8_parser = DefaultCharAccumulator.init();
    }

    /// Advance the parser state by a single byte.
    ///
    /// Requires a `Perform` implementation in case `byte` triggers an action.
    pub fn advance<P>(*_, performer: *P, byte: u8) {
        // UTF-8 characters are handled out-of-band.
        if (_.state == State.Utf8) {
            _.processUtf8(performer, byte);
            return;
        }

        const transition: StateAction = stateChange(_.state, byte);
        _.performStateChange(performer, transition.state, transition.action, byte);
    }

    /// Advance the parser over every byte in `bytes`.
    pub fn advanceSlice<P>(*_, performer: *P, bytes: []const u8) {
        let i: usize = 0;
        while (i < bytes.len) {
            _.advance(performer, bytes[i]);
            i += 1;
        }
    }

    /// Advance the parser over every byte in `input`.
    pub fn advanceStr<P>(*_, performer: *P, input: string) {
        let i: usize = 0;
        while (i < input.len) {
            _.advance(performer, input[i]);
            i += 1;
        }
    }

    fn processUtf8<P>(*_, performer: *P, byte: u8) {
        const decoded: u32? = _.utf8_parser.add(byte);
        if (decoded != null) {
            performer.*.print(decoded.?);
            _.state = State.Ground;
        }
    }

    fn performStateChange<P>(*_, performer: *P, next_state: State, action: Action, byte: u8) {
        if (next_state == State.Anywhere) {
            // Stay in current state and just run the action.
            _.performAction(performer, action, byte);
            return;
        }

        // Exit actions for the previous state
        if (_.state == State.DcsPassthrough) {
            _.performAction(performer, Action.Unhook, byte);
        } else if (_.state == State.OscString) {
            _.performAction(performer, Action.OscEnd, byte);
        }

        // Transition action
        if (action != Action.Nop) {
            _.performAction(performer, action, byte);
        }

        // Entry actions for the new state
        if (next_state == State.CsiEntry || next_state == State.DcsEntry || next_state == State.Escape) {
            _.performAction(performer, Action.Clear, byte);
        } else if (next_state == State.DcsPassthrough) {
            _.performAction(performer, Action.Hook, byte);
        } else if (next_state == State.OscString) {
            _.performAction(performer, Action.OscStart, byte);
        }

        // Assume the new state
        _.state = next_state;
    }

    /// Build parameter slices referencing `_.osc_raw` and invoke `performer.oscDispatch`.
    fn oscDispatch<P>(performer: *P, byte: u8) {
        let slices: [16][]const u8 = undefined;
        let i: usize = 0;
        while (i < _.osc_num_params && i < MAX_OSC_PARAMS) {
            const r: OscParamRange = _.osc_params[i];
            slices[i] = _.osc_raw[r.start..r.end];
            i += 1;
        }
        performer.*.oscDispatch(slices[0..i], byte == 0x07);
    }

    fn performAction<P>(*_, performer: *P, action: Action, byte: u8) {
        if (action == Action.Print) {
            performer.*.print(byte as u32);
        } else if (action == Action.Execute) {
            performer.*.execute(byte);
        } else if (action == Action.Hook) {
            if (_.params_buf.isFull()) {
                _.ignoring = true;
            } else {
                _.params_buf.push(_.param);
            }
            performer.*.hook(_.params_buf, _.intermediates(), _.ignoring, byte);
        } else if (action == Action.Put) {
            performer.*.put(byte);
        } else if (action == Action.OscStart) {
            _.osc_raw_len = 0;
            _.osc_num_params = 0;
        } else if (action == Action.OscPut) {
            if (_.osc_raw_len >= MAX_OSC_RAW) {
                return;
            }
            const idx: usize = _.osc_raw_len;
            if (byte == 59) { // ';'
                const param_idx: usize = _.osc_num_params;
                if (param_idx >= MAX_OSC_PARAMS) {
                    return;
                }
                if (param_idx == 0) {
                    _.osc_params[0] = OscParamRange { start: 0, end: idx };
                } else {
                    const prev: OscParamRange = _.osc_params[param_idx - 1];
                    _.osc_params[param_idx] = OscParamRange { start: prev.end, end: idx };
                }
                _.osc_num_params += 1;
            } else {
                _.osc_raw[_.osc_raw_len] = byte;
                _.osc_raw_len += 1;
            }
        } else if (action == Action.OscEnd) {
            const param_idx: usize = _.osc_num_params;
            const idx: usize = _.osc_raw_len;
            if (param_idx < MAX_OSC_PARAMS) {
                if (param_idx == 0) {
                    _.osc_params[0] = OscParamRange { start: 0, end: idx };
                } else {
                    const prev: OscParamRange = _.osc_params[param_idx - 1];
                    _.osc_params[param_idx] = OscParamRange { start: prev.end, end: idx };
                }
                _.osc_num_params += 1;
            }
            _.oscDispatch(performer, byte);
        } else if (action == Action.Unhook) {
            performer.*.unhook();
        } else if (action == Action.CsiDispatch) {
            if (_.params_buf.isFull()) {
                _.ignoring = true;
            } else {
                _.params_buf.push(_.param);
            }
            performer.*.csiDispatch(_.params_buf, _.intermediates(), _.ignoring, byte);
        } else if (action == Action.EscDispatch) {
            performer.*.escDispatch(_.intermediates(), _.ignoring, byte);
        } else if (action == Action.Collect) {
            if (_.intermediate_idx == MAX_INTERMEDIATES) {
                _.ignoring = true;
            } else {
                _.intermediates_buf[_.intermediate_idx] = byte;
                _.intermediate_idx += 1;
            }
        } else if (action == Action.Param) {
            if (_.params_buf.isFull()) {
                _.ignoring = true;
                return;
            }
            if (byte == 59) { // ';'
                _.params_buf.push(_.param);
                _.param = 0;
            } else if (byte == 58) { // ':'
                _.params_buf.extend(_.param);
                _.param = 0;
            } else {
                // Continue collecting ASCII digit bytes into param with saturating arithmetic
                _.param = saturatingMul10U16(_.param);
                _.param = saturatingAddU16(_.param, (byte - 48) as u16);
            }
        } else if (action == Action.Clear) {
            // Reset everything on ESC/CSI/DCS entry
            _.intermediate_idx = 0;
            _.ignoring = false;
            _.param = 0;
            _.params_buf.clear();
        } else if (action == Action.BeginUtf8) {
            _.processUtf8(performer, byte);
        }
    }
}

impl Default for Parser {
    pub static fn default(): Parser {
        return Parser.new();
    }
}
