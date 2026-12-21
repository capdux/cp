// Source: crates.io/vtparse@0.7.0 (https://github.com/wezterm/wezterm, MIT) | Upstream LOC: 1144 -> CP LOC: 1054 (92.1%)
// DEC ANSI / ECMA-48 virtual terminal escape sequence parser state machine,
// modified to support UTF-8 (reusing CP's `utf8parse` package) and APC sequences.
//
// Broadly categorizes ANSI/ECMA-48 escape sequences commonly used in terminal emulators
// (printable chars, C0/C1 controls, ESC, CSI with colon subparameters, DCS hook/put/unhook,
// OSC semicolon-delimited strings, and APC payloads) via a `VTActor` callback receiver
// or the built-in `CollectingVTActor`.

const std = @import("std");
import {
    Parser as Utf8Parser,
    Receiver as Utf8Receiver,
} from "../../utf8parse/src/index.cp";
import { VTParseAction, VTParseState } from "./enums.cp";
import { TRANSITIONS, ENTRY, EXIT } from "./transitions.cp";

pub const enums = @import("./enums.cp");
pub const transitions = @import("./transitions.cp");
pub const Action = VTParseAction;
pub const State = VTParseState;
pub { VTParseAction, VTParseState, TRANSITIONS, ENTRY, EXIT };

const MAX_INTERMEDIATES: usize = 2;
const MAX_OSC: usize = 64;
const MAX_PARAMS: usize = 32;

/// Decoded transition `(action, state)` looked up from `TRANSITIONS`.
pub struct LookupResult {
    action: VTParseAction,
    state: VTParseState,
}

/// Looks up the `(VTParseAction, VTParseState)` transition for `(state, byte)`.
pub fn lookup(state: VTParseState, b: u8): LookupResult {
    const v = TRANSITIONS[@intFromEnum(state)][b];
    return LookupResult {
        action: VTParseAction.fromU16(v >> 8),
        state: VTParseState.fromU16(v & 0xff),
    };
}

/// Looks up the entry `VTParseAction` for `state`.
pub fn lookupEntry(state: VTParseState): VTParseAction {
    return ENTRY[@intFromEnum(state)];
}

/// Looks up the exit `VTParseAction` for `state`.
pub fn lookupExit(state: VTParseState): VTParseAction {
    return EXIT[@intFromEnum(state)];
}

/// Represents a parameter token in a CSI escape sequence.
///
/// CSI sequences take the form `CSI P ... P I ... I F`:
///   - `integer(i64)`: a decimal integer parameter value (e.g., `3` in `CSI 3;4 m`).
///   - `p(u8)`: a separator or private parameter byte in `0x30..0x3f` (e.g., `;`, `:`, `?`).
pub const CsiParam = union(enum) {
    integer: i64,
    p: u8,

    /// Default parameter value (`integer(0)`).
    pub const DEFAULT: CsiParam = .{ .integer = 0 };

    /// Returns the integer value if this parameter is `.integer`, otherwise `null`.
    pub fn asInteger(): i64? {
        return switch (_) {
            .integer => |i| i,
            .p => null,
        };
    }

    /// Exact equality comparison between two `CsiParam` values.
    pub fn eql(other: CsiParam): bool {
        return switch (_) {
            .integer => |a| switch (other) {
                .integer => |b| a == b,
                .p => false,
            },
            .p => |a| switch (other) {
                .p => |b| a == b,
                .integer => false,
            },
        };
    }

    /// Formats the parameter into `writer` (matching `Display` impl).
    pub fn format(writer: anytype): !void {
        switch (_) {
            .integer => |v| try writer.print("{d}", .{ v }),
            .p => |b| try writer.writeByte(b),
        }
    }
};

/// Captured DCS hook event payload for `VTAction`.
pub struct DcsHookData {
    params: []i64,
    intermediates: []u8,
    ignored_excess_intermediates: bool,
    byte: u8,
}

/// Captured ESC dispatch event payload for `VTAction`.
pub struct EscDispatchData {
    params: []i64,
    intermediates: []u8,
    ignored_excess_intermediates: bool,
    byte: u8,
}

/// Captured CSI dispatch event payload for `VTAction`.
pub struct CsiDispatchData {
    params: []CsiParam,
    parameters_truncated: bool,
    byte: u8,
}

