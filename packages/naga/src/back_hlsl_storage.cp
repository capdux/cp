// HLSL Backend ByteAddressBuffer / RWByteAddressBuffer codegen:
// access chain lowering (`fillAccessChain`), byte address formatting,
// recursive composite loads (`Load`, `Load2`, `Load3`, `Load4`, `Load<T>`),
// recursive composite stores (`Store`, `Store2`, `Store3`, `Store4`, `Store<T>`),
// and storage buffer atomics (`Interlocked*`).
// Ported from `naga-31.0.1/src/back/hlsl/storage.rs`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { Handle } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    AddressSpace,
} from "./ir_types.cp";
import {
    Expression,
    GlobalVariable,
    AtomicFunction,
} from "./ir_expr.cp";
import { Module } from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { Alignment } from "./proc_layouter.cp";
import { NameMap, NameKey } from "./proc_namer.cp";
import { INDENT, Level, FunctionCtx } from "./back_common.cp";
import {
    Options,
    SubAccess,
    DYNAMIC_STORAGE_BUFFER_OFFSETS_PREFIX,
} from "./back_hlsl_types.cp";
import {
    scalarToHlslStr,
    scalarKindToHlslCast,
    vectorSizeToHlslStr,
    vectorSizeU32,
    atomicFunctionToHlslSuffix,
    typeInnerIsMatCx2,
    writeHlslScalarOrVector,
    writeHlslMatrixType,
} from "./back_hlsl_conv.cp";
import {
    writeHlslTypePrefix,
    writeHlslTypeArraySuffix,
    writeWrappedConstructorFunctionName,
} from "./back_hlsl_help.cp";

/// Temporary variable prefix used when decomposing composite storage buffer writes.
pub const STORE_TEMP_NAME: string = "_value";

/// A `SubAccess` step whose dynamic index expression has already been rendered to HLSL text.
pub enum ResolvedSubAccess {
    /// Constant byte offset.
    Offset: u32,
    /// Dynamic index HLSL expression multiplied by `stride`.
    Index: {
        expr_text: string,
        stride: u32,
    },
    /// Dynamic storage buffer offset from `__dynamic_buffer_offsets<group>._<offset_index>`.
    BufferOffset: {
        group: u32,
        offset_index: u32,
    },
}

/// Source value being written during `writeStorageStore`.
pub enum ResolvedStoreValue {
    /// Already-formatted HLSL expression string.
    ExprText: string,
    /// Element of a temporary composite variable (`_value<depth>[<index>]`).
    TempIndex: {
        depth: usize,
        index: u32,
        ty: TypeResolution,
    },
    /// Member of a temporary struct variable (`_value<depth>.<member>`).
    TempAccess: {
        depth: usize,
        base: Handle(Type),
        member_index: u32,
    },
    /// Column of a `matCx2` member inside a temporary struct (`_value<depth>.<member>_<col>`).
    TempColumnAccess: {
        depth: usize,
        base: Handle(Type),
        member_index: u32,
        column: u32,
    },
}

/// Result of walking a pointer expression chain to its root storage `GlobalVariable`.
pub struct StorageAccessChain {
    var_handle: Handle(GlobalVariable),
    steps: ManagedVec<SubAccess> = ManagedVec<SubAccess>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.steps.deinit();
    }
}

/// Checks whether a pointer expression ultimately refers to an `AddressSpace.Storage` global.
pub fn findStorageRootGlobal(
    module: *const Module,
    expr_handle: Handle(Expression),
    func_ctx: *const FunctionCtx,
): Handle(GlobalVariable)? {
    let cur = expr_handle;
    let guard: usize = 0;
    while (guard < 256) {
        guard += 1;
        const expr = func_ctx.expressions.get(cur);
        switch (expr) {
            .GlobalVariable => |gh| {
                const gv = module.global_variables.get(gh);
                switch (gv.space) {
                    .Storage => return gh,
                    else => return null,
                }
            },
            .Access { base } => {
                cur = base;
            },
            .AccessIndex { base } => {
                cur = base;
            },
            else => return null,
        }
    }
    return null;
}

