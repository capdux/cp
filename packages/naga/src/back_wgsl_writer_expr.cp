// WGSL backend expression, type, literal, and attribute emission helpers.
// Ported from `naga-31.0.1/src/back/wgsl/{mod,writer}.rs`.

const std = @import("std");
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    BuiltIn,
    Binding,
    Interpolation,
    Sampling,
    StorageAccess,
    ImageDimension,
    ImageClass,
    StorageFormat,
    ArraySize,
    CooperativeSize,
    CooperativeRole,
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
    MathFunction,
    RelationalFunction,
    AtomicFunction,
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
    DerivativeAxis,
    DerivativeControl,
    HitObjectQuery,
} from "./ir_expr.cp";
import {
    Function,
    EntryPoint,
    Module,
    ShaderStage,
    DiagnosticFilter,
    FilterableTriggeringRule,
    Severity,
    StandardFilterableTriggeringRule,
} from "./ir_stmt.cp";
import {
    scalarToWgsl,
    vectorSizeToWgsl,
    addressSpaceToWgsl,
    storageAccessToWgsl,
    interpolationToWgsl,
    samplingToWgsl,
    storageFormatToWgsl,
    builtInToWgsl,
    mathFunctionToWgsl,
    relationalFunctionToWgsl,
    unaryOpToWgsl,
    binaryOpToWgsl,
    imageDimensionToWgsl,
} from "./common.cp";
import { NameKey, NameMap, EntryPointIndex } from "./proc_namer.cp";
import { TypeResolution } from "./proc_typifier.cp";
import {
    Level,
    COMPONENTS,
    NeedBakeExpressions,
    FunctionType,
    FunctionCtx,
    BinaryOperation,
} from "./back_common.cp";
import { FunctionInfo, Capabilities } from "./valid_types.cp";
import { severityToWgsl, standardRuleToWgsl } from "./proc_extra.cp";

/// Prefix for synthetic baked expression names in WGSL output.
pub const WGSL_BAKE_PREFIX: string = "_e";

/// Configuration flags for `WgslWriter`.
/// Mirrors `naga::back::wgsl::WriterFlags`.
pub struct WgslWriterFlags {
    bits: u32 = 0,

    pub const EMPTY: WgslWriterFlags = WgslWriterFlags{ bits: 0 };
    /// Always annotate the type information instead of inferring it.
    pub const EXPLICIT_TYPES: WgslWriterFlags = WgslWriterFlags{ bits: 1 << 0 };

    static fn empty(): WgslWriterFlags {
        return WgslWriterFlags.EMPTY;
    }

    fn contains(other: WgslWriterFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: WgslWriterFlags): WgslWriterFlags {
        return WgslWriterFlags{ bits: _.bits | other.bits };
    }
}

/// Error set returned by the WGSL backend.
/// Mirrors `naga::back::wgsl::Error`.
pub err WgslBackError {
    FmtError,
    OutOfMemory,
    Custom,
    Unimplemented,
    UnsupportedRelationalFunction,
    UnsupportedFeature,
}

/// Returns the set of IR capabilities supported by the WGSL backend.
/// Mirrors `naga::back::wgsl::supported_capabilities`.
pub fn wgslSupportedCapabilities(): Capabilities {
    return Capabilities.ALL;
}

/// Returns the WGSL atomic function suffix (`"Add"`, `"Sub"`, `"Exchange"`, `"CompareExchangeWeak"`, etc.).
pub fn atomicFunctionToWgsl(fun: AtomicFunction): string {
    return switch (fun) {
        .Add => "Add",
        .Subtract => "Sub",
        .And => "And",
        .InclusiveOr => "Or",
        .ExclusiveOr => "Xor",
        .Min => "Min",
        .Max => "Max",
        .Exchange { compare } => if (compare == null) "Exchange" else "CompareExchangeWeak",
    };
}

/// Returns the WGSL spelling of a `DerivativeAxis` + `DerivativeControl`.
pub fn derivativeToWgsl(axis: DerivativeAxis, ctrl: DerivativeControl): string {
    return switch (axis) {
        .X => switch (ctrl) {
            .Coarse => "dpdxCoarse",
            .Fine => "dpdxFine",
            .None => "dpdx",
        },
        .Y => switch (ctrl) {
            .Coarse => "dpdyCoarse",
            .Fine => "dpdyFine",
            .None => "dpdy",
        },
        .Width => switch (ctrl) {
            .Coarse => "fwidthCoarse",
            .Fine => "fwidthFine",
            .None => "fwidth",
        },
    };
}

/// Returns the WGSL spelling of a `CooperativeSize` (`"8"` or `"16"`).
pub fn cooperativeSizeToWgsl(sz: CooperativeSize): string {
    return switch (sz) {
        .Eight => "8",
        .Sixteen => "16",
    };
}

/// Returns the WGSL spelling of a `CooperativeRole`.
pub fn cooperativeRoleToWgsl(role: CooperativeRole): string {
    return switch (role) {
        .A => "A",
        .B => "B",
        .C => "C",
    };
}

/// Appends formatted output into a byte buffer.
pub fn wgslAppendFmt(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    comptime fmt: string,
    args: anytype,
): void! {
    const tmp = try std.fmt.allocPrint(allocator, fmt, args);
    defer { unsafe { allocator.free(tmp); } }
    try out.appendSlice(allocator, tmp);
}