/// Owned representation of a parsed terminal action emitted by `CollectingVTActor`.
pub const VTAction = union(enum) {
    print: u32,
    execute_c0_or_c1: u8,
    dcs_hook: DcsHookData,
    dcs_put: u8,
    dcs_unhook: void,
    esc_dispatch: EscDispatchData,
    csi_dispatch: CsiDispatchData,
    osc_dispatch: [][]u8,
    apc_dispatch: []u8,

    /// Frees any heap memory owned by this `VTAction`.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .dcs_hook => |d| {
                unsafe { allocator.free(d.params); }
                unsafe { allocator.free(d.intermediates); }
            },
            .esc_dispatch => |d| {
                unsafe { allocator.free(d.params); }
                unsafe { allocator.free(d.intermediates); }
            },
            .csi_dispatch => |d| {
                unsafe { allocator.free(d.params); }
            },
            .osc_dispatch => |items| {
                for (item of items) {
                    unsafe { allocator.free(item); }
                }
                unsafe { allocator.free(items); }
            },
            .apc_dispatch => |data| {
                unsafe { allocator.free(data); }
            },
            .print, .execute_c0_or_c1, .dcs_put, .dcs_unhook => {},
        }
    }
};

/// `VTActor` implementation that captures all parsed events into an owned `std.ArrayList(VTAction)`.
pub struct CollectingVTActor {
    allocator: std.mem.Allocator,
    actions: std.ArrayList(VTAction),

    /// Creates a new `CollectingVTActor` backed by `allocator`.
    pub static fn init(allocator: std.mem.Allocator): CollectingVTActor {
        return CollectingVTActor {
            allocator: allocator,
            actions: .empty,
        };
    }

    /// Releases all captured actions and the backing list.
    pub fn deinit(*_) {
        for (i of 0.._.actions.items.len) {
            _.actions.items[i].deinit(_.allocator);
        }
        _.actions.deinit(_.allocator);
    }

    /// Clears all captured actions while retaining backing capacity.
    pub fn clear(*_) {
        for (i of 0.._.actions.items.len) {
            _.actions.items[i].deinit(_.allocator);
        }
        _.actions.clearRetainingCapacity();
    }

    /// Returns a read-only slice of all captured `VTAction` events.
    pub fn items(): []const VTAction {
        return _.actions.items;
    }

    /// Returns the number of captured events.
    pub fn len(): usize {
        return _.actions.items.len;
    }

    /// Records a printable Unicode scalar value (`print`).
    pub fn print(*_, c: u32) {
        _.actions.append(_.allocator, .{ .print = c }) catch @panic("vtparse: OOM");
    }

    /// Records a C0 or C1 control function (`execute_c0_or_c1`).
    pub fn executeC0OrC1(*_, control: u8) {
        _.actions.append(_.allocator, .{ .execute_c0_or_c1 = control }) catch @panic("vtparse: OOM");
    }

    /// Records a DCS hook event (`dcs_hook`).
    pub fn dcsHook(
        *_,
        byte: u8,
        params: []const i64,
        intermediates: []const u8,
        ignored_excess_intermediates: bool,
    ) {
        const p_copy = unsafe { _.allocator.dupe(i64, params) } catch @panic("vtparse: OOM");
        const i_copy = unsafe { _.allocator.dupe(u8, intermediates) } catch @panic("vtparse: OOM");
        _.actions.append(_.allocator, .{
            .dcs_hook = DcsHookData {
                params: p_copy,
                intermediates: i_copy,
                ignored_excess_intermediates: ignored_excess_intermediates,
                byte: byte,
            },
        }) catch @panic("vtparse: OOM");
    }

    /// Records a DCS data byte (`dcs_put`).
    pub fn dcsPut(*_, byte: u8) {
        _.actions.append(_.allocator, .{ .dcs_put = byte }) catch @panic("vtparse: OOM");
    }

    /// Records DCS termination (`dcs_unhook`).
    pub fn dcsUnhook(*_) {
        _.actions.append(_.allocator, .dcs_unhook) catch @panic("vtparse: OOM");
    }

    /// Records an ESC dispatch event (`esc_dispatch`).
    pub fn escDispatch(
        *_,
        params: []const i64,
        intermediates: []const u8,
        ignored_excess_intermediates: bool,
        byte: u8,
    ) {
        const p_copy = unsafe { _.allocator.dupe(i64, params) } catch @panic("vtparse: OOM");
        const i_copy = unsafe { _.allocator.dupe(u8, intermediates) } catch @panic("vtparse: OOM");
        _.actions.append(_.allocator, .{
            .esc_dispatch = EscDispatchData {
                params: p_copy,
                intermediates: i_copy,
                ignored_excess_intermediates: ignored_excess_intermediates,
                byte: byte,
            },
        }) catch @panic("vtparse: OOM");
    }

