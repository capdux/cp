// SPIR-V backend ray tracing (ray queries, ray tracing pipelines, hit objects),
// mesh/task shaders, subgroup operations, f16 polyfill, and reclaimable buffers.
// Ported from `naga-31.0.1/src/back/spv/{ray/{mod,query,hit_object,pipeline},mesh_shader,subgroup,f16_polyfill,reclaimable}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Scalar, ScalarKind, VectorSize, TypeInner, BuiltIn, Binding } from "./ir_types.cp";
import { Direction, GatherMode, SubgroupOperation, CollectiveOperation, BallotFindBitOrder, HitObjectQuery } from "./ir_expr.cp";
import { ShaderStage, RayQueryIntersection, MeshOutputTopology } from "./ir_stmt.cp";
import { RayFlag } from "./back_common.cp";
import {
    Word, SpvVersion, ExecutionMode, StorageClass, Decoration, BuiltIn as SpvBuiltIn,
    SelectionControl, LoopControl, MemorySemantics, Scope, GroupOperation,
    RayQueryIntersectionType, RayQueryCommittedIntersectionType, RayQueryCandidateIntersectionType,
    Capability, Op, GLSLstd450, QuadSwapDirection,
    EXT_SPV_KHR_RAY_QUERY, EXT_SPV_KHR_RAY_TRACING, EXT_SPV_KHR_RAY_TRACING_POSITION_FETCH,
    EXT_SPV_EXT_MESH_SHADER, EXT_SPV_NV_SHADER_INVOCATION_REORDER,
} from "./back_spv_defs.cp";
import { Instruction, SpvBlock, SpvFunction, LogicalLayout, WriterFlags, SpvBackError } from "./back_spv_instruction.cp";
import {
    IdGenerator, NumericType, LocalType, SpvCapabilitySet, SpvExtensionSet,
    mapBuiltIn, mapInterpolation, mapSampling, f16BitsToF32Bits, f32BitsToF16Bits,
} from "./back_spv_helpers.cp";
import { Selection, IfSelection } from "./back_spv_selection.cp";

// ═════════════════════════════════════════════════════════════════════════════
// Section 1: Reclaimable Allocations (`reclaimable.rs`)
// ═════════════════════════════════════════════════════════════════════════════

/// Default upper bound (in SPIR-V words) retained across `reclaim()` cycles before shrinking.
pub const DEFAULT_RECLAIM_WORD_THRESHOLD: usize = 65536;

/// Reusable `Word` buffer that retains heap allocations across module translations
/// and frees excess capacity if a previous module caused an unusually large allocation.
/// Mirrors `naga::back::spv::reclaimable::Reclaimable` for `Vec<Word>`.
pub struct ReclaimableWords {
    words: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),
    max_retained_capacity: usize = DEFAULT_RECLAIM_WORD_THRESHOLD,
    peak_len: usize = 0,
    reclaim_count: u64 = 0,

    static fn init(): ReclaimableWords {
        return ReclaimableWords{};
    }

    static fn initWithThreshold(max_retained_capacity: usize): ReclaimableWords {
        return ReclaimableWords{ max_retained_capacity: max_retained_capacity };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.words.deinit();
        _.peak_len = 0;
    }

    fn len(): usize { return _.words.items.len; }
    fn capacity(): usize { return _.words.capacity(); }
    fn isEmpty(): bool { return _.words.items.len == 0; }
    fn slice(): []const Word { return _.words.items; }
    fn sliceMut(*_): []Word { return _.words.items; }

    fn ensureCapacity(*_, allocator: std.mem.Allocator, cap: usize): void! {
        * = allocator;
        if (cap > _.words.len) {
            try _.words.reserve(cap - _.words.len);
        }
    }

    fn push(*_, allocator: std.mem.Allocator, word: Word): void! {
        * = allocator;
        try _.words.push(word);
        if (_.words.items.len > _.peak_len) {
            _.peak_len = _.words.items.len;
        }
    }

    fn appendSlice(*_, allocator: std.mem.Allocator, src: []const Word): void! {
        * = allocator;
        try _.words.appendSlice(src);
        if (_.words.items.len > _.peak_len) {
            _.peak_len = _.words.items.len;
        }
    }

    /// Clears the word buffer while retaining its allocation, unless the capacity
    /// exceeds `max_retained_capacity`, in which case it shrinks to free excess memory.
    fn reclaim(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.reclaim_count += 1;
        if (_.words.capacity() > _.max_retained_capacity) {
            _.words.deinit();
        } else {
            _.words.clearRetainingCapacity();
        }
    }

    /// Reclaims and frees backing memory if capacity exceeds `target_capacity`.
    fn reclaimTo(*_, allocator: std.mem.Allocator, target_capacity: usize) {
        * = allocator;
        _.reclaim_count += 1;
        if (_.words.capacity() > target_capacity) {
            _.words.deinit();
        } else {
            _.words.clearRetainingCapacity();
        }
    }

    /// Resets peak usage statistics without touching the buffer contents.
    fn resetStats(*_) {
        _.peak_len = _.words.items.len;
        _.reclaim_count = 0;
    }
}

/// Reusable key-value entry stored in `ReclaimableWordMap`.
pub struct ReclaimableWordEntry {
    key: Word,
    value: Word,
}

/// Reusable `(Word -> Word)` associative buffer that can be reclaimed between
/// SPIR-V module compilations without leaking stale SSA IDs.
pub struct ReclaimableWordMap {
    entries: ManagedVec<ReclaimableWordEntry> = ManagedVec<ReclaimableWordEntry>.init(std.heap.page_allocator),
    max_retained_capacity: usize = 4096,

    static fn init(): ReclaimableWordMap { return ReclaimableWordMap{}; }
    fn deinit(*_, allocator: std.mem.Allocator) { * = allocator; _.entries.deinit(); }
    fn len(): usize { return _.entries.items.len; }
    fn isEmpty(): bool { return _.entries.items.len == 0; }

    fn get(key: Word): Word? {
        for (entry of _.entries.items) {
            if (entry.key == key) {
                return entry.value;
            }
        }
        return null;
    }

    fn contains(key: Word): bool { return _.get(key) != null; }

    fn put(*_, allocator: std.mem.Allocator, key: Word, value: Word): void! {
        * = allocator;
        for (*entry of _.entries.items) {
            if (entry.key == key) {
                entry.value = value;
                return;
            }
        }
        try _.entries.push(ReclaimableWordEntry{ key: key, value: value });
    }

    fn reclaim(*_, allocator: std.mem.Allocator) {
        * = allocator;
        if (_.entries.capacity() > _.max_retained_capacity) {
            _.entries.deinit();
        } else {
            _.entries.clearRetainingCapacity();
        }
    }
}

/// Reusable staging buffer for SPIR-V binary serialization and scratchpad words.
/// Tracks high-water marks and supports reclaiming all internal buffers in one call.
pub struct ReclaimableBuffer {
    words: ReclaimableWords = ReclaimableWords.init(),
    scratch: ReclaimableWords = ReclaimableWords.initWithThreshold(4096),
    id_map: ReclaimableWordMap = ReclaimableWordMap.init(),

    static fn init(): ReclaimableBuffer { return ReclaimableBuffer{}; }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.words.deinit(allocator);
        _.scratch.deinit(allocator);
        _.id_map.deinit(allocator);
    }

    fn wordCount(): usize { return _.words.len(); }
    fn byteCount(): usize { return _.words.len() * 4; }
    fn slice(): []const Word { return _.words.slice(); }

    fn pushWord(*_, allocator: std.mem.Allocator, word: Word): void! {
        try _.words.push(allocator, word);
    }

    fn pushWords(*_, allocator: std.mem.Allocator, src: []const Word): void! {
        try _.words.appendSlice(allocator, src);
    }

    fn pushInstruction(*_, allocator: std.mem.Allocator, inst: Instruction): void! {
        try inst.toWords(allocator, &_.words.words);
        if (_.words.words.items.len > _.words.peak_len) {
            _.words.peak_len = _.words.words.items.len;
        }
    }

    /// Reclaims all internal staging buffers for the next SPIR-V translation pass.
    fn reclaim(*_, allocator: std.mem.Allocator) {
        _.words.reclaim(allocator);
        _.scratch.reclaim(allocator);
        _.id_map.reclaim(allocator);
    }
}

// ═════════════════════════════════════════════════════════════════════════════
// Section 2: F16 I/O Polyfill & Pack/Unpack (`f16_polyfill.rs`)
// ═════════════════════════════════════════════════════════════════════════════

/// Record mapping a polyfilled `f16` I/O variable to its declared `f32` SPIR-V type.
pub struct F16PolyfillVar {
    var_id: Word,
    f32_type_id: Word,
    f16_type_id: Word,
    vector_size: VectorSize? = null,
}

/// Manages `f16` input/output variable polyfilling when `StorageInputOutput16` is
/// unavailable or disabled.
///
/// Mirrors `naga::back::spv::f16_polyfill::F16IoPolyfill`:
/// 1. Declares `f16` I/O variables as `f32` in SPIR-V.
/// 2. Converts between `f16` and `f32` at runtime using `OpFConvert`.
/// 3. Tracks which I/O variables require conversion and supports `reclaim()`.
pub struct F16Polyfill {
    use_native: bool = false,
    io_vars: ManagedVec<F16PolyfillVar> = ManagedVec<F16PolyfillVar>.init(std.heap.page_allocator),

    static fn init(use_storage_input_output_16: bool): F16Polyfill {
        return F16Polyfill{ use_native: use_storage_input_output_16 };
    }

    fn deinit(*_, allocator: std.mem.Allocator) { * = allocator; _.io_vars.deinit(); }
    fn reclaim(*_) { _.io_vars.clearRetainingCapacity(); }

    /// Returns `true` if `ty_inner` is an `f16` scalar or vector and native
    /// `StorageInputOutput16` is disabled.
    fn needsPolyfill(ty_inner: TypeInner): bool {
        if (_.use_native) { return false; }
        return switch (ty_inner) {
            .Scalar(s) => s.kind == .Float && s.width == 2,
            .Vector { scalar: sc } => sc.kind == .Float && sc.width == 2,
            else => false,
        };
    }

    /// Returns `true` if `sc` is `f16` and native 16-bit I/O is disabled.
    fn needsPolyfillScalar(sc: Scalar): bool {
        return !_.use_native && sc.kind == .Float && sc.width == 2;
    }

    /// Registers an I/O variable whose SPIR-V declaration was widened to `f32`.
    fn registerIoVar(
        *_, allocator: std.mem.Allocator, variable_id: Word,
        f32_type_id: Word, f16_type_id: Word, vector_size: VectorSize?,
    ): void! {
        * = allocator;
        for (*entry of _.io_vars.items) {
            if (entry.var_id == variable_id) {
                entry.f32_type_id = f32_type_id;
                entry.f16_type_id = f16_type_id;
                entry.vector_size = vector_size;
                return;
            }
        }
        try _.io_vars.push(F16PolyfillVar{
            var_id: variable_id, f32_type_id: f32_type_id, f16_type_id: f16_type_id, vector_size: vector_size,
        });
    }

    /// Looks up the widened `f32` SPIR-V type ID for a registered I/O variable.
    fn getF32IoType(variable_id: Word): Word? {
        for (entry of _.io_vars.items) {
            if (entry.var_id == variable_id) { return entry.f32_type_id; }
        }
        return null;
    }

    /// Looks up the original `f16` SPIR-V type ID for a registered I/O variable.
    fn getF16IoType(variable_id: Word): Word? {
        for (entry of _.io_vars.items) {
            if (entry.var_id == variable_id) { return entry.f16_type_id; }
        }
        return null;
    }

    /// Produces the `f32` equivalent `LocalType` for an `f16` scalar or vector type.
    static fn createPolyfillType(ty_inner: TypeInner): LocalType? {
        return switch (ty_inner) {
            .Scalar(s) => if (s.kind == .Float && s.width == 2) .Numeric(.Scalar(Scalar.F32)) else null,
            .Vector { size, scalar: sc } => if (sc.kind == .Float && sc.width == 2) .Numeric(.Vector { size: size, scalar: Scalar.F32 }) else null,
            else => null,
        };
    }

    /// Emits `OpFConvert` converting an `f16` scalar/vector value to `f32`.
    static fn emitF16ToF32Conversion(
        allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
        f16_value_id: Word, f32_type_id: Word,
    ): Word! {
        const converted_id = id_gen.next();
        try block.push(allocator, try Instruction.unary(allocator, .FConvert, f32_type_id, converted_id, f16_value_id));
        return converted_id;
    }

    /// Emits `OpFConvert` converting an `f32` scalar/vector value to `f16`.
    static fn emitF32ToF16Conversion(
        allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
        f32_value_id: Word, f16_type_id: Word,
    ): Word! {
        const converted_id = id_gen.next();
        try block.push(allocator, try Instruction.unary(allocator, .FConvert, f16_type_id, converted_id, f32_value_id));
        return converted_id;
    }
}

/// Pair of unpacked `f32` scalar SPIR-V SSA IDs produced from a packed `u32` half pair.
pub struct UnpackedF16Pair {
    low_f32_id: Word,
    high_f32_id: Word,
}

/// SPIR-V type and extension context for `f16` <-> `f32` `PackHalf2x16` / `UnpackHalf2x16`
/// polyfill emission via `GLSL.std.450`.
pub struct F16PolyfillContext {
    glsl_ext_inst_id: Word,
    u32_type_id: Word,
    f32_type_id: Word,
    vec2_f32_type_id: Word,
    f16_type_id: Word = 0,
    vec2_f16_type_id: Word = 0,
    const_f32_zero_id: Word = 0,

