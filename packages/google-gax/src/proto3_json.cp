// packages/google-gax/src/proto3_json.cp
// Complete Proto3-JSON canonical serialization/deserialization engine (`src/protobuf.js` + `fallbackRest.js`):
// 64-bit integer string encoding, base64 bytes, enum name/number mapping, default-value omission,
// camelCase/snake_case key conversion, and JSON object writer/reader.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { trim, eqIgnoreCase } from "cap:ascii";
import { Base64 } from "cap:encoding";
import { camelToSnakeCase, snakeToCamelCase } from "./services_iam_loc.cp";

/// Options controlling Proto3-JSON canonical serialization (`protobufjs` `IConversionOptions`).
pub struct Proto3JsonOptions {
    pub longsAsStrings: bool = true;
    pub enumsAsStrings: bool = true;
    pub bytesAsBase64: bool = true;
    pub emitDefaults: bool = false;
    pub useProtoNames: bool = false; // false = lowerCamelCase (Proto3 JSON spec), true = snake_case
    pub ignoreUnknownFields: bool = true;
}

/// Scalar/composite value kinds in Proto3-JSON mapping.
pub enum P3Kind {
    Null = 0,
    Bool = 1,
    Int32 = 2,
    UInt32 = 3,
    Int64 = 4,
    UInt64 = 5,
    Float64 = 6,
    String = 7,
    Bytes = 8,
    EnumVal = 9,
    RawJson = 10,
}

/// Single Proto3-JSON field entry.
pub struct P3Field {
    pub protoName: string = "";
    pub kind: P3Kind = P3Kind.Null;
    pub boolVal: bool = false;
    pub i64Val: i64 = 0;
    pub u64Val: u64 = 0;
    pub f64Val: f64 = 0.0;
    pub strVal: string = "";
    pub bytesVal: []const u8 = "";
    pub enumName: string = "";
    pub enumNumber: i32 = 0;

    pub fn isDefaultValue(): bool {
        return switch (_.kind) {
            P3Kind.Null => true,
            P3Kind.Bool => !_.boolVal,
            P3Kind.Int32, P3Kind.Int64 => _.i64Val == 0,
            P3Kind.UInt32, P3Kind.UInt64 => _.u64Val == 0,
            P3Kind.Float64 => _.f64Val == 0.0,
            P3Kind.String, P3Kind.RawJson => _.strVal.len == 0,
            P3Kind.Bytes => _.bytesVal.len == 0,
            P3Kind.EnumVal => _.enumNumber == 0,
        };
    }
}

/// Proto3-JSON object container supporting canonical serialization & field lookup.
pub struct Proto3JsonObject {
    pub fields: ManagedVec<P3Field>? = null;

    pub static fn init(): Proto3JsonObject {
        return Proto3JsonObject{ fields: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.fields != null) {
            const v = &_.fields.?;
            v.deinit();
            _.fields = null;
        }
    }

    fn pushField(*_, alloc: std.mem.Allocator, f: P3Field): void! {
        if (_.fields == null) {
            _.fields = ManagedVec<P3Field>.init(alloc);
        }
        const v = &_.fields.?;
        try v.push(f);
    }

