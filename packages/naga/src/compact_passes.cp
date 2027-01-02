// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// Detailed IR compaction passes: BitHandleSet, IndexedHandleMap, expression/statement/type/function
// reachability tracing, dead-code elimination, and handle remapping.
// Ported from `src/compact/{handle_set_map,expressions,functions,statements,types,mod}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Span } from "./span.cp";
import {
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    AddressSpace,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    TypeInner,
    Type,
    StructMember,
    Binding,
    BuiltIn,
} from "./ir_types.cp";
import {
    Literal,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    DerivativeAxis,
    DerivativeControl,
    RelationalFunction,
    MathFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    GatherMode,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import {
    ShaderStage,
    Barrier,
} from "./ir_stmt.cp";

// ---------------------------------------------------------------------------
// CompactBitSet: Bit-packed handle reachability set (`handle_set_map.rs`)
// ---------------------------------------------------------------------------

pub struct CompactBitSet {
    pub words: ManagedVec<u64>,
    pub bit_len: usize,

    pub static fn init() -> CompactBitSet {
        return CompactBitSet{
            words: ManagedVec<u64>.init(std.heap.page_allocator),
            bit_len: 0,
        };
    }

    pub static fn initCapacity(allocator: std.mem.Allocator, count: usize) -> CompactBitSet! {
        let out = CompactBitSet{
            words: ManagedVec<u64>.init(allocator),
            bit_len: 0,
        };
        const word_count = (count + 63) / 64;
        if (word_count > 0) {
            try out.words.reserve(word_count);
            let i: usize = 0;
            while (i < word_count) {
                try out.words.push(0);
                i += 1;
            }
        }
        out.bit_len = count;
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.words.deinit();
        _.bit_len = 0;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.words.items.len) {
            _.words.items[i] = 0;
            i += 1;
        }
    }

    pub fn ensureCapacity(*_, allocator: std.mem.Allocator, count: usize) -> void! {
        * = allocator;
        if (count <= _.bit_len) return;
        const need_words = (count + 63) / 64;
        const old_words = _.words.items.len;
        if (need_words > old_words) {
            try _.words.reserve(need_words - old_words);
            let i = old_words;
            while (i < need_words) {
                try _.words.push(0);
                i += 1;
            }
        }
        _.bit_len = count;
    }

    /// Insert `index` into the set. Returns `true` if it was NOT previously present.
    pub fn insert(*_, allocator: std.mem.Allocator, index: u32) -> bool! {
        const idx: usize = @intCast(index);
        if (idx >= _.bit_len) {
            try _.ensureCapacity(allocator, idx + 1);
        }
        const word_idx = idx >> 6;
        const bit_shift: u6 = @intCast(idx & 63);
        const mask: u64 = @as(u64, 1) << bit_shift;
        const prev = _.words.items[word_idx];
        if ((prev & mask) != 0) {
            return false;
        }
        _.words.items[word_idx] = prev | mask;
        return true;
    }

    /// Insert without growing; returns false if out of bounds or already present.
    pub fn insertFixed(*_, index: u32) -> bool {
        const idx: usize = @intCast(index);
        if (idx >= _.bit_len) return false;
        const word_idx = idx >> 6;
        const bit_shift: u6 = @intCast(idx & 63);
        const mask: u64 = @as(u64, 1) << bit_shift;
        const prev = _.words.items[word_idx];
        if ((prev & mask) != 0) return false;
        _.words.items[word_idx] = prev | mask;
        return true;
    }

    pub fn remove(*_, index: u32) -> bool {
        const idx: usize = @intCast(index);
        if (idx >= _.bit_len) return false;
        const word_idx = idx >> 6;
        const bit_shift: u6 = @intCast(idx & 63);
        const mask: u64 = @as(u64, 1) << bit_shift;
        const prev = _.words.items[word_idx];
        if ((prev & mask) == 0) return false;
        _.words.items[word_idx] = prev & ~mask;
        return true;
    }

    pub fn contains(index: u32) -> bool {
        const idx: usize = @intCast(index);
        if (idx >= _.bit_len) return false;
        const word_idx = idx >> 6;
        const bit_shift: u6 = @intCast(idx & 63);
        const mask: u64 = @as(u64, 1) << bit_shift;
        return (_.words.items[word_idx] & mask) != 0;
    }

    pub fn countOnes() -> usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.words.items.len) {
            total += @popCount(_.words.items[i]);
            i += 1;
        }
        return total;
    }

    pub fn isEmpty() -> bool {
        let i: usize = 0;
        while (i < _.words.items.len) {
            if (_.words.items[i] != 0) return false;
            i += 1;
        }
        return true;
    }

    /// Pop the highest-numbered set index (for reverse-topological expression tracing).
    pub fn popHighest(*_) -> u32? {
        if (_.words.items.len == 0) return null;
        let w = _.words.items.len;
        while (w > 0) {
            w -= 1;
            const val = _.words.items[w];
            if (val != 0) {
                const lz: usize = @clz(val);
                const bit: usize = 63 - lz;
                const shift: u6 = @intCast(bit);
                _.words.items[w] = val & ~(@as(u64, 1) << shift);
                return @intCast(w * 64 + bit);
            }
        }
        return null;
    }

    /// Pop the lowest-numbered set index.
    pub fn popLowest(*_) -> u32? {
        let w: usize = 0;
        while (w < _.words.items.len) {
            const val = _.words.items[w];
            if (val != 0) {
                const tz: usize = @ctz(val);
                const shift: u6 = @intCast(tz);
                _.words.items[w] = val & ~(@as(u64, 1) << shift);
                return @intCast(w * 64 + tz);
            }
            w += 1;
        }
        return null;
    }

    pub fn unionWith(*_, allocator: std.mem.Allocator, other: *const CompactBitSet) -> void! {
        if (other.bit_len > _.bit_len) {
            try _.ensureCapacity(allocator, other.bit_len);
        }
        let i: usize = 0;
        while (i < other.words.items.len) {
            _.words.items[i] |= other.words.items[i];
            i += 1;
        }
    }

    pub fn intersectWith(*_, other: *const CompactBitSet) {
        let i: usize = 0;
        while (i < _.words.items.len) {
            if (i < other.words.items.len) {
                _.words.items[i] &= other.words.items[i];
            } else {
                _.words.items[i] = 0;
            }
            i += 1;
        }
    }

    pub fn markAll(*_) {
        if (_.bit_len == 0) return;
        let i: usize = 0;
        while (i + 1 < _.words.items.len) {
            _.words.items[i] = 0xFFFF_FFFF_FFFF_FFFF;
            i += 1;
        }
        const rem = _.bit_len & 63;
        if (rem == 0) {
            _.words.items[_.words.items.len - 1] = 0xFFFF_FFFF_FFFF_FFFF;
        } else {
            const shift: u6 = @intCast(rem);
            _.words.items[_.words.items.len - 1] = (@as(u64, 1) << shift) - 1;
        }
    }
}

