// Source: crates.io/serde_fmt@1.1.0 (https://github.com/KodrAus/serde_fmt.git, Apache-2.0 OR MIT) | Upstream LOC: 502 -> CP LOC: 584 (116.3%)
// Lightweight Debug/Display formatter for structured and serializable values.

const std = @import("std");

/// Error returned when formatting or serialization fails.
pub enum FmtError { FormatFailed, CustomError, OutOfMemory }

/// Error descriptor matching upstream `serde_fmt::Error`.
pub struct Error {
    kind: FmtError = .FormatFailed;
    detail: []const u8 = "failed to serialize to a standard formatter";

    pub static fn init(): Error { return .{}; }
    pub static fn custom(msg: []const u8): Error { return .{ .kind = .CustomError, .detail = msg }; }
    pub fn message(): []const u8 { return _.detail; }
}

/// Formatting options mirroring `std::fmt::Formatter` (`{:?}` vs `{:#?}`).
pub struct FormatOptions {
    alternate: bool = false;
    indent_spaces: usize = 4;
    escape_non_ascii: bool = false;

    pub static fn compact(): FormatOptions { return .{ .alternate = false, .indent_spaces = 4, .escape_non_ascii = false }; }
    pub static fn pretty(): FormatOptions { return .{ .alternate = true, .indent_spaces = 4, .escape_non_ascii = false }; }
    pub static fn prettyWithIndent(spaces: usize): FormatOptions { return .{ .alternate = true, .indent_spaces = spaces, .escape_non_ascii = false }; }
}

/// Buffered formatter sink supporting compact and pretty-printed Debug output.
pub struct FmtBuffer {
    buf: std.ArrayList(u8);
    allocator: std.mem.Allocator;
    options: FormatOptions;
    depth: usize = 0;

    pub static fn init(allocator: std.mem.Allocator, options: FormatOptions): FmtBuffer {
        return .{ .buf = std.ArrayList(u8).empty, .allocator = allocator, .options = options, .depth = 0 };
    }
    pub fn deinit(*_) { _.buf.deinit(_.allocator); }
    pub fn asSlice(): []const u8 { return _.buf.items; }
    pub fn toOwnedSlice(*_): ([]u8)! { return _.buf.toOwnedSlice(_.allocator); }
    pub fn clear(*_) { _.buf.clearRetainingCapacity(); _.depth = 0; }
    pub fn writeStr(*_, s: []const u8): (void)! { try _.buf.appendSlice(_.allocator, s); }
    pub fn writeByte(*_, b: u8): (void)! { try _.buf.append(_.allocator, b); }
    pub fn writeIndent(*_): (void)! {
        const total = _.depth * _.options.indent_spaces;
        for (idx of 0..total) {
            * = idx;
            try _.buf.append(_.allocator, ' ');
        }
    }
    pub fn writeEscapedChar(*_, cp: u21): (void)! {
        try _.writeByte('\'');
        try _.writeEscapedCodepoint(cp, true);
        try _.writeByte('\'');
    }

    pub fn writeEscapedStr(*_, s: []const u8): (void)! {
        try _.writeByte('"');
        let i: usize = 0;
        while (i < s.len) {
            const b = s[i];
            if (b < 0x80) {
                try _.writeEscapedCodepoint(@as(u21, b), false);
                i += 1;
            } else {
                const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 1;
                if (i + seq_len <= s.len) {
                    const cp = std.unicode.utf8Decode(s[i .. i + seq_len]) catch @as(u21, b);
                    if (_.options.escape_non_ascii) {
                        try _.writeUnicodeEscape(cp);
                    } else {
                        try _.writeStr(s[i .. i + seq_len]);
                    }
                    i += seq_len;
                } else {
                    try _.writeUnicodeEscape(@as(u21, b));
                    i += 1;
                }
            }
        }
        try _.writeByte('"');
    }

    fn writeEscapedCodepoint(*_, cp: u21, is_char_lit: bool): (void)! {
        switch (cp) {
            '\t' => try _.writeStr("\\t"),
            '\r' => try _.writeStr("\\r"),
            '\n' => try _.writeStr("\\n"),
            '\\' => try _.writeStr("\\\\"),
            '\'' => try _.writeStr(if (is_char_lit) "\\'" else "'"),
            '"' => try _.writeStr(if (!is_char_lit) "\\\"" else "\""),
            else => {
                if (cp >= 0x20 and cp <= 0x7E) {
                    try _.writeByte(@intCast(cp));
                } else if (cp < 0x20 or cp == 0x7F or _.options.escape_non_ascii) {
                    try _.writeUnicodeEscape(cp);
                } else {
                    let utf8_buf: [4]u8 = undefined;
                    const len = std.unicode.utf8Encode(cp, &utf8_buf) catch 0;
                    if (len > 0) try _.writeStr(utf8_buf[0..len]) else try _.writeUnicodeEscape(cp);
                }
            },
        }
    }

