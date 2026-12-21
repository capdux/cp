// HLSL backend top-level writer: module declarations, immediates/push-constants,
// wrapped helper emission, structs, globals, cbuffer/SRV/UAV/sampler bindings,
// entry point I/O interfaces, statements, reflection info, and `writeHlslString`.
// Ported from `naga-31.0.1/src/back/hlsl/{writer,immediates}.rs`.

const std = @import("std");
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import { KeywordSet, CaseInsensitiveKeywordSet } from "./keywords.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    ArraySize,
    AddressSpace,
    BuiltIn,
    Binding,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    ResourceBinding,
    StructMember,
} from "./ir_types.cp";
import {
    Expression,
    Literal,
    Constant,
    Override,
    GlobalVariable,
    LocalVariable,
    UnaryOperator,
    BinaryOperator,
    AtomicFunction,
    MathFunction,
} from "./ir_expr.cp";
import {
    Block,
    Statement,
    SwitchCase,
    SwitchValue,
    Function,
    FunctionArgument,
    FunctionResult,
    EntryPoint,
    Module,
    ShaderStage,
    Barrier,
    EarlyDepthTest,
    ConservativeDepth,
} from "./ir_stmt.cp";
import { Namer, NameKey, NameMap, EntryPointIndex } from "./proc_namer.cp";
import { Layouter } from "./proc_layouter.cp";
import { BoundsCheckPolicies } from "./proc_emitter.cp";
import {
    Level,
    INDENT,
    NeedBakeExpressions,
    FunctionType,
    FunctionCtx,
    ContinueCtx,
} from "./back_common.cp";
import { FunctionInfo, ModuleInfo } from "./valid_types.cp";
import {
    RESERVED_PREFIXES,
    SPECIAL_CBUF_TYPE,
    SPECIAL_CBUF_VAR,
    SPECIAL_FIRST_VERTEX,
    SPECIAL_FIRST_INSTANCE,
    SPECIAL_OTHER,
    LOCATION_SEMANTIC,
    SAMPLER_HEAP_VAR,
    COMPARISON_SAMPLER_HEAP_VAR,
    EXTERNAL_TEXTURE_PARAMS_TYPE,
    DYNAMIC_STORAGE_BUFFER_OFFSETS_PREFIX,
    hlslReservedKeywordSet,
    hlslCaseInsensitiveKeywordSet,
    ShaderModel,
    BindTarget,
    Options,
    PipelineOptions,
    EntryPointError,
    EntryPointBinding,
    EntryPointNameResult,
    ReflectionInfo,
    Wrapped,
    EpStructMember,
    EntryPointInterface,
    EntryPointIoEntry,
    ImmediateRawNameEntry,
} from "./back_hlsl_types.cp";
import {
    scalarToHlslStr,
    vectorSizeU32,
    writeHlslImageType,
    writeHlslRegisterBinding,
    writeHlslSemantic,
    writeHlslBindingModifiers,
    writeHlslMemoryDecorations,
    writeHlslStorageBufferType,
    writeHlslMatrixType,
    typeInnerIsMatCx2,
    typeInnerSizeHlsl,
} from "./back_hlsl_conv.cp";
import {
    writeHlslTypePrefix,
    writeHlslTypeArraySuffix,
    writeWrappedArrayLengthFunction,
    writeWrappedZeroValueFunction,
    writeWrappedConstructorFunction,
    writeExternalTextureParamsStruct,
    writeWrappedImageLoadFunction,
    writeWrappedImageSampleFunction,
    writeWrappedImageQueryFunction,
    writeWrappedMathFunction,
    writeWrappedUnaryOp,
    writeWrappedBinaryOp,
    writeWrappedCast,
    writeWrappedBitcast,
    writeSamplerHeaps,
    writeWrappedSamplerBuffer,
} from "./back_hlsl_help.cp";
import {
    writeWrappedStructMatrixGetFunction,
    writeWrappedStructMatrixSetFunction,
    writeWrappedStructMatrixSetVecFunction,
    writeWrappedStructMatrixSetScalarFunction,
    writeMatCx2TypedefAndFunctions,
    writeGlobalImmediate,
    writeImmediateUnpackStmts,
} from "./back_hlsl_help_mat_ray.cp";
import {
    RayQueryHelperFlags,
    writeAllRayQueryHelpers,
    NestedEntryPointArgs,
    MeshShaderInterface,
    buildMeshShaderInterface,
    writeMeshShaderOutputStructs,
    writeMeshShaderWrapper,
    writeTaskShaderWrapper,
} from "./back_hlsl_ray_mesh.cp";
import {
    HLSL_BAKE_PREFIX,
    HlslBakedName,
    hlslAppendFmt,
    writeHlslIndent,
    writeHlslDefaultInit,
    writeHlslValueType,
    writeHlslConstExpr,
    HlslExprEmitter,
} from "./back_hlsl_writer_expr.cp";

// ============================================================================
// Immediates (Push Constants) Subsystem (from `back/hlsl/immediates.rs`)
// ============================================================================

/// Writes the raw `cbuffer` declaration for an `AddressSpace.Immediate` global variable
/// and records its raw cbuffer name for entry-point unpacking.
/// Mirrors `Writer::write_global_immediate` in `back/hlsl/immediates.rs`.
pub fn writeHlslGlobalImmediateCbuffer(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, options: *const Options,
    global_handle: Handle(GlobalVariable), raw_name: string, var_name: string,
    names: *const NameMap,
): void! {
    const gv = module.global_variables.get(global_handle);
    const total_bytes = try typeInnerSizeHlsl(module.types.get(gv.ty).inner, module);
    const bt = options.immediates_target ?? BindTarget.init(0, 0);

    try writeGlobalImmediate(allocator, out, raw_name, total_bytes, bt);

    // Emit static local variable that receives the unpacked immediate data at entry point start
    try out.appendSlice(allocator, "static ");
    try writeHlslTypePrefix(allocator, out, module, names, gv.ty);
    try hlslAppendFmt(allocator, out, " {s}", .{var_name});
    try writeHlslTypeArraySuffix(allocator, out, module, gv.ty);
    try out.appendSlice(allocator, ";\n\n");
}

/// Writes the entry-point prologue statements that unpack all `AddressSpace.Immediate`
/// raw cbuffer words into their corresponding typed `static` global variables.
/// Mirrors `Writer::write_immediates_initialization` in `back/hlsl/immediates.rs`.
pub fn writeHlslImmediatesInitPrologue(
    allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    module: *const Module, names: *const NameMap,
    immediate_entries: []const ImmediateRawNameEntry, level: Level,
): void! {
    for (entry of immediate_entries) {
        const gv = module.global_variables.get(entry.handle);
        const var_name = names.get(.GlobalVariable(entry.handle)) ?? "_immediates";
        try writeImmediateUnpackStmts(
            allocator, out, module, names, entry.raw_name, var_name, gv.ty, 0, level,
        );
    }
}

// ============================================================================
// HlslWriter — Top-Level HLSL Module & Entry Point Writer
// ============================================================================

/// HLSL source code generator translating a validated Naga `Module` + `ModuleInfo`
/// into HLSL (Shader Model 5.0 through 6.9).
/// Mirrors `naga::back::hlsl::Writer`.
pub struct HlslWriter {
    out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    body_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty,
    options: Options,
    pipeline_options: PipelineOptions,
    policies: BoundsCheckPolicies,
    namer: Namer = Namer.init(),
    names: NameMap = NameMap.init(),
    layouter: Layouter = Layouter.init(),
    wrapped: Wrapped = Wrapped.init(),
    ray_helpers: RayQueryHelperFlags = RayQueryHelperFlags.empty(),
    need_bake_expressions: NeedBakeExpressions = NeedBakeExpressions.init(),
    baked_names: std.ArrayListUnmanaged(HlslBakedName) = std.ArrayListUnmanaged(HlslBakedName).empty,
    continue_ctx: ContinueCtx = ContinueCtx.init(),
    entry_point_io: std.ArrayListUnmanaged(EntryPointIoEntry) = std.ArrayListUnmanaged(EntryPointIoEntry).empty,
    immediate_raw_names: std.ArrayListUnmanaged(ImmediateRawNameEntry) = std.ArrayListUnmanaged(ImmediateRawNameEntry).empty,
    needs_special_constants: bool = false,
    needs_external_texture_params: bool = false,
    needs_sampler_heaps: bool = false,
    loop_bound_counter: u32 = 0,