// ---------------------------------------------------------------------------
// CompactIndexMap: Old-handle -> New-handle remapping table
// ---------------------------------------------------------------------------

pub const UNMAPPED_HANDLE: u32 = 0xFFFF_FFFF;

pub struct CompactIndexMap {
    pub mapping: ManagedVec<u32>,
    pub kept_count: u32,

    pub static fn init() -> CompactIndexMap {
        return CompactIndexMap{
            mapping: ManagedVec<u32>.init(std.heap.page_allocator),
            kept_count: 0,
        };
    }

    pub static fn fromBitSet(allocator: std.mem.Allocator, set: *const CompactBitSet, total_len: usize) -> CompactIndexMap! {
        let out = CompactIndexMap{
            mapping: ManagedVec<u32>.init(allocator),
            kept_count: 0,
        };
        try out.mapping.reserve(total_len);
        let next_id: u32 = 0;
        let i: usize = 0;
        while (i < total_len) {
            if (set.contains(@intCast(i))) {
                try out.mapping.push(next_id);
                next_id += 1;
            } else {
                try out.mapping.push(UNMAPPED_HANDLE);
            }
            i += 1;
        }
        out.kept_count = next_id;
        return out;
    }

    pub static fn identity(allocator: std.mem.Allocator, total_len: usize) -> CompactIndexMap! {
        let out = CompactIndexMap{
            mapping: ManagedVec<u32>.init(allocator),
            kept_count: 0,
        };
        try out.mapping.reserve(total_len);
        let i: usize = 0;
        while (i < total_len) {
            try out.mapping.push(@intCast(i));
            i += 1;
        }
        out.kept_count = @intCast(total_len);
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.mapping.deinit();
        _.kept_count = 0;
    }

    pub fn tryAdjust(old_index: u32) -> u32? {
        const idx: usize = @intCast(old_index);
        if (idx >= _.mapping.items.len) return null;
        const mapped = _.mapping.items[idx];
        if (mapped == UNMAPPED_HANDLE) return null;
        return mapped;
    }

    pub fn adjustInPlace(old_index: *u32) -> bool {
        if (mapped := _.tryAdjust(old_index.*)) {
            old_index.* = mapped;
            return true;
        }
        return false;
    }

    pub fn isUsed(old_index: u32) -> bool {
        return _.tryAdjust(old_index) != null;
    }

    pub fn removedCount() -> usize {
        if (_.mapping.items.len <= @as(usize, _.kept_count)) return 0;
        return _.mapping.items.len - @as(usize, _.kept_count);
    }

