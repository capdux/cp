// packages/serde-aux/src/string_or_vec.cp — Pattern splitting & StringOrVecToVec builder
const std = @import("std");
import { JsonValue } from "cap:json";
import { bytesEq, indexOfBytes } from "cap:bin";
import { trim } from "cap:ascii";
import { SerdeAuxError, AuxResult } from "./error.cp";
import { parseNumberStr, deserializeJsonPrimitive } from "./field_attributes.cp";

/// Discriminant for `Pattern` matching `serde_aux::field_attributes::Pattern`.
pub enum PatternKind {
    Byte,
    Str,
    Pred,
    Multiple,
}

/// Pattern on which a delimited string can be split into elements.
pub struct Pattern {
    pub kind: PatternKind = .Byte,
    pub byte_val: u8 = ',',
    pub str_val: []const u8 = ",",
    pub pred_fn: (*const fn (u8): bool)? = null,
    pub multi: []const Pattern = [],

    pub static fn fromByte(c: u8): Pattern {
        return Pattern{ .kind = .Byte, .byte_val = c };
    }

    pub static fn fromStr(s: []const u8): Pattern {
        return Pattern{ .kind = .Str, .str_val = s };
    }

    pub static fn fromPred(p: *const fn (u8): bool): Pattern {
        return Pattern{ .kind = .Pred, .pred_fn = p };
    }

    pub static fn fromMultiple(patterns: []const Pattern): Pattern {
        return Pattern{ .kind = .Multiple, .multi = patterns };
    }

    /// Split `input` according to this pattern, appending resulting slices into `out`.
    pub fn splitInto(
        allocator: std.mem.Allocator,
        input: []const u8,
        out: *std.ArrayListUnmanaged([]const u8),
    ): bool {
        switch (_.kind) {
            .Byte => {
                let start: usize = 0;
                let i: usize = 0;
                while (i < input.len) {
                    if (input[i] == _.byte_val) {
                        out.append(allocator, input[start..i]) catch return false;
                        start = i + 1;
                    }
                    i += 1;
                }
                out.append(allocator, input[start..input.len]) catch return false;
                return true;
            },
            .Str => {
                if (_.str_val.len == 0) {
                    out.append(allocator, input) catch return false;
                    return true;
                }
                let pos: usize = 0;
                while (pos <= input.len) {
                    const hit = indexOfBytes(input, _.str_val, pos);
                    if (idx := hit) {
                        out.append(allocator, input[pos..idx]) catch return false;
                        pos = idx + _.str_val.len;
                    } else {
                        out.append(allocator, input[pos..input.len]) catch return false;
                        break;
                    }
                }
                return true;
            },
            .Pred => {
                if (pred := _.pred_fn) {
                    let start: usize = 0;
                    let i: usize = 0;
                    while (i < input.len) {
                        if (pred(input[i])) {
                            out.append(allocator, input[start..i]) catch return false;
                            start = i + 1;
                        }
                        i += 1;
                    }
                    out.append(allocator, input[start..input.len]) catch return false;
                    return true;
                }
                out.append(allocator, input) catch return false;
                return true;
            },
            .Multiple => {
                let current: std.ArrayListUnmanaged([]const u8) = .empty;
                defer current.deinit(allocator);
                current.append(allocator, input) catch return false;

                let pi: usize = 0;
                while (pi < _.multi.len) {
                    let next_list: std.ArrayListUnmanaged([]const u8) = .empty;
                    let si: usize = 0;
                    while (si < current.items.len) {
                        if (!_.multi[pi].splitInto(allocator, current.items[si], &next_list)) {
                            next_list.deinit(allocator);
                            return false;
                        }
                        si += 1;
                    }
                    current.deinit(allocator);
                    current = next_list;
                    pi += 1;
                }

                let j: usize = 0;
                while (j < current.items.len) {
                    out.append(allocator, current.items[j]) catch return false;
                    j += 1;
                }
                return true;
            },
        }
    }
}

/// Owned list wrapper returned by `StringOrVecToVec` deserialization.
pub fn VecResult(comptime T: type): type {
    return struct {
        const Self = @This();
        pub allocator: std.mem.Allocator,
        pub items: std.ArrayListUnmanaged(T) = .empty,

        pub static fn init(allocator: std.mem.Allocator): Self {
            return Self{ .allocator = allocator };
        }

        pub fn deinit(*_) {
            _.items.deinit(_.allocator);
        }

        pub fn asSlice(): []const T {
            return _.items.items;
        }

        pub fn len(): usize {
            return _.items.items.len;
        }

        pub fn isEmpty(): bool {
            return _.items.items.len == 0;
        }

        pub fn at(idx: usize): T? {
            if (idx >= _.items.items.len) return null;
            return _.items.items[idx];
        }
    };
}