/// Walks a pointer expression (`GlobalVariable` / `Access` / `AccessIndex`) targeting a
/// `Storage` buffer and populates `chain_out` with byte-level `SubAccess` steps in
/// outer-to-inner order.
/// Mirrors `Writer::fill_access_chain`.
pub fn fillAccessChain(
    allocator: std.mem.Allocator,
    module: *const Module,
    options: *const Options,
    expr_handle: Handle(Expression),
    func_ctx: *const FunctionCtx,
    chain_out: *ManagedVec<SubAccess>,
): Handle(GlobalVariable)! {
    chain_out.clearRetainingCapacity();

    let reversed = ManagedVec<SubAccess>.init(allocator);
    defer reversed.deinit();

    let cur = expr_handle;
    let root_global: Handle(GlobalVariable)? = null;

    let guard: usize = 0;
    let done = false;
    while (guard < 256 && !done) {
        guard += 1;
        const expr = func_ctx.expressions.get(cur);
        switch (expr) {
            .GlobalVariable => |gh| {
                root_global = gh;
                const gv = module.global_variables.get(gh);
                if (rb := gv.binding) {
                    if (target := options.resolveResourceBinding(rb)) {
                        if (dyn_idx := target.dynamic_storage_buffer_offsets_index) {
                            try reversed.push(.BufferOffset {
                                group: rb.group,
                                offset_index: dyn_idx,
                            });
                        }
                    }
                }
                done = true;
            },
            .Access { base, index } => {
                const base_inner = resolvePointerTargetInner(module, base, func_ctx);
                const stride = computeDynamicAccessStride(base_inner);
                try reversed.push(.Index {
                    value: index,
                    stride: stride,
                });
                cur = base;
            },
            .AccessIndex { base, index } => {
                const base_inner = resolvePointerTargetInner(module, base, func_ctx);
                const offset = computeStaticAccessOffset(base_inner, index);
                if (offset != 0) {
                    try reversed.push(.Offset(offset));
                }
                cur = base;
            },
            else => return error.InvalidExpression,
        }
    }

    const gh = root_global ?? return error.InvalidExpression;

    // Reverse into outer-to-inner order
    let i = reversed.items.len;
    while (i > 0) {
        i -= 1;
        try chain_out.push(reversed.items[i]);
    }

    return gh;
}

/// Resolves the pointee `TypeInner` of a pointer/value expression for access-chain stride calculation.
fn resolvePointerTargetInner(
    module: *const Module,
    expr_handle: Handle(Expression),
    func_ctx: *const FunctionCtx,
): TypeInner {
    const inner = func_ctx.resolveType(expr_handle, &module.types);
    return switch (inner) {
        .Pointer { base } => module.types.get(base).inner,
        .ValuePointer { size, scalar } => if (sz := size) TypeInner.Vector { size: sz, scalar: scalar } else TypeInner.Scalar(scalar),
        else => inner,
    };
}

/// Computes the byte stride for a dynamic `Access` into `base_inner`.
pub fn computeDynamicAccessStride(base_inner: TypeInner): u32 {
    return switch (base_inner) {
        .Array { stride } => stride,
        .Vector { scalar } => u32(scalar.width),
        .Matrix { rows, scalar } => Alignment.fromVectorSize(rows).value * u32(scalar.width),
        else => 4,
    };
}

/// Computes the constant byte offset for a static `AccessIndex` into `base_inner`.
pub fn computeStaticAccessOffset(base_inner: TypeInner, index: u32): u32 {
    return switch (base_inner) {
        .Struct { members } => if (index < members.len) members[index].offset else 0,
        .Array { stride } => index * stride,
        .Vector { scalar } => index * u32(scalar.width),
        .Matrix { rows, scalar } => index * Alignment.fromVectorSize(rows).value * u32(scalar.width),
        else => 0,
    };
}