    pub fn adjustRange(first: u32, last_exclusive: u32) -> CompactRange {
        if (first >= last_exclusive) {
            return CompactRange{ start: 0, end: 0 };
        }
        let new_start: u32 = UNMAPPED_HANDLE;
        let new_end: u32 = 0;
        let cur = first;
        while (cur < last_exclusive) {
            if (mapped := _.tryAdjust(cur)) {
                if (new_start == UNMAPPED_HANDLE) {
                    new_start = mapped;
                }
                new_end = mapped + 1;
            }
            cur += 1;
        }
        if (new_start == UNMAPPED_HANDLE) {
            return CompactRange{ start: 0, end: 0 };
        }
        return CompactRange{ start: new_start, end: new_end };
    }
}

pub struct CompactRange {
    pub start: u32,
    pub end: u32,

    pub fn len() -> u32 {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty() -> bool {
        return _.end <= _.start;
    }
}

// ---------------------------------------------------------------------------
// ModuleCompactionPlan: Full reachability sets & maps across all IR arenas
// ---------------------------------------------------------------------------

pub struct ModuleCompactionStats {
    pub types_before: usize,
    pub types_after: usize,
    pub globals_before: usize,
    pub globals_after: usize,
    pub constants_before: usize,
    pub constants_after: usize,
    pub overrides_before: usize,
    pub overrides_after: usize,
    pub global_exprs_before: usize,
    pub global_exprs_after: usize,
    pub functions_before: usize,
    pub functions_after: usize,
    pub special_types_preserved: usize,

    pub static fn zero() -> ModuleCompactionStats {
        return ModuleCompactionStats{
            types_before: 0,
            types_after: 0,
            globals_before: 0,
            globals_after: 0,
            constants_before: 0,
            constants_after: 0,
            overrides_before: 0,
            overrides_after: 0,
            global_exprs_before: 0,
            global_exprs_after: 0,
            functions_before: 0,
            functions_after: 0,
            special_types_preserved: 0,
        };
    }

    pub fn totalRemoved() -> usize {
        let sum: usize = 0;
        if (_.types_before > _.types_after) sum += _.types_before - _.types_after;
        if (_.globals_before > _.globals_after) sum += _.globals_before - _.globals_after;
        if (_.constants_before > _.constants_after) sum += _.constants_before - _.constants_after;
        if (_.overrides_before > _.overrides_after) sum += _.overrides_before - _.overrides_after;
        if (_.global_exprs_before > _.global_exprs_after) sum += _.global_exprs_before - _.global_exprs_after;
        if (_.functions_before > _.functions_after) sum += _.functions_before - _.functions_after;
        return sum;
    }
}

pub struct ModuleCompactionPlan {
    pub types_used: CompactBitSet,
    pub globals_used: CompactBitSet,
    pub constants_used: CompactBitSet,
    pub overrides_used: CompactBitSet,
    pub global_exprs_used: CompactBitSet,
    pub functions_used: CompactBitSet,
    pub keep_unused_all: bool,

    pub static fn init(
        allocator: std.mem.Allocator,
        num_types: usize,
        num_globals: usize,
        num_constants: usize,
        num_overrides: usize,
        num_global_exprs: usize,
        num_functions: usize,
        keep_unused_all: bool,
    ) -> ModuleCompactionPlan! {
        let plan = ModuleCompactionPlan{
            types_used: try CompactBitSet.initCapacity(allocator, num_types),
            globals_used: try CompactBitSet.initCapacity(allocator, num_globals),
            constants_used: try CompactBitSet.initCapacity(allocator, num_constants),
            overrides_used: try CompactBitSet.initCapacity(allocator, num_overrides),
            global_exprs_used: try CompactBitSet.initCapacity(allocator, num_global_exprs),
            functions_used: try CompactBitSet.initCapacity(allocator, num_functions),
            keep_unused_all: keep_unused_all,
        };
        if (keep_unused_all) {
            plan.types_used.markAll();
            plan.globals_used.markAll();
            plan.constants_used.markAll();
            plan.overrides_used.markAll();
            plan.global_exprs_used.markAll();
            plan.functions_used.markAll();
        }
        return plan;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.types_used.deinit(allocator);
        _.globals_used.deinit(allocator);
        _.constants_used.deinit(allocator);
        _.overrides_used.deinit(allocator);
        _.global_exprs_used.deinit(allocator);
        _.functions_used.deinit(allocator);
    }

    pub fn markType(*_, allocator: std.mem.Allocator, ty_idx: u32) -> bool! {
        return try _.types_used.insert(allocator, ty_idx);
    }

    pub fn markGlobal(*_, allocator: std.mem.Allocator, gv_idx: u32) -> bool! {
        return try _.globals_used.insert(allocator, gv_idx);
    }

    pub fn markConstant(*_, allocator: std.mem.Allocator, c_idx: u32) -> bool! {
        return try _.constants_used.insert(allocator, c_idx);
    }

    pub fn markOverride(*_, allocator: std.mem.Allocator, ov_idx: u32) -> bool! {
        return try _.overrides_used.insert(allocator, ov_idx);
    }

