// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// SPIR-V physical & logical layout assembly, header emission, and top-level writeModule.
// Split from `back_spv_writer.cp` (`src/back/spv/writer.rs`).

const std = @import("std");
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
import {
    BindingDecorations,
    Std140TypeInfo,
    Std140TypeCache,
    FunctionLookupEntry,
    GlobalVarLookupEntry,
    Int16ConstEntry,
    DebugStringEntry,
    DebugInfoInner,
    FunctionInterface,
    EntryPointEmitResult,
    bindingContainsBuiltIn,
    moduleHasStorageBuffers,
    moduleHasViewIndex,
    moduleUsesRayQuery,
    moduleUsesRayTracingPipeline,
    moduleUsesMeshShaders,
    moduleUsesInvocationReorder,
} from "./back_spv_writer_types.cp";

import { SpvWriter } from "./back_spv_writer.cp";

pub struct SpvLayoutEmitter {
    pub writer: *SpvWriter,

    pub fn writePhysicalLayout(*_) {
        _.writer.physical_layout.version = _.writer.options.lang_version.toWord();
        _.writer.physical_layout.bound = _.writer.id_gen.bound();
    }

    /// Emits all module-level sections (extensions, ext_inst_imports, source debug info,
    /// types, std140 uniform compat types, global constant expressions, and global variables)
    /// into `logical_layout`.
    pub fn writeLogicalLayoutHeader(
        *_,
        ir_module: *const Module,
        mod_info: *const ModuleInfo?,
        ep_index: usize?,
        debug_info: DebugInfo?,
    ): void! {
        const has_storage_buffers = moduleHasStorageBuffers(ir_module);
        const has_view_index = moduleHasViewIndex(ir_module);
        const has_vertex_return = ir_module.special_types.ray_vertex_return != null;
        const has_ray_query = moduleUsesRayQuery(ir_module);
        const has_ray_tracing_pipeline = moduleUsesRayTracingPipeline(ir_module, ep_index);
        const has_mesh_shaders = moduleUsesMeshShaders(ir_module);

        _.writer.has_ray_tracing_pipeline = has_ray_tracing_pipeline;

        if (!_.writer.options.lang_version.atLeast(1, 3) && has_storage_buffers) {
            try _.writer.requireExtension(EXT_SPV_KHR_STORAGE_BUFFER_STORAGE_CLASS);
        }
        if (has_view_index) { try _.writer.requireExtension(EXT_SPV_KHR_MULTIVIEW); }
        if (has_ray_query) { try _.writer.requireExtension(EXT_SPV_KHR_RAY_QUERY); }
        if (has_vertex_return) { try _.writer.requireExtension(EXT_SPV_KHR_RAY_TRACING_POSITION_FETCH); }
        if (has_mesh_shaders) {
            if (!_.writer.options.lang_version.atLeast(1, 4)) { return error.UnsupportedVersion; }
            try _.writer.requireCapability(.MeshShadingEXT);
        }
        if (has_ray_tracing_pipeline) {
            if (!_.writer.options.lang_version.atLeast(1, 4)) { return error.UnsupportedVersion; }
            try _.writer.requireCapability(.RayTracingKHR);
        }

        try _.writer.ensureVoidTypeEmitted();
        try _.writer.ensureGlslExtEmitted();

        if (moduleUsesInvocationReorder(ir_module)) {
            try _.writer.requireHitObjects();
            * = try _.writer.getHitObjectAttributeVar();
        }

        if (_.writer.options.flags.contains(WriterFlags.DEBUG)) {
            const eff_debug = debug_info ?? _.writer.options.debug_info;
            if (dinfo := eff_debug) { * = try _.writer.writeSourceDebugInfo(dinfo); }
        }

        // 1. Declare all arena types
        let ti: usize = 0;
        while (ti < ir_module.types.len()) {
            * = try _.writer.writeTypeDeclarationArena(ir_module, Handle(Type).fromIndex(ti));
            ti += 1;
        }

        // 2. Declare std140-compatible types for Uniform global variables
        let gi: usize = 0;
        while (gi < ir_module.global_variables.len()) {
            const gvar = ir_module.global_variables.get(Handle(GlobalVariable).fromIndex(gi));
            if (gvar.space == .Uniform) { * = try _.writer.writeStd140CompatTypeDeclaration(ir_module, gvar.ty); }
            gi += 1;
        }

        // 3. Emit all global constant expressions
        let ei: usize = 0;
        while (ei < ir_module.global_expressions.len()) {
            * = try _.writer.writeConstantExpr(Handle(Expression).fromIndex(ei), ir_module, mod_info);
            ei += 1;
        }

        // 4. Attach debug names to named module constants
        if (_.writer.options.flags.contains(WriterFlags.DEBUG)) {
            let ci: usize = 0;
            while (ci < ir_module.constants.len()) {
                const c = ir_module.constants.get(Handle(Constant).fromIndex(ci));
                if (cname := c.name) {
                    if (cid := _.writer.getConstantExprId(c.init)) { try _.writer.writeDebugName(cid, cname); }
                }
                ci += 1;
            }
        }

        // 5. Emit global variables (filtering unused globals if a single entry point is selected)
        let gvi: usize = 0;
        while (gvi < ir_module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromIndex(gvi);
            const gvar = ir_module.global_variables.get(gh);
            let skip_global = false;
            if (epi := ep_index) {
                if (mi := mod_info) {
                    if (epi < mi.entry_point_infos.items.len && mi.entry_point_infos.items[epi].getGlobalUse(gh).isEmpty()) {
                        skip_global = true;
                    }
                }
            }
            if (skip_global) {
                try _.writer.putGlobalVariable(gh, SpvGlobalVariable{
                    id: Word(0), handle_id: Word(0), var_type_id: Word(0), ptr_type_id: Word(0),
                    storage_class: mapStorageClass(gvar.space, _.writer.options.lang_version),
                    is_wrapped: false, needs_workgroup_init: false, is_used: false,
                });
            } else {
                * = try _.writer.writeGlobalVariable(ir_module, gh, gvar);
            }
            gvi += 1;
        }
    }