    /// Creates a new `HlslWriter` with the given `options`, `pipeline_options`, and `policies`.
    /// Mirrors `Writer::new`.
    pub static fn init(
        options: Options,
        pipeline_options: PipelineOptions,
        policies: BoundsCheckPolicies,
    ): HlslWriter {
        return HlslWriter{
            out: std.ArrayListUnmanaged(u8).empty,
            body_buf: std.ArrayListUnmanaged(u8).empty,
            options: options,
            pipeline_options: pipeline_options,
            policies: policies,
            namer: Namer.init(),
            names: NameMap.init(),
            layouter: Layouter.init(),
            wrapped: Wrapped.init(),
            ray_helpers: RayQueryHelperFlags.empty(),
            need_bake_expressions: NeedBakeExpressions.init(),
            baked_names: std.ArrayListUnmanaged(HlslBakedName).empty,
            continue_ctx: ContinueCtx.init(),
            entry_point_io: std.ArrayListUnmanaged(EntryPointIoEntry).empty,
            immediate_raw_names: std.ArrayListUnmanaged(ImmediateRawNameEntry).empty,
            needs_special_constants: false,
            needs_external_texture_params: false,
            needs_sampler_heaps: false,
            loop_bound_counter: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.clearBakedNames(allocator);
        _.baked_names.deinit(allocator);
        for (*e of _.entry_point_io.items) {
            e.interface.deinit(allocator);
        }
        _.entry_point_io.deinit(allocator);
        for (imm of _.immediate_raw_names.items) {
            unsafe { allocator.free(imm.raw_name); }
        }
        _.immediate_raw_names.deinit(allocator);
        _.wrapped.deinit(allocator);
        _.need_bake_expressions.deinit(allocator);
        _.continue_ctx.deinit(allocator);
        _.layouter.deinit(allocator);
        _.names.deinit(allocator);
        _.namer.deinit(allocator);
        _.body_buf.deinit(allocator);
        _.out.deinit(allocator);
    }

    fn clearBakedNames(*_, allocator: std.mem.Allocator) {
        for (e of _.baked_names.items) {
            unsafe { allocator.free(e.name); }
        }
        _.baked_names.clearRetainingCapacity();
    }

    fn registerBakedName(*_, allocator: std.mem.Allocator, handle: Handle(Expression), name: []u8): void! {
        for (*e of _.baked_names.items) {
            if (e.handle.eql(handle)) {
                unsafe { allocator.free(e.name); }
                e.name = name;
                return;
            }
        }
        try _.baked_names.append(allocator, HlslBakedName{ handle: handle, name: name });
    }

    /// Consumes the internal output buffer and returns the generated HLSL source slice.
    pub fn finish(*_, allocator: std.mem.Allocator): ([]u8)! {
        return _.out.toOwnedSlice(allocator);
    }

    /// Resets namer, layouter, and per-module state for `module`.
    /// Mirrors `Writer::reset`.
    fn reset(*_, allocator: std.mem.Allocator, module: *const Module): void! {
        _.names.clear(allocator);
        _.wrapped.clear(allocator);
        _.clearBakedNames(allocator);
        _.need_bake_expressions.clear();
        _.ray_helpers = RayQueryHelperFlags.empty();
        _.needs_special_constants = false;
        _.needs_external_texture_params = false;
        _.needs_sampler_heaps = false;
        _.loop_bound_counter = 0;

        for (*e of _.entry_point_io.items) {
            e.interface.deinit(allocator);
        }
        _.entry_point_io.clearRetainingCapacity();
        for (imm of _.immediate_raw_names.items) {
            unsafe { allocator.free(imm.raw_name); }
        }
        _.immediate_raw_names.clearRetainingCapacity();

        const kw = try hlslReservedKeywordSet(allocator);
        const ci_kw = try hlslCaseInsensitiveKeywordSet(allocator);
        try _.namer.reset(
            allocator,
            module,
            kw,
            KeywordSet.empty(),
            ci_kw,
            RESERVED_PREFIXES,
            &_.names,
        );
        try _.layouter.update(allocator, &module.types);
    }

    fn makeExprEmitter(*_, module: *const Module, info: *const ModuleInfo): HlslExprEmitter {
        return HlslExprEmitter{
            module: module,
            info: info,
            options: &_.options,
            policies: _.policies,
            names: &_.names,
            wrapped: &_.wrapped,
            ray_helpers: &_.ray_helpers,
            need_bake: &_.need_bake_expressions,
            baked_names: &_.baked_names,
            continue_ctx: &_.continue_ctx,
        };
    }

    // ------------------------------------------------------------------------
    // Main Entry Point (`write`)
    // ------------------------------------------------------------------------

    /// Translates `module` (validated as `info`) into HLSL source code and returns `ReflectionInfo`.
    /// Mirrors `Writer::write`.
    pub fn write(
        *_, allocator: std.mem.Allocator, module: *const Module, info: *const ModuleInfo,
    ): ReflectionInfo! {
        try _.reset(allocator, module);
        _.out.clearRetainingCapacity();
        _.body_buf.clearRetainingCapacity();

        // 1. Pre-scan module for special constants, external textures, and sampler heaps
        _.scanModuleRequirements(module);

        // 2. Emit module body into `body_buf` first so on-demand wrapped helpers discovered
        //    during expression/statement emission can be prepended cleanly in `out`.

        // 2a. Emit struct definitions
        let ty_idx: usize = 0;
        while (ty_idx < module.types.len()) {
            const th = Handle(Type).fromU32(u32(ty_idx));
            const ty = module.types.get(th);
            switch (ty.inner) {
                .Struct { members } => try _.writeStruct(allocator, &_.body_buf, module, th, members),
                else => {},
            }
            ty_idx += 1;
        }

        // 2b. Emit global constants & overrides
        let c_idx: usize = 0;
        while (c_idx < module.constants.len()) {
            const ch = Handle(Constant).fromU32(u32(c_idx));
            try _.writeGlobalConstant(allocator, &_.body_buf, module, ch);
            c_idx += 1;
        }
        let ov_idx: usize = 0;
        while (ov_idx < module.overrides.len()) {
            const oh = Handle(Override).fromU32(u32(ov_idx));
            try _.writeOverrideDecl(allocator, &_.body_buf, module, oh);
            ov_idx += 1;
        }
        if (module.constants.len() > 0 || module.overrides.len() > 0) {
            try _.body_buf.append(allocator, '\n');
        }

        // 2c. Emit dynamic storage buffer offset cbuffers if configured
        try _.writeDynamicStorageBufferOffsetsCbuffers(allocator, &_.body_buf);

        // 2d. Emit global variables (cbuffer, ByteAddressBuffer, Texture, Sampler, groupshared, static, Immediate)
        let gv_idx: usize = 0;
        while (gv_idx < module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            try _.writeGlobal(allocator, &_.body_buf, module, gh);
            gv_idx += 1;
        }

        // 2e. Emit helper functions
        let fn_idx: usize = 0;
        while (fn_idx < module.functions.len()) {
            const fh = Handle(Function).fromU32(u32(fn_idx));
            const func = module.functions.get(fh);
            const finfo = info.getFunction(fh);
            try _.writeFunction(allocator, &_.body_buf, module, info, FunctionType.Function(fh), func, finfo);
            fn_idx += 1;
        }

        // 2f. Emit entry points (filtered by `pipeline_options.entry_point` if set)
        let refl = ReflectionInfo.init();
        let ep_idx: usize = 0;
        while (ep_idx < module.entry_points.items.len) {
            const ep = &module.entry_points.items[ep_idx];
            const should_emit = _.shouldEmitEntryPoint(ep);
            if (should_emit) {
                const ep_i = EntryPointIndex(ep_idx);
                const ep_name = _.names.get(.EntryPoint(ep_i)) ?? ep.name;
                const ep_info = info.getEntryPoint(ep_i);
                try _.writeEntryPoint(allocator, &_.body_buf, module, info, ep_i, ep, ep_info);
                const owned_name = try unsafe { allocator.dupe(u8, ep_name) };
                try refl.entry_point_names.append(allocator, EntryPointNameResult.Ok(owned_name));
            } else {
                try refl.entry_point_names.append(allocator, EntryPointNameResult.Err(.NonMatchingEntryPoint));
            }
            ep_idx += 1;
        }

        // 3. Assemble final HLSL output:
        //    - Special constants cbuffer (`NagaConstants`)
        //    - External texture params struct
        //    - Sampler heaps (when binding-map uses sampler heaps)
        //    - All on-demand wrapped helper functions (ZeroValue, Construct, Math, Image, Ray, etc.)
        //    - Module body (`body_buf`)
        if (_.needs_special_constants) {
            try _.writeSpecialConstantsCbuffer(allocator, &_.out);
        }
        if (_.needs_external_texture_params) {
            try writeExternalTextureParamsStruct(allocator, &_.out);
        }
        if (_.needs_sampler_heaps) {
            if (heaps := _.options.sampler_heap_target) {
                try writeSamplerHeaps(allocator, &_.out, heaps);
            }
        }
        try _.writeAllWrappedHelpers(allocator, &_.out, module);
        try writeAllRayQueryHelpers(
            allocator, &_.out, module, &_.names, &_.ray_helpers, _.options.ray_query_initialization_tracking,
        );
        try _.out.appendSlice(allocator, _.body_buf.items);

        return refl;
    }

    fn shouldEmitEntryPoint(ep: *const EntryPoint): bool {
        if (sel := _.pipeline_options.entry_point) {
            return ep.stage == sel.stage && std.mem.eql(u8, ep.name, sel.name);
        }
        return true;
    }

    /// Scans the module to detect whether `NagaConstants`, external textures, or sampler heaps are needed.
    fn scanModuleRequirements(*_, module: *const Module) {
        for (ep of module.entry_points.items) {
            if (_.hasOffsetBuiltIn(module, ep)) {
                _.needs_special_constants = true;
            }
        }
        let gv_idx: usize = 0;
        while (gv_idx < module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            const gv = module.global_variables.get(gh);
            switch (module.types.get(gv.ty).inner) {
                .Image { class: img_class } => switch (img_class) {
                    .External => { _.needs_external_texture_params = true; },
                    else => {},
                },
                .Sampler => {
                    if (_.options.sampler_heap_target != null) {
                        _.needs_sampler_heaps = true;
                    }
                },
                else => {},
            }
            gv_idx += 1;
        }
    }

    /// Returns true if `ep` uses `VertexIndex`, `InstanceIndex`, or `NumWorkGroups`
    /// requiring the `NagaConstants` special cbuffer.
    /// Mirrors `Writer::has_offset_builtin`.
    fn hasOffsetBuiltIn(module: *const Module, ep: *const EntryPoint): bool {
        for (arg of ep.function.arguments.items) {
            if (b := arg.binding) {
                if (bindingNeedsSpecialConstants(b)) return true;
            }
            switch (module.types.get(arg.ty).inner) {
                .Struct { members } => {
                    for (m of members) {
                        if (b := m.binding) {
                            if (bindingNeedsSpecialConstants(b)) return true;
                        }
                    }
                },
                else => {},
            }
        }
        return false;
    }

    // ------------------------------------------------------------------------
    // Special CBuffers & Wrapped Helper Emission
    // ------------------------------------------------------------------------

    /// Emits the `NagaConstants` cbuffer for `first_vertex`, `first_instance`, and `other`.
    fn writeSpecialConstantsCbuffer(*_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): void! {
        try hlslAppendFmt(
            allocator, out,
            "struct {s} {{\n    int {s};\n    int {s};\n    uint {s};\n}};\n",
            .{ SPECIAL_CBUF_TYPE, SPECIAL_FIRST_VERTEX, SPECIAL_FIRST_INSTANCE, SPECIAL_OTHER },
        );
        try hlslAppendFmt(allocator, out, "ConstantBuffer<{s}> {s}", .{ SPECIAL_CBUF_TYPE, SPECIAL_CBUF_VAR });
        if (bt := _.options.special_constants_binding) {
            try out.appendSlice(allocator, " : ");
            try writeHlslRegisterBinding(allocator, out, 'b', bt.register, bt.space);
        }
        try out.appendSlice(allocator, ";\n\n");
    }

    /// Emits `cbuffer __dynamic_buffer_offsets_*` declarations for dynamic storage buffer offsets.
    fn writeDynamicStorageBufferOffsetsCbuffers(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
    ): void! {
        for (entry of _.options.dynamic_storage_buffer_offsets_targets.entries.items) {
            const count = entry.target.size;
            if (count == 0) continue;
            try hlslAppendFmt(
                allocator, out,
                "struct {s}_{d}_ty {{\n",
                .{ DYNAMIC_STORAGE_BUFFER_OFFSETS_PREFIX, entry.group },
            );
            let i: u32 = 0;
            while (i < count) {
                try hlslAppendFmt(allocator, out, "    uint _{d};\n", .{i});
                i += 1;
            }
            try hlslAppendFmt(
                allocator, out,
                "}};\nConstantBuffer<{s}_{d}_ty> {s}_{d} : ",
                .{ DYNAMIC_STORAGE_BUFFER_OFFSETS_PREFIX, entry.group, DYNAMIC_STORAGE_BUFFER_OFFSETS_PREFIX, entry.group },
            );
            try writeHlslRegisterBinding(allocator, out, 'b', entry.target.register, entry.target.space);
            try out.appendSlice(allocator, ";\n\n");
        }
    }

    /// Emits all on-demand wrapped helper functions accumulated in `_.wrapped`.
    fn writeAllWrappedHelpers(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), module: *const Module,
    ): void! {
        let emitted = Wrapped.init();
        defer emitted.deinit(allocator);
        for (wzv of _.wrapped.zero_values.items) {
            try writeWrappedZeroValueFunction(allocator, out, &emitted, wzv.ty, module, &_.names);
        }
        for (wal of _.wrapped.array_lengths.items) {
            try writeWrappedArrayLengthFunction(allocator, out, &emitted, wal);
        }
        for (wc of _.wrapped.constructors.items) {
            try writeWrappedConstructorFunction(allocator, out, &emitted, wc.ty, module, &_.names);
        }
        for (wil of _.wrapped.image_loads.items) {
            try writeWrappedImageLoadFunction(allocator, out, &emitted, wil);
        }
        for (wis of _.wrapped.image_samples.items) {
            try writeWrappedImageSampleFunction(allocator, out, &emitted, wis);
        }
        for (wiq of _.wrapped.image_queries.items) {
            try writeWrappedImageQueryFunction(allocator, out, &emitted, wiq);
        }
        for (wmf of _.wrapped.math_functions.items) {
            try writeWrappedMathFunction(allocator, out, &emitted, wmf);
        }
        for (wuo of _.wrapped.unary_ops.items) {
            try writeWrappedUnaryOp(allocator, out, &emitted, wuo);
        }
        for (wbo of _.wrapped.binary_ops.items) {
            try writeWrappedBinaryOp(allocator, out, &emitted, wbo);
        }
        for (wcast of _.wrapped.casts.items) {
            try writeWrappedCast(allocator, out, &emitted, wcast);
        }
        for (wbc of _.wrapped.bitcasts.items) {
            try writeWrappedBitcast(allocator, out, &emitted, wbc);
        }
        for (wmc of _.wrapped.mat_cx2s.items) {
            try writeMatCx2TypedefAndFunctions(allocator, out, &emitted, wmc.columns);
        }
        for (wma of _.wrapped.struct_matrix_accesses.items) {
            switch (wma.kind) {
                .Get => try writeWrappedStructMatrixGetFunction(allocator, out, &emitted, wma.ty, wma.member_index, module, &_.names),
                .Set => try writeWrappedStructMatrixSetFunction(allocator, out, &emitted, wma.ty, wma.member_index, module, &_.names),
                .SetVec => try writeWrappedStructMatrixSetVecFunction(allocator, out, &emitted, wma.ty, wma.member_index, module, &_.names),
                .SetScalar => try writeWrappedStructMatrixSetScalarFunction(allocator, out, &emitted, wma.ty, wma.member_index, module, &_.names),
            }
        }
        for (sib of _.wrapped.sampler_index_buffers.items) {
            try writeWrappedSamplerBuffer(allocator, out, &emitted, sib);
        }
    }