    pub fn markGlobalExpr(*_, allocator: std.mem.Allocator, expr_idx: u32) -> bool! {
        return try _.global_exprs_used.insert(allocator, expr_idx);
    }

    pub fn markFunction(*_, allocator: std.mem.Allocator, fn_idx: u32) -> bool! {
        return try _.functions_used.insert(allocator, fn_idx);
    }

    pub fn computeStats() -> ModuleCompactionStats {
        return ModuleCompactionStats{
            types_before: _.types_used.bit_len,
            types_after: _.types_used.countOnes(),
            globals_before: _.globals_used.bit_len,
            globals_after: _.globals_used.countOnes(),
            constants_before: _.constants_used.bit_len,
            constants_after: _.constants_used.countOnes(),
            overrides_before: _.overrides_used.bit_len,
            overrides_after: _.overrides_used.countOnes(),
            global_exprs_before: _.global_exprs_used.bit_len,
            global_exprs_after: _.global_exprs_used.countOnes(),
            functions_before: _.functions_used.bit_len,
            functions_after: _.functions_used.countOnes(),
            special_types_preserved: 0,
        };
    }
}

// ---------------------------------------------------------------------------
// FunctionCompactionPlan: Per-function expression & local reachability
// ---------------------------------------------------------------------------

pub struct FunctionCompactionPlan {
    pub exprs_used: CompactBitSet,
    pub locals_used: CompactBitSet,
    pub worklist: ManagedVec<u32>,

    pub static fn init(allocator: std.mem.Allocator, num_exprs: usize, num_locals: usize) -> FunctionCompactionPlan! {
        return FunctionCompactionPlan{
            exprs_used: try CompactBitSet.initCapacity(allocator, num_exprs),
            locals_used: try CompactBitSet.initCapacity(allocator, num_locals),
            worklist: ManagedVec<u32>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.exprs_used.deinit(allocator);
        _.locals_used.deinit(allocator);
        _.worklist.deinit();
    }

    pub fn markExpr(*_, allocator: std.mem.Allocator, expr_idx: u32) -> void! {
        if (try _.exprs_used.insert(allocator, expr_idx)) {
            try _.worklist.push(expr_idx);
        }
    }

    pub fn markExprRange(*_, allocator: std.mem.Allocator, start: u32, end: u32) -> void! {
        let cur = start;
        while (cur < end) {
            try _.markExpr(allocator, cur);
            cur += 1;
        }
    }

    pub fn markLocal(*_, allocator: std.mem.Allocator, local_idx: u32) -> bool! {
        return try _.locals_used.insert(allocator, local_idx);
    }

    pub fn popWorklist(*_) -> u32? {
        if (_.worklist.items.len == 0) return null;
        return _.worklist.pop();
    }

    pub fn buildExprMap(allocator: std.mem.Allocator) -> CompactIndexMap! {
        return try CompactIndexMap.fromBitSet(allocator, &_.exprs_used, _.exprs_used.bit_len);
    }

    pub fn buildLocalMap(allocator: std.mem.Allocator) -> CompactIndexMap! {
        return try CompactIndexMap.fromBitSet(allocator, &_.locals_used, _.locals_used.bit_len);
    }
}

// ---------------------------------------------------------------------------
// CompactExprNode: Lightweight expression descriptor for tracing & remapping
// ---------------------------------------------------------------------------

pub enum CompactExprKind: u8 {
    Literal,
    Constant,
    Override,
    ZeroValue,
    Compose,
    Access,
    AccessIndex,
    Splat,
    Swizzle,
    FunctionArgument,
    GlobalVariable,
    LocalVariable,
    Load,
    ImageSample,
    ImageLoad,
    ImageQuery,
    Unary,
    Binary,
    Select,
    Derivative,
    Relational,
    Math,
    As,
    CallResult,
    AtomicResult,
    WorkGroupUniformLoadResult,
    ArrayLength,
    RayQueryProceedResult,
    RayQueryGetIntersection,
    SubgroupBallotResult,
    SubgroupOperationResult,
    RayQueryVertexPositions,
    CooperativeLoad,
    CooperativeMultiplyAdd,
}

pub struct CompactExprNode {
    pub kind: CompactExprKind,
    pub ref_a: u32,
    pub ref_b: u32,
    pub ref_c: u32,
    pub ref_d: u32,
    pub type_ref: u32,
    pub has_ref_a: bool,
    pub has_ref_b: bool,
    pub has_ref_c: bool,
    pub has_ref_d: bool,
    pub has_type_ref: bool,
    pub extra_exprs_start: u32,
    pub extra_exprs_len: u32,

    pub static fn empty(kind: CompactExprKind) -> CompactExprNode {
        return CompactExprNode{
            kind: kind,
            ref_a: 0,
            ref_b: 0,
            ref_c: 0,
            ref_d: 0,
            type_ref: 0,
            has_ref_a: false,
            has_ref_b: false,
            has_ref_c: false,
            has_ref_d: false,
            has_type_ref: false,
            extra_exprs_start: 0,
            extra_exprs_len: 0,
        };
    }