    /// Emits `OpExtInst GLSL.std.450 PackHalf2x16` packing `vec2<f32>` into `u32`.
    fn emitPackHalf2x16(
        allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock, vec2_f32_id: Word,
    ): Word! {
        const result_id = id_gen.next();
        const ops: [1]Word = [vec2_f32_id];
        try block.push(allocator, try Instruction.extInstGlsl(allocator, _.u32_type_id, result_id, _.glsl_ext_inst_id, .PackHalf2x16, &ops));
        return result_id;
    }

    /// Emits `OpExtInst GLSL.std.450 UnpackHalf2x16` unpacking `u32` into `vec2<f32>`.
    fn emitUnpackHalf2x16(
        allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock, packed_u32_id: Word,
    ): Word! {
        const result_id = id_gen.next();
        const ops: [1]Word = [packed_u32_id];
        try block.push(allocator, try Instruction.extInstGlsl(allocator, _.vec2_f32_type_id, result_id, _.glsl_ext_inst_id, .UnpackHalf2x16, &ops));
        return result_id;
    }

    /// Packs two `f32` scalar values into a single `u32` containing two IEEE 754 binary16 lanes.
    fn emitPackF32PairToHalf2x16(
        allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
        low_f32_id: Word, high_f32_id: Word,
    ): Word! {
        const vec_id = id_gen.next();
        const comps: [2]Word = [low_f32_id, high_f32_id];
        try block.push(allocator, try Instruction.compositeConstruct(allocator, _.vec2_f32_type_id, vec_id, &comps));
        return try _.emitPackHalf2x16(allocator, id_gen, block, vec_id);
    }

    /// Packs a single `f32` scalar into the low 16 bits of a `u32` (high half zeroed).
    fn emitPackSingleF32ToHalf(
        allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock, val_f32_id: Word,
    ): Word! {
        return try _.emitPackF32PairToHalf2x16(allocator, id_gen, block, val_f32_id, _.const_f32_zero_id);
    }

    /// Unpacks a `u32` containing two binary16 lanes into two `f32` scalar SSA IDs.
    fn emitUnpackHalf2x16ToPair(
        allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock, packed_u32_id: Word,
    ): UnpackedF16Pair! {
        const vec_id = try _.emitUnpackHalf2x16(allocator, id_gen, block, packed_u32_id);
        const low_id = id_gen.next();
        const high_id = id_gen.next();
        const idx0: [1]Word = [Word(0)];
        const idx1: [1]Word = [Word(1)];
        try block.push(allocator, try Instruction.compositeExtract(allocator, _.f32_type_id, low_id, vec_id, &idx0));
        try block.push(allocator, try Instruction.compositeExtract(allocator, _.f32_type_id, high_id, vec_id, &idx1));
        return UnpackedF16Pair{ low_f32_id: low_id, high_f32_id: high_id };
    }

    /// Host-side IEEE 754 binary32 pair -> packed binary16 `u32` conversion helper.
    static fn packTwoF32ToU32(low: f32, high: f32): u32 {
        const lo_bits: u32 = @bitCast(low);
        const hi_bits: u32 = @bitCast(high);
        return u32(f32BitsToF16Bits(lo_bits)) | (u32(f32BitsToF16Bits(hi_bits)) << 16);
    }

    /// Host-side packed binary16 `u32` -> two `f32` values conversion helper.
    static fn unpackU32ToTwoF32(packed_val: u32): [2]f32 {
        const lo_f: f32 = @bitCast(f16BitsToF32Bits(u16(packed_val & 0xFFFF)));
        const hi_f: f32 = @bitCast(f16BitsToF32Bits(u16((packed_val >> 16) & 0xFFFF)));
        return [lo_f, hi_f];
    }
}

// ═════════════════════════════════════════════════════════════════════════════
// Section 3: Subgroup Operations (`subgroup.rs`)
// ═════════════════════════════════════════════════════════════════════════════

/// SPIR-V type, constant, and version context required for subgroup emission.
pub struct SubgroupTypeContext {
    /// Constant `u32` ID equal to `Scope.Subgroup` (`3`).
    scope_subgroup_id: Word,
    /// `OpTypeBool` ID.
    bool_type_id: Word,
    /// `OpConstantTrue` ID (default predicate for `subgroupBallot(true)`).
    const_true_id: Word,
    /// `OpTypeInt 32 0` (`u32`) ID.
    u32_type_id: Word,
    /// `OpTypeVector u32 4` (`vec4<u32>`) ID for ballot results.
    vec4_u32_type_id: Word,
    /// Constant `u32` IDs for `QuadSwapDirection` (`0 = X`, `1 = Y`, `2 = Diagonal`).
    quad_swap_x_id: Word,
    quad_swap_y_id: Word,
    quad_swap_diag_id: Word,
    /// Target SPIR-V version (controls `Broadcast` vs `Shuffle` lowering).
    spv_version: SpvVersion = SpvVersion.V1_3,
}

/// Maps a Naga `CollectiveOperation` to the SPIR-V `GroupOperation` enum.
pub fn mapCollectiveOp(op: CollectiveOperation): GroupOperation {
    return switch (op) {
        .Reduce => .Reduce,
        .InclusiveScan => .InclusiveScan,
        .ExclusiveScan => .ExclusiveScan,
    };
}

/// Maps a Naga `Direction` to the SPIR-V `QuadSwapDirection` enum.
pub fn mapQuadSwapDirection(dir: Direction): QuadSwapDirection {
    return switch (dir) {
        .X => .Horizontal,
        .Y => .Vertical,
        .Diagonal => .Diagonal,
    };
}

/// Returns the SPIR-V `Capability` required for a given `SubgroupOperation`.
pub fn requiredCapabilityForSubgroupOp(op: SubgroupOperation): Capability {
    return switch (op) {
        .All | .Any => .GroupNonUniformVote,
        .Add | .Mul | .Min | .Max | .And | .Or | .Xor => .GroupNonUniformArithmetic,
    };
}

/// Returns the SPIR-V `Capability` required for a given `GatherMode`.
pub fn requiredCapabilityForGatherMode(mode: GatherMode): Capability {
    return switch (mode) {
        .BroadcastFirst => .GroupNonUniformBallot,
        .Broadcast | .Shuffle | .ShuffleXor => .GroupNonUniformShuffle,
        .ShuffleDown | .ShuffleUp => .GroupNonUniformShuffleRelative,
        .QuadBroadcast | .QuadSwap => .GroupNonUniformQuad,
    };
}

/// Maps `(SubgroupOperation, ScalarKind, is_scalar)` to the corresponding SPIR-V
/// `OpGroupNonUniform*` opcode, or `null` if the combination is invalid.
pub fn mapSubgroupArithmeticOp(op: SubgroupOperation, kind: ScalarKind, is_scalar: bool): Op? {
    let result: Op? = null;
    switch (op) {
        .All => { if (kind == .Bool && is_scalar) { result = .GroupNonUniformAll; } },
        .Any => { if (kind == .Bool && is_scalar) { result = .GroupNonUniformAny; } },
        .Add => { result = switch (kind) { .Sint | .Uint => .GroupNonUniformIAdd, .Float => .GroupNonUniformFAdd, else => null }; },
        .Mul => { result = switch (kind) { .Sint | .Uint => .GroupNonUniformIMul, .Float => .GroupNonUniformFMul, else => null }; },
        .Min => { result = switch (kind) { .Sint => .GroupNonUniformSMin, .Uint => .GroupNonUniformUMin, .Float => .GroupNonUniformFMin, else => null }; },
        .Max => { result = switch (kind) { .Sint => .GroupNonUniformSMax, .Uint => .GroupNonUniformUMax, .Float => .GroupNonUniformFMax, else => null }; },
        .And => { result = switch (kind) { .Sint | .Uint => .GroupNonUniformBitwiseAnd, .Bool => .GroupNonUniformLogicalAnd, else => null }; },
        .Or => { result = switch (kind) { .Sint | .Uint => .GroupNonUniformBitwiseOr, .Bool => .GroupNonUniformLogicalOr, else => null }; },
        .Xor => { result = switch (kind) { .Sint | .Uint => .GroupNonUniformBitwiseXor, .Bool => .GroupNonUniformLogicalXor, else => null }; },
    }
    return result;
}

/// Emits `OpGroupNonUniformElect` and records `Capability.GroupNonUniform`.
pub fn emitSubgroupElect(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext,
): Word! {
    try caps.insert(allocator, .GroupNonUniform);
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.groupNonUniformElect(allocator, ctx.bool_type_id, res_id, ctx.scope_subgroup_id));
    return res_id;
}

/// Emits `OpGroupNonUniformAllEqual` testing if all active subgroup lanes hold equal values.
pub fn emitSubgroupAllEqual(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, value_id: Word,
): Word! {
    try caps.insert(allocator, .GroupNonUniformVote);
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformAllEqual, ctx.bool_type_id, res_id, ctx.scope_subgroup_id, null, value_id, null));
    return res_id;
}

/// Emits `OpGroupNonUniformBallot` (defaults predicate to `true` when `predicate_id == null`).
/// Mirrors `BlockContext::write_subgroup_ballot`.
pub fn emitSubgroupBallot(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, predicate_id: Word?,
): Word! {
    try caps.insert(allocator, .GroupNonUniformBallot);
    const pred = predicate_id orelse ctx.const_true_id;
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.groupNonUniformBallot(allocator, ctx.vec4_u32_type_id, res_id, ctx.scope_subgroup_id, pred));
    return res_id;
}

/// Emits `OpGroupNonUniformInverseBallot` testing whether the current invocation's bit is set.
pub fn emitSubgroupInverseBallot(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, ballot_arg_id: Word,
): Word! {
    try caps.insert(allocator, .GroupNonUniformBallot);
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformInverseBallot, ctx.bool_type_id, res_id, ctx.scope_subgroup_id, null, ballot_arg_id, null));
    return res_id;
}

/// Emits `OpGroupNonUniformBallotFindLSB` or `OpGroupNonUniformBallotFindMSB`.
/// Mirrors `BlockContext::write_subgroup_ballot_find_bit`.
pub fn emitSubgroupBallotFindBit(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, order: BallotFindBitOrder, ballot_arg_id: Word,
): Word! {
    try caps.insert(allocator, .GroupNonUniformBallot);
    const op: Op = switch (order) { .Lsb => .GroupNonUniformBallotFindLSB, .Msb => .GroupNonUniformBallotFindMSB };
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.groupNonUniformOp(allocator, op, ctx.u32_type_id, res_id, ctx.scope_subgroup_id, null, ballot_arg_id, null));
    return res_id;
}

/// Emits `OpGroupNonUniformBallotBitCount` with the requested `CollectiveOperation`.
pub fn emitSubgroupBallotBitCount(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, collective_op: CollectiveOperation, ballot_arg_id: Word,
): Word! {
    try caps.insert(allocator, .GroupNonUniformBallot);
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformBallotBitCount, ctx.u32_type_id, res_id, ctx.scope_subgroup_id, mapCollectiveOp(collective_op), ballot_arg_id, null));
    return res_id;
}

/// Emits `OpGroupNonUniformBallotBitExtract` testing whether bit `bit_index_id` is set.
pub fn emitSubgroupBallotBitExtract(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, ballot_arg_id: Word, bit_index_id: Word,
): Word! {
    try caps.insert(allocator, .GroupNonUniformBallot);
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformBallotBitExtract, ctx.bool_type_id, res_id, ctx.scope_subgroup_id, null, ballot_arg_id, bit_index_id));
    return res_id;
}

/// Emits a subgroup collective arithmetic, logical, or vote operation.
/// Mirrors `BlockContext::write_subgroup_operation`.
pub fn emitSubgroupCollectiveOp(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, op: SubgroupOperation,
    collective_op: CollectiveOperation, scalar_kind: ScalarKind, is_scalar: bool,
    result_type_id: Word, arg_id: Word,
): Word! {
    try caps.insert(allocator, requiredCapabilityForSubgroupOp(op));
    const spv_op = mapSubgroupArithmeticOp(op, scalar_kind, is_scalar) orelse return SpvBackError.InvalidStatement;
    const group_op: GroupOperation? = switch (op) { .All | .Any => null, else => mapCollectiveOp(collective_op) };
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.groupNonUniformOp(allocator, spv_op, result_type_id, res_id, ctx.scope_subgroup_id, group_op, arg_id, null));
    return res_id;
}

/// Emits a subgroup broadcast from lane `lane_id` (or `BroadcastFirst` when `lane_id == null`).
/// Uses `OpGroupNonUniformShuffle` for dynamic-uniform indices pre-SPIR-V 1.5, matching upstream Naga.
pub fn emitSubgroupBroadcast(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, result_type_id: Word,
    value_id: Word, lane_id: Word?, is_constant_lane: bool,
): Word! {
    const res_id = id_gen.next();
    if (id := lane_id) {
        if (is_constant_lane || ctx.spv_version.atLeast(1, 5)) {
            try caps.insert(allocator, .GroupNonUniformBallot);
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformBroadcast, result_type_id, res_id, ctx.scope_subgroup_id, null, value_id, id));
        } else {
            // Use shuffle so the index can be dynamically uniform on Vulkan 1.1 / SPIR-V < 1.5.
            try caps.insert(allocator, .GroupNonUniformShuffle);
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformShuffle, result_type_id, res_id, ctx.scope_subgroup_id, null, value_id, id));
        }
    } else {
        try caps.insert(allocator, .GroupNonUniformBallot);
        try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformBroadcastFirst, result_type_id, res_id, ctx.scope_subgroup_id, null, value_id, null));
    }
    return res_id;
}

