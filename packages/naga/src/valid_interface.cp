// Interface, varying, entry point, handle-integrity, immediate-slots, and compose validation.
// Ported from `naga-31.0.1/src/valid/{interface,handles,immediates,compose}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Span, NonMaxU32 } from "./span.cp";
import { Handle, Range, Arena, UniqueArena, HandleVec, BadHandle, BadRangeError } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    BuiltIn,
    Binding,
    Interpolation,
    Sampling,
    ResourceBinding,
    ArraySize,
    ImageClass,
    ImageDimension,
    StorageFormat,
    StructMember,
} from "./ir_types.cp";
import {
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    Expression,
    SampleLevel,
    ImageQuery,
    AtomicFunction,
    GatherMode,
} from "./ir_expr.cp";
import {
    ShaderStage,
    Block,
    Statement,
    SwitchCase,
    Function,
    EntryPoint,
    MeshStageInfo,
    MeshOutputTopology,
    Module,
    GlobalUse,
    SpecialTypes,
    DiagnosticFilterNode,
    RayQueryFunction,
    RayPipelineFunction,
    HitObjectFunction,
} from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { Layouter, Alignment } from "./proc_layouter.cp";
import { compareTypes } from "./proc_emitter.cp";
import {
    ValidationFlags,
    Capabilities,
    TypeFlags,
    ShaderStages,
    FunctionInfo,
} from "./valid_types.cp";

// ============================================================================
// Part 1: Compose Expression Validation (`valid/compose.rs`)
// ============================================================================

/// Error returned by `validateCompose`.
/// Mirrors `naga::valid::compose::ComposeError`.
pub enum ComposeError {
    /// Target type cannot be composed (e.g., scalar, texture, sampler, pointer).
    Type: Handle(Type),
    /// Wrong number of components provided for target composite type.
    ComponentCount: {
        given: u32,
        expected: u32,
    },
    /// Component at `index` does not match the expected element/column/member type.
    ComponentType: {
        index: u32,
    },

    fn formatBuf(buf: []u8): string {
        return switch (_) {
            .Type(h) => std.fmt.bufPrint(buf, "Composing of type #{d} can't be done", [h.index()]) catch "ComposeError.Type",
            .ComponentCount { given, expected } => std.fmt.bufPrint(
                buf,
                "Composing expects {d} components but {d} were given",
                [expected, given],
            ) catch "ComposeError.ComponentCount",
            .ComponentType { index } => std.fmt.bufPrint(
                buf,
                "Composing component {d}'s type is not expected",
                [index],
            ) catch "ComposeError.ComponentType",
        };
    }
}

/// Error set for compose validation.
pub err ComposeErr {
    InvalidComposeType,
    InvalidComponentCount,
    InvalidComponentType,
}

const OptComposeError = ComposeError?;

/// Validates that `components` can compose a value of type `self_ty_handle`.
/// Mirrors `naga::valid::compose::validate_compose`.
pub fn validateCompose(
    self_ty_handle: Handle(Type),
    types: *const UniqueArena(Type),
    components: []const TypeResolution,
    err_out: *OptComposeError,
): ComposeErr!void {
    if (self_ty_handle.index() >= types.len()) {
        err_out.* = .Type(self_ty_handle);
        return error.InvalidComposeType;
    }

    let failed_kind: u8 = 0; // 0=ok, 1=type, 2=count, 3=comp_type
    switch (types.get(self_ty_handle).inner) {
        .Vector { size, scalar } => {
            let total: u32 = 0;
            let idx: usize = 0;
            while (idx < components.len) {
                const comp_inner = components[idx].innerWith(types);
                let add: u32 = 0;
                let ok = false;
                switch (comp_inner) {
                    .Scalar(comp_sc) => {
                        if (comp_sc.eql(scalar)) {
                            add = 1;
                            ok = true;
                        }
                    },
                    .Vector { size: comp_size, scalar: comp_sc } => {
                        if (comp_sc.eql(scalar)) {
                            add = u32(comp_size.asUsize());
                            ok = true;
                        }
                    },
                    else => {},
                }
                if (!ok) {
                    err_out.* = .ComponentType { index: u32(idx) };
                    failed_kind = 3;
                    break;
                }
                total += add;
                idx += 1;
            }
            if (failed_kind == 0 && u32(size.asUsize()) != total) {
                err_out.* = .ComponentCount {
                    expected: u32(size.asUsize()),
                    given: total,
                };
                failed_kind = 2;
            }
        },
        .Matrix { columns, rows, scalar } => {
            const expected_cols = columns.asUsize();
            if (expected_cols != components.len) {
                err_out.* = .ComponentCount {
                    expected: u32(expected_cols),
                    given: u32(components.len),
                };
                failed_kind = 2;
            } else {
                const col_ty: TypeInner = .Vector { size: rows, scalar: scalar };
                let idx: usize = 0;
                while (idx < components.len) {
                    const comp_inner = components[idx].innerWith(types);
                    if (!compareTypes(comp_inner, col_ty, types)) {
                        err_out.* = .ComponentType { index: u32(idx) };
                        failed_kind = 3;
                        break;
                    }
                    idx += 1;
                }
            }
        },
        .Array { base, size } => {
            switch (size) {
                .Constant(count) => {
                    const expected_len = usize(count.get());
                    if (expected_len != components.len) {
                        err_out.* = .ComponentCount {
                            expected: count.get(),
                            given: u32(components.len),
                        };
                        failed_kind = 2;
                    } else if (base.index() < types.len()) {
                        const base_inner = types.get(base).inner;
                        let idx: usize = 0;
                        while (idx < components.len) {
                            const comp_inner = components[idx].innerWith(types);
                            if (!compareTypes(base_inner, comp_inner, types)) {
                                err_out.* = .ComponentType { index: u32(idx) };
                                failed_kind = 3;
                                break;
                            }
                            idx += 1;
                        }
                    } else {
                        err_out.* = .Type(self_ty_handle);
                        failed_kind = 1;
                    }
                },
                .Pending | .Dynamic => {
                    err_out.* = .Type(self_ty_handle);
                    failed_kind = 1;
                },
            }
        },
        .Struct { members } => {
            if (members.len != components.len) {
                err_out.* = .ComponentCount {
                    given: u32(components.len),
                    expected: u32(members.len),
                };
                failed_kind = 2;
            } else {
                let idx: usize = 0;
                while (idx < members.len) {
                    const m_ty = members[idx].ty;
                    if (m_ty.index() >= types.len()) {
                        err_out.* = .ComponentType { index: u32(idx) };
                        failed_kind = 3;
                        break;
                    }
                    const expected_inner = types.get(m_ty).inner;
                    const comp_inner = components[idx].innerWith(types);
                    if (!compareTypes(expected_inner, comp_inner, types)) {
                        err_out.* = .ComponentType { index: u32(idx) };
                        failed_kind = 3;
                        break;
                    }
                    idx += 1;
                }
            }
        },
        else => {
            err_out.* = .Type(self_ty_handle);
            failed_kind = 1;
        },
    }

    if (failed_kind == 1) return error.InvalidComposeType;
    if (failed_kind == 2) return error.InvalidComponentCount;
    if (failed_kind == 3) return error.InvalidComponentType;
}

// ============================================================================
// Part 2: Immediate Data Slot Bitmask Validation (`valid/immediates.rs`)
// ============================================================================

/// Error returned when an immediate data byte range exceeds the 256-byte (64-slot) limit.
/// Mirrors `naga::valid::immediates::ImmediateSlotsOverflowError`.
pub struct ImmediateSlotsOverflowError {
    size: u64,

    fn formatBuf(buf: []u8): string {
        return std.fmt.bufPrint(
            buf,
            "Immediate size {d} overflows the 256-byte bitmask",
            [_.size],
        ) catch "ImmediateSlotsOverflowError";
    }
}

pub err ImmediateSlotsErr {
    Overflow,
}

/// A 64-bit bitmask tracking which 4-byte immediate-data slots are accessed.
/// Bit N corresponds to bytes `[N*4 .. N*4+4)`.
/// Mirrors `naga::valid::immediates::ImmediateSlots`.
pub struct ImmediateSlots {
    bits: u64 = 0,

    pub const EMPTY: ImmediateSlots = ImmediateSlots{ bits: 0 };
    pub const ALL: ImmediateSlots = ImmediateSlots{ bits: 0xFFFFFFFFFFFFFFFF };
    pub const MAX_BYTES: u32 = 256;

    static fn empty(): ImmediateSlots {
        return ImmediateSlots.EMPTY;
    }

    static fn fromRaw(raw: u64): ImmediateSlots {
        return ImmediateSlots{ bits: raw };
    }