    pub static fn unary(expr: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.Unary);
        n.ref_a = expr;
        n.has_ref_a = true;
        return n;
    }

    pub static fn binary(left: u32, right: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.Binary);
        n.ref_a = left;
        n.has_ref_a = true;
        n.ref_b = right;
        n.has_ref_b = true;
        return n;
    }

    pub static fn selectNode(cond: u32, accept: u32, reject: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.Select);
        n.ref_a = cond;
        n.has_ref_a = true;
        n.ref_b = accept;
        n.has_ref_b = true;
        n.ref_c = reject;
        n.has_ref_c = true;
        return n;
    }

    pub static fn composeNode(ty_idx: u32, extra_start: u32, extra_len: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.Compose);
        n.type_ref = ty_idx;
        n.has_type_ref = true;
        n.extra_exprs_start = extra_start;
        n.extra_exprs_len = extra_len;
        return n;
    }

    pub static fn constantRef(const_idx: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.Constant);
        n.ref_a = const_idx;
        n.has_ref_a = true;
        return n;
    }

    pub static fn overrideRef(ov_idx: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.Override);
        n.ref_a = ov_idx;
        n.has_ref_a = true;
        return n;
    }

    pub static fn globalVarRef(gv_idx: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.GlobalVariable);
        n.ref_a = gv_idx;
        n.has_ref_a = true;
        return n;
    }

    pub static fn localVarRef(lv_idx: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.LocalVariable);
        n.ref_a = lv_idx;
        n.has_ref_a = true;
        return n;
    }

    pub static fn zeroValueNode(ty_idx: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.ZeroValue);
        n.type_ref = ty_idx;
        n.has_type_ref = true;
        return n;
    }

    pub static fn loadNode(ptr_expr: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.Load);
        n.ref_a = ptr_expr;
        n.has_ref_a = true;
        return n;
    }

    pub static fn accessNode(base: u32, index: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.Access);
        n.ref_a = base;
        n.has_ref_a = true;
        n.ref_b = index;
        n.has_ref_b = true;
        return n;
    }

    pub static fn accessIndexNode(base: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.AccessIndex);
        n.ref_a = base;
        n.has_ref_a = true;
        return n;
    }

    pub static fn callResultNode(fn_idx: u32) -> CompactExprNode {
        let n = CompactExprNode.empty(CompactExprKind.CallResult);
        n.ref_a = fn_idx;
        n.has_ref_a = true;
        return n;
    }
}

/// Trace all transitive dependencies of expressions currently queued in `fn_plan.worklist`.
pub fn traceFunctionExpressions(
    allocator: std.mem.Allocator,
    nodes: []const CompactExprNode,
    extra_pool: []const u32,
    fn_plan: *FunctionCompactionPlan,
    mod_plan: *ModuleCompactionPlan,
) -> void! {
    while (expr_idx := fn_plan.popWorklist()) {
        const idx: usize = @intCast(expr_idx);
        if (idx >= nodes.len) continue;
        const node = nodes[idx];

        if (node.has_type_ref) {
            * = try mod_plan.markType(allocator, node.type_ref);
        }

        switch (node.kind) {
            .Literal, .FunctionArgument, .SubgroupBallotResult => {},
            .Constant => {
                if (node.has_ref_a) {
                    * = try mod_plan.markConstant(allocator, node.ref_a);
                }
            },
            .Override => {
                if (node.has_ref_a) {
                    * = try mod_plan.markOverride(allocator, node.ref_a);
                }
            },
            .GlobalVariable => {
                if (node.has_ref_a) {
                    * = try mod_plan.markGlobal(allocator, node.ref_a);
                }
            },
            .LocalVariable => {
                if (node.has_ref_a) {
                    * = try fn_plan.markLocal(allocator, node.ref_a);
                }
            },
            .CallResult => {
                if (node.has_ref_a) {
                    * = try mod_plan.markFunction(allocator, node.ref_a);
                }
            },
            .ZeroValue, .AtomicResult, .WorkGroupUniformLoadResult, .SubgroupOperationResult => {},
            .Compose => {
                let k: u32 = 0;
                while (k < node.extra_exprs_len) {
                    const pos: usize = @intCast(node.extra_exprs_start + k);
                    if (pos < extra_pool.len) {
                        try fn_plan.markExpr(allocator, extra_pool[pos]);
                    }
                    k += 1;
                }
            },
            .Access, .Binary, .ImageLoad, .CooperativeLoad => {
                if (node.has_ref_a) try fn_plan.markExpr(allocator, node.ref_a);
                if (node.has_ref_b) try fn_plan.markExpr(allocator, node.ref_b);
                if (node.has_ref_c) try fn_plan.markExpr(allocator, node.ref_c);
                if (node.has_ref_d) try fn_plan.markExpr(allocator, node.ref_d);
            },
            .AccessIndex, .Splat, .Swizzle, .Load, .Unary, .Derivative, .Relational, .As, .ArrayLength, .RayQueryProceedResult, .RayQueryGetIntersection, .RayQueryVertexPositions => {
                if (node.has_ref_a) try fn_plan.markExpr(allocator, node.ref_a);
            },
            .Select, .Math, .ImageSample, .ImageQuery, .CooperativeMultiplyAdd => {
                if (node.has_ref_a) try fn_plan.markExpr(allocator, node.ref_a);
                if (node.has_ref_b) try fn_plan.markExpr(allocator, node.ref_b);
                if (node.has_ref_c) try fn_plan.markExpr(allocator, node.ref_c);
                if (node.has_ref_d) try fn_plan.markExpr(allocator, node.ref_d);
                let k: u32 = 0;
                while (k < node.extra_exprs_len) {
                    const pos: usize = @intCast(node.extra_exprs_start + k);
                    if (pos < extra_pool.len) {
                        try fn_plan.markExpr(allocator, extra_pool[pos]);
                    }
                    k += 1;
                }
            },
        }
    }
}

