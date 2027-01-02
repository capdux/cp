// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// SPIR-V backend writer auxiliary types and module feature inspection helpers.
// Split from `back_spv_writer.cp` (`src/back/spv/writer.rs`).

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type, TypeInner, Scalar, ScalarKind, VectorSize, CooperativeSize, CooperativeRole,
    AddressSpace, BuiltIn, Binding, Interpolation, Sampling, StructMember,
    ImageDimension, ImageClass, StorageFormat, StorageAccess, MemoryDecorations,
    ArraySize, ResourceBinding,
} from "./ir_types.cp";
import { Literal, Constant, Override, GlobalVariable, Expression } from "./ir_expr.cp";
import {
    ShaderStage, ConservativeDepth, EarlyDepthTest, Barrier, GlobalUse,
    Function, FunctionArgument, FunctionResult, MeshOutputTopology, MeshStageInfo,
    EntryPoint, Module,
} from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import {
    Word, SpvVersion, SourceLanguage, ExecutionModel, AddressingModel, MemoryModel,
    ExecutionMode, StorageClass, Dim, ImageFormat, Decoration, BuiltIn as SpvBuiltIn,
    FunctionControl, MemorySemantics, Scope, CooperativeMatrixUse, Capability, Op, GLSLstd450,
    EXT_GLSL_STD_450, EXT_SPV_KHR_STORAGE_BUFFER_STORAGE_CLASS, EXT_SPV_KHR_SHADER_DRAW_PARAMETERS,
    EXT_SPV_KHR_MULTIVIEW, EXT_SPV_KHR_16BIT_STORAGE, EXT_SPV_KHR_8BIT_STORAGE,
    EXT_SPV_KHR_RAY_QUERY, EXT_SPV_KHR_RAY_TRACING, EXT_SPV_KHR_RAY_TRACING_POSITION_FETCH,
    EXT_SPV_KHR_INTEGER_DOT_PRODUCT, EXT_SPV_KHR_VULKAN_MEMORY_MODEL, EXT_SPV_KHR_COOPERATIVE_MATRIX,
    EXT_SPV_KHR_FRAGMENT_SHADER_BARYCENTRIC, EXT_SPV_KHR_NON_SEMANTIC_INFO,
    EXT_SPV_EXT_DEMOTE_TO_HELPER_INVOCATION, EXT_SPV_EXT_DESCRIPTOR_INDEXING,
    EXT_SPV_EXT_SHADER_VIEWPORT_INDEX_LAYER, EXT_SPV_EXT_SHADER_ATOMIC_FLOAT_ADD,
    EXT_SPV_EXT_MESH_SHADER, EXT_SPV_NV_SHADER_INVOCATION_REORDER, EXT_NON_SEMANTIC_DEBUG_PRINTF,
} from "./back_spv_defs.cp";
import {
    SpvBackError, WriterFlags, ZeroInitializeWorkgroupMemoryMode, BoundsCheckPolicies,
    BindingInfo, DebugInfo, Options, PipelineOptions, Instruction, SpvBlock, SpvFunction,
    PhysicalLayout, LogicalLayout,
} from "./back_spv_instruction.cp";
import {
    IdGenerator, NumericType, LocalImageType, LocalType, LookupType,
    SpvTypeCache, SpvFunctionTypeCache, CachedConstant, SpvConstCache,
    SpvCapabilitySet, SpvExtensionSet, SpvGlobalVariable, VaryingVar,
    EntryPointContext, F16Polyfill, LiteralWords,
    mapStorageClass, mapExecutionModel, mapDim, mapImageFormat, mapBuiltIn,
    mapInterpolation, mapSampling, mapBarrierToMemorySemantics, mapBarrierToScope,
    mapCooperativeRole, globalNeedsWrapper, containsBuiltin, matrixStrideBytes,
} from "./back_spv_helpers.cp";
import { BoundsCheckConsts } from "./back_spv_index.cp";
import { ImageTypeContext } from "./back_spv_image.cp";

// ── Supporting Types & Lookup Tables ─────────────────────────────────────────

/// Maximum number of auxiliary decorations attached to a single binding.
const MAX_EXTRA_DECORATIONS: usize = 4;

/// Maximum UTF-8 bytes per `OpSource` / `OpSourceContinued` chunk (safely under 16-bit word limit).
const MAX_SOURCE_CHUNK_BYTES: usize = 16000;

