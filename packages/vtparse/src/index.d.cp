// Type definitions for CP

import { Parser as Utf8Parser, Receiver as Utf8Receiver } from "../../utf8parse/src/index.cp";
import { VTParseAction, VTParseState } from "./enums.cp";
import { TRANSITIONS, ENTRY, EXIT } from "./transitions.cp";
export class LookupResult {
    action: VTParseAction,
    state: VTParseState,
}

export fn lookup(state: VTParseState, b: u8): LookupResult;
export fn lookupEntry(state: VTParseState): VTParseAction;
export fn lookupExit(state: VTParseState): VTParseAction;
export class DcsHookData {
    params: []i64,
    intermediates: []u8,
    ignored_excess_intermediates: bool,
    byte: u8,
}

export class EscDispatchData {
    params: []i64,
    intermediates: []u8,
    ignored_excess_intermediates: bool,
    byte: u8,
}

export class CsiDispatchData {
    params: []CsiParam,
    parameters_truncated: bool,
    byte: u8,
}

export class CollectingVTActor {
    allocator: std.mem.Allocator,
    actions: std.ArrayList(VTAction),
    fn init(allocator: std.mem.Allocator): CollectingVTActor;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn items(): &[]VTAction;
    fn len(): usize;
    fn print(_: auto, c: u32);
    fn executeC0OrC1(_: auto, control: u8);
    fn dcsHook(_: auto, byte: u8, params: &[]i64, intermediates: &[]u8, ignored_excess_intermediates: bool);
    fn dcsPut(_: auto, byte: u8);
    fn dcsUnhook(_: auto);
    fn escDispatch(_: auto, params: &[]i64, intermediates: &[]u8, ignored_excess_intermediates: bool, byte: u8);
    fn csiDispatch(_: auto, params: &[]CsiParam, parameters_truncated: bool, byte: u8);
    fn oscDispatch(_: auto, params: &[]&[]u8);
    fn apcDispatch(_: auto, data: &[]u8);
}

export class OscState {
    buffer: std.ArrayList(u8),
    param_indices: [MAX_OSC]usize,
    num_params: usize,
    full: bool,
    fn init(): OscState;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn reset(_: auto);
    fn put(_: auto, allocator: std.mem.Allocator, param: u32);
}

export class Utf8Decoder {
    decoded: u32?,
    fn init(): Utf8Decoder;
}

export class VTParser {
    allocator: std.mem.Allocator,
    state: VTParseState,
    intermediates: [MAX_INTERMEDIATES]u8,
    num_intermediates: usize,
    ignored_excess_intermediates: bool,
    osc: OscState,
    params: [MAX_PARAMS]CsiParam,
    num_params: usize,
    current_param: CsiParam?,
    params_full: bool,
    apc_data: std.ArrayList(u8),
    utf8_parser: Utf8Parser,
    utf8_return_state: VTParseState,
    fn init(allocator: std.mem.Allocator): VTParser;
    fn deinit(_: auto);
    fn isGround(): bool;
    fn currentState(): VTParseState;
    fn asIntegerParams(): [MAX_PARAMS]i64;
    fn finishParam(_: auto);
    fn promoteIntermediatesToParams(_: auto);
    fn performAction(_: auto, act: VTParseAction, param: u8, actor: auto);
    fn nextUtf8(_: auto, actor: auto, byte: u8);
    fn parseByte(_: auto, byte: u8, actor: auto);
    fn parse(_: auto, bytes: &[]u8, actor: auto);
}