    /// Computes the bitmask for byte range `[offset .. offset + size_bytes)`.
    static fn fromRange(offset: u32, size_bytes: u32): ImmediateSlotsErr!ImmediateSlots {
        const end64 = u64(offset) + u64(size_bytes);
        if (end64 > 256) {
            return error.Overflow;
        }
        if (size_bytes == 0) {
            return ImmediateSlots.EMPTY;
        }
        const lo: u6 = @intCast(offset / 4);
        const hi_u32 = (offset + size_bytes + 3) / 4;
        const all_ones: u64 = 0xFFFFFFFFFFFFFFFF;
        const left_mask: u64 = all_ones << lo;
        const right_shift: u6 = if (hi_u32 >= 64) 0 else @intCast(64 - hi_u32);
        const right_mask: u64 = all_ones >> right_shift;
        return ImmediateSlots{ bits: left_mask & right_mask };
    }

    /// Computes the slots occupied by `ty`, excluding padding between matrix columns or struct members.
    static fn fromType(
        ty: TypeInner,
        types: *const UniqueArena(Type),
        layouter: *const Layouter,
    ): ImmediateSlotsErr!ImmediateSlots {
        return ImmediateSlots.fromTypeAtOffset(ty, 0, types, layouter);
    }

    static fn fromTypeAtOffset(
        ty: TypeInner,
        offset: u32,
        types: *const UniqueArena(Type),
        layouter: *const Layouter,
    ): ImmediateSlotsErr!ImmediateSlots {
        let slots = ImmediateSlots.EMPTY;
        switch (ty) {
            .Matrix { columns, rows, scalar } => {
                const stride = Alignment.fromVectorSize(rows).bytes() * u32(scalar.width);
                const col_bytes = u32(rows.asUsize()) * u32(scalar.width);
                let col: u32 = 0;
                while (col < u32(columns.asUsize())) {
                    const col_slots = try ImmediateSlots.fromRange(offset + col * stride, col_bytes);
                    slots = slots.unionWith(col_slots);
                    col += 1;
                }
            },
            .Struct { members } => {
                for (m of members) {
                    if (m.ty.index() < types.len()) {
                        const m_slots = try ImmediateSlots.fromTypeAtOffset(
                            types.get(m.ty).inner,
                            offset + m.offset,
                            types,
                            layouter,
                        );
                        slots = slots.unionWith(m_slots);
                    }
                }
            },
            else => {
                const sz = computeTypeInnerByteSize(ty, types, layouter);
                slots = try ImmediateSlots.fromRange(offset, sz);
            },
        }
        return slots;
    }

    fn unionWith(other: ImmediateSlots): ImmediateSlots {
        return ImmediateSlots{ bits: _.bits | other.bits };
    }

    fn intersection(other: ImmediateSlots): ImmediateSlots {
        return ImmediateSlots{ bits: _.bits & other.bits };
    }

    fn contains(other: ImmediateSlots): bool {
        return (other.bits & ~_.bits) == 0;
    }

    fn difference(other: ImmediateSlots): ImmediateSlots {
        return ImmediateSlots{ bits: _.bits & ~other.bits };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn eql(other: ImmediateSlots): bool {
        return _.bits == other.bits;
    }

    /// Formats contiguous byte ranges covered by this bitmask (e.g. `"0..4, 16..32"`).
    fn formatBuf(buf: []u8): string {
        if (_.bits == 0) {
            return std.fmt.bufPrint(buf, "(none)", []) catch "(none)";
        }
        let pos: usize = 0;
        let first = true;
        let bit: u32 = 0;
        while (bit < 64) {
            if ((_.bits & (u64(1) << @intCast(bit))) != 0) {
                const start_byte = bit * 4;
                while (bit < 64 && (_.bits & (u64(1) << @intCast(bit))) != 0) {
                    bit += 1;
                }
                const end_byte = bit * 4;
                if (!first) {
                    const sep = std.fmt.bufPrint(buf[pos..], ", ", []) catch break;
                    pos += sep.len;
                }
                const part = std.fmt.bufPrint(buf[pos..], "{d}..{d}", [start_byte, end_byte]) catch break;
                pos += part.len;
                first = false;
            } else {
                bit += 1;
            }
        }
        return buf[0..pos];
    }
}

/// Immediate data usage summary for a shader stage / entry point.
/// Mirrors `naga::valid::immediates::ImmediateUsage`.
pub enum ImmediateUsage {
    Valid: {
        slots: ImmediateSlots,
        size: u32,
    },
    /// Used when immediate data exceeds 256 bytes and cannot fit in `ImmediateSlots`.
    Invalid: {
        size: u32,
    },

    static fn empty(): ImmediateUsage {
        return .Valid { slots: ImmediateSlots.EMPTY, size: 0 };
    }

    fn size(): u32 {
        return switch (_) {
            .Valid { size: s } => s,
            .Invalid { size: s } => s,
        };
    }

    static fn fromType(
        ty: TypeInner,
        types: *const UniqueArena(Type),
        layouter: *const Layouter,
    ): ImmediateUsage {
        const sz = computeTypeInnerByteSize(ty, types, layouter);
        const slots = ImmediateSlots.fromType(ty, types, layouter) catch {
            return .Invalid { size: sz };
        };
        return .Valid { slots: slots, size: sz };
    }

    fn merge(other: ImmediateUsage): ImmediateUsage {
        const max_sz = @max(_.size(), other.size());
        let res: ImmediateUsage = .Invalid { size: max_sz };
        switch (_) {
            .Valid { slots: a } => {
                switch (other) {
                    .Valid { slots: b } => {
                        res = .Valid { slots: a.unionWith(b), size: max_sz };
                    },
                    .Invalid => {},
                }
            },
            .Invalid => {},
        }
        return res;
    }
}

fn computeTypeInnerByteSize(
    ty: TypeInner,
    types: *const UniqueArena(Type),
    layouter: *const Layouter,
): u32 {
    return switch (ty) {
        .Scalar(sc) => u32(sc.width),
        .Vector { size, scalar } => u32(size.asUsize()) * u32(scalar.width),
        .Matrix { columns, rows, scalar } => u32(columns.asUsize()) * Alignment.fromVectorSize(rows).bytes() * u32(scalar.width),
        .Atomic(sc) => u32(sc.width),
        .Array { size, stride } => switch (size) {
            .Constant(n) => n.get() * stride,
            else => stride,
        },
        .Struct { span } => span,
        else => 0,
    };
}

// ============================================================================
// Part 3: Module Handle & Forward-Dependency Validation (`valid/handles.rs`)
// ============================================================================

/// Forward-dependency error where an arena item references a later/equal item in the same arena.
/// Mirrors `naga::valid::handles::FwdDepError`.
pub struct FwdDepError {
    subject_kind: string,
    subject_index: usize,
    depends_on_kind: string,
    depends_on_index: usize,

    static fn new(
        subject_kind: string,
        subject_index: usize,
        depends_on_kind: string,
        depends_on_index: usize,
    ): FwdDepError {
        return FwdDepError{
            subject_kind: subject_kind,
            subject_index: subject_index,
            depends_on_kind: depends_on_kind,
            depends_on_index: depends_on_index,
        };
    }

    fn formatBuf(buf: []u8): string {
        return std.fmt.bufPrint(
            buf,
            "{s}[{d}] may not depend on {s}[{d}] (forward dependency)",
            [_.subject_kind, _.subject_index, _.depends_on_kind, _.depends_on_index],
        ) catch "FwdDepError";
    }
}

/// Union of all handle-integrity validation errors.
/// Mirrors `naga::valid::handles::InvalidHandleError`.
pub enum InvalidHandleError {
    BadHandle: BadHandle,
    BadRange: BadRangeError,
    FwdDep: FwdDepError,
}

pub err HandleValidationErr {
    BadHandle,
    BadRange,
    ForwardDependency,
}

/// Validates all handle bounds, ranges, and topological forward-dependency invariants across a `Module`.
/// Mirrors `Validator::validate_module_handles` in `naga-31.0.1/src/valid/handles.rs`.
pub struct HandleValidator {
    last_error: InvalidHandleError? = null,

    static fn init(): HandleValidator {
        return HandleValidator{ last_error: null };
    }

    fn checkIndex(*_, kind: string, index: usize, limit: usize): HandleValidationErr!void {
        if (index >= limit) {
            _.last_error = .BadHandle(BadHandle.new(kind, index));
            return error.BadHandle;
        }
    }

    fn checkNoFwdDep(
        *_,
        subject_kind: string,
        subject_idx: usize,
        dep_kind: string,
        dep_idx: usize,
        limit: usize,
    ): HandleValidationErr!void {
        if (dep_idx >= limit) {
            _.last_error = .BadHandle(BadHandle.new(dep_kind, dep_idx));
            return error.BadHandle;
        }
        if (dep_idx >= subject_idx) {
            _.last_error = .FwdDep(FwdDepError.new(subject_kind, subject_idx, dep_kind, dep_idx));
            return error.ForwardDependency;
        }
    }

    fn checkRange(*_, kind: string, range: Range(Expression), limit: usize): HandleValidationErr!void {
        if (range.end < range.start || usize(range.end) > limit) {
            _.last_error = .BadRange(BadRangeError.new(kind, range.start, range.end));
            return error.BadRange;
        }
    }

