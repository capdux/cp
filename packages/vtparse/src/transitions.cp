// Builds the compile-time transition, entry, and exit tables for the DEC ANSI parser
// state machine (https://vt100.net/emu/dec_ansi_parser), extended for UTF-8 and APC.

import { VTParseAction, VTParseState } from "./enums.cp";

/// Packs a `(VTParseAction, VTParseState)` pair into a single `u16` table entry:
/// high byte = `VTParseAction`, low byte = `VTParseState`.
fn pack(action: VTParseAction, state: VTParseState): u16 {
    return (@as(u16, @intFromEnum(action)) << 8) | @as(u16, @intFromEnum(state));
}

/// Applies `func` across all 256 possible `u8` byte values at compile time.
fn buildTable(comptime func: fn (u8) u16): [256]u16 {
    @setEvalBranchQuota(100000);
    let arr: [256]u16 = undefined;
    for (i of 0..256) {
        arr[i] = func(@as(u8, @intCast(i)));
    }
    return arr;
}

/// Global "anywhere" transitions that override the current state, falling back to `(none, state)`.
fn anywhereOr(i: u8, state: VTParseState): u16 {
    return switch (i) {
        0x18 => pack(.execute, .ground),
        0x1a => pack(.execute, .ground),
        0x80...0x8f => pack(.execute, .ground),
        0x91...0x97 => pack(.execute, .ground),
        0x99 => pack(.execute, .ground),
        0x9a => pack(.execute, .ground),
        0x9c => pack(.none, .ground),
        0x1b => pack(.none, .escape),
        0x98 => pack(.none, .sos_pm_string),
        0x9e => pack(.none, .sos_pm_string),
        0x9f => pack(.none, .sos_pm_string),
        0x90 => pack(.none, .dcs_entry),
        0x9d => pack(.none, .osc_string),
        0x9b => pack(.none, .csi_entry),
        else => pack(.none, state),
    };
}

/// Transition rule for `State.ground`.
fn ground(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.execute, .ground),
        0x19 => pack(.execute, .ground),
        0x1c...0x1f => pack(.execute, .ground),
        0x20...0x7f => pack(.print, .ground),
        // The following three ranges allow UTF-8 multibyte sequences to be
        // recognized and emitted as Unicode scalar values in the ground state.
        0xc2...0xdf => pack(.utf8, .utf8_sequence),
        0xe0...0xef => pack(.utf8, .utf8_sequence),
        0xf0...0xf4 => pack(.utf8, .utf8_sequence),
        else => anywhereOr(i, .ground),
    };
}

/// Transition rule for `State.escape`.
fn escape(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.execute, .escape),
        0x19 => pack(.execute, .escape),
        0x1c...0x1f => pack(.execute, .escape),
        0x7f => pack(.ignore, .escape),
        0x20...0x2f => pack(.collect, .escape_intermediate),
        0x30...0x4f => pack(.esc_dispatch, .ground),
        0x51...0x57 => pack(.esc_dispatch, .ground),
        0x59 => pack(.esc_dispatch, .ground),
        0x5a => pack(.esc_dispatch, .ground),
        0x5c => pack(.esc_dispatch, .ground),
        0x60...0x7e => pack(.esc_dispatch, .ground),
        0x5b => pack(.none, .csi_entry),
        0x5d => pack(.none, .osc_string),
        0x50 => pack(.none, .dcs_entry),
        0x58 => pack(.none, .sos_pm_string),
        0x5e => pack(.none, .sos_pm_string),
        0x5f => pack(.none, .apc_string),
        else => anywhereOr(i, .escape),
    };
}

/// Transition rule for `State.escape_intermediate`.
fn escapeIntermediate(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.execute, .escape_intermediate),
        0x19 => pack(.execute, .escape_intermediate),
        0x1c...0x1f => pack(.execute, .escape_intermediate),
        0x20...0x2f => pack(.collect, .escape_intermediate),
        0x7f => pack(.ignore, .escape_intermediate),
        0x30...0x7e => pack(.esc_dispatch, .ground),
        else => anywhereOr(i, .escape_intermediate),
    };
}

