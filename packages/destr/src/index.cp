// Source: npm/destr@2.0.5 (https://github.com/unjs/destr, MIT) | Upstream LOC: 72 -> CP LOC: 417 (579.2%)

const std = @import("std");

/// Error set returned by `destr` and `safeDestr` when `strict` mode is enabled.
pub error DestrError {
    InvalidJson,
    PossiblePrototypePollution,
    OutOfMemory,
}

/// Configuration options for `destr` and `safeDestr`.
pub struct DestrOptions {
    /// When `true`, throws `DestrError.InvalidJson` on invalid JSON and
    /// `DestrError.PossiblePrototypePollution` when suspect `__proto__` or `constructor` keys are detected.
    pub strict: bool = false,
}

/// Discriminant tag for values returned by `destr`.
pub enum DestrKind: u8 {
    Null,
    Undefined,
    Bool,
    Number,
    String,
    Json,
}

/// Parsed value returned by `destr` / `safeDestr`.
///
/// Supports fast-path literals (`true`, `false`, `null`, `undefined`, `NaN`, `Infinity`, `-Infinity`),
/// fast-path unescaped quoted strings, fallback raw strings (in non-strict mode), and full
/// `std.json.Value` trees sanitized against prototype pollution.
pub struct DestrValue {
    pub kind: DestrKind = DestrKind.Null,
    pub bool_val: bool = false,
    pub number_val: f64 = 0.0,
    pub string_val: []const u8 = "",
    pub json_parsed: (std.json.Parsed(std.json.Value))? = null,
    pub dropped_keys: usize = 0,

    /// Release any heap memory owned by a parsed JSON tree.
    pub fn deinit(*_) {
        if (_.json_parsed != null) {
            let parsed = _.json_parsed.?;
            parsed.deinit();
            _.json_parsed = null;
        }
    }

    pub fn isNull() -> bool {
        return _.kind == DestrKind.Null;
    }

    pub fn isUndefined() -> bool {
        return _.kind == DestrKind.Undefined;
    }

    pub fn isBool() -> bool {
        return _.kind == DestrKind.Bool;
    }

    pub fn isNumber() -> bool {
        return _.kind == DestrKind.Number;
    }

    pub fn isString() -> bool {
        return _.kind == DestrKind.String;
    }

    pub fn isJson() -> bool {
        return _.kind == DestrKind.Json;
    }

    pub fn asBool() -> bool? {
        if (_.kind != DestrKind.Bool) {
            return null;
        }
        return _.bool_val;
    }

    pub fn asNumber() -> f64? {
        if (_.kind != DestrKind.Number) {
            return null;
        }
        return _.number_val;
    }

    pub fn asString() -> ([]const u8)? {
        if (_.kind != DestrKind.String) {
            return null;
        }
        return _.string_val;
    }

    pub fn asJson() -> (std.json.Value)? {
        if (_.kind != DestrKind.Json || _.json_parsed == null) {
            return null;
        }
        return _.json_parsed.?.value;
    }
}

fn isAsciiSpace(c: u8) -> bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isAsciiDigit(c: u8) -> bool {
    return c >= '0' && c <= '9';
}

fn toLowerAscii(c: u8) -> u8 {
    if (c >= 'A' && c <= 'Z') {
        return c + 32;
    }
    return c;
}