/// Emits a subgroup gather operation (`BroadcastFirst`, `Broadcast`, `Shuffle*`, `QuadBroadcast`, `QuadSwap`).
/// Mirrors `BlockContext::write_subgroup_gather`.
pub fn emitSubgroupGather(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet,
    block: *SpvBlock, ctx: SubgroupTypeContext, mode: GatherMode,
    result_type_id: Word, arg_id: Word, index_id: Word?,
): Word! {
    try caps.insert(allocator, requiredCapabilityForGatherMode(mode));
    const res_id = id_gen.next();
    switch (mode) {
        .BroadcastFirst => {
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformBroadcastFirst, result_type_id, res_id, ctx.scope_subgroup_id, null, arg_id, null));
        },
        .Broadcast => {
            const lane = index_id orelse return SpvBackError.InvalidStatement;
            // Use shuffle to allow dynamically uniform indices on Vulkan 1.1.
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformShuffle, result_type_id, res_id, ctx.scope_subgroup_id, null, arg_id, lane));
        },
        .Shuffle => {
            const lane = index_id orelse return SpvBackError.InvalidStatement;
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformShuffle, result_type_id, res_id, ctx.scope_subgroup_id, null, arg_id, lane));
        },
        .ShuffleDown => {
            const delta = index_id orelse return SpvBackError.InvalidStatement;
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformShuffleDown, result_type_id, res_id, ctx.scope_subgroup_id, null, arg_id, delta));
        },
        .ShuffleUp => {
            const delta = index_id orelse return SpvBackError.InvalidStatement;
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformShuffleUp, result_type_id, res_id, ctx.scope_subgroup_id, null, arg_id, delta));
        },
        .ShuffleXor => {
            const mask = index_id orelse return SpvBackError.InvalidStatement;
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformShuffleXor, result_type_id, res_id, ctx.scope_subgroup_id, null, arg_id, mask));
        },
        .QuadBroadcast => {
            const lane = index_id orelse return SpvBackError.InvalidStatement;
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformQuadBroadcast, result_type_id, res_id, ctx.scope_subgroup_id, null, arg_id, lane));
        },
        .QuadSwap(dir) => {
            const dir_const_id: Word = switch (dir) { .X => ctx.quad_swap_x_id, .Y => ctx.quad_swap_y_id, .Diagonal => ctx.quad_swap_diag_id };
            try block.push(allocator, try Instruction.groupNonUniformOp(allocator, .GroupNonUniformQuadSwap, result_type_id, res_id, ctx.scope_subgroup_id, null, arg_id, dir_const_id));
        },
    }
    return res_id;
}

// ═════════════════════════════════════════════════════════════════════════════
// Section 4: Shared Ray Tracing Helpers (`ray/mod.rs`)
// ═════════════════════════════════════════════════════════════════════════════

/// Runtime state bitflags tracked per `RayQuery` local variable to prevent
/// undefined behavior on out-of-order ray query calls.
/// Mirrors `naga::back::RayQueryPoint`.
pub struct RayQueryPoint {
    bits: u32 = 0,

    pub const NONE: RayQueryPoint = RayQueryPoint{ bits: 0 };
    pub const INITIALIZED: RayQueryPoint = RayQueryPoint{ bits: 1 << 0 };
    pub const PROCEED: RayQueryPoint = RayQueryPoint{ bits: 1 << 1 };
    pub const FINISHED_TRAVERSAL: RayQueryPoint = RayQueryPoint{ bits: 1 << 2 };

    fn contains(other: RayQueryPoint): bool { return (_.bits & other.bits) == other.bits; }
    fn unionWith(other: RayQueryPoint): RayQueryPoint { return RayQueryPoint{ bits: _.bits | other.bits }; }
    fn without(other: RayQueryPoint): RayQueryPoint { return RayQueryPoint{ bits: _.bits & ~other.bits }; }
}

/// Extracted fields of a Naga `RayDesc` struct plus an optional validation predicate ID.
/// Mirrors `naga::back::spv::ray::ExtractedRayDesc`.
pub struct ExtractedRayDesc {
    ray_flags_id: Word,
    cull_mask_id: Word,
    tmin_id: Word,
    tmax_id: Word,
    ray_origin_id: Word,
    ray_dir_id: Word,
    valid_id: Word? = null,
}

/// Constant IDs for ray query bitflag masks and state tracker bits.
pub struct RayFlagConstants {
    skip_triangles_id: Word = 0,
    skip_aabbs_id: Word = 0,
    cull_back_facing_id: Word = 0,
    cull_front_facing_id: Word = 0,
    force_opaque_id: Word = 0,
    force_no_opaque_id: Word = 0,
    cull_opaque_id: Word = 0,
    cull_no_opaque_id: Word = 0,
    rq_initialized_id: Word = 0,
    rq_proceed_id: Word = 0,
    rq_finished_id: Word = 0,
    rq_proceed_finished_id: Word = 0,
}

/// Pre-resolved SPIR-V type and constant IDs used by ray query, ray pipeline,
/// and hit object emission helpers.
pub struct RayQueryTypeContext {
    void_type_id: Word = 0,
    bool_type_id: Word = 0,
    bool_ptr_fn_type_id: Word = 0,
    vec3_bool_type_id: Word = 0,
    u32_type_id: Word = 0,
    u32_ptr_fn_type_id: Word = 0,
    f32_type_id: Word = 0,
    f32_ptr_fn_type_id: Word = 0,
    vec2_f32_type_id: Word = 0,
    vec2_f32_ptr_fn_type_id: Word = 0,
    vec3_f32_type_id: Word = 0,
    mat4x3_f32_type_id: Word = 0,
    mat4x3_f32_ptr_fn_type_id: Word = 0,
    accel_type_id: Word = 0,
    ray_query_type_id: Word = 0,
    ray_query_ptr_fn_type_id: Word = 0,
    ray_desc_type_id: Word = 0,
    ray_intersection_type_id: Word = 0,
    ray_intersection_ptr_fn_type_id: Word = 0,
    ray_vertex_return_type_id: Word = 0,

    const_bool_false_id: Word = 0,
    const_bool_true_id: Word = 0,
    const_f32_zero_id: Word = 0,
    const_u32_0: Word = 0,
    const_u32_1: Word = 0,
    const_u32_2: Word = 0,
    const_u32_3: Word = 0,
    const_u32_4: Word = 0,
    const_u32_5: Word = 0,
    const_u32_6: Word = 0,
    const_u32_7: Word = 0,
    const_u32_8: Word = 0,
    const_u32_9: Word = 0,
    const_u32_10: Word = 0,

    const_committed_id: Word = 0,
    const_candidate_id: Word = 0,
    const_cand_tri_id: Word = 0,
    const_ir_none_id: Word = 0,
    const_ir_tri_id: Word = 0,
    const_ir_gen_id: Word = 0,
    const_ir_aabb_id: Word = 0,
    const_null_intersection_id: Word = 0,
    const_null_vertex_return_id: Word = 0,
    const_hit_kind_front_tri_id: Word = 0,

    flag_consts: RayFlagConstants = RayFlagConstants{},
    validate_ray_desc: bool = true,
}

/// Emits `(flags_id & mask_const_id) != 0` returning a scalar `bool` SSA ID.
/// Mirrors `write_ray_flags_contains_flags`.
pub fn emitRayFlagsContains(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
    ctx: RayQueryTypeContext, flags_id: Word, mask_const_id: Word,
): Word! {
    const and_id = id_gen.next();
    try block.push(allocator, try Instruction.binary(allocator, .BitwiseAnd, ctx.u32_type_id, and_id, flags_id, mask_const_id));
    const neq_id = id_gen.next();
    try block.push(allocator, try Instruction.binary(allocator, .INotEqual, ctx.bool_type_id, neq_id, and_id, ctx.const_u32_0));
    return neq_id;
}

/// Emits `OpLogicalAnd` of two scalar booleans.
pub fn emitLogicalAnd(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
    bool_type_id: Word, lhs_id: Word, rhs_id: Word,
): Word! {
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.binary(allocator, .LogicalAnd, bool_type_id, res_id, lhs_id, rhs_id));
    return res_id;
}

/// Folds a non-empty slice of boolean SSA IDs with `OpLogicalAnd`.
/// Mirrors `Writer::write_reduce_and`.
pub fn emitReduceAnd(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
    bool_type_id: Word, bools: []const Word,
): Word! {
    if (bools.len == 0) { return SpvBackError.InvalidExpression; }
    let acc = bools[0];
    let i: usize = 1;
    while (i < bools.len) {
        acc = try emitLogicalAnd(allocator, id_gen, block, bool_type_id, acc, bools[i]);
        i += 1;
    }
    return acc;
}

/// Emits SPIR-V checking that strictly fewer than two booleans in `bools` are true.
/// Mirrors `write_less_than_2_true` in `ray/mod.rs`.
pub fn emitLessThanTwoTrue(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
    bool_type_id: Word, bools: []const Word,
): Word! {
    if (bools.len < 2) { return SpvBackError.InvalidExpression; }
    let any_pair_true: Word = Word(0);
    let i: usize = 0;
    while (i < bools.len) {
        let j: usize = i + 1;
        while (j < bools.len) {
            const pair_id = try emitLogicalAnd(allocator, id_gen, block, bool_type_id, bools[i], bools[j]);
            if (any_pair_true == 0) {
                any_pair_true = pair_id;
            } else {
                const or_id = id_gen.next();
                try block.push(allocator, try Instruction.binary(allocator, .LogicalOr, bool_type_id, or_id, any_pair_true, pair_id));
                any_pair_true = or_id;
            }
            j += 1;
        }
        i += 1;
    }
    const less_than_two_id = id_gen.next();
    try block.push(allocator, try Instruction.unary(allocator, .LogicalNot, bool_type_id, less_than_two_id, any_pair_true));
    return less_than_two_id;
}

/// Emits SPIR-V checking that all 3 components of a `vec3<f32>` are finite (neither NaN nor Inf).
pub fn emitVec3IsFinite(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
    ctx: RayQueryTypeContext, vec3_id: Word,
): Word! {
    const inf_vec_id = id_gen.next();
    try block.push(allocator, try Instruction.unary(allocator, .IsInf, ctx.vec3_bool_type_id, inf_vec_id, vec3_id));
    const any_inf_id = id_gen.next();
    try block.push(allocator, try Instruction.unary(allocator, .Any, ctx.bool_type_id, any_inf_id, inf_vec_id));

    const nan_vec_id = id_gen.next();
    try block.push(allocator, try Instruction.unary(allocator, .IsNan, ctx.vec3_bool_type_id, nan_vec_id, vec3_id));
    const any_nan_id = id_gen.next();
    try block.push(allocator, try Instruction.unary(allocator, .Any, ctx.bool_type_id, any_nan_id, nan_vec_id));

    const not_finite_id = id_gen.next();
    try block.push(allocator, try Instruction.binary(allocator, .LogicalOr, ctx.bool_type_id, not_finite_id, any_nan_id, any_inf_id));
    const all_finite_id = id_gen.next();
    try block.push(allocator, try Instruction.unary(allocator, .LogicalNot, ctx.bool_type_id, all_finite_id, not_finite_id));
    return all_finite_id;
}