/// Writes the summed HLSL byte-address expression from a `ResolvedSubAccess` chain.
/// Mirrors `Writer::write_storage_address`.
pub fn writeStorageAddress(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    chain: []const ResolvedSubAccess,
): void! {
    * = allocator;
    if (chain.len == 0) {
        try out.appendByte('0');
        return;
    }
    let const_sum: u32 = 0;
    let wrote_any = false;
    for (step of chain) {
        switch (step) {
            .Offset => |off| {
                const_sum += off;
            },
            .BufferOffset { group, offset_index } => {
                if (wrote_any) {
                    try out.appendByte('+');
                }
                let buf: [64]u8 = [0; 64];
                const s = std.fmt.bufPrint(&buf, "{s}{d}._{d}", [DYNAMIC_STORAGE_BUFFER_OFFSETS_PREFIX, group, offset_index]) catch "";
                try out.appendSlice(s);
                wrote_any = true;
            },
            .Index { expr_text, stride } => {
                if (wrote_any) {
                    try out.appendByte('+');
                }
                let buf: [32]u8 = [0; 32];
                const s = std.fmt.bufPrint(&buf, "*{d}", [stride]) catch "*4";
                try out.appendByte('(');
                try out.appendSlice(expr_text);
                try out.appendByte(')');
                try out.appendSlice(s);
                wrote_any = true;
            },
        }
    }
    if (const_sum != 0 || !wrote_any) {
        if (wrote_any) {
            try out.appendByte('+');
        }
        let buf: [24]u8 = [0; 24];
        const s = std.fmt.bufPrint(&buf, "{d}", [const_sum]) catch "0";
        try out.appendSlice(s);
    }
}