    fn writeUnicodeEscape(*_, cp: u21): (void)! {
        let tmp: [16]u8 = undefined;
        const slice = std.fmt.bufPrint(&tmp, "\\u{{{x}}}", .{cp}) catch return error.FormatFailed;
        try _.writeStr(slice);
    }

    pub fn writeSigned(*_, val: i128): (void)! {
        let tmp: [48]u8 = undefined;
        const slice = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return error.FormatFailed;
        try _.writeStr(slice);
    }

    pub fn writeUnsigned(*_, val: u128): (void)! {
        let tmp: [48]u8 = undefined;
        const slice = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return error.FormatFailed;
        try _.writeStr(slice);
    }

    pub fn writeFloat(*_, val: f64): (void)! {
        if (std.math.isNan(val)) {
            try _.writeStr("NaN");
            return;
        }
        if (std.math.isPositiveInf(val)) {
            try _.writeStr("inf");
            return;
        }
        if (std.math.isNegativeInf(val)) {
            try _.writeStr("-inf");
            return;
        }
        let tmp: [64]u8 = undefined;
        const slice = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return error.FormatFailed;
        try _.writeStr(slice);
        let has_dot = false;
        for (c of slice) {
            if (c == '.' or c == 'e' or c == 'E') {
                has_dot = true;
                break;
            }
        }
        if (!has_dot) try _.writeStr(".0");
    }
}

/// Core Serializer-like formatter matching upstream `serde_fmt::Formatter`.
pub struct Formatter {
    out: *FmtBuffer;

    pub static fn init(out: *FmtBuffer): Formatter {
        return .{ .out = out };
    }

    pub fn serializeBool(*_, v: bool): (void)! { try _.out.writeStr(if (v) "true" else "false"); }
    pub fn serializeI8(*_, v: i8): (void)! { try _.out.writeSigned(@as(i128, v)); }
    pub fn serializeI16(*_, v: i16): (void)! { try _.out.writeSigned(@as(i128, v)); }
    pub fn serializeI32(*_, v: i32): (void)! { try _.out.writeSigned(@as(i128, v)); }
    pub fn serializeI64(*_, v: i64): (void)! { try _.out.writeSigned(@as(i128, v)); }
    pub fn serializeI128(*_, v: i128): (void)! { try _.out.writeSigned(v); }
    pub fn serializeU8(*_, v: u8): (void)! { try _.out.writeUnsigned(@as(u128, v)); }
    pub fn serializeU16(*_, v: u16): (void)! { try _.out.writeUnsigned(@as(u128, v)); }
    pub fn serializeU32(*_, v: u32): (void)! { try _.out.writeUnsigned(@as(u128, v)); }
    pub fn serializeU64(*_, v: u64): (void)! { try _.out.writeUnsigned(@as(u128, v)); }
    pub fn serializeU128(*_, v: u128): (void)! { try _.out.writeUnsigned(v); }
    pub fn serializeF32(*_, v: f32): (void)! { try _.out.writeFloat(@as(f64, v)); }
    pub fn serializeF64(*_, v: f64): (void)! { try _.out.writeFloat(v); }
    pub fn serializeChar(*_, v: u21): (void)! { try _.out.writeEscapedChar(v); }
    pub fn serializeStr(*_, v: []const u8): (void)! { try _.out.writeEscapedStr(v); }
    pub fn collectStr(*_, v: []const u8): (void)! { try _.out.writeStr(v); }

    pub fn serializeBytes(*_, v: []const u8): (void)! {
        let seq = try _.serializeSeq(v.len);
        for (b of v) try seq.serializeElement(b);
        try seq.end();
    }

    pub fn serializeNone(*_): (void)! { try _.out.writeStr("None"); }
    pub fn serializeSome(*_, v: anytype): (void)! {
        try _.out.writeStr("Some(");
        try _.serializeValue(v);
        try _.out.writeByte(')');
    }
    pub fn serializeUnit(*_): (void)! { try _.out.writeStr("()"); }

    pub fn serializeUnitStruct(*_, name: []const u8): (void)! {
        let t = try _.serializeTupleStruct(name, 0);
        try t.end();
    }

    pub fn serializeUnitVariant(*_, _name: []const u8, _idx: u32, variant: []const u8): (void)! {
        let t = try _.serializeTupleStruct(variant, 0);
        try t.end();
    }

