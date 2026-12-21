// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Typed TOML schema validation, constraint enforcement, and default-value hydration engine.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TomlValue, TomlValueKind, TomlTable, TomlArray } from "./map.cp";

/// Compile-time feature gate for TOML schema validation & default hydration.
const FEATURE_TOML_SCHEMA: bool = true;

/// Expected value type in a `TomlSchemaField`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TomlSchemaType: u8 {
    /// Any valid TOML value type.
    Any = 0,
    /// UTF-8 string.
    String = 1,
    /// Signed 64-bit integer.
    Integer = 2,
    /// Floating-point number (also accepts integer if `allow_int_as_float` is true).
    Float = 3,
    /// Boolean (`true` / `false`).
    Boolean = 4,
    /// RFC 3339 datetime.
    Datetime = 5,
    /// Array of values.
    Array = 6,
    /// Nested table.
    Table = 7,

    /// Returns a human-readable type name.
    pub fn name(): []const u8 {
        switch (_) {
            .Any => return "any",
            .String => return "string",
            .Integer => return "integer",
            .Float => return "float",
            .Boolean => return "boolean",
            .Datetime => return "datetime",
            .Array => return "array",
            .Table => return "table",
        }
    }

    /// Returns `true` if `actual` matches this schema type.
    pub fn matches(actual: TomlValueKind, allow_int_as_float: bool): bool {
        switch (_) {
            .Any => return true,
            .String => return actual == .String,
            .Integer => return actual == .Integer,
            .Float => return actual == .Float or (allow_int_as_float and actual == .Integer),
            .Boolean => return actual == .Boolean,
            .Datetime => return actual == .Datetime,
            .Array => return actual == .Array,
            .Table => return actual == .Table,
        }
    }
}

/// Violation category emitted by `TomlSchemaValidator`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SchemaViolationKind: u8 {
    /// Required field is missing from the table.
    MissingRequired = 0,
    /// Unknown field encountered when `deny_unknown_fields` is true.
    UnknownField = 1,
    /// Value type does not match the schema field's `expected_type`.
    TypeMismatch = 2,
    /// Integer or float is below `min_int` / `min_float`.
    BelowMinimum = 3,
    /// Integer or float exceeds `max_int` / `max_float`.
    AboveMaximum = 4,
    /// String length is shorter than `min_len`.
    StringTooShort = 5,
    /// String length exceeds `max_len`.
    StringTooLong = 6,
    /// String does not match required prefix/suffix or allowed enum values.
    StringConstraint = 7,
    /// Array has fewer elements than `min_items`.
    ArrayTooShort = 8,
    /// Array has more elements than `max_items`.
    ArrayTooLong = 9,
    /// Array element failed type or uniqueness validation.
    ArrayElementInvalid = 10,
    /// Deprecated field was used (warning-level violation).
    DeprecatedField = 11,
}

/// A single schema validation failure located at a dotted key path.
pub struct SchemaViolation {
    /// Structured violation category.
    pub kind: SchemaViolationKind = .TypeMismatch,
    /// Owned dotted path where the violation occurred (e.g. `"server.port"`).
    pub path: []u8 = "",
    /// Human-readable description.
    pub message: []const u8 = "",

    /// Releases the owned path string.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.path.len > 0) {
            unsafe {
                allocator.free(_.path);
            }
        }
    }
}

/// Declarative constraint definition for a single key in a `TomlSchema`.
pub struct TomlSchemaField {
    /// Key name within the owning table.
    pub name: []const u8 = "",
    /// Expected TOML value type.
    pub expected_type: TomlSchemaType = .Any,
    /// Whether this key must be present.
    pub required: bool = false,
    /// Whether this key is marked deprecated.
    pub deprecated: bool = false,
    /// Whether integers may satisfy `.Float` fields.
    pub allow_int_as_float: bool = true,
    /// Optional inclusive integer minimum.
    pub min_int: i64? = null,
    /// Optional inclusive integer maximum.
    pub max_int: i64? = null,
    /// Optional inclusive float minimum.
    pub min_float: f64? = null,
    /// Optional inclusive float maximum.
    pub max_float: f64? = null,
    /// Optional minimum UTF-8 byte length for strings.
    pub min_len: usize? = null,
    /// Optional maximum UTF-8 byte length for strings.
    pub max_len: usize? = null,
    /// Optional required prefix for strings.
    pub required_prefix: ([]const u8)? = null,
    /// Optional required suffix for strings.
    pub required_suffix: ([]const u8)? = null,
    /// Optional enum whitelist of allowed string values.
    pub allowed_strings: []const []const u8 = [],
    /// Optional minimum element count for arrays.
    pub min_items: usize? = null,
    /// Optional maximum element count for arrays.
    pub max_items: usize? = null,
    /// Optional required element type for arrays.
    pub array_element_type: TomlSchemaType = .Any,
    /// Whether all array elements must be distinct.
    pub unique_items: bool = false,
    /// Optional default value injected by `hydrateDefaults`.
    pub default_value: TomlValue? = null,
    /// Optional nested table schema (when `expected_type == .Table`).
    pub nested_schema: (*const TomlSchema)? = null,