/// Recursively emits a `ByteAddressBuffer` load expression for `result_ty`.
/// Mirrors `Writer::write_storage_load`.
pub fn writeStorageLoad(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    module: *const Module,
    names: *const NameMap,
    var_handle: Handle(GlobalVariable),
    result_ty: TypeResolution,
    chain: *ManagedVec<ResolvedSubAccess>,
): void! {
    const inner = result_ty.innerWith(&module.types);
    const var_name = names.get(.GlobalVariable(var_handle)) ?? "storage_buf";

    switch (inner) {
        .Scalar => |scalar| {
            if (scalar.width == 4 && scalar.kind != .Bool) {
                const cast = try scalarKindToHlslCast(scalar.kind);
                try out.appendSlice(cast);
                try out.appendByte('(');
                try out.appendSlice(var_name);
                try out.appendSlice(".Load(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice("))");
            } else if (scalar.kind == .Bool) {
                try out.appendByte('(');
                try out.appendSlice(var_name);
                try out.appendSlice(".Load(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice(") != 0u)");
            } else {
                const ty_str = try scalarToHlslStr(scalar);
                try out.appendSlice(var_name);
                try out.appendSlice(".Load<");
                try out.appendSlice(ty_str);
                try out.appendSlice(">(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendByte(')');
            }
        },
        .Vector { size, scalar } => {
            const sz_str = vectorSizeToHlslStr(size);
            if (scalar.width == 4 && scalar.kind != .Bool) {
                const cast = try scalarKindToHlslCast(scalar.kind);
                try out.appendSlice(cast);
                try out.appendByte('(');
                try out.appendSlice(var_name);
                try out.appendSlice(".Load");
                try out.appendSlice(sz_str);
                try out.appendByte('(');
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice("))");
            } else {
                try out.appendSlice(var_name);
                try out.appendSlice(".Load<");
                try writeHlslScalarOrVector(allocator, out, scalar, size);
                try out.appendSlice(">(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendByte(')');
            }
        },
        .Matrix { columns, rows, scalar } => {
            try writeHlslMatrixType(allocator, out, columns, rows, scalar, false);
            try out.appendByte('(');
            const row_stride = Alignment.fromVectorSize(rows).value * u32(scalar.width);
            const col_count = vectorSizeU32(columns);
            let c: u32 = 0;
            while (c < col_count) {
                if (c > 0) {
                    try out.appendSlice(", ");
                }
                try chain.push(.Offset(c * row_stride));
                try writeStorageLoad(
                    allocator,
                    out,
                    module,
                    names,
                    var_handle,
                    .Value(.Vector { size: rows, scalar: scalar }),
                    chain,
                );
                * = chain.pop();
                c += 1;
            }
            try out.appendByte(')');
        },
        .Array { base, size, stride } => {
            const count: u32 = switch (size) {
                .Constant => |n| n,
                else => 1,
            };
            if (h := result_ty.handle()) {
                try writeWrappedConstructorFunctionName(allocator, out, h, module, names);
            } else {
                try out.appendSlice("ConstructArray");
            }
            try out.appendByte('(');
            let i: u32 = 0;
            while (i < count) {
                if (i > 0) {
                    try out.appendSlice(", ");
                }
                try chain.push(.Offset(i * stride));
                try writeStorageLoad(allocator, out, module, names, var_handle, .Handle(base), chain);
                * = chain.pop();
                i += 1;
            }
            try out.appendByte(')');
        },
        .Struct { members } => {
            if (h := result_ty.handle()) {
                try writeWrappedConstructorFunctionName(allocator, out, h, module, names);
            } else {
                try out.appendSlice("ConstructStruct");
            }
            try out.appendByte('(');
            let i: usize = 0;
            while (i < members.len) {
                if (i > 0) {
                    try out.appendSlice(", ");
                }
                const m = members[i];
                try chain.push(.Offset(m.offset));
                try writeStorageLoad(allocator, out, module, names, var_handle, .Handle(m.ty), chain);
                * = chain.pop();
                i += 1;
            }
            try out.appendByte(')');
        },
        .Atomic => |scalar| {
            // Atomic load via InterlockedOr(addr, 0, val) or Load
            if (scalar.width == 4) {
                const cast = try scalarKindToHlslCast(scalar.kind);
                try out.appendSlice(cast);
                try out.appendByte('(');
                try out.appendSlice(var_name);
                try out.appendSlice(".Load(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice("))");
            } else {
                const ty_str = try scalarToHlslStr(scalar);
                try out.appendSlice(var_name);
                try out.appendSlice(".Load<");
                try out.appendSlice(ty_str);
                try out.appendSlice(">(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendByte(')');
            }
        },
        else => return error.InvalidType,
    }
}

/// Writes the HLSL expression for a `ResolvedStoreValue`.
fn writeResolvedStoreValue(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    names: *const NameMap,
    value: ResolvedStoreValue,
): void! {
    * = allocator;
    let buf: [64]u8 = [0; 64];
    switch (value) {
        .ExprText => |txt| {
            try out.appendSlice(txt);
        },
        .TempIndex { depth, index } => {
            const s = std.fmt.bufPrint(&buf, "{s}{d}[{d}]", [STORE_TEMP_NAME, depth, index]) catch "";
            try out.appendSlice(s);
        },
        .TempAccess { depth, base, member_index } => {
            const mname = names.get(.StructMember { ty: base, member: member_index }) ?? "member";
            const s = std.fmt.bufPrint(&buf, "{s}{d}.{s}", [STORE_TEMP_NAME, depth, mname]) catch "";
            try out.appendSlice(s);
        },
        .TempColumnAccess { depth, base, member_index, column } => {
            const mname = names.get(.StructMember { ty: base, member: member_index }) ?? "member";
            const s = std.fmt.bufPrint(&buf, "{s}{d}.{s}_{d}", [STORE_TEMP_NAME, depth, mname, column]) catch "";
            try out.appendSlice(s);
        },
    }
}