    pub fn setBool(*_, alloc: std.mem.Allocator, protoName: string, v: bool): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.Bool, boolVal: v });
    }

    pub fn setInt32(*_, alloc: std.mem.Allocator, protoName: string, v: i32): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.Int32, i64Val: i64(v) });
    }

    pub fn setUInt32(*_, alloc: std.mem.Allocator, protoName: string, v: u32): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.UInt32, u64Val: u64(v) });
    }

    pub fn setInt64(*_, alloc: std.mem.Allocator, protoName: string, v: i64): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.Int64, i64Val: v });
    }

    pub fn setUInt64(*_, alloc: std.mem.Allocator, protoName: string, v: u64): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.UInt64, u64Val: v });
    }

    pub fn setFloat64(*_, alloc: std.mem.Allocator, protoName: string, v: f64): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.Float64, f64Val: v });
    }

    pub fn setString(*_, alloc: std.mem.Allocator, protoName: string, v: string): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.String, strVal: v });
    }

    pub fn setBytes(*_, alloc: std.mem.Allocator, protoName: string, v: []const u8): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.Bytes, bytesVal: v });
    }

    pub fn setEnum(*_, alloc: std.mem.Allocator, protoName: string, enumName: string, enumNum: i32): void! {
        try _.pushField(alloc, P3Field{
            protoName: protoName,
            kind: P3Kind.EnumVal,
            enumName: enumName,
            enumNumber: enumNum,
        });
    }

    pub fn setRawJson(*_, alloc: std.mem.Allocator, protoName: string, rawJson: string): void! {
        try _.pushField(alloc, P3Field{ protoName: protoName, kind: P3Kind.RawJson, strVal: rawJson });
    }

    /// Find field by either its `snake_case` proto name or its `lowerCamelCase` JSON name.
    pub fn findField(alloc: std.mem.Allocator, name: string): P3Field?! {
        if (_.fields == null) return null;
        const v = &_.fields.?;
        const slice = v.asSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].protoName, name)) return slice[i];
            const camel = try snakeToCamelCase(alloc, slice[i].protoName);
            defer { unsafe { alloc.free(camel); } }
            if (std.mem.eql(u8, camel, name)) return slice[i];
            i += 1;
        }
        return null;
    }

    /// Serialize to canonical Proto3-JSON string respecting `Proto3JsonOptions`.
    pub fn stringify(alloc: std.mem.Allocator, opts: Proto3JsonOptions): []u8! {
        let out = OwnedBytes.init(alloc);
        try out.appendByte('{');

        if (_.fields != null) {
            const v = &_.fields.?;
            const slice = v.asSlice();
            let written: usize = 0;
            let i: usize = 0;
            while (i < slice.len) {
                const f = slice[i];
                if (!opts.emitDefaults && f.isDefaultValue()) {
                    i += 1;
                    continue;
                }
                if (written > 0) try out.appendByte(',');
                written += 1;

                // Key name (lowerCamelCase unless useProtoNames)
                const keyName = if (opts.useProtoNames)
                    try unsafe { alloc.dupe(u8, f.protoName) }
                else
                    try snakeToCamelCase(alloc, f.protoName);
                defer { unsafe { alloc.free(keyName); } }
                try appendEscapedJsonString(alloc, &out, keyName);
                try out.appendByte(':');

                switch (f.kind) {
                    P3Kind.Null => try out.appendSlice("null"),
                    P3Kind.Bool => try out.appendSlice(if (f.boolVal) "true" else "false"),
                    P3Kind.Int32 => {
                        const s = try std.fmt.allocPrint(alloc, "{d}", .{ f.i64Val });
                        defer { unsafe { alloc.free(s); } }
                        try out.appendSlice(s);
                    },
                    P3Kind.UInt32 => {
                        const s = try std.fmt.allocPrint(alloc, "{d}", .{ f.u64Val });
                        defer { unsafe { alloc.free(s); } }
                        try out.appendSlice(s);
                    },
                    P3Kind.Int64 => {
                        if (opts.longsAsStrings) {
                            const s = try std.fmt.allocPrint(alloc, "\"{d}\"", .{ f.i64Val });
                            defer { unsafe { alloc.free(s); } }
                            try out.appendSlice(s);
                        } else {
                            const s = try std.fmt.allocPrint(alloc, "{d}", .{ f.i64Val });
                            defer { unsafe { alloc.free(s); } }
                            try out.appendSlice(s);
                        }
                    },
                    P3Kind.UInt64 => {
                        if (opts.longsAsStrings) {
                            const s = try std.fmt.allocPrint(alloc, "\"{d}\"", .{ f.u64Val });
                            defer { unsafe { alloc.free(s); } }
                            try out.appendSlice(s);
                        } else {
                            const s = try std.fmt.allocPrint(alloc, "{d}", .{ f.u64Val });
                            defer { unsafe { alloc.free(s); } }
                            try out.appendSlice(s);
                        }
                    },
                    P3Kind.Float64 => {
                        if (std.math.isNan(f.f64Val)) {
                            try out.appendSlice("\"NaN\"");
                        } else if (std.math.isPositiveInf(f.f64Val)) {
                            try out.appendSlice("\"Infinity\"");
                        } else if (std.math.isNegativeInf(f.f64Val)) {
                            try out.appendSlice("\"-Infinity\"");
                        } else {
                            const s = try std.fmt.allocPrint(alloc, "{d}", .{ f.f64Val });
                            defer { unsafe { alloc.free(s); } }
                            try out.appendSlice(s);
                        }
                    },
                    P3Kind.String => try appendEscapedJsonString(alloc, &out, f.strVal),
                    P3Kind.Bytes => {
                        const b64 = try Base64.encodeAlloc(alloc, f.bytesVal);
                        defer { unsafe { alloc.free(b64); } }
                        try appendEscapedJsonString(alloc, &out, b64);
                    },
                    P3Kind.EnumVal => {
                        if (opts.enumsAsStrings && f.enumName.len > 0) {
                            try appendEscapedJsonString(alloc, &out, f.enumName);
                        } else {
                            const s = try std.fmt.allocPrint(alloc, "{d}", .{ f.enumNumber });
                            defer { unsafe { alloc.free(s); } }
                            try out.appendSlice(s);
                        }
                    },
                    P3Kind.RawJson => try out.appendSlice(f.strVal),
                }
                i += 1;
            }
        }

        try out.appendByte('}');
        return out.toOwnedSlice();
    }
}

