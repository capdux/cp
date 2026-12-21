// Structured Debug serializer for `similar-asserts` (serde-style Debug formatting).
// Ported 1:1 from Rust `similar-asserts` 2.0.0 (`src/serde_impl.rs`).

const std = @import("std");

/// Structured serializer that renders values in Rust `Debug` / pretty `Debug` format.
pub struct DebugSerializer {
    alloc: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    pretty: bool,
    depth: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        buf: *std.ArrayListUnmanaged(u8),
        pretty: bool,
    ): DebugSerializer {
        return DebugSerializer{
            alloc: alloc,
            buf: buf,
            pretty: pretty,
            depth: 0,
        };
    }

    pub fn writeIndent(*_): !void {
        for (_i of 0.._.depth) { * = _i; try _.buf.appendSlice(_.alloc, "    "); }
    }

    pub fn serializeBool(*_, v: bool): !void { try _.buf.appendSlice(_.alloc, if (v) "true" else "false"); }

    pub fn serializeInt(*_, comptime T: type, v: T): !void {
        const s = try std.fmt.allocPrint(_.alloc, "{d}", .{v});
        defer { unsafe { _.alloc.free(s); } }
        try _.buf.appendSlice(_.alloc, s);
    }

    pub fn serializeFloat(*_, comptime T: type, v: T): !void {
        const s = try std.fmt.allocPrint(_.alloc, "{d}", .{v});
        defer { unsafe { _.alloc.free(s); } }
        try _.buf.appendSlice(_.alloc, s);
    }

    pub fn serializeChar(*_, c: u21): !void {
        try _.buf.append(_.alloc, '\'');
        if (c == '\n') {
            try _.buf.appendSlice(_.alloc, "\\n");
        } else if (c == '\r') {
            try _.buf.appendSlice(_.alloc, "\\r");
        } else if (c == '\t') {
            try _.buf.appendSlice(_.alloc, "\\t");
        } else if (c == '\\') {
            try _.buf.appendSlice(_.alloc, "\\\\");
        } else if (c == '\'') {
            try _.buf.appendSlice(_.alloc, "\\'");
        } else {
            let tmp: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(c, &tmp) catch 0;
            try _.buf.appendSlice(_.alloc, tmp[0..n]);
        }
        try _.buf.append(_.alloc, '\'');
    }

    pub fn serializeStr(*_, s: []const u8): !void {
        try _.buf.append(_.alloc, '"');
        for (b of s) {
            switch (b) {
                '"' => try _.buf.appendSlice(_.alloc, "\\\""),
                '\\' => try _.buf.appendSlice(_.alloc, "\\\\"),
                '\n' => try _.buf.appendSlice(_.alloc, "\\n"),
                '\r' => try _.buf.appendSlice(_.alloc, "\\r"),
                '\t' => try _.buf.appendSlice(_.alloc, "\\t"),
                else => {
                    if (b < 0x20 || b == 0x7f) {
                        const esc = try std.fmt.allocPrint(_.alloc, "\\x{x:0>2}", .{b});
                        defer { unsafe { _.alloc.free(esc); } }
                        try _.buf.appendSlice(_.alloc, esc);
                    } else {
                        try _.buf.append(_.alloc, b);
                    }
                },
            }
        }
        try _.buf.append(_.alloc, '"');
    }

    pub fn serializeBytes(*_, bytes: []const u8): !void {
        let seq = _.beginSeq();
        for (b of bytes) {
            try seq.serializeElement(u8, b);
        }
        try seq.end();
    }

    pub fn serializeNone(*_): !void { try _.buf.appendSlice(_.alloc, "None"); }
    pub fn serializeUnit(*_): !void { try _.buf.appendSlice(_.alloc, "()"); }
    pub fn serializeUnitStruct(*_, name: []const u8): !void { try _.buf.appendSlice(_.alloc, name); }
    pub fn serializeUnitVariant(*_, variant: []const u8): !void { try _.buf.appendSlice(_.alloc, variant); }

    pub fn serializeSome(*_, comptime T: type, value: T): !void {
        let tup = try _.beginTupleStruct("Some");
        try tup.serializeField(T, value);
        try tup.end();
    }

    pub fn serializeNewtypeStruct(*_, name: []const u8, comptime T: type, value: T): !void {
        let tup = try _.beginTupleStruct(name);
        try tup.serializeField(T, value);
        try tup.end();
    }

    pub fn beginSeq(*_): SeqSerializer { return SeqSerializer{ ser: _, count: 0 }; }
    pub fn beginTuple(*_): !TupleSerializer { return _.beginTupleStruct(""); }
    pub fn beginMap(*_): MapSerializer { return MapSerializer{ ser: _, count: 0 }; }

    pub fn beginTupleStruct(*_, name: []const u8): !TupleSerializer {
        try _.buf.appendSlice(_.alloc, name);
        return TupleSerializer{ ser: _, has_name: name.len > 0, count: 0 };
    }

    pub fn beginStruct(*_, name: []const u8): !StructSerializer {
        try _.buf.appendSlice(_.alloc, name);
        return StructSerializer{ ser: _, has_name: name.len > 0, count: 0 };
    }

    /// Recursively serializes any CP value using comptime type reflection.
    pub fn serializeAny(*_, comptime T: type, value: T): !void {
        const info = @typeInfo(T);
        switch (info) {
            .void => try _.serializeUnit(),
            .bool => try _.serializeBool(value),
            .int, .comptime_int => try _.serializeInt(T, value),
            .float, .comptime_float => try _.serializeFloat(T, value),
            .optional => |opt| {
                if (v := value) {
                    try _.serializeSome(opt.child, v);
                } else {
                    try _.serializeNone();
                }
            },
            .@"enum" => try _.serializeUnitVariant(@tagName(value)),
            .pointer => |ptr| {
                if (ptr.size == .slice) {
                    if (ptr.child == u8) {
                        try _.serializeStr(value);
                    } else {
                        let seq = _.beginSeq();
                        for (item of value) {
                            try seq.serializeElement(ptr.child, item);
                        }
                        try seq.end();
                    }
                } else if (ptr.size == .one) {
                    const child_info = @typeInfo(ptr.child);
                    switch (child_info) {
                        .array => |arr| {
                            if (arr.child == u8) {
                                try _.serializeStr(value[0..]);
                            } else {
                                let seq = _.beginSeq();
                                for (item of value.*) {
                                    try seq.serializeElement(arr.child, item);
                                }
                                try seq.end();
                            }
                        },
                        else => try _.serializeAny(ptr.child, value.*),
                    }
                } else {
                    const s = try std.fmt.allocPrint(_.alloc, "{any}", .{value});
                    defer { unsafe { _.alloc.free(s); } }
                    try _.buf.appendSlice(_.alloc, s);
                }
            },
            .array => |arr| {
                if (arr.child == u8) {
                    try _.serializeStr(value[0..]);
                } else {
                    let seq = _.beginSeq();
                    for (item of value) {
                        try seq.serializeElement(arr.child, item);
                    }
                    try seq.end();
                }
            },
            .@"struct" => |st| {
                if (st.is_tuple) {
                    let tup = try _.beginTuple();
                    inline for (fi of 0..st.field_names.len) {
                        try tup.serializeField(st.field_types[fi], @field(value, st.field_names[fi]));
                    }
                    try tup.end();
                } else {
                    let s_ser = try _.beginStruct(shortTypeName(@typeName(T)));
                    inline for (fi of 0..st.field_names.len) {
                        try s_ser.serializeField(st.field_names[fi], st.field_types[fi], @field(value, st.field_names[fi]));
                    }
                    try s_ser.end();
                }
            },
            else => {
                const s = try std.fmt.allocPrint(_.alloc, "{any}", .{value});
                defer { unsafe { _.alloc.free(s); } }
                try _.buf.appendSlice(_.alloc, s);
            },
        }
    }
}