/// Recursively emits `RWByteAddressBuffer.Store*` statements for `value` of type `ty_res`.
/// Mirrors `Writer::write_storage_store`.
pub fn writeStorageStore(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    module: *const Module,
    names: *const NameMap,
    var_handle: Handle(GlobalVariable),
    value: ResolvedStoreValue,
    ty_res: TypeResolution,
    chain: *ManagedVec<ResolvedSubAccess>,
    level: Level,
    depth: usize,
): void! {
    const inner = ty_res.innerWith(&module.types);
    const var_name = names.get(.GlobalVariable(var_handle)) ?? "storage_buf";

    switch (inner) {
        .Scalar => |scalar| {
            try level.write(allocator, out);
            try out.appendSlice(var_name);
            if (scalar.width == 4 && scalar.kind != .Bool) {
                try out.appendSlice(".Store(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice(", asuint(");
                try writeResolvedStoreValue(allocator, out, names, value);
                try out.appendSlice("));\n");
            } else if (scalar.kind == .Bool) {
                try out.appendSlice(".Store(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice(", uint(");
                try writeResolvedStoreValue(allocator, out, names, value);
                try out.appendSlice("));\n");
            } else {
                const ty_str = try scalarToHlslStr(scalar);
                try out.appendSlice(".Store<");
                try out.appendSlice(ty_str);
                try out.appendSlice(">(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice(", ");
                try writeResolvedStoreValue(allocator, out, names, value);
                try out.appendSlice(");\n");
            }
        },
        .Vector { size, scalar } => {
            const sz_str = vectorSizeToHlslStr(size);
            try level.write(allocator, out);
            try out.appendSlice(var_name);
            if (scalar.width == 4 && scalar.kind != .Bool) {
                try out.appendSlice(".Store");
                try out.appendSlice(sz_str);
                try out.appendByte('(');
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice(", asuint(");
                try writeResolvedStoreValue(allocator, out, names, value);
                try out.appendSlice("));\n");
            } else {
                try out.appendSlice(".Store<");
                try writeHlslScalarOrVector(allocator, out, scalar, size);
                try out.appendSlice(">(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice(", ");
                try writeResolvedStoreValue(allocator, out, names, value);
                try out.appendSlice(");\n");
            }
        },
        .Matrix { columns, rows, scalar } => {
            // Bind matrix value into a scoped temporary `_value<depth>`
            try level.write(allocator, out);
            try out.appendSlice("{\n");
            const inner_lvl = level.next();
            try inner_lvl.write(allocator, out);
            try writeHlslMatrixType(allocator, out, columns, rows, scalar, false);
            let tbuf: [32]u8 = [0; 32];
            const tname = std.fmt.bufPrint(&tbuf, " {s}{d} = ", [STORE_TEMP_NAME, depth]) catch " _value0 = ";
            try out.appendSlice(tname);
            try writeResolvedStoreValue(allocator, out, names, value);
            try out.appendSlice(";\n");

            const row_stride = Alignment.fromVectorSize(rows).value * u32(scalar.width);
            const col_count = vectorSizeU32(columns);
            let c: u32 = 0;
            while (c < col_count) {
                try chain.push(.Offset(c * row_stride));
                const col_ty = TypeResolution.Value(.Vector { size: rows, scalar: scalar });
                try writeStorageStore(
                    allocator,
                    out,
                    module,
                    names,
                    var_handle,
                    .TempIndex { depth: depth, index: c, ty: col_ty },
                    col_ty,
                    chain,
                    inner_lvl,
                    depth + 1,
                );
                * = chain.pop();
                c += 1;
            }
            try level.write(allocator, out);
            try out.appendSlice("}\n");
        },
        .Array { base, size, stride } => {
            const count: u32 = switch (size) {
                .Constant => |n| n,
                else => 1,
            };
            try level.write(allocator, out);
            try out.appendSlice("{\n");
            const inner_lvl = level.next();
            try inner_lvl.write(allocator, out);
            if (h := ty_res.handle()) {
                try writeHlslTypePrefix(allocator, out, h, module, names);
                let tbuf: [32]u8 = [0; 32];
                const tname = std.fmt.bufPrint(&tbuf, " {s}{d}", [STORE_TEMP_NAME, depth]) catch " _value0";
                try out.appendSlice(tname);
                try writeHlslTypeArraySuffix(allocator, out, h, module);
                try out.appendSlice(" = ");
            } else {
                let tbuf: [32]u8 = [0; 32];
                const tname = std.fmt.bufPrint(&tbuf, "auto {s}{d} = ", [STORE_TEMP_NAME, depth]) catch "auto _value0 = ";
                try out.appendSlice(tname);
            }
            try writeResolvedStoreValue(allocator, out, names, value);
            try out.appendSlice(";\n");

            let i: u32 = 0;
            while (i < count) {
                try chain.push(.Offset(i * stride));
                const elem_ty = TypeResolution.Handle(base);
                try writeStorageStore(
                    allocator,
                    out,
                    module,
                    names,
                    var_handle,
                    .TempIndex { depth: depth, index: i, ty: elem_ty },
                    elem_ty,
                    chain,
                    inner_lvl,
                    depth + 1,
                );
                * = chain.pop();
                i += 1;
            }
            try level.write(allocator, out);
            try out.appendSlice("}\n");
        },
        .Struct { members } => {
            const struct_h = ty_res.handle() ?? return error.InvalidType;
            const sname = names.get(.Type(struct_h)) ?? "Struct";
            try level.write(allocator, out);
            try out.appendSlice("{\n");
            const inner_lvl = level.next();
            try inner_lvl.write(allocator, out);
            try out.appendSlice(sname);
            let tbuf: [32]u8 = [0; 32];
            const tname = std.fmt.bufPrint(&tbuf, " {s}{d} = ", [STORE_TEMP_NAME, depth]) catch " _value0 = ";
            try out.appendSlice(tname);
            try writeResolvedStoreValue(allocator, out, names, value);
            try out.appendSlice(";\n");

            let i: usize = 0;
            while (i < members.len) {
                const m = members[i];
                const m_inner = module.types.get(m.ty).inner;
                if (typeInnerIsMatCx2(m_inner)) {
                    const cols = switch (m_inner) {
                        .Matrix { columns } => vectorSizeU32(columns),
                        else => 2,
                    };
                    const sc = switch (m_inner) {
                        .Matrix { scalar } => scalar,
                        else => Scalar.F32,
                    };
                    const col_stride = u32(sc.width) * 2;
                    let c: u32 = 0;
                    while (c < cols) {
                        try chain.push(.Offset(m.offset + c * col_stride));
                        const col_ty = TypeResolution.Value(.Vector { size: .Bi, scalar: sc });
                        try writeStorageStore(
                            allocator,
                            out,
                            module,
                            names,
                            var_handle,
                            .TempColumnAccess {
                                depth: depth,
                                base: struct_h,
                                member_index: u32(i),
                                column: c,
                            },
                            col_ty,
                            chain,
                            inner_lvl,
                            depth + 1,
                        );
                        * = chain.pop();
                        c += 1;
                    }
                } else {
                    try chain.push(.Offset(m.offset));
                    try writeStorageStore(
                        allocator,
                        out,
                        module,
                        names,
                        var_handle,
                        .TempAccess {
                            depth: depth,
                            base: struct_h,
                            member_index: u32(i),
                        },
                        .Handle(m.ty),
                        chain,
                        inner_lvl,
                        depth + 1,
                    );
                    * = chain.pop();
                }
                i += 1;
            }
            try level.write(allocator, out);
            try out.appendSlice("}\n");
        },
        .Atomic => |scalar| {
            try level.write(allocator, out);
            try out.appendSlice(var_name);
            if (scalar.width == 4) {
                try out.appendSlice(".Store(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice(", asuint(");
                try writeResolvedStoreValue(allocator, out, names, value);
                try out.appendSlice("));\n");
            } else {
                const ty_str = try scalarToHlslStr(scalar);
                try out.appendSlice(".Store<");
                try out.appendSlice(ty_str);
                try out.appendSlice(">(");
                try writeStorageAddress(allocator, out, chain.items);
                try out.appendSlice(", ");
                try writeResolvedStoreValue(allocator, out, names, value);
                try out.appendSlice(");\n");
            }
        },
        else => return error.InvalidType,
    }
}

/// Emits a `RWByteAddressBuffer.Interlocked*` statement for storage buffer atomics.
pub fn writeStorageAtomic(
    allocator: std.mem.Allocator,
    out: *OwnedBytes,
    names: *const NameMap,
    var_handle: Handle(GlobalVariable),
    fun: AtomicFunction,
    scalar: Scalar,
    chain: []const ResolvedSubAccess,
    value_text: string,
    compare_text: string?,
    result_var_name: string?,
    result_struct_name: string?,
    level: Level,
): void! {
    const var_name = names.get(.GlobalVariable(var_handle)) ?? "storage_buf";
    const suffix = atomicFunctionToHlslSuffix(fun);
    const is_64 = scalar.width == 8;
    const is_sub = switch (fun) {
        .Subtract => true,
        else => false,
    };
    const is_cas = switch (fun) {
        .Exchange { compare } => compare != null,
        else => false,
    };

    const temp_orig = "_naga_atomic_orig";
    try level.write(allocator, out);
    if (is_64) {
        try out.appendSlice(if (scalar.kind == .Sint) "int64_t " else "uint64_t ");
    } else {
        try out.appendSlice("uint ");
    }
    try out.appendSlice(temp_orig);
    try out.appendSlice(";\n");

    try level.write(allocator, out);
    try out.appendSlice(var_name);
    try out.appendSlice(".Interlocked");
    try out.appendSlice(suffix);
    if (is_64) {
        try out.appendSlice("64");
    }
    try out.appendByte('(');
    try writeStorageAddress(allocator, out, chain);
    try out.appendSlice(", ");

    if (is_cas) {
        if (cmp := compare_text) {
            if (!is_64) {
                try out.appendSlice("asuint(");
                try out.appendSlice(cmp);
                try out.appendByte(')');
            } else {
                try out.appendSlice(cmp);
            }
            try out.appendSlice(", ");
        }
    }

    if (is_sub) {
        try out.appendSlice("asuint(-(");
        try out.appendSlice(value_text);
        try out.appendSlice("))");
    } else if (!is_64) {
        try out.appendSlice("asuint(");
        try out.appendSlice(value_text);
        try out.appendByte(')');
    } else {
        try out.appendSlice(value_text);
    }

    try out.appendSlice(", ");
    try out.appendSlice(temp_orig);
    try out.appendSlice(");\n");

    if (res_name := result_var_name) {
        try level.write(allocator, out);
        if (is_cas) {
            const r_struct = result_struct_name ?? "__atomic_compare_exchange_result";
            try out.appendSlice(r_struct);
            try out.appendByte(' ');
            try out.appendSlice(res_name);
            try out.appendSlice(";\n");
            try level.write(allocator, out);
            try out.appendSlice(res_name);
            try out.appendSlice(".old_value = ");
            if (!is_64 && scalar.kind == .Sint) {
                try out.appendSlice("asint(");
                try out.appendSlice(temp_orig);
                try out.appendByte(')');
            } else {
                try out.appendSlice(temp_orig);
            }
            try out.appendSlice(";\n");
            try level.write(allocator, out);
            try out.appendSlice(res_name);
            try out.appendSlice(".exchanged = (");
            try out.appendSlice(res_name);
            try out.appendSlice(".old_value == ");
            try out.appendSlice(compare_text ?? "0");
            try out.appendSlice(");\n");
        } else {
            try out.appendSlice(try scalarToHlslStr(scalar));
            try out.appendByte(' ');
            try out.appendSlice(res_name);
            try out.appendSlice(" = ");
            if (!is_64 && scalar.kind == .Sint) {
                try out.appendSlice("asint(");
                try out.appendSlice(temp_orig);
                try out.appendByte(')');
            } else {
                try out.appendSlice(temp_orig);
            }
            try out.appendSlice(";\n");
        }
    }
}
