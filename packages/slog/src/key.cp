// Key (static & dynamic) and LogValue (all slog Serializer primitive & structured value types).
const std = @import("std");

/// Representation of a log field key, supporting both zero-allocation static slices
/// and heap-owned dynamic strings (mirrors `slog/src/key/static.rs` + `dynamic.rs`).
pub struct Key {
    data: []const u8,
    owned: ([]u8)?,

    /// Construct a zero-allocation `Key` referencing a static or borrowed string.
    pub static fn fromStatic(s: []const u8): Key {
        return Key { data: s, owned: null };
    }

    /// Construct a `Key` taking ownership of an allocated buffer.
    pub static fn fromOwned(buf: []u8): Key {
        return Key { data: buf, owned: buf };
    }

    /// Clone a string into a heap-owned `Key`.
    pub static fn cloneOwned(alloc: std.mem.Allocator, s: []const u8): !Key {
        const dup = try unsafe { alloc.dupe(u8, s) };
        return Key.fromOwned(dup);
    }

    /// Return the key string slice.
    pub fn asStr(): []const u8 {
        return _.data;
    }

    /// Return the byte length of the key.
    pub fn len(): usize {
        return _.data.len;
    }

    /// Returns `true` if the key is empty.
    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Returns `true` if this key owns heap memory.
    pub fn isOwned(): bool {
        return _.owned != null;
    }

    /// Compare equality with another `Key`.
    pub fn eql(other: Key): bool {
        return std.mem.eql(u8, _.data, other.data);
    }

    /// Compare equality with a raw string slice.
    pub fn eqlStr(s: []const u8): bool {
        return std.mem.eql(u8, _.data, s);
    }

    /// Lexicographical comparison returning `< 0`, `0`, or `> 0`.
    pub fn cmp(other: Key): i8 {
        const ord = std.mem.order(u8, _.data, other.data);
        if (ord == .lt) { return -1; }
        if (ord == .gt) { return 1; }
        return 0;
    }

    /// FNV-1a 64-bit hash of the key bytes.
    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        for (b of _.data) {
            h ^= @as(u64, b);
            h *%= 1099511628211;
        }
        return h;
    }

    /// Clone this `Key` (allocating if owned, zero-copy if static).
    pub fn clone(alloc: std.mem.Allocator): !Key {
        if (_.owned != null) {
            return try Key.cloneOwned(alloc, _.data);
        }
        return Key.fromStatic(_.data);
    }

    /// Free owned heap memory if applicable.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (ob := _.owned) {
            unsafe { alloc.free(ob); }
            _.owned = null;
        }
        _.data = "";
    }
}

/// Hint for how binary byte slices should be formatted (mirrors `slog::BytesKind`).
pub enum BytesKind {
    plain,
    hex,
    base64,
}

/// Discriminant for all value variants supported by `slog::Serializer` and `slog::Value`.
pub enum LogValueTag {
    none_val,
    unit_val,
    bool_val,
    char_val,
    i8_val,
    u8_val,
    i16_val,
    u16_val,
    i32_val,
    u32_val,
    i64_val,
    u64_val,
    i128_val,
    u128_val,
    isize_val,
    usize_val,
    f32_val,
    f64_val,
    str_val,
    bytes_val,
    err_val,
}

/// Structured log value covering all `slog::Serializer` primitive types, strings, byte slices,
/// and error descriptions.
pub struct LogValue {
    tag: LogValueTag,
    b_val: bool,
    c_val: u21,
    i_val: i128,
    u_val: u128,
    f_val: f64,
    s_val: []const u8,
    bytes_kind: BytesKind,

    static fn base(t: LogValueTag): LogValue {
        return LogValue {
            tag: t,
            b_val: false,
            c_val: 0,
            i_val: 0,
            u_val: 0,
            f_val: 0.0,
            s_val: "",
            bytes_kind: BytesKind.plain,
        };
    }

    pub static fn none(): LogValue {
        return LogValue.base(LogValueTag.none_val);
    }

    pub static fn unit(): LogValue {
        return LogValue.base(LogValueTag.unit_val);
    }

    pub static fn fromBool(v: bool): LogValue {
        let lv = LogValue.base(LogValueTag.bool_val);
        lv.b_val = v;
        return lv;
    }

    pub static fn fromChar(v: u21): LogValue {
        let lv = LogValue.base(LogValueTag.char_val);
        lv.c_val = v;
        return lv;
    }

    pub static fn fromI8(v: i8): LogValue {
        let lv = LogValue.base(LogValueTag.i8_val);
        lv.i_val = v;
        return lv;
    }

    pub static fn fromU8(v: u8): LogValue {
        let lv = LogValue.base(LogValueTag.u8_val);
        lv.u_val = v;
        return lv;
    }

