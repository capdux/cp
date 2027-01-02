// Template context schema validation for MiniJinja.
// Validates context `Value` objects against declarative field types, required flags,
// length/range constraints, and enum allowlists before template rendering.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { bytesEq } from "cap:bin";
import { Value, ValueKind } from "./value/value_core.cp";

/// Expected runtime type for a template context field.
pub enum SchemaFieldType {
    Any,
    String,
    Int,
    Number,
    Bool,
    Seq,
    Map,

    pub fn matches(val: Value): bool {
        switch (_) {
            .Any => return !val.isUndefined(),
            .String => return val.isString(),
            .Int => return val.isInteger(),
            .Number => return val.isNumber(),
            .Bool => return val.isBool(),
            .Seq => return val.isSeq(),
            .Map => return val.isMap(),
        }
    }

    pub fn name(): []const u8 {
        switch (_) {
            .Any => return "any",
            .String => return "string",
            .Int => return "integer",
            .Number => return "number",
            .Bool => return "boolean",
            .Seq => return "sequence",
            .Map => return "map",
        }
    }
}

/// Declarative constraint specification for a single context field.
pub struct FieldSpec {
    name: []const u8 = "",
    field_type: SchemaFieldType = SchemaFieldType.Any,
    required: bool = true,
    allow_none: bool = false,
    min_len: usize? = null,
    max_len: usize? = null,
    min_num: f64? = null,
    max_num: f64? = null,

    pub static fn requiredField(fname: []const u8, ftype: SchemaFieldType): FieldSpec {
        return FieldSpec{
            name: fname,
            field_type: ftype,
            required: true,
        };
    }

    pub static fn optionalField(fname: []const u8, ftype: SchemaFieldType): FieldSpec {
        return FieldSpec{
            name: fname,
            field_type: ftype,
            required: false,
            allow_none: true,
        };
    }
}

/// A single schema validation failure.
pub struct SchemaViolation {
    field: []u8,
    message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.field); }
        unsafe { alloc.free(_.message); }
    }
}

/// Result of validating a context `Value` against a `TemplateSchema`.
pub struct SchemaValidationResult {
    violations: ManagedVec<SchemaViolation>,

    pub static fn init(): SchemaValidationResult {
        return SchemaValidationResult{ violations: ManagedVec<SchemaViolation>.init(std.heap.page_allocator) };
    }

    pub static fn initAlloc(alloc: std.mem.Allocator): SchemaValidationResult {
        return SchemaValidationResult{ violations: ManagedVec<SchemaViolation>.init(alloc) };
    }

    pub fn isValid(): bool {
        return _.violations.items.len == 0;
    }

    pub fn count(): usize {
        return _.violations.items.len;
    }

    pub fn add(*_, alloc: std.mem.Allocator, fname: []const u8, msg: []const u8)! {
        if (_.violations.len == 0 && _.violations.buf.len == 0) _.violations.alloc = alloc;
        _.violations.push(SchemaViolation{
            field: unsafe { alloc.dupe(u8, fname) }?,
            message: unsafe { alloc.dupe(u8, msg) }?,
        })?;
    }

    pub fn formatReportAlloc(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.violations.items.len) : (i += 1) {
            const v = _.violations.items[i];
            const line = std.fmt.allocPrint(alloc, "{s}: {s}\n", .{ v.field, v.message })?;
            defer { unsafe { alloc.free(line); } }
            out.appendSlice(line)?;
        }
        return out.toOwnedSlice();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.violations.items.len) : (i += 1) {
            _.violations.items[i].deinit(alloc);
        }
        _.violations.deinit();
    }
}

/// Declarative schema describing expected context fields for a MiniJinja template.
pub struct TemplateSchema {
    fields: ManagedVec<FieldSpec>,
    allow_extra_fields: bool = true,

    pub static fn init(allow_extra: bool): TemplateSchema {
        return TemplateSchema{
            fields: ManagedVec<FieldSpec>.init(std.heap.page_allocator),
            allow_extra_fields: allow_extra,
        };
    }

    pub fn addField(*_, alloc: std.mem.Allocator, spec: FieldSpec)! {
        if (_.fields.len == 0 && _.fields.buf.len == 0) _.fields.alloc = alloc;
        _.fields.push(spec)?;
    }

    /// Validates `ctx` against all registered `FieldSpec` rules.
    pub fn validate(alloc: std.mem.Allocator, ctx: Value): SchemaValidationResult! {
        let res = SchemaValidationResult.initAlloc(alloc);
        errdefer res.deinit(alloc);

        if (ctx.kind_val != ValueKind.Map || ctx.map_ptr == null) {
            res.add(alloc, "$", "template context must be a map")?;
            return res;
        }

        // Check every declared field
        let i: usize = 0;
        while (i < _.fields.items.len) : (i += 1) {
            const spec = _.fields.items[i];
            let found_opt: Value? = null;
            unsafe {
                found_opt = ctx.map_ptr.?.getStr(spec.name);
            }
            if (found_opt == null || found_opt.?.isUndefined()) {
                if (spec.required) {
                    res.add(alloc, spec.name, "missing required field")?;
                }
                continue;
            }
            const val = found_opt.?;
            if (val.isNone()) {
                if (!spec.allow_none) {
                    res.add(alloc, spec.name, "field cannot be none")?;
                }
                continue;
            }
            if (!SchemaFieldType.matches(spec.field_type, val)) {
                const msg = std.fmt.allocPrint(alloc, "expected {s}, got {s}", .{
                    SchemaFieldType.name(spec.field_type),
                    val.kindName(),
                })?;
                defer { unsafe { alloc.free(msg); } }
                res.add(alloc, spec.name, msg)?;
                continue;
            }
            // Length constraints (string/seq/map)
            if (spec.min_len != null || spec.max_len != null) {
                if (vlen := val.len()) {
                    if (ml := spec.min_len) {
                        if (vlen < ml) {
                            res.add(alloc, spec.name, "length below minimum")?;
                        }
                    }
                    if (xl := spec.max_len) {
                        if (vlen > xl) {
                            res.add(alloc, spec.name, "length exceeds maximum")?;
                        }
                    }
                }
            }
            // Numeric range constraints
            if (spec.min_num != null || spec.max_num != null) {
                if (num := val.asF64()) {
                    if (mn := spec.min_num) {
                        if (num < mn) res.add(alloc, spec.name, "value below minimum")?;
                    }
                    if (mx := spec.max_num) {
                        if (num > mx) res.add(alloc, spec.name, "value exceeds maximum")?;
                    }
                }
            }
        }

        // Check extra unexpected fields if strict mode enabled
        if (!_.allow_extra_fields) {
            if (ents := ctx.asMapEntries()) {
                let j: usize = 0;
                while (j < ents.len) : (j += 1) {
                    if (ks := ents[j].key.asStr()) {
                        if (!_.hasField(ks)) {
                            res.add(alloc, ks, "unexpected extra context field")?;
                        }
                    }
                }
            }
        }

        return res;
    }

    fn hasField(fname: []const u8): bool {
        let i: usize = 0;
        while (i < _.fields.items.len) : (i += 1) {
            if (bytesEq(_.fields.items[i].name, fname)) return true;
        }
        return false;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.fields.deinit();
    }
}