    pub fn serializeNewtypeStruct(*_, name: []const u8, v: anytype): (void)! {
        let t = try _.serializeTupleStruct(name, 1);
        try t.serializeField(v);
        try t.end();
    }

    pub fn serializeNewtypeVariant(*_, _name: []const u8, _idx: u32, variant: []const u8, v: anytype): (void)! {
        let t = try _.serializeTupleStruct(variant, 1);
        try t.serializeField(v);
        try t.end();
    }

    pub fn serializeSeq(*_, _len: usize?): (DebugSeq)! { return DebugSeq.begin(_.out); }
    pub fn serializeTuple(*_, _len: usize): (DebugTuple)! { return DebugTuple.begin(_.out, ""); }
    pub fn serializeTupleStruct(*_, name: []const u8, _len: usize): (DebugTupleStruct)! { return DebugTupleStruct.begin(_.out, name); }
    pub fn serializeTupleVariant(*_, _name: []const u8, _idx: u32, variant: []const u8, _len: usize): (DebugTupleVariant)! { return DebugTupleVariant.begin(_.out, variant); }
    pub fn serializeMap(*_, _len: usize?): (DebugMap)! { return DebugMap.begin(_.out); }
    pub fn serializeStruct(*_, name: []const u8, _len: usize): (DebugStruct)! { return DebugStruct.begin(_.out, name); }
    pub fn serializeStructVariant(*_, _name: []const u8, _idx: u32, variant: []const u8, _len: usize): (DebugStructVariant)! { return DebugStructVariant.begin(_.out, variant); }

    /// Format any CP/Zig value using compile-time reflection or custom `serialize` method.
    pub fn serializeValue(*_, v: anytype): (void)! {
        const T = @TypeOf(v);
        const info = @typeInfo(T);
        switch (info) {
            .bool => try _.serializeBool(v),
            .int => |int_info| {
                if (int_info.signedness == .signed) try _.out.writeSigned(@as(i128, v)) else try _.out.writeUnsigned(@as(u128, v));
            },
            .comptime_int => try _.out.writeSigned(@as(i128, v)),
            .float => try _.out.writeFloat(@as(f64, v)),
            .comptime_float => try _.out.writeFloat(@as(f64, v)),
            .void => try _.serializeUnit(),
            .null => try _.serializeNone(),
            .optional => {
                if (inner := v) try _.serializeSome(inner) else try _.serializeNone();
            },
            .@"enum" => try _.out.writeStr(@tagName(v)),
            .pointer => |ptr| {
                if (ptr.size == .slice) {
                    if (ptr.child == u8) {
                        try _.serializeStr(v);
                    } else {
                        let seq = try _.serializeSeq(v.len);
                        for (item of v) try seq.serializeElement(item);
                        try seq.end();
                    }
                } else if (ptr.size == .one) {
                    const child_info = @typeInfo(ptr.child);
                    if (child_info == .array and child_info.array.child == u8) {
                        try _.serializeStr(v[0..]);
                    } else {
                        try _.serializeValue(v.*);
                    }
                } else {
                    try _.out.writeStr("<ptr>");
                }
            },
            .array => |arr| {
                if (arr.child == u8) {
                    try _.serializeStr(v[0..]);
                } else {
                    let seq = try _.serializeSeq(arr.len);
                    for (item of v) try seq.serializeElement(item);
                    try seq.end();
                }
            },
            .@"struct" => |st| {
                if (@hasDecl(T, "serialize")) {
                    try v.serialize(_);
                    return;
                }
                if (st.is_tuple) {
                    let tup = try _.serializeTuple(st.field_names.len);
                    inline for (fi of 0..st.field_names.len) {
                        try tup.serializeElement(@field(v, st.field_names[fi]));
                    }
                    try tup.end();
                } else {
                    const name = shortTypeName(@typeName(T));
                    let ds = try _.serializeStruct(name, st.field_names.len);
                    inline for (fi of 0..st.field_names.len) {
                        try ds.serializeField(st.field_names[fi], @field(v, st.field_names[fi]));
                    }
                    try ds.end();
                }
            },
            .@"union" => |un| {
                if (@hasDecl(T, "serialize")) {
                    try v.serialize(_);
                    return;
                }
                if (un.tag_type != null) {
                    const active = std.meta.activeTag(v);
                    inline for (fi of 0..un.field_names.len) {
                        if (std.mem.eql(u8, @tagName(active), un.field_names[fi])) {
                            if (un.field_types[fi] == void) {
                                try _.serializeUnitVariant("", 0, un.field_names[fi]);
                            } else {
                                try _.serializeNewtypeVariant("", 0, un.field_names[fi], @field(v, un.field_names[fi]));
                            }
                            break;
                        }
                    }
                } else {
                    try _.out.writeStr("<union>");
                }
            },
            else => try _.out.writeStr("<value>"),
        }
    }
}