    pub static fn fromI16(v: i16): LogValue {
        let lv = LogValue.base(LogValueTag.i16_val);
        lv.i_val = v;
        return lv;
    }

    pub static fn fromU16(v: u16): LogValue {
        let lv = LogValue.base(LogValueTag.u16_val);
        lv.u_val = v;
        return lv;
    }

    pub static fn fromI32(v: i32): LogValue {
        let lv = LogValue.base(LogValueTag.i32_val);
        lv.i_val = v;
        return lv;
    }

    pub static fn fromU32(v: u32): LogValue {
        let lv = LogValue.base(LogValueTag.u32_val);
        lv.u_val = v;
        return lv;
    }

    pub static fn fromI64(v: i64): LogValue {
        let lv = LogValue.base(LogValueTag.i64_val);
        lv.i_val = v;
        return lv;
    }

    pub static fn fromU64(v: u64): LogValue {
        let lv = LogValue.base(LogValueTag.u64_val);
        lv.u_val = v;
        return lv;
    }

    pub static fn fromI128(v: i128): LogValue {
        let lv = LogValue.base(LogValueTag.i128_val);
        lv.i_val = v;
        return lv;
    }

    pub static fn fromU128(v: u128): LogValue {
        let lv = LogValue.base(LogValueTag.u128_val);
        lv.u_val = v;
        return lv;
    }

    pub static fn fromIsize(v: isize): LogValue {
        let lv = LogValue.base(LogValueTag.isize_val);
        lv.i_val = v;
        return lv;
    }

    pub static fn fromUsize(v: usize): LogValue {
        let lv = LogValue.base(LogValueTag.usize_val);
        lv.u_val = v;
        return lv;
    }

    pub static fn fromF32(v: f32): LogValue {
        let lv = LogValue.base(LogValueTag.f32_val);
        lv.f_val = @floatCast(v);
        return lv;
    }

    pub static fn fromF64(v: f64): LogValue {
        let lv = LogValue.base(LogValueTag.f64_val);
        lv.f_val = v;
        return lv;
    }

    pub static fn fromStr(v: []const u8): LogValue {
        let lv = LogValue.base(LogValueTag.str_val);
        lv.s_val = v;
        return lv;
    }

    pub static fn fromBytes(v: []const u8, kind: BytesKind): LogValue {
        let lv = LogValue.base(LogValueTag.bytes_val);
        lv.s_val = v;
        lv.bytes_kind = kind;
        return lv;
    }

    pub static fn fromError(msg: []const u8): LogValue {
        let lv = LogValue.base(LogValueTag.err_val);
        lv.s_val = msg;
        return lv;
    }

    /// Returns `true` if this value represents `None`.
    pub fn isNone(): bool {
        return _.tag == LogValueTag.none_val;
    }

    /// Returns `true` if this value represents `()`.
    pub fn isUnit(): bool {
        return _.tag == LogValueTag.unit_val;
    }

    /// Value equality comparison.
    pub fn eql(other: LogValue): bool {
        if (_.tag != other.tag) {
            return false;
        }
        if (_.tag == LogValueTag.none_val || _.tag == LogValueTag.unit_val) { return true; }
        if (_.tag == LogValueTag.bool_val) { return _.b_val == other.b_val; }
        if (_.tag == LogValueTag.char_val) { return _.c_val == other.c_val; }
        if (_.tag == LogValueTag.f32_val || _.tag == LogValueTag.f64_val) { return _.f_val == other.f_val; }
        if (_.tag == LogValueTag.str_val || _.tag == LogValueTag.err_val) {
            return std.mem.eql(u8, _.s_val, other.s_val);
        }
        if (_.tag == LogValueTag.bytes_val) {
            return _.bytes_kind == other.bytes_kind && std.mem.eql(u8, _.s_val, other.s_val);
        }
        if (_.tag == LogValueTag.i8_val || _.tag == LogValueTag.i16_val
            || _.tag == LogValueTag.i32_val || _.tag == LogValueTag.i64_val
            || _.tag == LogValueTag.i128_val || _.tag == LogValueTag.isize_val)
        {
            return _.i_val == other.i_val;
        }
        return _.u_val == other.u_val;
    }

