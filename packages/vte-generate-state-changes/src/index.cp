// Source: crates.io/vte_generate_state_changes@0.2.0 (https://github.com/alacritty/vte, Apache-2.0 OR MIT) | Upstream LOC: 176 -> CP LOC: 159 (90.3%)
// VT500 13x256 state transition table generator (`pack`, `StateChangeRule`, `generateStateChanges`, and DSL parser).

const std = @import("std");

pub const NUM_STATES: usize = 13;
pub const NUM_BYTES: usize = 256;

pub const StateTable = [NUM_STATES][NUM_BYTES]u8;

pub const GenerateError = error{
    InvalidStateIndex,
    InvalidByteRange,
    InvalidNumber,
    SyntaxError,
};

/// Pack a 4-bit `target_state` (low nibble) and 4-bit `action` (high nibble) into a single byte.
pub fn pack(state: u8, action: u8): u8 {
    return (action << 4) | (state & 0x0f);
}

/// Unpack the 4-bit target state from a packed transition byte.
pub fn unpackState(entry: u8): u8 {
    return entry & 0x0f;
}

/// Unpack the 4-bit action from a packed transition byte.
pub fn unpackAction(entry: u8): u8 {
    return entry >> 4;
}

pub struct StateChangeRule {
    pub origin_state: u8,
    pub byte_start: u8,
    pub byte_end: u8,
    pub target_state: u8,
    pub target_action: u8,

    pub static fn single(origin: u8, byte: u8, target_state: u8, target_action: u8): StateChangeRule {
        return StateChangeRule{
            .origin_state = origin,
            .byte_start = byte,
            .byte_end = byte,
            .target_state = target_state,
            .target_action = target_action,
        };
    }

    pub static fn range(origin: u8, start: u8, end: u8, target_state: u8, target_action: u8): StateChangeRule {
        return StateChangeRule{
            .origin_state = origin,
            .byte_start = start,
            .byte_end = end,
            .target_state = target_state,
            .target_action = target_action,
        };
    }
}

/// Create a zeroed `13 x 256` state transition table.
pub fn emptyTable(): StateTable {
    let table: StateTable = undefined;
    let s: usize = 0;
    while (s < NUM_STATES) {
        @memset(&table[s], 0);
        s += 1;
    }
    return table;
}

/// Apply a single `StateChangeRule` onto `table`.
pub fn applyRule(table: *StateTable, rule: StateChangeRule): !void {
    if (rule.origin_state >= NUM_STATES) return GenerateError.InvalidStateIndex;
    if (rule.byte_start > rule.byte_end) return GenerateError.InvalidByteRange;
    const packed_val = pack(rule.target_state, rule.target_action);
    let b: usize = rule.byte_start;
    const end_u: usize = rule.byte_end;
    while (b <= end_u) {
        table[rule.origin_state][b] = packed_val;
        b += 1;
    }
}

/// Build a full `13 x 256` transition table from a slice of `StateChangeRule` entries.
pub fn generateStateChanges(rules: []const StateChangeRule): !StateTable {
    let table = emptyTable();
    let i: usize = 0;
    while (i < rules.len) {
        try applyRule(&table, rules[i]);
        i += 1;
    }
    return table;
}

/// Parse a decimal or `0x`-prefixed hexadecimal byte literal (0..=255).
pub fn parseByteLiteral(raw: []const u8): !u8 {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len == 0) return GenerateError.InvalidNumber;
    if (trimmed.len > 2 and trimmed[0] == '0' and (trimmed[1] == 'x' or trimmed[1] == 'X')) {
        return std.fmt.parseInt(u8, trimmed[2..], 16) catch return GenerateError.InvalidNumber;
    }
    return std.fmt.parseInt(u8, trimmed, 10) catch return GenerateError.InvalidNumber;
}

/// Parse a single DSL mapping line of the form:
/// `<origin>: <start>[..=<end>] => (<target_state>, <target_action>)`
pub fn parseRuleLine(line: []const u8): !StateChangeRule {
    const trimmed = std.mem.trim(u8, line, " \t\r\n,");
    const colon_idx = std.mem.indexOfScalar(u8, trimmed, ':') orelse return GenerateError.SyntaxError;
    const origin = try parseByteLiteral(trimmed[0..colon_idx]);

    const rest = std.mem.trim(u8, trimmed[colon_idx + 1 ..], " \t");
    const arrow_idx = std.mem.indexOf(u8, rest, "=>") orelse return GenerateError.SyntaxError;
    const range_part = std.mem.trim(u8, rest[0..arrow_idx], " \t");
    const target_part = std.mem.trim(u8, rest[arrow_idx + 2 ..], " \t()");

    let start_b: u8 = 0;
    let end_b: u8 = 0;
    if (dots := std.mem.indexOf(u8, range_part, "..=")) {
        start_b = try parseByteLiteral(range_part[0..dots]);
        end_b = try parseByteLiteral(range_part[dots + 3 ..]);
    } else {
        start_b = try parseByteLiteral(range_part);
        end_b = start_b;
    }

    const comma_idx = std.mem.indexOfScalar(u8, target_part, ',') orelse return GenerateError.SyntaxError;
    const target_state = try parseByteLiteral(target_part[0..comma_idx]);
    const target_action = try parseByteLiteral(target_part[comma_idx + 1 ..]);

    return StateChangeRule{
        .origin_state = origin,
        .byte_start = start_b,
        .byte_end = end_b,
        .target_state = target_state,
        .target_action = target_action,
    };
}

/// Parse a multi-line DSL specification into a complete `13 x 256` transition table.
pub fn parseStateChangesDsl(dsl: []const u8): !StateTable {
    let table = emptyTable();
    let it = std.mem.splitScalar(u8, dsl, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0) continue;
        if (line.len >= 2 and line[0] == '/' and line[1] == '/') continue;
        const rule = try parseRuleLine(line);
        try applyRule(&table, rule);
    }
    return table;
}

/// Look up the packed transition entry for `(state, byte)`.
pub fn lookup(table: *const StateTable, state: u8, byte: u8): u8 {
    if (state >= NUM_STATES) return 0;
    return table[state][byte];
}
