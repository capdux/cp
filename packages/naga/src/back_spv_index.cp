// SPIR-V bounds-checked dynamic indexing, access chain construction, and value extraction.
// Ported from `naga-31.0.1/src/back/spv/index.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    ArraySize,
} from "./ir_types.cp";
import {
    Expression,
    GlobalVariable,
    LocalVariable,
} from "./ir_expr.cp";
import { Module } from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import {
    Word,
    StorageClass,
    Op,
    GLSLstd450,
} from "./back_spv_defs.cp";
import {
    Instruction,
    SpvBlock,
    SpvFunction,
    BoundsCheckPolicy,
    BoundsCheckPolicies,
    SpvBackError,
} from "./back_spv_instruction.cp";
import {
    IdGenerator,
    SpvGlobalVariable,
    SpvLocalVariable,
} from "./back_spv_helpers.cp";
import { Selection } from "./back_spv_selection.cp";

/// An index operand that is either a compile-time constant or a dynamic SSA expression.
/// Mirrors `naga::back::spv::index::GuardedIndex`.
pub enum GuardedIndex {
    Known: u32,
    Expression: {
        handle: Handle(Expression),
        id: Word,
        is_signed: bool,
    },

    fn isKnown(): bool {
        return switch (_) {
            .Known => true,
            .Expression => false,
        };
    }
}

/// Result of applying a `BoundsCheckPolicy` to an index expression.
/// Mirrors `naga::back::spv::index::BoundsCheckResult`.
pub enum BoundsCheckResult {
    /// Index is statically guaranteed in-bounds (or policy is `Unchecked`).
    KnownInBounds: Word,
    /// Index was clamped to `[0, len - 1]` (`BoundsCheckPolicy.Restrict`).
    Clamped: Word,
    /// Index requires runtime condition check (`BoundsCheckPolicy.ReadZeroSkipWrite`).
    Conditional: {
        index_id: Word,
        in_bounds_cond_id: Word,
    },

    fn indexId(): Word {
        return switch (_) {
            .KnownInBounds(id) => id,
            .Clamped(id) => id,
            .Conditional { index_id } => index_id,
        };
    }

    fn conditionId(): Word? {
        return switch (_) {
            .Conditional { in_bounds_cond_id } => in_bounds_cond_id,
            else => null,
        };
    }
}

/// Length of an indexable aggregate (compile-time constant or runtime `OpArrayLength`).
pub enum IndexableLength {
    Known: u32,
    Dynamic: {
        /// Pointer to the enclosing storage buffer struct variable.
        struct_ptr_id: Word,
        /// Member index of the runtime-sized array inside that struct.
        member_index: u32,
    },
}

/// Constant IDs required for bounds check arithmetic.
pub struct BoundsCheckConsts {
    u32_type_id: Word,
    bool_type_id: Word,
    zero_u32_id: Word,
    one_u32_id: Word,
    glsl_ext_id: Word,
}

/// Determines the `BoundsCheckPolicy` that applies to indexing into `space`.
pub fn policyForAddressSpace(policies: BoundsCheckPolicies, space: AddressSpace?): BoundsCheckPolicy {
    if (sp := space) {
        return switch (sp) {
            .Uniform | .Storage => policies.buffer,
            .Handle => policies.binding_array,
            .Function | .Private | .WorkGroup | .Immediate | .TaskPayload | .RayPayload | .IncomingRayPayload => policies.index,
        };
    }
    return policies.index;
}

/// Determines the `IndexableLength` of `base_inner` when indexed.
/// Returns `null` if `base_inner` is a struct (field indices are always static) or non-indexable.
pub fn getIndexableLength(
    base_inner: TypeInner,
    struct_ptr_id: Word?,
    member_index: u32,
): IndexableLength? {
    return switch (base_inner) {
        .Vector { size } => .Known(size.asU32()),
        .Matrix { columns } => .Known(columns.asU32()),
        .Array { size } => switch (size) {
            .Constant(n) => .Known(n),
            .Dynamic => blk: {
                if (ptr_id := struct_ptr_id) {
                    break :blk .Dynamic {
                        struct_ptr_id: ptr_id,
                        member_index: member_index,
                    };
                }
                break :blk null;
            },
            .Pending => null,
        },
        .BindingArray { size } => switch (size) {
            .Constant(n) => .Known(n),
            else => null,
        },
        else => null,
    };
}

