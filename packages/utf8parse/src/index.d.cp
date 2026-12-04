// Type definitions for CP

export fn hasNightlyBenchSupport(): bool;
export fn hasNightlyBenchSupport(): bool;
export enum Action {
    InvalidSequence = 0,
    EmitByte = 1,
    SetByte1 = 2,
    SetByte2 = 3,
    SetByte2Top = 4,
    SetByte3 = 5,
    SetByte3Top = 6,
    SetByte4 = 7
}

export enum State {
    Ground = 0,
    Tail3 = 1,
    Tail2 = 2,
    Tail1 = 3,
    U3_2_e0 = 4,
    U3_2_ed = 5,
    Utf8_4_3_f0 = 6,
    Utf8_4_3_f4 = 7
}

export class StateTransition {
    state: State,
    action: Action,
}

export fn advanceState(state: State, byte: u8): StateTransition;
export trait Default {
    fn default(): Self;
}

export trait Receiver {
    fn codepoint(_: auto, c: u32);
    fn invalidSequence(_: auto);
}

export class Parser {
    point: u32,
    state: State,
    fn new(): Parser;
    fn currentState(): State;
    fn advance(_: auto, receiver: &mut R, byte: u8);
    fn performAction(_: auto, receiver: &mut R, byte: u8, action: Action);
}

export class DiscardReceiver {
    _unused: u8,
    fn new(): DiscardReceiver;
}

export class CountReceiver {
    codepoints: usize,
    invalid_count: usize,
    last_codepoint: u32,
    fn new(): CountReceiver;
}

export class Utf8Error {
    valid_up_to: usize,
    error_len: u8,
}

export class Utf8CheckResult {
    valid: bool,
    valid_up_to: usize,
    error_len: u8,
    codepoint_count: usize,
}

export class StepResult {
    valid: bool,
    step_len: usize,
    error_len: u8,
}

export fn isCont(b: u8): bool;
export fn checkSeqAt(data: string, pos: usize): StepResult;
export fn isAscii(data: string): bool;
export fn validateUtf8(data: string): Utf8CheckResult;
export fn isValidUtf8(data: string): bool;
export fn appendByte(out: []u8, pos: usize, c: u8): usize;
export fn toLossyUtf8(data: string, out: []u8): string;
export fn utf16Len(data: string): usize;