fn appendEscapedJsonString(alloc: std.mem.Allocator, out: *OwnedBytes, s: string): void! {
    * = alloc;
    try out.appendByte('"');
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        switch (ch) {
            '"' => try out.appendSlice("\\\""),
            '\\' => try out.appendSlice("\\\\"),
            '\n' => try out.appendSlice("\\n"),
            '\r' => try out.appendSlice("\\r"),
            '\t' => try out.appendSlice("\\t"),
            else => try out.appendByte(ch),
        }
        i += 1;
    }
    try out.appendByte('"');
}

/// Parse a Proto3-JSON `int64` representation (accepts both `"12345"` string and `12345` number).
pub fn parseProto3Int64(raw: string): i64? {
    let s = trim(raw);
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        s = s[1 .. s.len - 1];
    }
    return std.fmt.parseInt(i64, s, 10) catch null;
}

/// Parse a Proto3-JSON `uint64` representation (accepts both `"12345"` string and `12345` number).
pub fn parseProto3UInt64(raw: string): u64? {
    let s = trim(raw);
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        s = s[1 .. s.len - 1];
    }
    return std.fmt.parseInt(u64, s, 10) catch null;
}

/// Parse a Proto3-JSON `bytes` base64 string into raw bytes.
pub fn parseProto3Bytes(alloc: std.mem.Allocator, b64Raw: string): []u8! {
    let s = trim(b64Raw);
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        s = s[1 .. s.len - 1];
    }
    return Base64.decodeAlloc(alloc, s);
}

/// Parse a Proto3-JSON `float`/`double` representation (including `"NaN"`, `"Infinity"`, `"-Infinity"`).
pub fn parseProto3Float64(raw: string): f64? {
    let s = trim(raw);
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        s = s[1 .. s.len - 1];
    }
    if (std.mem.eql(u8, s, "NaN")) return std.math.nan(f64);
    if (std.mem.eql(u8, s, "Infinity")) return std.math.inf(f64);
    if (std.mem.eql(u8, s, "-Infinity")) return -std.math.inf(f64);
    return std.fmt.parseFloat(f64, s) catch null;
}

/// Convert a Proto3-JSON `lowerCamelCase` field name to its `.proto` `snake_case` name.
pub fn jsonNameToProtoName(alloc: std.mem.Allocator, jsonKey: string): []u8! {
    return camelToSnakeCase(alloc, jsonKey);
}