    /// Records a CSI dispatch event (`csi_dispatch`).
    pub fn csiDispatch(*_, params: []const CsiParam, parameters_truncated: bool, byte: u8) {
        const p_copy = unsafe { _.allocator.dupe(CsiParam, params) } catch @panic("vtparse: OOM");
        _.actions.append(_.allocator, .{
            .csi_dispatch = CsiDispatchData {
                params: p_copy,
                parameters_truncated: parameters_truncated,
                byte: byte,
            },
        }) catch @panic("vtparse: OOM");
    }

    /// Records an OSC dispatch event (`osc_dispatch`).
    pub fn oscDispatch(*_, params: []const []const u8) {
        let list = unsafe { _.allocator.alloc([]u8, params.len) } catch @panic("vtparse: OOM");
        for (i of 0..params.len) {
            list[i] = unsafe { _.allocator.dupe(u8, params[i]) } catch @panic("vtparse: OOM");
        }
        _.actions.append(_.allocator, .{ .osc_dispatch = list }) catch @panic("vtparse: OOM");
    }

    /// Records an APC dispatch event (`apc_dispatch`).
    pub fn apcDispatch(*_, data: []const u8) {
        const copy = unsafe { _.allocator.dupe(u8, data) } catch @panic("vtparse: OOM");
        _.actions.append(_.allocator, .{ .apc_dispatch = copy }) catch @panic("vtparse: OOM");
    }
}

/// Internal accumulator for OSC (Operating System Command) semicolon-delimited parameter strings.
struct OscState {
    buffer: std.ArrayList(u8),
    param_indices: [MAX_OSC]usize,
    num_params: usize,
    full: bool,

    static fn init(): OscState {
        return OscState {
            buffer: .empty,
            param_indices: std.mem.zeroes([MAX_OSC]usize),
            num_params: 0,
            full: false,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.buffer.deinit(allocator);
    }

    fn reset(*_) {
        _.buffer.clearRetainingCapacity();
        _.num_params = 0;
        _.full = false;
    }

    fn put(*_, allocator: std.mem.Allocator, param: u32) {
        if (param == ';') {
            if (_.num_params == MAX_OSC) {
                _.full = true;
            } else {
                const idx = if (_.num_params > 0) _.num_params - 1 else 0;
                _.param_indices[idx] = _.buffer.items.len;
                _.num_params += 1;
            }
        } else if (!_.full) {
            let buf: [4]u8 = std.mem.zeroes([4]u8);
            const cp: u21 = if (param <= 0x10FFFF) @intCast(param) else 0xFFFD;
            const n = std.unicode.utf8Encode(cp, &buf) catch blk: {
                buf[0] = 0xEF;
                buf[1] = 0xBF;
                buf[2] = 0xBD;
                break :blk 3;
            };
            _.buffer.appendSlice(allocator, buf[0..n]) catch @panic("vtparse: OOM");
            if (_.num_params == 0) {
                _.num_params = 1;
            }
        }
    }
}

/// Internal `utf8parse.Receiver` bridging single-codepoint decoding inside `VTParser.nextUtf8`.
struct Utf8Decoder {
    decoded: u32?,

    static fn init(): Utf8Decoder {
        return Utf8Decoder { decoded: null };
    }
}

impl Utf8Receiver for Utf8Decoder {
    pub fn codepoint(*_, c: u32) {
        _.decoded = c;
    }

    pub fn invalidSequence(*_) {
        _.decoded = 0xFFFD;
    }
}

/// The DEC ANSI / ECMA-48 virtual terminal parser state machine.
///
/// Feeds raw terminal bytes through the state transition tables and invokes callbacks on any
/// actor object implementing:
///   - `print(c: u32)`
///   - `executeC0OrC1(control: u8)`
///   - `dcsHook(mode: u8, params: []const i64, intermediates: []const u8, ignored_excess_intermediates: bool)`
///   - `dcsPut(byte: u8)`
///   - `dcsUnhook()`
///   - `escDispatch(params: []const i64, intermediates: []const u8, ignored_excess_intermediates: bool, byte: u8)`
///   - `csiDispatch(params: []const CsiParam, parameters_truncated: bool, byte: u8)`
///   - `oscDispatch(params: []const []const u8)`
///   - `apcDispatch(data: []const u8)`
pub struct VTParser {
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

