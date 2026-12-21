import { strEq } from "cap:ascii";
import { SchemaType, SchemaFormat, SchemaNode, RefResolver } from "./schema.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub enum CodegenOpKind {
    emit_literal,
    emit_string,
    emit_unsafe_string,
    emit_integer,
    emit_number,
    emit_boolean,
    emit_date_time,
    emit_date,
    emit_time,
    emit_null,
    emit_generic,
    begin_object,
    end_object,
    begin_array,
    end_array,
    check_required,
    enter_property,
    leave_property,
}

pub struct CodegenInstruction {
    pub op: CodegenOpKind,
    pub arg: []const u8 = "",
    pub nullable: bool = false,
}

pub struct CompiledPlan {
    pub instructions: []const CodegenInstruction,
    pub estimated_static_bytes: usize,
    pub max_depth: usize,
    pub uses_validator: bool,
    pub uses_ref: bool,
}

pub struct CodegenContext {
    pub resolver: RefResolver,
    pub ops: std.ArrayList(CodegenInstruction),
    pub static_bytes: usize = 0,
    pub max_depth: usize = 0,
    pub uses_validator: bool = false,
    pub uses_ref: bool = false,

    pub static fn init(resolver: RefResolver): CodegenContext {
        return CodegenContext{
            .resolver = resolver,
            .ops = .empty,
        };
    }

    pub fn emit(*_, alloc: std.mem.Allocator, op: CodegenOpKind, arg: []const u8, nullable: bool): !void {
        if (op == CodegenOpKind.emit_literal) _.static_bytes += arg.len;
        try _.ops.append(alloc, CodegenInstruction{
            .op = op,
            .arg = arg,
            .nullable = nullable,
        });
    }

    pub fn compileNode(*_, alloc: std.mem.Allocator, schema: *const SchemaNode, depth: usize): !void {
        if (depth > _.max_depth) _.max_depth = depth;
        if (depth > 32) {
            try _.emit(alloc, CodegenOpKind.emit_generic, "", false);
            return;
        }

        if (schema.ref.len > 0) {
            _.uses_ref = true;
            const target = _.resolver.resolve(schema.ref) orelse {
                try _.emit(alloc, CodegenOpKind.emit_generic, "", schema.nullable);
                return;
            };
            try _.compileNode(alloc, target, depth + 1);
            return;
        }

        if (schema.any_of.len > 0 or schema.one_of.len > 0 or schema.if_schema != null) {
            _.uses_validator = true;
        }

        switch (schema.kind) {
            .null_type => try _.emit(alloc, CodegenOpKind.emit_null, "null", true),
            .boolean_type => try _.emit(alloc, CodegenOpKind.emit_boolean, "", schema.nullable),
            .integer_type => try _.emit(alloc, CodegenOpKind.emit_integer, "", schema.nullable),
            .number_type => try _.emit(alloc, CodegenOpKind.emit_number, "", schema.nullable),
            .string_type => {
                const op = switch (schema.format) {
                    .date_time => CodegenOpKind.emit_date_time,
                    .date => CodegenOpKind.emit_date,
                    .time => CodegenOpKind.emit_time,
                    .unsafe_str => CodegenOpKind.emit_unsafe_string,
                    else => CodegenOpKind.emit_string,
                };
                try _.emit(alloc, op, "", schema.nullable);
            },
            .array_type => {
                try _.emit(alloc, CodegenOpKind.begin_array, "[", schema.nullable);
                if (schema.items != null) {
                    try _.compileNode(alloc, schema.items.?, depth + 1);
                } else if (schema.tuple_items.len > 0) {
                    for (t of schema.tuple_items) {
                        try _.compileNode(alloc, t, depth + 1);
                    }
                } else {
                    try _.emit(alloc, CodegenOpKind.emit_generic, "", false);
                }
                try _.emit(alloc, CodegenOpKind.end_array, "]", false);
            },
            .object_type => {
                try _.emit(alloc, CodegenOpKind.begin_object, "{", schema.nullable);
                for (p of schema.properties) {
                    if (schema.isRequired(p.name)) {
                        try _.emit(alloc, CodegenOpKind.check_required, p.name, false);
                    }
                    try _.emit(alloc, CodegenOpKind.enter_property, p.name, false);
                    try _.compileNode(alloc, p.schema, depth + 1);
                    try _.emit(alloc, CodegenOpKind.leave_property, p.name, false);
                }
                try _.emit(alloc, CodegenOpKind.end_object, "}", false);
            },
            .multi_type, .any_type => try _.emit(alloc, CodegenOpKind.emit_generic, "", schema.nullable),
        }
    }

    pub fn finish(*_, alloc: std.mem.Allocator): !CompiledPlan {
        return CompiledPlan{
            .instructions = try _.ops.toOwnedSlice(alloc),
            .estimated_static_bytes = _.static_bytes,
            .max_depth = _.max_depth,
            .uses_validator = _.uses_validator,
            .uses_ref = _.uses_ref,
        };
    }
}

pub fn compileSchemaPlan(alloc: std.mem.Allocator, root: *const SchemaNode, resolver: RefResolver): !CompiledPlan {
    let ctx = CodegenContext.init(resolver);
    try ctx.compileNode(alloc, root, 0);
    return ctx.finish(alloc);
}

pub fn formatPlanDebug(alloc: std.mem.Allocator, plan: CompiledPlan): ![]u8 {
    let out = OwnedBytes.init(alloc);
    const hdr = try std.fmt.allocPrint(
        alloc,
        "// fast-json-stringify plan: ops={d}, max_depth={d}, uses_ref={s}, uses_validator={s}\n",
        .{
            plan.instructions.len,
            plan.max_depth,
            if (plan.uses_ref) "true" else "false",
            if (plan.uses_validator) "true" else "false",
        },
    );
    defer { unsafe { alloc.free(hdr); } }
    try out.appendSlice(hdr);
    for (inst of plan.instructions) {
        const line = try std.fmt.allocPrint(
            alloc,
            "  {s} \"{s}\" (nullable={s})\n",
            .{ @tagName(inst.op), inst.arg, if (inst.nullable) "true" else "false" },
        );
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(line);
    }
    return out.toOwnedSlice();
}