/// Emits `OpArrayLength` to obtain the runtime length of a dynamic array member.
pub fn emitDynamicArrayLength(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    u32_type_id: Word,
    struct_ptr_id: Word,
    member_index: u32,
): Word! {
    const len_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.arrayLength(allocator, u32_type_id, len_id, struct_ptr_id, member_index),
    );
    return len_id;
}

/// Emits bounds checking for a single dynamic index `index_id` against `length` under `policy`.
/// - `Unchecked`: returns `KnownInBounds(index_id)`.
/// - `Restrict`: clamps `index_id` to `min(u32(index_id), max(len, 1) - 1)` via `GLSL.std.450 UMin`.
/// - `ReadZeroSkipWrite`: computes `u32(index_id) < len` via `OpULessThan` and returns `Conditional`.
pub fn emitIndexBoundsCheck(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    consts: BoundsCheckConsts,
    policy: BoundsCheckPolicy,
    index: GuardedIndex,
    length: IndexableLength,
    const_length_id: Word?,
    const_max_index_id: Word?,
): BoundsCheckResult! {
    let result: BoundsCheckResult = .KnownInBounds(consts.zero_u32_id);
    switch (index) {
        .Known(k) => {
            // Known constant index; caller provides the constant Word ID in const_length_id if needed.
            // If statically known in-bounds against a known length, no runtime check is needed.
            switch (length) {
                .Known(len) => {
                    const clamped = if (len > 0 && k >= len) len - 1 else k;
                    * = clamped;
                    if (cid := const_max_index_id) {
                        result = .KnownInBounds(cid);
                    } else {
                        result = .KnownInBounds(consts.zero_u32_id);
                    }
                },
                .Dynamic { struct_ptr_id, member_index } => {
                    const idx_id = const_max_index_id ?? consts.zero_u32_id;
                    if (policy == .Unchecked) {
                        result = .KnownInBounds(idx_id);
                    } else {
                        const dyn_len_id = try emitDynamicArrayLength(
                            allocator,
                            id_gen,
                            block,
                            consts.u32_type_id,
                            struct_ptr_id,
                            member_index,
                        );
                        if (policy == .Restrict) {
                            const clamped_id = try emitRestrictClampDynamic(allocator, id_gen, block, consts, idx_id, dyn_len_id);
                            result = .Clamped(clamped_id);
                        } else {
                            const cond_id = id_gen.next();
                            try block.push(
                                allocator,
                                try Instruction.binary(allocator, .ULessThan, consts.bool_type_id, cond_id, idx_id, dyn_len_id),
                            );
                            result = .Conditional {
                                index_id: idx_id,
                                in_bounds_cond_id: cond_id,
                            };
                        }
                    }
                },
            }
        },
        .Expression { id, is_signed } => {
            if (policy == .Unchecked) {
                result = .KnownInBounds(id);
            } else {
                // Convert signed index to u32 via OpBitcast so negative indices become large unsigned values
                // that naturally fail `ULessThan` and clamp cleanly under `UMin`.
                let u32_index_id = id;
                if (is_signed) {
                    u32_index_id = id_gen.next();
                    try block.push(
                        allocator,
                        try Instruction.unary(allocator, .Bitcast, consts.u32_type_id, u32_index_id, id),
                    );
                }

                switch (length) {
                    .Known(len) => {
                        if (len == 0) {
                            if (policy == .Restrict) {
                                result = .Clamped(consts.zero_u32_id);
                            } else {
                                const false_cond = id_gen.next();
                                try block.push(
                                    allocator,
                                    try Instruction.binary(allocator, .ULessThan, consts.bool_type_id, false_cond, consts.zero_u32_id, consts.zero_u32_id),
                                );
                                result = .Conditional {
                                    index_id: consts.zero_u32_id,
                                    in_bounds_cond_id: false_cond,
                                };
                            }
                        } else if (policy == .Restrict) {
                            const max_id = const_max_index_id ?? consts.zero_u32_id;
                            const clamped_id = id_gen.next();
                            const args: [2]Word = [u32_index_id, max_id];
                            try block.push(
                                allocator,
                                try Instruction.extInstGlsl(allocator, consts.glsl_ext_id, .UMin, consts.u32_type_id, clamped_id, &args),
                            );
                            result = .Clamped(clamped_id);
                        } else {
                            // ReadZeroSkipWrite
                            const len_id = const_length_id ?? consts.one_u32_id;
                            const cond_id = id_gen.next();
                            try block.push(
                                allocator,
                                try Instruction.binary(allocator, .ULessThan, consts.bool_type_id, cond_id, u32_index_id, len_id),
                            );
                            result = .Conditional {
                                index_id: u32_index_id,
                                in_bounds_cond_id: cond_id,
                            };
                        }
                    },
                    .Dynamic { struct_ptr_id, member_index } => {
                        const dyn_len_id = try emitDynamicArrayLength(
                            allocator,
                            id_gen,
                            block,
                            consts.u32_type_id,
                            struct_ptr_id,
                            member_index,
                        );
                        if (policy == .Restrict) {
                            const clamped_id = try emitRestrictClampDynamic(allocator, id_gen, block, consts, u32_index_id, dyn_len_id);
                            result = .Clamped(clamped_id);
                        } else {
                            const cond_id = id_gen.next();
                            try block.push(
                                allocator,
                                try Instruction.binary(allocator, .ULessThan, consts.bool_type_id, cond_id, u32_index_id, dyn_len_id),
                            );
                            result = .Conditional {
                                index_id: u32_index_id,
                                in_bounds_cond_id: cond_id,
                            };
                        }
                    },
                }
            }
        },
    }
    return result;
}