/// Sequence (`[a, b, c]`) serializer.
pub struct SeqSerializer {
    ser: *DebugSerializer,
    count: usize,

    pub fn serializeElement(*_, comptime T: type, value: T): !void {
        if (_.count == 0) {
            try _.ser.buf.append(_.ser.alloc, '[');
            if (_.ser.pretty) {
                try _.ser.buf.append(_.ser.alloc, '\n');
                _.ser.depth += 1;
            }
        } else {
            try _.ser.buf.appendSlice(_.ser.alloc, if (_.ser.pretty) ",\n" else ", ");
        }
        if (_.ser.pretty) {
            try _.ser.writeIndent();
        }
        try _.ser.serializeAny(T, value);
        _.count += 1;
    }

    pub fn end(*_): !void {
        if (_.count == 0) {
            try _.ser.buf.appendSlice(_.ser.alloc, "[]");
        } else {
            if (_.ser.pretty) {
                try _.ser.buf.appendSlice(_.ser.alloc, ",\n");
                _.ser.depth -= 1;
                try _.ser.writeIndent();
            }
            try _.ser.buf.append(_.ser.alloc, ']');
        }
    }
}

/// Tuple / tuple-struct (`Name(a, b)`) serializer.
pub struct TupleSerializer {
    ser: *DebugSerializer,
    has_name: bool,
    count: usize,