/// Remap all expression/type/global/constant/override/local/function handles inside `nodes` in place.
pub fn adjustCompactExprNodes(
    nodes: []CompactExprNode,
    extra_pool: []u32,
    expr_map: *const CompactIndexMap,
    local_map: *const CompactIndexMap,
    type_map: *const CompactIndexMap,
    global_map: *const CompactIndexMap,
    const_map: *const CompactIndexMap,
    override_map: *const CompactIndexMap,
    fn_map: *const CompactIndexMap,
) -> usize {
    let adjusted_count: usize = 0;
    let i: usize = 0;
    while (i < nodes.len) {
        let node = &nodes[i];
        if (node.has_type_ref) {
            if (type_map.adjustInPlace(&node.type_ref)) adjusted_count += 1;
        }
        switch (node.kind) {
            .Literal, .FunctionArgument, .SubgroupBallotResult, .ZeroValue, .AtomicResult, .WorkGroupUniformLoadResult, .SubgroupOperationResult => {},
            .Constant => {
                if (node.has_ref_a and const_map.adjustInPlace(&node.ref_a)) adjusted_count += 1;
            },
            .Override => {
                if (node.has_ref_a and override_map.adjustInPlace(&node.ref_a)) adjusted_count += 1;
            },
            .GlobalVariable => {
                if (node.has_ref_a and global_map.adjustInPlace(&node.ref_a)) adjusted_count += 1;
            },
            .LocalVariable => {
                if (node.has_ref_a and local_map.adjustInPlace(&node.ref_a)) adjusted_count += 1;
            },
            .CallResult => {
                if (node.has_ref_a and fn_map.adjustInPlace(&node.ref_a)) adjusted_count += 1;
            },
            .Compose => {
                let k: u32 = 0;
                while (k < node.extra_exprs_len) {
                    const pos: usize = @intCast(node.extra_exprs_start + k);
                    if (pos < extra_pool.len) {
                        if (expr_map.adjustInPlace(&extra_pool[pos])) adjusted_count += 1;
                    }
                    k += 1;
                }
            },
            .Access, .Binary, .ImageLoad, .CooperativeLoad, .AccessIndex, .Splat, .Swizzle, .Load, .Unary, .Derivative, .Relational, .As, .ArrayLength, .RayQueryProceedResult, .RayQueryGetIntersection, .RayQueryVertexPositions, .Select, .Math, .ImageSample, .ImageQuery, .CooperativeMultiplyAdd => {
                if (node.has_ref_a and expr_map.adjustInPlace(&node.ref_a)) adjusted_count += 1;
                if (node.has_ref_b and expr_map.adjustInPlace(&node.ref_b)) adjusted_count += 1;
                if (node.has_ref_c and expr_map.adjustInPlace(&node.ref_c)) adjusted_count += 1;
                if (node.has_ref_d and expr_map.adjustInPlace(&node.ref_d)) adjusted_count += 1;
                let k: u32 = 0;
                while (k < node.extra_exprs_len) {
                    const pos: usize = @intCast(node.extra_exprs_start + k);
                    if (pos < extra_pool.len) {
                        if (expr_map.adjustInPlace(&extra_pool[pos])) adjusted_count += 1;
                    }
                    k += 1;
                }
            },
        }
        i += 1;
    }
    return adjusted_count;
}

// ---------------------------------------------------------------------------
// Type Reachability Closure (`src/compact/types.rs`)
// ---------------------------------------------------------------------------

pub struct CompactTypeDeps {
    pub child_type_start: u32,
    pub child_type_len: u32,
    pub size_override_ref: u32,
    pub has_size_override: bool,
}

