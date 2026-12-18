// Source: npm/destr@2.0.5 (https://github.com/unjs/destr, MIT) | Upstream LOC: 72 -> CP LOC: 83 (115.3%)
const std = @import("std");
pub error DestrError { InvalidJson, PossiblePrototypePollution, OutOfMemory }
pub struct DestrOptions { pub strict: bool = false }
pub enum DestrKind: u8 { Null, Undefined, Bool, Number, String, Json }
pub struct DestrValue {
    pub kind: DestrKind = DestrKind.Null,
    pub bool_val: bool = false,
    pub number_val: f64 = 0.0,
    pub string_val: []const u8 = "",
    pub json_parsed: (std.json.Parsed(std.json.Value))? = null,
    pub dropped_keys: usize = 0,
    pub fn deinit(*_) { if (_.json_parsed != null) { let p = _.json_parsed.?; p.deinit(); _.json_parsed = null; } }
    pub fn isNull(): bool { return _.kind == DestrKind.Null; }
    pub fn isUndefined(): bool { return _.kind == DestrKind.Undefined; }
    pub fn isBool(): bool { return _.kind == DestrKind.Bool; }
    pub fn isNumber(): bool { return _.kind == DestrKind.Number; }
    pub fn isString(): bool { return _.kind == DestrKind.String; }
    pub fn isJson(): bool { return _.kind == DestrKind.Json; }
    pub fn asBool(): bool? { return if (_.kind == DestrKind.Bool) _.bool_val else null; }
    pub fn asNumber(): f64? { return if (_.kind == DestrKind.Number) _.number_val else null; }
    pub fn asString(): ([]const u8)? { return if (_.kind == DestrKind.String) _.string_val else null; }
    pub fn asJson(): (std.json.Value)? { return if (_.kind == DestrKind.Json && _.json_parsed != null) _.json_parsed.?.value else null; }
}
pub fn isSuspectProto(input: []const u8): bool {
    if (std.mem.eql(u8, input, "__proto__") || std.mem.eql(u8, input, "prototype")) return true;
    if (std.mem.indexOf(u8, input, "\"__proto__\"") != null) return true;
    if (std.mem.indexOf(u8, input, "\\u005f\\u005fproto\\u005f\\u005f") != null || std.mem.indexOf(u8, input, "\\u005F\\u005Fproto\\u005F\\u005F") != null) return true;
    return false;
}
pub fn isSuspectConstructor(input: []const u8): bool {
    if (std.mem.eql(u8, input, "constructor")) return true;
    if (pos := std.mem.indexOf(u8, input, "\"constructor\"")) {
        let i = pos + "\"constructor\"".len;
        while (i < input.len && (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n')) i += 1;
        if (i < input.len && input[i] == ':') {
            i += 1;
            while (i < input.len && (input[i] == ' ' || input[i] == '\t' || input[i] == '\r' || input[i] == '\n')) i += 1;
            if (i < input.len && input[i] == '{') return true;
        }
    }
    return false;
}
pub fn hasJsonSignature(input: []const u8): bool {
    const s = std.mem.trim(u8, input, " \t\r\n");
    if (s.len == 0) return false;
    const c = s[0];
    return c == '{' || c == '[' || c == '"' || c == '-' || (c >= '0' && c <= '9');
}
fn sanitizeJsonValue(val: *std.json.Value, strict: bool, dropped: *usize): DestrError!void {
    switch (val.*) {
        .object => |*obj| {
            let i: usize = 0;
            while (i < obj.count()) {
                const k = obj.keys()[i];
                const is_bad_proto = std.mem.eql(u8, k, "__proto__");
                const is_bad_ctor = std.mem.eql(u8, k, "constructor") && obj.values()[i] == .object && obj.values()[i].object.contains("prototype");
                if (is_bad_proto || is_bad_ctor) {
                    if (strict) return DestrError.PossiblePrototypePollution;
                    * = obj.orderedRemove(k);
                    dropped.* += 1;
                    continue;
                }
                try sanitizeJsonValue(&obj.values()[i], strict, dropped);
                i += 1;
            }
        },
        .array => |*arr| { for (i of 0..arr.items.len) try sanitizeJsonValue(&arr.items[i], strict, dropped); },
        else => {},
    }
}
pub fn destr(alloc: std.mem.Allocator, input: []const u8, options: DestrOptions): DestrError!DestrValue {
    const t = std.mem.trim(u8, input, " \t\r\n");
    if (std.ascii.eqlIgnoreCase(t, "true")) return DestrValue { kind: .Bool, bool_val: true };
    if (std.ascii.eqlIgnoreCase(t, "false")) return DestrValue { kind: .Bool, bool_val: false };
    if (std.ascii.eqlIgnoreCase(t, "null")) return DestrValue { kind: .Null };
    if (std.ascii.eqlIgnoreCase(t, "undefined")) return DestrValue { kind: .Undefined };
    if (std.ascii.eqlIgnoreCase(t, "nan")) return DestrValue { kind: .Number, number_val: std.math.nan(f64) };
    if (std.ascii.eqlIgnoreCase(t, "infinity")) return DestrValue { kind: .Number, number_val: std.math.inf(f64) };
    if (std.ascii.eqlIgnoreCase(t, "-infinity")) return DestrValue { kind: .Number, number_val: -std.math.inf(f64) };
    if (t.len >= 2 && t[0] == '"' && t[t.len - 1] == '"' && std.mem.indexOfScalar(u8, t[1 .. t.len - 1], '\\') == null && std.mem.indexOfScalar(u8, t[1 .. t.len - 1], '"') == null) {
        return DestrValue { kind: .String, string_val: t[1 .. t.len - 1] };
    }
    if (!hasJsonSignature(t)) {
        if (options.strict) return DestrError.InvalidJson;
        return DestrValue { kind: .String, string_val: input };
    }
    if (t[0] != '{' && t[0] != '[' && t[0] != '"') {
        if (num := std.fmt.parseFloat(f64, t) catch null) return DestrValue { kind: .Number, number_val: num };
    }
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, t, .{}) catch {
        if (options.strict) return DestrError.InvalidJson;
        return DestrValue { kind: .String, string_val: input };
    };
    let dropped: usize = 0;
    sanitizeJsonValue(&parsed.value, options.strict, &dropped) catch |e| { parsed.deinit(); return e; };
    return DestrValue { kind: .Json, json_parsed: parsed, dropped_keys: dropped };
}
pub fn safeDestr(alloc: std.mem.Allocator, input: []const u8, options: DestrOptions): DestrError!DestrValue {
    * = options;
    return destr(alloc, input, DestrOptions { strict: true });
}