    pub fn serializeField(*_, comptime T: type, value: T): !void {
        if (_.count == 0) {
            try _.ser.buf.append(_.ser.alloc, '(');
            if (_.ser.pretty) {
                try _.ser.buf.append(_.ser.alloc, '\n');
                _.ser.depth += 1;
            }
        } else {
            try _.ser.buf.appendSlice(_.ser.alloc, if (_.ser.pretty) ",\n" else ", ");
        }
        if (_.ser.pretty) {
            try _.ser.writeIndent();
        }
        try _.ser.serializeAny(T, value);
        _.count += 1;
    }

    pub fn end(*_): !void {
        if (_.count == 0) {
            if (!_.has_name) {
                try _.ser.buf.appendSlice(_.ser.alloc, "()");
            }
        } else {
            if (_.ser.pretty) {
                try _.ser.buf.appendSlice(_.ser.alloc, ",\n");
                _.ser.depth -= 1;
                try _.ser.writeIndent();
            } else if (!_.has_name && _.count == 1) {
                try _.ser.buf.append(_.ser.alloc, ',');
            }
            try _.ser.buf.append(_.ser.alloc, ')');
        }
    }
}

/// Map (`{k: v}`) serializer.
pub struct MapSerializer {
    ser: *DebugSerializer,
    count: usize,

    pub fn serializeEntry(*_, comptime K: type, key: K, comptime V: type, value: V): !void {
        if (_.count == 0) {
            try _.ser.buf.append(_.ser.alloc, '{');
            if (_.ser.pretty) {
                try _.ser.buf.append(_.ser.alloc, '\n');
                _.ser.depth += 1;
            }
        } else {
            try _.ser.buf.appendSlice(_.ser.alloc, if (_.ser.pretty) ",\n" else ", ");
        }
        if (_.ser.pretty) {
            try _.ser.writeIndent();
        }
        try _.ser.serializeAny(K, key);
        try _.ser.buf.appendSlice(_.ser.alloc, ": ");
        try _.ser.serializeAny(V, value);
        _.count += 1;
    }

    pub fn end(*_): !void {
        if (_.count == 0) {
            try _.ser.buf.appendSlice(_.ser.alloc, "{}");
        } else {
            if (_.ser.pretty) {
                try _.ser.buf.appendSlice(_.ser.alloc, ",\n");
                _.ser.depth -= 1;
                try _.ser.writeIndent();
            }
            try _.ser.buf.append(_.ser.alloc, '}');
        }
    }
}

/// Struct (`Name { field: val }`) serializer.
pub struct StructSerializer {
    ser: *DebugSerializer,
    has_name: bool,
    count: usize,

    pub fn serializeField(*_, key: []const u8, comptime T: type, value: T): !void {
        if (_.count == 0) {
            if (_.has_name) {
                try _.ser.buf.appendSlice(_.ser.alloc, " {");
            } else {
                try _.ser.buf.append(_.ser.alloc, '{');
            }
            if (_.ser.pretty) {
                try _.ser.buf.append(_.ser.alloc, '\n');
                _.ser.depth += 1;
            } else {
                try _.ser.buf.append(_.ser.alloc, ' ');
            }
        } else {
            try _.ser.buf.appendSlice(_.ser.alloc, if (_.ser.pretty) ",\n" else ", ");
        }
        if (_.ser.pretty) {
            try _.ser.writeIndent();
        }
        try _.ser.buf.appendSlice(_.ser.alloc, key);
        try _.ser.buf.appendSlice(_.ser.alloc, ": ");
        try _.ser.serializeAny(T, value);
        _.count += 1;
    }

    pub fn end(*_): !void {
        if (_.count == 0) {
            if (!_.has_name) {
                try _.ser.buf.appendSlice(_.ser.alloc, "{}");
            }
        } else {
            if (_.ser.pretty) {
                try _.ser.buf.appendSlice(_.ser.alloc, ",\n");
                _.ser.depth -= 1;
                try _.ser.writeIndent();
                try _.ser.buf.append(_.ser.alloc, '}');
            } else {
                try _.ser.buf.appendSlice(_.ser.alloc, " }");
            }
        }
    }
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
    return if (found) full[last_dot + 1 ..] else full;
}

/// Serializes `value` into a newly allocated Rust-Debug-formatted string.
pub fn formatSerdeDebug(
    comptime T: type,
    alloc: std.mem.Allocator,
    value: T,
    pretty: bool,
): ![]u8 {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    let ser = DebugSerializer.init(alloc, &buf, pretty);
    try ser.serializeAny(T, value);
    return try buf.toOwnedSlice(alloc);
}