/// Mapped SPIR-V decoration bundle for a Naga `Binding` (varying input/output or struct member).
/// Mirrors `naga::back::spv::BindingDecorations`.

pub enum BindingDecorations {
    None,
    BuiltIn: {
        builtin: SpvBuiltIn,
        extras: [MAX_EXTRA_DECORATIONS]Decoration,
        extra_count: u8,
    },
    Location: {
        location: u32,
        extras: [MAX_EXTRA_DECORATIONS]Decoration,
        extra_count: u8,
        blend_src: u32?,
    },

    static fn makeBuiltIn(bi: SpvBuiltIn, extras: []const Decoration): BindingDecorations {
        let arr: [MAX_EXTRA_DECORATIONS]Decoration = [.RelaxedPrecision, .RelaxedPrecision, .RelaxedPrecision, .RelaxedPrecision];
        let count: u8 = 0;
        let i: usize = 0;
        while (i < extras.len && i < MAX_EXTRA_DECORATIONS) {
            arr[i] = extras[i];
            count += 1;
            i += 1;
        }
        return .BuiltIn { builtin: bi, extras: arr, extra_count: count };
    }

    static fn makeLocation(loc: u32, extras: []const Decoration, blend_src: u32?): BindingDecorations {
        let arr: [MAX_EXTRA_DECORATIONS]Decoration = [.RelaxedPrecision, .RelaxedPrecision, .RelaxedPrecision, .RelaxedPrecision];
        let count: u8 = 0;
        let i: usize = 0;
        while (i < extras.len && i < MAX_EXTRA_DECORATIONS) {
            arr[i] = extras[i];
            count += 1;
            i += 1;
        }
        return .Location { location: loc, extras: arr, extra_count: count, blend_src: blend_src };
    }
}

/// Information for a std140-compatible uniform buffer type remapping (e.g., `matCx2` structs).
/// Mirrors `naga::back::spv::Std140TypeInfo`.
pub struct Std140TypeInfo {
    orig_handle: Handle(Type),
    type_id: Word,
    member_indices: ManagedVec<u32> = ManagedVec<u32>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.member_indices.deinit();
    }
}

/// Cache of std140-compatible uniform types keyed by Naga `Handle(Type)`.
pub struct Std140TypeCache {
    entries: ManagedVec<Std140TypeInfo> = ManagedVec<Std140TypeInfo>.init(std.heap.page_allocator),

    static fn init(): Std140TypeCache {
        return Std140TypeCache{ entries: ManagedVec<Std140TypeInfo>.init(std.heap.page_allocator) };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(allocator); }
        _.entries.deinit();
    }

    fn clear(*_, allocator: std.mem.Allocator) {
        for (*e of _.entries.items) { e.deinit(allocator); }
        _.entries.clearRetainingCapacity();
    }

    fn get(handle: Handle(Type)): *const Std140TypeInfo? {
        const items = _.entries.items;
        let i: usize = 0;
        while (i < items.len) {
            if (items[i].orig_handle.eql(handle)) { return &items[i]; }
            i += 1;
        }
        return null;
    }

    fn getTypeId(handle: Handle(Type)): Word? {
        for (e of _.entries.items) {
            if (e.orig_handle.eql(handle)) { return e.type_id; }
        }
        return null;
    }

    fn put(*_, allocator: std.mem.Allocator, info: Std140TypeInfo): void! {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].orig_handle.eql(info.orig_handle)) {
                _.entries.items[i].deinit(allocator);
                _.entries.items[i] = info;
                return;
            }
            i += 1;
        }
        try _.entries.push(info);
    }
}

/// Lookup entry mapping a Naga `Handle(Function)` to its SPIR-V function ID.
pub struct FunctionLookupEntry {
    handle: Handle(Function),
    id: Word,
}

/// Lookup entry mapping a Naga `Handle(GlobalVariable)` to its `SpvGlobalVariable` metadata.
pub struct GlobalVarLookupEntry {
    handle: Handle(GlobalVariable),
    info: SpvGlobalVariable,
}

/// Lookup entry for 16-bit integer constants (`I16` / `U16`) not covered by `CachedConstant`.
pub struct Int16ConstEntry {
    is_signed: bool,
    bits: u16,
    id: Word,
}

/// Debug string cache entry mapping text -> `OpString` ID.
pub struct DebugStringEntry {
    text: string,
    id: Word,
}

/// Source debug context passed when emitting `OpSource` / `OpLine`.
pub struct DebugInfoInner {
    source_code: string,
    source_file_id: Word,
}

