// Type definitions for CP

export fn ansiBuildClassLut(): [256]u8;
export fn ansiFindEsc(input: string, start: usize): usize;
export fn ansiFindOscDelim(input: string, start: usize): usize;
export class AnsiToken {
    kind: u8,
    start: usize,
    len: usize,
    final_byte: u8,
}

export class SgrParams {
    params: [16]u16,
    count: usize,
    valid: bool,
}

export fn nextToken(input: string, pos: usize): AnsiToken;
export fn tokenizeAnsi(input: string, out: []AnsiToken): usize;
export fn parseCsiParams(csi_seq: string): SgrParams;
export fn stripAnsiToBuf(input: string, out: []u8): usize;
export fn hasAnsi(input: string): bool;
export fn visibleByteLen(input: string): usize;
export trait Default {
    fn default(): Self;
}

export trait CharAccumulator {
    fn add(_: auto, byte: u8): u32?;
}

export trait Perform {
    fn print(_: auto, c: u32);
    fn execute(_: auto, byte: u8);
    fn hook(_: auto, params: Params, intermediates: &[]u8, ignore: bool, action: u8);
    fn put(_: auto, byte: u8);
    fn unhook(_: auto);
    fn oscDispatch(_: auto, params: &[]&[]u8, bell_terminated: bool);
    fn csiDispatch(_: auto, params: Params, intermediates: &[]u8, ignore: bool, action: u8);
    fn escDispatch(_: auto, intermediates: &[]u8, ignore: bool, byte: u8);
}

export enum State {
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
    Utf8 = 15
}

export enum Action {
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
    BeginUtf8 = 15
}

export class StateAction {
    state: State,
    action: Action,
}

export fn pack(state: State, action: Action): u8;
export fn unpack(delta: u8): StateAction;
export fn fillRange(row: &mut [256]u8, lo: usize, hi: usize, state: State, action: Action);
export fn buildStateChangesTable(): [16][256]u8;
export fn stateChangeRaw(state: State, byte: u8): u8;
export fn stateChange(state: State, byte: u8): StateAction;
export fn state_change(state: State, byte: u8): StateAction;
export class SizeHint {
    lower: usize,
    upper: usize?,
}

export fn formatU16Into(val: u16, out: []u8): usize;
export class Params {
    subparams: [32]u8,
    params: [32]u16,
    current_subparams: u8,
    len: usize,
    fn init(): Params;
    fn length(): usize;
    fn isEmpty(): bool;
    fn is_empty(): bool;
    fn iter(): ParamsIter;
    fn isFull(): bool;
    fn is_full(): bool;
    fn clear(_: auto);
    fn push(_: auto, item: u16);
    fn extend(_: auto, item: u16);
    fn paramCount(): usize;
    fn formatDebug(out: []u8): usize;
}

export class ParamGroup {
    values: [32]u16,
    len: usize,
    fn slice(): &[]u16;
    fn first(): u16;
}

export class ParamsIter {
    params: Params,
    index: usize,
    fn new(params: Params): ParamsIter;
    fn next(_: auto): ParamGroup?;
    fn sizeHint(): SizeHint;
    fn size_hint(): SizeHint;
}

export class AsciiParser {
    _unused: u8,
    fn init(): AsciiParser;
}

export class Utf8Parser {
    codepoint: u32,
    expected_cont: u8,
    min_codepoint: u32,
    fn init(): Utf8Parser;
    fn reset(_: auto);
    fn advanceByte(_: auto, byte: u8): u32?;
}

export fn hasUtf8Support(): bool;
export fn hasUtf8Support(): bool;
export class Discard {
    _unused: u8,
    fn init(): Discard;
}

export class Output {
    print_count: usize,
    execute_count: usize,
    hook_count: usize,
    put_count: usize,
    unhook_count: usize,
    osc_count: usize,
    csi_count: usize,
    esc_count: usize,
    last_char: u32,
    last_execute: u8,
    last_csi_action: u8,
    last_csi_ignore: bool,
    last_csi_params: Params,
    last_esc_byte: u8,
    last_osc_bell: bool,
    last_osc_param_count: usize,
    fn init(): Output;
    fn totalEvents(): usize;
}

export class OscParamRange {
    start: usize,
    end: usize,
}

export fn saturatingMul10U16(v: u16): u16;
export fn saturatingAddU16(a: u16, b: u16): u16;
export class Parser {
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
    fn new(): Parser;
    fn currentState(): State;
    fn params(): Params;
    fn intermediates(): &[]u8;
    fn reset(_: auto);
    fn advance(_: auto, performer: &mut P, byte: u8);
    fn advanceSlice(_: auto, performer: &mut P, bytes: &[]u8);
    fn advanceStr(_: auto, performer: &mut P, input: string);
    fn processUtf8(_: auto, performer: &mut P, byte: u8);
    fn performStateChange(_: auto, performer: &mut P, next_state: State, action: Action, byte: u8);
    fn oscDispatch(performer: &mut P, byte: u8);
    fn performAction(_: auto, performer: &mut P, action: Action, byte: u8);
}