/// Sequence formatter (`[a, b, c]`).
pub struct DebugSeq {
    out: *FmtBuffer;
    has_fields: bool = false;

    pub static fn begin(out: *FmtBuffer): (DebugSeq)! {
        try out.writeByte('[');
        return .{ .out = out, .has_fields = false };
    }

    pub fn serializeElement(*_, v: anytype): (void)! {
        if (_.out.options.alternate) {
            if (!_.has_fields) {
                try _.out.writeByte('\n');
                _.out.depth += 1;
            }
            try _.out.writeIndent();
            let f = Formatter.init(_.out);
            try f.serializeValue(v);
            try _.out.writeStr(",\n");
        } else {
            if (_.has_fields) try _.out.writeStr(", ");
            let f = Formatter.init(_.out);
            try f.serializeValue(v);
        }
        _.has_fields = true;
    }

    pub fn end(*_): (void)! {
        if (_.out.options.alternate and _.has_fields) {
            _.out.depth -= 1;
            try _.out.writeIndent();
        }
        try _.out.writeByte(']');
    }
}

/// Tuple formatter (`(a, b)` or `Name(a, b)`).
pub struct DebugTuple {
    out: *FmtBuffer;
    name: []const u8;
    fields: usize = 0;

    pub static fn begin(out: *FmtBuffer, name: []const u8): (DebugTuple)! {
        try out.writeStr(name);
        return .{ .out = out, .name = name, .fields = 0 };
    }

    pub fn serializeElement(*_, v: anytype): (void)! { try _.writeField(v); }
    pub fn field(*_, v: anytype): (void)! { try _.writeField(v); }

    fn writeField(*_, v: anytype): (void)! {
        if (_.fields == 0) {
            try _.out.writeByte('(');
            if (_.out.options.alternate) {
                try _.out.writeByte('\n');
                _.out.depth += 1;
            }
        }
        if (_.out.options.alternate) {
            try _.out.writeIndent();
            let f = Formatter.init(_.out);
            try f.serializeValue(v);
            try _.out.writeStr(",\n");
        } else {
            if (_.fields > 0) try _.out.writeStr(", ");
            let f = Formatter.init(_.out);
            try f.serializeValue(v);
        }
        _.fields += 1;
    }

    pub fn end(*_): (void)! {
        if (_.fields > 0) {
            if (_.out.options.alternate) {
                _.out.depth -= 1;
                try _.out.writeIndent();
            } else if (_.fields == 1 and _.name.len == 0) {
                try _.out.writeByte(',');
            }
            try _.out.writeByte(')');
        } else if (_.name.len == 0) {
            try _.out.writeStr("()");
        }
    }
}

/// Tuple struct formatter (`Name(a, b)` or `Name`).
pub struct DebugTupleStruct {
    inner: DebugTuple;

    pub static fn begin(out: *FmtBuffer, name: []const u8): (DebugTupleStruct)! {
        return .{ .inner = try DebugTuple.begin(out, name) };
    }

    pub fn serializeField(*_, v: anytype): (void)! { try _.inner.field(v); }
    pub fn end(*_): (void)! { try _.inner.end(); }
}

/// Tuple variant formatter (`Variant(a, b)`).
pub struct DebugTupleVariant {
    inner: DebugTuple;

    pub static fn begin(out: *FmtBuffer, variant: []const u8): (DebugTupleVariant)! {
        return .{ .inner = try DebugTuple.begin(out, variant) };
    }

    pub fn serializeField(*_, v: anytype): (void)! { try _.inner.field(v); }
    pub fn end(*_): (void)! { try _.inner.end(); }
}

/// Struct formatter (`Name { field: val }` or `Name`).
pub struct DebugStruct {
    out: *FmtBuffer;
    has_fields: bool = false;

    pub static fn begin(out: *FmtBuffer, name: []const u8): (DebugStruct)! {
        try out.writeStr(name);
        return .{ .out = out, .has_fields = false };
    }