    // ------------------------------------------------------------------------
    // Structs, Constants, Overrides & Global Variables
    // ------------------------------------------------------------------------

    /// Emits an HLSL `struct` declaration with proper member types and array suffixes.
    /// Mirrors `Writer::write_struct`.
    fn writeStruct(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, ty: Handle(Type), members: []const StructMember,
    ): void! {
        const name = _.names.get(.Type(ty)) ?? "_Struct";
        try hlslAppendFmt(allocator, out, "struct {s} {{\n", .{name});
        let m_idx: u32 = 0;
        while (m_idx < members.len) {
            const m = members[m_idx];
            const m_name = _.names.get(.StructMember { ty: ty, member: m_idx }) ?? "_m";
            try out.appendSlice(allocator, INDENT);
            const m_inner = module.types.get(m.ty).inner;
            if (typeInnerIsMatCx2(m_inner)) {
                // In HLSL cbuffers/structs, `floatCx2` has 16-byte row alignment; emit `__matCx2` wrapper
                const cols = switch (m_inner) {
                    .Matrix { columns } => vectorSizeU32(columns),
                    else => 2,
                };
                try hlslAppendFmt(allocator, out, "__mat{d}x2 {s};\n", .{ cols, m_name });
            } else {
                try writeHlslTypePrefix(allocator, out, module, &_.names, m.ty);
                try hlslAppendFmt(allocator, out, " {s}", .{m_name});
                try writeHlslTypeArraySuffix(allocator, out, module, m.ty);
                try out.appendSlice(allocator, ";\n");
            }
            m_idx += 1;
        }
        try out.appendSlice(allocator, "};\n\n");
    }