/// Compute transitive closure of reachable types and array-size overrides.
pub fn closeTypeReachability(
    allocator: std.mem.Allocator,
    type_deps: []const CompactTypeDeps,
    child_pool: []const u32,
    plan: *ModuleCompactionPlan,
) -> usize! {
    let queue = ManagedVec<u32>.init(allocator);

    let t: usize = 0;
    while (t < type_deps.len) {
        if (plan.types_used.contains(@intCast(t))) {
            try queue.push(@intCast(t));
        }
        t += 1;
    }

    let newly_marked: usize = 0;
    while (queue.items.len > 0) {
        const cur = queue.pop() orelse break;
        const idx: usize = @intCast(cur);
        if (idx >= type_deps.len) continue;
        const dep = type_deps[idx];

        if (dep.has_size_override) {
            * = try plan.markOverride(allocator, dep.size_override_ref);
        }

        let k: u32 = 0;
        while (k < dep.child_type_len) {
            const pos: usize = @intCast(dep.child_type_start + k);
            if (pos < child_pool.len) {
                const child_ty = child_pool[pos];
                if (try plan.markType(allocator, child_ty)) {
                    newly_marked += 1;
                    try queue.push(child_ty);
                }
            }
            k += 1;
        }
    }
    return newly_marked;
}

// ---------------------------------------------------------------------------
// Statement Emit Range Pruning (`src/compact/statements.rs`)
// ---------------------------------------------------------------------------

pub struct CompactEmitRange {
    pub start: u32,
    pub end: u32,

    pub fn isEmpty() -> bool {
        return _.end <= _.start;
    }

    pub fn count() -> u32 {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }
}

/// Split and compact a `Statement::Emit(start..end)` range against `expr_map`,
/// producing contiguous remapped sub-ranges of surviving expressions.
pub fn compactEmitRange(
    allocator: std.mem.Allocator,
    old_start: u32,
    old_end: u32,
    expr_map: *const CompactIndexMap,
    out_ranges: *ManagedVec<CompactEmitRange>,
) -> usize! {
    * = allocator;
    let emitted: usize = 0;
    let cur = old_start;
    let run_active = false;
    let run_start: u32 = 0;
    let run_prev: u32 = 0;

    while (cur < old_end) {
        if (mapped := expr_map.tryAdjust(cur)) {
            if (!run_active) {
                run_active = true;
                run_start = mapped;
                run_prev = mapped;
            } else if (mapped == run_prev + 1) {
                run_prev = mapped;
            } else {
                try out_ranges.push(CompactEmitRange{ start: run_start, end: run_prev + 1 });
                emitted += 1;
                run_start = mapped;
                run_prev = mapped;
            }
        }
        cur += 1;
    }
    if (run_active) {
        try out_ranges.push(CompactEmitRange{ start: run_start, end: run_prev + 1 });
        emitted += 1;
    }
    return emitted;
}

// ---------------------------------------------------------------------------
// Global Expression Compaction (`src/compact/expressions.rs`)
// ---------------------------------------------------------------------------

pub struct GlobalExprCompactor {
    pub exprs_used: CompactBitSet,
    pub worklist: ManagedVec<u32>,

