const std = @import("std");
import { SerovalConstant } from "./constants.cp";
import { ValueKind, ValuePool, NO_VAL } from "./value.cp";

pub enum ValidatorKind: u8 {
    Any,
    String,
    Number,
    Boolean,
    BigInt,
    Null,
    Undefined,
    Date,
    RegExp,
    ArrayBuffer,
    TypedArray,
    Error,
    Array,
    Object,
    Optional,
    Union,
}

pub struct FieldSchema {
    pub key: []const u8,
    pub schema_id: usize,
}

pub struct ValidatorNode {
    pub kind: ValidatorKind,
    pub inner_id: usize = NO_VAL,
    pub fields: std.ArrayList(FieldSchema) = .empty,
    pub variants: std.ArrayList(usize) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.fields.deinit(allocator);
        _.variants.deinit(allocator);
    }
}

pub struct ValidatorArena {
    pub nodes: std.ArrayList(ValidatorNode) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].deinit(allocator);
        }
        _.nodes.deinit(allocator);
    }

    pub fn string(*_, allocator: std.mem.Allocator): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(allocator, ValidatorNode{ kind: ValidatorKind.String });
        return id;
    }

    pub fn number(*_, allocator: std.mem.Allocator): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(allocator, ValidatorNode{ kind: ValidatorKind.Number });
        return id;
    }

    pub fn boolean(*_, allocator: std.mem.Allocator): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(allocator, ValidatorNode{ kind: ValidatorKind.Boolean });
        return id;
    }

    pub fn bigint(*_, allocator: std.mem.Allocator): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(allocator, ValidatorNode{ kind: ValidatorKind.BigInt });
        return id;
    }

    pub fn array(*_, allocator: std.mem.Allocator, elem_schema: usize): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(allocator, ValidatorNode{ kind: ValidatorKind.Array, inner_id: elem_schema });
        return id;
    }

    pub fn optional(*_, allocator: std.mem.Allocator, inner_schema: usize): !usize {
        const id = _.nodes.items.len;
        try _.nodes.append(allocator, ValidatorNode{ kind: ValidatorKind.Optional, inner_id: inner_schema });
        return id;
    }

    pub fn object(*_, allocator: std.mem.Allocator, fields: []const FieldSchema): !usize {
        const id = _.nodes.items.len;
        let node = ValidatorNode{ kind: ValidatorKind.Object };
        try node.fields.appendSlice(allocator, fields);
        try _.nodes.append(allocator, node);
        return id;
    }

    pub fn unionOf(*_, allocator: std.mem.Allocator, variants: []const usize): !usize {
        const id = _.nodes.items.len;
        let node = ValidatorNode{ kind: ValidatorKind.Union };
        try node.variants.appendSlice(allocator, variants);
        try _.nodes.append(allocator, node);
        return id;
    }

    pub fn validate(schema_id: usize, pool: *const ValuePool, val_id: usize): bool {
        if (schema_id >= _.nodes.items.len) return false;
        const s = &_.nodes.items[schema_id];
        if (val_id == NO_VAL) {
            return s.kind == ValidatorKind.Undefined || s.kind == ValidatorKind.Optional;
        }
        const v = pool.get(val_id);
        if (s.kind == ValidatorKind.Any) return true;
        if (s.kind == ValidatorKind.String) return v.kind == ValueKind.String;
        if (s.kind == ValidatorKind.Number) {
            return v.kind == ValueKind.Number ||
                (v.kind == ValueKind.Constant && (v.constant == SerovalConstant.NegativeZero ||
                    v.constant == SerovalConstant.Infinity ||
                    v.constant == SerovalConstant.NegativeInfinity ||
                    v.constant == SerovalConstant.NaN));
        }
        if (s.kind == ValidatorKind.Boolean) {
            return v.kind == ValueKind.Constant &&
                (v.constant == SerovalConstant.True || v.constant == SerovalConstant.False);
        }
        if (s.kind == ValidatorKind.BigInt) return v.kind == ValueKind.BigInt;
        if (s.kind == ValidatorKind.Null) return v.kind == ValueKind.Constant && v.constant == SerovalConstant.Null;
        if (s.kind == ValidatorKind.Undefined) return v.kind == ValueKind.Constant && v.constant == SerovalConstant.Undefined;
        if (s.kind == ValidatorKind.Date) return v.kind == ValueKind.Date;
        if (s.kind == ValidatorKind.RegExp) return v.kind == ValueKind.RegExp;
        if (s.kind == ValidatorKind.ArrayBuffer) return v.kind == ValueKind.ArrayBuffer;
        if (s.kind == ValidatorKind.TypedArray) return v.kind == ValueKind.TypedArray || v.kind == ValueKind.BigIntTypedArray;
        if (s.kind == ValidatorKind.Error) return v.kind == ValueKind.Error || v.kind == ValueKind.AggregateError;
        if (s.kind == ValidatorKind.Optional) {
            if (v.kind == ValueKind.Constant && v.constant == SerovalConstant.Undefined) return true;
            return _.validate(s.inner_id, pool, val_id);
        }
        if (s.kind == ValidatorKind.Union) {
            let i: usize = 0;
            while (i < s.variants.items.len) : (i += 1) {
                if (_.validate(s.variants.items[i], pool, val_id)) return true;
            }
            return false;
        }
        if (s.kind == ValidatorKind.Array) {
            if (v.kind != ValueKind.Array) return false;
            let i: usize = 0;
            while (i < v.items.items.len) : (i += 1) {
                if (!_.validate(s.inner_id, pool, v.items.items[i])) return false;
            }
            return true;
        }
        if (s.kind == ValidatorKind.Object) {
            if (v.kind != ValueKind.Object) return false;
            let fi: usize = 0;
            while (fi < s.fields.items.len) : (fi += 1) {
                const f = s.fields.items[fi];
                let found_id: usize = NO_VAL;
                let pi: usize = 0;
                while (pi < v.props.items.len) : (pi += 1) {
                    if (std.mem.eql(u8, v.props.items[pi].key, f.key)) {
                        found_id = v.props.items[pi].value_id;
                        break;
                    }
                }
                if (!_.validate(f.schema_id, pool, found_id)) return false;
            }
            return true;
        }
        return false;
    }
}