    /// Emits a `static const` global constant declaration.
    /// Mirrors `Writer::write_global_constant`.
    fn writeGlobalConstant(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, handle: Handle(Constant),
    ): void! {
        const c = module.constants.get(handle);
        const name = _.names.get(.Constant(handle)) ?? return;
        try out.appendSlice(allocator, "static const ");
        try writeHlslTypePrefix(allocator, out, module, &_.names, c.ty);
        try hlslAppendFmt(allocator, out, " {s}", .{name});
        try writeHlslTypeArraySuffix(allocator, out, module, c.ty);
        try out.appendSlice(allocator, " = ");
        try writeHlslConstExpr(allocator, out, module, &_.names, c.init);
        try out.appendSlice(allocator, ";\n");
    }

    /// Emits a `static const` declaration for a pipeline `Override`.
    fn writeOverrideDecl(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, handle: Handle(Override),
    ): void! {
        const ov = module.overrides.get(handle);
        const name = _.names.get(.Override(handle)) ?? return;
        try out.appendSlice(allocator, "static const ");
        try writeHlslTypePrefix(allocator, out, module, &_.names, ov.ty);
        try hlslAppendFmt(allocator, out, " {s} = ", .{name});
        if (init_h := ov.init) {
            try writeHlslConstExpr(allocator, out, module, &_.names, init_h);
        } else {
            try writeHlslDefaultInit(allocator, out, module, &_.names, ov.ty);
        }
        try out.appendSlice(allocator, ";\n");
    }

    /// Emits an HLSL global variable declaration (`cbuffer`, `ByteAddressBuffer`, `RWByteAddressBuffer`,
    /// `Texture*`, `RWTexture*`, `SamplerState`, `RaytracingAccelerationStructure`, `groupshared`, `static`, `Immediate`).
    /// Mirrors `Writer::write_global`.
    fn writeGlobal(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, handle: Handle(GlobalVariable),
    ): void! {
        const gv = module.global_variables.get(handle);
        const name = _.names.get(.GlobalVariable(handle)) ?? "_global";
        const ty_inner = module.types.get(gv.ty).inner;
        const bt: BindTarget? = if (rb := gv.binding) _.options.resolveResourceBinding(rb) else null;

        switch (gv.space) {
            .Uniform => {
                try hlslAppendFmt(allocator, out, "cbuffer {s}", .{name});
                if (target := bt) {
                    try out.appendSlice(allocator, " : ");
                    try writeHlslRegisterBinding(allocator, out, 'b', target.register, target.space);
                }
                try out.appendSlice(allocator, " {\n    ");
                try writeHlslTypePrefix(allocator, out, module, &_.names, gv.ty);
                try hlslAppendFmt(allocator, out, " {s}", .{name});
                try writeHlslTypeArraySuffix(allocator, out, module, gv.ty);
                try out.appendSlice(allocator, ";\n};\n\n");
            },
            .Storage { access } => {
                try writeHlslMemoryDecorations(allocator, out, gv.memory_decorations);
                try writeHlslStorageBufferType(allocator, out, access);
                try hlslAppendFmt(allocator, out, " {s}", .{name});
                if (target := bt) {
                    const reg_ty: u8 = if (access.contains(StorageAccess.STORE)) 'u' else 't';
                    try out.appendSlice(allocator, " : ");
                    try writeHlslRegisterBinding(allocator, out, reg_ty, target.register, target.space);
                }
                try out.appendSlice(allocator, ";\n");
            },
            .Immediate => {
                const raw_name = try std.fmt.allocPrint(allocator, "{s}_raw", .{name});
                try _.immediate_raw_names.append(allocator, ImmediateRawNameEntry{
                    handle: handle,
                    raw_name: raw_name,
                });
                try writeHlslGlobalImmediateCbuffer(
                    allocator, out, module, &_.options, handle, raw_name, name, &_.names,
                );
            },
            .Handle => {
                try _.writeHandleGlobal(allocator, out, module, gv, name, ty_inner, bt);
            },
            .WorkGroup => {
                try out.appendSlice(allocator, "groupshared ");
                try writeHlslTypePrefix(allocator, out, module, &_.names, gv.ty);
                try hlslAppendFmt(allocator, out, " {s}", .{name});
                try writeHlslTypeArraySuffix(allocator, out, module, gv.ty);
                try out.appendSlice(allocator, ";\n");
            },
            .Private => {
                try out.appendSlice(allocator, "static ");
                try writeHlslTypePrefix(allocator, out, module, &_.names, gv.ty);
                try hlslAppendFmt(allocator, out, " {s}", .{name});
                try writeHlslTypeArraySuffix(allocator, out, module, gv.ty);
                if (init_h := gv.init) {
                    try out.appendSlice(allocator, " = ");
                    try writeHlslConstExpr(allocator, out, module, &_.names, init_h);
                } else {
                    try out.appendSlice(allocator, " = ");
                    try writeHlslDefaultInit(allocator, out, module, &_.names, gv.ty);
                }
                try out.appendSlice(allocator, ";\n");
            },
            .TaskPayload => {
                try out.appendSlice(allocator, "groupshared ");
                try writeHlslTypePrefix(allocator, out, module, &_.names, gv.ty);
                try hlslAppendFmt(allocator, out, " {s}", .{name});
                try writeHlslTypeArraySuffix(allocator, out, module, gv.ty);
                try out.appendSlice(allocator, ";\n");
            },
            else => {},
        }
    }

    /// Writes a resource handle global (`Texture*`, `RWTexture*`, `SamplerState`, `RaytracingAccelerationStructure`).
    fn writeHandleGlobal(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, gv: *const GlobalVariable, name: string,
        ty_inner: TypeInner, bt: BindTarget?,
    ): void! {
        switch (ty_inner) {
            .Image { dim, arrayed, class: img_class } => {
                try writeHlslImageType(allocator, out, dim, arrayed, img_class);
                try hlslAppendFmt(allocator, out, " {s}", .{name});
                if (target := bt) {
                    const reg_ty: u8 = switch (img_class) {
                        .Storage { access } => if (access.contains(StorageAccess.STORE)) 'u' else 't',
                        else => 't',
                    };
                    try out.appendSlice(allocator, " : ");
                    try writeHlslRegisterBinding(allocator, out, reg_ty, target.register, target.space);
                }
                try out.appendSlice(allocator, ";\n");
            },
            .Sampler { comparison } => {
                try out.appendSlice(allocator, if (comparison) "SamplerComparisonState " else "SamplerState ");
                try out.appendSlice(allocator, name);
                if (target := bt) {
                    try out.appendSlice(allocator, " : ");
                    try writeHlslRegisterBinding(allocator, out, 's', target.register, target.space);
                }
                try out.appendSlice(allocator, ";\n");
            },
            .AccelerationStructure => {
                try hlslAppendFmt(allocator, out, "RaytracingAccelerationStructure {s}", .{name});
                if (target := bt) {
                    try out.appendSlice(allocator, " : ");
                    try writeHlslRegisterBinding(allocator, out, 't', target.register, target.space);
                }
                try out.appendSlice(allocator, ";\n");
            },
            .BindingArray { base, size } => {
                const base_inner = module.types.get(base).inner;
                switch (base_inner) {
                    .Image { dim, arrayed, class: img_class } => try writeHlslImageType(allocator, out, dim, arrayed, img_class),
                    .Sampler { comparison } => try out.appendSlice(allocator, if (comparison) "SamplerComparisonState" else "SamplerState"),
                    else => try writeHlslTypePrefix(allocator, out, module, &_.names, base),
                }
                try hlslAppendFmt(allocator, out, " {s}", .{name});
                switch (size) {
                    .Constant => |n| try hlslAppendFmt(allocator, out, "[{d}]", .{n}),
                    else => try out.appendSlice(allocator, "[]"),
                }
                if (target := bt) {
                    const reg_ty: u8 = switch (base_inner) {
                        .Sampler => 's',
                        else => 't',
                    };
                    try out.appendSlice(allocator, " : ");
                    try writeHlslRegisterBinding(allocator, out, reg_ty, target.register, target.space);
                }
                try out.appendSlice(allocator, ";\n");
            },
            else => {
                * = gv;
            },
        }
    }