/// Emits `UMin(index, UMax(dyn_len, 1) - 1)` for `Restrict` bounds checking on dynamic arrays.
pub fn emitRestrictClampDynamic(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    consts: BoundsCheckConsts,
    u32_index_id: Word,
    dyn_len_id: Word,
): Word! {
    const safe_len_id = id_gen.next();
    const umax_args: [2]Word = [dyn_len_id, consts.one_u32_id];
    try block.push(
        allocator,
        try Instruction.extInstGlsl(allocator, consts.glsl_ext_id, .UMax, consts.u32_type_id, safe_len_id, &umax_args),
    );
    const max_idx_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.binary(allocator, .ISub, consts.u32_type_id, max_idx_id, safe_len_id, consts.one_u32_id),
    );
    const clamped_id = id_gen.next();
    const umin_args: [2]Word = [u32_index_id, max_idx_id];
    try block.push(
        allocator,
        try Instruction.extInstGlsl(allocator, consts.glsl_ext_id, .UMin, consts.u32_type_id, clamped_id, &umin_args),
    );
    return clamped_id;
}

/// Combines multiple boolean in-bounds conditions using `OpLogicalAnd`.
pub fn combineConditions(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    bool_type_id: Word,
    conditions: []const Word,
): Word?! {
    if (conditions.len == 0) {
        return null;
    }
    let acc = conditions[0];
    let i: usize = 1;
    while (i < conditions.len) {
        const next_id = id_gen.next();
        try block.push(
            allocator,
            try Instruction.binary(allocator, .LogicalAnd, bool_type_id, next_id, acc, conditions[i]),
        );
        acc = next_id;
        i += 1;
    }
    return acc;
}

/// Emits a bounds-guarded `OpLoad` when `in_bounds_cond_id` is non-null:
/// if in-bounds, executes `OpLoad` from `ptr_id`; otherwise returns `zero_value_id` via `OpPhi`.
pub fn emitGuardedLoad(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    func: *SpvFunction,
    block: *SpvBlock,
    result_type_id: Word,
    ptr_id: Word,
    zero_value_id: Word,
    in_bounds_cond_id: Word?,
): Word! {
    if (cond_id := in_bounds_cond_id) {
        let sel = Selection.init();
        defer sel.deinit(allocator);

        try sel.ifTrue(allocator, id_gen, func, block, cond_id, zero_value_id);

        const loaded_id = id_gen.next();
        try block.push(
            allocator,
            try Instruction.load(allocator, result_type_id, loaded_id, ptr_id, null),
        );

        const merged = try sel.finish(allocator, id_gen, func, block, result_type_id, loaded_id);
        return merged ?? loaded_id;
    }

    const loaded_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.load(allocator, result_type_id, loaded_id, ptr_id, null),
    );
    return loaded_id;
}