fn eqlIgnoreCaseAscii(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Match a single JSON key character at `s[pos..]`, accepting either the literal ASCII byte
/// or its 6-byte `\u00XX` JSON unicode escape (case-insensitive hex).
/// Returns the next index on match, or `null` if no match.
fn matchKeyChar(s: []const u8, pos: usize, expected: u8) -> usize? {
    if (pos >= s.len) {
        return null;
    }
    if (s[pos] == expected) {
        return pos + 1;
    }
    if (pos + 6 <= s.len && s[pos] == '\\' && s[pos + 1] == 'u' && s[pos + 2] == '0' && s[pos + 3] == '0') {
        const hi = hexVal(s[pos + 4]) ?? return null;
        const lo = hexVal(s[pos + 5]) ?? return null;
        const decoded: u8 = (hi << 4) | lo;
        if (decoded == expected) {
            return pos + 6;
        }
    }
    return null;
}

fn hexVal(c: u8) -> u8? {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return null;
}

/// Match `"<target>"\s*:` anywhere inside `value`, allowing `\u00XX` escapes for every letter.
fn containsSuspectKey(value: []const u8, target: []const u8) -> bool {
    let i: usize = 0;
    while (i < value.len) {
        if (value[i] == '"') {
            let p: usize = i + 1;
            let t: usize = 0;
            let matched = true;
            while (t < target.len) {
                const next = matchKeyChar(value, p, target[t]);
                if (next == null) {
                    matched = false;
                    break;
                }
                p = next.?;
                t += 1;
            }
            if (matched && p < value.len && value[p] == '"') {
                p += 1;
                while (p < value.len && isAsciiSpace(value[p])) {
                    p += 1;
                }
                if (p < value.len && value[p] == ':') {
                    return true;
                }
            }
        }
        i += 1;
    }
    return false;
}

/// Mirrors upstream `suspectProtoRx`:
/// `/"(?:_|\\u0{2}5[Ff]){2}(?:p|\\u0{2}70)(?:r|\\u0{2}72)(?:o|\\u0{2}6[Ff])(?:t|\\u0{2}74)(?:o|\\u0{2}6[Ff])(?:_|\\u0{2}5[Ff]){2}"\s*:/`
pub fn isSuspectProto(value: []const u8) -> bool {
    return containsSuspectKey(value, "__proto__");
}

/// Mirrors upstream `suspectConstructorRx`:
/// `/"(?:c|\\u0063)(?:o|\\u006[Ff])(?:n|\\u006[Ee])(?:s|\\u0073)(?:t|\\u0074)(?:r|\\u0072)(?:u|\\u0075)(?:c|\\u0063)(?:t|\\u0074)(?:o|\\u006[Ff])(?:r|\\u0072)"\s*:/`
pub fn isSuspectConstructor(value: []const u8) -> bool {
    return containsSuspectKey(value, "constructor");
}

/// Mirrors upstream `JsonSigRx`:
/// `/^\s*["[{]|^\s*-?\d{1,16}(\.\d{1,17})?([Ee][+-]?\d+)?\s*$/`
pub fn hasJsonSignature(value: []const u8) -> bool {
    let i: usize = 0;
    while (i < value.len && isAsciiSpace(value[i])) {
        i += 1;
    }
    if (i >= value.len) {
        return false;
    }
    const first = value[i];
    if (first == '"' || first == '[' || first == '{') {
        return true;
    }
    if (first == '-') {
        i += 1;
    }
    let int_digits: usize = 0;
    while (i < value.len && isAsciiDigit(value[i])) {
        int_digits += 1;
        i += 1;
    }
    if (int_digits == 0 || int_digits > 16) {
        return false;
    }
    if (i < value.len && value[i] == '.') {
        i += 1;
        let frac_digits: usize = 0;
        while (i < value.len && isAsciiDigit(value[i])) {
            frac_digits += 1;
            i += 1;
        }
        if (frac_digits == 0 || frac_digits > 17) {
            return false;
        }
    }
    if (i < value.len && (value[i] == 'e' || value[i] == 'E')) {
        i += 1;
        if (i < value.len && (value[i] == '+' || value[i] == '-')) {
            i += 1;
        }
        let exp_digits: usize = 0;
        while (i < value.len && isAsciiDigit(value[i])) {
            exp_digits += 1;
            i += 1;
        }
        if (exp_digits == 0) {
            return false;
        }
    }
    while (i < value.len && isAsciiSpace(value[i])) {
        i += 1;
    }
    return i == value.len;
}

/// Mirrors upstream `jsonParseTransform(key, value)` decision:
/// Drops `"__proto__"` unconditionally, and drops `"constructor"` when its value is an object containing `"prototype"`.
pub fn shouldDropKey(key: []const u8, value: std.json.Value) -> bool {
    if (std.mem.eql(u8, key, "__proto__")) {
        return true;
    }
    if (std.mem.eql(u8, key, "constructor")) {
        switch (value) {
            .object => |obj| {
                return obj.contains("prototype");
            },
            else => return false,
        }
    }
    return false;
}

/// Recursively strips prototype-pollution keys (`__proto__` and `constructor` with `prototype`)
/// from a parsed `std.json.Value` tree. Returns the number of dropped keys.
pub fn sanitizeJsonValue(val: *std.json.Value) -> usize {
    let dropped: usize = 0;
    switch (val.*) {
        .object => |*obj| {
            let idx: usize = 0;
            while (idx < obj.count()) {
                const key = obj.keys()[idx];
                const entry_val = obj.values()[idx];
                if (shouldDropKey(key, entry_val)) {
                    obj.swapRemoveAt(idx);
                    dropped += 1;
                } else {
                    dropped += sanitizeJsonValue(&obj.values()[idx]);
                    idx += 1;
                }
            }
        },
        .array => |*arr| {
            let idx: usize = 0;
            while (idx < arr.items.len) {
                dropped += sanitizeJsonValue(&arr.items[idx]);
                idx += 1;
            }
        },
        else => {},
    }
    return dropped;
}

/// Fast, secure, and convenient alternative for `JSON.parse` (1:1 port of npm `destr`).
///
/// - Fast-paths unescaped quoted strings (`"hello"` -> `hello`).
/// - Fast-paths case-insensitive literals (`true`, `false`, `undefined`, `null`, `NaN`, `Infinity`, `-Infinity`).
/// - Returns the original string untouched when input does not look like JSON (unless `options.strict == true`).
/// - Guards against prototype pollution (`__proto__` and `constructor.prototype`):
///   in strict mode returns `DestrError.PossiblePrototypePollution`;
///   in non-strict mode strips the suspect keys from the parsed JSON tree.
pub fn destr(allocator: std.mem.Allocator, value: []const u8, options: DestrOptions) -> DestrError!DestrValue {
    // Fast-path: quoted string with no escape sequences
    if (value.len >= 2 && value[0] == '"' && value[value.len - 1] == '"' && std.mem.indexOfScalar(u8, value, '\\') == null) {
        return DestrValue {
            kind: DestrKind.String,
            string_val: value[1..value.len - 1],
        };
    }

    // Fast-path: trimmed known literals (length <= 9)
    const trimmed = std.mem.trim(u8, value, " \t\r\n");
    if (trimmed.len <= 9) {
        if (eqlIgnoreCaseAscii(trimmed, "true")) {
            return DestrValue { kind: DestrKind.Bool, bool_val: true };
        }
        if (eqlIgnoreCaseAscii(trimmed, "false")) {
            return DestrValue { kind: DestrKind.Bool, bool_val: false };
        }
        if (eqlIgnoreCaseAscii(trimmed, "undefined")) {
            return DestrValue { kind: DestrKind.Undefined };
        }
        if (eqlIgnoreCaseAscii(trimmed, "null")) {
            return DestrValue { kind: DestrKind.Null };
        }
        if (eqlIgnoreCaseAscii(trimmed, "nan")) {
            return DestrValue { kind: DestrKind.Number, number_val: std.math.nan(f64) };
        }
        if (eqlIgnoreCaseAscii(trimmed, "infinity")) {
            return DestrValue { kind: DestrKind.Number, number_val: std.math.inf(f64) };
        }
        if (eqlIgnoreCaseAscii(trimmed, "-infinity")) {
            return DestrValue { kind: DestrKind.Number, number_val: -std.math.inf(f64) };
        }
    }

    // Fast-path reject inputs without a JSON signature
    if (!hasJsonSignature(value)) {
        if (options.strict) {
            return DestrError.InvalidJson;
        }
        return DestrValue { kind: DestrKind.String, string_val: value };
    }

    const suspect = isSuspectProto(value) || isSuspectConstructor(value);
    if (suspect && options.strict) {
        return DestrError.PossiblePrototypePollution;
    }

    let parsed = std.json.parseFromSlice(std.json.Value, allocator, value, .{}) catch {
        if (options.strict) {
            return DestrError.InvalidJson;
        }
        return DestrValue { kind: DestrKind.String, string_val: value };
    };

    let dropped: usize = 0;
    if (suspect) {
        dropped = sanitizeJsonValue(&parsed.value);
    }

    // Unwrap primitive JSON numbers/strings/bools/null when not an object/array
    switch (parsed.value) {
        .integer => |iv| {
            parsed.deinit();
            return DestrValue { kind: DestrKind.Number, number_val: @as(f64, @floatFromInt(iv)) };
        },
        .float => |fv| {
            parsed.deinit();
            return DestrValue { kind: DestrKind.Number, number_val: fv };
        },
        .bool => |bv| {
            parsed.deinit();
            return DestrValue { kind: DestrKind.Bool, bool_val: bv };
        },
        .null => {
            parsed.deinit();
            return DestrValue { kind: DestrKind.Null };
        },
        else => {
            return DestrValue {
                kind: DestrKind.Json,
                json_parsed: parsed,
                dropped_keys: dropped,
            };
        },
    }
}

/// Strict variant of `destr`: always enforces `strict: true`, rejecting invalid JSON and
/// prototype-pollution payloads with `DestrError`.
pub fn safeDestr(allocator: std.mem.Allocator, value: []const u8, options: DestrOptions) -> DestrError!DestrValue {
    * = options;
    return destr(allocator, value, DestrOptions{ .strict = true });
}