    // ------------------------------------------------------------------------
    // Expressions-to-Bake Analysis (`updateExpressionsToBake`)
    // ------------------------------------------------------------------------

    /// Populates `need_bake_expressions` and `baked_names` for `func`.
    /// Mirrors `Writer::update_expressions_to_bake`.
    fn updateExpressionsToBake(
        *_, allocator: std.mem.Allocator, func: *const Function, finfo: *const FunctionInfo,
    ): void! {
        _.need_bake_expressions.clear();
        _.clearBakedNames(allocator);

        let e_idx: usize = 0;
        while (e_idx < func.expressions.len()) {
            const eh = Handle(Expression).fromU32(u32(e_idx));
            const expr = func.expressions.get(eh);
            const ref_count = finfo.expressions.items[e_idx].ref_count;

            const min_ref_count: usize = switch (expr) {
                .Literal | .Constant | .Override | .FunctionArgument | .GlobalVariable | .LocalVariable => 999999,
                .Load | .Access | .AccessIndex => 2,
                .ImageSample | .ImageLoad | .ImageQuery => 1,
                .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .RayQueryProceedResult | .SubgroupBallotResult | .SubgroupOperationResult => 999999,
                else => 2,
            };

            if (ref_count >= min_ref_count || func.named_expressions.get(eh) != null) {
                if (!expr.needsPreEmit()) {
                    try _.need_bake_expressions.insert(allocator, eh);
                    const baked_name = if (user_nm := func.named_expressions.get(eh))
                        try std.fmt.allocPrint(allocator, "{s}{d}_{s}", .{ HLSL_BAKE_PREFIX, eh.index, user_nm })
                    else
                        try std.fmt.allocPrint(allocator, "{s}{d}", .{ HLSL_BAKE_PREFIX, eh.index });
                    try _.registerBakedName(allocator, eh, baked_name);
                }
            }
            e_idx += 1;
        }
    }

    // ------------------------------------------------------------------------
    // Functions & Entry Points (`writeFunction`, `writeEntryPoint`)
    // ------------------------------------------------------------------------

    /// Emits a regular helper function definition.
    fn writeFunction(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        func_ty: FunctionType, func: *const Function, finfo: *const FunctionInfo,
    ): void! {
        try _.updateExpressionsToBake(allocator, func, finfo);

        const fh = switch (func_ty) {
            .Function => |h| h,
            .EntryPoint => { return; },
        };

        if (res := func.result) {
            try writeHlslTypePrefix(allocator, out, module, &_.names, res.ty);
        } else {
            try out.appendSlice(allocator, "void");
        }
        const fn_name = _.names.get(.Function(fh)) ?? "_fn";
        try hlslAppendFmt(allocator, out, " {s}(", .{fn_name});

        let a_idx: u32 = 0;
        while (a_idx < func.arguments.items.len) {
            if (a_idx != 0) try out.appendSlice(allocator, ", ");
            const arg = func.arguments.items[a_idx];
            const arg_inner = module.types.get(arg.ty).inner;
            switch (arg_inner) {
                .Pointer => try out.appendSlice(allocator, "inout "),
                else => {},
            }
            try writeHlslTypePrefix(allocator, out, module, &_.names, arg.ty);
            const arg_name = _.names.get(.FunctionArgument { func: fh, arg: a_idx }) ?? "_arg";
            try hlslAppendFmt(allocator, out, " {s}", .{arg_name});
            try writeHlslTypeArraySuffix(allocator, out, module, arg.ty);
            a_idx += 1;
        }
        try out.appendSlice(allocator, ") {\n");

        const body_level = Level.ZERO.next();
        try _.writeLocalVariables(allocator, out, module, info, func_ty, func, finfo, body_level);

        const ctx = FunctionCtx{
            ty: func_ty,
            info: finfo,
            expressions: &func.expressions,
            named_expressions: &func.named_expressions,
        };
        try _.writeBlock(allocator, out, module, info, &func.body, body_level, &ctx);
        try out.appendSlice(allocator, "}\n\n");
    }

    /// Emits an HLSL entry point (Vertex, Fragment, Compute, Task, or Mesh) along with its
    /// semantic input/output structs, attributes (`[numthreads]`, `[earlydepthstencil]`,
    /// `[outputtopology]`), immediates unpacking, and workgroup zero-initialization.
    fn writeEntryPoint(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        ep_idx: EntryPointIndex, ep: *const EntryPoint, finfo: *const FunctionInfo,
    ): void! {
        try _.updateExpressionsToBake(allocator, &ep.function, finfo);

        const ep_name = _.names.get(.EntryPoint(ep_idx)) ?? ep.name;

        // Mesh & Task shaders use a nested inner function + outer SM 6.5 wrapper
        if (ep.stage == .Mesh) {
            try _.writeMeshEntryPoint(allocator, out, module, info, ep_idx, ep, ep_name, finfo);
            return;
        }
        if (ep.stage == .Task) {
            try _.writeTaskEntryPoint(allocator, out, module, info, ep_idx, ep, ep_name, finfo);
            return;
        }

        // Emit entry-point output struct if return type is a struct
        const has_output_struct = if (res := ep.function.result) switch (module.types.get(res.ty).inner) {
            .Struct => true,
            else => false,
        } else false;

        let out_struct_name: ([]u8)? = null;
        defer if (osn := out_struct_name) unsafe { allocator.free(osn); }

        if (has_output_struct) {
            if (res := ep.function.result) {
                const sname = try std.fmt.allocPrint(allocator, "{s}Output_{s}", .{ stageShortPrefix(ep.stage), ep_name });
                out_struct_name = sname;
                try _.writeEpOutputStruct(allocator, out, module, ep.stage, res.ty, sname);
            }
        }

        // Stage attributes
        if (ep.stage == .Compute) {
            try hlslAppendFmt(
                allocator, out,
                "[numthreads({d}, {d}, {d})]\n",
                .{ ep.workgroup_size[0], ep.workgroup_size[1], ep.workgroup_size[2] },
            );
        }
        if (ep.stage == .Fragment) {
            if (edt := ep.early_depth_test) {
                switch (edt) {
                    .Force => try out.appendSlice(allocator, "[earlydepthstencil]\n"),
                    .Allow => {},
                }
            }
        }

        // Return type
        if (osn := out_struct_name) {
            try out.appendSlice(allocator, osn);
        } else if (res := ep.function.result) {
            try writeHlslTypePrefix(allocator, out, module, &_.names, res.ty);
        } else {
            try out.appendSlice(allocator, "void");
        }

        try hlslAppendFmt(allocator, out, " {s}(", .{ep_name});

        // Entry point parameters with HLSL semantics
        let param_count: u32 = 0;
        let a_idx: u32 = 0;
        while (a_idx < ep.function.arguments.items.len) {
            const arg = ep.function.arguments.items[a_idx];
            const arg_name = _.names.get(.EntryPointArgument { ep: ep_idx, arg: a_idx }) ?? "_arg";
            switch (module.types.get(arg.ty).inner) {
                .Struct { members } => {
                    let m_idx: u32 = 0;
                    while (m_idx < members.len) {
                        const m = members[m_idx];
                        if (param_count != 0) try out.appendSlice(allocator, ", ");
                        if (b := m.binding) {
                            try writeHlslBindingModifiers(allocator, out, b, module.types.get(m.ty).inner, false);
                        }
                        try writeHlslTypePrefix(allocator, out, module, &_.names, m.ty);
                        const m_name = _.names.get(.StructMember { ty: arg.ty, member: m_idx }) ?? "_m";
                        try hlslAppendFmt(allocator, out, " {s}_{s}", .{ arg_name, m_name });
                        if (b := m.binding) {
                            try out.appendSlice(allocator, " : ");
                            try writeHlslSemantic(allocator, out, b, ep.stage, false);
                        }
                        param_count += 1;
                        m_idx += 1;
                    }
                },
                else => {
                    if (param_count != 0) try out.appendSlice(allocator, ", ");
                    if (b := arg.binding) {
                        try writeHlslBindingModifiers(allocator, out, b, module.types.get(arg.ty).inner, false);
                    }
                    try writeHlslTypePrefix(allocator, out, module, &_.names, arg.ty);
                    try hlslAppendFmt(allocator, out, " {s}", .{arg_name});
                    if (b := arg.binding) {
                        try out.appendSlice(allocator, " : ");
                        try writeHlslSemantic(allocator, out, b, ep.stage, false);
                    }
                    param_count += 1;
                },
            }
            a_idx += 1;
        }

        try out.append(allocator, ')');

        // Output semantic for non-struct return values
        if (!has_output_struct) {
            if (res := ep.function.result) {
                if (b := res.binding) {
                    try out.appendSlice(allocator, " : ");
                    try writeHlslSemantic(allocator, out, b, ep.stage, true);
                }
            }
        }

        try out.appendSlice(allocator, " {\n");

        const body_level = Level.ZERO.next();

        // Unpack immediates into static globals if any
        if (_.immediate_raw_names.items.len > 0) {
            try writeHlslImmediatesInitPrologue(
                allocator, out, module, &_.names, _.immediate_raw_names.items, body_level,
            );
        }

        // Reassemble struct input arguments from flattened semantic parameters
        a_idx = 0;
        while (a_idx < ep.function.arguments.items.len) {
            const arg = ep.function.arguments.items[a_idx];
            const arg_name = _.names.get(.EntryPointArgument { ep: ep_idx, arg: a_idx }) ?? "_arg";
            switch (module.types.get(arg.ty).inner) {
                .Struct { members } => {
                    try writeHlslIndent(allocator, out, body_level);
                    try writeHlslTypePrefix(allocator, out, module, &_.names, arg.ty);
                    try hlslAppendFmt(allocator, out, " {s} = {{ ", .{arg_name});
                    let m_idx: u32 = 0;
                    while (m_idx < members.len) {
                        if (m_idx != 0) try out.appendSlice(allocator, ", ");
                        const m_name = _.names.get(.StructMember { ty: arg.ty, member: m_idx }) ?? "_m";
                        try hlslAppendFmt(allocator, out, "{s}_{s}", .{ arg_name, m_name });
                        m_idx += 1;
                    }
                    try out.appendSlice(allocator, " };\n");
                },
                else => {},
            }
            a_idx += 1;
        }

        // Workgroup zero initialization for compute shaders
        if (ep.stage == .Compute && _.options.zero_initialize_workgroup_memory) {
            try _.writeWorkgroupVariablesInitialization(allocator, out, module, body_level);
        }

        const func_ty = FunctionType.EntryPoint(ep_idx);
        try _.writeLocalVariables(allocator, out, module, info, func_ty, &ep.function, finfo, body_level);

        const ctx = FunctionCtx{
            ty: func_ty,
            info: finfo,
            expressions: &ep.function.expressions,
            named_expressions: &ep.function.named_expressions,
        };
        try _.writeBlock(allocator, out, module, info, &ep.function.body, body_level, &ctx);
        try out.appendSlice(allocator, "}\n\n");
    }