    pub fn serializeField(*_, k: []const u8, v: anytype): (void)! {
        if (!_.has_fields) {
            if (_.out.options.alternate) {
                try _.out.writeStr(" {\n");
                _.out.depth += 1;
            } else {
                try _.out.writeStr(" { ");
            }
        } else if (!_.out.options.alternate) {
            try _.out.writeStr(", ");
        }
        if (_.out.options.alternate) try _.out.writeIndent();
        try _.out.writeStr(k);
        try _.out.writeStr(": ");
        let f = Formatter.init(_.out);
        try f.serializeValue(v);
        if (_.out.options.alternate) try _.out.writeStr(",\n");
        _.has_fields = true;
    }

    pub fn end(*_): (void)! {
        if (_.has_fields) {
            if (_.out.options.alternate) {
                _.out.depth -= 1;
                try _.out.writeIndent();
                try _.out.writeByte('}');
            } else {
                try _.out.writeStr(" }");
            }
        }
    }
}

/// Struct variant formatter (`Variant { field: val }`).
pub struct DebugStructVariant {
    inner: DebugStruct;

    pub static fn begin(out: *FmtBuffer, variant: []const u8): (DebugStructVariant)! {
        return .{ .inner = try DebugStruct.begin(out, variant) };
    }

    pub fn serializeField(*_, k: []const u8, v: anytype): (void)! { try _.inner.serializeField(k, v); }
    pub fn end(*_): (void)! { try _.inner.end(); }
}

/// Map formatter (`{k: v, ...}`).
pub struct DebugMap {
    out: *FmtBuffer;
    has_entries: bool = false;

    pub static fn begin(out: *FmtBuffer): (DebugMap)! {
        try out.writeByte('{');
        return .{ .out = out, .has_entries = false };
    }

    pub fn serializeKey(*_, k: anytype): (void)! {
        if (_.out.options.alternate) {
            if (!_.has_entries) {
                try _.out.writeByte('\n');
                _.out.depth += 1;
            }
            try _.out.writeIndent();
        } else if (_.has_entries) {
            try _.out.writeStr(", ");
        }
        let f = Formatter.init(_.out);
        try f.serializeValue(k);
        try _.out.writeStr(": ");
    }

    pub fn serializeValue(*_, v: anytype): (void)! {
        let f = Formatter.init(_.out);
        try f.serializeValue(v);
        if (_.out.options.alternate) try _.out.writeStr(",\n");
        _.has_entries = true;
    }

    pub fn serializeEntry(*_, k: anytype, v: anytype): (void)! {
        try _.serializeKey(k);
        try _.serializeValue(v);
    }

    pub fn end(*_): (void)! {
        if (_.out.options.alternate and _.has_entries) {
            _.out.depth -= 1;
            try _.out.writeIndent();
        }
        try _.out.writeByte('}');
    }
}

/// Wrapper returned by `toDebug(v)` supporting compact and pretty formatting.
pub fn ToDebug(comptime T: type): type {
    return struct {
        value: T;

        pub fn format(out: *FmtBuffer): (void)! {
            let f = Formatter.init(out);
            f.serializeValue(_.value) catch {
                try out.writeStr("<failed to serialize to a standard formatter>");
            };
        }

        pub fn toString(allocator: std.mem.Allocator): ([]u8)! {
            let buf = FmtBuffer.init(allocator, FormatOptions.compact());
            errdefer buf.deinit();
            try _.format(&buf);
            return buf.toOwnedSlice();
        }

        pub fn toStringPretty(allocator: std.mem.Allocator): ([]u8)! {
            let buf = FmtBuffer.init(allocator, FormatOptions.pretty());
            errdefer buf.deinit();
            try _.format(&buf);
            return buf.toOwnedSlice();
        }
    };
}

/// Treat any value like a `Debug`-formattable object.
pub fn toDebug(v: anytype): ToDebug(@TypeOf(v)) {
    return .{ .value = v };
}

/// Format a value into a `FmtBuffer`.
pub fn toWriter(v: anytype, out: *FmtBuffer): (void)! {
    const dbg = toDebug(v);
    try dbg.format(out);
}

/// Format a value into an owned compact Debug string.
pub fn toString(allocator: std.mem.Allocator, v: anytype): ([]u8)! {
    const dbg = toDebug(v);
    return dbg.toString(allocator);
}

/// Format a value into an owned pretty-printed (`{:#?}`) Debug string.
pub fn toStringPretty(allocator: std.mem.Allocator, v: anytype): ([]u8)! {
    const dbg = toDebug(v);
    return dbg.toStringPretty(allocator);
}

fn shortTypeName(full: []const u8): []const u8 {
    let last_dot: usize = 0;
    let found = false;
    for (i of 0..full.len) {
        if (full[i] == '.') {
            last_dot = i;
            found = true;
        }
    }
    if (found and last_dot + 1 < full.len) return full[last_dot + 1 ..];
    return full;
}