    /// Format this value as a human-readable string (caller owns returned slice).
    pub fn formatText(alloc: std.mem.Allocator): ![]u8 {
        if (_.tag == LogValueTag.none_val) { return try unsafe { alloc.dupe(u8, "None") }; }
        if (_.tag == LogValueTag.unit_val) { return try unsafe { alloc.dupe(u8, "()") }; }
        if (_.tag == LogValueTag.bool_val) {
            return try unsafe { alloc.dupe(u8, if (_.b_val) "true" else "false") };
        }
        if (_.tag == LogValueTag.char_val) {
            let enc: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(_.c_val, &enc) catch 1;
            return try unsafe { alloc.dupe(u8, enc[0..n]) };
        }
        if (_.tag == LogValueTag.i8_val || _.tag == LogValueTag.i16_val
            || _.tag == LogValueTag.i32_val || _.tag == LogValueTag.i64_val
            || _.tag == LogValueTag.i128_val || _.tag == LogValueTag.isize_val)
        {
            return try std.fmt.allocPrint(alloc, "{d}", .{ _.i_val });
        }
        if (_.tag == LogValueTag.u8_val || _.tag == LogValueTag.u16_val
            || _.tag == LogValueTag.u32_val || _.tag == LogValueTag.u64_val
            || _.tag == LogValueTag.u128_val || _.tag == LogValueTag.usize_val)
        {
            return try std.fmt.allocPrint(alloc, "{d}", .{ _.u_val });
        }
        if (_.tag == LogValueTag.f32_val || _.tag == LogValueTag.f64_val) {
            return try std.fmt.allocPrint(alloc, "{d}", .{ _.f_val });
        }
        if (_.tag == LogValueTag.str_val || _.tag == LogValueTag.err_val) {
            return try unsafe { alloc.dupe(u8, _.s_val) };
        }
        // bytes_val: hex encoding
        const hex_chars: []const u8 = "0123456789abcdef";
        let out = try unsafe { alloc.alloc(u8, _.s_val.len * 2) };
        for (i of 0.._.s_val.len) {
            const b = _.s_val[i];
            out[i * 2] = hex_chars[b >> 4];
            out[i * 2 + 1] = hex_chars[b & 0x0F];
        }
        return out;
    }

    /// Append this value as a JSON literal into `buf`.
    pub fn appendJson(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8)): !void {
        if (_.tag == LogValueTag.none_val || _.tag == LogValueTag.unit_val) {
            try buf.appendSlice(alloc, "null");
            return;
        }
        if (_.tag == LogValueTag.bool_val) {
            try buf.appendSlice(alloc, if (_.b_val) "true" else "false");
            return;
        }
        if (_.tag == LogValueTag.i8_val || _.tag == LogValueTag.i16_val
            || _.tag == LogValueTag.i32_val || _.tag == LogValueTag.i64_val
            || _.tag == LogValueTag.i128_val || _.tag == LogValueTag.isize_val)
        {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ _.i_val });
            defer { unsafe { alloc.free(s); } }
            try buf.appendSlice(alloc, s);
            return;
        }
        if (_.tag == LogValueTag.u8_val || _.tag == LogValueTag.u16_val
            || _.tag == LogValueTag.u32_val || _.tag == LogValueTag.u64_val
            || _.tag == LogValueTag.u128_val || _.tag == LogValueTag.usize_val)
        {
            const s = try std.fmt.allocPrint(alloc, "{d}", .{ _.u_val });
            defer { unsafe { alloc.free(s); } }
            try buf.appendSlice(alloc, s);
            return;
        }
        if (_.tag == LogValueTag.f32_val || _.tag == LogValueTag.f64_val) {
            if (std.math.isNan(_.f_val) || std.math.isInf(_.f_val)) {
                try buf.appendSlice(alloc, "null");
            } else {
                const s = try std.fmt.allocPrint(alloc, "{d}", .{ _.f_val });
                defer { unsafe { alloc.free(s); } }
                try buf.appendSlice(alloc, s);
            }
            return;
        }
        const txt = try _.formatText(alloc);
        defer { unsafe { alloc.free(txt); } }
        try appendJsonEscapedString(alloc, buf, txt);
    }
}

/// Append a JSON-quoted and escaped string to `buf`.
pub fn appendJsonEscapedString(
    alloc: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    s: []const u8,
): !void {
    try buf.append(alloc, '"');
    for (c of s) {
        if (c == '"') {
            try buf.appendSlice(alloc, "\\\"");
        } else if (c == '\\') {
            try buf.appendSlice(alloc, "\\\\");
        } else if (c == '\n') {
            try buf.appendSlice(alloc, "\\n");
        } else if (c == '\r') {
            try buf.appendSlice(alloc, "\\r");
        } else if (c == '\t') {
            try buf.appendSlice(alloc, "\\t");
        } else if (c < 0x20) {
            const esc = try std.fmt.allocPrint(alloc, "\\u00{x:0>2}", .{ c });
            defer { unsafe { alloc.free(esc); } }
            try buf.appendSlice(alloc, esc);
        } else {
            try buf.append(alloc, c);
        }
    }
    try buf.append(alloc, '"');
}