    /// Creates a new `VTParser` in `State.ground` backed by `allocator`.
    pub static fn init(allocator: std.mem.Allocator): VTParser {
        let default_params: [MAX_PARAMS]CsiParam = undefined;
        for (i of 0..MAX_PARAMS) {
            default_params[i] = CsiParam.DEFAULT;
        }
        return VTParser {
            allocator: allocator,
            state: .ground,
            intermediates: [0, 0],
            num_intermediates: 0,
            ignored_excess_intermediates: false,
            osc: OscState.init(),
            params: default_params,
            num_params: 0,
            current_param: null,
            params_full: false,
            apc_data: .empty,
            utf8_parser: Utf8Parser.new(),
            utf8_return_state: .ground,
        };
    }

    /// Releases internal OSC and APC buffers owned by this parser.
    pub fn deinit(*_) {
        _.osc.deinit(_.allocator);
        _.apc_data.deinit(_.allocator);
    }

    /// Returns true if the state machine is in `State.ground` (no pending escape sequence).
    pub fn isGround(): bool {
        return _.state == .ground;
    }

    /// Returns the current parser state.
    pub fn currentState(): VTParseState {
        return _.state;
    }

    /// Extracts integer parameters from `_.params` for DCS and ESC dispatch callbacks.
    fn asIntegerParams(): [MAX_PARAMS]i64 {
        let res: [MAX_PARAMS]i64 = std.mem.zeroes([MAX_PARAMS]i64);
        let idx: usize = 0;
        for (i of 0.._.num_params) {
            switch (_.params[i]) {
                .integer => |val| {
                    if (idx < MAX_PARAMS) {
                        res[idx] = val;
                    }
                },
                .p => |b| {
                    if (b == ';') {
                        idx += 1;
                    }
                },
            }
        }
        return res;
    }

    /// Flushes `_.current_param` into `_.params` if present and space remains.
    fn finishParam(*_) {
        if (val := _.current_param) {
            _.current_param = null;
            if (_.num_params < MAX_PARAMS) {
                _.params[_.num_params] = val;
                _.num_params += 1;
            }
        }
    }

    /// Promotes early intermediates (such as `?` in DECSET) to `CsiParam.p` entries.
    fn promoteIntermediatesToParams(*_) {
        if (_.num_intermediates > 0) {
            for (i of 0.._.num_intermediates) {
                if (_.num_params >= MAX_PARAMS) {
                    _.ignored_excess_intermediates = true;
                    break;
                }
                _.params[_.num_params] = .{ .p = _.intermediates[i] };
                _.num_params += 1;
            }
            _.num_intermediates = 0;
        }
    }

