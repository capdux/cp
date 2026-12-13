// Common OpenTelemetry types: Key, Value, KeyValue, InstrumentationScope, AttributeSet.
// Port of crates.io/opentelemetry_api/src/common.rs.

/// Attribute key wrapper.
pub struct Key {
    pub name: string,

    pub static fn new(name: string): Key {
        return Key { name: name };
    }

    pub fn asStr(): string {
        return _.name;
    }

    pub fn isEmpty(): bool {
        return _.name.len == 0;
    }

    pub fn eq(other: Key): bool {
        return std.mem.eql(u8, _.name, other.name);
    }

    pub fn boolVal(v: bool): KeyValue {
        return KeyValue.new(_.name, Value.fromBool(v));
    }

    pub fn i64Val(v: i64): KeyValue {
        return KeyValue.new(_.name, Value.fromI64(v));
    }

    pub fn f64Val(v: f64): KeyValue {
        return KeyValue.new(_.name, Value.fromF64(v));
    }

    pub fn stringVal(v: string): KeyValue {
        return KeyValue.new(_.name, Value.fromString(v));
    }
}

/// Discriminant tag for OpenTelemetry attribute `Value`.
pub enum ValueKind {
    Bool,
    I64,
    F64,
    String,
    BoolArray,
    I64Array,
    F64Array,
    StringArray,

    pub fn name(): string {
        match (_) {
            .Bool => return "Bool",
            .I64 => return "I64",
            .F64 => return "F64",
            .String => return "String",
            .BoolArray => return "BoolArray",
            .I64Array => return "I64Array",
            .F64Array => return "F64Array",
            .StringArray => return "StringArray",
        }
    }

    pub fn eq(other: ValueKind): bool {
        return @intFromEnum(_) == @intFromEnum(other);
    }
}

/// Attribute value supporting primitive scalars and typed arrays.
pub struct Value {
    pub kind: ValueKind,
    pub bool_val: bool,
    pub i64_val: i64,
    pub f64_val: f64,
    pub str_val: string,
    pub bool_arr: []const bool,
    pub i64_arr: []const i64,
    pub f64_arr: []const f64,
    pub str_arr: []const string,

    pub static fn fromBool(v: bool): Value {
        return Value {
            kind: ValueKind.Bool,
            bool_val: v,
            i64_val: 0,
            f64_val: 0.0,
            str_val: "",
            bool_arr: &.{},
            i64_arr: &.{},
            f64_arr: &.{},
            str_arr: &.{},
        };
    }

    pub static fn fromI64(v: i64): Value {
        return Value {
            kind: ValueKind.I64,
            bool_val: false,
            i64_val: v,
            f64_val: 0.0,
            str_val: "",
            bool_arr: &.{},
            i64_arr: &.{},
            f64_arr: &.{},
            str_arr: &.{},
        };
    }

    pub static fn fromF64(v: f64): Value {
        return Value {
            kind: ValueKind.F64,
            bool_val: false,
            i64_val: 0,
            f64_val: v,
            str_val: "",
            bool_arr: &.{},
            i64_arr: &.{},
            f64_arr: &.{},
            str_arr: &.{},
        };
    }

    pub static fn fromString(v: string): Value {
        return Value {
            kind: ValueKind.String,
            bool_val: false,
            i64_val: 0,
            f64_val: 0.0,
            str_val: v,
            bool_arr: &.{},
            i64_arr: &.{},
            f64_arr: &.{},
            str_arr: &.{},
        };
    }

    pub static fn fromBoolArray(arr: []const bool): Value {
        return Value {
            kind: ValueKind.BoolArray,
            bool_val: false,
            i64_val: 0,
            f64_val: 0.0,
            str_val: "",
            bool_arr: arr,
            i64_arr: &.{},
            f64_arr: &.{},
            str_arr: &.{},
        };
    }

    pub static fn fromI64Array(arr: []const i64): Value {
        return Value {
            kind: ValueKind.I64Array,
            bool_val: false,
            i64_val: 0,
            f64_val: 0.0,
            str_val: "",
            bool_arr: &.{},
            i64_arr: arr,
            f64_arr: &.{},
            str_arr: &.{},
        };
    }

    pub static fn fromF64Array(arr: []const f64): Value {
        return Value {
            kind: ValueKind.F64Array,
            bool_val: false,
            i64_val: 0,
            f64_val: 0.0,
            str_val: "",
            bool_arr: &.{},
            i64_arr: &.{},
            f64_arr: arr,
            str_arr: &.{},
        };
    }

    pub static fn fromStringArray(arr: []const string): Value {
        return Value {
            kind: ValueKind.StringArray,
            bool_val: false,
            i64_val: 0,
            f64_val: 0.0,
            str_val: "",
            bool_arr: &.{},
            i64_arr: &.{},
            f64_arr: &.{},
            str_arr: arr,
        };
    }