    /// Emits a Mesh Shader entry point: output structs, nested inner function, and outer SM 6.5 wrapper.
    fn writeMeshEntryPoint(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        ep_idx: EntryPointIndex, ep: *const EntryPoint, ep_name: string, finfo: *const FunctionInfo,
    ): void! {
        let iface = try buildMeshShaderInterface(allocator, module, &_.names, ep, ep_name);
        defer iface.deinit(allocator);
        try writeMeshShaderOutputStructs(allocator, out, module, &_.names, &iface, _.options.shader_model);

        const nested_name = try std.fmt.allocPrint(allocator, "{s}_inner", .{ep_name});
        defer { unsafe { allocator.free(nested_name); } }

        let args = NestedEntryPointArgs.init();
        defer args.deinit(allocator);
        args.local_invocation_index = try unsafe { allocator.dupe(u8, "_naga_local_idx") };

        // Emit nested inner function
        try hlslAppendFmt(allocator, out, "void {s}(uint _naga_local_idx) {{\n", .{nested_name});
        const body_level = Level.ZERO.next();
        const func_ty = FunctionType.EntryPoint(ep_idx);
        try _.writeLocalVariables(allocator, out, module, info, func_ty, &ep.function, finfo, body_level);
        const ctx = FunctionCtx{
            ty: func_ty,
            info: finfo,
            expressions: &ep.function.expressions,
            named_expressions: &ep.function.named_expressions,
        };
        try _.writeBlock(allocator, out, module, info, &ep.function.body, body_level, &ctx);
        try out.appendSlice(allocator, "}\n\n");

        // Emit outer SM 6.5 mesh wrapper
        try writeMeshShaderWrapper(
            allocator, out, module, &_.names, ep, ep_name, nested_name,
            &iface, &args, false, _.options.zero_initialize_workgroup_memory,
        );
    }

    /// Emits a Task (Amplification) Shader entry point: nested inner function + outer SM 6.5 wrapper.
    fn writeTaskEntryPoint(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        ep_idx: EntryPointIndex, ep: *const EntryPoint, ep_name: string, finfo: *const FunctionInfo,
    ): void! {
        const nested_name = try std.fmt.allocPrint(allocator, "{s}_inner", .{ep_name});
        defer { unsafe { allocator.free(nested_name); } }

        let args = NestedEntryPointArgs.init();
        defer args.deinit(allocator);
        args.local_invocation_index = try unsafe { allocator.dupe(u8, "_naga_local_idx") };

        try hlslAppendFmt(allocator, out, "uint3 {s}(uint _naga_local_idx) {{\n", .{nested_name});
        const body_level = Level.ZERO.next();
        const func_ty = FunctionType.EntryPoint(ep_idx);
        try _.writeLocalVariables(allocator, out, module, info, func_ty, &ep.function, finfo, body_level);
        const ctx = FunctionCtx{
            ty: func_ty,
            info: finfo,
            expressions: &ep.function.expressions,
            named_expressions: &ep.function.named_expressions,
        };
        try _.writeBlock(allocator, out, module, info, &ep.function.body, body_level, &ctx);
        try out.appendSlice(allocator, "}\n\n");

        try writeTaskShaderWrapper(
            allocator, out, module, &_.names, ep, ep_name, nested_name, &args, _.options.task_dispatch_limits,
        );
    }

    /// Emits the semantic-annotated output struct for a Vertex or Fragment entry point.
    /// Mirrors `Writer::write_ep_output_struct`.
    fn writeEpOutputStruct(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, stage: ShaderStage, ty: Handle(Type), struct_name: string,
    ): void! {
        try hlslAppendFmt(allocator, out, "struct {s} {{\n", .{struct_name});
        switch (module.types.get(ty).inner) {
            .Struct { members } => {
                let m_idx: u32 = 0;
                while (m_idx < members.len) {
                    const m = members[m_idx];
                    try out.appendSlice(allocator, INDENT);
                    if (b := m.binding) {
                        try writeHlslBindingModifiers(allocator, out, b, module.types.get(m.ty).inner, true);
                    }
                    try writeHlslTypePrefix(allocator, out, module, &_.names, m.ty);
                    const m_name = _.names.get(.StructMember { ty: ty, member: m_idx }) ?? "_m";
                    try hlslAppendFmt(allocator, out, " {s}", .{m_name});
                    try writeHlslTypeArraySuffix(allocator, out, module, m.ty);
                    if (b := m.binding) {
                        try out.appendSlice(allocator, " : ");
                        try writeHlslSemantic(allocator, out, b, stage, true);
                    }
                    try out.appendSlice(allocator, ";\n");
                    m_idx += 1;
                }
            },
            else => {},
        }
        try out.appendSlice(allocator, "};\n\n");
    }

    /// Emits local variable declarations (including companion `uint *_tracker = 0u;` for `RayQuery` locals).
    fn writeLocalVariables(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        func_ty: FunctionType, func: *const Function, finfo: *const FunctionInfo, level: Level,
    ): void! {
        let l_idx: usize = 0;
        while (l_idx < func.local_variables.len()) {
            const lh = Handle(LocalVariable).fromU32(u32(l_idx));
            const lv = func.local_variables.get(lh);
            const key: NameKey = switch (func_ty) {
                .Function => |fh| .FunctionLocal { func: fh, local: lh },
                .EntryPoint => |ep_i| .EntryPointLocal { ep: ep_i, local: lh },
            };
            const l_name = _.names.get(key) ?? "_local";
            const lv_inner = module.types.get(lv.ty).inner;

            try writeHlslIndent(allocator, out, level);
            switch (lv_inner) {
                .RayQuery => {
                    try hlslAppendFmt(allocator, out, "RayQuery<RAY_FLAG_NONE> {s};\n", .{l_name});
                    try writeHlslIndent(allocator, out, level);
                    try hlslAppendFmt(allocator, out, "uint {s}_tracker = 0u;\n", .{l_name});
                },
                else => {
                    try writeHlslTypePrefix(allocator, out, module, &_.names, lv.ty);
                    try hlslAppendFmt(allocator, out, " {s}", .{l_name});
                    try writeHlslTypeArraySuffix(allocator, out, module, lv.ty);
                    if (init_h := lv.init) {
                        try out.appendSlice(allocator, " = ");
                        const ctx = FunctionCtx{
                            ty: func_ty,
                            info: finfo,
                            expressions: &func.expressions,
                            named_expressions: &func.named_expressions,
                        };
                        let emitter = _.makeExprEmitter(module, info);
                        try emitter.writeExpr(allocator, out, init_h, &ctx);
                    } else {
                        try out.appendSlice(allocator, " = ");
                        try writeHlslDefaultInit(allocator, out, module, &_.names, lv.ty);
                    }
                    try out.appendSlice(allocator, ";\n");
                },
            }
            l_idx += 1;
        }
    }

