// packages/mockito/src/matcher.cp
// Request path, query, header, and body matchers (Exact, Binary, Regex, Json, PartialJson, UrlEncoded, AnyOf, AllOf, Any, Missing).
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Request } from "./request.cp";

/// Represents a binary payload to match a request body against.
pub struct BinaryBody {
    pub path: ([]u8)? = null,
    pub content: []u8,
    alloc: std.mem.Allocator,

    pub static fn fromBytes(alloc: std.mem.Allocator, bytes: []const u8): !BinaryBody {
        const dup = unsafe { alloc.dupe(u8, bytes) }?;
        return BinaryBody{ .content = dup, .alloc = alloc };
    }

    pub static fn fromPath(alloc: std.mem.Allocator, file_path: []const u8): !BinaryBody {
        let io_impl = std.Io.Threaded.init(alloc, .{});
        defer io_impl.deinit();
        const io = io_impl.io();
        const f = std.Io.Dir.cwd().openFile(io, file_path, .{}) catch return error.FileNotFound;
        defer f.close(io);
        let out = OwnedBytes.init(alloc);
        let buf: [4096]u8 = undefined;
        let reader = f.reader(io, &buf);
        while (true) {
            const slice = reader.interface.takeDelimiterInclusive('\n') catch |e| {
                if (e == error.EndOfStream) break;
                const rem = reader.interface.buffered();
                if (rem.len > 0) {
                    out.appendSlice(rem)?;
                    reader.interface.toss(rem.len);
                }
                break;
            };
            out.appendSlice(slice)?;
        }
        const owned = out.toOwnedSlice()?;
        errdefer { unsafe { alloc.free(owned); } }
        const pdup = unsafe { alloc.dupe(u8, file_path) }?;
        return BinaryBody{ .path = pdup, .content = owned, .alloc = alloc };
    }

    pub fn deinit(*_) {
        if (p := _.path) unsafe { _.alloc.free(p); }
        unsafe { _.alloc.free(_.content); }
    }

    pub fn clone(alloc: std.mem.Allocator): !BinaryBody {
        const c = unsafe { alloc.dupe(u8, _.content) }?;
        errdefer { unsafe { alloc.free(c); } }
        const p: ([]u8)? = if (pp := _.path) unsafe { alloc.dupe(u8, pp) }? else null;
        return BinaryBody{ .path = p, .content = c, .alloc = alloc };
    }

    pub fn eql(other: BinaryBody): bool {
        if (_.path != null and other.path != null) {
            return std.mem.eql(u8, _.path.?, other.path.?);
        }
        return std.mem.eql(u8, _.content, other.content);
    }
}