    pub fn eq(other: Value): bool {
        if (!_.kind.eq(other.kind)) { return false; }
        match (_.kind) {
            .Bool => return _.bool_val == other.bool_val,
            .I64 => return _.i64_val == other.i64_val,
            .F64 => return _.f64_val == other.f64_val,
            .String => return std.mem.eql(u8, _.str_val, other.str_val),
            .BoolArray => {
                if (_.bool_arr.len != other.bool_arr.len) { return false; }
                let i: usize = 0;
                while (i < _.bool_arr.len) : (i += 1) {
                    if (_.bool_arr[i] != other.bool_arr[i]) { return false; }
                }
                return true;
            },
            .I64Array => {
                if (_.i64_arr.len != other.i64_arr.len) { return false; }
                let i: usize = 0;
                while (i < _.i64_arr.len) : (i += 1) {
                    if (_.i64_arr[i] != other.i64_arr[i]) { return false; }
                }
                return true;
            },
            .F64Array => {
                if (_.f64_arr.len != other.f64_arr.len) { return false; }
                let i: usize = 0;
                while (i < _.f64_arr.len) : (i += 1) {
                    if (_.f64_arr[i] != other.f64_arr[i]) { return false; }
                }
                return true;
            },
            .StringArray => {
                if (_.str_arr.len != other.str_arr.len) { return false; }
                let i: usize = 0;
                while (i < _.str_arr.len) : (i += 1) {
                    if (!std.mem.eql(u8, _.str_arr[i], other.str_arr[i])) { return false; }
                }
                return true;
            },
        }
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ![]u8 {
        match (_.kind) {
            .Bool => return try std.fmt.allocPrint(allocator, "{s}", .{if (_.bool_val) "true" else "false"}),
            .I64 => return try std.fmt.allocPrint(allocator, "{d}", .{_.i64_val}),
            .F64 => return try std.fmt.allocPrint(allocator, "{d}", .{_.f64_val}),
            .String => return try std.fmt.allocPrint(allocator, "{s}", .{_.str_val}),
            .BoolArray => return try std.fmt.allocPrint(allocator, "[bool;{d}]", .{_.bool_arr.len}),
            .I64Array => return try std.fmt.allocPrint(allocator, "[i64;{d}]", .{_.i64_arr.len}),
            .F64Array => return try std.fmt.allocPrint(allocator, "[f64;{d}]", .{_.f64_arr.len}),
            .StringArray => return try std.fmt.allocPrint(allocator, "[str;{d}]", .{_.str_arr.len}),
        }
    }
}

/// Key-Value pair used for span, metric, and log attributes.
pub struct KeyValue {
    pub key: Key,
    pub value: Value,

    pub static fn new(key: string, value: Value): KeyValue {
        return KeyValue {
            key: Key.new(key),
            value: value,
        };
    }

    pub static fn str(key: string, value: string): KeyValue {
        return KeyValue.new(key, Value.fromString(value));
    }

    pub static fn int(key: string, value: i64): KeyValue {
        return KeyValue.new(key, Value.fromI64(value));
    }

    pub static fn float(key: string, value: f64): KeyValue {
        return KeyValue.new(key, Value.fromF64(value));
    }

    pub static fn boolean(key: string, value: bool): KeyValue {
        return KeyValue.new(key, Value.fromBool(value));
    }

    pub fn eq(other: KeyValue): bool {
        return _.key.eq(other.key) && _.value.eq(other.value);
    }
}

/// Identifies the instrumentation library / scope emitting telemetry.
pub struct InstrumentationScope {
    pub name: string,
    pub version: string?,
    pub schema_url: string?,
    pub attributes: std.ArrayListUnmanaged(KeyValue),

    pub static fn new(name: string): InstrumentationScope {
        return InstrumentationScope {
            name: name,
            version: null,
            schema_url: null,
            attributes: std.ArrayListUnmanaged(KeyValue).empty,
        };
    }

    pub static fn withVersion(name: string, version: string, schema_url: string?): InstrumentationScope {
        return InstrumentationScope {
            name: name,
            version: version,
            schema_url: schema_url,
            attributes: std.ArrayListUnmanaged(KeyValue).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attributes.deinit(allocator);
    }

    pub fn addAttribute(*_, allocator: std.mem.Allocator, kv: KeyValue): !void {
        try _.attributes.append(allocator, kv);
    }

    pub fn eq(other: InstrumentationScope): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        let v1 = _.version;
        let v2 = other.version;
        if (s1 := v1) {
            if (s2 := v2) {
                if (!std.mem.eql(u8, s1, s2)) { return false; }
            } else {
                return false;
            }
        } else if (v2 != null) {
            return false;
        }
        return true;
    }
}

/// Deduplicated attribute list preserving last-write-wins semantics.
pub struct AttributeSet {
    pub items: std.ArrayListUnmanaged(KeyValue),

    pub static fn empty(): AttributeSet {
        return AttributeSet {
            items: std.ArrayListUnmanaged(KeyValue).empty,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.items.deinit(allocator);
    }

    pub fn set(*_, allocator: std.mem.Allocator, kv: KeyValue): !void {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (_.items.items[i].key.eq(kv.key)) {
                _.items.items[i].value = kv.value;
                return;
            }
        }
        try _.items.append(allocator, kv);
    }

    pub fn get(key: string): Value? {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].key.name, key)) {
                return _.items.items[i].value;
            }
        }
        return null;
    }

    pub fn remove(*_, key: string): bool {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.items.items[i].key.name, key)) {
                * = _.items.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }

    pub fn clear(*_) {
        _.items.clearRetainingCapacity();
    }
}