/// Interface context for lowering an entry point function.
/// Mirrors `naga::back::spv::FunctionInterface`.
pub struct FunctionInterface {
    stage: ShaderStage,
    task_payload: Handle(GlobalVariable)? = null,
    mesh_info: MeshStageInfo? = null,
    workgroup_size: [3]u32 = [0, 0, 0],
    ctx: EntryPointContext = EntryPointContext.init(),

    static fn init(ep: *const EntryPoint): FunctionInterface {
        return FunctionInterface{
            stage: ep.stage,
            task_payload: ep.task_payload,
            mesh_info: ep.mesh_info,
            workgroup_size: ep.workgroup_size,
            ctx: EntryPointContext.init(),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.ctx.deinit(allocator);
    }
}

/// Result returned when emitting an entry point wrapper function.
pub struct EntryPointEmitResult {
    function_id: Word,
    exec_model: ExecutionModel,
}

// ── SpvWriter ────────────────────────────────────────────────────────────────

/// Stateful SPIR-V module writer.
/// Owns physical/logical binary layout sections, SSA ID allocator, deduplicated type/constant/
/// capability/extension caches, global variable table, and debug/annotation instruction buffers.
/// Mirrors `naga::back::spv::Writer`.

pub fn bindingContainsBuiltIn(
    types: *const UniqueArena(Type),
    binding: Binding?,
    ty: Handle(Type),
    target: BuiltIn,
): bool {
    let matched = false;
    if (b := binding) {
        switch (b) {
            .BuiltIn(bi) => { matched = bi.eql(target); },
            else => {},
        }
    }
    return matched || containsBuiltin(types, ty, target);
}

/// Returns true if any global variable in `ir_module` is in the `Storage` address space.
pub fn moduleHasStorageBuffers(ir_module: *const Module): bool {
    let i: usize = 0;
    while (i < ir_module.global_variables.len()) {
        const gv = ir_module.global_variables.get(Handle(GlobalVariable).fromIndex(i));
        let is_storage = false;
        switch (gv.space) {
            .Storage => { is_storage = true; },
            else => {},
        }
        if (is_storage) { return true; }
        i += 1;
    }
    return false;
}

/// Returns true if any entry point argument in `ir_module` uses `BuiltIn.ViewIndex`.
pub fn moduleHasViewIndex(ir_module: *const Module): bool {
    for (ep of ir_module.entry_points.items) {
        for (arg of ep.function.arguments.items) {
            if (bindingContainsBuiltIn(&ir_module.types, arg.binding, arg.ty, .ViewIndex)) {
                return true;
            }
        }
    }
    return false;
}

/// Returns true if any type in `ir_module` is `RayQuery`.
pub fn moduleUsesRayQuery(ir_module: *const Module): bool {
    let i: usize = 0;
    while (i < ir_module.types.len()) {
        const ty = ir_module.types.get(Handle(Type).fromIndex(i));
        let is_rq = false;
        switch (ty.inner) {
            .RayQuery => { is_rq = true; },
            else => {},
        }
        if (is_rq) { return true; }
        i += 1;
    }
    return false;
}

/// Returns true if any selected entry point in `ir_module` is a ray-tracing pipeline stage.
pub fn moduleUsesRayTracingPipeline(ir_module: *const Module, ep_index: usize?): bool {
    let i: usize = 0;
    while (i < ir_module.entry_points.items.len) {
        if (target := ep_index) {
            if (target != i) { i += 1; continue; }
        }
        const stage = ir_module.entry_points.items[i].stage;
        if (stage == .RayGeneration || stage == .AnyHit || stage == .ClosestHit || stage == .Miss) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Returns true if any entry point in `ir_module` is a `Task` or `Mesh` shader.
pub fn moduleUsesMeshShaders(ir_module: *const Module): bool {
    for (ep of ir_module.entry_points.items) {
        if (ep.stage == .Task || ep.stage == .Mesh) { return true; }
    }
    return false;
}

/// Returns true if any type in `ir_module` is `HitObject` (NV shader invocation reorder).
pub fn moduleUsesInvocationReorder(ir_module: *const Module): bool {
    let i: usize = 0;
    while (i < ir_module.types.len()) {
        const ty = ir_module.types.get(Handle(Type).fromIndex(i));
        let is_ho = false;
        switch (ty.inner) {
            .HitObject => { is_ho = true; },
            else => {},
        }
        if (is_ho) { return true; }
        i += 1;
    }
    return false;
}