    /// Flushes accumulated capabilities, extensions, memory model, debug strings/names,
    /// and annotations into `logical_layout` sections in strict SPIR-V specification order.
    pub fn finalizeLogicalLayout(*_, has_entry_points: bool): void! {
        for (cap of _.writer.capabilities_used.items.items) {
            let inst = try Instruction.capability(_.writer.allocator, cap);
            defer inst.deinit(_.writer.allocator);
            try inst.toWords(_.writer.allocator, &_.writer.logical_layout.capabilities);
        }
        if (!has_entry_points && !_.writer.capabilities_used.contains(.Linkage)) {
            let inst = try Instruction.capability(_.writer.allocator, .Linkage);
            defer inst.deinit(_.writer.allocator);
            try inst.toWords(_.writer.allocator, &_.writer.logical_layout.capabilities);
        }

        for (ext of _.writer.extensions_used.items.items) {
            let inst = try Instruction.extension(_.writer.allocator, ext);
            defer inst.deinit(_.writer.allocator);
            try inst.toWords(_.writer.allocator, &_.writer.logical_layout.extensions);
        }

        const mem_model: MemoryModel = if (_.writer.capabilities_used.contains(.VulkanMemoryModel)) .Vulkan else .GLSL450;
        let mm_inst = try Instruction.memoryModel(_.writer.allocator, .Logical, mem_model);
        defer mm_inst.deinit(_.writer.allocator);
        try mm_inst.toWords(_.writer.allocator, &_.writer.logical_layout.memory_model);

        for (ds of _.writer.debug_strings.items) { try ds.toWords(_.writer.allocator, &_.writer.logical_layout.debugs); }
        if (_.writer.options.flags.contains(WriterFlags.DEBUG) || _.writer.options.flags.contains(WriterFlags.LABEL_VARYINGS)) {
            for (d of _.writer.debugs.items) { try d.toWords(_.writer.allocator, &_.writer.logical_layout.debugs); }
        }
        for (a of _.writer.annotations.items) { try a.toWords(_.writer.allocator, &_.writer.logical_layout.annotations); }
    }

    /// Writes the full logical layout for `ir_module`.
    pub fn writeLogicalLayout(
        *_,
        ir_module: *const Module,
        mod_info: *const ModuleInfo?,
        ep_index: usize?,
        debug_info: DebugInfo?,
    ): void! {
        try _.writeLogicalLayoutHeader(ir_module, mod_info, ep_index, debug_info);

        let i: usize = 0;
        while (i < ir_module.entry_points.items.len) {
            if (target_ep := ep_index) {
                if (target_ep != i) { i += 1; continue; }
            }
            const ep = &ir_module.entry_points.items[i];
            let ep_fi: *const FunctionInfo? = null;
            if (mi := mod_info) {
                if (i < mi.entry_point_infos.items.len) { ep_fi = &mi.entry_point_infos.items[i]; }
            }
            * = try _.writer.writeEntryPointWrapper(ir_module, ep, ep_fi, null);
            i += 1;
        }

        try _.finalizeLogicalLayout(ir_module.entry_points.items.len > 0);
    }