    /// Creates a required string field.
    pub static fn requiredString(name: []const u8): TomlSchemaField {
        return TomlSchemaField{ name: name, expected_type: .String, required: true };
    }

    /// Creates an optional string field with a default value.
    pub static fn optionalString(name: []const u8, default_val: []const u8): TomlSchemaField {
        return TomlSchemaField{
            name: name,
            expected_type: .String,
            required: false,
            default_value: TomlValue.fromString(default_val),
        };
    }

    /// Creates a required integer field with inclusive `[min_v, max_v]` bounds.
    pub static fn requiredIntRange(name: []const u8, min_v: i64, max_v: i64): TomlSchemaField {
        return TomlSchemaField{
            name: name,
            expected_type: .Integer,
            required: true,
            min_int: min_v,
            max_int: max_v,
        };
    }

    /// Creates an optional integer field with default and bounds.
    pub static fn optionalIntRange(name: []const u8, default_val: i64, min_v: i64, max_v: i64): TomlSchemaField {
        return TomlSchemaField{
            name: name,
            expected_type: .Integer,
            required: false,
            min_int: min_v,
            max_int: max_v,
            default_value: TomlValue.fromInt(default_val),
        };
    }

    /// Creates an optional boolean field with default value.
    pub static fn optionalBool(name: []const u8, default_val: bool): TomlSchemaField {
        return TomlSchemaField{
            name: name,
            expected_type: .Boolean,
            required: false,
            default_value: TomlValue.fromBool(default_val),
        };
    }

    /// Creates a string enum field restricted to `allowed`.
    pub static fn stringEnum(name: []const u8, required: bool, allowed: []const []const u8): TomlSchemaField {
        return TomlSchemaField{
            name: name,
            expected_type: .String,
            required: required,
            allowed_strings: allowed,
        };
    }

    /// Creates a nested table field referencing `sub`.
    pub static fn subtable(name: []const u8, required: bool, sub: *const TomlSchema): TomlSchemaField {
        return TomlSchemaField{
            name: name,
            expected_type: .Table,
            required: required,
            nested_schema: sub,
        };
    }
}

/// Table-level TOML schema definition.
pub struct TomlSchema {
    /// Allocator owning `fields`.
    pub allocator: std.mem.Allocator,
    /// Schema name (for diagnostics).
    pub title: []const u8 = "root",
    /// Whether unknown keys not declared in `fields` should be rejected.
    pub deny_unknown_fields: bool = false,
    /// Declared fields for this table.
    pub fields: ManagedVec<TomlSchemaField> = ManagedVec<TomlSchemaField>.init(std.heap.page_allocator),

    /// Creates a new `TomlSchema`.
    pub static fn init(allocator: std.mem.Allocator, title: []const u8, deny_unknown: bool): TomlSchema {
        return TomlSchema{
            allocator: allocator,
            title: title,
            deny_unknown_fields: deny_unknown,
            fields: ManagedVec<TomlSchemaField>.init(allocator),
        };
    }

    /// Frees the internal field list.
    pub fn deinit(*_) {
        _.fields.deinit();
    }

    /// Registers a `TomlSchemaField` on this schema.
    pub fn addField(*_, field: TomlSchemaField): !void {
        _.fields.push(field) catch return error.OutOfMemory;
    }