/// Emits a WGSL diagnostic filter rule name (`derivative_uniformity`, `subgroup_uniformity`, etc.).
pub fn writeWgslDiagnosticRule(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    rule: FilterableTriggeringRule,
): void! {
    switch (rule) {
        .Standard(sr) => try out.appendSlice(allocator, standardRuleToWgsl(sr)),
        .Unknown(name) => try out.appendSlice(allocator, name),
        .User { prefix, name } => {
            try out.appendSlice(allocator, prefix);
            try out.append(allocator, '.');
            try out.appendSlice(allocator, name);
        },
    }
}

/// Emits a WGSL `@diagnostic(severity, rule)` attribute or module-level `diagnostic(severity, rule);`.
pub fn writeWgslDiagnosticFilter(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    filter: DiagnosticFilter,
    is_attribute: bool,
): void! {
    if (is_attribute) {
        try out.appendSlice(allocator, "@diagnostic(");
    } else {
        try out.appendSlice(allocator, "diagnostic(");
    }
    try out.appendSlice(allocator, severityToWgsl(filter.new_severity));
    try out.appendSlice(allocator, ", ");
    try writeWgslDiagnosticRule(allocator, out, filter.triggering_rule);
    if (is_attribute) {
        try out.appendSlice(allocator, ") ");
    } else {
        try out.appendSlice(allocator, ");\n");
    }
}

/// Emits WGSL binding attributes (`@builtin(...)`, `@location(...)`, `@interpolate(...)`, `@blend_src(...)`, `@invariant`).
pub fn writeWgslBindingAttributes(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    binding: Binding,
    stage: ShaderStage?,
): void! {
    * = stage;
    switch (binding) {
        .BuiltIn(bi) => {
            switch (bi) {
                .Position { invariant } => {
                    if (invariant) {
                        try out.appendSlice(allocator, "@invariant ");
                    }
                    try out.appendSlice(allocator, "@builtin(position) ");
                },
                else => {
                    try wgslAppendFmt(allocator, out, "@builtin({s}) ", [builtInToWgsl(bi)]);
                },
            }
        },
        .Location { location, interpolation, sampling, blend_src, per_primitive } => {
            try wgslAppendFmt(allocator, out, "@location({d}) ", [location]);
            if (bsrc := blend_src) {
                try wgslAppendFmt(allocator, out, "@blend_src({d}) ", [bsrc]);
            }
            if (per_primitive) {
                try out.appendSlice(allocator, "@per_primitive ");
            }
            if (interp := interpolation) {
                if (samp := sampling) {
                    try wgslAppendFmt(
                        allocator,
                        out,
                        "@interpolate({s}, {s}) ",
                        [interpolationToWgsl(interp), samplingToWgsl(samp)],
                    );
                } else {
                    try wgslAppendFmt(
                        allocator,
                        out,
                        "@interpolate({s}) ",
                        [interpolationToWgsl(interp)],
                    );
                }
            }
        },
    }
}

/// Emits a WGSL type name for a `Handle(Type)`, using `names` for named structs.
pub fn writeWgslTypeHandle(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    module: *const Module,
    names: *const NameMap,
    handle: Handle(Type),
): void! {
    const ty = module.types.get(handle);
    switch (ty.inner) {
        .Struct => {
            if (name := names.get(.Type(handle))) {
                try out.appendSlice(allocator, name);
                return;
            }
            if (raw := ty.name) {
                try out.appendSlice(allocator, raw);
                return;
            }
            try wgslAppendFmt(allocator, out, "type_{d}", [handle.index()]);
        },
        else => {
            try writeWgslTypeInner(allocator, out, module, names, ty.inner);
        },
    }
}