    /// Validates all handles in `module` in topological order.
    fn validateModule(*_, module: *const Module): HandleValidationErr!void {
        _.last_error = null;
        try _.validateTypes(module);
        try _.validateGlobalExpressions(module);
        try _.validateConstants(module);
        try _.validateOverrides(module);
        try _.validateGlobalVariables(module);
        try _.validateFunctions(module);
        try _.validateEntryPoints(module);
        try _.validateSpecialTypes(module);
        try _.validateDiagnosticFilters(module);
    }

    fn validateTypes(*_, module: *const Module): HandleValidationErr!void {
        const n_types = module.types.len();
        const n_overrides = module.overrides.len();
        let idx: usize = 0;
        while (idx < n_types) {
            const ty = module.types.get(Handle(Type).fromUsize(idx));
            switch (ty.inner) {
                .Pointer { base } => {
                    try _.checkNoFwdDep("Type", idx, "Type", base.index(), n_types);
                },
                .Array { base, size } => {
                    try _.checkNoFwdDep("Type", idx, "Type", base.index(), n_types);
                    switch (size) {
                        .Pending(ov_ref) => {
                            try _.checkIndex("Override", usize(ov_ref.raw), n_overrides);
                        },
                        else => {},
                    }
                },
                .BindingArray { base, size } => {
                    try _.checkNoFwdDep("Type", idx, "Type", base.index(), n_types);
                    switch (size) {
                        .Pending(ov_ref) => {
                            try _.checkIndex("Override", usize(ov_ref.raw), n_overrides);
                        },
                        else => {},
                    }
                },
                .Struct { members } => {
                    for (m of members) {
                        try _.checkNoFwdDep("Type", idx, "Type", m.ty.index(), n_types);
                    }
                },
                else => {},
            }
            idx += 1;
        }
    }

    fn validateGlobalExpressions(*_, module: *const Module): HandleValidationErr!void {
        const n_exprs = module.global_expressions.len();
        let idx: usize = 0;
        while (idx < n_exprs) {
            const expr = module.global_expressions.get(Handle(Expression).fromUsize(idx));
            try _.validateExprHandles(module, null, expr, idx, n_exprs, true);
            idx += 1;
        }
    }

    fn validateConstants(*_, module: *const Module): HandleValidationErr!void {
        let idx: usize = 0;
        while (idx < module.constants.len()) {
            const c = module.constants.get(Handle(Constant).fromUsize(idx));
            try _.checkIndex("Type", c.ty.index(), module.types.len());
            try _.checkIndex("GlobalExpression", c.init.index(), module.global_expressions.len());
            idx += 1;
        }
    }

    fn validateOverrides(*_, module: *const Module): HandleValidationErr!void {
        let idx: usize = 0;
        while (idx < module.overrides.len()) {
            const ov = module.overrides.get(Handle(Override).fromUsize(idx));
            try _.checkIndex("Type", ov.ty.index(), module.types.len());
            if (init_h := ov.init) {
                try _.checkIndex("GlobalExpression", init_h.index(), module.global_expressions.len());
            }
            idx += 1;
        }
    }

    fn validateGlobalVariables(*_, module: *const Module): HandleValidationErr!void {
        let idx: usize = 0;
        while (idx < module.global_variables.len()) {
            const gv = module.global_variables.get(Handle(GlobalVariable).fromUsize(idx));
            try _.checkIndex("Type", gv.ty.index(), module.types.len());
            if (init_h := gv.init) {
                try _.checkIndex("GlobalExpression", init_h.index(), module.global_expressions.len());
            }
            idx += 1;
        }
    }

    fn validateFunctions(*_, module: *const Module): HandleValidationErr!void {
        let idx: usize = 0;
        while (idx < module.functions.len()) {
            const func = module.functions.getConstPtr(Handle(Function).fromUsize(idx));
            try _.validateFunctionHandles(module, func, idx);
            idx += 1;
        }
    }

    fn validateEntryPoints(*_, module: *const Module): HandleValidationErr!void {
        const n_funcs = module.functions.len();
        const n_globals = module.global_variables.len();
        const n_types = module.types.len();
        const n_gexprs = module.global_expressions.len();
        for (ep of module.entry_points.items) {
            try _.validateFunctionHandles(module, &ep.function, n_funcs);
            if (tp := ep.task_payload) {
                try _.checkIndex("GlobalVariable", tp.index(), n_globals);
            }
            if (rp := ep.incoming_ray_payload) {
                try _.checkIndex("GlobalVariable", rp.index(), n_globals);
            }
            if (mi := ep.mesh_info) {
                try _.checkIndex("Type", mi.vertex_output_type.index(), n_types);
                try _.checkIndex("Type", mi.primitive_output_type.index(), n_types);
                try _.checkIndex("GlobalVariable", mi.output_variable.index(), n_globals);
                if (mv := mi.max_vertices_override) {
                    try _.checkIndex("GlobalExpression", mv.index(), n_gexprs);
                }
                if (mp := mi.max_primitives_override) {
                    try _.checkIndex("GlobalExpression", mp.index(), n_gexprs);
                }
            }
            if (wg_ov := ep.workgroup_size_overrides) {
                for (opt_h of wg_ov) {
                    if (h := opt_h) {
                        try _.checkIndex("GlobalExpression", h.index(), n_gexprs);
                    }
                }
            }
        }
    }

    fn validateFunctionHandles(
        *_,
        module: *const Module,
        func: *const Function,
        func_limit: usize,
    ): HandleValidationErr!void {
        for (arg of func.arguments.items) {
            try _.checkIndex("Type", arg.ty.index(), module.types.len());
        }
        if (res := func.result) {
            try _.checkIndex("Type", res.ty.index(), module.types.len());
        }
        let lv_idx: usize = 0;
        while (lv_idx < func.local_variables.len()) {
            const lv = func.local_variables.get(Handle(LocalVariable).fromUsize(lv_idx));
            try _.checkIndex("Type", lv.ty.index(), module.types.len());
            if (init_h := lv.init) {
                try _.checkIndex("Expression", init_h.index(), func.expressions.len());
            }
            lv_idx += 1;
        }
        const n_exprs = func.expressions.len();
        let e_idx: usize = 0;
        while (e_idx < n_exprs) {
            const expr = func.expressions.get(Handle(Expression).fromUsize(e_idx));
            try _.validateExprHandles(module, func, expr, e_idx, n_exprs, false);
            e_idx += 1;
        }
        for (ne of func.named_expressions.entries.items) {
            try _.checkIndex("Expression", ne.expr.index(), n_exprs);
        }
        try _.validateBlockHandles(module, func, &func.body, func_limit);
    }