/// Extracts all 6 fields of a Naga `RayDesc` struct and optionally emits all 7
/// Vulkan RuntimeSpirv VUID validation checks.
/// Mirrors `Writer::write_extract_ray_desc`.
pub fn emitExtractRayDesc(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
    ctx: RayQueryTypeContext, desc_id: Word, validate: bool,
): ExtractedRayDesc! {
    const idx0: [1]Word = [Word(0)];
    const idx1: [1]Word = [Word(1)];
    const idx2: [1]Word = [Word(2)];
    const idx3: [1]Word = [Word(3)];
    const idx4: [1]Word = [Word(4)];
    const idx5: [1]Word = [Word(5)];

    const ray_flags_id = id_gen.next();
    try block.push(allocator, try Instruction.compositeExtract(allocator, ctx.u32_type_id, ray_flags_id, desc_id, &idx0));
    const cull_mask_id = id_gen.next();
    try block.push(allocator, try Instruction.compositeExtract(allocator, ctx.u32_type_id, cull_mask_id, desc_id, &idx1));
    const tmin_id = id_gen.next();
    try block.push(allocator, try Instruction.compositeExtract(allocator, ctx.f32_type_id, tmin_id, desc_id, &idx2));
    const tmax_id = id_gen.next();
    try block.push(allocator, try Instruction.compositeExtract(allocator, ctx.f32_type_id, tmax_id, desc_id, &idx3));
    const ray_origin_id = id_gen.next();
    try block.push(allocator, try Instruction.compositeExtract(allocator, ctx.vec3_f32_type_id, ray_origin_id, desc_id, &idx4));
    const ray_dir_id = id_gen.next();
    try block.push(allocator, try Instruction.compositeExtract(allocator, ctx.vec3_f32_type_id, ray_dir_id, desc_id, &idx5));

    let valid_id: Word? = null;
    if (validate) {
        // VUID-06350 & VUID-06351: tmin <= tmax (ordered, so neither is NaN).
        const tmin_le_tmax_id = id_gen.next();
        try block.push(allocator, try Instruction.binary(allocator, .FOrdLessThanEqual, ctx.bool_type_id, tmin_le_tmax_id, tmin_id, tmax_id));

        // VUID-06349: tmin >= 0.0 (implies tmax >= 0.0 as well).
        const tmin_ge_zero_id = id_gen.next();
        try block.push(allocator, try Instruction.binary(allocator, .FOrdGreaterThanEqual, ctx.bool_type_id, tmin_ge_zero_id, tmin_id, ctx.const_f32_zero_id));

        // VUID-06348: ray origin and direction must be finite.
        const origin_finite_id = try emitVec3IsFinite(allocator, id_gen, block, ctx, ray_origin_id);
        const dir_finite_id = try emitVec3IsFinite(allocator, id_gen, block, ctx, ray_dir_id);

        // VUID-06889: at most one of SKIP_TRIANGLES and SKIP_AABBS.
        const has_skip_tri = try emitRayFlagsContains(allocator, id_gen, block, ctx, ray_flags_id, ctx.flag_consts.skip_triangles_id);
        const has_skip_aabb = try emitRayFlagsContains(allocator, id_gen, block, ctx, ray_flags_id, ctx.flag_consts.skip_aabbs_id);
        const skip_pair: [2]Word = [has_skip_tri, has_skip_aabb];
        const valid_skip_pair = try emitLessThanTwoTrue(allocator, id_gen, block, ctx.bool_type_id, &skip_pair);

        // VUID-06890: at most one of SKIP_TRIANGLES, CULL_BACK_FACING, CULL_FRONT_FACING.
        const has_cull_back = try emitRayFlagsContains(allocator, id_gen, block, ctx, ray_flags_id, ctx.flag_consts.cull_back_facing_id);
        const has_cull_front = try emitRayFlagsContains(allocator, id_gen, block, ctx, ray_flags_id, ctx.flag_consts.cull_front_facing_id);
        const cull_triple: [3]Word = [has_skip_tri, has_cull_back, has_cull_front];
        const valid_cull_triple = try emitLessThanTwoTrue(allocator, id_gen, block, ctx.bool_type_id, &cull_triple);

        // VUID-06891: at most one of FORCE_OPAQUE, FORCE_NO_OPAQUE, CULL_OPAQUE, CULL_NO_OPAQUE.
        const has_force_opaque = try emitRayFlagsContains(allocator, id_gen, block, ctx, ray_flags_id, ctx.flag_consts.force_opaque_id);
        const has_force_no_opaque = try emitRayFlagsContains(allocator, id_gen, block, ctx, ray_flags_id, ctx.flag_consts.force_no_opaque_id);
        const has_cull_opaque = try emitRayFlagsContains(allocator, id_gen, block, ctx, ray_flags_id, ctx.flag_consts.cull_opaque_id);
        const has_cull_no_opaque = try emitRayFlagsContains(allocator, id_gen, block, ctx, ray_flags_id, ctx.flag_consts.cull_no_opaque_id);
        const opaque_quad: [4]Word = [has_force_opaque, has_force_no_opaque, has_cull_opaque, has_cull_no_opaque];
        const valid_opaque_quad = try emitLessThanTwoTrue(allocator, id_gen, block, ctx.bool_type_id, &opaque_quad);

        const all_checks: [7]Word = [
            tmin_le_tmax_id, tmin_ge_zero_id, origin_finite_id, dir_finite_id,
            valid_skip_pair, valid_cull_triple, valid_opaque_quad,
        ];
        valid_id = try emitReduceAnd(allocator, id_gen, block, ctx.bool_type_id, &all_checks);
    }

    return ExtractedRayDesc{
        ray_flags_id: ray_flags_id, cull_mask_id: cull_mask_id, tmin_id: tmin_id,
        tmax_id: tmax_id, ray_origin_id: ray_origin_id, ray_dir_id: ray_dir_id, valid_id: valid_id,
    };
}

// ═════════════════════════════════════════════════════════════════════════════
// Section 5: Ray Query Tracker & Operations (`ray/query.rs`)
// ═════════════════════════════════════════════════════════════════════════════

/// Per-local-variable tracking state for a SPIR-V `OpTypeRayQueryKHR` variable.
pub struct RayQueryVarTrack {
    /// SPIR-V `OpVariable` ID of the `RayQuery` itself.
    query_var_id: Word,
    /// SPIR-V `OpVariable` ID of the `u32` `RayQueryPoint` state tracker.
    state_tracker_var_id: Word,
    /// SPIR-V `OpVariable` ID of the `f32` `t_max` tracker (for `GenerateIntersection`).
    t_max_tracker_var_id: Word,
}

/// Tracks active ray query local variables and cached SPIR-V ray query helper function IDs.
pub struct RayQueryTracker {
    queries: ManagedVec<RayQueryVarTrack> = ManagedVec<RayQueryVarTrack>.init(std.heap.page_allocator),
    initialize_fn_id: Word? = null,
    proceed_fn_id: Word? = null,
    terminate_fn_id: Word? = null,
    generate_intersection_fn_id: Word? = null,
    confirm_intersection_fn_id: Word? = null,
    get_committed_fn_id: Word? = null,
    get_candidate_fn_id: Word? = null,
    get_committed_vertices_fn_id: Word? = null,
    get_candidate_vertices_fn_id: Word? = null,

    static fn init(): RayQueryTracker { return RayQueryTracker{}; }
    fn deinit(*_, allocator: std.mem.Allocator) { * = allocator; _.queries.deinit(); }

    fn reclaim(*_) {
        _.queries.clearRetainingCapacity();
        _.initialize_fn_id = null;
        _.proceed_fn_id = null;
        _.terminate_fn_id = null;
        _.generate_intersection_fn_id = null;
        _.confirm_intersection_fn_id = null;
        _.get_committed_fn_id = null;
        _.get_candidate_fn_id = null;
        _.get_committed_vertices_fn_id = null;
        _.get_candidate_vertices_fn_id = null;
    }

    fn registerQuery(
        *_, allocator: std.mem.Allocator, query_var_id: Word,
        state_tracker_var_id: Word, t_max_tracker_var_id: Word,
    ): void! {
        * = allocator;
        for (*q of _.queries.items) {
            if (q.query_var_id == query_var_id) {
                q.state_tracker_var_id = state_tracker_var_id;
                q.t_max_tracker_var_id = t_max_tracker_var_id;
                return;
            }
        }
        try _.queries.push(RayQueryVarTrack{
            query_var_id: query_var_id, state_tracker_var_id: state_tracker_var_id, t_max_tracker_var_id: t_max_tracker_var_id,
        });
    }

    fn findQuery(query_var_id: Word): RayQueryVarTrack? {
        for (q of _.queries.items) {
            if (q.query_var_id == query_var_id) { return q; }
        }
        return null;
    }

    /// Allocates the two function-scope tracker variables (`u32` state + `f32` `t_max`)
    /// in `func.variables` and registers them for `query_var_id`.
    fn declareTrackerVars(
        *_, allocator: std.mem.Allocator, id_gen: *IdGenerator,
        func: *SpvFunction, ctx: RayQueryTypeContext, query_var_id: Word,
    ): RayQueryVarTrack! {
        const state_var_id = id_gen.next();
        const t_max_var_id = id_gen.next();
        try func.variables.push(try Instruction.variable(allocator, ctx.u32_ptr_fn_type_id, state_var_id, .Function, ctx.const_u32_0));
        try func.variables.push(try Instruction.variable(allocator, ctx.f32_ptr_fn_type_id, t_max_var_id, .Function, ctx.const_f32_zero_id));
        try _.registerQuery(allocator, query_var_id, state_var_id, t_max_var_id);
        return RayQueryVarTrack{
            query_var_id: query_var_id, state_tracker_var_id: state_var_id, t_max_tracker_var_id: t_max_var_id,
        };
    }
}

/// Registers SPIR-V capabilities and extensions required for ray queries.
pub fn requireRayQueryCapabilities(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet, need_position_fetch: bool,
): void! {
    try caps.insert(allocator, .RayQueryKHR);
    try exts.insert(allocator, EXT_SPV_KHR_RAY_QUERY);
    if (need_position_fetch) {
        try caps.insert(allocator, .RayQueryPositionFetchKHR);
        try exts.insert(allocator, EXT_SPV_KHR_RAY_TRACING_POSITION_FETCH);
    }
}

/// Helper to store a value into a member field of a function-local struct variable.
fn emitStoreStructField(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
    struct_var_id: Word, field_ptr_type_id: Word, field_index_const_id: Word, value_id: Word,
): void! {
    const ptr_id = id_gen.next();
    const indices: [1]Word = [field_index_const_id];
    try block.push(allocator, try Instruction.accessChain(allocator, field_ptr_type_id, ptr_id, struct_var_id, &indices));
    try block.push(allocator, try Instruction.store(allocator, ptr_id, value_id, null));
}

/// Helper checking `required_flag_id` is set and `FINISHED_TRAVERSAL` matches `expect_finished`.
fn emitCheckTrackerState(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, block: *SpvBlock,
    ctx: RayQueryTypeContext, track: RayQueryVarTrack, required_flag_id: Word, expect_finished: bool,
): Word! {
    const loaded_state_id = id_gen.next();
    try block.push(allocator, try Instruction.load(allocator, ctx.u32_type_id, loaded_state_id, track.state_tracker_var_id, null));
    const has_req_id = try emitRayFlagsContains(allocator, id_gen, block, ctx, loaded_state_id, required_flag_id);
    const is_finished_id = try emitRayFlagsContains(allocator, id_gen, block, ctx, loaded_state_id, ctx.flag_consts.rq_finished_id);
    let fin_ok_id = is_finished_id;
    if (!expect_finished) {
        const not_fin_id = id_gen.next();
        try block.push(allocator, try Instruction.unary(allocator, .LogicalNot, ctx.bool_type_id, not_fin_id, is_finished_id));
        fin_ok_id = not_fin_id;
    }
    return try emitLogicalAnd(allocator, id_gen, block, ctx.bool_type_id, has_req_id, fin_ok_id);
}

/// Helper emitting the unguarded `OpRayQueryInitializeKHR` + state/tmax tracker updates.
fn emitRayQueryInitBody(
    allocator: std.mem.Allocator, block: *SpvBlock, ctx: RayQueryTypeContext,
    track: RayQueryVarTrack, accel_id: Word, ext: ExtractedRayDesc,
): void! {
    try block.push(allocator, try Instruction.rayQueryInitialize(
        allocator, track.query_var_id, accel_id, ext.ray_flags_id, ext.cull_mask_id,
        ext.ray_origin_id, ext.tmin_id, ext.ray_dir_id, ext.tmax_id,
    ));
    try block.push(allocator, try Instruction.store(allocator, track.state_tracker_var_id, ctx.flag_consts.rq_initialized_id, null));
    try block.push(allocator, try Instruction.store(allocator, track.t_max_tracker_var_id, ext.tmax_id, null));
}

/// Emits `OpRayQueryInitializeKHR` guarded by `RayDesc` validation and updates
/// the query's state and `t_max` trackers.
/// Mirrors `Writer::write_ray_query_initialize`.
pub fn emitRayQueryInitialize(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: RayQueryTypeContext,
    track: RayQueryVarTrack, accel_id: Word, desc_id: Word,
): void! {
    try requireRayQueryCapabilities(allocator, caps, exts, false);
    const ext = try emitExtractRayDesc(allocator, id_gen, current_block, ctx, desc_id, ctx.validate_ray_desc);

    if (valid_id := ext.valid_id) {
        const if_sel = try IfSelection.begin(allocator, id_gen, func, current_block, valid_id, true);
        try emitRayQueryInitBody(allocator, current_block, ctx, track, accel_id, ext);
        try if_sel.enterReject(allocator, func, current_block);
        try current_block.push(allocator, try Instruction.store(allocator, track.state_tracker_var_id, ctx.const_u32_0, null));
        try if_sel.finish(allocator, func, current_block);
    } else {
        try emitRayQueryInitBody(allocator, current_block, ctx, track, accel_id, ext);
    }
}

/// Emits `OpRayQueryProceedKHR` guarded by `(INITIALIZED && !FINISHED_TRAVERSAL)`,
/// updates the state tracker to `PROCEED` (if true) or `PROCEED | FINISHED_TRAVERSAL`
/// (if false), and returns a merged `bool` SSA ID via `OpPhi`.
/// Mirrors `Writer::write_ray_query_proceed`.
pub fn emitRayQueryProceed(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack,
): Word! {
    try requireRayQueryCapabilities(allocator, caps, exts, false);
    const can_proceed_id = try emitCheckTrackerState(allocator, id_gen, current_block, ctx, track, ctx.flag_consts.rq_initialized_id, false);

    let sel = Selection.init();
    defer sel.deinit(allocator);
    try sel.ifTrue(allocator, id_gen, func, current_block, can_proceed_id, ctx.const_bool_false_id);

    const proceeded_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryProceed(allocator, ctx.bool_type_id, proceeded_id, track.query_var_id));
    const next_state_id = id_gen.next();
    try current_block.push(allocator, try Instruction.select(allocator, ctx.u32_type_id, next_state_id, proceeded_id, ctx.flag_consts.rq_proceed_id, ctx.flag_consts.rq_proceed_finished_id));
    try current_block.push(allocator, try Instruction.store(allocator, track.state_tracker_var_id, next_state_id, null));

    return try sel.finishWithValue(allocator, id_gen, func, current_block, ctx.bool_type_id, proceeded_id);
}