/// Emits a WGSL type spelling for a `TypeInner`.
pub fn writeWgslTypeInner(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    module: *const Module,
    names: *const NameMap,
    inner: TypeInner,
): void! {
    switch (inner) {
        .Scalar(s) => try out.appendSlice(allocator, scalarToWgsl(s)),
        .Vector { size, scalar } => {
            try wgslAppendFmt(
                allocator,
                out,
                "{s}<{s}>",
                [vectorSizeToWgsl(size), scalarToWgsl(scalar)],
            );
        },
        .Matrix { columns, rows, scalar } => {
            try wgslAppendFmt(
                allocator,
                out,
                "mat{d}x{d}<{s}>",
                [columns.asU32(), rows.asU32(), scalarToWgsl(scalar)],
            );
        },
        .CooperativeMatrix { columns, rows, scalar, role } => {
            try wgslAppendFmt(
                allocator,
                out,
                "coop_mat{s}x{s}<{s}, {s}>",
                [
                    cooperativeSizeToWgsl(columns),
                    cooperativeSizeToWgsl(rows),
                    scalarToWgsl(scalar),
                    cooperativeRoleToWgsl(role),
                ],
            );
        },
        .Atomic(s) => {
            try wgslAppendFmt(allocator, out, "atomic<{s}>", [scalarToWgsl(s)]);
        },
        .Pointer { base, space } => {
            try out.appendSlice(allocator, "ptr<");
            try out.appendSlice(allocator, addressSpaceToWgsl(space));
            try out.appendSlice(allocator, ", ");
            try writeWgslTypeHandle(allocator, out, module, names, base);
            switch (space) {
                .Storage { access } => {
                    try out.appendSlice(allocator, ", ");
                    try out.appendSlice(allocator, storageAccessToWgsl(access));
                },
                else => {},
            }
            try out.append(allocator, '>');
        },
        .ValuePointer { size, scalar, space } => {
            try out.appendSlice(allocator, "ptr<");
            try out.appendSlice(allocator, addressSpaceToWgsl(space));
            try out.appendSlice(allocator, ", ");
            if (vs := size) {
                try wgslAppendFmt(
                    allocator,
                    out,
                    "{s}<{s}>",
                    [vectorSizeToWgsl(vs), scalarToWgsl(scalar)],
                );
            } else {
                try out.appendSlice(allocator, scalarToWgsl(scalar));
            }
            switch (space) {
                .Storage { access } => {
                    try out.appendSlice(allocator, ", ");
                    try out.appendSlice(allocator, storageAccessToWgsl(access));
                },
                else => {},
            }
            try out.append(allocator, '>');
        },
        .Array { base, size, stride } => {
            * = stride;
            try out.appendSlice(allocator, "array<");
            try writeWgslTypeHandle(allocator, out, module, names, base);
            switch (size) {
                .Constant(n) => try wgslAppendFmt(allocator, out, ", {d}>", [n]),
                .Pending(ov_ref) => {
                    const oh = Handle(Override).fromU32(ov_ref.raw());
                    if (ov_name := names.get(.Override(oh))) {
                        try wgslAppendFmt(allocator, out, ", {s}>", [ov_name]);
                    } else {
                        try wgslAppendFmt(allocator, out, ", override_{d}>", [oh.index()]);
                    }
                },
                .Dynamic => try out.append(allocator, '>'),
            }
        },
        .BindingArray { base, size } => {
            try out.appendSlice(allocator, "binding_array<");
            try writeWgslTypeHandle(allocator, out, module, names, base);
            switch (size) {
                .Constant(n) => try wgslAppendFmt(allocator, out, ", {d}>", [n]),
                .Pending(ov_ref) => {
                    const oh = Handle(Override).fromU32(ov_ref.raw());
                    if (ov_name := names.get(.Override(oh))) {
                        try wgslAppendFmt(allocator, out, ", {s}>", [ov_name]);
                    } else {
                        try wgslAppendFmt(allocator, out, ", override_{d}>", [oh.index()]);
                    }
                },
                .Dynamic => try out.append(allocator, '>'),
            }
        },
        .Struct => {
            try out.appendSlice(allocator, "/* anonymous struct */");
        },
        .Image { dim, arrayed, class: img_class } => {
            try writeWgslImageType(allocator, out, dim, arrayed, img_class);
        },
        .Sampler { comparison } => {
            try out.appendSlice(allocator, if (comparison) "sampler_comparison" else "sampler");
        },
        .AccelerationStructure { vertex_return } => {
            try out.appendSlice(allocator, if (vertex_return) "acceleration_structure<vertex_return>" else "acceleration_structure");
        },
        .RayQuery { vertex_return } => {
            try out.appendSlice(allocator, if (vertex_return) "ray_query<vertex_return>" else "ray_query");
        },
        .HitObject => try out.appendSlice(allocator, "hit_object"),
    }
}

/// Emits a WGSL texture type name (`texture_2d<f32>`, `texture_depth_2d_array`, `texture_storage_2d<rgba8unorm, write>`, etc.).
pub fn writeWgslImageType(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    dim: ImageDimension,
    arrayed: bool,
    img_class: ImageClass,
): void! {
    const dim_str = imageDimensionToWgsl(dim);
    const array_suffix: string = if (arrayed) "_array" else "";
    switch (img_class) {
        .Sampled { kind, multi } => {
            const ms_prefix: string = if (multi) "multisampled_" else "";
            const scalar_str: string = switch (kind) {
                .Float => "f32",
                .Sint => "i32",
                .Uint => "u32",
                else => "f32",
            };
            try wgslAppendFmt(
                allocator,
                out,
                "texture_{s}{s}{s}<{s}>",
                [ms_prefix, dim_str, array_suffix, scalar_str],
            );
        },
        .Depth { multi } => {
            const ms_prefix: string = if (multi) "multisampled_" else "";
            try wgslAppendFmt(
                allocator,
                out,
                "texture_depth_{s}{s}{s}",
                [ms_prefix, dim_str, array_suffix],
            );
        },
        .External => {
            try out.appendSlice(allocator, "texture_external");
        },
        .Storage { format, access } => {
            try wgslAppendFmt(
                allocator,
                out,
                "texture_storage_{s}{s}<{s}, {s}>",
                [dim_str, array_suffix, storageFormatToWgsl(format), storageAccessToWgsl(access)],
            );
        },
    }
}

/// Emits a WGSL `TypeResolution` (either a named `Handle` or an inline `Value`).
pub fn writeWgslTypeResolution(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    module: *const Module,
    names: *const NameMap,
    res: TypeResolution,
): void! {
    switch (res) {
        .Handle(h) => try writeWgslTypeHandle(allocator, out, module, names, h),
        .Value(inner) => try writeWgslTypeInner(allocator, out, module, names, inner),
    }
}

