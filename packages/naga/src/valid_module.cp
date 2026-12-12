// Module-level validator (`Validator`, `validate`, types, constants, globals, functions, entry points).
// Ported from `naga-31.0.1/src/valid/{mod,type,interface,handles}.rs`.

const std = @import("std");
import { Handle, UniqueArena, HandleVec } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    AddressSpace,
    BuiltIn,
    Binding,
    Interpolation,
    Sampling,
    StorageFormat,
    ImageClass,
    ResourceBinding,
    ArraySize,
} from "./ir_types.cp";
import {
    Expression,
    Constant,
    Override,
    GlobalVariable,
} from "./ir_expr.cp";
import {
    Function,
    EntryPoint,
    ShaderStage,
    Module,
} from "./ir_stmt.cp";
import { TypeResolution, ResolveContext } from "./proc_typifier.cp";
import { Layouter, Alignment } from "./proc_layouter.cp";
import {
    ValidationFlags,
    Capabilities,
    TypeFlags,
    ShaderStages,
    FunctionInfo,
    ModuleInfo,
    TypeError,
    GlobalVariableError,
    EntryPointError,
    ValidationError,
    ValidationErr,
} from "./valid_types.cp";
import { FunctionAnalyzer } from "./valid_analyzer.cp";

/// Stateful shader module validator.
/// Mirrors `naga::valid::Validator`.
pub struct Validator {
    flags: ValidationFlags,
    capabilities: Capabilities,
    layouter: Layouter = Layouter.init(),
    last_error: ValidationError? = null,