/// Transition rule for `State.csi_entry`.
fn csiEntry(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.execute, .csi_entry),
        0x19 => pack(.execute, .csi_entry),
        0x1c...0x1f => pack(.execute, .csi_entry),
        0x7f => pack(.ignore, .csi_entry),
        0x20...0x2f => pack(.collect, .csi_intermediate),
        0x3a => pack(.none, .csi_ignore),
        0x30...0x39 => pack(.param, .csi_param),
        0x3b => pack(.param, .csi_param),
        0x3c...0x3f => pack(.collect, .csi_param),
        0x40...0x7e => pack(.csi_dispatch, .ground),
        else => anywhereOr(i, .csi_entry),
    };
}

/// Transition rule for `State.csi_param`.
fn csiParam(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.execute, .csi_param),
        0x19 => pack(.execute, .csi_param),
        0x1c...0x1f => pack(.execute, .csi_param),
        0x30...0x3b => pack(.param, .csi_param),
        0x7f => pack(.ignore, .csi_param),
        0x3c...0x3f => pack(.none, .csi_ignore),
        0x20...0x2f => pack(.collect, .csi_intermediate),
        0x40...0x7e => pack(.csi_dispatch, .ground),
        else => anywhereOr(i, .csi_param),
    };
}

/// Transition rule for `State.csi_intermediate`.
fn csiIntermediate(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.execute, .csi_intermediate),
        0x19 => pack(.execute, .csi_intermediate),
        0x1c...0x1f => pack(.execute, .csi_intermediate),
        0x20...0x2f => pack(.collect, .csi_intermediate),
        0x7f => pack(.ignore, .csi_intermediate),
        0x30...0x3f => pack(.none, .csi_ignore),
        0x40...0x7e => pack(.csi_dispatch, .ground),
        else => anywhereOr(i, .csi_intermediate),
    };
}

/// Transition rule for `State.csi_ignore`.
fn csiIgnore(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.execute, .csi_ignore),
        0x19 => pack(.execute, .csi_ignore),
        0x1c...0x1f => pack(.execute, .csi_ignore),
        0x20...0x3f => pack(.ignore, .csi_ignore),
        0x7f => pack(.ignore, .csi_ignore),
        0x40...0x7e => pack(.none, .ground),
        else => anywhereOr(i, .csi_ignore),
    };
}

/// Transition rule for `State.dcs_entry`.
fn dcsEntry(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.ignore, .dcs_entry),
        0x19 => pack(.ignore, .dcs_entry),
        0x1c...0x1f => pack(.ignore, .dcs_entry),
        0x7f => pack(.ignore, .dcs_entry),
        0x3a => pack(.none, .dcs_ignore),
        0x20...0x2f => pack(.collect, .dcs_intermediate),
        0x30...0x39 => pack(.param, .dcs_param),
        0x3b => pack(.param, .dcs_param),
        0x3c...0x3f => pack(.collect, .dcs_param),
        0x40...0x7e => pack(.none, .dcs_passthrough),
        else => anywhereOr(i, .dcs_entry),
    };
}

/// Transition rule for `State.dcs_param`.
fn dcsParam(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.ignore, .dcs_param),
        0x19 => pack(.ignore, .dcs_param),
        0x1c...0x1f => pack(.ignore, .dcs_param),
        0x30...0x39 => pack(.param, .dcs_param),
        0x3b => pack(.param, .dcs_param),
        0x7f => pack(.ignore, .dcs_param),
        0x3a => pack(.none, .dcs_ignore),
        0x3c...0x3f => pack(.none, .dcs_ignore),
        0x20...0x2f => pack(.collect, .dcs_intermediate),
        0x40...0x7e => pack(.none, .dcs_passthrough),
        else => anywhereOr(i, .dcs_param),
    };
}

/// Transition rule for `State.dcs_intermediate`.
fn dcsIntermediate(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.ignore, .dcs_intermediate),
        0x19 => pack(.ignore, .dcs_intermediate),
        0x1c...0x1f => pack(.ignore, .dcs_intermediate),
        0x20...0x2f => pack(.collect, .dcs_intermediate),
        0x7f => pack(.ignore, .dcs_intermediate),
        0x30...0x3f => pack(.none, .dcs_ignore),
        0x40...0x7e => pack(.none, .dcs_passthrough),
        else => anywhereOr(i, .dcs_intermediate),
    };
}