/// Formats a `Literal` into valid WGSL syntax (handling `f32`, `f16`, `i32`, `u32`, `i64`, `u64`, `bool`, and `i32::MIN`).
pub fn writeWgslLiteral(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    lit: Literal,
): void! {
    switch (lit) {
        .Bool(v) => try out.appendSlice(allocator, if (v) "true" else "false"),
        .I32(v) => {
            if (v == -2147483648) {
                // WGSL cannot parse `-2147483648i` directly because `2147483648` overflows i32.
                try out.appendSlice(allocator, "(-2147483647i - 1i)");
            } else {
                try wgslAppendFmt(allocator, out, "{d}i", [v]);
            }
        },
        .U32(v) => try wgslAppendFmt(allocator, out, "{d}u", [v]),
        .U16(v) => try wgslAppendFmt(allocator, out, "{d}u", [v]),
        .I16(v) => try wgslAppendFmt(allocator, out, "{d}i", [v]),
        .I64(v) => try wgslAppendFmt(allocator, out, "{d}li", [v]),
        .U64(v) => try wgslAppendFmt(allocator, out, "{d}lu", [v]),
        .F32(v) => {
            if (std.math.isNan(v)) {
                try out.appendSlice(allocator, "bitcast<f32>(0x7fc00000u)");
            } else if (std.math.isInf(v)) {
                if (v < 0.0) {
                    try out.appendSlice(allocator, "bitcast<f32>(0xff800000u)");
                } else {
                    try out.appendSlice(allocator, "bitcast<f32>(0x7f800000u)");
                }
            } else {
                try writeWgslFloatWithSuffix(allocator, out, f64(v), "f");
            }
        },
        .F64(v) => {
            if (std.math.isNan(v)) {
                try out.appendSlice(allocator, "0.0lf");
            } else if (std.math.isInf(v)) {
                try out.appendSlice(allocator, if (v < 0.0) "-1e308lf" else "1e308lf");
            } else {
                try writeWgslFloatWithSuffix(allocator, out, v, "lf");
            }
        },
        .F16(v) => {
            const vf = f64(f32(v));
            try writeWgslFloatWithSuffix(allocator, out, vf, "h");
        },
        .AbstractInt(v) => try wgslAppendFmt(allocator, out, "{d}", [v]),
        .AbstractFloat(v) => try writeWgslFloatWithSuffix(allocator, out, v, ""),
    }
}

/// Helper to ensure float literals always contain a decimal point or exponent before their suffix.
fn writeWgslFloatWithSuffix(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    val: f64,
    suffix: string,
): void! {
    let buf: [64]u8 = [0; 64];
    const s = std.fmt.bufPrint(&buf, "{d}", [val]) catch "0.0";
    try out.appendSlice(allocator, s);
    let has_dot_or_exp = false;
    for (ch of s) {
        if (ch == '.' || ch == 'e' || ch == 'E') {
            has_dot_or_exp = true;
            break;
        }
    }
    if (!has_dot_or_exp) {
        try out.appendSlice(allocator, ".0");
    }
    try out.appendSlice(allocator, suffix);
}

/// Emits a global/const expression from `module.global_expressions`.
pub fn writeWgslGlobalExpression(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    module: *const Module,
    names: *const NameMap,
    handle: Handle(Expression),
): void! {
    const expr = module.global_expressions.get(handle);
    switch (expr) {
        .Literal(lit) => try writeWgslLiteral(allocator, out, lit),
        .Constant(ch) => {
            if (name := names.get(.Constant(ch))) {
                try out.appendSlice(allocator, name);
            } else {
                const c = module.constants.get(ch);
                try writeWgslGlobalExpression(allocator, out, module, names, c.init);
            }
        },
        .Override(oh) => {
            if (name := names.get(.Override(oh))) {
                try out.appendSlice(allocator, name);
            } else {
                try wgslAppendFmt(allocator, out, "override_{d}", [oh.index()]);
            }
        },
        .ZeroValue(ty) => {
            try writeWgslTypeHandle(allocator, out, module, names, ty);
            try out.appendSlice(allocator, "()");
        },
        .Compose { ty, components } => {
            try writeWgslTypeHandle(allocator, out, module, names, ty);
            try out.append(allocator, '(');
            let i: usize = 0;
            while (i < components.len) {
                if (i > 0) {
                    try out.appendSlice(allocator, ", ");
                }
                try writeWgslGlobalExpression(allocator, out, module, names, components[i]);
                i += 1;
            }
            try out.append(allocator, ')');
        },
        .Splat { size, value } => {
            try wgslAppendFmt(allocator, out, "{s}(", [vectorSizeToWgsl(size)]);
            try writeWgslGlobalExpression(allocator, out, module, names, value);
            try out.append(allocator, ')');
        },
        .Swizzle { size, vector, pattern } => {
            try out.append(allocator, '(');
            try writeWgslGlobalExpression(allocator, out, module, names, vector);
            try out.appendSlice(allocator, ").");
            let i: usize = 0;
            while (i < size.asUsize()) {
                try out.append(allocator, COMPONENTS[pattern[i].index()]);
                i += 1;
            }
        },
        .Access { base, index } => {
            try writeWgslGlobalExpression(allocator, out, module, names, base);
            try out.append(allocator, '[');
            try writeWgslGlobalExpression(allocator, out, module, names, index);
            try out.append(allocator, ']');
        },
        .AccessIndex { base, index } => {
            try writeWgslGlobalExpression(allocator, out, module, names, base);
            try wgslAppendFmt(allocator, out, "[{d}]", [index]);
        },
        .Unary { op, expr: sub } => {
            try out.appendSlice(allocator, unaryOpToWgsl(op));
            try out.append(allocator, '(');
            try writeWgslGlobalExpression(allocator, out, module, names, sub);
            try out.append(allocator, ')');
        },
        .Binary { op, left, right } => {
            try out.append(allocator, '(');
            try writeWgslGlobalExpression(allocator, out, module, names, left);
            try wgslAppendFmt(allocator, out, " {s} ", [binaryOpToWgsl(op)]);
            try writeWgslGlobalExpression(allocator, out, module, names, right);
            try out.append(allocator, ')');
        },
        .Select { condition, accept, reject } => {
            try out.appendSlice(allocator, "select(");
            try writeWgslGlobalExpression(allocator, out, module, names, reject);
            try out.appendSlice(allocator, ", ");
            try writeWgslGlobalExpression(allocator, out, module, names, accept);
            try out.appendSlice(allocator, ", ");
            try writeWgslGlobalExpression(allocator, out, module, names, condition);
            try out.append(allocator, ')');
        },
        .As { expr: sub, target } => {
            try out.appendSlice(allocator, scalarToWgsl(target));
            try out.append(allocator, '(');
            try writeWgslGlobalExpression(allocator, out, module, names, sub);
            try out.append(allocator, ')');
        },
        .Bitcast { expr: sub, ty } => {
            try out.appendSlice(allocator, "bitcast<");
            try writeWgslTypeHandle(allocator, out, module, names, ty);
            try out.appendSlice(allocator, ">(");
            try writeWgslGlobalExpression(allocator, out, module, names, sub);
            try out.append(allocator, ')');
        },
        .Math { fun, arg, arg1, arg2, arg3 } => {
            try out.appendSlice(allocator, mathFunctionToWgsl(fun));
            try out.append(allocator, '(');
            try writeWgslGlobalExpression(allocator, out, module, names, arg);
            if (a1 := arg1) {
                try out.appendSlice(allocator, ", ");
                try writeWgslGlobalExpression(allocator, out, module, names, a1);
            }
            if (a2 := arg2) {
                try out.appendSlice(allocator, ", ");
                try writeWgslGlobalExpression(allocator, out, module, names, a2);
            }
            if (a3 := arg3) {
                try out.appendSlice(allocator, ", ");
                try writeWgslGlobalExpression(allocator, out, module, names, a3);
            }
            try out.append(allocator, ')');
        },
        .Relational { fun, argument } => {
            try out.appendSlice(allocator, relationalFunctionToWgsl(fun));
            try out.append(allocator, '(');
            try writeWgslGlobalExpression(allocator, out, module, names, argument);
            try out.append(allocator, ')');
        },
        else => {
            try out.appendSlice(allocator, "/* unsupported const expr */");
        },
    }
}

