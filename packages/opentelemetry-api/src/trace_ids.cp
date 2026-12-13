// TraceId, SpanId, TraceFlags, TraceState, and SpanContext (W3C Trace Context Level 1).
// Port of crates.io/opentelemetry_api/src/trace/span_context.rs.

pub const TRACE_STATE_MAX_PAIRS: usize = 32;
pub const TRACE_STATE_MAX_KEY_LEN: usize = 256;
pub const TRACE_STATE_MAX_VAL_LEN: usize = 256;

fn nibbleFromHex(c: u8): u8? {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    return null;
}

/// 128-bit globally unique W3C TraceId.
pub struct TraceId {
    pub bytes: [16]u8,

    pub static fn invalid(): TraceId {
        return TraceId { bytes: [0; 16] };
    }

    pub static fn fromBytes(b: [16]u8): TraceId {
        return TraceId { bytes: b };
    }

    pub static fn fromU128(v: u128): TraceId {
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let shift: u7 = @as(u7, @truncate((15 - i) * 8));
            out[i] = @as(u8, @truncate(v >> shift));
        }
        return TraceId { bytes: out };
    }

    pub static fn fromHex(hex: []const u8): TraceId? {
        if (hex.len != 32) { return null; }
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            let hi_opt = nibbleFromHex(hex[i * 2]);
            let lo_opt = nibbleFromHex(hex[i * 2 + 1]);
            if (hi := hi_opt) {
                if (lo := lo_opt) {
                    out[i] = (hi << 4) | lo;
                } else {
                    return null;
                }
            } else {
                return null;
            }
        }
        let tid = TraceId { bytes: out };
        if (!tid.isValid()) { return null; }
        return tid;
    }

    pub fn isValid(): bool {
        let acc: u8 = 0;
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            acc |= _.bytes[i];
        }
        return acc != 0;
    }

    pub fn toHex(): [32]u8 {
        const digits = "0123456789abcdef";
        let out: [32]u8 = [0; 32];
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            out[i * 2] = digits[_.bytes[i] >> 4];
            out[i * 2 + 1] = digits[_.bytes[i] & 0x0f];
        }
        return out;
    }

    pub fn eq(other: TraceId): bool {
        let i: usize = 0;
        while (i < 16) : (i += 1) {
            if (_.bytes[i] != other.bytes[i]) { return false; }
        }
        return true;
    }
}

/// 64-bit W3C SpanId.
pub struct SpanId {
    pub bytes: [8]u8,

    pub static fn invalid(): SpanId {
        return SpanId { bytes: [0; 8] };
    }

    pub static fn fromBytes(b: [8]u8): SpanId {
        return SpanId { bytes: b };
    }

    pub static fn fromU64(v: u64): SpanId {
        let out: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let shift: u6 = @as(u6, @truncate((7 - i) * 8));
            out[i] = @as(u8, @truncate(v >> shift));
        }
        return SpanId { bytes: out };
    }

    pub static fn fromHex(hex: []const u8): SpanId? {
        if (hex.len != 16) { return null; }
        let out: [8]u8 = [0; 8];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            let hi_opt = nibbleFromHex(hex[i * 2]);
            let lo_opt = nibbleFromHex(hex[i * 2 + 1]);
            if (hi := hi_opt) {
                if (lo := lo_opt) {
                    out[i] = (hi << 4) | lo;
                } else {
                    return null;
                }
            } else {
                return null;
            }
        }
        let sid = SpanId { bytes: out };
        if (!sid.isValid()) { return null; }
        return sid;
    }

    pub fn isValid(): bool {
        let acc: u8 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            acc |= _.bytes[i];
        }
        return acc != 0;
    }

    pub fn toHex(): [16]u8 {
        const digits = "0123456789abcdef";
        let out: [16]u8 = [0; 16];
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            out[i * 2] = digits[_.bytes[i] >> 4];
            out[i * 2 + 1] = digits[_.bytes[i] & 0x0f];
        }
        return out;
    }

    pub fn eq(other: SpanId): bool {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (_.bytes[i] != other.bytes[i]) { return false; }
        }
        return true;
    }
}

/// 8-bit W3C TraceFlags bitfield.
pub struct TraceFlags {
    pub bits: u8,

    pub static fn default(): TraceFlags {
        return TraceFlags { bits: 0 };
    }

    pub static fn sampled(): TraceFlags {
        return TraceFlags { bits: 0x01 };
    }