/// Builder that deserializes either a delimited JSON string OR a JSON array into a list of `T`.
/// Matches `serde_aux::field_attributes::StringOrVecToVec`.
pub struct StringOrVecToVec {
    pub separator: Pattern = Pattern.fromByte(','),
    pub skip_empty: bool = false,
    pub trim_parts: bool = false,

    pub static fn default(): StringOrVecToVec {
        return StringOrVecToVec{
            .separator = Pattern.fromByte(','),
            .skip_empty = false,
            .trim_parts = false,
        };
    }

    pub static fn withSeparator(sep: Pattern): StringOrVecToVec {
        return StringOrVecToVec{
            .separator = sep,
            .skip_empty = false,
            .trim_parts = false,
        };
    }

    pub fn setSkipEmpty(*_, skip: bool): *StringOrVecToVec {
        _.skip_empty = skip;
        return _;
    }

    pub fn setTrimParts(*_, do_trim: bool): *StringOrVecToVec {
        _.trim_parts = do_trim;
        return _;
    }

    /// Deserialize a JSON string or JSON array into a list of `[]const u8` string slices.
    pub fn deserializeStrings(
        allocator: std.mem.Allocator,
        val: JsonValue,
    ): AuxResult(VecResult([]const u8)) {
        let out = VecResult([]const u8).init(allocator);
        if (val.isString()) {
            const raw = val.asString() ?? "";
            let parts: std.ArrayListUnmanaged([]const u8) = .empty;
            defer parts.deinit(allocator);
            if (!_.separator.splitInto(allocator, raw, &parts)) {
                out.deinit();
                return AuxResult(VecResult([]const u8)).errVal(SerdeAuxError.outOfMemory());
            }
            let i: usize = 0;
            while (i < parts.items.len) {
                const part = if (_.trim_parts) trim(parts.items[i]) else parts.items[i];
                if (!(_.skip_empty and part.len == 0)) {
                    out.items.append(allocator, part) catch {
                        out.deinit();
                        return AuxResult(VecResult([]const u8)).errVal(SerdeAuxError.outOfMemory());
                    };
                }
                i += 1;
            }
            return AuxResult(VecResult([]const u8)).okVal(out);
        }
        if (val.isArray()) {
            const arr = val.asArray() ?? [];
            let i: usize = 0;
            while (i < arr.len) {
                if (!arr[i].isString()) {
                    out.deinit();
                    return AuxResult(VecResult([]const u8)).errVal(SerdeAuxError.invalidType("expected string element in array"));
                }
                const part = if (_.trim_parts) trim(arr[i].asString() ?? "") else (arr[i].asString() ?? "");
                if (!(_.skip_empty and part.len == 0)) {
                    out.items.append(allocator, part) catch {
                        out.deinit();
                        return AuxResult(VecResult([]const u8)).errVal(SerdeAuxError.outOfMemory());
                    };
                }
                i += 1;
            }
            return AuxResult(VecResult([]const u8)).okVal(out);
        }
        out.deinit();
        return AuxResult(VecResult([]const u8)).errVal(SerdeAuxError.invalidType("expected string or array"));
    }