/// Shared expression-emission context for WGSL function bodies.
pub struct WgslExprEmitter {
    names: *const NameMap,
    need_bake: *const NeedBakeExpressions,
    baked_names: *const std.ArrayListUnmanaged(BakedNameEntry),
    flags: WgslWriterFlags,

    /// Looks up the baked temporary variable name for `handle`, if it has already been emitted.
    fn getBakedName(handle: Handle(Expression)): string? {
        for (e of _.baked_names.items) {
            if (e.handle.eql(handle)) {
                return e.name;
            }
        }
        return null;
    }

    /// Writes an expression reference: if `handle` was baked into a local `let`, writes its name;
    /// otherwise emits the expression inline.
    fn writeExpr(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        module: *const Module,
        func_ctx: *const FunctionCtx,
        handle: Handle(Expression),
    ): void! {
        if (baked := _.getBakedName(handle)) {
            try out.appendSlice(allocator, baked);
            return;
        }
        if (_.need_bake.contains(handle)) {
            try wgslAppendFmt(allocator, out, "{s}{d}", [WGSL_BAKE_PREFIX, handle.index()]);
            return;
        }
        try _.writeExprInner(allocator, out, module, func_ctx, handle);
    }

    /// Writes an expression wrapped in parentheses if it is a binary/unary/load/select expression
    /// that could bind loosely in an enclosing operator context.
    fn writeExprWithParens(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        module: *const Module,
        func_ctx: *const FunctionCtx,
        handle: Handle(Expression),
    ): void! {
        if (_.getBakedName(handle) != null || _.need_bake.contains(handle)) {
            try _.writeExpr(allocator, out, module, func_ctx, handle);
            return;
        }
        const expr = func_ctx.expressions.get(handle);
        const needs_parens = switch (expr) {
            .Binary | .Unary | .Load => true,
            else => false,
        };
        if (needs_parens) {
            try out.append(allocator, '(');
            try _.writeExprInner(allocator, out, module, func_ctx, handle);
            try out.append(allocator, ')');
        } else {
            try _.writeExprInner(allocator, out, module, func_ctx, handle);
        }
    }