/// Emits `OpRayQueryTerminateKHR` guarded by `(PROCEED && !FINISHED_TRAVERSAL)`
/// and marks the state tracker as `FINISHED_TRAVERSAL`.
/// Mirrors `Writer::write_ray_query_terminate`.
pub fn emitRayQueryTerminate(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack,
): void! {
    try requireRayQueryCapabilities(allocator, caps, exts, false);
    const valid_id = try emitCheckTrackerState(allocator, id_gen, current_block, ctx, track, ctx.flag_consts.rq_proceed_id, false);

    const if_sel = try IfSelection.begin(allocator, id_gen, func, current_block, valid_id, false);
    try current_block.push(allocator, try Instruction.rayQueryTerminate(allocator, track.query_var_id));
    try current_block.push(allocator, try Instruction.store(allocator, track.state_tracker_var_id, ctx.flag_consts.rq_finished_id, null));
    try if_sel.enterReject(allocator, func, current_block);
}

/// Emits `OpRayQueryGenerateIntersectionKHR` guarded by `(PROCEED && !FINISHED_TRAVERSAL)`,
/// candidate intersection being `Aabb`, and `ray_tmin <= hit_t <= tracked_tmax`.
/// Updates `t_max_tracker_var_id` on success.
/// Mirrors `Writer::write_ray_query_generate_intersection`.
pub fn emitRayQueryGenerateIntersection(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack, hit_t_id: Word,
): void! {
    try requireRayQueryCapabilities(allocator, caps, exts, false);
    const state_ok_id = try emitCheckTrackerState(allocator, id_gen, current_block, ctx, track, ctx.flag_consts.rq_proceed_id, false);

    const outer_if = try IfSelection.begin(allocator, id_gen, func, current_block, state_ok_id, false);

    // Candidate intersection must be AABB (i.e. != CandidateTriangle).
    const cand_kind_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionTypeKHR, ctx.u32_type_id, cand_kind_id, track.query_var_id, ctx.const_candidate_id));
    const is_aabb_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .INotEqual, ctx.bool_type_id, is_aabb_id, cand_kind_id, ctx.const_cand_tri_id));

    // Check tmin <= hit_t <= tracked_tmax (ordered, rejecting NaN).
    const tmin_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .RayQueryGetRayTMinKHR, ctx.f32_type_id, tmin_id, track.query_var_id));
    const tracked_tmax_id = id_gen.next();
    try current_block.push(allocator, try Instruction.load(allocator, ctx.f32_type_id, tracked_tmax_id, track.t_max_tracker_var_id, null));
    const ge_tmin_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .FOrdGreaterThanEqual, ctx.bool_type_id, ge_tmin_id, hit_t_id, tmin_id));
    const le_tmax_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .FOrdLessThanEqual, ctx.bool_type_id, le_tmax_id, hit_t_id, tracked_tmax_id));

    const gen_checks: [3]Word = [is_aabb_id, ge_tmin_id, le_tmax_id];
    const can_generate_id = try emitReduceAnd(allocator, id_gen, current_block, ctx.bool_type_id, &gen_checks);

    const inner_if = try IfSelection.begin(allocator, id_gen, func, current_block, can_generate_id, false);
    try current_block.push(allocator, try Instruction.rayQueryGenerateIntersection(allocator, track.query_var_id, hit_t_id));
    try current_block.push(allocator, try Instruction.store(allocator, track.t_max_tracker_var_id, hit_t_id, null));
    try inner_if.enterReject(allocator, func, current_block);
    try outer_if.enterReject(allocator, func, current_block);
}

/// Emits `OpRayQueryConfirmIntersectionKHR` guarded by `(PROCEED && !FINISHED_TRAVERSAL)`
/// and candidate intersection type being a triangle.
/// Mirrors `Writer::write_ray_query_confirm_intersection`.
pub fn emitRayQueryConfirmIntersection(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack,
): void! {
    try requireRayQueryCapabilities(allocator, caps, exts, false);
    const state_ok_id = try emitCheckTrackerState(allocator, id_gen, current_block, ctx, track, ctx.flag_consts.rq_proceed_id, false);

    const outer_if = try IfSelection.begin(allocator, id_gen, func, current_block, state_ok_id, false);
    const cand_kind_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionTypeKHR, ctx.u32_type_id, cand_kind_id, track.query_var_id, ctx.const_candidate_id));
    const is_tri_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .IEqual, ctx.bool_type_id, is_tri_id, cand_kind_id, ctx.const_cand_tri_id));

    const inner_if = try IfSelection.begin(allocator, id_gen, func, current_block, is_tri_id, false);
    try current_block.push(allocator, try Instruction.rayQueryConfirmIntersection(allocator, track.query_var_id));
    try inner_if.enterReject(allocator, func, current_block);
    try outer_if.enterReject(allocator, func, current_block);
}

/// Emits committed or candidate `RayIntersection` population from a `RayQuery`.
/// Returns the loaded `RayIntersection` struct SSA ID (zero-initialized when invalid).
/// Mirrors `Writer::write_ray_query_get_intersection_function`.
pub fn emitRayQueryGetIntersection(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack, is_committed: bool,
): Word! {
    try requireRayQueryCapabilities(allocator, caps, exts, false);

    const out_var_id = id_gen.next();
    try func.variables.push(try Instruction.variable(allocator, ctx.ray_intersection_ptr_fn_type_id, out_var_id, .Function, ctx.const_null_intersection_id));
    try current_block.push(allocator, try Instruction.store(allocator, out_var_id, ctx.const_null_intersection_id, null));

    const intersection_id = if (is_committed) ctx.const_committed_id else ctx.const_candidate_id;
    const is_valid_id = try emitCheckTrackerState(allocator, id_gen, current_block, ctx, track, ctx.flag_consts.rq_proceed_id, is_committed);

    const valid_if = try IfSelection.begin(allocator, id_gen, func, current_block, is_valid_id, false);

    // Query raw SPIR-V intersection kind and remap candidate kind to Naga IR enum.
    const raw_kind_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionTypeKHR, ctx.u32_type_id, raw_kind_id, track.query_var_id, intersection_id));
    let kind_id = raw_kind_id;
    if (!is_committed) {
        const eq_tri_id = id_gen.next();
        try current_block.push(allocator, try Instruction.binary(allocator, .IEqual, ctx.bool_type_id, eq_tri_id, raw_kind_id, ctx.const_cand_tri_id));
        const remapped_id = id_gen.next();
        try current_block.push(allocator, try Instruction.select(allocator, ctx.u32_type_id, remapped_id, eq_tri_id, ctx.const_ir_tri_id, ctx.const_ir_aabb_id));
        kind_id = remapped_id;
    }

    // Member 0: kind
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_0, kind_id);

    // Guard remaining queries on kind != None.
    const not_none_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .INotEqual, ctx.bool_type_id, not_none_id, kind_id, ctx.const_ir_none_id));
    const hit_if = try IfSelection.begin(allocator, id_gen, func, current_block, not_none_id, false);

    // Common hit fields: instance_custom_index(2), instance_index(3), sbt_record_offset(4),
    // geometry_index(5), primitive_index(6), object_to_world(9), world_to_object(10).
    const inst_custom_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionInstanceCustomIndexKHR, ctx.u32_type_id, inst_custom_id, track.query_var_id, intersection_id));
    const inst_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionInstanceIdKHR, ctx.u32_type_id, inst_id, track.query_var_id, intersection_id));
    const sbt_offset_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionInstanceShaderBindingTableRecordOffsetKHR, ctx.u32_type_id, sbt_offset_id, track.query_var_id, intersection_id));
    const geom_idx_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionGeometryIndexKHR, ctx.u32_type_id, geom_idx_id, track.query_var_id, intersection_id));
    const prim_idx_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionPrimitiveIndexKHR, ctx.u32_type_id, prim_idx_id, track.query_var_id, intersection_id));
    const obj_to_world_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionObjectToWorldKHR, ctx.mat4x3_f32_type_id, obj_to_world_id, track.query_var_id, intersection_id));
    const world_to_obj_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionWorldToObjectKHR, ctx.mat4x3_f32_type_id, world_to_obj_id, track.query_var_id, intersection_id));

    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_2, inst_custom_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_3, inst_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_4, sbt_offset_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_5, geom_idx_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_6, prim_idx_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.mat4x3_f32_ptr_fn_type_id, ctx.const_u32_9, obj_to_world_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.mat4x3_f32_ptr_fn_type_id, ctx.const_u32_10, world_to_obj_id);

    // Member 1 (`t`): valid for Triangle and Generated intersections (not AABB).
    const not_aabb_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .INotEqual, ctx.bool_type_id, not_aabb_id, kind_id, ctx.const_ir_aabb_id));
    const t_if = try IfSelection.begin(allocator, id_gen, func, current_block, not_aabb_id, false);
    const t_val_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionTKHR, ctx.f32_type_id, t_val_id, track.query_var_id, intersection_id));
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.f32_ptr_fn_type_id, ctx.const_u32_1, t_val_id);
    try t_if.enterReject(allocator, func, current_block);

    // Members 7 (`barycentrics`) and 8 (`front_face`): valid only for Triangle intersections.
    const is_tri_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .IEqual, ctx.bool_type_id, is_tri_id, kind_id, ctx.const_ir_tri_id));
    const tri_if = try IfSelection.begin(allocator, id_gen, func, current_block, is_tri_id, false);
    const bary_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionBarycentricsKHR, ctx.vec2_f32_type_id, bary_id, track.query_var_id, intersection_id));
    const front_face_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionFrontFaceKHR, ctx.bool_type_id, front_face_id, track.query_var_id, intersection_id));
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.vec2_f32_ptr_fn_type_id, ctx.const_u32_7, bary_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.bool_ptr_fn_type_id, ctx.const_u32_8, front_face_id);
    try tri_if.enterReject(allocator, func, current_block);

    try hit_if.enterReject(allocator, func, current_block);
    try valid_if.enterReject(allocator, func, current_block);

    const loaded_result_id = id_gen.next();
    try current_block.push(allocator, try Instruction.load(allocator, ctx.ray_intersection_type_id, loaded_result_id, out_var_id, null));
    return loaded_result_id;
}

/// Emits `OpRayQueryGetIntersectionTriangleVertexPositionsKHR` guarded by tracker state
/// and triangle intersection kind, returning a merged `[3]vec3<f32>` SSA ID via `OpPhi`.
/// Mirrors `Writer::write_ray_query_get_vertex_positions`.
pub fn emitRayQueryVertexPositions(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: RayQueryTypeContext, track: RayQueryVarTrack, is_committed: bool,
): Word! {
    try requireRayQueryCapabilities(allocator, caps, exts, true);

    const intersection_id = if (is_committed) ctx.const_committed_id else ctx.const_candidate_id;
    const state_ok_id = try emitCheckTrackerState(allocator, id_gen, current_block, ctx, track, ctx.flag_consts.rq_proceed_id, is_committed);

    let sel = Selection.init();
    defer sel.deinit(allocator);
    try sel.ifTrue(allocator, id_gen, func, current_block, state_ok_id, ctx.const_null_vertex_return_id);

    const raw_kind_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionTypeKHR, ctx.u32_type_id, raw_kind_id, track.query_var_id, intersection_id));
    const expected_tri_id = if (is_committed) ctx.const_ir_tri_id else ctx.const_cand_tri_id;
    const is_tri_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .IEqual, ctx.bool_type_id, is_tri_id, raw_kind_id, expected_tri_id));
    try sel.ifTrue(allocator, id_gen, func, current_block, is_tri_id, ctx.const_null_vertex_return_id);

    const verts_id = id_gen.next();
    try current_block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, .RayQueryGetIntersectionTriangleVertexPositionsKHR, ctx.ray_vertex_return_type_id, verts_id, track.query_var_id, intersection_id));

    return try sel.finishWithValue(allocator, id_gen, func, current_block, ctx.ray_vertex_return_type_id, verts_id);
}

/// Emits a world-space or object-space ray property query on an active `RayQuery`
/// (`WorldRayOrigin`, `WorldRayDirection`, `RayFlags`, `RayTMin`, or `CandidateAABBOpaque`).
pub fn emitRayQueryProperty(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    block: *SpvBlock, op: Op, result_type_id: Word, query_var_id: Word, intersection_id: Word?,
): Word! {
    try requireRayQueryCapabilities(allocator, caps, exts, false);
    const res_id = id_gen.next();
    if (inter_id := intersection_id) {
        try block.push(allocator, try Instruction.rayQueryGetIntersection(allocator, op, result_type_id, res_id, query_var_id, inter_id));
    } else {
        try block.push(allocator, try Instruction.unary(allocator, op, result_type_id, res_id, query_var_id));
    }
    return res_id;
}

// ═════════════════════════════════════════════════════════════════════════════
// Section 6: Ray Tracing Pipelines & Hit Objects (`ray/pipeline.rs`, `ray/hit_object.rs`)
// ═════════════════════════════════════════════════════════════════════════════

/// Hit kind threshold for triangle hits (`0xFE` = front-facing, `0xFF` = back-facing).
/// Smaller values come from procedural intersection shaders.
pub const HIT_KIND_FRONT_FACING_TRIANGLE: Word = Word(0xFE);

/// Registers SPIR-V capabilities and extensions required for ray tracing pipelines.
pub fn requireRayTracingPipelineCapabilities(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
): void! {
    try caps.insert(allocator, .RayTracingKHR);
    try exts.insert(allocator, EXT_SPV_KHR_RAY_TRACING);
}