    /// Emits `groupshared` workgroup variable zero-initialization guarded by `SV_GroupIndex == 0`.
    /// Mirrors `Writer::write_workgroup_variables_initialization`.
    fn writeWorkgroupVariablesInitialization(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, level: Level,
    ): void! {
        let has_wg = false;
        let gv_idx: usize = 0;
        while (gv_idx < module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            if (module.global_variables.get(gh).space == .WorkGroup) {
                has_wg = true;
            }
            gv_idx += 1;
        }
        if (!has_wg) return;

        gv_idx = 0;
        while (gv_idx < module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromU32(u32(gv_idx));
            const gv = module.global_variables.get(gh);
            if (gv.space == .WorkGroup) {
                const name = _.names.get(.GlobalVariable(gh)) ?? "_wg";
                try writeHlslIndent(allocator, out, level);
                try hlslAppendFmt(allocator, out, "{s} = ", .{name});
                try writeHlslDefaultInit(allocator, out, module, &_.names, gv.ty);
                try out.appendSlice(allocator, ";\n");
            }
            gv_idx += 1;
        }
        try writeHlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "GroupMemoryBarrierWithGroupSync();\n");
    }

    // ------------------------------------------------------------------------
    // Statement Emission (`writeBlock`, `writeStmt`, `writeLoopStmt`, `writeSwitch`)
    // ------------------------------------------------------------------------

    fn writeBlock(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        block: *const Block, level: Level, ctx: *const FunctionCtx,
    ): void! {
        for (stmt of block.statements.items) {
            try _.writeStmt(allocator, out, module, info, stmt, level, ctx);
        }
    }

    /// Emits a single HLSL `Statement` at indentation `level`.
    /// Mirrors `Writer::write_stmt`.
    fn writeStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        stmt: Statement, level: Level, ctx: *const FunctionCtx,
    ): void! {
        let emitter = _.makeExprEmitter(module, info);
        switch (stmt) {
            .Emit => |range| {
                let idx = range.start;
                while (idx < range.end) {
                    const h = Handle(Expression).fromU32(idx);
                    if (_.need_bake_expressions.contains(h) || ctx.isNamed(h)) {
                        try emitter.writeNamedExpr(allocator, out, h, level, ctx);
                    }
                    idx += 1;
                }
            },
            .Block => |sub_block| {
                try writeHlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "{\n");
                try _.writeBlock(allocator, out, module, info, &sub_block, level.next(), ctx);
                try writeHlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "}\n");
            },
            .If { condition, accept, reject } => {
                try writeHlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "if (");
                try emitter.writeExpr(allocator, out, condition, ctx);
                try out.appendSlice(allocator, ") {\n");
                try _.writeBlock(allocator, out, module, info, &accept, level.next(), ctx);
                if (!reject.isEmpty()) {
                    try writeHlslIndent(allocator, out, level);
                    try out.appendSlice(allocator, "} else {\n");
                    try _.writeBlock(allocator, out, module, info, &reject, level.next(), ctx);
                }
                try writeHlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "}\n");
            },
            .Switch { selector, cases } => {
                try _.writeSwitchStmt(allocator, out, module, info, selector, cases.items, level, ctx);
            },
            .Loop { body, continuing, break_if } => {
                try _.writeLoopStmt(allocator, out, module, info, &body, &continuing, break_if, level, ctx);
            },
            .Break => {
                try writeHlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "break;\n");
            },
            .Continue => {
                if (flag_var := _.continue_ctx.continueEncountered()) {
                    try writeHlslIndent(allocator, out, level);
                    try hlslAppendFmt(allocator, out, "{s} = true;\n", .{flag_var});
                }
                try writeHlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "continue;\n");
            },
            .Return { value } => try _.writeReturnStmt(allocator, out, module, info, value, level, ctx),
            .Kill => {
                try writeHlslIndent(allocator, out, level);
                try out.appendSlice(allocator, "discard;\n");
            },
            .ControlBarrier => |flags| try emitter.writeControlBarrier(allocator, out, flags, level),
            .MemoryBarrier => |flags| try emitter.writeMemoryBarrier(allocator, out, flags, level),
            .Store { pointer, value } => try emitter.writeStoreStmt(allocator, out, pointer, value, level, ctx),
            .ImageStore { image, coordinate, array_index, value } => {
                try emitter.writeImageStoreStmt(allocator, out, image, coordinate, array_index, value, level, ctx);
            },
            .Atomic { pointer, fun, value, result } => {
                try emitter.writeAtomicStmt(allocator, out, pointer, fun, value, result, level, ctx);
            },
            .ImageAtomic { image, coordinate, array_index, fun, value } => {
                try emitter.writeImageAtomicStmt(allocator, out, image, coordinate, array_index, fun, value, level, ctx);
            },
            .WorkGroupUniformLoad { pointer, result } => {
                try emitter.writeControlBarrier(allocator, out, Barrier.WORK_GROUP, level);
                try writeHlslIndent(allocator, out, level);
                const res_inner = ctx.resolveType(result, &module.types);
                try writeHlslValueType(allocator, out, module, &_.names, res_inner);
                try hlslAppendFmt(allocator, out, " {s}{d} = ", .{ HLSL_BAKE_PREFIX, result.index });
                try emitter.writeExpr(allocator, out, pointer, ctx);
                try out.appendSlice(allocator, ";\n");
                try emitter.writeControlBarrier(allocator, out, Barrier.WORK_GROUP, level);
            },
            .Call { function, arguments, result } => {
                try emitter.writeCallStmt(allocator, out, function, arguments.items, result, level, ctx);
            },
            .RayQuery { query, fun } => try emitter.writeRayQueryStmt(allocator, out, query, fun, level, ctx),
            .RayPipelineFunction => |rpf| try emitter.writeRayPipelineStmt(allocator, out, rpf, level),
            .SubgroupBallot { result, predicate } => {
                try emitter.writeSubgroupBallotStmt(allocator, out, result, predicate, level, ctx);
            },
            .SubgroupGather { mode, argument, result } => {
                try emitter.writeSubgroupGatherStmt(allocator, out, mode, argument, result, level, ctx);
            },
            .SubgroupCollectiveOperation { op, collective_op, argument, result } => {
                try emitter.writeSubgroupCollectiveStmt(allocator, out, op, collective_op, argument, result, level, ctx);
            },
            .SubgroupBallotFindBit { order, argument, result } => {
                try emitter.writeSubgroupBallotFindBitStmt(allocator, out, order, argument, result, level, ctx);
            },
            .HitObject | .CooperativeStore => return error.UnsupportedStatementInHlsl,
            .DebugPrintf => {},
        }
    }

    /// Emits an HLSL `switch` statement (using `do { ... } while(false)` fallback if only `default` exists
    /// to avoid FXC bug on single-default switches).
    /// Mirrors `Writer::write_switch`.
    fn writeSwitchStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        selector: Handle(Expression), cases: []const SwitchCase, level: Level, ctx: *const FunctionCtx,
    ): void! {
        let emitter = _.makeExprEmitter(module, info);
        try writeHlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "switch (");
        try emitter.writeExpr(allocator, out, selector, ctx);
        try out.appendSlice(allocator, ") {\n");

        const case_lvl = level.next();
        const body_lvl = case_lvl.next();
        for (c of cases) {
            try writeHlslIndent(allocator, out, case_lvl);
            switch (c.value) {
                .I32 => |v| try hlslAppendFmt(allocator, out, "case {d}:", .{v}),
                .U32 => |v| try hlslAppendFmt(allocator, out, "case {d}u:", .{v}),
                .Default => try out.appendSlice(allocator, "default:"),
            }
            if (c.fall_through && c.body.isEmpty()) {
                try out.append(allocator, '\n');
            } else {
                try out.appendSlice(allocator, " {\n");
                try _.writeBlock(allocator, out, module, info, &c.body, body_lvl, ctx);
                if (!c.fall_through) {
                    try writeHlslIndent(allocator, out, body_lvl);
                    try out.appendSlice(allocator, "break;\n");
                }
                try writeHlslIndent(allocator, out, case_lvl);
                try out.appendSlice(allocator, "}\n");
            }
        }
        try writeHlslIndent(allocator, out, level);
        try out.appendSlice(allocator, "}\n");
    }

    /// Emits an HLSL `while (true)` loop with Naga `continuing` block, `break_if`,
    /// and optional `force_loop_bounding` safety counter for FXC/DXC.
    fn writeLoopStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        body: *const Block, continuing: *const Block, break_if: Handle(Expression)?,
        level: Level, ctx: *const FunctionCtx,
    ): void! {
        let bound_id: u32? = null;
        if (_.options.force_loop_bounding) {
            const id = _.loop_bound_counter;
            _.loop_bound_counter += 1;
            bound_id = id;
            try writeHlslIndent(allocator, out, level);
            try hlslAppendFmt(allocator, out, "uint2 _naga_loop_bound_{d} = uint2(4294967295u, 4294967295u);\n", .{id});
        }

        const has_continuing = !continuing.isEmpty() || break_if != null;
        if (has_continuing) {
            const loop_init = try _.continue_ctx.enterLoop(allocator);
            defer _.continue_ctx.exitLoop();

            try writeHlslIndent(allocator, out, level);
            try hlslAppendFmt(allocator, out, "bool {s} = true;\n", .{loop_init});
            try writeHlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "while (true) {\n");
            const inner = level.next();
            try _.writeLoopBoundCheck(allocator, out, bound_id, inner);
            try writeHlslIndent(allocator, out, inner);
            try hlslAppendFmt(allocator, out, "if (!{s}) {{\n", .{loop_init});
            try _.writeBlock(allocator, out, module, info, continuing, inner.next(), ctx);
            if (brk := break_if) {
                let emitter = _.makeExprEmitter(module, info);
                try writeHlslIndent(allocator, out, inner.next());
                try out.appendSlice(allocator, "if (");
                try emitter.writeExpr(allocator, out, brk, ctx);
                try out.appendSlice(allocator, ") {\n");
                try writeHlslIndent(allocator, out, inner.next().next());
                try out.appendSlice(allocator, "break;\n");
                try writeHlslIndent(allocator, out, inner.next());
                try out.appendSlice(allocator, "}\n");
            }
            try writeHlslIndent(allocator, out, inner);
            try out.appendSlice(allocator, "}\n");
            try writeHlslIndent(allocator, out, inner);
            try hlslAppendFmt(allocator, out, "{s} = false;\n", .{loop_init});
            try _.writeBlock(allocator, out, module, info, body, inner, ctx);
            try writeHlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "}\n");
        } else {
            try writeHlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "while (true) {\n");
            const inner = level.next();
            try _.writeLoopBoundCheck(allocator, out, bound_id, inner);
            try _.writeBlock(allocator, out, module, info, body, inner, ctx);
            try writeHlslIndent(allocator, out, level);
            try out.appendSlice(allocator, "}\n");
        }
    }

    /// Emits the 64-bit `uint2` loop-bound decrement & break guard when `force_loop_bounding` is enabled.
    /// Mirrors `Writer::gen_force_bounded_loop_statements`.
    fn writeLoopBoundCheck(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        bound_id: u32?, level: Level,
    ): void! {
        * = _;
        if (id := bound_id) {
            try writeHlslIndent(allocator, out, level);
            try hlslAppendFmt(allocator, out, "if (all(_naga_loop_bound_{d} == uint2(0u, 0u))) {{ break; }}\n", .{id});
            try writeHlslIndent(allocator, out, level);
            try hlslAppendFmt(allocator, out, "_naga_loop_bound_{d} -= uint2(1u, uint(_naga_loop_bound_{d}.x == 0u));\n", .{ id, id });
        }
    }

    /// Emits a `Return` statement, unpacking struct return values into the entry-point output struct when needed.
    fn writeReturnStmt(
        *_, allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8),
        module: *const Module, info: *const ModuleInfo,
        value: Handle(Expression)?, level: Level, ctx: *const FunctionCtx,
    ): void! {
        let emitter = _.makeExprEmitter(module, info);
        switch (ctx.ty) {
            .Function => {
                try writeHlslIndent(allocator, out, level);
                if (val := value) {
                    try out.appendSlice(allocator, "return ");
                    try emitter.writeExpr(allocator, out, val, ctx);
                    try out.appendSlice(allocator, ";\n");
                } else {
                    try out.appendSlice(allocator, "return;\n");
                }
            },
            .EntryPoint => |ep_idx| {
                const ep = &module.entry_points.items[ep_idx];
                if (val := value) {
                    if (res := ep.function.result) {
                        switch (module.types.get(res.ty).inner) {
                            .Struct { members } => {
                                const ep_name = _.names.get(.EntryPoint(ep_idx)) ?? ep.name;
                                try writeHlslIndent(allocator, out, level);
                                try writeHlslTypePrefix(allocator, out, module, &_.names, res.ty);
                                try out.appendSlice(allocator, " _ep_ret = ");
                                try emitter.writeExpr(allocator, out, val, ctx);
                                try out.appendSlice(allocator, ";\n");

                                try writeHlslIndent(allocator, out, level);
                                try hlslAppendFmt(
                                    allocator, out,
                                    "const {s}Output_{s} _ep_out = {{ ",
                                    .{ stageShortPrefix(ep.stage), ep_name },
                                );
                                let m_idx: u32 = 0;
                                while (m_idx < members.len) {
                                    if (m_idx != 0) try out.appendSlice(allocator, ", ");
                                    const m_name = _.names.get(.StructMember { ty: res.ty, member: m_idx }) ?? "_m";
                                    try hlslAppendFmt(allocator, out, "_ep_ret.{s}", .{m_name});
                                    m_idx += 1;
                                }
                                try out.appendSlice(allocator, " };\n");
                                try writeHlslIndent(allocator, out, level);
                                try out.appendSlice(allocator, "return _ep_out;\n");
                                return;
                            },
                            else => {},
                        }
                    }
                    try writeHlslIndent(allocator, out, level);
                    try out.appendSlice(allocator, "return ");
                    try emitter.writeExpr(allocator, out, val, ctx);
                    try out.appendSlice(allocator, ";\n");
                } else {
                    try writeHlslIndent(allocator, out, level);
                    try out.appendSlice(allocator, "return;\n");
                }
            },
        }
    }
}