    /// Serializes `physical_layout` header + all `logical_layout` sections into `out`.
    pub fn assembleWords(*_, out: *std.ArrayListUnmanaged(Word)): void! {
        _.writePhysicalLayout();
        const total = 5 + _.writer.logical_layout.totalWords();
        try out.ensureUnusedCapacity(_.writer.allocator, total);
        try _.writer.physical_layout.inWords(_.writer.allocator, out);
        try _.writer.logical_layout.inWords(_.writer.allocator, out);
    }

    /// High-level module serialization entry point: resets writer state, resolves optional
    /// `PipelineOptions`, writes logical + physical layouts, and appends all SPIR-V words to `out`.
    pub fn writeModule(
        *_,
        ir_module: *const Module,
        mod_info: *const ModuleInfo?,
        pipeline_options: PipelineOptions?,
        debug_info: DebugInfo?,
        out: *std.ArrayListUnmanaged(Word),
    ): void! {
        try _.writer.reset();

        let ep_index: usize? = null;
        if (po := pipeline_options) {
            if (found := ir_module.findEntryPoint(po.entry_point, po.shader_stage)) {
                ep_index = found;
            } else {
                return error.EntryPointNotFound;
            }
        }

        try _.writeLogicalLayout(ir_module, mod_info, ep_index, debug_info);
        try _.assembleWords(out);
    }

    // ── Bridges into `back_spv_index.cp` & `back_spv_image.cp` ───────────────

    /// Builds a `BoundsCheckConsts` struct populated with deduplicated SPIR-V type/constant IDs
    /// for use by `back_spv_index.cp` bounds-checking helpers.
    pub fn buildBoundsCheckConsts(*_): BoundsCheckConsts! {
        try _.writer.ensureGlslExtEmitted();
        return BoundsCheckConsts{
            u32_type_id: try _.writer.getU32TypeId(),
            bool_type_id: try _.writer.getBoolTypeId(),
            zero_u32_id: try _.writer.getConstantU32(0),
            one_u32_id: try _.writer.getConstantU32(1),
            glsl_ext_id: _.writer.glsl_ext_id,
        };
    }

    /// Builds an `ImageTypeContext` populated with deduplicated SPIR-V scalar/vector type IDs
    /// and numeric constants for use by `back_spv_image.cp` sampling/load/store/query helpers.
    pub fn buildImageTypeContext(*_): ImageTypeContext! {
        try _.writer.ensureGlslExtEmitted();
        return ImageTypeContext{
            bool_type_id: try _.writer.getBoolTypeId(),
            u32_type_id: try _.writer.getU32TypeId(),
            i32_type_id: try _.writer.getI32TypeId(),
            f32_type_id: try _.writer.getF32TypeId(),
            vec2_u32_type_id: try _.writer.getVecTypeId(.Bi, Scalar.U32),
            vec3_u32_type_id: try _.writer.getVecTypeId(.Tri, Scalar.U32),
            vec4_u32_type_id: try _.writer.getVecTypeId(.Quad, Scalar.U32),
            vec2_i32_type_id: try _.writer.getVecTypeId(.Bi, Scalar.I32),
            vec3_i32_type_id: try _.writer.getVecTypeId(.Tri, Scalar.I32),
            vec4_i32_type_id: try _.writer.getVecTypeId(.Quad, Scalar.I32),
            vec2_f32_type_id: try _.writer.getVecTypeId(.Bi, Scalar.F32),
            vec3_f32_type_id: try _.writer.getVecTypeId(.Tri, Scalar.F32),
            vec4_f32_type_id: try _.writer.getVecTypeId(.Quad, Scalar.F32),
            zero_u32_id: try _.writer.getConstantU32(0),
            one_u32_id: try _.writer.getConstantU32(1),
            zero_i32_id: try _.writer.getConstantI32(0),
            zero_f32_id: try _.writer.getConstantF32(0.0),
            half_f32_id: try _.writer.getConstantF32(0.5),
            one_f32_id: try _.writer.getConstantF32(1.0),
            glsl_ext_id: _.writer.glsl_ext_id,
        };
    }
}