/// Percent-decode an `application/x-www-form-urlencoded` component (`+` -> space, `%XX` -> byte).
pub fn urlDecodeComponent(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '+') {
            out.appendByte(' ')?;
            i += 1;
        } else if (input[i] == '%' and i + 2 < input.len) {
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi != null and lo != null) {
                out.appendByte((hi.? << 4) | lo.?)?;
                i += 3;
            } else {
                out.appendByte(input[i])?;
                i += 1;
            }
        } else {
            out.appendByte(input[i])?;
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

fn hexVal(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

/// Deep JSON equality (order-independent object keys).
pub fn jsonValuesEqual(a: std.json.Value, b: std.json.Value): bool {
    return switch (a) {
        .null => b == .null,
        .bool => |av| switch (b) {
            .bool => |bv| av == bv,
            else => false,
        },
        .integer => |av| switch (b) {
            .integer => |bv| av == bv,
            .float => |bv| @as(f64, @floatFromInt(av)) == bv,
            else => false,
        },
        .float => |av| switch (b) {
            .float => |bv| av == bv,
            .integer => |bv| av == @as(f64, @floatFromInt(bv)),
            else => false,
        },
        .number_string => |av| switch (b) {
            .number_string => |bv| std.mem.eql(u8, av, bv),
            else => false,
        },
        .string => |av| switch (b) {
            .string => |bv| std.mem.eql(u8, av, bv),
            else => false,
        },
        .array => |av| switch (b) {
            .array => |bv| {
                if (av.items.len != bv.items.len) return false;
                let idx: usize = 0;
                while (idx < av.items.len) {
                    if (!jsonValuesEqual(av.items[idx], bv.items[idx])) return false;
                    idx += 1;
                }
                return true;
            },
            else => false,
        },
        .object => |av| switch (b) {
            .object => |bv| {
                if (av.count() != bv.count()) return false;
                let it = av.iterator();
                while (entry := it.next()) {
                    const other_val = bv.get(entry.key_ptr.*) orelse return false;
                    if (!jsonValuesEqual(entry.value_ptr.*, other_val)) return false;
                }
                return true;
            },
            else => false,
        },
    };
}

/// Inclusive partial JSON match: every field/element in `expected` must match in `actual`
/// (extra keys in `actual` objects are allowed).
pub fn jsonPartialMatch(actual: std.json.Value, expected: std.json.Value): bool {
    return switch (expected) {
        .object => |exp_obj| switch (actual) {
            .object => |act_obj| {
                let it = exp_obj.iterator();
                while (entry := it.next()) {
                    const act_val = act_obj.get(entry.key_ptr.*) orelse return false;
                    if (!jsonPartialMatch(act_val, entry.value_ptr.*)) return false;
                }
                return true;
            },
            else => false,
        },
        .array => |exp_arr| switch (actual) {
            .array => |act_arr| {
                if (act_arr.items.len != exp_arr.items.len) return false;
                let idx: usize = 0;
                while (idx < exp_arr.items.len) {
                    if (!jsonPartialMatch(act_arr.items[idx], exp_arr.items[idx])) return false;
                    idx += 1;
                }
                return true;
            },
            else => false,
        },
        else => jsonValuesEqual(actual, expected),
    };
}

/// Lightweight NFA regex matcher supporting `^`, `$`, `.`, `*`, `+`, `?`, `[a-z]`, `[^a-z]`, `\d`, `\w`, `\s`, `|`.
pub fn regexIsMatch(pattern: []const u8, text: []const u8): bool {
    // Handle top-level alternation `a|b|c`
    let start: usize = 0;
    let in_bracket = false;
    let i: usize = 0;
    while (i < pattern.len) {
        if (pattern[i] == '\\' and i + 1 < pattern.len) {
            i += 2;
            continue;
        }
        if (pattern[i] == '[') in_bracket = true
        else if (pattern[i] == ']') in_bracket = false
        else if (pattern[i] == '|' and !in_bracket) {
            if (regexMatchBranch(pattern[start..i], text)) return true;
            start = i + 1;
        }
        i += 1;
    }
    return regexMatchBranch(pattern[start..], text);
}

fn regexMatchBranch(pat: []const u8, text: []const u8): bool {
    if (pat.len > 0 and pat[0] == '^') {
        return regexMatchHere(pat[1..], text);
    }
    let pos: usize = 0;
    while (pos <= text.len) {
        if (regexMatchHere(pat, text[pos..])) return true;
        if (pos == text.len) break;
        pos += 1;
    }
    return false;
}

fn regexAtomLen(pat: []const u8): usize {
    if (pat.len == 0) return 0;
    if (pat[0] == '\\' and pat.len >= 2) return 2;
    if (pat[0] == '[') {
        let j: usize = 1;
        if (j < pat.len and pat[j] == '^') j += 1;
        if (j < pat.len and pat[j] == ']') j += 1;
        while (j < pat.len and pat[j] != ']') {
            if (pat[j] == '\\' and j + 1 < pat.len) j += 2 else j += 1;
        }
        return if (j < pat.len) j + 1 else pat.len;
    }
    return 1;
}

fn regexAtomMatches(atom: []const u8, ch: u8): bool {
    if (atom.len == 0) return false;
    if (atom.len == 1) {
        return atom[0] == '.' or atom[0] == ch;
    }
    if (atom[0] == '\\') {
        return switch (atom[1]) {
            'd' => ch >= '0' and ch <= '9',
            'D' => !(ch >= '0' and ch <= '9'),
            'w' => (ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '_',
            'W' => !((ch >= 'a' and ch <= 'z') or (ch >= 'A' and ch <= 'Z') or (ch >= '0' and ch <= '9') or ch == '_'),
            's' => ch == ' ' or ch == '\t' or ch == '\r' or ch == '\n',
            'S' => !(ch == ' ' or ch == '\t' or ch == '\r' or ch == '\n'),
            else => ch == atom[1],
        };
    }
    if (atom[0] == '[' and atom.len >= 2 and atom[atom.len - 1] == ']') {
        let inner = atom[1 .. atom.len - 1];
        let negate = false;
        if (inner.len > 0 and inner[0] == '^') {
            negate = true;
            inner = inner[1..];
        }
        let matched = false;
        let k: usize = 0;
        while (k < inner.len) {
            if (k + 2 < inner.len and inner[k + 1] == '-') {
                if (ch >= inner[k] and ch <= inner[k + 2]) matched = true;
                k += 3;
            } else {
                if (ch == inner[k]) matched = true;
                k += 1;
            }
        }
        return if (negate) !matched else matched;
    }
    return false;
}

fn regexMatchHere(pat: []const u8, text: []const u8): bool {
    if (pat.len == 0) return true;
    if (pat.len == 1 and pat[0] == '$') return text.len == 0;
    const alen = regexAtomLen(pat);
    const atom = pat[0..alen];
    const rest = pat[alen..];
    if (rest.len > 0) {
        const quant = rest[0];
        if (quant == '*') {
            return regexMatchStar(atom, rest[1..], text);
        }
        if (quant == '+') {
            if (text.len > 0 and regexAtomMatches(atom, text[0])) {
                return regexMatchStar(atom, rest[1..], text[1..]);
            }
            return false;
        }
        if (quant == '?') {
            if (text.len > 0 and regexAtomMatches(atom, text[0])) {
                if (regexMatchHere(rest[1..], text[1..])) return true;
            }
            return regexMatchHere(rest[1..], text);
        }
    }
    if (text.len > 0 and regexAtomMatches(atom, text[0])) {
        return regexMatchHere(rest, text[1..]);
    }
    return false;
}

fn regexMatchStar(atom: []const u8, rest: []const u8, text: []const u8): bool {
    let i: usize = 0;
    while (true) {
        if (regexMatchHere(rest, text[i..])) return true;
        if (i >= text.len or !regexAtomMatches(atom, text[i])) break;
        i += 1;
    }
    return false;
}

/// URL-encoded key/value pair for `Matcher.urlEncoded`.
pub struct UrlEncodedPair {
    pub field: []u8,
    pub value: []u8,
}

/// Allows matching request path, query, headers, or body in multiple ways.
pub const Matcher = union(enum) {
    exact: []u8,
    binary: BinaryBody,
    regex: []u8,
    json_string: []u8,
    partial_json_string: []u8,
    url_encoded: UrlEncodedPair,
    any_of: []Matcher,
    all_of: []Matcher,
    any,
    missing,

    pub static fn fromExact(alloc: std.mem.Allocator, value: []const u8): !Matcher {
        return .{ .exact = unsafe { alloc.dupe(u8, value) }? };
    }

    pub static fn fromRegex(alloc: std.mem.Allocator, pattern: []const u8): !Matcher {
        return .{ .regex = unsafe { alloc.dupe(u8, pattern) }? };
    }

    pub static fn fromJsonString(alloc: std.mem.Allocator, json_str: []const u8): !Matcher {
        return .{ .json_string = unsafe { alloc.dupe(u8, json_str) }? };
    }

    pub static fn fromPartialJsonString(alloc: std.mem.Allocator, json_str: []const u8): !Matcher {
        return .{ .partial_json_string = unsafe { alloc.dupe(u8, json_str) }? };
    }

    pub static fn fromUrlEncoded(alloc: std.mem.Allocator, field: []const u8, value: []const u8): !Matcher {
        const f = unsafe { alloc.dupe(u8, field) }?;
        errdefer { unsafe { alloc.free(f); } }
        const v = unsafe { alloc.dupe(u8, value) }?;
        return .{ .url_encoded = UrlEncodedPair{ .field = f, .value = v } };
    }

    pub static fn fromBinary(alloc: std.mem.Allocator, bytes: []const u8): !Matcher {
        return .{ .binary = BinaryBody.fromBytes(alloc, bytes)? };
    }

    pub static fn fromAnyOf(alloc: std.mem.Allocator, items: []const Matcher): !Matcher {
        let cloned = unsafe { alloc.alloc(Matcher, items.len) }?;
        let idx: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < idx) {
                cloned[k].deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(cloned); }
        }
        while (idx < items.len) {
            cloned[idx] = items[idx].clone(alloc)?;
            idx += 1;
        }
        return .{ .any_of = cloned };
    }

    pub static fn fromAllOf(alloc: std.mem.Allocator, items: []const Matcher): !Matcher {
        let cloned = unsafe { alloc.alloc(Matcher, items.len) }?;
        let idx: usize = 0;
        errdefer {
            let k: usize = 0;
            while (k < idx) {
                cloned[k].deinit(alloc);
                k += 1;
            }
            unsafe { alloc.free(cloned); }
        }
        while (idx < items.len) {
            cloned[idx] = items[idx].clone(alloc)?;
            idx += 1;
        }
        return .{ .all_of = cloned };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .exact => |s| unsafe { alloc.free(s) },
            .binary => |*b| b.deinit(),
            .regex => |s| unsafe { alloc.free(s) },
            .json_string => |s| unsafe { alloc.free(s) },
            .partial_json_string => |s| unsafe { alloc.free(s) },
            .url_encoded => |p| {
                unsafe { alloc.free(p.field); }
                unsafe { alloc.free(p.value); }
            },
            .any_of => |list| {
                for (*m of list) m.deinit(alloc);
                unsafe { alloc.free(list); }
            },
            .all_of => |list| {
                for (*m of list) m.deinit(alloc);
                unsafe { alloc.free(list); }
            },
            .any, .missing => {},
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !Matcher {
        return switch (_) {
            .exact => |s| Matcher.fromExact(alloc, s),
            .binary => |b| .{ .binary = b.clone(alloc)? },
            .regex => |s| Matcher.fromRegex(alloc, s),
            .json_string => |s| Matcher.fromJsonString(alloc, s),
            .partial_json_string => |s| Matcher.fromPartialJsonString(alloc, s),
            .url_encoded => |p| Matcher.fromUrlEncoded(alloc, p.field, p.value),
            .any_of => |list| Matcher.fromAnyOf(alloc, list),
            .all_of => |list| Matcher.fromAllOf(alloc, list),
            .any => .any,
            .missing => .missing,
        };
    }

    /// Match against a list of header values (handles `Missing`, `AnyOf`, `AllOf` semantics).
    pub fn matchesValues(alloc: std.mem.Allocator, values: []const []const u8): bool {
        switch (_) {
            .missing => return values.len == 0,
            .any_of => |list| {
                if (values.len == 0) {
                    for (m of list) {
                        if (m.matchesValues(alloc, values)) return true;
                    }
                    return false;
                }
            },
            .all_of => |list| {
                if (values.len == 0) {
                    for (m of list) {
                        if (!m.matchesValues(alloc, values)) return false;
                    }
                    return true;
                }
            },
            else => {},
        }
        if (values.len == 0) return false;
        for (v of values) {
            if (!_.matchesValue(alloc, v)) return false;
        }
        return true;
    }

    pub fn matchesBinaryValue(binary: []const u8): bool {
        return switch (_) {
            .binary => |b| std.mem.eql(u8, binary, b.content),
            else => false,
        };
    }

    pub fn matchesValue(alloc: std.mem.Allocator, other: []const u8): bool {
        return switch (_) {
            .exact => |v| std.mem.eql(u8, v, other),
            .binary => false,
            .regex => |pat| regexIsMatch(pat, other),
            .json_string => |exp_str| {
                const exp_parsed = std.json.parseFromSlice(std.json.Value, alloc, exp_str, .{}) catch return false;
                defer exp_parsed.deinit();
                const act_parsed = std.json.parseFromSlice(std.json.Value, alloc, other, .{}) catch return false;
                defer act_parsed.deinit();
                return jsonValuesEqual(exp_parsed.value, act_parsed.value);
            },
            .partial_json_string => |exp_str| {
                const exp_parsed = std.json.parseFromSlice(std.json.Value, alloc, exp_str, .{}) catch return false;
                defer exp_parsed.deinit();
                const act_parsed = std.json.parseFromSlice(std.json.Value, alloc, other, .{}) catch return false;
                defer act_parsed.deinit();
                return jsonPartialMatch(act_parsed.value, exp_parsed.value);
            },
            .url_encoded => |pair| {
                let it = std.mem.splitScalar(u8, other, '&');
                while (part := it.next()) {
                    if (part.len == 0) continue;
                    const eq = std.mem.indexOfScalar(u8, part, '=');
                    const raw_k = if (e := eq) part[0..e] else part;
                    const raw_v = if (e := eq) part[e + 1 ..] else "";
                    const dk = urlDecodeComponent(alloc, raw_k) catch continue;
                    defer { unsafe { alloc.free(dk); } }
                    const dv = urlDecodeComponent(alloc, raw_v) catch continue;
                    defer { unsafe { alloc.free(dv); } }
                    if (std.mem.eql(u8, dk, pair.field) and std.mem.eql(u8, dv, pair.value)) {
                        return true;
                    }
                }
                return false;
            },
            .any => true,
            .missing => other.len == 0,
            .any_of => |list| {
                for (m of list) {
                    if (m.matchesValue(alloc, other)) return true;
                }
                return false;
            },
            .all_of => |list| {
                for (m of list) {
                    if (!m.matchesValue(alloc, other)) return false;
                }
                return true;
            },
        };
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return switch (_) {
            .exact => |v| unsafe { alloc.dupe(u8, v) },
            .binary => unsafe { alloc.dupe(u8, "(binary)") },
            .regex => |v| std.fmt.allocPrint(alloc, "{s} (regex)", .{v}),
            .json_string => |v| std.fmt.allocPrint(alloc, "{s} (json)", .{v}),
            .partial_json_string => |v| std.fmt.allocPrint(alloc, "{s} (partial json)", .{v}),
            .url_encoded => |p| std.fmt.allocPrint(alloc, "{s}={s} (urlencoded)", .{ p.field, p.value }),
            .any => unsafe { alloc.dupe(u8, "(any)") },
            .missing => unsafe { alloc.dupe(u8, "(missing)") },
            .any_of => unsafe { alloc.dupe(u8, "(any of)") },
            .all_of => unsafe { alloc.dupe(u8, "(all of)") },
        };
    }
};

/// Matches either the unified `path?query` or separate `path` and `query` matchers.
pub const PathAndQueryMatcher = union(enum) {
    unified: Matcher,
    split: struct {
        path: Matcher,
        query: Matcher,
    },

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .unified => |*m| m.deinit(alloc),
            .split => |*s| {
                s.path.deinit(alloc);
                s.query.deinit(alloc);
            },
        }
    }

    pub fn clone(alloc: std.mem.Allocator): !PathAndQueryMatcher {
        return switch (_) {
            .unified => |m| .{ .unified = m.clone(alloc)? },
            .split => |s| .{ .split = .{
                .path = s.path.clone(alloc)?,
                .query = s.query.clone(alloc)?,
            } },
        };
    }

    pub fn matchesValue(alloc: std.mem.Allocator, other: []const u8): bool {
        return switch (_) {
            .unified => |m| m.matchesValue(alloc, other),
            .split => |s| {
                const qmark = std.mem.indexOfScalar(u8, other, '?');
                const p = if (idx := qmark) other[0..idx] else other;
                const q = if (idx := qmark) other[idx + 1 ..] else "";
                return s.path.matchesValue(alloc, p) and s.query.matchesValue(alloc, q);
            },
        };
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return switch (_) {
            .unified => |m| {
                const ms = m.format(alloc)?;
                defer { unsafe { alloc.free(ms); } }
                return std.fmt.allocPrint(alloc, "{s}\r\n", .{ms});
            },
            .split => |s| {
                const ps = s.path.format(alloc)?;
                defer { unsafe { alloc.free(ps); } }
                const qs = s.query.format(alloc)?;
                defer { unsafe { alloc.free(qs); } }
                return std.fmt.allocPrint(alloc, "{s}?{s}\r\n", .{ ps, qs });
            },
        };
    }
};

/// Custom request predicate callback (`fn(*const Request) bool`).
pub const RequestMatcherFn = *const fn (*const Request) bool;