    pub static fn init(allocator: std.mem.Allocator, count: usize) -> GlobalExprCompactor! {
        return GlobalExprCompactor{
            exprs_used: try CompactBitSet.initCapacity(allocator, count),
            worklist: ManagedVec<u32>.init(allocator),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.exprs_used.deinit(allocator);
        _.worklist.deinit();
    }

    pub fn seed(*_, allocator: std.mem.Allocator, expr_idx: u32) -> void! {
        if (try _.exprs_used.insert(allocator, expr_idx)) {
            try _.worklist.push(expr_idx);
        }
    }

    /// Trace global expressions (constants, overrides, compose, zero-value, unary/binary/as/math).
    pub fn trace(
        *_,
        allocator: std.mem.Allocator,
        nodes: []const CompactExprNode,
        extra_pool: []const u32,
        mod_plan: *ModuleCompactionPlan,
    ) -> void! {
        while (_.worklist.items.len > 0) {
            const expr_idx = _.worklist.pop() orelse break;
            * = try mod_plan.markGlobalExpr(allocator, expr_idx);
            const idx: usize = @intCast(expr_idx);
            if (idx >= nodes.len) continue;
            const node = nodes[idx];

            if (node.has_type_ref) {
                * = try mod_plan.markType(allocator, node.type_ref);
            }
            switch (node.kind) {
                .Constant => {
                    if (node.has_ref_a) * = try mod_plan.markConstant(allocator, node.ref_a);
                },
                .Override => {
                    if (node.has_ref_a) * = try mod_plan.markOverride(allocator, node.ref_a);
                },
                .Compose => {
                    let k: u32 = 0;
                    while (k < node.extra_exprs_len) {
                        const pos: usize = @intCast(node.extra_exprs_start + k);
                        if (pos < extra_pool.len) try _.seed(allocator, extra_pool[pos]);
                        k += 1;
                    }
                },
                .Unary, .Binary, .Select, .Access, .AccessIndex, .Splat, .Swizzle, .As, .Math, .Relational => {
                    if (node.has_ref_a) try _.seed(allocator, node.ref_a);
                    if (node.has_ref_b) try _.seed(allocator, node.ref_b);
                    if (node.has_ref_c) try _.seed(allocator, node.ref_c);
                    if (node.has_ref_d) try _.seed(allocator, node.ref_d);
                },
                else => {},
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Function Call-Graph Reachability (`src/compact/functions.rs`)
// ---------------------------------------------------------------------------

pub struct FunctionCallEdge {
    pub caller: u32,
    pub callee: u32,
}

/// Trace all functions reachable from entry-point root calls.
pub fn traceReachableFunctions(
    allocator: std.mem.Allocator,
    root_callees: []const u32,
    edges: []const FunctionCallEdge,
    plan: *ModuleCompactionPlan,
) -> usize! {
    let stack = ManagedVec<u32>.init(allocator);

    let count: usize = 0;
    for (r of root_callees) {
        if (try plan.markFunction(allocator, r)) {
            count += 1;
            try stack.push(r);
        }
    }

    while (stack.items.len > 0) {
        const cur = stack.pop() orelse break;
        for (e of edges) {
            if (e.caller == cur) {
                if (try plan.markFunction(allocator, e.callee)) {
                    count += 1;
                    try stack.push(e.callee);
                }
            }
        }
    }
    return count;
}

/// Verify that a compacted function call graph is acyclic (DAG check for WGSL/SPIR-V).
pub fn verifyCallGraphAcyclic(
    allocator: std.mem.Allocator,
    num_functions: usize,
    edges: []const FunctionCallEdge,
) -> bool! {
    // 0 = unvisited, 1 = visiting, 2 = visited
    let state = try unsafe { allocator.alloc(u8, num_functions) };
    defer { unsafe { allocator.free(state); } }
    @memset(state, 0);

    let stack_node = ManagedVec<u32>.init(allocator);
    let stack_edge = ManagedVec<usize>.init(allocator);

    let start: usize = 0;
    while (start < num_functions) {
        if (state[start] != 0) {
            start += 1;
            continue;
        }
        state[start] = 1;
        try stack_node.push(@intCast(start));
        try stack_edge.push(0);

        while (stack_node.items.len > 0) {
            const top_idx = stack_node.items.len - 1;
            const cur = stack_node.items[top_idx];
            let ei = stack_edge.items[top_idx];

            let pushed = false;
            while (ei < edges.len) {
                const e = edges[ei];
                ei += 1;
                if (e.caller == cur) {
                    const next: usize = @intCast(e.callee);
                    if (next < num_functions) {
                        if (state[next] == 1) {
                            return false;
                        }
                        if (state[next] == 0) {
                            stack_edge.items[top_idx] = ei;
                            state[next] = 1;
                            try stack_node.push(@intCast(next));
                            try stack_edge.push(0);
                            pushed = true;
                            break;
                        }
                    }
                }
            }
            if (!pushed) {
                state[@as(usize, @intCast(cur))] = 2;
                * = stack_node.pop();
                * = stack_edge.pop();
            }
        }
        start += 1;
    }
    return true;
}

/// Compute a topological ordering of functions (callees before callers) for backend emission.
pub fn topologicalSortFunctions(
    allocator: std.mem.Allocator,
    num_functions: usize,
    edges: []const FunctionCallEdge,
    out_order: *ManagedVec<u32>,
) -> bool! {
    let in_degree = try unsafe { allocator.alloc(u32, num_functions) };
    defer { unsafe { allocator.free(in_degree); } }
    @memset(in_degree, 0);

    // Callee must come before caller => edge direction callee -> caller
    for (e of edges) {
        const caller_idx: usize = @intCast(e.caller);
        const callee_idx: usize = @intCast(e.callee);
        if (caller_idx < num_functions and callee_idx < num_functions) {
            in_degree[caller_idx] += 1;
        }
    }

    let queue = ManagedVec<u32>.init(allocator);
    defer queue.deinit();
    let i: usize = 0;
    while (i < num_functions) {
        if (in_degree[i] == 0) {
            try queue.push(@intCast(i));
        }
        i += 1;
    }

    let q_head: usize = 0;
    while (q_head < queue.items.len) {
        const u = queue.items[q_head];
        q_head += 1;
        try out_order.push(u);
        for (e of edges) {
            if (e.callee == u) {
                const caller_idx: usize = @intCast(e.caller);
                if (caller_idx < num_functions and in_degree[caller_idx] > 0) {
                    in_degree[caller_idx] -= 1;
                    if (in_degree[caller_idx] == 0) {
                        try queue.push(e.caller);
                    }
                }
            }
        }
    }
    return out_order.items.len == num_functions;
}