    /// Deserialize a JSON string or JSON array into a list of numeric `T` values.
    pub fn deserializeNumbers(
        comptime T: type,
        allocator: std.mem.Allocator,
        val: JsonValue,
    ): AuxResult(VecResult(T)) {
        let out = VecResult(T).init(allocator);
        if (val.isString()) {
            const raw = val.asString() ?? "";
            let parts: std.ArrayListUnmanaged([]const u8) = .empty;
            defer parts.deinit(allocator);
            if (!_.separator.splitInto(allocator, raw, &parts)) {
                out.deinit();
                return AuxResult(VecResult(T)).errVal(SerdeAuxError.outOfMemory());
            }
            let i: usize = 0;
            while (i < parts.items.len) {
                const part = if (_.trim_parts) trim(parts.items[i]) else parts.items[i];
                if (_.skip_empty and part.len == 0) {
                    i += 1;
                    continue;
                }
                const parsed = parseNumberStr(T, part);
                if (parsed.isErr()) {
                    out.deinit();
                    return AuxResult(VecResult(T)).errVal(parsed.err);
                }
                out.items.append(allocator, parsed.value) catch {
                    out.deinit();
                    return AuxResult(VecResult(T)).errVal(SerdeAuxError.outOfMemory());
                };
                i += 1;
            }
            return AuxResult(VecResult(T)).okVal(out);
        }
        if (val.isArray()) {
            const arr = val.asArray() ?? [];
            let i: usize = 0;
            while (i < arr.len) {
                const elem = deserializeJsonPrimitive(T, arr[i]);
                if (elem.isErr()) {
                    out.deinit();
                    return AuxResult(VecResult(T)).errVal(elem.err);
                }
                out.items.append(allocator, elem.value) catch {
                    out.deinit();
                    return AuxResult(VecResult(T)).errVal(SerdeAuxError.outOfMemory());
                };
                i += 1;
            }
            return AuxResult(VecResult(T)).okVal(out);
        }
        out.deinit();
        return AuxResult(VecResult(T)).errVal(SerdeAuxError.invalidType("expected string or array"));
    }

    /// Deserialize a JSON string or JSON array using a custom element parser function.
    pub fn deserializeWithParser(
        comptime T: type,
        allocator: std.mem.Allocator,
        val: JsonValue,
        parser_fn: *const fn ([]const u8): AuxResult(T),
    ): AuxResult(VecResult(T)) {
        let out = VecResult(T).init(allocator);
        if (val.isString()) {
            const raw = val.asString() ?? "";
            let parts: std.ArrayListUnmanaged([]const u8) = .empty;
            defer parts.deinit(allocator);
            if (!_.separator.splitInto(allocator, raw, &parts)) {
                out.deinit();
                return AuxResult(VecResult(T)).errVal(SerdeAuxError.outOfMemory());
            }
            let i: usize = 0;
            while (i < parts.items.len) {
                const part = if (_.trim_parts) trim(parts.items[i]) else parts.items[i];
                if (_.skip_empty and part.len == 0) {
                    i += 1;
                    continue;
                }
                const parsed = parser_fn(part);
                if (parsed.isErr()) {
                    out.deinit();
                    return AuxResult(VecResult(T)).errVal(parsed.err);
                }
                out.items.append(allocator, parsed.value) catch {
                    out.deinit();
                    return AuxResult(VecResult(T)).errVal(SerdeAuxError.outOfMemory());
                };
                i += 1;
            }
            return AuxResult(VecResult(T)).okVal(out);
        }
        if (val.isArray()) {
            const arr = val.asArray() ?? [];
            let i: usize = 0;
            while (i < arr.len) {
                if (arr[i].isString()) {
                    const parsed = parser_fn(arr[i].asString() ?? "");
                    if (parsed.isErr()) {
                        out.deinit();
                        return AuxResult(VecResult(T)).errVal(parsed.err);
                    }
                    out.items.append(allocator, parsed.value) catch {
                        out.deinit();
                        return AuxResult(VecResult(T)).errVal(SerdeAuxError.outOfMemory());
                    };
                } else {
                    const elem = deserializeJsonPrimitive(T, arr[i]);
                    if (elem.isErr()) {
                        out.deinit();
                        return AuxResult(VecResult(T)).errVal(elem.err);
                    }
                    out.items.append(allocator, elem.value) catch {
                        out.deinit();
                        return AuxResult(VecResult(T)).errVal(SerdeAuxError.outOfMemory());
                    };
                }
                i += 1;
            }
            return AuxResult(VecResult(T)).okVal(out);
        }
        out.deinit();
        return AuxResult(VecResult(T)).errVal(SerdeAuxError.invalidType("expected string or array"));
    }
}

/// Default comma-separated string or JSON array -> `VecResult(T)` helper.
/// Matches `serde_aux::field_attributes::deserialize_vec_from_string_or_vec`.
pub fn deserializeVecFromStringOrVec(
    comptime T: type,
    allocator: std.mem.Allocator,
    val: JsonValue,
): AuxResult(VecResult(T)) {
    const builder = StringOrVecToVec.default();
    if (T == []const u8) {
        return builder.deserializeStrings(allocator, val);
    }
    return builder.deserializeNumbers(T, allocator, val);
}

/// Check if two byte slices are equal (re-exported convenience via `cap:bin`).
pub fn strSlicesEq(a: []const u8, b: []const u8): bool {
    return bytesEq(a, b);
}