/// Emits a bounds-guarded `OpStore` when `in_bounds_cond_id` is non-null:
/// executes `OpStore` only if `in_bounds_cond_id` is true, skipping out-of-bounds writes.
pub fn emitGuardedStore(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    func: *SpvFunction,
    block: *SpvBlock,
    ptr_id: Word,
    value_id: Word,
    in_bounds_cond_id: Word?,
): void! {
    if (cond_id := in_bounds_cond_id) {
        let sel = Selection.init();
        defer sel.deinit(allocator);

        try sel.ifTrue(allocator, id_gen, func, block, cond_id, null);
        try block.push(allocator, try Instruction.store(allocator, ptr_id, value_id, null));
        try sel.finishVoid(allocator, func, block);
        return;
    }

    try block.push(allocator, try Instruction.store(allocator, ptr_id, value_id, null));
}

/// Accumulated access chain representation collected while walking nested `Access` / `AccessIndex`.
pub struct AccessChainBuilder {
    /// Base pointer SSA ID.
    base_ptr_id: Word = 0,
    /// SPIR-V index SSA IDs for `OpAccessChain`.
    index_ids: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    /// Optional boolean in-bounds conditions for `ReadZeroSkipWrite`.
    conditions: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),

    static fn init(base_ptr_id: Word): AccessChainBuilder {
        return AccessChainBuilder{
            base_ptr_id: base_ptr_id,
            index_ids: ManagedVec<Word>.init(std.heap.page_allocator),
            conditions: ManagedVec<Word>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.index_ids.deinit();
        _.conditions.deinit();
    }

    fn pushIndex(*_, allocator: std.mem.Allocator, idx_id: Word): void! {
        * = allocator;
        try _.index_ids.push(idx_id);
    }

    fn pushCondition(*_, allocator: std.mem.Allocator, cond_id: Word): void! {
        * = allocator;
        try _.conditions.push(cond_id);
    }

    fn emitAccessChain(
        allocator: std.mem.Allocator,
        id_gen: *IdGenerator,
        block: *SpvBlock,
        result_ptr_type_id: Word,
    ): Word! {
        if (_.index_ids.items.len == 0) {
            return _.base_ptr_id;
        }
        const ptr_id = id_gen.next();
        try block.push(
            allocator,
            try Instruction.accessChain(allocator, result_ptr_type_id, ptr_id, _.base_ptr_id, _.index_ids.items),
        );
        return ptr_id;
    }
}

/// Emits value extraction from a non-pointer composite (`OpCompositeExtract` or `OpVectorExtractDynamic`).
/// For dynamically indexed arrays/matrices that are SSA values, spills to a temporary `Function` variable
/// and emits `OpAccessChain` + `OpLoad`.
pub fn emitValueExtractDynamic(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    func: *SpvFunction,
    block: *SpvBlock,
    base_inner: TypeInner,
    base_val_id: Word,
    base_type_id: Word,
    base_ptr_type_id: Word,
    elem_type_id: Word,
    elem_ptr_type_id: Word,
    index_id: Word,
    zero_elem_id: Word,
    in_bounds_cond_id: Word?,
): Word! {
    // Vectors support direct OpVectorExtractDynamic without spilling to memory.
    if (base_inner == .Vector) {
        if (cond_id := in_bounds_cond_id) {
            let sel = Selection.init();
            defer sel.deinit(allocator);
            try sel.ifTrue(allocator, id_gen, func, block, cond_id, zero_elem_id);
            const ext_id = id_gen.next();
            try block.push(
                allocator,
                try Instruction.vectorExtractDynamic(allocator, elem_type_id, ext_id, base_val_id, index_id),
            );
            const merged = try sel.finish(allocator, id_gen, func, block, elem_type_id, ext_id);
            return merged ?? ext_id;
        }
        const ext_id = id_gen.next();
        try block.push(
            allocator,
            try Instruction.vectorExtractDynamic(allocator, elem_type_id, ext_id, base_val_id, index_id),
        );
        return ext_id;
    }

    // For arrays and matrices in SSA value form, spill to a temporary Function-scope OpVariable.
    const tmp_var_id = id_gen.next();
    try func.variables.push(
        try Instruction.variable(allocator, base_ptr_type_id, tmp_var_id, .Function, null),
    );
    try block.push(allocator, try Instruction.store(allocator, tmp_var_id, base_val_id, null));

    const indices: [1]Word = [index_id];
    const elem_ptr_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.accessChain(allocator, elem_ptr_type_id, elem_ptr_id, tmp_var_id, &indices),
    );

    return try emitGuardedLoad(
        allocator,
        id_gen,
        func,
        block,
        elem_type_id,
        elem_ptr_id,
        zero_elem_id,
        in_bounds_cond_id,
    );
}
