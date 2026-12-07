// State and action enumerations for the DEC ANSI / ECMA-48 virtual terminal parser.
// Based on Paul Williams' DEC ANSI parser (https://vt100.net/emu/dec_ansi_parser)
// extended with UTF-8 and APC string handling.

/// State machine action emitted on state entry, transition, or state exit.
pub const VTParseAction = enum(u16) {
    none = 0,
    ignore = 1,
    print = 2,
    execute = 3,
    clear = 4,
    collect = 5,
    param = 6,
    esc_dispatch = 7,
    csi_dispatch = 8,
    hook = 9,
    put = 10,
    unhook = 11,
    osc_start = 12,
    osc_put = 13,
    osc_end = 14,
    utf8 = 15,
    apc_start = 16,
    apc_put = 17,
    apc_end = 18,

    /// Converts a raw `u16` discriminant back into a `VTParseAction`.
    pub static fn fromU16(v: u16): VTParseAction {
        return @enumFromInt(v);
    }

    /// Converts this `VTParseAction` into its raw `u16` discriminant.
    pub fn toU16(): u16 {
        return @intFromEnum(_);
    }
};

/// Parser states in the DEC ANSI state machine.
///
/// The first 15 states (`ground` through `apc_string`) have 256-entry transition tables.
/// `anywhere` and `utf8_sequence` are special states handled separately.
pub const VTParseState = enum(u16) {
    ground = 0,
    escape = 1,
    escape_intermediate = 2,
    csi_entry = 3,
    csi_param = 4,
    csi_intermediate = 5,
    csi_ignore = 6,
    dcs_entry = 7,
    dcs_param = 8,
    dcs_intermediate = 9,
    dcs_passthrough = 10,
    dcs_ignore = 11,
    osc_string = 12,
    sos_pm_string = 13,
    apc_string = 14,
    // Special states, always last (no transition tables for these)
    anywhere = 15,
    utf8_sequence = 16,

    /// Converts a raw `u16` discriminant back into a `VTParseState`.
    pub static fn fromU16(v: u16): VTParseState {
        return @enumFromInt(v);
    }

    /// Converts this `VTParseState` into its raw `u16` discriminant.
    pub fn toU16(): u16 {
        return @intFromEnum(_);
    }
};
