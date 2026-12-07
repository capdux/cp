// WebSocket extension negotiation & RFC 7692 permessage-deflate configuration.
// Mirrors soketto/src/extension.rs and soketto/src/extension/deflate.rs.
const std = @import("std");

pub const SERVER_NO_CONTEXT_TAKEOVER: []const u8 = "server_no_context_takeover";
pub const SERVER_MAX_WINDOW_BITS: []const u8 = "server_max_window_bits";
pub const CLIENT_NO_CONTEXT_TAKEOVER: []const u8 = "client_no_context_takeover";
pub const CLIENT_MAX_WINDOW_BITS: []const u8 = "client_max_window_bits";
pub const PERMESSAGE_DEFLATE_NAME: []const u8 = "permessage-deflate";

pub error ExtensionError {
    InvalidParameter,
    DuplicateParameter,
    InvalidWindowBits,
    UnexpectedValue,
    TooManyParams,
}

/// A single WebSocket extension parameter (`key` or `key=value`).
pub struct Param {
    pub name: []const u8,
    pub value: ([]const u8)?,

    pub static fn new(name: []const u8): Param {
        return Param { name: name, value: null };
    }

    pub static fn withValue(name: []const u8, val: []const u8): Param {
        return Param { name: name, value: val };
    }

    pub fn getName(): []const u8 {
        return _.name;
    }

    pub fn getValue(): ([]const u8)? {
        return _.value;
    }

    pub fn setValue(*_, val: ([]const u8)?) {
        _.value = val;
    }
}

/// Parsed single extension offer/response from a `Sec-WebSocket-Extensions` header.
pub struct ParsedExtension {
    pub name: []const u8,
    pub params: [8]Param,
    pub param_count: usize,

    pub fn paramSlice(): []const Param {
        return _.params[0.._.param_count];
    }
}

/// Strips optional surrounding double quotes from an HTTP header parameter value.
fn unquoteParam(raw: []const u8): []const u8 {
    if (raw.len >= 2 && raw[0] == '"' && raw[raw.len - 1] == '"') {
        return raw[1 .. raw.len - 1];
    }
    return raw;
}

/// Parses a single extension entry such as `permessage-deflate; client_no_context_takeover; server_max_window_bits=12`.
pub fn parseExtensionEntry(entry: []const u8): ExtensionError!ParsedExtension {
    let it = std.mem.splitScalar(u8, entry, ';');
    const raw_name = it.next() orelse return ExtensionError.InvalidParameter;
    const name = std.mem.trim(u8, raw_name, " \t");
    if (name.len == 0) return ExtensionError.InvalidParameter;

    let res = ParsedExtension {
        name: name,
        params: undefined,
        param_count: 0,
    };

    while (part := it.next()) {
        const trimmed = std.mem.trim(u8, part, " \t");
        if (trimmed.len == 0) continue;
        if (res.param_count >= res.params.len) return ExtensionError.TooManyParams;
        if (eq_idx := std.mem.indexOfScalar(u8, trimmed, '=')) {
            const k = std.mem.trim(u8, trimmed[0..eq_idx], " \t");
            const v = unquoteParam(std.mem.trim(u8, trimmed[eq_idx + 1 ..], " \t"));
            if (k.len == 0) return ExtensionError.InvalidParameter;
            res.params[res.param_count] = Param.withValue(k, v);
        } else {
            res.params[res.param_count] = Param.new(trimmed);
        }
        res.param_count += 1;
    }
    return res;
}

/// Formats an extension name and parameter list into `out`.
pub fn formatExtensionEntry(
    name: []const u8,
    params: []const Param,
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
): !void {
    try out.appendSlice(alloc, name);
    for (i of 0..params.len) {
        try out.appendSlice(alloc, "; ");
        try out.appendSlice(alloc, params[i].name);
        if (v := params[i].value) {
            try out.append(alloc, '=');
            try out.appendSlice(alloc, v);
        }
    }
}

/// Mode for `Deflate` extension negotiation.
pub enum DeflateMode {
    Client,
    Server,
}

/// RFC 7692 `permessage-deflate` WebSocket extension negotiator and state.
pub struct Deflate {
    pub mode: DeflateMode,
    pub enabled: bool,
    pub max_buffer_size: usize,
    pub server_no_context_takeover: bool,
    pub client_no_context_takeover: bool,
    pub server_max_window_bits: u8?,
    pub client_max_window_bits: u8?,

    pub static fn init(mode: DeflateMode): Deflate {
        return Deflate {
            mode: mode,
            enabled: false,
            max_buffer_size: 256 * 1024 * 1024,
            server_no_context_takeover: false,
            client_no_context_takeover: false,
            server_max_window_bits: null,
            client_max_window_bits: null,
        };
    }