    /// Returns `true` if a field named `name` is declared on this schema.
    pub fn hasField(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.fields.items.len) {
            if (std.mem.eql(u8, _.fields.items[i].name, name)) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Result of validating a `TomlTable` against a `TomlSchema`.
pub struct SchemaValidationReport {
    /// Allocator owning `violations`.
    pub allocator: std.mem.Allocator,
    /// All collected violations.
    pub violations: ManagedVec<SchemaViolation> = ManagedVec<SchemaViolation>.init(std.heap.page_allocator),

    pub static fn init(allocator: std.mem.Allocator): SchemaValidationReport {
        return SchemaValidationReport{ allocator: allocator, violations: ManagedVec<SchemaViolation>.init(allocator) };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.violations.items.len) {
            _.violations.items[i].deinit(_.allocator);
            i += 1;
        }
        _.violations.deinit();
    }

    /// Returns `true` if zero non-deprecation violations were recorded.
    pub fn isValid(): bool {
        let i: usize = 0;
        while (i < _.violations.items.len) {
            if (_.violations.items[i].kind != .DeprecatedField) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns total violation count.
    pub fn len(): usize {
        return _.violations.items.len;
    }

    /// Formats all violations into a human-readable multi-line report.
    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.violations.items.len) {
            let v = &_.violations.items[i];
            out.appendFmt("[{s}] {s}\n", .{ v.path, v.message }) catch return error.OutOfMemory;
            i += 1;
        }
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }
}

/// Validates `table` against `schema`, collecting every violation into a `SchemaValidationReport`.
@cfg(FEATURE_TOML_SCHEMA)
pub fn validateTableAgainstSchema(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    schema: *const TomlSchema,
): !SchemaValidationReport {
    let report = SchemaValidationReport.init(allocator);
    errdefer report.deinit();
    let prefix = OwnedBytes.init(allocator);
    defer prefix.deinit();
    try validateTableRec(allocator, table, schema, &prefix, &report);
    return report;
}

fn validateTableRec(
    allocator: std.mem.Allocator,
    table: *const TomlTable,
    schema: *const TomlSchema,
    prefix: *OwnedBytes,
    report: *SchemaValidationReport,
): !void {
    // Pass 1: check required fields and validate present declared fields
    let i: usize = 0;
    while (i < schema.fields.items.len) {
        let field = &schema.fields.items[i];
        let saved_len = prefix.len;
        if (saved_len > 0) {
            prefix.appendByte('.') catch return error.OutOfMemory;
        }
        prefix.appendSlice(field.name) catch return error.OutOfMemory;

        if (idx := table.indexOf(field.name)) {
            let val = &table.slots.items[idx].value;
            if (field.deprecated) {
                try pushViolation(allocator, report, .DeprecatedField, prefix.items, "field is deprecated");
            }
            try validateFieldValue(allocator, val, field, prefix, report);
        } else if (field.required) {
            try pushViolation(allocator, report, .MissingRequired, prefix.items, "missing required field");
        }

        prefix.len = saved_len;
        prefix.items = if (saved_len == 0) { prefix.buf[0..0] } else { prefix.buf[0..saved_len] };
        i += 1;
    }

    // Pass 2: unknown field detection when `deny_unknown_fields` is active
    if (schema.deny_unknown_fields) {
        let j: usize = 0;
        while (j < table.slots.items.len) {
            let slot = &table.slots.items[j];
            if (!schema.hasField(slot.key)) {
                let saved_len = prefix.len;
                if (saved_len > 0) {
                    prefix.appendByte('.') catch return error.OutOfMemory;
                }
                prefix.appendSlice(slot.key) catch return error.OutOfMemory;
                try pushViolation(allocator, report, .UnknownField, prefix.items, "unknown field not permitted by schema");
                prefix.len = saved_len;
                prefix.items = if (saved_len == 0) { prefix.buf[0..0] } else { prefix.buf[0..saved_len] };
            }
            j += 1;
        }
    }
}

fn validateFieldValue(
    allocator: std.mem.Allocator,
    val: *const TomlValue,
    field: *const TomlSchemaField,
    prefix: *OwnedBytes,
    report: *SchemaValidationReport,
): !void {
    if (!field.expected_type.matches(val.kind, field.allow_int_as_float)) {
        try pushViolation(allocator, report, .TypeMismatch, prefix.items, "value type does not match schema");
        return;
    }
    if (val.kind == .Integer) {
        if (mn := field.min_int) {
            if (val.int_val < mn) {
                try pushViolation(allocator, report, .BelowMinimum, prefix.items, "integer is below schema minimum");
            }
        }
        if (mx := field.max_int) {
            if (val.int_val > mx) {
                try pushViolation(allocator, report, .AboveMaximum, prefix.items, "integer exceeds schema maximum");
            }
        }
    } else if (val.kind == .Float) {
        if (mn := field.min_float) {
            if (val.float_val < mn) {
                try pushViolation(allocator, report, .BelowMinimum, prefix.items, "float is below schema minimum");
            }
        }
        if (mx := field.max_float) {
            if (val.float_val > mx) {
                try pushViolation(allocator, report, .AboveMaximum, prefix.items, "float exceeds schema maximum");
            }
        }
    } else if (val.kind == .String) {
        if (ml := field.min_len) {
            if (val.str_val.len < ml) {
                try pushViolation(allocator, report, .StringTooShort, prefix.items, "string shorter than minimum length");
            }
        }
        if (xl := field.max_len) {
            if (val.str_val.len > xl) {
                try pushViolation(allocator, report, .StringTooLong, prefix.items, "string longer than maximum length");
            }
        }
        if (rp := field.required_prefix) {
            if (!std.mem.startsWith(u8, val.str_val, rp)) {
                try pushViolation(allocator, report, .StringConstraint, prefix.items, "string missing required prefix");
            }
        }
        if (rs := field.required_suffix) {
            if (!std.mem.endsWith(u8, val.str_val, rs)) {
                try pushViolation(allocator, report, .StringConstraint, prefix.items, "string missing required suffix");
            }
        }
        if (field.allowed_strings.len > 0) {
            let matched = false;
            let k: usize = 0;
            while (k < field.allowed_strings.len) {
                if (std.mem.eql(u8, val.str_val, field.allowed_strings[k])) {
                    matched = true;
                    break;
                }
                k += 1;
            }
            if (!matched) {
                try pushViolation(allocator, report, .StringConstraint, prefix.items, "string value not in allowed set");
            }
        }
    } else if (val.kind == .Array) {
        let n = val.array_val.items.len;
        if (mi := field.min_items) {
            if (n < mi) {
                try pushViolation(allocator, report, .ArrayTooShort, prefix.items, "array has fewer items than required");
            }
        }
        if (xi := field.max_items) {
            if (n > xi) {
                try pushViolation(allocator, report, .ArrayTooLong, prefix.items, "array has more items than allowed");
            }
        }
        if (field.array_element_type != .Any) {
            let k: usize = 0;
            while (k < n) {
                if (!field.array_element_type.matches(val.array_val.items[k].kind, field.allow_int_as_float)) {
                    try pushViolation(allocator, report, .ArrayElementInvalid, prefix.items, "array element type mismatch");
                    break;
                }
                k += 1;
            }
        }
        if (field.unique_items and n > 1) {
            let a: usize = 0;
            let dup_found = false;
            while (a < n and !dup_found) {
                let b = a + 1;
                while (b < n) {
                    if (val.array_val.items[a].deepEql(val.array_val.items[b])) {
                        try pushViolation(allocator, report, .ArrayElementInvalid, prefix.items, "array contains duplicate elements");
                        dup_found = true;
                        break;
                    }
                    b += 1;
                }
                a += 1;
            }
        }
    } else if (val.kind == .Table) {
        if (sub := field.nested_schema) {
            try validateTableRec(allocator, &val.table_val, sub, prefix, report);
        }
    }
}

fn pushViolation(
    allocator: std.mem.Allocator,
    report: *SchemaValidationReport,
    kind: SchemaViolationKind,
    path: []const u8,
    msg: []const u8,
): !void {
    let pdup = try unsafe { allocator.dupe(u8, path) };
    report.violations.push(SchemaViolation{
        kind: kind,
        path: pdup,
        message: msg,
    }) catch return error.OutOfMemory;
}

/// Injects missing default values declared in `schema` into `table` recursively. Returns count of injected fields.
@cfg(FEATURE_TOML_SCHEMA)
pub fn hydrateTableDefaults(
    allocator: std.mem.Allocator,
    table: *TomlTable,
    schema: *const TomlSchema,
): !usize {
    let injected: usize = 0;
    let i: usize = 0;
    while (i < schema.fields.items.len) {
        let field = &schema.fields.items[i];
        if (!table.containsKey(field.name)) {
            if (def := field.default_value) {
                let kdup = try unsafe { allocator.dupe(u8, field.name) };
                let vdup = try def.deepClone(allocator);
                * = try table.insert(allocator, kdup, vdup);
                injected += 1;
            } else if (sub := field.nested_schema) {
                let child = TomlTable.new();
                let sub_inj = try hydrateTableDefaults(allocator, &child, sub);
                if (sub_inj > 0) {
                    let kdup = try unsafe { allocator.dupe(u8, field.name) };
                    * = try table.insert(allocator, kdup, TomlValue.fromTable(child));
                    injected += sub_inj;
                } else {
                    child.deinit(allocator);
                }
            }
        } else if (sub := field.nested_schema) {
            if (existing := table.getMut(field.name)) {
                if (existing.kind == .Table) {
                    injected += try hydrateTableDefaults(allocator, &existing.table_val, sub);
                }
            }
        }
        i += 1;
    }
    return injected;
}