    /// Emits the full WGSL syntax of `handle` (without checking `need_bake`).
    fn writeExprInner(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        module: *const Module,
        func_ctx: *const FunctionCtx,
        handle: Handle(Expression),
    ): void! {
        const expr = func_ctx.expressions.get(handle);
        switch (expr) {
            .Literal(lit) => try writeWgslLiteral(allocator, out, lit),
            .Constant(ch) => {
                if (name := _.names.get(.Constant(ch))) {
                    try out.appendSlice(allocator, name);
                } else {
                    const c = module.constants.get(ch);
                    try writeWgslGlobalExpression(allocator, out, module, _.names, c.init);
                }
            },
            .Override(oh) => {
                if (name := _.names.get(.Override(oh))) {
                    try out.appendSlice(allocator, name);
                } else {
                    try wgslAppendFmt(allocator, out, "override_{d}", [oh.index()]);
                }
            },
            .ZeroValue(ty) => {
                try writeWgslTypeHandle(allocator, out, module, _.names, ty);
                try out.appendSlice(allocator, "()");
            },
            .Compose { ty, components } => {
                try writeWgslTypeHandle(allocator, out, module, _.names, ty);
                try out.append(allocator, '(');
                let i: usize = 0;
                while (i < components.len) {
                    if (i > 0) {
                        try out.appendSlice(allocator, ", ");
                    }
                    try _.writeExpr(allocator, out, module, func_ctx, components[i]);
                    i += 1;
                }
                try out.append(allocator, ')');
            },
            .Access { base, index } => {
                try _.writeAccessBase(allocator, out, module, func_ctx, base);
                try out.append(allocator, '[');
                try _.writeExpr(allocator, out, module, func_ctx, index);
                try out.append(allocator, ']');
            },
            .AccessIndex { base, index } => {
                try _.writeAccessIndex(allocator, out, module, func_ctx, base, index);
            },
            .Splat { size, value } => {
                const resolved = func_ctx.resolveType(handle, &module.types);
                if (sc := resolved.scalar()) {
                    try wgslAppendFmt(
                        allocator,
                        out,
                        "{s}<{s}>(",
                        [vectorSizeToWgsl(size), scalarToWgsl(sc)],
                    );
                } else {
                    try wgslAppendFmt(allocator, out, "{s}(", [vectorSizeToWgsl(size)]);
                }
                try _.writeExpr(allocator, out, module, func_ctx, value);
                try out.append(allocator, ')');
            },
            .Swizzle { size, vector, pattern } => {
                try _.writeExprWithParens(allocator, out, module, func_ctx, vector);
                try out.append(allocator, '.');
                let i: usize = 0;
                while (i < size.asUsize()) {
                    try out.append(allocator, COMPONENTS[pattern[i].index()]);
                    i += 1;
                }
            },
            .FunctionArgument(arg_idx) => {
                const key: NameKey = switch (func_ctx.ty) {
                    .Function(fh) => .FunctionArgument { func: fh, arg: arg_idx },
                    .EntryPoint(ep) => .EntryPointArgument { ep: ep, arg: arg_idx },
                };
                if (name := _.names.get(key)) {
                    try out.appendSlice(allocator, name);
                } else {
                    try wgslAppendFmt(allocator, out, "param_{d}", [arg_idx]);
                }
            },
            .GlobalVariable(gv) => {
                if (name := _.names.get(.GlobalVariable(gv))) {
                    try out.appendSlice(allocator, name);
                } else {
                    try wgslAppendFmt(allocator, out, "global_{d}", [gv.index()]);
                }
            },
            .LocalVariable(lv) => {
                const key: NameKey = switch (func_ctx.ty) {
                    .Function(fh) => .FunctionLocal { func: fh, local: lv },
                    .EntryPoint(ep) => .EntryPointLocal { ep: ep, local: lv },
                };
                if (name := _.names.get(key)) {
                    try out.appendSlice(allocator, name);
                } else {
                    try wgslAppendFmt(allocator, out, "local_{d}", [lv.index()]);
                }
            },
            .Load { pointer } => {
                // In WGSL, local/global variables and access chains auto-dereference on load,
                // whereas pointer function parameters require explicit `*ptr`.
                if (_.isPointerParam(func_ctx, module, pointer)) {
                    try out.appendSlice(allocator, "(*");
                    try _.writeExprWithParens(allocator, out, module, func_ctx, pointer);
                    try out.append(allocator, ')');
                } else {
                    try _.writeExpr(allocator, out, module, func_ctx, pointer);
                }
            },
            .ImageSample { image, sampler, gather, coordinate, array_index, offset, level, depth_ref, clamp_to_edge } => {
                try _.writeImageSample(
                    allocator,
                    out,
                    module,
                    func_ctx,
                    image,
                    sampler,
                    gather,
                    coordinate,
                    array_index,
                    offset,
                    level,
                    depth_ref,
                    clamp_to_edge,
                );
            },
            .ImageLoad { image, coordinate, array_index, sample, level } => {
                try out.appendSlice(allocator, "textureLoad(");
                try _.writeExpr(allocator, out, module, func_ctx, image);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, coordinate);
                if (ai := array_index) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, ai);
                }
                if (s := sample) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, s);
                } else if (l := level) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, l);
                }
                try out.append(allocator, ')');
            },
            .ImageQuery { image, query } => {
                try _.writeImageQuery(allocator, out, module, func_ctx, image, query);
            },
            .Unary { op, expr: sub } => {
                try out.appendSlice(allocator, unaryOpToWgsl(op));
                try _.writeExprWithParens(allocator, out, module, func_ctx, sub);
            },
            .Binary { op, left, right } => {
                const prec = BinaryOperation.from(op).precedence();
                try _.writeBinaryOperand(allocator, out, module, func_ctx, left, prec, false);
                try wgslAppendFmt(allocator, out, " {s} ", [binaryOpToWgsl(op)]);
                try _.writeBinaryOperand(allocator, out, module, func_ctx, right, prec, true);
            },
            .Select { condition, accept, reject } => {
                // WGSL `select(false_val, true_val, cond)` puts reject first, accept second!
                try out.appendSlice(allocator, "select(");
                try _.writeExpr(allocator, out, module, func_ctx, reject);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, accept);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, condition);
                try out.append(allocator, ')');
            },
            .Derivative { axis, ctrl, expr: sub } => {
                try wgslAppendFmt(allocator, out, "{s}(", [derivativeToWgsl(axis, ctrl)]);
                try _.writeExpr(allocator, out, module, func_ctx, sub);
                try out.append(allocator, ')');
            },
            .Relational { fun, argument } => {
                try wgslAppendFmt(allocator, out, "{s}(", [relationalFunctionToWgsl(fun)]);
                try _.writeExpr(allocator, out, module, func_ctx, argument);
                try out.append(allocator, ')');
            },
            .Math { fun, arg, arg1, arg2, arg3 } => {
                try wgslAppendFmt(allocator, out, "{s}(", [mathFunctionToWgsl(fun)]);
                try _.writeExpr(allocator, out, module, func_ctx, arg);
                if (a1 := arg1) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, a1);
                }
                if (a2 := arg2) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, a2);
                }
                if (a3 := arg3) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, a3);
                }
                try out.append(allocator, ')');
            },
            .As { expr: sub, target } => {
                const sub_inner = func_ctx.resolveType(sub, &module.types);
                switch (sub_inner) {
                    .Vector { size } => {
                        try wgslAppendFmt(
                            allocator,
                            out,
                            "{s}<{s}>(",
                            [vectorSizeToWgsl(size), scalarToWgsl(target)],
                        );
                    },
                    .Matrix { columns, rows } => {
                        try wgslAppendFmt(
                            allocator,
                            out,
                            "mat{d}x{d}<{s}>(",
                            [columns.asU32(), rows.asU32(), scalarToWgsl(target)],
                        );
                    },
                    else => {
                        try wgslAppendFmt(allocator, out, "{s}(", [scalarToWgsl(target)]);
                    },
                }
                try _.writeExpr(allocator, out, module, func_ctx, sub);
                try out.append(allocator, ')');
            },
            .Bitcast { expr: sub, ty } => {
                try out.appendSlice(allocator, "bitcast<");
                try writeWgslTypeHandle(allocator, out, module, _.names, ty);
                try out.appendSlice(allocator, ">(");
                try _.writeExpr(allocator, out, module, func_ctx, sub);
                try out.append(allocator, ')');
            },
            .ArrayLength(ptr) => {
                try out.appendSlice(allocator, "arrayLength(&");
                try _.writeExpr(allocator, out, module, func_ctx, ptr);
                try out.append(allocator, ')');
            },
            .RayQueryVertexPositions { query, committed } => {
                const fn_name: string = if (committed) "rayQueryGetCommittedVertexPositions" else "rayQueryGetCandidateVertexPositions";
                try wgslAppendFmt(allocator, out, "{s}(&", [fn_name]);
                try _.writeExpr(allocator, out, module, func_ctx, query);
                try out.append(allocator, ')');
            },
            .RayQueryGetIntersection { query, committed } => {
                const fn_name: string = if (committed) "rayQueryGetCommittedIntersection" else "rayQueryGetCandidateIntersection";
                try wgslAppendFmt(allocator, out, "{s}(&", [fn_name]);
                try _.writeExpr(allocator, out, module, func_ctx, query);
                try out.append(allocator, ')');
            },
            .HitObjectQuery { hit_object, query } => {
                const fn_name: string = switch (query) {
                    .IsEmpty => "hitObjectIsEmpty",
                    .IsHit => "hitObjectIsHit",
                    .IsMiss => "hitObjectIsMiss",
                    .Intersection => "hitObjectGetIntersection",
                };
                try wgslAppendFmt(allocator, out, "{s}(", [fn_name]);
                try _.writeExpr(allocator, out, module, func_ctx, hit_object);
                try out.append(allocator, ')');
            },
            .CooperativeLoad { columns, rows, role, data } => {
                try wgslAppendFmt(
                    allocator,
                    out,
                    "coopLoadT<{s}, {s}, {s}>(&",
                    [cooperativeSizeToWgsl(columns), cooperativeSizeToWgsl(rows), cooperativeRoleToWgsl(role)],
                );
                try _.writeExpr(allocator, out, module, func_ctx, data.pointer);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, data.stride);
                try wgslAppendFmt(allocator, out, ", {s})", [if (data.row_major) "true" else "false"]);
            },
            .CooperativeMultiplyAdd { a, b, c } => {
                try out.appendSlice(allocator, "coopMultiplyAdd(");
                try _.writeExpr(allocator, out, module, func_ctx, a);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, b);
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, c);
                try out.append(allocator, ')');
            },
            .CallResult | .AtomicResult | .WorkGroupUniformLoadResult | .RayQueryProceedResult | .SubgroupBallotResult | .SubgroupOperationResult => {
                try wgslAppendFmt(allocator, out, "{s}{d}", [WGSL_BAKE_PREFIX, handle.index()]);
            },
        }
    }

    fn writeBinaryOperand(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        module: *const Module,
        func_ctx: *const FunctionCtx,
        operand: Handle(Expression),
        parent_prec: u8,
        is_rhs: bool,
    ): void! {
        if (_.getBakedName(operand) != null || _.need_bake.contains(operand)) {
            try _.writeExpr(allocator, out, module, func_ctx, operand);
            return;
        }
        const expr = func_ctx.expressions.get(operand);
        const needs_parens = switch (expr) {
            .Binary { op } => blk: {
                const child_prec = BinaryOperation.from(op).precedence();
                break :blk if (is_rhs) (child_prec <= parent_prec) else (child_prec < parent_prec);
            },
            else => false,
        };
        if (needs_parens) {
            try out.append(allocator, '(');
            try _.writeExprInner(allocator, out, module, func_ctx, operand);
            try out.append(allocator, ')');
        } else {
            try _.writeExprInner(allocator, out, module, func_ctx, operand);
        }
    }

    fn isPointerParam(
        func_ctx: *const FunctionCtx,
        module: *const Module,
        handle: Handle(Expression),
    ): bool {
        return switch (func_ctx.expressions.get(handle)) {
            .FunctionArgument => switch (func_ctx.resolveType(handle, &module.types)) {
                .Pointer | .ValuePointer => true,
                else => false,
            },
            else => false,
        };
    }

    fn writeAccessBase(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        module: *const Module,
        func_ctx: *const FunctionCtx,
        base: Handle(Expression),
    ): void! {
        if (_.isPointerParam(func_ctx, module, base)) {
            try out.appendSlice(allocator, "(*");
            try _.writeExpr(allocator, out, module, func_ctx, base);
            try out.append(allocator, ')');
        } else {
            try _.writeExprWithParens(allocator, out, module, func_ctx, base);
        }
    }

    fn writeAccessIndex(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        module: *const Module,
        func_ctx: *const FunctionCtx,
        base: Handle(Expression),
        index: u32,
    ): void! {
        const base_res = func_ctx.resolveTypeResolution(base);
        const base_inner = base_res.innerWith(&module.types);
        const target_ty: Handle(Type)? = switch (base_inner) {
            .Pointer { base: ptr_base } => ptr_base,
            else => switch (base_res) {
                .Handle(h) => h,
                .Value => null,
            },
        };

        try _.writeAccessBase(allocator, out, module, func_ctx, base);

        if (th := target_ty) {
            switch (module.types.get(th).inner) {
                .Struct => {
                    try out.append(allocator, '.');
                    if (mname := _.names.get(.StructMember { ty: th, member: index })) {
                        try out.appendSlice(allocator, mname);
                    } else {
                        try wgslAppendFmt(allocator, out, "member_{d}", [index]);
                    }
                    return;
                },
                else => {},
            }
        }

        // Vector component access uses `.x`/`.y`/`.z`/`.w`
        const is_vec = switch (base_inner) {
            .Vector => true,
            .ValuePointer { size } => size != null,
            .Pointer { base: ptr_base } => switch (module.types.get(ptr_base).inner) {
                .Vector => true,
                else => false,
            },
            else => false,
        };
        if (is_vec && index < 4) {
            try out.append(allocator, '.');
            try out.append(allocator, COMPONENTS[usize(index)]);
            return;
        }

        try wgslAppendFmt(allocator, out, "[{d}]", [index]);
    }

    fn writeImageSample(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        module: *const Module,
        func_ctx: *const FunctionCtx,
        image: Handle(Expression),
        sampler: Handle(Expression),
        gather: SwizzleComponent?,
        coordinate: Handle(Expression),
        array_index: Handle(Expression)?,
        offset: Handle(Expression)?,
        level: SampleLevel,
        depth_ref: Handle(Expression)?,
        clamp_to_edge: bool,
    ): void! {
        if (clamp_to_edge) {
            try out.appendSlice(allocator, "textureSampleBaseClampToEdge(");
            try _.writeExpr(allocator, out, module, func_ctx, image);
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, module, func_ctx, sampler);
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, module, func_ctx, coordinate);
            try out.append(allocator, ')');
            return;
        }

        if (g := gather) {
            const is_depth = depth_ref != null;
            try out.appendSlice(allocator, if (is_depth) "textureGatherCompare(" else "textureGather(");
            if (!is_depth) {
                try wgslAppendFmt(allocator, out, "{d}, ", [g.index()]);
            }
            try _.writeExpr(allocator, out, module, func_ctx, image);
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, module, func_ctx, sampler);
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, module, func_ctx, coordinate);
            if (ai := array_index) {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, ai);
            }
            if (dr := depth_ref) {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, dr);
            }
            if (off := offset) {
                try out.appendSlice(allocator, ", ");
                try _.writeExpr(allocator, out, module, func_ctx, off);
            }
            try out.append(allocator, ')');
            return;
        }

        const is_compare = depth_ref != null;
        const fn_name: string = if (is_compare) switch (level) {
            .Auto => "textureSampleCompare",
            .Zero => "textureSampleCompareLevel",
            else => "textureSampleCompareLevel",
        } else switch (level) {
            .Auto => "textureSample",
            .Zero | .Exact => "textureSampleLevel",
            .Bias => "textureSampleBias",
            .Gradient => "textureSampleGrad",
        };

        try wgslAppendFmt(allocator, out, "{s}(", [fn_name]);
        try _.writeExpr(allocator, out, module, func_ctx, image);
        try out.appendSlice(allocator, ", ");
        try _.writeExpr(allocator, out, module, func_ctx, sampler);
        try out.appendSlice(allocator, ", ");
        try _.writeExpr(allocator, out, module, func_ctx, coordinate);
        if (ai := array_index) {
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, module, func_ctx, ai);
        }
        if (dr := depth_ref) {
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, module, func_ctx, dr);
        } else {
            switch (level) {
                .Auto => {},
                .Zero => try out.appendSlice(allocator, ", 0.0"),
                .Exact(e) => {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, e);
                },
                .Bias(b) => {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, b);
                },
                .Gradient { x, y } => {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, x);
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, y);
                },
            }
        }
        if (off := offset) {
            try out.appendSlice(allocator, ", ");
            try _.writeExpr(allocator, out, module, func_ctx, off);
        }
        try out.append(allocator, ')');
    }

    fn writeImageQuery(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        module: *const Module,
        func_ctx: *const FunctionCtx,
        image: Handle(Expression),
        query: ImageQuery,
    ): void! {
        switch (query) {
            .Size { level } => {
                try out.appendSlice(allocator, "textureDimensions(");
                try _.writeExpr(allocator, out, module, func_ctx, image);
                if (l := level) {
                    try out.appendSlice(allocator, ", ");
                    try _.writeExpr(allocator, out, module, func_ctx, l);
                }
                try out.append(allocator, ')');
            },
            .NumLevels => {
                try out.appendSlice(allocator, "textureNumLevels(");
                try _.writeExpr(allocator, out, module, func_ctx, image);
                try out.append(allocator, ')');
            },
            .NumLayers => {
                try out.appendSlice(allocator, "textureNumLayers(");
                try _.writeExpr(allocator, out, module, func_ctx, image);
                try out.append(allocator, ')');
            },
            .NumSamples => {
                try out.appendSlice(allocator, "textureNumSamples(");
                try _.writeExpr(allocator, out, module, func_ctx, image);
                try out.append(allocator, ')');
            },
        }
    }
}

/// Entry mapping a baked expression handle to its allocated WGSL local identifier.
pub struct BakedNameEntry {
    handle: Handle(Expression),
    name: []u8,
}