    fn validateExprHandles(
        *_,
        module: *const Module,
        func_opt: (*const Function)?,
        expr: Expression,
        expr_idx: usize,
        arena_len: usize,
        is_global: bool,
    ): HandleValidationErr!void {
        const expr_kind = if (is_global) "GlobalExpression" else "Expression";
        switch (expr) {
            .Literal => {},
            .Constant(ch) => try _.checkIndex("Constant", ch.index(), module.constants.len()),
            .Override(oh) => try _.checkIndex("Override", oh.index(), module.overrides.len()),
            .ZeroValue(ty) => try _.checkIndex("Type", ty.index(), module.types.len()),
            .Compose { ty, components } => {
                try _.checkIndex("Type", ty.index(), module.types.len());
                for (c of components) {
                    try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, c.index(), arena_len);
                }
            },
            .Access { base, index } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, base.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, index.index(), arena_len);
            },
            .AccessIndex { base } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, base.index(), arena_len);
            },
            .Splat { value } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, value.index(), arena_len);
            },
            .Swizzle { vector } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, vector.index(), arena_len);
            },
            .FunctionArgument(arg_idx) => {
                if (f := func_opt) {
                    try _.checkIndex("FunctionArgument", usize(arg_idx), f.arguments.items.len);
                }
            },
            .GlobalVariable(gh) => try _.checkIndex("GlobalVariable", gh.index(), module.global_variables.len()),
            .LocalVariable(lh) => {
                if (f := func_opt) {
                    try _.checkIndex("LocalVariable", lh.index(), f.local_variables.len());
                }
            },
            .Load { pointer } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, pointer.index(), arena_len);
            },
            .ImageSample { image, sampler, coordinate, array_index, offset, level, depth_ref } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, image.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, sampler.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, coordinate.index(), arena_len);
                if (ai := array_index) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, ai.index(), arena_len);
                if (off := offset) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, off.index(), arena_len);
                if (dr := depth_ref) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, dr.index(), arena_len);
                switch (level) {
                    .Exact(lvl) => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, lvl.index(), arena_len),
                    .Bias(lvl) => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, lvl.index(), arena_len),
                    .Gradient { x, y } => {
                        try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, x.index(), arena_len);
                        try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, y.index(), arena_len);
                    },
                    .Auto | .Zero => {},
                }
            },
            .ImageLoad { image, coordinate, array_index, sample, level } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, image.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, coordinate.index(), arena_len);
                if (ai := array_index) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, ai.index(), arena_len);
                if (sp := sample) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, sp.index(), arena_len);
                if (lv := level) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, lv.index(), arena_len);
            },
            .ImageQuery { image, query } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, image.index(), arena_len);
                switch (query) {
                    .Size { level } => {
                        if (lv := level) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, lv.index(), arena_len);
                    },
                    else => {},
                }
            },
            .Unary { expr: sub } => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, sub.index(), arena_len),
            .Binary { left, right } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, left.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, right.index(), arena_len);
            },
            .Select { condition, accept, reject } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, condition.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, accept.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, reject.index(), arena_len);
            },
            .Derivative { expr: sub } => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, sub.index(), arena_len),
            .Relational { argument } => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, argument.index(), arena_len),
            .Math { arg, arg1, arg2, arg3 } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, arg.index(), arena_len);
                if (a1 := arg1) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, a1.index(), arena_len);
                if (a2 := arg2) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, a2.index(), arena_len);
                if (a3 := arg3) try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, a3.index(), arena_len);
            },
            .As { expr: sub } => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, sub.index(), arena_len),
            .Bitcast { expr: sub, ty } => {
                try _.checkIndex("Type", ty.index(), module.types.len());
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, sub.index(), arena_len);
            },
            .CallResult(fref) => try _.checkIndex("Function", usize(fref.raw), module.functions.len()),
            .AtomicResult { ty } => try _.checkIndex("Type", ty.index(), module.types.len()),
            .WorkGroupUniformLoadResult { ty } => try _.checkIndex("Type", ty.index(), module.types.len()),
            .SubgroupOperationResult { ty } => try _.checkIndex("Type", ty.index(), module.types.len()),
            .ArrayLength(ptr) => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, ptr.index(), arena_len),
            .RayQueryVertexPositions { query } => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, query.index(), arena_len),
            .RayQueryGetIntersection { query } => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, query.index(), arena_len),
            .HitObjectQuery { hit_object } => try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, hit_object.index(), arena_len),
            .CooperativeLoad { data } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, data.pointer.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, data.stride.index(), arena_len);
            },
            .CooperativeMultiplyAdd { a, b, c } => {
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, a.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, b.index(), arena_len);
                try _.checkNoFwdDep(expr_kind, expr_idx, expr_kind, c.index(), arena_len);
            },
            .RayQueryProceedResult | .SubgroupBallotResult => {},
        }
    }

    fn validateBlockHandles(
        *_,
        module: *const Module,
        func: *const Function,
        block: *const Block,
        func_limit: usize,
    ): HandleValidationErr!void {
        const n_exprs = func.expressions.len();
        for (stmt of block.slice()) {
            switch (stmt) {
                .Emit(range) => try _.checkRange("Expression", range, n_exprs),
                .Block(sub) => try _.validateBlockHandles(module, func, &sub, func_limit),
                .If { condition, accept, reject } => {
                    try _.checkIndex("Expression", condition.index(), n_exprs);
                    try _.validateBlockHandles(module, func, &accept, func_limit);
                    try _.validateBlockHandles(module, func, &reject, func_limit);
                },
                .Switch { selector, cases } => {
                    try _.checkIndex("Expression", selector.index(), n_exprs);
                    for (c of cases.items) {
                        try _.validateBlockHandles(module, func, &c.body, func_limit);
                    }
                },
                .Loop { body, continuing, break_if } => {
                    try _.validateBlockHandles(module, func, &body, func_limit);
                    try _.validateBlockHandles(module, func, &continuing, func_limit);
                    if (bif := break_if) try _.checkIndex("Expression", bif.index(), n_exprs);
                },
                .Return { value } => {
                    if (v := value) try _.checkIndex("Expression", v.index(), n_exprs);
                },
                .Store { pointer, value } => {
                    try _.checkIndex("Expression", pointer.index(), n_exprs);
                    try _.checkIndex("Expression", value.index(), n_exprs);
                },
                .ImageStore { image, coordinate, array_index, value } => {
                    try _.checkIndex("Expression", image.index(), n_exprs);
                    try _.checkIndex("Expression", coordinate.index(), n_exprs);
                    if (ai := array_index) try _.checkIndex("Expression", ai.index(), n_exprs);
                    try _.checkIndex("Expression", value.index(), n_exprs);
                },
                .Atomic { pointer, fun, value, result } => {
                    try _.checkIndex("Expression", pointer.index(), n_exprs);
                    try _.checkIndex("Expression", value.index(), n_exprs);
                    if (r := result) try _.checkIndex("Expression", r.index(), n_exprs);
                    switch (fun) {
                        .Exchange { compare } => {
                            if (cmp := compare) try _.checkIndex("Expression", cmp.index(), n_exprs);
                        },
                        else => {},
                    }
                },
                .ImageAtomic { image, coordinate, array_index, value } => {
                    try _.checkIndex("Expression", image.index(), n_exprs);
                    try _.checkIndex("Expression", coordinate.index(), n_exprs);
                    if (ai := array_index) try _.checkIndex("Expression", ai.index(), n_exprs);
                    try _.checkIndex("Expression", value.index(), n_exprs);
                },
                .WorkGroupUniformLoad { pointer, result } => {
                    try _.checkIndex("Expression", pointer.index(), n_exprs);
                    try _.checkIndex("Expression", result.index(), n_exprs);
                },
                .Call { function: callee_h, arguments, result } => {
                    try _.checkNoFwdDep("Function", func_limit, "Function", callee_h.index(), module.functions.len());
                    for (arg of arguments.items) {
                        try _.checkIndex("Expression", arg.index(), n_exprs);
                    }
                    if (r := result) try _.checkIndex("Expression", r.index(), n_exprs);
                },
                .SubgroupBallot { result, predicate } => {
                    try _.checkIndex("Expression", result.index(), n_exprs);
                    if (p := predicate) try _.checkIndex("Expression", p.index(), n_exprs);
                },
                .SubgroupCollectiveOperation { argument, result } => {
                    try _.checkIndex("Expression", argument.index(), n_exprs);
                    try _.checkIndex("Expression", result.index(), n_exprs);
                },
                .SubgroupGather { mode, argument, result } => {
                    try _.checkIndex("Expression", argument.index(), n_exprs);
                    try _.checkIndex("Expression", result.index(), n_exprs);
                    switch (mode) {
                        .Broadcast(idx) => try _.checkIndex("Expression", idx.index(), n_exprs),
                        .Shuffle(idx) => try _.checkIndex("Expression", idx.index(), n_exprs),
                        .ShuffleDown(idx) => try _.checkIndex("Expression", idx.index(), n_exprs),
                        .ShuffleUp(idx) => try _.checkIndex("Expression", idx.index(), n_exprs),
                        .ShuffleXor(idx) => try _.checkIndex("Expression", idx.index(), n_exprs),
                        .QuadBroadcast(idx) => try _.checkIndex("Expression", idx.index(), n_exprs),
                        .BroadcastFirst | .QuadSwap => {},
                    }
                },
                .SubgroupBallotFindBit { argument, result } => {
                    try _.checkIndex("Expression", argument.index(), n_exprs);
                    try _.checkIndex("Expression", result.index(), n_exprs);
                },
                .RayQuery { query, fun } => {
                    try _.checkIndex("Expression", query.index(), n_exprs);
                    switch (fun) {
                        .Initialize { acceleration_structure, descriptor } => {
                            try _.checkIndex("Expression", acceleration_structure.index(), n_exprs);
                            try _.checkIndex("Expression", descriptor.index(), n_exprs);
                        },
                        .Proceed { result } => try _.checkIndex("Expression", result.index(), n_exprs),
                        .GenerateIntersection { hit_t } => try _.checkIndex("Expression", hit_t.index(), n_exprs),
                        .ConfirmIntersection | .Terminate | .Begin => {},
                    }
                },
                .HitObject { hit_object, fun } => {
                    try _.checkIndex("Expression", hit_object.index(), n_exprs);
                    switch (fun) {
                        .TraceRay { acceleration_structure, descriptor, payload } => {
                            try _.checkIndex("Expression", acceleration_structure.index(), n_exprs);
                            try _.checkIndex("Expression", descriptor.index(), n_exprs);
                            try _.checkIndex("Expression", payload.index(), n_exprs);
                        },
                        .RecordMiss { descriptor } => try _.checkIndex("Expression", descriptor.index(), n_exprs),
                        .RecordFromQuery { query } => try _.checkIndex("Expression", query.index(), n_exprs),
                        .ExecuteShader { payload } => try _.checkIndex("Expression", payload.index(), n_exprs),
                        .Reorder { hint } => {
                            if (rh := hint) {
                                try _.checkIndex("Expression", rh.hint.index(), n_exprs);
                                try _.checkIndex("Expression", rh.bits.index(), n_exprs);
                            }
                        },
                        .RecordEmpty => {},
                    }
                },
                .RayPipelineFunction(rpf) => {
                    switch (rpf) {
                        .ReorderThread { hint, bits } => {
                            try _.checkIndex("Expression", hint.index(), n_exprs);
                            try _.checkIndex("Expression", bits.index(), n_exprs);
                        },
                        .TraceRay { acceleration_structure, descriptor, payload } => {
                            try _.checkIndex("Expression", acceleration_structure.index(), n_exprs);
                            try _.checkIndex("Expression", descriptor.index(), n_exprs);
                            try _.checkIndex("Expression", payload.index(), n_exprs);
                        },
                    }
                },
                .CooperativeStore { target, data } => {
                    try _.checkIndex("Expression", target.index(), n_exprs);
                    try _.checkIndex("Expression", data.pointer.index(), n_exprs);
                    try _.checkIndex("Expression", data.stride.index(), n_exprs);
                },
                .DebugPrintf { arguments } => {
                    for (arg of arguments.items) {
                        try _.checkIndex("Expression", arg.index(), n_exprs);
                    }
                },
                .Break | .Continue | .Kill | .ControlBarrier | .MemoryBarrier => {},
            }
        }
    }

    fn validateSpecialTypes(*_, module: *const Module): HandleValidationErr!void {
        const n_types = module.types.len();
        const st = &module.special_types;
        if (h := st.ray_desc) try _.checkIndex("Type", h.index(), n_types);
        if (h := st.ray_intersection) try _.checkIndex("Type", h.index(), n_types);
        if (h := st.ray_vertex_return) try _.checkIndex("Type", h.index(), n_types);
        if (h := st.external_texture_params) try _.checkIndex("Type", h.index(), n_types);
        if (h := st.external_texture_transfer_function) try _.checkIndex("Type", h.index(), n_types);
        for (entry of st.predeclared_types.items) {
            try _.checkIndex("Type", entry.handle.index(), n_types);
        }
    }

    fn validateDiagnosticFilters(*_, module: *const Module): HandleValidationErr!void {
        const n_nodes = module.diagnostic_filters.len();
        let idx: usize = 0;
        while (idx < n_nodes) {
            const node = module.diagnostic_filters.get(Handle(DiagnosticFilterNode).fromUsize(idx));
            if (parent := node.parent) {
                try _.checkNoFwdDep("DiagnosticFilterNode", idx, "DiagnosticFilterNode", parent.index(), n_nodes);
            }
            idx += 1;
        }
        if (leaf := module.diagnostic_filter_leaf) {
            try _.checkIndex("DiagnosticFilterNode", leaf.index(), n_nodes);
        }
    }
}