    /// Executes a single state machine `act` with byte `param` against `actor`.
    fn performAction(*_, act: VTParseAction, param: u8, actor: anytype) {
        switch (act) {
            .none, .ignore => {},
            .print => actor.print(@as(u32, param)),
            .execute => actor.executeC0OrC1(param),
            .clear => {
                _.num_intermediates = 0;
                _.ignored_excess_intermediates = false;
                _.osc.reset();
                _.num_params = 0;
                _.params_full = false;
                _.current_param = null;
                _.apc_data.clearRetainingCapacity();
            },
            .collect => {
                if (_.num_intermediates < MAX_INTERMEDIATES) {
                    _.intermediates[_.num_intermediates] = param;
                    _.num_intermediates += 1;
                } else {
                    _.ignored_excess_intermediates = true;
                }
            },
            .param => {
                if (_.params_full) return;

                _.promoteIntermediatesToParams();

                if (param >= '0' && param <= '9') {
                    const digit: i64 = @intCast(param - '0');
                    if (cur := _.current_param) {
                        switch (cur) {
                            .integer => |i| {
                                const mul = std.math.mul(i64, i, 10) catch std.math.maxInt(i64);
                                const added = std.math.add(i64, mul, digit) catch std.math.maxInt(i64);
                                _.current_param = .{ .integer = added };
                            },
                            .p => unreachable,
                        }
                    } else {
                        _.current_param = .{ .integer = digit };
                    }
                } else {
                    _.finishParam();
                    if (_.num_params + 1 > MAX_PARAMS) {
                        _.params_full = true;
                    } else {
                        _.params[_.num_params] = .{ .p = param };
                        _.num_params += 1;
                    }
                }
            },
            .hook => {
                _.finishParam();
                const int_params = _.asIntegerParams();
                actor.dcsHook(
                    param,
                    int_params[0.._.num_params],
                    _.intermediates[0.._.num_intermediates],
                    _.ignored_excess_intermediates,
                );
            },
            .put => actor.dcsPut(param),
            .esc_dispatch => {
                _.finishParam();
                const int_params = _.asIntegerParams();
                actor.escDispatch(
                    int_params[0.._.num_params],
                    _.intermediates[0.._.num_intermediates],
                    _.ignored_excess_intermediates,
                    param,
                );
            },
            .csi_dispatch => {
                _.finishParam();
                _.promoteIntermediatesToParams();
                actor.csiDispatch(
                    _.params[0.._.num_params],
                    _.ignored_excess_intermediates,
                    param,
                );
            },
            .unhook => actor.dcsUnhook(),
            .osc_start => {
                _.osc.reset();
            },
            .osc_put => {
                _.osc.put(_.allocator, @as(u32, param));
            },
            .osc_end => {
                if (_.osc.num_params == 0) {
                    const empty_arr: [1][]const u8 = .{ "" };
                    actor.oscDispatch(empty_arr[0..0]);
                } else {
                    let slices: [MAX_OSC][]const u8 = undefined;
                    let offset: usize = 0;
                    let remaining: []const u8 = _.osc.buffer.items;
                    const limit = @min(_.osc.num_params, MAX_OSC);
                    if (limit > 1) {
                        for (i of 0..(limit - 1)) {
                            const split_pos = _.osc.param_indices[i] - offset;
                            slices[i] = remaining[0..split_pos];
                            remaining = remaining[split_pos..];
                            offset = _.osc.param_indices[i];
                        }
                    }
                    slices[limit - 1] = remaining;
                    actor.oscDispatch(slices[0..limit]);
                }
            },
            .apc_start => {
                _.apc_data.clearRetainingCapacity();
            },
            .apc_put => {
                _.apc_data.append(_.allocator, param) catch @panic("vtparse: OOM");
            },
            .apc_end => {
                actor.apcDispatch(_.apc_data.items);
                _.apc_data.clearRetainingCapacity();
            },
            .utf8 => _.nextUtf8(actor, param),
        }
    }

    /// Advances the embedded UTF-8 multibyte decoder by one byte.
    ///
    /// Invalid sequences emit `U+FFFD`. Decoded codepoints in `0x80..0x9F` (UTF-8 encoded C1
    /// control codes) are checked for state transitions just like raw 8-bit C1 controls.
    fn nextUtf8(*_, actor: anytype, byte: u8) {
        let decoder = Utf8Decoder.init();
        _.utf8_parser.advance(&decoder, byte);

        if (c := decoder.decoded) {
            // Handle C1 controls encoded as UTF-8 sequences rather than raw 8-bit bytes.
            if (c <= 0xff) {
                const b: u8 = @intCast(c & 0xff);
                const tr = lookup(_.utf8_return_state, b);
                if (tr.action == .execute || (tr.state != _.utf8_return_state && tr.state != .utf8_sequence)) {
                    _.performAction(lookupExit(_.utf8_return_state), 0, actor);
                    _.performAction(tr.action, b, actor);
                    _.performAction(lookupEntry(tr.state), 0, actor);
                    _.utf8_return_state = _.state;
                    _.state = tr.state;
                    return;
                }
            }

            switch (_.utf8_return_state) {
                .ground => actor.print(c),
                .osc_string => _.osc.put(_.allocator, c),
                else => unreachable,
            }
            _.state = _.utf8_return_state;
        }
    }

    /// Parses a single byte, invoking zero or more callbacks on `actor`.
    pub fn parseByte(*_, byte: u8, actor: anytype) {
        if (_.state == .utf8_sequence) {
            _.nextUtf8(actor, byte);
            return;
        }

        const tr = lookup(_.state, byte);
        if (tr.state != _.state) {
            if (tr.state != .utf8_sequence) {
                _.performAction(lookupExit(_.state), 0, actor);
            }
            _.performAction(tr.action, byte, actor);
            _.performAction(lookupEntry(tr.state), byte, actor);
            _.utf8_return_state = _.state;
            _.state = tr.state;
        } else {
            _.performAction(tr.action, byte, actor);
        }
    }

    /// Parses a byte slice sequentially, invoking callbacks on `actor`.
    pub fn parse(*_, bytes: []const u8, actor: anytype) {
        for (b of bytes) {
            _.parseByte(b, actor);
        }
    }
}