/// Registers SPIR-V capabilities and extensions required for Shader Execution Reordering (Hit Objects).
pub fn requireHitObjectCapabilities(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
): void! {
    try requireRayTracingPipelineCapabilities(allocator, caps, exts);
    try caps.insert(allocator, .ShaderInvocationReorderNV);
    try exts.insert(allocator, EXT_SPV_NV_SHADER_INVOCATION_REORDER);
}

/// Emits a validated `OpTraceRayKHR` call in a ray tracing pipeline shader.
/// Mirrors `Writer::write_trace_ray` in `ray/pipeline.rs`.
pub fn emitRayPipelineTraceRay(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: RayQueryTypeContext,
    accel_id: Word, desc_id: Word, payload_id: Word,
): void! {
    try requireRayTracingPipelineCapabilities(allocator, caps, exts);
    const ext = try emitExtractRayDesc(allocator, id_gen, current_block, ctx, desc_id, ctx.validate_ray_desc);
    const trace_inst = try Instruction.traceRayKHR(
        allocator, accel_id, ext.ray_flags_id, ext.cull_mask_id,
        ctx.const_u32_0, ctx.const_u32_0, ctx.const_u32_0,
        ext.ray_origin_id, ext.tmin_id, ext.ray_dir_id, ext.tmax_id, payload_id,
    );

    if (valid_id := ext.valid_id) {
        const if_sel = try IfSelection.begin(allocator, id_gen, func, current_block, valid_id, false);
        try current_block.push(allocator, trace_inst);
        try if_sel.enterReject(allocator, func, current_block);
    } else {
        try current_block.push(allocator, trace_inst);
    }
}

/// SPIR-V context for Shader Execution Reordering (`HitObjectNV`) operations.
pub struct HitObjectContext {
    hit_object_type_id: Word = 0,
    hit_object_ptr_fn_type_id: Word = 0,
    attribute_var_id: Word = 0,
    ray_ctx: RayQueryTypeContext = RayQueryTypeContext{},
    record_miss_fn_id: Word? = null,
    record_from_query_fn_id: Word? = null,
    get_intersection_fn_id: Word? = null,

    fn reclaim(*_) {
        _.record_miss_fn_id = null;
        _.record_from_query_fn_id = null;
        _.get_intersection_fn_id = null;
    }
}

/// Emits `OpHitObjectRecordEmptyNV` to reset a hit object to the empty state.
pub fn emitHitObjectRecordEmpty(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    block: *SpvBlock, hit_object_id: Word,
): void! {
    try requireHitObjectCapabilities(allocator, caps, exts);
    try block.push(allocator, try Instruction.hitObjectRecordEmptyNV(allocator, hit_object_id));
}

/// Emits `OpHitObjectRecordMissNV` from an extracted `RayDesc` (unvalidated per Vulkan spec).
/// Mirrors `Writer::write_hit_object_record_miss`.
pub fn emitHitObjectRecordMiss(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    block: *SpvBlock, ho_ctx: HitObjectContext, hit_object_id: Word, desc_id: Word,
): void! {
    try requireHitObjectCapabilities(allocator, caps, exts);
    const ext = try emitExtractRayDesc(allocator, id_gen, block, ho_ctx.ray_ctx, desc_id, false);
    try block.push(allocator, try Instruction.hitObjectRecordMissNV(
        allocator, hit_object_id, ho_ctx.ray_ctx.const_u32_0,
        ext.ray_origin_id, ext.tmin_id, ext.ray_dir_id, ext.tmax_id,
    ));
}

/// Emits a validated `OpHitObjectTraceRayNV` call; on invalid ray arguments,
/// records an empty hit object via `OpHitObjectRecordEmptyNV` so subsequent
/// queries never read uninitialized data.
/// Mirrors `Writer::write_hit_object_trace_ray`.
pub fn emitHitObjectTraceRay(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ho_ctx: HitObjectContext,
    hit_object_id: Word, accel_id: Word, desc_id: Word, payload_id: Word,
): void! {
    try requireHitObjectCapabilities(allocator, caps, exts);
    const ctx = ho_ctx.ray_ctx;
    const ext = try emitExtractRayDesc(allocator, id_gen, current_block, ctx, desc_id, ctx.validate_ray_desc);
    const trace_inst = try Instruction.hitObjectTraceRayNV(
        allocator, hit_object_id, accel_id, ext.ray_flags_id, ext.cull_mask_id,
        ctx.const_u32_0, ctx.const_u32_0, ctx.const_u32_0,
        ext.ray_origin_id, ext.tmin_id, ext.ray_dir_id, ext.tmax_id, payload_id,
    );

    if (valid_id := ext.valid_id) {
        const if_sel = try IfSelection.begin(allocator, id_gen, func, current_block, valid_id, true);
        try current_block.push(allocator, trace_inst);
        try if_sel.enterReject(allocator, func, current_block);
        try current_block.push(allocator, try Instruction.hitObjectRecordEmptyNV(allocator, hit_object_id));
        try if_sel.finish(allocator, func, current_block);
    } else {
        try current_block.push(allocator, trace_inst);
    }
}

/// Emits `OpHitObjectExecuteShaderNV` to invoke the closest-hit or miss shader for `hit_object_id`.
pub fn emitHitObjectExecuteShader(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    block: *SpvBlock, hit_object_id: Word, payload_id: Word,
): void! {
    try requireHitObjectCapabilities(allocator, caps, exts);
    try block.push(allocator, try Instruction.hitObjectExecuteShaderNV(allocator, hit_object_id, payload_id));
}

/// Emits a boolean predicate query (`IsEmpty`, `IsHit`, or `IsMiss`) on a hit object.
/// Mirrors `BlockContext::write_hit_object_query`.
pub fn emitHitObjectQuery(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    block: *SpvBlock, ho_ctx: HitObjectContext, query: HitObjectQuery, hit_object_id: Word,
): Word! {
    try requireHitObjectCapabilities(allocator, caps, exts);
    const op: Op = switch (query) {
        .IsEmpty => .HitObjectIsEmptyNV,
        .IsHit => .HitObjectIsHitNV,
        .IsMiss => .HitObjectIsMissNV,
        .Intersection => return SpvBackError.InvalidExpression,
    };
    const res_id = id_gen.next();
    try block.push(allocator, try Instruction.unary(allocator, op, ho_ctx.ray_ctx.bool_type_id, res_id, hit_object_id));
    return res_id;
}

/// Populates a Naga `RayIntersection` struct from a `HitObjectNV` value.
/// Returns a zero-initialized `RayIntersection` when the hit object is not a hit.
/// Mirrors `Writer::write_hit_object_get_intersection_function`.
pub fn emitHitObjectGetIntersection(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ho_ctx: HitObjectContext, hit_object_id: Word,
): Word! {
    try requireHitObjectCapabilities(allocator, caps, exts);
    const ctx = ho_ctx.ray_ctx;

    const out_var_id = id_gen.next();
    try func.variables.push(try Instruction.variable(allocator, ctx.ray_intersection_ptr_fn_type_id, out_var_id, .Function, ctx.const_null_intersection_id));
    try current_block.push(allocator, try Instruction.store(allocator, out_var_id, ctx.const_null_intersection_id, null));

    const is_hit_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectIsHitNV, ctx.bool_type_id, is_hit_id, hit_object_id));

    const hit_if = try IfSelection.begin(allocator, id_gen, func, current_block, is_hit_id, false);

    // Hit kind >= 0xFE indicates a triangle hit (0xFE front-facing, 0xFF back-facing);
    // smaller values indicate a procedural (Generated) hit.
    const hit_kind_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetHitKindNV, ctx.u32_type_id, hit_kind_id, hit_object_id));
    const is_tri_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .UGreaterThanEqual, ctx.bool_type_id, is_tri_id, hit_kind_id, ctx.const_hit_kind_front_tri_id));
    const kind_id = id_gen.next();
    try current_block.push(allocator, try Instruction.select(allocator, ctx.u32_type_id, kind_id, is_tri_id, ctx.const_ir_tri_id, ctx.const_ir_gen_id));
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_0, kind_id);

    // Extract hit attributes into RayIntersection fields.
    const t_val_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetRayTMaxNV, ctx.f32_type_id, t_val_id, hit_object_id));
    const inst_custom_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetInstanceCustomIndexNV, ctx.u32_type_id, inst_custom_id, hit_object_id));
    const inst_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetInstanceIdNV, ctx.u32_type_id, inst_id, hit_object_id));
    const sbt_idx_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetShaderBindingTableRecordIndexNV, ctx.u32_type_id, sbt_idx_id, hit_object_id));
    const geom_idx_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetGeometryIndexNV, ctx.u32_type_id, geom_idx_id, hit_object_id));
    const prim_idx_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetPrimitiveIndexNV, ctx.u32_type_id, prim_idx_id, hit_object_id));
    const obj_to_world_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetObjectToWorldNV, ctx.mat4x3_f32_type_id, obj_to_world_id, hit_object_id));
    const world_to_obj_id = id_gen.next();
    try current_block.push(allocator, try Instruction.unary(allocator, .HitObjectGetWorldToObjectNV, ctx.mat4x3_f32_type_id, world_to_obj_id, hit_object_id));

    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.f32_ptr_fn_type_id, ctx.const_u32_1, t_val_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_2, inst_custom_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_3, inst_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_4, sbt_idx_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_5, geom_idx_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.u32_ptr_fn_type_id, ctx.const_u32_6, prim_idx_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.mat4x3_f32_ptr_fn_type_id, ctx.const_u32_9, obj_to_world_id);
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.mat4x3_f32_ptr_fn_type_id, ctx.const_u32_10, world_to_obj_id);

    // Triangle-only fields: front_face (`hit_kind == 0xFE`) and barycentrics.
    const tri_if = try IfSelection.begin(allocator, id_gen, func, current_block, is_tri_id, false);
    const front_face_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .IEqual, ctx.bool_type_id, front_face_id, hit_kind_id, ctx.const_hit_kind_front_tri_id));
    try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.bool_ptr_fn_type_id, ctx.const_u32_8, front_face_id);
    if (ho_ctx.attribute_var_id != 0) {
        let attr_inst = Instruction.new(.HitObjectGetAttributesNV);
        try attr_inst.addOperand(allocator, hit_object_id);
        try attr_inst.addOperand(allocator, ho_ctx.attribute_var_id);
        try current_block.push(allocator, attr_inst);
        const bary_id = id_gen.next();
        try current_block.push(allocator, try Instruction.load(allocator, ctx.vec2_f32_type_id, bary_id, ho_ctx.attribute_var_id, null));
        try emitStoreStructField(allocator, id_gen, current_block, out_var_id, ctx.vec2_f32_ptr_fn_type_id, ctx.const_u32_7, bary_id);
    }
    try tri_if.enterReject(allocator, func, current_block);
    try hit_if.enterReject(allocator, func, current_block);

    const loaded_result_id = id_gen.next();
    try current_block.push(allocator, try Instruction.load(allocator, ctx.ray_intersection_type_id, loaded_result_id, out_var_id, null));
    return loaded_result_id;
}

/// Emits `OpReorderThreadWithHitObjectNV` (when `hit_object_id != null`) or
/// `OpReorderThreadWithHintNV` (when only `hint_id` and `bits_id` are provided).
pub fn emitHitObjectReorder(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    block: *SpvBlock, hit_object_id: Word?, hint_id: Word?, bits_id: Word?,
): void! {
    try requireHitObjectCapabilities(allocator, caps, exts);
    if (ho_id := hit_object_id) {
        try block.push(allocator, try Instruction.reorderThreadWithHitObjectNV(allocator, ho_id, hint_id, bits_id));
    } else {
        const h = hint_id orelse return SpvBackError.InvalidStatement;
        const b = bits_id orelse return SpvBackError.InvalidStatement;
        try block.push(allocator, try Instruction.reorderThreadWithHintNV(allocator, h, b));
    }
}

// ═════════════════════════════════════════════════════════════════════════════
// Section 7: Mesh & Task Shaders (`mesh_shader.rs`)
// ═════════════════════════════════════════════════════════════════════════════

/// A single struct member of a mesh shader vertex, primitive, or output container struct.
/// Mirrors `naga::back::spv::mesh_shader::MeshReturnMember`.
pub struct MeshReturnMember {
    ty_id: Word,
    ptr_wg_ty_id: Word = 0,
    ptr_out_ty_id: Word = 0,
    binding: Binding,
    member_index_const_id: Word = 0,
}

/// Per-output-class (vertex vs primitive) SPIR-V output variable metadata.
/// Mirrors `naga::back::spv::mesh_shader::PerOutputTypeMeshReturnInfo`.
pub struct PerOutputTypeMeshReturnInfo {
    max_length_const_id: Word = 0,
    array_type_id: Word = 0,
    out_struct_field_const_id: Word = 0,
    struct_members: ManagedVec<MeshReturnMember> = ManagedVec<MeshReturnMember>.init(std.heap.page_allocator),
    /// Single `Block`-decorated output array variable holding all non-index builtins.
    builtin_block_var_id: Word? = null,
    /// Per-location output array variables (one array per `Binding.Location`).
    binding_var_ids: ManagedVec<Word> = ManagedVec<Word>.init(std.heap.page_allocator),

    static fn init(): PerOutputTypeMeshReturnInfo { return PerOutputTypeMeshReturnInfo{}; }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.struct_members.deinit();
        _.binding_var_ids.deinit();
    }

    fn clear(*_) {
        _.struct_members.clearRetainingCapacity();
        _.binding_var_ids.clearRetainingCapacity();
        _.builtin_block_var_id = null;
    }
}