    pub fn name(): []const u8 {
        return PERMESSAGE_DEFLATE_NAME;
    }

    pub fn isEnabled(): bool {
        return _.enabled;
    }

    pub fn setMaxBufferSize(*_, max: usize) {
        _.max_buffer_size = max;
    }

    pub fn setServerNoContextTakeover(*_, v: bool) {
        _.server_no_context_takeover = v;
    }

    pub fn setClientNoContextTakeover(*_, v: bool) {
        _.client_no_context_takeover = v;
    }

    pub fn setServerMaxWindowBits(*_, bits: u8): ExtensionError!void {
        if (bits < 8 || bits > 15) return ExtensionError.InvalidWindowBits;
        _.server_max_window_bits = bits;
    }

    pub fn setClientMaxWindowBits(*_, bits: u8): ExtensionError!void {
        if (bits < 8 || bits > 15) return ExtensionError.InvalidWindowBits;
        _.client_max_window_bits = bits;
    }

    /// Returns whether RSV1 is used by this extension (true when enabled).
    pub fn usesRsv1(): bool {
        return _.enabled;
    }

    /// Configures this extension from negotiated peer parameters (RFC 7692 Section 7.1).
    pub fn configure(*_, params: []const Param): ExtensionError!void {
        let seen_s_no_ctx = false;
        let seen_c_no_ctx = false;
        let seen_s_bits = false;
        let seen_c_bits = false;

        for (i of 0..params.len) {
            const p = params[i];
            if (std.ascii.eqlIgnoreCase(p.name, SERVER_NO_CONTEXT_TAKEOVER)) {
                if (seen_s_no_ctx) return ExtensionError.DuplicateParameter;
                if (p.value != null) return ExtensionError.UnexpectedValue;
                seen_s_no_ctx = true;
                _.server_no_context_takeover = true;
            } else if (std.ascii.eqlIgnoreCase(p.name, CLIENT_NO_CONTEXT_TAKEOVER)) {
                if (seen_c_no_ctx) return ExtensionError.DuplicateParameter;
                if (p.value != null) return ExtensionError.UnexpectedValue;
                seen_c_no_ctx = true;
                _.client_no_context_takeover = true;
            } else if (std.ascii.eqlIgnoreCase(p.name, SERVER_MAX_WINDOW_BITS)) {
                if (seen_s_bits) return ExtensionError.DuplicateParameter;
                seen_s_bits = true;
                if (v := p.value) {
                    const bits = std.fmt.parseInt(u8, v, 10) catch return ExtensionError.InvalidWindowBits;
                    if (bits < 8 || bits > 15) return ExtensionError.InvalidWindowBits;
                    _.server_max_window_bits = bits;
                } else {
                    return ExtensionError.InvalidWindowBits;
                }
            } else if (std.ascii.eqlIgnoreCase(p.name, CLIENT_MAX_WINDOW_BITS)) {
                if (seen_c_bits) return ExtensionError.DuplicateParameter;
                seen_c_bits = true;
                if (v := p.value) {
                    const bits = std.fmt.parseInt(u8, v, 10) catch return ExtensionError.InvalidWindowBits;
                    if (bits < 8 || bits > 15) return ExtensionError.InvalidWindowBits;
                    _.client_max_window_bits = bits;
                } else {
                    if (_.mode == .Client) return ExtensionError.InvalidWindowBits;
                    _.client_max_window_bits = 15;
                }
            } else {
                return ExtensionError.InvalidParameter;
            }
        }
        _.enabled = true;
    }

    /// Formats the negotiated `permessage-deflate` header value into `out`.
    pub fn formatHeader(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        try out.appendSlice(alloc, PERMESSAGE_DEFLATE_NAME);
        if (_.server_no_context_takeover) {
            try out.appendSlice(alloc, "; ");
            try out.appendSlice(alloc, SERVER_NO_CONTEXT_TAKEOVER);
        }
        if (_.client_no_context_takeover) {
            try out.appendSlice(alloc, "; ");
            try out.appendSlice(alloc, CLIENT_NO_CONTEXT_TAKEOVER);
        }
        if (sb := _.server_max_window_bits) {
            let num_buf: [8]u8 = undefined;
            const s = std.fmt.bufPrint(&num_buf, "; server_max_window_bits={d}", .{sb}) catch unreachable;
            try out.appendSlice(alloc, s);
        }
        if (cb := _.client_max_window_bits) {
            let num_buf: [8]u8 = undefined;
            const s = std.fmt.bufPrint(&num_buf, "; client_max_window_bits={d}", .{cb}) catch unreachable;
            try out.appendSlice(alloc, s);
        }
    }
}