    static fn init(flags: ValidationFlags, capabilities: Capabilities): Validator {
        return Validator{
            flags: flags,
            capabilities: capabilities,
            layouter: Layouter.init(),
            last_error: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.layouter.deinit(allocator);
    }

    fn reset(*_) {
        _.layouter.clear();
        _.last_error = null;
    }

    /// Validates an entire Naga `Module` and returns its `ModuleInfo` on success.
    /// Mirrors `naga::valid::Validator::validate`.
    fn validate(*_, allocator: std.mem.Allocator, module: *const Module): ModuleInfo! {
        _.reset();

        let info = ModuleInfo.init();
        errdefer info.deinit(allocator);

        // 1. Compute type layouts
        _.layouter.update(allocator, &module.types) catch {
            if (le := _.layouter.last_error) {
                _.last_error = .Type { handle: le.ty, err: .LayoutError(le) };
            }
            return error.InvalidType;
        };

        // 2. Validate all types and compute TypeFlags
        let ty_idx: usize = 0;
        while (ty_idx < module.types.len()) {
            const h = Handle(Type).fromUsize(ty_idx);
            const tf = try _.validateType(module, h, &info.type_flags);
            try info.type_flags.insert(allocator, h, tf);
            ty_idx += 1;
        }

        // 3. Resolve & validate global constant expressions
        const global_ctx = ResolveContext.globalOnly(module);
        let ge_idx: usize = 0;
        while (ge_idx < module.global_expressions.len()) {
            const h = Handle(Expression).fromUsize(ge_idx);
            const expr = module.global_expressions.get(h);
            const res = global_ctx.resolve(expr, &info.const_expression_types) catch {
                _.last_error = .InvalidHandle("invalid global expression handle");
                return error.InvalidHandle;
            };
            try info.const_expression_types.insert(allocator, h, res);
            ge_idx += 1;
        }

        // 4. Validate constants
        if (_.flags.contains(ValidationFlags.CONSTANTS)) {
            let c_idx: usize = 0;
            while (c_idx < module.constants.len()) {
                const ch = Handle(Constant).fromUsize(c_idx);
                try _.validateConstant(module, ch);
                c_idx += 1;
            }
        }

        // 5. Validate overrides
        let ov_idx: usize = 0;
        while (ov_idx < module.overrides.len()) {
            const oh = Handle(Override).fromUsize(ov_idx);
            try _.validateOverride(module, oh);
            ov_idx += 1;
        }

        // 6. Validate global variables & resource bindings
        let seen_bindings = std.ArrayListUnmanaged(ResourceBinding).empty;
        defer seen_bindings.deinit(allocator);
        let has_immediate = false;

        let gv_idx: usize = 0;
        while (gv_idx < module.global_variables.len()) {
            const gh = Handle(GlobalVariable).fromUsize(gv_idx);
            try _.validateGlobalVariable(
                allocator,
                module,
                gh,
                &info.type_flags,
                &seen_bindings,
                &has_immediate,
            );
            gv_idx += 1;
        }

        // 7. Validate & analyze regular functions (in topological order)
        let analyzer = FunctionAnalyzer.init(_.flags, _.capabilities);
        let fn_idx: usize = 0;
        while (fn_idx < module.functions.len()) {
            const fh = Handle(Function).fromUsize(fn_idx);
            const f = module.functions.getConstPtr(fh);
            const fi = analyzer.analyze(allocator, module, f, &info.type_flags, &info.functions) catch e => {
                if (fe := analyzer.last_error) {
                    _.last_error = .Function { handle: fh, err: fe };
                }
                return e;
            };
            try info.functions.insert(allocator, fh, fi);
            fn_idx += 1;
        }

        // 8. Validate & analyze entry points
        let ep_idx: usize = 0;
        while (ep_idx < module.entry_points.items.len) {
            const ep = &module.entry_points.items[ep_idx];
            // Check duplicate (name, stage) pairs
            let prev: usize = 0;
            while (prev < ep_idx) {
                const other = &module.entry_points.items[prev];
                if (other.stage == ep.stage && std.mem.eql(u8, other.name, ep.name)) {
                    _.last_error = .EntryPoint {
                        stage: ep.stage,
                        name: ep.name,
                        err: .DuplicateName(ep.name),
                    };
                    return error.InvalidEntryPoint;
                }
                prev += 1;
            }
            const ep_info = try _.validateEntryPoint(
                allocator,
                module,
                ep,
                &info.type_flags,
                &info.functions,
                &analyzer,
            );
            try info.entry_points.append(allocator, ep_info);
            ep_idx += 1;
        }

        return info;
    }

    fn validateType(
        *_,
        module: *const Module,
        handle: Handle(Type),
        prev_flags: *const HandleVec(Type, TypeFlags),
    ): TypeFlags! {
        const ty = module.types.get(handle);
        return switch (ty.inner) {
            .Scalar(s) => blk: {
                try _.checkScalarCapability(handle, s);
                break :blk TypeFlags.DATA
                    .unionWith(TypeFlags.SIZED)
                    .unionWith(TypeFlags.COPY)
                    .unionWith(TypeFlags.IO_SHAREABLE)
                    .unionWith(TypeFlags.HOST_SHAREABLE)
                    .unionWith(TypeFlags.ARGUMENT)
                    .unionWith(TypeFlags.CONSTRUCTIBLE)
                    .unionWith(TypeFlags.CREATION_RESOLVED);
            },
            .Vector { scalar: s } => blk: {
                try _.checkScalarCapability(handle, s);
                break :blk TypeFlags.DATA
                    .unionWith(TypeFlags.SIZED)
                    .unionWith(TypeFlags.COPY)
                    .unionWith(TypeFlags.IO_SHAREABLE)
                    .unionWith(TypeFlags.HOST_SHAREABLE)
                    .unionWith(TypeFlags.ARGUMENT)
                    .unionWith(TypeFlags.CONSTRUCTIBLE)
                    .unionWith(TypeFlags.CREATION_RESOLVED);
            },
            .Matrix { scalar: s } => blk: {
                if (s.kind != .Float) {
                    _.last_error = .Type { handle: handle, err: .InvalidMatrixScalar(s) };
                    return error.InvalidType;
                }
                try _.checkScalarCapability(handle, s);
                break :blk TypeFlags.DATA
                    .unionWith(TypeFlags.SIZED)
                    .unionWith(TypeFlags.COPY)
                    .unionWith(TypeFlags.HOST_SHAREABLE)
                    .unionWith(TypeFlags.ARGUMENT)
                    .unionWith(TypeFlags.CONSTRUCTIBLE)
                    .unionWith(TypeFlags.CREATION_RESOLVED);
            },
            .CooperativeMatrix => blk: {
                if (!_.capabilities.contains(Capabilities.COOPERATIVE_MATRIX)) {
                    _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.COOPERATIVE_MATRIX) };
                    return error.MissingCapability;
                }
                break :blk TypeFlags.DATA.unionWith(TypeFlags.SIZED).unionWith(TypeFlags.COPY);
            },
            .Atomic(s) => blk: {
                const valid_atomic = (s.kind == .Sint || s.kind == .Uint) && (s.width == 4 || s.width == 8) ||
                    (s.kind == .Float && s.width == 4);
                if (!valid_atomic) {
                    _.last_error = .Type { handle: handle, err: .InvalidAtomicScalar(s) };
                    return error.InvalidType;
                }
                if (s.width == 8 && !_.capabilities.contains(Capabilities.SHADER_INT64_ATOMIC_MIN_MAX) && !_.capabilities.contains(Capabilities.SHADER_INT64_ATOMIC_ALL_OPS)) {
                    _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.SHADER_INT64_ATOMIC_MIN_MAX) };
                    return error.MissingCapability;
                }
                if (s.kind == .Float && !_.capabilities.contains(Capabilities.SHADER_FLOAT32_ATOMIC)) {
                    _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.SHADER_FLOAT32_ATOMIC) };
                    return error.MissingCapability;
                }
                break :blk TypeFlags.DATA
                    .unionWith(TypeFlags.SIZED)
                    .unionWith(TypeFlags.HOST_SHAREABLE)
                    .unionWith(TypeFlags.CONTAINS_ATOMIC)
                    .unionWith(TypeFlags.CREATION_RESOLVED);
            },
            .Pointer { base } => blk: {
                if (base.index() >= handle.index()) {
                    _.last_error = .Type { handle: handle, err: .InvalidPointerBase(base) };
                    return error.InvalidType;
                }
                break :blk TypeFlags.ARGUMENT.unionWith(TypeFlags.CREATION_RESOLVED);
            },
            .ValuePointer => TypeFlags.ARGUMENT.unionWith(TypeFlags.CREATION_RESOLVED),
            .Array { base, size, stride } => blk: {
                if (base.index() >= handle.index()) {
                    _.last_error = .Type { handle: handle, err: .InvalidArrayBaseType(base) };
                    return error.InvalidType;
                }
                const base_flags = prev_flags.get(base);
                if (!base_flags.contains(TypeFlags.SIZED) || !base_flags.contains(TypeFlags.DATA)) {
                    _.last_error = .Type { handle: handle, err: .InvalidArrayBaseType(base) };
                    return error.InvalidType;
                }
                if (_.flags.contains(ValidationFlags.STRUCT_LAYOUTS)) {
                    const base_layout = _.layouter.get(base);
                    const min_stride = base_layout.toStride();
                    if (stride > 0 && stride < min_stride) {
                        _.last_error = .Type {
                            handle: handle,
                            err: .InvalidArrayStride { stride: stride, min_stride: min_stride },
                        };
                        return error.InvalidType;
                    }
                }
                let flags = base_flags.intersection(
                    TypeFlags.DATA
                        .unionWith(TypeFlags.COPY)
                        .unionWith(TypeFlags.HOST_SHAREABLE)
                        .unionWith(TypeFlags.CONTAINS_ATOMIC)
                        .unionWith(TypeFlags.CONTAINS_OVERRIDE),
                );
                switch (size) {
                    .Constant(n) => {
                        if (n == 0) {
                            _.last_error = .Type { handle: handle, err: .InvalidArraySize };
                            return error.InvalidType;
                        }
                        flags.insert(TypeFlags.SIZED);
                        if (base_flags.contains(TypeFlags.CONSTRUCTIBLE)) flags.insert(TypeFlags.CONSTRUCTIBLE);
                        if (base_flags.contains(TypeFlags.ARGUMENT)) flags.insert(TypeFlags.ARGUMENT);
                        if (base_flags.contains(TypeFlags.CREATION_RESOLVED)) flags.insert(TypeFlags.CREATION_RESOLVED);
                    },
                    .Pending => {
                        flags.insert(TypeFlags.SIZED);
                        flags.insert(TypeFlags.CONTAINS_OVERRIDE);
                    },
                    .Dynamic => {
                        if (base_flags.contains(TypeFlags.CREATION_RESOLVED)) flags.insert(TypeFlags.CREATION_RESOLVED);
                    },
                }
                break :blk flags;
            },
            .Struct { members } => blk: {
                if (members.len == 0) {
                    _.last_error = .Type { handle: handle, err: .EmptyStruct };
                    return error.InvalidType;
                }
                let flags = TypeFlags.DATA
                    .unionWith(TypeFlags.SIZED)
                    .unionWith(TypeFlags.COPY)
                    .unionWith(TypeFlags.IO_SHAREABLE)
                    .unionWith(TypeFlags.HOST_SHAREABLE)
                    .unionWith(TypeFlags.ARGUMENT)
                    .unionWith(TypeFlags.CONSTRUCTIBLE)
                    .unionWith(TypeFlags.CREATION_RESOLVED);
                let min_offset: u32 = 0;
                let mi: usize = 0;
                while (mi < members.len) {
                    const m = members[mi];
                    if (m.ty.index() >= handle.index()) {
                        _.last_error = .Type {
                            handle: handle,
                            err: .InvalidStructMemberType { member: u32(mi), ty: m.ty },
                        };
                        return error.InvalidType;
                    }
                    const mf = prev_flags.get(m.ty);
                    const is_last = mi + 1 == members.len;
                    if (!mf.contains(TypeFlags.SIZED) && !is_last) {
                        _.last_error = .Type { handle: handle, err: .UnsizedStructMember(u32(mi)) };
                        return error.InvalidType;
                    }
                    if (_.flags.contains(ValidationFlags.STRUCT_LAYOUTS)) {
                        const ml = _.layouter.get(m.ty);
                        if (m.offset < min_offset) {
                            _.last_error = .Type {
                                handle: handle,
                                err: .InvalidStructMemberOffset {
                                    member: u32(mi),
                                    offset: m.offset,
                                    expected_min: min_offset,
                                },
                            };
                            return error.InvalidType;
                        }
                        min_offset = m.offset + ml.size;
                    }
                    flags = flags.intersection(mf);
                    if (mf.contains(TypeFlags.CONTAINS_ATOMIC)) flags.insert(TypeFlags.CONTAINS_ATOMIC);
                    if (mf.contains(TypeFlags.CONTAINS_OVERRIDE)) flags.insert(TypeFlags.CONTAINS_OVERRIDE);
                    mi += 1;
                }
                break :blk flags;
            },
            .Image { dim, arrayed, class: img_class } => blk: {
                if (dim == .Cube && arrayed && !_.capabilities.contains(Capabilities.CUBE_ARRAY_TEXTURES)) {
                    _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.CUBE_ARRAY_TEXTURES) };
                    return error.MissingCapability;
                }
                if (img_class == .External && !_.capabilities.contains(Capabilities.TEXTURE_EXTERNAL)) {
                    _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.TEXTURE_EXTERNAL) };
                    return error.MissingCapability;
                }
                break :blk TypeFlags.ARGUMENT.unionWith(TypeFlags.CREATION_RESOLVED);
            },
            .Sampler => TypeFlags.ARGUMENT.unionWith(TypeFlags.CREATION_RESOLVED),
            .AccelerationStructure | .RayQuery => blk: {
                if (!_.capabilities.contains(Capabilities.RAY_QUERY)) {
                    _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.RAY_QUERY) };
                    return error.MissingCapability;
                }
                break :blk TypeFlags.ARGUMENT.unionWith(TypeFlags.CREATION_RESOLVED);
            },
            .HitObject => blk: {
                if (!_.capabilities.contains(Capabilities.RAY_TRACING_PIPELINE)) {
                    _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.RAY_TRACING_PIPELINE) };
                    return error.MissingCapability;
                }
                break :blk TypeFlags.CREATION_RESOLVED;
            },
            .BindingArray { base } => blk: {
                if (base.index() >= handle.index()) {
                    _.last_error = .Type { handle: handle, err: .InvalidArrayBaseType(base) };
                    return error.InvalidType;
                }
                break :blk TypeFlags.CREATION_RESOLVED;
            },
        };
    }

    fn checkScalarCapability(*_, handle: Handle(Type), s: Scalar): void! {
        if (s.kind == .Float && s.width == 8 && !_.capabilities.contains(Capabilities.FLOAT64)) {
            _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.FLOAT64) };
            return error.MissingCapability;
        }
        if (s.kind == .Float && s.width == 2 && !_.capabilities.contains(Capabilities.SHADER_FLOAT16)) {
            _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.SHADER_FLOAT16) };
            return error.MissingCapability;
        }
        if ((s.kind == .Sint || s.kind == .Uint) && s.width == 8 && !_.capabilities.contains(Capabilities.SHADER_INT64)) {
            _.last_error = .Type { handle: handle, err: .MissingCapability(Capabilities.SHADER_INT64) };
            return error.MissingCapability;
        }
        if (!s.isValidConcrete()) {
            _.last_error = .Type { handle: handle, err: .InvalidWidth(s) };
            return error.InvalidType;
        }
    }

    fn validateConstant(*_, module: *const Module, handle: Handle(Constant)): void! {
        const c = module.constants.get(handle);
        if (c.ty.index() >= module.types.len()) {
            _.last_error = .Constant { handle: handle, reason: "invalid type handle" };
            return error.InvalidConstant;
        }
        if (c.init.index() >= module.global_expressions.len()) {
            _.last_error = .Constant { handle: handle, reason: "invalid initializer handle" };
            return error.InvalidConstant;
        }
    }

    fn validateOverride(*_, module: *const Module, handle: Handle(Override)): void! {
        const ov = module.overrides.get(handle);
        if (ov.ty.index() >= module.types.len()) {
            _.last_error = .Override { handle: handle, reason: "invalid type handle" };
            return error.InvalidOverride;
        }
        const inner = module.types.get(ov.ty).inner;
        if (inner != .Scalar) {
            _.last_error = .Override { handle: handle, reason: "override type must be scalar" };
            return error.InvalidOverride;
        }
        if (init_h := ov.init) {
            if (init_h.index() >= module.global_expressions.len()) {
                _.last_error = .Override { handle: handle, reason: "invalid initializer handle" };
                return error.InvalidOverride;
            }
        }
    }

    fn validateGlobalVariable(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        handle: Handle(GlobalVariable),
        type_flags: *const HandleVec(Type, TypeFlags),
        seen_bindings: *std.ArrayListUnmanaged(ResourceBinding),
        has_immediate: *bool,
    ): void! {
        const gv = module.global_variables.get(handle);
        if (gv.ty.index() >= module.types.len()) {
            _.last_error = .GlobalVariable { handle: handle, err: .InvalidType(gv.ty) };
            return error.InvalidGlobalVariable;
        }
        const tf = type_flags.get(gv.ty);
        switch (gv.space) {
            .Function => {
                _.last_error = .GlobalVariable { handle: handle, err: .InvalidAddressSpace(gv.space) };
                return error.InvalidGlobalVariable;
            },
            .Immediate => {
                if (!_.capabilities.contains(Capabilities.IMMEDIATES)) {
                    _.last_error = .GlobalVariable { handle: handle, err: .MissingCapability(Capabilities.IMMEDIATES) };
                    return error.MissingCapability;
                }
                if (has_immediate.*) {
                    _.last_error = .GlobalVariable { handle: handle, err: .MultipleImmediateVariables };
                    return error.InvalidGlobalVariable;
                }
                has_immediate.* = true;
            },
            .Uniform | .Storage => {
                if (!tf.contains(TypeFlags.HOST_SHAREABLE)) {
                    const inner = module.types.get(gv.ty).inner;
                    if (inner != .BindingArray) {
                        _.last_error = .GlobalVariable { handle: handle, err: .InvalidType(gv.ty) };
                        return error.InvalidGlobalVariable;
                    }
                }
                if (_.flags.contains(ValidationFlags.BINDINGS)) {
                    if (rb := gv.binding) {
                        for (prev of seen_bindings.items) {
                            if (prev.eql(rb)) {
                                _.last_error = .GlobalVariable { handle: handle, err: .DuplicateBinding(rb) };
                                return error.InvalidGlobalVariable;
                            }
                        }
                        try seen_bindings.append(allocator, rb);
                    } else {
                        _.last_error = .GlobalVariable { handle: handle, err: .MissingBinding };
                        return error.InvalidGlobalVariable;
                    }
                }
            },
            .Handle => {
                if (_.flags.contains(ValidationFlags.BINDINGS)) {
                    if (rb := gv.binding) {
                        for (prev of seen_bindings.items) {
                            if (prev.eql(rb)) {
                                _.last_error = .GlobalVariable { handle: handle, err: .DuplicateBinding(rb) };
                                return error.InvalidGlobalVariable;
                            }
                        }
                        try seen_bindings.append(allocator, rb);
                    } else {
                        _.last_error = .GlobalVariable { handle: handle, err: .MissingBinding };
                        return error.InvalidGlobalVariable;
                    }
                }
            },
            else => {},
        }
    }

    fn validateEntryPoint(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        ep: *const EntryPoint,
        type_flags: *const HandleVec(Type, TypeFlags),
        callee_infos: *const HandleVec(Function, FunctionInfo),
        analyzer: *FunctionAnalyzer,
    ): FunctionInfo! {
        // Validate workgroup size for compute/task/mesh stages
        if (ep.stage.computeLike()) {
            if (ep.workgroup_size_overrides == null) {
                if (ep.workgroup_size[0] == 0 || ep.workgroup_size[1] == 0 || ep.workgroup_size[2] == 0) {
                    _.last_error = .EntryPoint {
                        stage: ep.stage,
                        name: ep.name,
                        err: .InvalidWorkgroupSize(ep.workgroup_size),
                    };
                    return error.InvalidEntryPoint;
                }
            }
        }

        // Validate early depth test capability
        if (ep.early_depth_test != null && !_.capabilities.contains(Capabilities.EARLY_DEPTH_TEST)) {
            _.last_error = .EntryPoint {
                stage: ep.stage,
                name: ep.name,
                err: .MissingCapability(Capabilities.EARLY_DEPTH_TEST),
            };
            return error.MissingCapability;
        }

        // Analyze entry point function body
        const fi = analyzer.analyze(allocator, module, &ep.function, type_flags, callee_infos) catch e => {
            if (fe := analyzer.last_error) {
                _.last_error = .EntryPoint {
                    stage: ep.stage,
                    name: ep.name,
                    err: .Function(fe),
                };
            }
            return e;
        };

        // Check stage compatibility
        const stage_flag = ShaderStages.fromStage(ep.stage);
        if (!fi.available_stages.contains(stage_flag)) {
            _.last_error = .EntryPoint {
                stage: ep.stage,
                name: ep.name,
                err: .StageNotSupported,
            };
            return error.InvalidEntryPoint;
        }

        // Validate input bindings
        if (_.flags.contains(ValidationFlags.BINDINGS)) {
            let in_locs = std.ArrayListUnmanaged(u32).empty;
            defer in_locs.deinit(allocator);
            for (arg of ep.function.arguments.items) {
                try _.validateVaryingBinding(allocator, module, ep, arg.ty, arg.binding, &in_locs);
            }
            if (res := ep.function.result) {
                let out_locs = std.ArrayListUnmanaged(u32).empty;
                defer out_locs.deinit(allocator);
                try _.validateVaryingBinding(allocator, module, ep, res.ty, res.binding, &out_locs);
            }
        }

        return fi;
    }

    fn validateVaryingBinding(
        *_,
        allocator: std.mem.Allocator,
        module: *const Module,
        ep: *const EntryPoint,
        ty_handle: Handle(Type),
        binding: Binding?,
        seen_locations: *std.ArrayListUnmanaged(u32),
    ): void! {
        if (b := binding) {
            switch (b) {
                .Location { location, blend_src } => {
                    if (blend_src != null && !_.capabilities.contains(Capabilities.DUAL_SOURCE_BLENDING)) {
                        _.last_error = .EntryPoint {
                            stage: ep.stage,
                            name: ep.name,
                            err: .MissingCapability(Capabilities.DUAL_SOURCE_BLENDING),
                        };
                        return error.MissingCapability;
                    }
                    if (blend_src == null) {
                        for (prev of seen_locations.items) {
                            if (prev == location) {
                                _.last_error = .EntryPoint {
                                    stage: ep.stage,
                                    name: ep.name,
                                    err: .DuplicateLocation(location),
                                };
                                return error.InvalidEntryPoint;
                            }
                        }
                        try seen_locations.append(allocator, location);
                    }
                },
                .BuiltIn(bi) => {
                    if (bi == .ViewIndex && !_.capabilities.contains(Capabilities.MULTIVIEW)) {
                        _.last_error = .EntryPoint {
                            stage: ep.stage,
                            name: ep.name,
                            err: .MissingCapability(Capabilities.MULTIVIEW),
                        };
                        return error.MissingCapability;
                    }
                    if (bi == .PrimitiveIndex && !_.capabilities.contains(Capabilities.PRIMITIVE_INDEX)) {
                        _.last_error = .EntryPoint {
                            stage: ep.stage,
                            name: ep.name,
                            err: .MissingCapability(Capabilities.PRIMITIVE_INDEX),
                        };
                        return error.MissingCapability;
                    }
                },
            }
            return;
        }
        // No direct binding: must be a struct whose members all have bindings
        let missing_binding = false;
        switch (module.types.get(ty_handle).inner) {
            .Struct { members } => {
                for (m of members) {
                    try _.validateVaryingBinding(allocator, module, ep, m.ty, m.binding, seen_locations);
                }
            },
            else => {
                missing_binding = true;
            },
        }
        if (missing_binding) {
            _.last_error = .EntryPoint {
                stage: ep.stage,
                name: ep.name,
                err: .MissingBinding,
            };
            return error.InvalidEntryPoint;
        }
    }
}