// ============================================================================
// Part 4: Varying, Built-in, Location & Entry Point Interface Validation
// (`valid/interface.rs`)
// ============================================================================

/// Detailed varying/binding validation error.
/// Mirrors `naga::valid::interface::VaryingError`.
pub enum VaryingError {
    InvalidType: Handle(Type),
    NotIOShareableType: Handle(Type),
    InvalidInterpolationInStage: {
        interpolation: Interpolation,
        stage: ShaderStage,
    },
    InvalidInterpolationSamplingCombination: {
        interpolation: Interpolation,
        sampling: Sampling,
    },
    InvalidInterpolationForInteger,
    MissingInterpolation,
    InvalidBuiltInStage: BuiltIn,
    InvalidBuiltInType: {
        built_in: BuiltIn,
        ty: Handle(Type),
    },
    MissingBinding,
    MemberMissingBinding: u32,
    BindingCollision: u32,
    BindingCollisionBlendSrc: u32,
    DuplicateBuiltIn: BuiltIn,
    UnsupportedCapability: Capabilities,
    InvalidBlendSrcIndex: {
        location: u32,
        blend_src: u32,
    },
    IncompleteBlendSrcUsage: u32,
    InvalidBlendSrcWithOtherBindings: u32,
    BlendSrcOutputTypeMismatch: {
        blend_src_0_type: Handle(Type),
        blend_src_1_type: Handle(Type),
    },
    BlendSrcNotOnStructMember,
    InvalidMultiDimensionalSubgroupBuiltIn,
    InvalidPerPrimitive,
    MissingPerPrimitive,
    PerVertexNotArrayOfThree,
    InvalidPerVertexSampling,
}

/// Detailed interface/entry-point validation error.
/// Mirrors `naga::valid::interface::EntryPointError`.
pub enum InterfaceError {
    Conflict,
    MissingVertexOutputPosition,
    UnexpectedEarlyDepthTest,
    UnexpectedWorkgroupSize,
    OutOfRangeWorkgroupSize,
    ForbiddenStageOperations,
    InvalidGlobalUsage: {
        handle: Handle(GlobalVariable),
        usage: GlobalUse,
    },
    MoreThanOneImmediateUsed,
    BindingCollision: Handle(GlobalVariable),
    Argument: {
        index: u32,
        err: VaryingError,
    },
    Result: VaryingError,
    UnsupportedCapability: Capabilities,
    ExpectedMeshShaderAttributes,
    UnexpectedMeshShaderAttributes,
    UnexpectedTaskPayload,
    TaskPayloadWrongAddressSpace,
    WrongTaskPayloadUsed,
    WrongTaskShaderEntryResult,
    ExpectedTaskPayload,
    BadMeshOutputVariableType,
    UnexpectedMeshShaderEntryResult,
    InvalidMeshOutputType,
    InvalidMeshPrimitiveOutputType,
    WrongMeshOutputAddressSpace,
    TaskPayloadTooSmall: u32,
    RayPayloadInInvalidStage: ShaderStage,
    IncomingRayPayloadInInvalidStage: ShaderStage,
    UnexpectedComputeShaderEntryResult,
}

pub err InterfaceErr {
    InvalidVarying,
    InvalidEntryPoint,
    MissingCapability,
    OutOfMemory,
}

/// Converts a `StorageAccess` bitmask into the corresponding `GlobalUse` permissions.
/// Mirrors `naga::valid::interface::storage_usage`.
pub fn storageUsage(access: StorageAccess): GlobalUse {
    let usage = GlobalUse.QUERY;
    if (access.contains(StorageAccess.LOAD)) {
        usage.insert(GlobalUse.READ);
    }
    if (access.contains(StorageAccess.STORE)) {
        usage.insert(GlobalUse.WRITE);
    }
    if (access.contains(StorageAccess.ATOMIC)) {
        usage.insert(GlobalUse.ATOMIC);
    }
    return usage;
}

/// Mesh shader output struct classification.
/// Mirrors `naga::valid::interface::MeshOutputType`.
pub enum MeshOutputType: u8 {
    None,
    VertexOutput,
    PrimitiveOutput,
}

