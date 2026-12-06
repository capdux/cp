// Source: npm/dlv@1.1.3 (https://github.com/developit/dlv, MIT) | Upstream LOC: 7 -> CP LOC: 235 (3357.1%)

/// Kind discriminator for a dynamically nested `Value` node.
pub enum ValueKind {
    Undef,
    Null,
    Bool,
    Int,
    Float,
    Str,
    Array,
    Object,
}

/// Key-value property entry inside an object `Value`.
pub struct Entry {
    pub key: string,
    pub value: Value,
}

/// Lightweight nested value representation supporting objects, arrays, and primitives
/// for safe dot-path traversal via `dlv` and `dlvPath`.
pub struct Value {
    pub kind: ValueKind = ValueKind.Undef,
    pub bool_val: bool = false,
    pub int_val: i64 = 0,
    pub float_val: f64 = 0.0,
    pub str_val: string = "",
    pub array_val: []const Value = &[],
    pub object_val: []const Entry = &[],

    /// Construct an `undefined` value.
    pub static fn fromUndef(): Value {
        return Value { kind: ValueKind.Undef };
    }

    /// Construct a `null` value.
    pub static fn fromNull(): Value {
        return Value { kind: ValueKind.Null };
    }

    /// Construct a boolean value.
    pub static fn fromBool(v: bool): Value {
        return Value { kind: ValueKind.Bool, bool_val: v };
    }

    /// Construct a 64-bit signed integer value.
    pub static fn fromInt(v: i64): Value {
        return Value { kind: ValueKind.Int, int_val: v };
    }

    /// Construct a 64-bit floating-point value.
    pub static fn fromFloat(v: f64): Value {
        return Value { kind: ValueKind.Float, float_val: v };
    }

    /// Construct a string value.
    pub static fn fromStr(v: string): Value {
        return Value { kind: ValueKind.Str, str_val: v };
    }

    /// Construct an array value.
    pub static fn fromArray(items: []const Value): Value {
        return Value { kind: ValueKind.Array, array_val: items };
    }

    /// Construct an object value from key-value entries.
    pub static fn fromObject(entries: []const Entry): Value {
        return Value { kind: ValueKind.Object, object_val: entries };
    }

    /// Returns true if this value represents `undefined`.
    pub fn isUndef(): bool {
        return _.kind == ValueKind.Undef;
    }

    /// Returns true if this value represents `null`.
    pub fn isNull(): bool {
        return _.kind == ValueKind.Null;
    }
}

fn dlvStrEq(a: string, b: string): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

fn parseIndex(seg: string): usize? {
    if (seg.len == 0) {
        return null;
    }
    let acc: usize = 0;
    let i: usize = 0;
    while (i < seg.len) : (i += 1) {
        const ch = seg[i];
        if (ch < '0' || ch > '9') {
            return null;
        }
        acc = acc * 10 + @as(usize, ch - '0');
    }
    return acc;
}

fn stepProperty(cur: Value, segment: string): Value {
    if (cur.kind == ValueKind.Object) {
        let i: usize = 0;
        while (i < cur.object_val.len) : (i += 1) {
            if (dlvStrEq(cur.object_val[i].key, segment)) {
                return cur.object_val[i].value;
            }
        }
        return Value.fromUndef();
    }
    if (cur.kind == ValueKind.Array) {
        const idx_opt = parseIndex(segment);
        if (idx_opt != null) {
            const idx = idx_opt.?;
            if (idx < cur.array_val.len) {
                return cur.array_val[idx];
            }
        }
        return Value.fromUndef();
    }
    // Stepping into null, undefined, or primitive yields undefined (matching JS `obj ? obj[key[p]] : undef`)
    return Value.fromUndef();
}

/// Safely get a dot-notated path within a nested object, returning `def` if the
/// full key path does not exist or resolves to `undefined`.
///
/// Mirrors `dlv(obj, key, def)` from npm `dlv@1.1.3`:
/// - `key` is split on `'.'` into path segments.
/// - If `obj` is `null` or `undefined`, returns `def`.
/// - If the resolved value is `null`, returns `null` (not `def`), matching JS `obj === undef ? def : obj`.
/// - If any intermediate segment is missing or non-container, returns `def`.
pub fn dlv(obj: Value?, key: string, def: Value?): Value? {
    if (obj == null) {
        return def;
    }
    let cur = obj.?;
    let start: usize = 0;
    let i: usize = 0;
    while (i <= key.len) : (i += 1) {
        if (i == key.len || key[i] == '.') {
            const seg = key[start..i];
            if (cur.kind == ValueKind.Undef || cur.kind == ValueKind.Null) {
                cur = Value.fromUndef();
            } else {
                cur = stepProperty(cur, seg);
            }
            start = i + 1;
        }
    }
    if (cur.kind == ValueKind.Undef) {
        return def;
    }
    return cur;
}

/// Safely get a path specified as an explicit slice of key segments within a nested object.
/// Mirrors `dlv(obj, ['a', 'b', 'c'], def)` from npm `dlv@1.1.3` (including keys containing `'.'`).
pub fn dlvPath(obj: Value?, path: []const string, def: Value?): Value? {
    if (obj == null) {
        return def;
    }
    let cur = obj.?;
    let p: usize = 0;
    while (p < path.len) : (p += 1) {
        if (cur.kind == ValueKind.Undef || cur.kind == ValueKind.Null) {
            cur = Value.fromUndef();
        } else {
            cur = stepProperty(cur, path[p]);
        }
    }
    if (cur.kind == ValueKind.Undef) {
        return def;
    }
    return cur;
}

/// Convenience helper: resolve a dot-path to a `string`, returning `def` if missing or not a string.
pub fn dlvString(obj: Value?, key: string, def: string): string {
    const res = dlv(obj, key, null);
    if (res != null) {
        const v = res.?;
        if (v.kind == ValueKind.Str) {
            return v.str_val;
        }
    }
    return def;
}

/// Convenience helper: resolve a dot-path to an `i64`, returning `def` if missing or not an int.
pub fn dlvInt(obj: Value?, key: string, def: i64): i64 {
    const res = dlv(obj, key, null);
    if (res != null) {
        const v = res.?;
        if (v.kind == ValueKind.Int) {
            return v.int_val;
        }
    }
    return def;
}

/// Convenience helper: resolve a dot-path to an `f64`, returning `def` if missing or not a float.
pub fn dlvFloat(obj: Value?, key: string, def: f64): f64 {
    const res = dlv(obj, key, null);
    if (res != null) {
        const v = res.?;
        if (v.kind == ValueKind.Float) {
            return v.float_val;
        }
    }
    return def;
}

/// Convenience helper: resolve a dot-path to a `bool`, returning `def` if missing or not a bool.
pub fn dlvBool(obj: Value?, key: string, def: bool): bool {
    const res = dlv(obj, key, null);
    if (res != null) {
        const v = res.?;
        if (v.kind == ValueKind.Bool) {
            return v.bool_val;
        }
    }
    return def;
}