/// Returns true if a `Binding` requires the `NagaConstants` special cbuffer.
fn bindingNeedsSpecialConstants(binding: Binding): bool {
    return switch (binding) {
        .BuiltIn => |bi| switch (bi) {
            .VertexIndex | .InstanceIndex | .NumWorkGroups => true,
            else => false,
        },
        else => false,
    };
}

/// Returns the short stage prefix used in synthetic HLSL entry-point I/O struct names.
fn stageShortPrefix(stage: ShaderStage): string {
    return switch (stage) {
        .Vertex => "Vertex",
        .Fragment => "Fragment",
        .Compute => "Compute",
        .Task => "Task",
        .Mesh => "Mesh",
        else => "Stage",
    };
}

// ============================================================================
// Top-Level Public Convenience Functions
// ============================================================================

/// Owned HLSL source output plus `ReflectionInfo` returned by `writeHlslWithReflection`.
pub struct HlslOutput {
    source: []u8,
    reflection: ReflectionInfo,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.source); }
        _.reflection.deinit(allocator);
    }
}

/// Translates a validated Naga `Module` into HLSL source code + `ReflectionInfo`.
pub fn writeHlslWithReflection(
    allocator: std.mem.Allocator,
    module: *const Module,
    info: *const ModuleInfo,
    options: Options,
    pipeline_options: PipelineOptions,
    policies: BoundsCheckPolicies,
): HlslOutput! {
    let writer = HlslWriter.init(options, pipeline_options, policies);
    defer writer.deinit(allocator);
    const reflection = try writer.write(allocator, module, info);
    const source = try writer.finish(allocator);
    return HlslOutput{
        source: source,
        reflection: reflection,
    };
}

/// Convenience helper that translates a validated Naga `Module` into an owned HLSL source string.
pub fn writeHlslString(
    allocator: std.mem.Allocator,
    module: *const Module,
    info: *const ModuleInfo,
    options: Options,
    pipeline_options: PipelineOptions,
    policies: BoundsCheckPolicies,
): ([]u8)! {
    let output = try writeHlslWithReflection(allocator, module, info, options, pipeline_options, policies);
    output.reflection.deinit(allocator);
    return output.source;
}