/// Context for validating entry point input/output varying bindings, locations, and built-ins.
/// Mirrors `naga::valid::interface::VaryingContext`.
pub struct VaryingContext {
    stage: ShaderStage,
    output: bool,
    types: *const UniqueArena(Type),
    type_flags: *const HandleVec(Type, TypeFlags),
    capabilities: Capabilities,
    flags: ValidationFlags,
    mesh_output_type: MeshOutputType = .None,
    has_task_payload: bool = false,
    used_locations: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),
    used_built_ins: ManagedVec<BuiltIn> = ManagedVec<BuiltIn>.init(std.heap.page_allocator),
    dual_source_blending: bool = false,
    last_error: VaryingError? = null,

    static fn init(
        stage: ShaderStage,
        output: bool,
        types: *const UniqueArena(Type),
        type_flags: *const HandleVec(Type, TypeFlags),
        capabilities: Capabilities,
        flags: ValidationFlags,
    ): VaryingContext {
        return VaryingContext{
            stage: stage,
            output: output,
            types: types,
            type_flags: type_flags,
            capabilities: capabilities,
            flags: flags,
            mesh_output_type: .None,
            has_task_payload: false,
            used_locations: ManagedVec<u32>.init(std.heap.page_allocator),
            used_built_ins: ManagedVec<BuiltIn>.init(std.heap.page_allocator),
            dual_source_blending: false,
            last_error: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.used_locations.deinit();
        _.used_built_ins.deinit();
    }

    fn hasLocation(loc: u32): bool {
        for (l of _.used_locations.items) {
            if (l == loc) return true;
        }
        return false;
    }

    fn recordLocation(*_, allocator: std.mem.Allocator, loc: u32): InterfaceErr!void {
        * = allocator;
        if (_.hasLocation(loc)) {
            _.last_error = .BindingCollision(loc);
            return error.InvalidVarying;
        }
        _.used_locations.push(loc) catch return error.OutOfMemory;
    }

    fn hasBuiltIn(bi: BuiltIn): bool {
        for (b of _.used_built_ins.items) {
            if (builtInsEqual(b, bi)) return true;
        }
        return false;
    }

    fn recordBuiltIn(*_, allocator: std.mem.Allocator, bi: BuiltIn): InterfaceErr!void {
        * = allocator;
        if (_.hasBuiltIn(bi)) {
            _.last_error = .DuplicateBuiltIn(bi);
            return error.InvalidVarying;
        }
        _.used_built_ins.push(bi) catch return error.OutOfMemory;
    }

    /// Validates a single varying `(ty, binding)` pair on an entry point argument, result, or struct member.
    fn validateBinding(
        *_,
        allocator: std.mem.Allocator,
        ep: *const EntryPoint,
        ty: Handle(Type),
        binding: Binding,
        on_struct_member: bool,
    ): InterfaceErr!void {
        if (ty.index() >= _.types.len()) {
            _.last_error = .InvalidType(ty);
            return error.InvalidVarying;
        }
        const inner = _.types.get(ty).inner;

        switch (binding) {
            .BuiltIn(bi) => {
                try _.validateBuiltIn(allocator, ep, ty, inner, bi);
            },
            .Location { location, interpolation, sampling, blend_src, per_primitive } => {
                try _.validateLocation(
                    allocator,
                    ty,
                    inner,
                    location,
                    interpolation,
                    sampling,
                    blend_src,
                    per_primitive,
                    on_struct_member,
                );
            },
        }
    }

    fn validateBuiltIn(
        *_,
        allocator: std.mem.Allocator,
        ep: *const EntryPoint,
        ty: Handle(Type),
        inner: TypeInner,
        bi: BuiltIn,
    ): InterfaceErr!void {
        try _.recordBuiltIn(allocator, bi);

        let stage_ok = false;
        let type_ok = false;

        switch (bi) {
            .Position => {
                stage_ok = (_.stage == .Vertex && _.output) || (_.stage == .Fragment && !_.output) || (_.stage == .Mesh && _.output && _.mesh_output_type == .VertexOutput);
                type_ok = isVec4F32(inner);
            },
            .ViewIndex => {
                if (!_.capabilities.contains(Capabilities.MULTIVIEW)) {
                    _.last_error = .UnsupportedCapability(Capabilities.MULTIVIEW);
                    return error.MissingCapability;
                }
                stage_ok = (_.stage == .Vertex || _.stage == .Fragment) && !_.output;
                type_ok = isScalarOf(inner, Scalar.I32);
            },
            .BaseInstance | .BaseVertex | .InstanceIndex | .VertexIndex => {
                stage_ok = _.stage == .Vertex && !_.output;
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .ClipDistance | .ClipDistances => {
                if (!_.capabilities.contains(Capabilities.CLIP_DISTANCE)) {
                    _.last_error = .UnsupportedCapability(Capabilities.CLIP_DISTANCE);
                    return error.MissingCapability;
                }
                stage_ok = (_.stage == .Vertex || _.stage == .Mesh) && _.output;
                type_ok = isFloatArray(inner, _.types);
            },
            .DrawIndex | .WorkGroupSize | .HitBarycentrics => {
                stage_ok = true;
                type_ok = true;
            },
            .CullDistance => {
                if (!_.capabilities.contains(Capabilities.CULL_DISTANCE)) {
                    _.last_error = .UnsupportedCapability(Capabilities.CULL_DISTANCE);
                    return error.MissingCapability;
                }
                stage_ok = (_.stage == .Vertex || _.stage == .Mesh) && _.output;
                type_ok = isFloatArray(inner, _.types);
            },
            .PointSize => {
                stage_ok = _.stage == .Vertex && _.output;
                type_ok = isScalarOf(inner, Scalar.F32);
            },
            .PointCoord => {
                stage_ok = _.stage == .Fragment && !_.output;
                type_ok = isVec2F32(inner);
            },
            .FragDepth => {
                stage_ok = _.stage == .Fragment && _.output;
                type_ok = isScalarOf(inner, Scalar.F32);
            },
            .FrontFacing => {
                stage_ok = _.stage == .Fragment && !_.output;
                type_ok = isScalarOf(inner, Scalar.BOOL);
            },
            .PrimitiveIndex => {
                if (!_.capabilities.contains(Capabilities.PRIMITIVE_INDEX)) {
                    _.last_error = .UnsupportedCapability(Capabilities.PRIMITIVE_INDEX);
                    return error.MissingCapability;
                }
                stage_ok = (_.stage == .Fragment && !_.output) || (_.stage == .Mesh && _.output && _.mesh_output_type == .PrimitiveOutput);
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .Barycentric => {
                if (!_.capabilities.contains(Capabilities.SHADER_BARYCENTRICS)) {
                    _.last_error = .UnsupportedCapability(Capabilities.SHADER_BARYCENTRICS);
                    return error.MissingCapability;
                }
                stage_ok = _.stage == .Fragment && !_.output;
                type_ok = isVec3F32(inner);
            },
            .SampleIndex => {
                stage_ok = _.stage == .Fragment && !_.output;
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .SampleMask => {
                stage_ok = _.stage == .Fragment;
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .GlobalInvocationId | .LocalInvocationId | .WorkGroupId | .NumWorkGroups => {
                stage_ok = _.stage.computeLike() && !_.output;
                type_ok = isVec3U32(inner);
            },
            .LocalInvocationIndex => {
                stage_ok = _.stage.computeLike() && !_.output;
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .SubgroupSize | .SubgroupInvocationId | .NumSubgroups | .SubgroupId => {
                if (!_.capabilities.contains(Capabilities.SUBGROUP)) {
                    _.last_error = .UnsupportedCapability(Capabilities.SUBGROUP);
                    return error.MissingCapability;
                }
                stage_ok = (_.stage.computeLike() || _.stage == .Fragment) && !_.output;
                type_ok = isScalarOf(inner, Scalar.U32);
                if (bi == .SubgroupId && _.stage.computeLike()) {
                    const wg = ep.workgroup_size;
                    const non_one = (if (wg[0] > 1) u32(1) else 0) + (if (wg[1] > 1) u32(1) else 0) + (if (wg[2] > 1) u32(1) else 0);
                    if (non_one > 1 && ep.workgroup_size_overrides == null) {
                        _.last_error = .InvalidMultiDimensionalSubgroupBuiltIn;
                        return error.InvalidVarying;
                    }
                }
            },
            .MeshTaskSize => {
                stage_ok = _.stage == .Task && _.output;
                type_ok = isVec3U32(inner);
            },
            .CullPrimitive => {
                stage_ok = _.stage == .Mesh && _.output && _.mesh_output_type == .PrimitiveOutput;
                type_ok = isScalarOf(inner, Scalar.BOOL);
            },
            .PointIndex => {
                stage_ok = _.stage == .Mesh && _.output && _.mesh_output_type == .PrimitiveOutput;
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .LineIndices => {
                stage_ok = _.stage == .Mesh && _.output && _.mesh_output_type == .PrimitiveOutput;
                type_ok = isVec2U32(inner);
            },
            .TriangleIndices => {
                stage_ok = _.stage == .Mesh && _.output && _.mesh_output_type == .PrimitiveOutput;
                type_ok = isVec3U32(inner);
            },
            .VertexCount | .PrimitiveCount => {
                stage_ok = _.stage == .Mesh && _.output;
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .Vertices | .Primitives => {
                stage_ok = _.stage == .Mesh && _.output;
                type_ok = inner == .Array;
            },
            .DrawID => {
                if (!_.capabilities.contains(Capabilities.DRAW_INDEX)) {
                    _.last_error = .UnsupportedCapability(Capabilities.DRAW_INDEX);
                    return error.MissingCapability;
                }
                stage_ok = _.stage == .Vertex && !_.output;
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .RayInvocationId | .NumRayInvocations => {
                stage_ok = (_.stage == .RayGeneration || _.stage == .ClosestHit || _.stage == .AnyHit || _.stage == .Miss) && !_.output;
                type_ok = isVec3U32(inner);
            },
            .InstanceCustomData | .GeometryIndex | .RayFlags | .HitKind => {
                stage_ok = (_.stage == .ClosestHit || _.stage == .AnyHit) && !_.output;
                type_ok = isScalarOf(inner, Scalar.U32);
            },
            .WorldRayOrigin | .WorldRayDirection | .ObjectRayOrigin | .ObjectRayDirection => {
                stage_ok = (_.stage == .ClosestHit || _.stage == .AnyHit || _.stage == .Miss) && !_.output;
                type_ok = isVec3F32(inner);
            },
            .RayTmin | .RayTCurrentMax => {
                stage_ok = (_.stage == .ClosestHit || _.stage == .AnyHit || _.stage == .Miss) && !_.output;
                type_ok = isScalarOf(inner, Scalar.F32);
            },
            .WorldToObject | .ObjectToWorld => {
                stage_ok = (_.stage == .ClosestHit || _.stage == .AnyHit) && !_.output;
                type_ok = inner == .Matrix;
            },
        }

        if (!stage_ok) {
            _.last_error = .InvalidBuiltInStage(bi);
            return error.InvalidVarying;
        }
        if (!type_ok) {
            _.last_error = .InvalidBuiltInType { built_in: bi, ty: ty };
            return error.InvalidVarying;
        }
    }

    fn validateLocation(
        *_,
        allocator: std.mem.Allocator,
        ty: Handle(Type),
        inner: TypeInner,
        location: u32,
        interpolation: Interpolation?,
        sampling: Sampling?,
        blend_src: u32?,
        per_primitive: bool,
        on_struct_member: bool,
    ): InterfaceErr!void {
        // Validate per_primitive
        if (per_primitive) {
            const pp_ok = (_.stage == .Fragment && !_.output) || (_.stage == .Mesh && _.output && _.mesh_output_type == .PrimitiveOutput);
            if (!pp_ok) {
                _.last_error = .InvalidPerPrimitive;
                return error.InvalidVarying;
            }
        } else if (_.stage == .Mesh && _.output && _.mesh_output_type == .PrimitiveOutput) {
            _.last_error = .MissingPerPrimitive;
            return error.InvalidVarying;
        }

        // Validate blend_src
        if (bs := blend_src) {
            if (!_.capabilities.contains(Capabilities.DUAL_SOURCE_BLENDING)) {
                _.last_error = .UnsupportedCapability(Capabilities.DUAL_SOURCE_BLENDING);
                return error.MissingCapability;
            }
            if (!on_struct_member) {
                _.last_error = .BlendSrcNotOnStructMember;
                return error.InvalidVarying;
            }
            if (location != 0 || (bs != 0 && bs != 1)) {
                _.last_error = .InvalidBlendSrcIndex { location: location, blend_src: bs };
                return error.InvalidVarying;
            }
            _.dual_source_blending = true;
        } else {
            try _.recordLocation(allocator, location);
        }

        // Check PerVertex interpolation (requires array<T, 3>)
        let check_inner = inner;
        if (interp := interpolation) {
            if (interp == .PerVertex) {
                if (!_.capabilities.contains(Capabilities.PER_VERTEX)) {
                    _.last_error = .UnsupportedCapability(Capabilities.PER_VERTEX);
                    return error.MissingCapability;
                }
                if (_.stage != .Fragment || _.output) {
                    _.last_error = .InvalidInterpolationInStage { interpolation: interp, stage: _.stage };
                    return error.InvalidVarying;
                }
                if (samp := sampling) {
                    if (samp != .Center) {
                        _.last_error = .InvalidPerVertexSampling;
                        return error.InvalidVarying;
                    }
                }
                let ok_arr3 = false;
                switch (inner) {
                    .Array { base, size } => {
                        if (size.constantLen() == 3 && base.index() < _.types.len()) {
                            check_inner = _.types.get(base).inner;
                            ok_arr3 = true;
                        }
                    },
                    else => {},
                }
                if (!ok_arr3) {
                    _.last_error = .PerVertexNotArrayOfThree;
                    return error.InvalidVarying;
                }
            }
        }

        // Check IO-shareable scalar/vector type
        if (tf := _.type_flags.get(ty)) {
            if (!tf.contains(TypeFlags.IO_SHAREABLE) && interpolation != .PerVertex) {
                _.last_error = .NotIOShareableType(ty);
                return error.InvalidVarying;
            }
        }

        // Check interpolation & sampling rules on inter-stage varyings
        const is_inter_stage = (_.stage == .Vertex && _.output) || (_.stage == .Fragment && !_.output) || (_.stage == .Mesh && _.output);
        if (is_inter_stage && !per_primitive) {
            if (sc := check_inner.scalar()) {
                if (sc.isInt()) {
                    if (interpolation != .Flat) {
                        _.last_error = .InvalidInterpolationForInteger;
                        return error.InvalidVarying;
                    }
                }
            }
            if (interp := interpolation) {
                if (samp := sampling) {
                    const valid_combo = switch (interp) {
                        .Flat => samp == .First || samp == .Either,
                        .Linear | .Perspective => samp == .Center || samp == .Centroid || samp == .Sample,
                        .PerVertex => samp == .Center,
                    };
                    if (!valid_combo) {
                        _.last_error = .InvalidInterpolationSamplingCombination {
                            interpolation: interp,
                            sampling: samp,
                        };
                        return error.InvalidVarying;
                    }
                }
            }
        }
    }

    /// Validates an entry point argument or return value (either direct binding or struct of bindings).
    fn validateVarying(
        *_,
        allocator: std.mem.Allocator,
        ep: *const EntryPoint,
        ty: Handle(Type),
        binding: Binding?,
    ): InterfaceErr!void {
        if (b := binding) {
            try _.validateBinding(allocator, ep, ty, b, false);
            return;
        }
        if (ty.index() >= _.types.len()) {
            _.last_error = .InvalidType(ty);
            return error.InvalidVarying;
        }
        let has_blend_src_0 = false;
        let has_blend_src_1 = false;
        let blend_src_0_ty = Handle(Type).fromU32(0);
        let blend_src_1_ty = Handle(Type).fromU32(0);
        let other_location: u32? = null;
        let not_struct = false;

        switch (_.types.get(ty).inner) {
            .Struct { members } => {
                let mi: usize = 0;
                while (mi < members.len) {
                    const m = members[mi];
                    if (mb := m.binding) {
                        switch (mb) {
                            .Location { location, blend_src } => {
                                if (bs := blend_src) {
                                    if (bs == 0) {
                                        if (has_blend_src_0) {
                                            _.last_error = .BindingCollisionBlendSrc(0);
                                            return error.InvalidVarying;
                                        }
                                        has_blend_src_0 = true;
                                        blend_src_0_ty = m.ty;
                                    } else if (bs == 1) {
                                        if (has_blend_src_1) {
                                            _.last_error = .BindingCollisionBlendSrc(1);
                                            return error.InvalidVarying;
                                        }
                                        has_blend_src_1 = true;
                                        blend_src_1_ty = m.ty;
                                    }
                                } else {
                                    other_location = location;
                                }
                            },
                            .BuiltIn => {},
                        }
                        try _.validateBinding(allocator, ep, m.ty, mb, true);
                    } else {
                        _.last_error = .MemberMissingBinding(u32(mi));
                        return error.InvalidVarying;
                    }
                    mi += 1;
                }
            },
            else => {
                not_struct = true;
            },
        }

        if (not_struct) {
            _.last_error = .MissingBinding;
            return error.InvalidVarying;
        }

        // Validate dual-source blending struct invariants
        if (has_blend_src_0 || has_blend_src_1) {
            if (!has_blend_src_0) {
                _.last_error = .IncompleteBlendSrcUsage(1);
                return error.InvalidVarying;
            }
            if (!has_blend_src_1) {
                _.last_error = .IncompleteBlendSrcUsage(0);
                return error.InvalidVarying;
            }
            if (loc := other_location) {
                _.last_error = .InvalidBlendSrcWithOtherBindings(loc);
                return error.InvalidVarying;
            }
            if (!blend_src_0_ty.eql(blend_src_1_ty)) {
                _.last_error = .BlendSrcOutputTypeMismatch {
                    blend_src_0_type: blend_src_0_ty,
                    blend_src_1_type: blend_src_1_ty,
                };
                return error.InvalidVarying;
            }
        }
    }
}

/// Validates entry point stage interfaces, workgroup sizes, task/mesh/ray-tracing rules,
/// and global variable usage permissions.
/// Mirrors `Validator::validate_entry_point` in `naga-31.0.1/src/valid/interface.rs`.
pub struct InterfaceValidator {
    flags: ValidationFlags,
    capabilities: Capabilities,
    last_error: InterfaceError? = null,

    static fn init(flags: ValidationFlags, capabilities: Capabilities): InterfaceValidator {
        return InterfaceValidator{
            flags: flags,
            capabilities: capabilities,
            last_error: null,
        };
    }

    /// Validates all stage-specific interface constraints for `ep` given its `FunctionInfo`.
    fn validateEntryPointInterface(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        ep: *const EntryPoint,
        type_flags: *const HandleVec(Type, TypeFlags),
        info: *const FunctionInfo,
    ): InterfaceErr!void {
        _.last_error = null;

        // 1. Check stage-specific attributes (early_depth_test, workgroup_size, mesh_info, task_payload)
        if (ep.early_depth_test != null && ep.stage != .Fragment) {
            _.last_error = .UnexpectedEarlyDepthTest;
            return error.InvalidEntryPoint;
        }
        if (ep.stage.computeLike()) {
            if (ep.workgroup_size_overrides == null) {
                if (ep.workgroup_size[0] == 0 || ep.workgroup_size[1] == 0 || ep.workgroup_size[2] == 0) {
                    _.last_error = .OutOfRangeWorkgroupSize;
                    return error.InvalidEntryPoint;
                }
            }
        } else {
            if (ep.workgroup_size[0] != 0 || ep.workgroup_size[1] != 0 || ep.workgroup_size[2] != 0) {
                _.last_error = .UnexpectedWorkgroupSize;
                return error.InvalidEntryPoint;
            }
        }

        if (ep.stage == .Compute && ep.function.result != null) {
            _.last_error = .UnexpectedComputeShaderEntryResult;
            return error.InvalidEntryPoint;
        }

        if (ep.stage == .Mesh) {
            if (ep.mesh_info == null) {
                _.last_error = .ExpectedMeshShaderAttributes;
                return error.InvalidEntryPoint;
            }
            if (ep.function.result != null) {
                _.last_error = .UnexpectedMeshShaderEntryResult;
                return error.InvalidEntryPoint;
            }
        } else if (ep.mesh_info != null) {
            _.last_error = .UnexpectedMeshShaderAttributes;
            return error.InvalidEntryPoint;
        }

        if (ep.task_payload != null && ep.stage != .Task && ep.stage != .Mesh) {
            _.last_error = .UnexpectedTaskPayload;
            return error.InvalidEntryPoint;
        }
        if (ep.stage == .Task && ep.task_payload == null) {
            _.last_error = .ExpectedTaskPayload;
            return error.InvalidEntryPoint;
        }
        if (tp := ep.task_payload) {
            if (tp.index() < module.global_variables.len()) {
                if (module.global_variables.get(tp).space != .TaskPayload) {
                    _.last_error = .TaskPayloadWrongAddressSpace;
                    return error.InvalidEntryPoint;
                }
            }
        }

        // 2. Check stage availability from FunctionInfo
        if (!info.available_stages.contains(ShaderStages.fromStage(ep.stage))) {
            _.last_error = .ForbiddenStageOperations;
            return error.InvalidEntryPoint;
        }

        // 3. Validate global variable usages (immediate count, storage access, ray/task payload stage)
        try _.validateEntryPointGlobals(allocator, module, ep, info);

        // 4. Validate input and output varyings
        if (_.flags.contains(ValidationFlags.INTERFACE)) {
            let in_ctx = VaryingContext.init(ep.stage, false, &module.types, type_flags, _.capabilities, _.flags);
            defer in_ctx.deinit(allocator);
            let ai: usize = 0;
            while (ai < ep.function.arguments.items.len) {
                const arg = ep.function.arguments.items[ai];
                in_ctx.validateVarying(allocator, ep, arg.ty, arg.binding) catch e => {
                    if (ve := in_ctx.last_error) {
                        _.last_error = .Argument { index: u32(ai), err: ve };
                    }
                    return e;
                };
                ai += 1;
            }

            let out_ctx = VaryingContext.init(ep.stage, true, &module.types, type_flags, _.capabilities, _.flags);
            defer out_ctx.deinit(allocator);
            if (res := ep.function.result) {
                out_ctx.validateVarying(allocator, ep, res.ty, res.binding) catch e => {
                    if (ve := out_ctx.last_error) {
                        _.last_error = .Result(ve);
                    }
                    return e;
                };
            }

            if (ep.stage == .Vertex && !out_ctx.hasBuiltIn(.Position)) {
                _.last_error = .MissingVertexOutputPosition;
                return error.InvalidEntryPoint;
            }
            if (ep.stage == .Task && !out_ctx.hasBuiltIn(.MeshTaskSize)) {
                _.last_error = .WrongTaskShaderEntryResult;
                return error.InvalidEntryPoint;
            }

            // Validate mesh output variable if present
            if (mi := ep.mesh_info) {
                try _.validateMeshInfo(allocator, module, ep, type_flags, mi);
            }
        }
    }

    fn validateEntryPointGlobals(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        ep: *const EntryPoint,
        info: *const FunctionInfo,
    ): InterfaceErr!void {
        let immediate_count: usize = 0;
        let seen_bindings = ManagedVec<ResourceBinding>.init(allocator);

        let gi: usize = 0;
        while (gi < module.global_variables.len() && gi < info.global_uses.items.len) {
            const use = info.global_uses.items[gi];
            if (!use.isEmpty()) {
                const gh = Handle(GlobalVariable).fromUsize(gi);
                const gv = module.global_variables.get(gh);
                switch (gv.space) {
                    .Immediate => {
                        immediate_count += 1;
                        if (immediate_count > 1) {
                            _.last_error = .MoreThanOneImmediateUsed;
                            return error.InvalidEntryPoint;
                        }
                    },
                    .Storage(access) => {
                        const allowed = storageUsage(access);
                        if (!allowed.contains(use)) {
                            _.last_error = .InvalidGlobalUsage { handle: gh, usage: use };
                            return error.InvalidEntryPoint;
                        }
                    },
                    .Uniform | .Handle => {
                        const allowed = GlobalUse.READ.unionWith(GlobalUse.QUERY);
                        if (!allowed.contains(use)) {
                            _.last_error = .InvalidGlobalUsage { handle: gh, usage: use };
                            return error.InvalidEntryPoint;
                        }
                    },
                    .TaskPayload => {
                        if (tp := ep.task_payload) {
                            if (!tp.eql(gh)) {
                                _.last_error = .WrongTaskPayloadUsed;
                                return error.InvalidEntryPoint;
                            }
                        } else {
                            _.last_error = .WrongTaskPayloadUsed;
                            return error.InvalidEntryPoint;
                        }
                    },
                    .RayPayload => {
                        if (ep.stage != .RayGeneration && ep.stage != .ClosestHit && ep.stage != .AnyHit) {
                            _.last_error = .RayPayloadInInvalidStage(ep.stage);
                            return error.InvalidEntryPoint;
                        }
                    },
                    .IncomingRayPayload => {
                        if (ep.stage != .ClosestHit && ep.stage != .AnyHit && ep.stage != .Miss) {
                            _.last_error = .IncomingRayPayloadInInvalidStage(ep.stage);
                            return error.InvalidEntryPoint;
                        }
                    },
                    else => {},
                }
                if (_.flags.contains(ValidationFlags.BINDINGS)) {
                    if (rb := gv.binding) {
                        for (prev of seen_bindings.items) {
                            if (prev.eql(rb)) {
                                _.last_error = .BindingCollision(gh);
                                return error.InvalidEntryPoint;
                            }
                        }
                        seen_bindings.push(rb) catch return error.OutOfMemory;
                    }
                }
            }
            gi += 1;
        }
    }

    fn validateMeshInfo(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        ep: *const EntryPoint,
        type_flags: *const HandleVec(Type, TypeFlags),
        mi: MeshStageInfo,
    ): InterfaceErr!void {
        if (mi.output_variable.index() < module.global_variables.len()) {
            const gv = module.global_variables.get(mi.output_variable);
            if (gv.space != .WorkGroup) {
                _.last_error = .WrongMeshOutputAddressSpace;
                return error.InvalidEntryPoint;
            }
        }
        let v_ctx = VaryingContext.init(.Mesh, true, &module.types, type_flags, _.capabilities, _.flags);
        defer v_ctx.deinit(allocator);
        v_ctx.mesh_output_type = .VertexOutput;
        v_ctx.validateVarying(allocator, ep, mi.vertex_output_type, null) catch {
            _.last_error = .InvalidMeshOutputType;
            return error.InvalidEntryPoint;
        };

        let p_ctx = VaryingContext.init(.Mesh, true, &module.types, type_flags, _.capabilities, _.flags);
        defer p_ctx.deinit(allocator);
        p_ctx.mesh_output_type = .PrimitiveOutput;
        p_ctx.validateVarying(allocator, ep, mi.primitive_output_type, null) catch {
            _.last_error = .InvalidMeshPrimitiveOutputType;
            return error.InvalidEntryPoint;
        };

        const has_topo_builtin = switch (mi.topology) {
            .Points => p_ctx.hasBuiltIn(.PointIndex),
            .Lines => p_ctx.hasBuiltIn(.LineIndices),
            .Triangles => p_ctx.hasBuiltIn(.TriangleIndices),
        };
        if (!has_topo_builtin) {
            _.last_error = .InvalidMeshPrimitiveOutputType;
            return error.InvalidEntryPoint;
        }
    }
}

// ============================================================================
// Internal Type Predicate Helpers
// ============================================================================

fn builtInsEqual(a: BuiltIn, b: BuiltIn): bool {
    return std.meta.activeTag(a) == std.meta.activeTag(b);
}

fn isScalarOf(inner: TypeInner, expected: Scalar): bool {
    return switch (inner) {
        .Scalar(sc) => sc.eql(expected),
        else => false,
    };
}

fn isVec2F32(inner: TypeInner): bool {
    return switch (inner) {
        .Vector { size, scalar } => size == .Bi && scalar.eql(Scalar.F32),
        else => false,
    };
}

fn isVec3F32(inner: TypeInner): bool {
    return switch (inner) {
        .Vector { size, scalar } => size == .Tri && scalar.eql(Scalar.F32),
        else => false,
    };
}

fn isVec4F32(inner: TypeInner): bool {
    return switch (inner) {
        .Vector { size, scalar } => size == .Quad && scalar.eql(Scalar.F32),
        else => false,
    };
}

fn isVec2U32(inner: TypeInner): bool {
    return switch (inner) {
        .Vector { size, scalar } => size == .Bi && scalar.eql(Scalar.U32),
        else => false,
    };
}

fn isVec3U32(inner: TypeInner): bool {
    return switch (inner) {
        .Vector { size, scalar } => size == .Tri && scalar.eql(Scalar.U32),
        else => false,
    };
}

fn isFloatArray(inner: TypeInner, types: *const UniqueArena(Type)): bool {
    let ok = false;
    switch (inner) {
        .Array { base } => {
            if (base.index() < types.len()) {
                ok = isScalarOf(types.get(base).inner, Scalar.F32);
            }
        },
        else => {},
    }
    return ok;
}