/// Full SPIR-V emission context for mesh and task shader entry points.
/// Mirrors `naga::back::spv::mesh_shader::MeshReturnInfo`.
pub struct MeshShaderSpvContext {
    topology: MeshOutputTopology = .Triangles,
    max_vertices: u32 = 0,
    max_primitives: u32 = 0,
    workgroup_size: [3]u32 = [1, 1, 1],
    workgroup_size_product_const_id: Word = 0,

    /// Workgroup variable holding the user-written mesh output struct.
    out_variable_id: Word = 0,
    /// Input variable for `BuiltIn.LocalInvocationIndex`.
    local_invocation_index_var_id: Word = 0,
    /// Optional `TaskPayloadWorkgroupEXT` variable ID for task->mesh dispatch.
    task_payload_var_id: Word? = null,

    u32_type_id: Word = 0,
    u32_ptr_wg_type_id: Word = 0,
    u32_ptr_out_type_id: Word = 0,
    u32_ptr_in_type_id: Word = 0,
    bool_type_id: Word = 0,
    const_u32_0: Word = 0,
    const_u32_1: Word = 0,
    scope_workgroup_id: Word = 0,
    mem_sem_wg_acq_rel_id: Word = 0,

    /// Optional coordinate-space adjustment constants for `BuiltIn.Position` Y-flip/Z-adjust.
    f32_type_id: Word = 0,
    vec4_f32_type_id: Word = 0,
    const_f32_half_id: Word = 0,

    /// Vertex output metadata (builtins + locations).
    vertex_info: PerOutputTypeMeshReturnInfo = PerOutputTypeMeshReturnInfo.init(),
    /// Primitive output metadata (builtins + `PerPrimitiveEXT` locations).
    primitive_info: PerOutputTypeMeshReturnInfo = PerOutputTypeMeshReturnInfo.init(),
    /// Separate output array variable for `PointIndex` / `LineIndices` / `TriangleIndices`.
    primitive_indices_var_id: Word? = null,
    primitive_indices_elem_type_id: Word = 0,
    primitive_indices_ptr_wg_type_id: Word = 0,
    primitive_indices_ptr_out_type_id: Word = 0,
    primitive_indices_member_const_id: Word = 0,

    flags: WriterFlags = WriterFlags.DEFAULT,

    static fn init(): MeshShaderSpvContext { return MeshShaderSpvContext{}; }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.vertex_info.deinit(allocator);
        _.primitive_info.deinit(allocator);
    }

    fn reclaim(*_) {
        _.vertex_info.clear();
        _.primitive_info.clear();
        _.primitive_indices_var_id = null;
        _.task_payload_var_id = null;
    }

    fn totalWorkgroupInvocations(): u32 {
        return _.workgroup_size[0] * _.workgroup_size[1] * _.workgroup_size[2];
    }
}

/// Registers SPIR-V capability and extension required for `SPV_EXT_mesh_shader`.
pub fn requireMeshShaderCapabilities(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
): void! {
    try caps.insert(allocator, .MeshShadingEXT);
    try exts.insert(allocator, EXT_SPV_EXT_MESH_SHADER);
}

/// Maps a Naga `MeshOutputTopology` to the corresponding SPIR-V `ExecutionMode`.
pub fn mapMeshOutputTopologyMode(topology: MeshOutputTopology): ExecutionMode {
    return switch (topology) {
        .Points => .OutputPoints,
        .Lines => .OutputLinesEXT,
        .Triangles => .OutputTrianglesEXT,
    };
}

/// Returns `true` if `bi` is one of the primitive index array built-ins that must
/// reside in its own un-wrapped `Output` array variable without `PerPrimitiveEXT`.
pub fn isMeshPrimitiveIndicesBuiltIn(bi: BuiltIn): bool {
    return switch (bi) { .PointIndex | .LineIndices | .TriangleIndices => true, else => false };
}

/// Emits `OutputVertices`, `OutputPrimitivesEXT`, and topology `OpExecutionMode`
/// declarations for a mesh shader entry point.
pub fn emitMeshExecutionModes(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    layout: *LogicalLayout, entry_point_id: Word, ctx: *const MeshShaderSpvContext,
): void! {
    try requireMeshShaderCapabilities(allocator, caps, exts);
    const max_verts_ops: [1]Word = [Word(ctx.max_vertices)];
    try (try Instruction.executionMode(allocator, entry_point_id, .OutputVertices, &max_verts_ops)).toWords(allocator, &layout.execution_modes);
    const max_prims_ops: [1]Word = [Word(ctx.max_primitives)];
    try (try Instruction.executionMode(allocator, entry_point_id, .OutputPrimitivesEXT, &max_prims_ops)).toWords(allocator, &layout.execution_modes);
    const empty_ops: [0]Word = [];
    try (try Instruction.executionMode(allocator, entry_point_id, mapMeshOutputTopologyMode(ctx.topology), &empty_ops)).toWords(allocator, &layout.execution_modes);
}

/// Helper that emits an `Output`-class array type, pointer type, and `OpVariable`
/// into `layout.declarations`, returning the newly created variable ID.
/// Mirrors `Writer::write_mesh_return_global_variable`.
fn emitMeshOutputArrayVariable(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, layout: *LogicalLayout,
    elem_type_id: Word, array_size_const_id: Word,
): Word! {
    const array_ty_id = id_gen.next();
    try (try Instruction.typeArray(allocator, array_ty_id, elem_type_id, array_size_const_id)).toWords(allocator, &layout.declarations);
    const ptr_ty_id = id_gen.next();
    try (try Instruction.typePointer(allocator, ptr_ty_id, .Output, array_ty_id)).toWords(allocator, &layout.declarations);
    const var_id = id_gen.next();
    try (try Instruction.variable(allocator, ptr_ty_id, var_id, .Output, null)).toWords(allocator, &layout.declarations);
    return var_id;
}

/// Emits SPIR-V `Output` variable declarations and decorations for a mesh shader:
/// - Vertex builtin `Block` struct array
/// - Primitive builtin `Block` struct array (decorated with `PerPrimitiveEXT`)
/// - Per-location vertex output arrays (`Location` + optional interpolation/sampling)
/// - Per-location primitive output arrays (`Location` + `PerPrimitiveEXT`)
/// - Un-wrapped primitive indices output array (`Primitive*IndicesEXT`, no `PerPrimitiveEXT`)
/// Appends all created interface variable IDs to `interface_vars`.
/// Mirrors `Writer::write_entry_point_mesh_shader_info`.
pub fn emitMeshOutputDecorations(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    layout: *LogicalLayout, ctx: *MeshShaderSpvContext, interface_vars: *ManagedVec<Word>,
): void! {
    try requireMeshShaderCapabilities(allocator, caps, exts);
    const empty_ops: [0]Word = [];

    // 1. Vertex builtin Block struct array
    let has_vert_builtins = false;
    for (m of ctx.vertex_info.struct_members.items) {
        if (m.binding == .BuiltIn) { has_vert_builtins = true; break; }
    }
    if (has_vert_builtins) {
        const block_ty_id = id_gen.next();
        let struct_inst = try Instruction.typeStruct(allocator, block_ty_id, &empty_ops);
        defer struct_inst.deinit(allocator);
        let bi_index: Word = Word(0);
        for (m of ctx.vertex_info.struct_members.items) {
            switch (m.binding) {
                .BuiltIn(bi) => {
                    try struct_inst.addOperand(allocator, m.ty_id);
                    const spv_bi = mapBuiltIn(bi, .Mesh, true) orelse return SpvBackError.InvalidMeshShader;
                    const bi_ops: [1]Word = [spv_bi.toWord()];
                    try (try Instruction.memberDecorate(allocator, block_ty_id, bi_index, .BuiltIn, &bi_ops)).toWords(allocator, &layout.annotations);
                    bi_index += Word(1);
                },
                .Location => {},
            }
        }
        try struct_inst.toWords(allocator, &layout.declarations);
        try (try Instruction.decorate(allocator, block_ty_id, .Block, &empty_ops)).toWords(allocator, &layout.annotations);
        const var_id = try emitMeshOutputArrayVariable(allocator, id_gen, layout, block_ty_id, ctx.vertex_info.max_length_const_id);
        try interface_vars.push(var_id);
        if (ctx.flags.contains(WriterFlags.DEBUG)) {
            try (try Instruction.name(allocator, var_id, "naga_vertex_builtin_outputs")).toWords(allocator, &layout.debugs);
        }
        ctx.vertex_info.builtin_block_var_id = var_id;
    }

    // 2. Primitive builtin Block struct array (excluding PointIndex/LineIndices/TriangleIndices)
    let has_prim_builtins = false;
    for (m of ctx.primitive_info.struct_members.items) {
        switch (m.binding) {
            .BuiltIn(bi) => { if (!isMeshPrimitiveIndicesBuiltIn(bi)) { has_prim_builtins = true; } },
            .Location => {},
        }
    }
    if (has_prim_builtins) {
        const block_ty_id = id_gen.next();
        let struct_inst = try Instruction.typeStruct(allocator, block_ty_id, &empty_ops);
        defer struct_inst.deinit(allocator);
        let bi_index: Word = Word(0);
        for (m of ctx.primitive_info.struct_members.items) {
            switch (m.binding) {
                .BuiltIn(bi) => {
                    if (!isMeshPrimitiveIndicesBuiltIn(bi)) {
                        try struct_inst.addOperand(allocator, m.ty_id);
                        const spv_bi = mapBuiltIn(bi, .Mesh, true) orelse return SpvBackError.InvalidMeshShader;
                        const bi_ops: [1]Word = [spv_bi.toWord()];
                        try (try Instruction.memberDecorate(allocator, block_ty_id, bi_index, .BuiltIn, &bi_ops)).toWords(allocator, &layout.annotations);
                        bi_index += Word(1);
                    }
                },
                .Location => {},
            }
        }
        try struct_inst.toWords(allocator, &layout.declarations);
        try (try Instruction.decorate(allocator, block_ty_id, .Block, &empty_ops)).toWords(allocator, &layout.annotations);
        const var_id = try emitMeshOutputArrayVariable(allocator, id_gen, layout, block_ty_id, ctx.primitive_info.max_length_const_id);
        try (try Instruction.decorate(allocator, var_id, .PerPrimitiveEXT, &empty_ops)).toWords(allocator, &layout.annotations);
        try interface_vars.push(var_id);
        if (ctx.flags.contains(WriterFlags.DEBUG)) {
            try (try Instruction.name(allocator, var_id, "naga_primitive_builtin_outputs")).toWords(allocator, &layout.debugs);
        }
        ctx.primitive_info.builtin_block_var_id = var_id;
    }

    // 3. Per-location vertex output arrays
    for (m of ctx.vertex_info.struct_members.items) {
        switch (m.binding) {
            .Location { location, interpolation, sampling } => {
                const var_id = try emitMeshOutputArrayVariable(allocator, id_gen, layout, m.ty_id, ctx.vertex_info.max_length_const_id);
                const loc_ops: [1]Word = [Word(location)];
                try (try Instruction.decorate(allocator, var_id, .Location, &loc_ops)).toWords(allocator, &layout.annotations);
                if (interp := interpolation) {
                    if (decor := mapInterpolation(interp)) {
                        try (try Instruction.decorate(allocator, var_id, decor, &empty_ops)).toWords(allocator, &layout.annotations);
                    }
                }
                if (samp := sampling) {
                    if (decor := mapSampling(samp)) {
                        try (try Instruction.decorate(allocator, var_id, decor, &empty_ops)).toWords(allocator, &layout.annotations);
                    }
                }
                try interface_vars.push(var_id);
                try ctx.vertex_info.binding_var_ids.push(var_id);
            },
            .BuiltIn => {},
        }
    }

    // 4. Per-location primitive output arrays (`PerPrimitiveEXT`) + primitive indices array
    for (m of ctx.primitive_info.struct_members.items) {
        switch (m.binding) {
            .BuiltIn(bi) => {
                if (isMeshPrimitiveIndicesBuiltIn(bi)) {
                    const var_id = try emitMeshOutputArrayVariable(allocator, id_gen, layout, m.ty_id, ctx.primitive_info.max_length_const_id);
                    const spv_bi = mapBuiltIn(bi, .Mesh, true) orelse return SpvBackError.InvalidMeshShader;
                    const bi_ops: [1]Word = [spv_bi.toWord()];
                    // Primitive index arrays must NOT be marked PerPrimitiveEXT.
                    try (try Instruction.decorate(allocator, var_id, .BuiltIn, &bi_ops)).toWords(allocator, &layout.annotations);
                    try interface_vars.push(var_id);
                    ctx.primitive_indices_var_id = var_id;
                }
            },
            .Location { location, interpolation, sampling } => {
                const var_id = try emitMeshOutputArrayVariable(allocator, id_gen, layout, m.ty_id, ctx.primitive_info.max_length_const_id);
                const loc_ops: [1]Word = [Word(location)];
                try (try Instruction.decorate(allocator, var_id, .Location, &loc_ops)).toWords(allocator, &layout.annotations);
                try (try Instruction.decorate(allocator, var_id, .PerPrimitiveEXT, &empty_ops)).toWords(allocator, &layout.annotations);
                if (interp := interpolation) {
                    if (decor := mapInterpolation(interp)) {
                        try (try Instruction.decorate(allocator, var_id, decor, &empty_ops)).toWords(allocator, &layout.annotations);
                    }
                }
                if (samp := sampling) {
                    if (decor := mapSampling(samp)) {
                        try (try Instruction.decorate(allocator, var_id, decor, &empty_ops)).toWords(allocator, &layout.annotations);
                    }
                }
                try interface_vars.push(var_id);
                try ctx.primitive_info.binding_var_ids.push(var_id);
            },
        }
    }
}