/// Transition rule for `State.dcs_passthrough`.
fn dcsPassthrough(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.put, .dcs_passthrough),
        0x19 => pack(.put, .dcs_passthrough),
        0x1c...0x1f => pack(.put, .dcs_passthrough),
        0x20...0x7e => pack(.put, .dcs_passthrough),
        0x7f => pack(.ignore, .dcs_passthrough),
        else => anywhereOr(i, .dcs_passthrough),
    };
}

/// Transition rule for `State.dcs_ignore`.
fn dcsIgnore(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.ignore, .dcs_ignore),
        0x19 => pack(.ignore, .dcs_ignore),
        0x1c...0x1f => pack(.ignore, .dcs_ignore),
        0x20...0x7f => pack(.ignore, .dcs_ignore),
        else => anywhereOr(i, .dcs_ignore),
    };
}

/// Transition rule for `State.osc_string`.
fn oscString(i: u8): u16 {
    return switch (i) {
        0x00...0x06 => pack(.ignore, .osc_string),
        // Using BEL (0x07) in place of ST is an xterm extension to DEC ANSI.
        0x07 => pack(.ignore, .ground),
        0x08...0x17 => pack(.ignore, .osc_string),
        0x19 => pack(.ignore, .osc_string),
        0x1c...0x1f => pack(.ignore, .osc_string),
        0x20...0x7f => pack(.osc_put, .osc_string),
        // Extended range allowing UTF-8 characters inside OSC parameters.
        0xc2...0xdf => pack(.utf8, .utf8_sequence),
        0xe0...0xef => pack(.utf8, .utf8_sequence),
        0xf0...0xf4 => pack(.utf8, .utf8_sequence),
        else => anywhereOr(i, .osc_string),
    };
}

/// Transition rule for `State.sos_pm_string`.
fn sosPmString(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.ignore, .sos_pm_string),
        0x19 => pack(.ignore, .sos_pm_string),
        0x1c...0x1f => pack(.ignore, .sos_pm_string),
        0x20...0x7f => pack(.ignore, .sos_pm_string),
        else => anywhereOr(i, .sos_pm_string),
    };
}

/// Transition rule for `State.apc_string`.
fn apcString(i: u8): u16 {
    return switch (i) {
        0x00...0x17 => pack(.apc_put, .apc_string),
        0x19 => pack(.apc_put, .apc_string),
        0x1c...0x1f => pack(.apc_put, .apc_string),
        0x20...0x7f => pack(.apc_put, .apc_string),
        else => anywhereOr(i, .apc_string),
    };
}

/// Complete 15x256 packed `(Action, State)` transition table evaluated at compile time.
pub const TRANSITIONS: [15][256]u16 = .{
    buildTable(ground),
    buildTable(escape),
    buildTable(escapeIntermediate),
    buildTable(csiEntry),
    buildTable(csiParam),
    buildTable(csiIntermediate),
    buildTable(csiIgnore),
    buildTable(dcsEntry),
    buildTable(dcsParam),
    buildTable(dcsIntermediate),
    buildTable(dcsPassthrough),
    buildTable(dcsIgnore),
    buildTable(oscString),
    buildTable(sosPmString),
    buildTable(apcString),
};

/// Action executed upon entering each `State`.
pub const ENTRY: [17]VTParseAction = .{
    .none,      // ground
    .clear,     // escape
    .none,      // escape_intermediate
    .clear,     // csi_entry
    .none,      // csi_param
    .none,      // csi_intermediate
    .none,      // csi_ignore
    .clear,     // dcs_entry
    .none,      // dcs_param
    .none,      // dcs_intermediate
    .hook,      // dcs_passthrough
    .none,      // dcs_ignore
    .osc_start, // osc_string
    .none,      // sos_pm_string
    .apc_start, // apc_string
    .none,      // anywhere
    .none,      // utf8_sequence
};

/// Action executed upon exiting each `State`.
pub const EXIT: [17]VTParseAction = .{
    .none,    // ground
    .none,    // escape
    .none,    // escape_intermediate
    .none,    // csi_entry
    .none,    // csi_param
    .none,    // csi_intermediate
    .none,    // csi_ignore
    .none,    // dcs_entry
    .none,    // dcs_param
    .none,    // dcs_intermediate
    .unhook,  // dcs_passthrough
    .none,    // dcs_ignore
    .osc_end, // osc_string
    .none,    // sos_pm_string
    .apc_end, // apc_string
    .none,    // anywhere
    .none,    // utf8_sequence
};