    pub static fn new(bits: u8): TraceFlags {
        return TraceFlags { bits: bits };
    }

    pub fn isSampled(): bool {
        return (_.bits & 0x01) != 0;
    }

    pub fn withSampled(s: bool): TraceFlags {
        if (s) {
            return TraceFlags { bits: _.bits | 0x01 };
        }
        return TraceFlags { bits: _.bits & 0xFE };
    }

    pub fn toU8(): u8 {
        return _.bits;
    }

    pub fn eq(other: TraceFlags): bool {
        return _.bits == other.bits;
    }
}

/// Single vendor key-value entry in W3C `tracestate`.
pub struct TraceStateEntry {
    pub key: string,
    pub value: string,
}

/// Validate a W3C `tracestate` key (`[a-z][a-z0-9_\-*/]*` or `tenant@system`).
pub fn isValidTraceStateKey(key: string): bool {
    if (key.len == 0 || key.len > TRACE_STATE_MAX_KEY_LEN) {
        return false;
    }
    let at_count: usize = 0;
    let i: usize = 0;
    while (i < key.len) : (i += 1) {
        let c: u8 = key[i];
        let ok: bool = (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') ||
            c == '_' || c == '-' || c == '*' || c == '/' || c == '@';
        if (!ok) { return false; }
        if (c == '@') { at_count += 1; }
    }
    if (at_count > 1) { return false; }
    let first: u8 = key[0];
    if (at_count == 0) {
        return first >= 'a' && first <= 'z';
    }
    return (first >= 'a' && first <= 'z') || (first >= '0' && first <= '9');
}

/// Validate a W3C `tracestate` value (printable ASCII 0x20..0x7E excluding `,` and `=`).
pub fn isValidTraceStateValue(val: string): bool {
    if (val.len == 0 || val.len > TRACE_STATE_MAX_VAL_LEN) {
        return false;
    }
    if (val[val.len - 1] == ' ') { return false; }
    let i: usize = 0;
    while (i < val.len) : (i += 1) {
        let c: u8 = val[i];
        if (c < 0x20 || c > 0x7e || c == ',' || c == '=') {
            return false;
        }
    }
    return true;
}

/// W3C `tracestate` list (up to 32 vendor-specific key-value pairs).
pub struct TraceState {
    pub count: usize,
    pub entries: [TRACE_STATE_MAX_PAIRS]TraceStateEntry,

    pub static fn empty(): TraceState {
        return TraceState {
            count: 0,
            entries: [TraceStateEntry { key: "", value: "" }; TRACE_STATE_MAX_PAIRS],
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(key: string): string? {
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (std.mem.eql(u8, _.entries[i].key, key)) {
                return _.entries[i].value;
            }
        }
        return null;
    }

    /// Insert or move `(key, value)` to the front of `tracestate` per W3C spec.
    pub fn insert(*_, key: string, value: string): bool {
        if (!isValidTraceStateKey(key) || !isValidTraceStateValue(value)) {
            return false;
        }
        // Remove existing if present
        let found: usize = _.count;
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (std.mem.eql(u8, _.entries[i].key, key)) {
                found = i;
                break;
            }
        }
        if (found < _.count) {
            let k: usize = found;
            while (k > 0) : (k -= 1) {
                _.entries[k] = _.entries[k - 1];
            }
            _.entries[0] = TraceStateEntry { key: key, value: value };
            return true;
        }
        let limit: usize = if (_.count < TRACE_STATE_MAX_PAIRS) { _.count } else { TRACE_STATE_MAX_PAIRS - 1 };
        let k: usize = limit;
        while (k > 0) : (k -= 1) {
            _.entries[k] = _.entries[k - 1];
        }
        _.entries[0] = TraceStateEntry { key: key, value: value };
        if (_.count < TRACE_STATE_MAX_PAIRS) {
            _.count += 1;
        }
        return true;
    }

    pub fn delete(*_, key: string): bool {
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (std.mem.eql(u8, _.entries[i].key, key)) {
                let k: usize = i;
                while (k + 1 < _.count) : (k += 1) {
                    _.entries[k] = _.entries[k + 1];
                }
                _.count -= 1;
                return true;
            }
        }
        return false;
    }

    /// Parse a W3C `tracestate` HTTP header (`vendor1=v1,vendor2=v2`).
    pub static fn fromHeader(header: string): TraceState {
        let ts = TraceState.empty();
        let it = std.mem.splitScalar(u8, header, ',');
        while (part := it.next()) {
            let trimmed = std.mem.trim(u8, part, " \t");
            if (trimmed.len == 0) { continue; }
            if (eq_pos := std.mem.indexOfScalar(u8, trimmed, '=')) {
                let k = trimmed[0..eq_pos];
                let v = trimmed[eq_pos + 1 ..];
                if (isValidTraceStateKey(k) && isValidTraceStateValue(v) && ts.count < TRACE_STATE_MAX_PAIRS) {
                    if (ts.get(k) == null) {
                        ts.entries[ts.count] = TraceStateEntry { key: k, value: v };
                        ts.count += 1;
                    }
                }
            }
        }
        return ts;
    }

    /// Format into a W3C `tracestate` header string.
    pub fn formatHeader(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.count) : (i += 1) {
            if (i > 0) { try out.append(allocator, ','); }
            try out.appendSlice(allocator, _.entries[i].key);
            try out.append(allocator, '=');
            try out.appendSlice(allocator, _.entries[i].value);
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Immutable identifying information for a span propagated across process boundaries.
pub struct SpanContext {
    pub trace_id: TraceId,
    pub span_id: SpanId,
    pub trace_flags: TraceFlags,
    pub is_remote: bool,
    pub trace_state: TraceState,

    pub static fn empty(): SpanContext {
        return SpanContext {
            trace_id: TraceId.invalid(),
            span_id: SpanId.invalid(),
            trace_flags: TraceFlags.default(),
            is_remote: false,
            trace_state: TraceState.empty(),
        };
    }

    pub static fn new(
        trace_id: TraceId,
        span_id: SpanId,
        trace_flags: TraceFlags,
        is_remote: bool,
        trace_state: TraceState,
    ): SpanContext {
        return SpanContext {
            trace_id: trace_id,
            span_id: span_id,
            trace_flags: trace_flags,
            is_remote: is_remote,
            trace_state: trace_state,
        };
    }

    pub fn isValid(): bool {
        return _.trace_id.isValid() && _.span_id.isValid();
    }

    pub fn isSampled(): bool {
        return _.trace_flags.isSampled();
    }

    /// Format W3C `traceparent` header (`00-<32-hex>-<16-hex>-<2-hex>`).
    pub fn formatTraceparent(): [55]u8 {
        const digits = "0123456789abcdef";
        let out: [55]u8 = [0; 55];
        out[0] = '0';
        out[1] = '0';
        out[2] = '-';
        let tid_hex = _.trace_id.toHex();
        let i: usize = 0;
        while (i < 32) : (i += 1) { out[3 + i] = tid_hex[i]; }
        out[35] = '-';
        let sid_hex = _.span_id.toHex();
        let j: usize = 0;
        while (j < 16) : (j += 1) { out[36 + j] = sid_hex[j]; }
        out[52] = '-';
        out[53] = digits[_.trace_flags.bits >> 4];
        out[54] = digits[_.trace_flags.bits & 0x0f];
        return out;
    }

    /// Parse a W3C `traceparent` header into a remote `SpanContext`.
    pub static fn parseTraceparent(header: string): SpanContext? {
        let s = std.mem.trim(u8, header, " \t");
        if (s.len < 55) { return null; }
        if (s[2] != '-' || s[35] != '-' || s[52] != '-') { return null; }
        let v_hi = nibbleFromHex(s[0]);
        let v_lo = nibbleFromHex(s[1]);
        if (v_hi == null || v_lo == null) { return null; }
        let version: u8 = (v_hi.? << 4) | v_lo.?;
        if (version == 0xff) { return null; }
        if (version == 0x00 && s.len != 55) { return null; }
        let tid = TraceId.fromHex(s[3..35]) orelse return null;
        let sid = SpanId.fromHex(s[36..52]) orelse return null;
        let f_hi = nibbleFromHex(s[53]) orelse return null;
        let f_lo = nibbleFromHex(s[54]) orelse return null;
        let flags: u8 = (f_hi << 4) | f_lo;
        return SpanContext.new(tid, sid, TraceFlags.new(flags), true, TraceState.empty());
    }

    pub fn eq(other: SpanContext): bool {
        return _.trace_id.eq(other.trace_id) &&
            _.span_id.eq(other.span_id) &&
            _.trace_flags.eq(other.trace_flags) &&
            _.is_remote == other.is_remote;
    }
}