/// Pair of clamped `(vertex_count_id, primitive_count_id)` returned by `emitSetMeshOutputs`.
pub struct ClampedMeshCounts {
    vertex_count_id: Word,
    primitive_count_id: Word,
}

/// Emits a workgroup control barrier before mesh output copies so all workgroup writes
/// to the mesh output struct are visible across invocations.
pub fn emitMeshWorkgroupBarrier(
    allocator: std.mem.Allocator, block: *SpvBlock, ctx: *const MeshShaderSpvContext,
): void! {
    try block.push(allocator, try Instruction.controlBarrier(allocator, ctx.scope_workgroup_id, ctx.scope_workgroup_id, ctx.mem_sem_wg_acq_rel_id));
}

/// Emits clamped `OpSetMeshOutputsEXT(min(vertex_count, max_vertices), min(primitive_count, max_primitives))`.
/// Returns the clamped `(vertex_count_id, primitive_count_id)` pair for downstream copy loops.
pub fn emitSetMeshOutputs(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    block: *SpvBlock, ctx: *const MeshShaderSpvContext, glsl_ext_inst_id: Word,
    vertex_count_id: Word, primitive_count_id: Word,
): ClampedMeshCounts! {
    try requireMeshShaderCapabilities(allocator, caps, exts);

    const clamped_verts_id = id_gen.next();
    const v_ops: [2]Word = [vertex_count_id, ctx.vertex_info.max_length_const_id];
    try block.push(allocator, try Instruction.extInstGlsl(allocator, ctx.u32_type_id, clamped_verts_id, glsl_ext_inst_id, .UMin, &v_ops));

    const clamped_prims_id = id_gen.next();
    const p_ops: [2]Word = [primitive_count_id, ctx.primitive_info.max_length_const_id];
    try block.push(allocator, try Instruction.extInstGlsl(allocator, ctx.u32_type_id, clamped_prims_id, glsl_ext_inst_id, .UMin, &p_ops));

    try block.push(allocator, try Instruction.setMeshOutputsEXT(allocator, clamped_verts_id, clamped_prims_id));
    return ClampedMeshCounts{ vertex_count_id: clamped_verts_id, primitive_count_id: clamped_prims_id };
}

/// Emits `OpEmitMeshTasksEXT(group_x, group_y, group_z[, payload])` terminating a task shader.
/// Mirrors `Writer::write_entry_point_task_return`.
pub fn emitMeshTaskDispatch(
    allocator: std.mem.Allocator, caps: *SpvCapabilitySet, exts: *SpvExtensionSet,
    func: *SpvFunction, current_block: *SpvBlock, ctx: *const MeshShaderSpvContext,
    group_x_id: Word, group_y_id: Word, group_z_id: Word,
): void! {
    try requireMeshShaderCapabilities(allocator, caps, exts);
    const term = try Instruction.emitMeshTasksEXT(allocator, group_x_id, group_y_id, group_z_id, ctx.task_payload_var_id);
    try func.consume(allocator, current_block, term);
}

/// Loop labels and induction SSA IDs for a workgroup-strided mesh copy loop.
struct MeshCopyLoop {
    header_id: Word,
    cont_id: Word,
    merge_id: Word,
    idx_phi_id: Word,
    next_idx_id: Word,
}

/// Opens a workgroup-strided copy loop: `for (idx = LocalInvocationIndex; idx < limit; idx += workgroup_size)`.
fn beginMeshCopyLoop(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, func: *SpvFunction,
    current_block: *SpvBlock, ctx: *const MeshShaderSpvContext, limit_count_id: Word,
): MeshCopyLoop! {
    const init_idx_id = id_gen.next();
    try current_block.push(allocator, try Instruction.load(allocator, ctx.u32_type_id, init_idx_id, ctx.local_invocation_index_var_id, null));

    const pre_header_id = current_block.label_id;
    const header_id = id_gen.next();
    const body_id = id_gen.next();
    const cont_id = id_gen.next();
    const merge_id = id_gen.next();

    try func.consume(allocator, current_block, try Instruction.branch(allocator, header_id));
    current_block.* = SpvBlock.init(header_id);

    const idx_phi_id = id_gen.next();
    const next_idx_id = id_gen.next();
    const phi_pairs: [2][2]Word = [[init_idx_id, pre_header_id], [next_idx_id, cont_id]];
    try current_block.push(allocator, try Instruction.phi(allocator, ctx.u32_type_id, idx_phi_id, &phi_pairs));

    const in_bounds_id = id_gen.next();
    try current_block.push(allocator, try Instruction.binary(allocator, .ULessThan, ctx.bool_type_id, in_bounds_id, idx_phi_id, limit_count_id));
    try current_block.push(allocator, try Instruction.loopMerge(allocator, merge_id, cont_id, LoopControl.NONE));
    try func.consume(allocator, current_block, try Instruction.branchConditional(allocator, in_bounds_id, body_id, merge_id));

    current_block.* = SpvBlock.init(body_id);
    return MeshCopyLoop{
        header_id: header_id, cont_id: cont_id, merge_id: merge_id,
        idx_phi_id: idx_phi_id, next_idx_id: next_idx_id,
    };
}

/// Closes a workgroup-strided mesh copy loop by emitting `next_idx = idx + workgroup_size` and entering merge.
fn finishMeshCopyLoop(
    allocator: std.mem.Allocator, func: *SpvFunction, current_block: *SpvBlock,
    ctx: *const MeshShaderSpvContext, loop: MeshCopyLoop,
): void! {
    try func.consume(allocator, current_block, try Instruction.branch(allocator, loop.cont_id));
    current_block.* = SpvBlock.init(loop.cont_id);
    try current_block.push(allocator, try Instruction.binary(allocator, .IAdd, ctx.u32_type_id, loop.next_idx_id, loop.idx_phi_id, ctx.workgroup_size_product_const_id));
    try func.consume(allocator, current_block, try Instruction.branch(allocator, loop.header_id));
    current_block.* = SpvBlock.init(loop.merge_id);
}

/// Emits a workgroup-strided loop copying vertex outputs from the workgroup mesh output
/// struct into the SPIR-V `Output` vertex builtin block and per-location vertex arrays.
/// Mirrors `Writer::write_mesh_copy_loop` + `write_mesh_copy_body` for vertex outputs.
pub fn emitMeshVertexOutputStore(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, func: *SpvFunction,
    current_block: *SpvBlock, ctx: *const MeshShaderSpvContext, clamped_vertex_count_id: Word,
): void! {
    if (ctx.vertex_info.struct_members.items.len == 0) { return; }

    const loop = try beginMeshCopyLoop(allocator, id_gen, func, current_block, ctx, clamped_vertex_count_id);
    let loc_idx: usize = 0;
    for (m of ctx.vertex_info.struct_members.items) {
        const src_ptr_id = id_gen.next();
        const src_chain: [3]Word = [ctx.vertex_info.out_struct_field_const_id, loop.idx_phi_id, m.member_index_const_id];
        try current_block.push(allocator, try Instruction.accessChain(allocator, m.ptr_wg_ty_id, src_ptr_id, ctx.out_variable_id, &src_chain));
        const val_id = id_gen.next();
        try current_block.push(allocator, try Instruction.load(allocator, m.ty_id, val_id, src_ptr_id, null));

        switch (m.binding) {
            .BuiltIn => {
                if (bi_var_id := ctx.vertex_info.builtin_block_var_id) {
                    const dst_ptr_id = id_gen.next();
                    const dst_chain: [2]Word = [loop.idx_phi_id, m.member_index_const_id];
                    try current_block.push(allocator, try Instruction.accessChain(allocator, m.ptr_out_ty_id, dst_ptr_id, bi_var_id, &dst_chain));
                    try current_block.push(allocator, try Instruction.store(allocator, dst_ptr_id, val_id, null));
                }
            },
            .Location => {
                if (loc_idx < ctx.vertex_info.binding_var_ids.items.len) {
                    const loc_var_id = ctx.vertex_info.binding_var_ids.items[loc_idx];
                    const dst_ptr_id = id_gen.next();
                    const dst_chain: [1]Word = [loop.idx_phi_id];
                    try current_block.push(allocator, try Instruction.accessChain(allocator, m.ptr_out_ty_id, dst_ptr_id, loc_var_id, &dst_chain));
                    try current_block.push(allocator, try Instruction.store(allocator, dst_ptr_id, val_id, null));
                }
                loc_idx += 1;
            },
        }
    }
    try finishMeshCopyLoop(allocator, func, current_block, ctx, loop);
}

/// Emits a workgroup-strided loop copying primitive outputs (builtins + `PerPrimitiveEXT`
/// location arrays) from the workgroup mesh output struct into SPIR-V `Output` arrays.
pub fn emitMeshPrimitiveOutputStore(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, func: *SpvFunction,
    current_block: *SpvBlock, ctx: *const MeshShaderSpvContext, clamped_primitive_count_id: Word,
): void! {
    if (ctx.primitive_info.struct_members.items.len == 0) { return; }

    const loop = try beginMeshCopyLoop(allocator, id_gen, func, current_block, ctx, clamped_primitive_count_id);
    let loc_idx: usize = 0;
    for (m of ctx.primitive_info.struct_members.items) {
        switch (m.binding) {
            .BuiltIn(bi) => {
                if (!isMeshPrimitiveIndicesBuiltIn(bi)) {
                    if (bi_var_id := ctx.primitive_info.builtin_block_var_id) {
                        const src_ptr_id = id_gen.next();
                        const src_chain: [3]Word = [ctx.primitive_info.out_struct_field_const_id, loop.idx_phi_id, m.member_index_const_id];
                        try current_block.push(allocator, try Instruction.accessChain(allocator, m.ptr_wg_ty_id, src_ptr_id, ctx.out_variable_id, &src_chain));
                        const val_id = id_gen.next();
                        try current_block.push(allocator, try Instruction.load(allocator, m.ty_id, val_id, src_ptr_id, null));
                        const dst_ptr_id = id_gen.next();
                        const dst_chain: [2]Word = [loop.idx_phi_id, m.member_index_const_id];
                        try current_block.push(allocator, try Instruction.accessChain(allocator, m.ptr_out_ty_id, dst_ptr_id, bi_var_id, &dst_chain));
                        try current_block.push(allocator, try Instruction.store(allocator, dst_ptr_id, val_id, null));
                    }
                }
            },
            .Location => {
                if (loc_idx < ctx.primitive_info.binding_var_ids.items.len) {
                    const loc_var_id = ctx.primitive_info.binding_var_ids.items[loc_idx];
                    const src_ptr_id = id_gen.next();
                    const src_chain: [3]Word = [ctx.primitive_info.out_struct_field_const_id, loop.idx_phi_id, m.member_index_const_id];
                    try current_block.push(allocator, try Instruction.accessChain(allocator, m.ptr_wg_ty_id, src_ptr_id, ctx.out_variable_id, &src_chain));
                    const val_id = id_gen.next();
                    try current_block.push(allocator, try Instruction.load(allocator, m.ty_id, val_id, src_ptr_id, null));
                    const dst_ptr_id = id_gen.next();
                    const dst_chain: [1]Word = [loop.idx_phi_id];
                    try current_block.push(allocator, try Instruction.accessChain(allocator, m.ptr_out_ty_id, dst_ptr_id, loc_var_id, &dst_chain));
                    try current_block.push(allocator, try Instruction.store(allocator, dst_ptr_id, val_id, null));
                }
                loc_idx += 1;
            },
        }
    }
    try finishMeshCopyLoop(allocator, func, current_block, ctx, loop);
}

/// Emits a workgroup-strided loop copying primitive index arrays (`PointIndex`,
/// `LineIndices`, `TriangleIndices`) from the workgroup output struct into the
/// un-wrapped `Primitive*IndicesEXT` output array variable.
pub fn emitMeshPrimitiveIndicesStore(
    allocator: std.mem.Allocator, id_gen: *IdGenerator, func: *SpvFunction,
    current_block: *SpvBlock, ctx: *const MeshShaderSpvContext, clamped_primitive_count_id: Word,
): void! {
    const indices_var_id = ctx.primitive_indices_var_id orelse return;
    const loop = try beginMeshCopyLoop(allocator, id_gen, func, current_block, ctx, clamped_primitive_count_id);

    const src_ptr_id = id_gen.next();
    const src_chain: [3]Word = [ctx.primitive_info.out_struct_field_const_id, loop.idx_phi_id, ctx.primitive_indices_member_const_id];
    try current_block.push(allocator, try Instruction.accessChain(allocator, ctx.primitive_indices_ptr_wg_type_id, src_ptr_id, ctx.out_variable_id, &src_chain));
    const val_id = id_gen.next();
    try current_block.push(allocator, try Instruction.load(allocator, ctx.primitive_indices_elem_type_id, val_id, src_ptr_id, null));
    const dst_ptr_id = id_gen.next();
    const dst_chain: [1]Word = [loop.idx_phi_id];
    try current_block.push(allocator, try Instruction.accessChain(allocator, ctx.primitive_indices_ptr_out_type_id, dst_ptr_id, indices_var_id, &dst_chain));
    try current_block.push(allocator, try Instruction.store(allocator, dst_ptr_id, val_id, null));

    try finishMeshCopyLoop(allocator, func, current_block, ctx, loop);
}
