// GLSL Frontend AST, HIR expressions, qualifiers, options, and std140/std430 layout calculator.
// Ported from `naga-31.0.1/src/front/glsl/{ast,offset,mod}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "./span.cp";
import { Handle, Arena, UniqueArena } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    StorageAccess,
    StorageFormat,
    Binding,
    Interpolation,
    Sampling,
    StructMember,
    ArraySize,
} from "./ir_types.cp";
import {
    Expression,
    Constant,
    Override,
    GlobalVariable,
    Literal,
    UnaryOperator,
    BinaryOperator,
    MathFunction,
    RelationalFunction,
    DerivativeAxis,
    DerivativeControl,
    AtomicFunction,
    SubgroupOperation,
    CollectiveOperation,
} from "./ir_expr.cp";
import { Function, ShaderStage, EarlyDepthTest } from "./ir_stmt.cp";
import { roundUp } from "./proc_layouter.cp";
import { GlslError, GlslErrorKind } from "./front_glsl_error.cp";

/// A key-value `#define` pair passed via `GlslOptions`.
pub struct GlslDefine {
    name: string,
    value: string,
}

/// Configuration options for GLSL parsing.
/// Mirrors `naga::front::glsl::Options`.
pub struct GlslOptions {
    stage: ShaderStage,
    defines: []const GlslDefine = [],

    static fn fromStage(stage: ShaderStage): GlslOptions {
        return GlslOptions{
            stage: stage,
            defines: [],
        };
    }

    static fn withDefines(stage: ShaderStage, defines: []const GlslDefine): GlslOptions {
        return GlslOptions{
            stage: stage,
            defines: defines,
        };
    }
}

/// GLSL language profile (`core`, `es`, `compatibility`).
pub enum GlslProfile: u8 {
    Core = 0,
    Es = 1,
    Compatibility = 2,
}

/// GLSL precision qualifier (`lowp`, `mediump`, `highp`).
pub enum Precision: u8 {
    Low = 0,
    Medium = 1,
    High = 2,
}

/// GLSL storage qualifier on a variable or interface block.
pub enum StorageQualifier {
    AddressSpace: AddressSpace,
    Input,
    Output,
    Const,

    fn isConst(): bool {
        return _ == .Const;
    }

    fn isInput(): bool {
        return _ == .Input;
    }

    fn isOutput(): bool {
        return _ == .Output;
    }

    fn eql(other: StorageQualifier): bool {
        return switch (_) {
            .AddressSpace(a) => switch (other) {
                .AddressSpace(b) => a.eql(b),
                else => false,
            },
            .Input => other == .Input,
            .Output => other == .Output,
            .Const => other == .Const,
        };
    }
}

/// Interface block memory layout rule (`std140` vs `std430`).
pub enum StructLayout: u8 {
    Std140 = 0,
    Std430 = 1,
}

/// Function parameter passing qualifier (`in`, `out`, `inout`, `const`).
pub enum ParameterQualifier: u8 {
    In = 0,
    Out = 1,
    InOut = 2,
    Const = 3,

    fn isLhs(): bool {
        return _ == .Out || _ == .InOut;
    }

    fn isRead(): bool {
        return _ == .In || _ == .InOut || _ == .Const;
    }

    fn isWrite(): bool {
        return _ == .Out || _ == .InOut;
    }
}

/// Key for a `layout(...)` qualifier entry.
pub enum QualifierKey {
    Named: string,
    Layout,
    Format,
    Index,

    fn eql(other: QualifierKey): bool {
        return switch (_) {
            .Named(a) => switch (other) {
                .Named(b) => std.mem.eql(u8, a, b),
                else => false,
            },
            .Layout => other == .Layout,
            .Format => other == .Format,
            .Index => other == .Index,
        };
    }
}

/// Value associated with a `layout(...)` qualifier key.
pub enum QualifierValue {
    None,
    Uint: u32,
    Layout: StructLayout,
    Format: StorageFormat,
}

/// Single entry in `TypeQualifiers.layout_qualifiers`.
pub struct LayoutQualifierEntry {
    key: QualifierKey,
    value: QualifierValue,
    span: Span,
    used: bool = false,
}

/// Spanned qualifier wrapper.
pub struct SpannedStorage {
    value: StorageQualifier,
    span: Span,
}

pub struct SpannedInterpolation {
    value: Interpolation,
    span: Span,
}

pub struct SpannedPrecision {
    value: Precision,
    span: Span,
}

pub struct SpannedSampling {
    value: Sampling,
    span: Span,
}

pub struct SpannedStorageAccess {
    value: StorageAccess,
    span: Span,
}

/// Accumulated qualifiers parsed before a GLSL type specifier.
/// Mirrors `naga::front::glsl::ast::TypeQualifiers`.
pub struct TypeQualifiers {
    span: Span = Span.UNDEFINED,
    storage: SpannedStorage = SpannedStorage{
        value: .AddressSpace(.Function),
        span: Span.UNDEFINED,
    },
    has_explicit_storage: bool = false,
    invariant: Span? = null,
    interpolation: SpannedInterpolation? = null,
    precision: SpannedPrecision? = null,
    sampling: SpannedSampling? = null,
    storage_access: SpannedStorageAccess? = null,
    layout_qualifiers: ManagedVec<LayoutQualifierEntry> = ManagedVec<LayoutQualifierEntry>.init(std.heap.page_allocator),

    static fn init(): TypeQualifiers {
        return TypeQualifiers{
            span: Span.UNDEFINED,
            storage: SpannedStorage{
                value: .AddressSpace(.Function),
                span: Span.UNDEFINED,
            },
            has_explicit_storage: false,
            invariant: null,
            interpolation: null,
            precision: null,
            sampling: null,
            storage_access: null,
            layout_qualifiers: ManagedVec<LayoutQualifierEntry>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.layout_qualifiers.deinit();
    }

    fn setLayout(*_, allocator: std.mem.Allocator, key: QualifierKey, value: QualifierValue, span: Span): void! {
        for (*e of _.layout_qualifiers.items) {
            if (e.key.eql(key)) {
                e.value = value;
                e.span = span;
                e.used = false;
                return;
            }
        }
        if (_.layout_qualifiers.capacity() == 0) {
            _.layout_qualifiers.alloc = allocator;
        }
        try _.layout_qualifiers.push(LayoutQualifierEntry{
            key: key,
            value: value,
            span: span,
            used: false,
        });
    }

    fn takeLayoutNamed(*_, name: string): QualifierValue? {
        for (*e of _.layout_qualifiers.items) {
            if (!e.used) {
                switch (e.key) {
                    .Named(k) => {
                        if (std.mem.eql(u8, k, name)) {
                            e.used = true;
                            return e.value;
                        }
                    },
                    else => {},
                }
            }
        }
        return null;
    }

    fn takeLayoutUint(*_, name: string): u32? {
        if (v := _.takeLayoutNamed(name)) {
            return switch (v) {
                .Uint(n) => n,
                else => null,
            };
        }
        return null;
    }

    fn takeLayoutFlag(*_, name: string): bool {
        return _.takeLayoutNamed(name) != null;
    }

    fn takeStructLayout(*_): StructLayout? {
        for (*e of _.layout_qualifiers.items) {
            if (!e.used && e.key == .Layout) {
                e.used = true;
                return switch (e.value) {
                    .Layout(l) => l,
                    else => null,
                };
            }
        }
        return null;
    }

    fn takeStorageFormat(*_): StorageFormat? {
        for (*e of _.layout_qualifiers.items) {
            if (!e.used && e.key == .Format) {
                e.used = true;
                return switch (e.value) {
                    .Format(fmt) => fmt,
                    else => null,
                };
            }
        }
        return null;
    }

    fn takeIndex(*_): u32? {
        for (*e of _.layout_qualifiers.items) {
            if (!e.used && e.key == .Index) {
                e.used = true;
                return switch (e.value) {
                    .Uint(n) => n,
                    else => null,
                };
            }
        }
        return null;
    }

    /// Appends errors for any qualifier that was not consumed by the declaration.
    fn unusedErrors(allocator: std.mem.Allocator, errors: *ManagedVec<GlslError>): void! {
        * = allocator;
        if (inv_span := _.invariant) {
            try errors.push(GlslError.semantic("Invariant qualifier can only be used in in/out variables", inv_span));
        }
        if (interp := _.interpolation) {
            try errors.push(GlslError.semantic("Interpolation qualifiers can only be used in in/out variables", interp.span));
        }
        if (samp := _.sampling) {
            try errors.push(GlslError.semantic("Sampling qualifiers can only be used in in/out variables", samp.span));
        }
        if (acc := _.storage_access) {
            try errors.push(GlslError.semantic("Memory qualifiers can only be used in storage variables", acc.span));
        }
        for (e of _.layout_qualifiers.items) {
            if (!e.used) {
                try errors.push(GlslError.semantic("Unused layout qualifier", e.span));
            }
        }
    }
}

/// Kind of global symbol resolved in GLSL module scope.
pub enum GlobalLookupKind {
    Variable: Handle(GlobalVariable),
    Constant: {
        constant: Handle(Constant),
        ty: Handle(Type),
    },
    Override: {
        override_handle: Handle(Override),
        ty: Handle(Type),
    },
    BlockSelect: {
        variable: Handle(GlobalVariable),
        member_index: u32,
    },
}

/// Global variable/constant/block-member lookup entry.
pub struct GlobalLookup {
    kind: GlobalLookupKind,
    entry_arg: usize? = null,
    mutable: bool = false,
}

/// Parameter metadata for a GLSL function overload.
pub struct ParameterInfo {
    qualifier: ParameterQualifier = .In,
    depth: bool = false,
}

/// Identifier for a GLSL builtin function macro handler.
pub enum BuiltinMacroId: u16 {
    // Math & Trigonometry
    MathFunc = 0,
    Atan = 1,
    Mod = 2,
    Mix = 3,
    Clamp = 4,
    MinMax = 5,
    Modf = 6,
    Frexp = 7,
    Ldexp = 8,
    // Relational
    RelationalFunc = 9,
    VectorCompare = 10,
    Not = 11,
    // Bitcast
    FloatBitsToInt = 12,
    FloatBitsToUint = 13,
    IntBitsToFloat = 14,
    UintBitsToFloat = 15,
    // Matrix
    MatrixCompMult = 16,
    OuterProduct = 17,
    // Derivative
    Derivative = 18,
    // Texture
    Texture = 19,
    TextureProj = 20,
    TextureLod = 21,
    TextureOffset = 22,
    TexelFetch = 23,
    TexelFetchOffset = 24,
    TextureProjOffset = 25,
    TextureLodOffset = 26,
    TextureProjLod = 27,
    TextureProjLodOffset = 28,
    TextureGrad = 29,
    TextureGradOffset = 30,
    TextureProjGrad = 31,
    TextureProjGradOffset = 32,
    TextureGather = 33,
    TextureGatherOffset = 34,
    TextureSize = 35,
    TextureQueryLevels = 36,
    TextureSamples = 37,
    // Image
    ImageSize = 38,
    ImageLoad = 39,
    ImageStore = 40,
    ImageAtomic = 41,
    // Atomic
    Atomic = 42,
    AtomicCompSwap = 43,
    // Barrier
    ControlBarrier = 44,
    MemoryBarrier = 45,
    // Subgroup
    SubgroupBarrier = 46,
    SubgroupElect = 47,
    SubgroupBallot = 48,
    SubgroupBallotBitOp = 49,
    SubgroupBroadcast = 50,
    SubgroupBroadcastFirst = 51,
    SubgroupShuffle = 52,
    SubgroupCollective = 53,
    SubgroupQuad = 54,
    // Bitfield
    BitfieldExtract = 55,
    BitfieldInsert = 56,
    // Pack/Unpack
    PackUnpack = 57,
    // Combined sampler constructor (`sampler2D(tex, samp)`)
    CombineSampler = 58,
}

/// How a GLSL function overload is implemented.
pub enum FunctionKind {
    Call: Handle(Function),
    Macro: {
        id: BuiltinMacroId,
        sub_op: u16,
    },
}

/// A single overload of a GLSL function or builtin.
pub struct Overload {
    parameters: ManagedVec<Handle(Type)> = ManagedVec<Handle(Type)>.init(std.heap.page_allocator),
    parameters_info: ManagedVec<ParameterInfo> = ManagedVec<ParameterInfo>.init(std.heap.page_allocator),
    kind: FunctionKind,
    defined: bool = false,
    internal: bool = false,
    void: bool = false,

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.parameters.deinit();
        _.parameters_info.deinit();
    }
}

/// Bitflags tracking which builtin overload variations have already been generated.
pub struct BuiltinVariations {
    bits: u32 = 0,

    pub const EMPTY: BuiltinVariations = BuiltinVariations{ bits: 0 };
    pub const STANDARD: BuiltinVariations = BuiltinVariations{ bits: 1 << 0 };
    pub const DOUBLE: BuiltinVariations = BuiltinVariations{ bits: 1 << 1 };
    pub const CUBE_TEXTURES_ARRAY: BuiltinVariations = BuiltinVariations{ bits: 1 << 2 };
    pub const D2_MULTI_TEXTURES_ARRAY: BuiltinVariations = BuiltinVariations{ bits: 1 << 3 };

    fn contains(other: BuiltinVariations): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn insert(*_, other: BuiltinVariations) {
        _.bits |= other.bits;
    }

    fn unionWith(other: BuiltinVariations): BuiltinVariations {
        return BuiltinVariations{ bits: _.bits | other.bits };
    }
}

/// A GLSL function declaration holding one or more overloaded signatures.
pub struct FunctionDeclaration {
    name: string,
    overloads: ManagedVec<Overload> = ManagedVec<Overload>.init(std.heap.page_allocator),
    variations: BuiltinVariations = BuiltinVariations.EMPTY,

    static fn init(name: string): FunctionDeclaration {
        return FunctionDeclaration{
            name: name,
            overloads: ManagedVec<Overload>.init(std.heap.page_allocator),
            variations: BuiltinVariations.EMPTY,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*ov of _.overloads.items) {
            ov.deinit(allocator);
        }
        _.overloads.deinit();
    }
}

/// An entry point stage input/output argument collected during GLSL parsing.
pub struct EntryArg {
    name: string? = null,
    binding: Binding,
    handle: Handle(GlobalVariable),
    storage: StorageQualifier,
}

/// A resolved reference to a local, global, or constant variable in a function body.
pub struct VariableReference {
    expr: Handle(Expression),
    load: bool,
    mutable: bool,
    constant: Handle(Constant)? = null,
    constant_ty: Handle(Type)? = null,
    entry_arg: usize? = null,
}

/// Target of a GLSL function or type constructor call.
pub enum FunctionCallKind {
    TypeConstructor: Handle(Type),
    Function: string,
}

/// A GLSL function or constructor call expression in HIR.
pub struct FunctionCall {
    kind: FunctionCallKind,
    args: ManagedVec<Handle(HirExpr)> = ManagedVec<Handle(HirExpr)>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.args.deinit();
    }
}

/// High-level IR expression produced by the GLSL expression parser prior to Naga IR lowering.
/// Mirrors `naga::front::glsl::ast::HirExprKind`.
pub enum HirExprKind {
    /// Comma sequence expression `(a, b, c)`.
    Sequence: ManagedVec<Handle(HirExpr)>,
    /// Subscript access `base[index]`.
    Access: {
        base: Handle(HirExpr),
        index: Handle(HirExpr),
    },
    /// Member or swizzle selection `base.field`.
    Select: {
        base: Handle(HirExpr),
        field: string,
    },
    /// Scalar literal value.
    Literal: Literal,
    /// Binary expression `left op right`.
    Binary: {
        left: Handle(HirExpr),
        op: BinaryOperator,
        right: Handle(HirExpr),
    },
    /// Unary expression `op expr`.
    Unary: {
        op: UnaryOperator,
        expr: Handle(HirExpr),
    },
    /// Reference to a local/global/constant variable.
    Variable: VariableReference,
    /// Function or type constructor call.
    Call: FunctionCall,
    /// Ternary conditional `condition ? accept : reject`.
    Conditional: {
        condition: Handle(HirExpr),
        accept: Handle(HirExpr),
        reject: Handle(HirExpr),
    },
    /// Assignment `tgt = value`.
    Assign: {
        tgt: Handle(HirExpr),
        value: Handle(HirExpr),
    },
    /// Prefix or postfix `++` / `--`.
    PrePostfix: {
        op: BinaryOperator,
        postfix: bool,
        expr: Handle(HirExpr),
    },
    /// Method call `expr.name(args...)` (e.g. `arr.length()`).
    Method: {
        expr: Handle(HirExpr),
        name: string,
        args: ManagedVec<Handle(HirExpr)>,
    },

    fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .Sequence => |*seq| seq.deinit(),
            .Call => |*c| c.deinit(allocator),
            .Method => |*m| m.args.deinit(),
            else => {},
        }
    }
}

/// Spanned HIR expression node.
pub struct HirExpr {
    kind: HirExprKind,
    meta: Span,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.kind.deinit(allocator);
    }
}

/// Shader-level metadata collected from `#version`, `#extension`, `layout(...)`, and `precision`.
pub struct ProgramMeta {
    version: u16 = 450,
    profile: GlslProfile = .Core,
    stage: ShaderStage = .Vertex,
    workgroup_size: [3]u32 = [1, 1, 1],
    early_fragment_tests: bool = false,
    depth_mode: EarlyDepthTest? = null,
    default_precision_float: Precision = .High,
    default_precision_int: Precision = .High,
    extensions: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    static fn init(stage: ShaderStage): ProgramMeta {
        return ProgramMeta{
            version: 450,
            profile: .Core,
            stage: stage,
            workgroup_size: [1, 1, 1],
            early_fragment_tests: false,
            depth_mode: null,
            default_precision_float: .High,
            default_precision_int: .High,
            extensions: ManagedVec<string>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.extensions.deinit();
    }

    fn addExtension(*_, allocator: std.mem.Allocator, name: string): void! {
        for (ext of _.extensions.items) {
            if (std.mem.eql(u8, ext, name)) {
                return;
            }
        }
        if (_.extensions.capacity() == 0) {
            _.extensions.alloc = allocator;
        }
        try _.extensions.push(name);
    }

    fn hasExtension(name: string): bool {
        for (ext of _.extensions.items) {
            if (std.mem.eql(u8, ext, name)) {
                return true;
            }
        }
        return false;
    }
}

// ============================================================================
// std140 / std430 Struct & Array Offset Calculation (`front/glsl/offset.rs`)
// ============================================================================

/// Size and alignment computed for a type under `std140` or `std430`.
pub struct GlslTypeLayout {
    size: u32,
    alignment: u32,
}

/// Calculates the byte size and alignment of `ty` under `layout` (`std140` or `std430`),
/// validating unsupported `std140` matrix forms (`matCx2`, `f16matCxR`).
/// Mirrors `naga::front::glsl::offset::calculate_offset`.
pub fn calculateOffset(
    allocator: std.mem.Allocator,
    ty: Handle(Type),
    meta: Span,
    layout: StructLayout,
    types: *UniqueArena(Type),
    errors: *ManagedVec<GlslError>,
): GlslTypeLayout! {
    const inner = types.get(ty).inner;
    return switch (inner) {
        .Scalar(s) => GlslTypeLayout{
            size: u32(s.width),
            alignment: u32(s.width),
        },
        .Atomic(s) => GlslTypeLayout{
            size: u32(s.width),
            alignment: u32(s.width),
        },
        .Vector { size, scalar } => blk: {
            const count: u32 = size.asU32();
            const align_count: u32 = if (size == .Tri) 4 else count;
            break :blk GlslTypeLayout{
                size: count * u32(scalar.width),
                alignment: align_count * u32(scalar.width),
            };
        },
        .Matrix { columns, rows, scalar } => blk: {
            if (layout == .Std140) {
                if (scalar.kind == .Float && scalar.width == 2) {
                    try errors.push(GlslError.new(
                        .UnsupportedF16MatrixInStd140 {
                            columns: columns.asU8(),
                            rows: rows.asU8(),
                        },
                        meta,
                    ));
                } else if (rows == .Bi) {
                    try errors.push(GlslError.new(
                        .UnsupportedMatrixWithTwoRowsInStd140 {
                            columns: columns.asU8(),
                        },
                        meta,
                    ));
                }
            }
            const row_align_count: u32 = if (rows == .Tri) 4 else rows.asU32();
            let col_align: u32 = row_align_count * u32(scalar.width);
            if (layout == .Std140 && col_align < 16) {
                col_align = 16;
            }
            break :blk GlslTypeLayout{
                size: columns.asU32() * col_align,
                alignment: col_align,
            };
        },
        .Array { base, size, stride } => blk: {
            const elem_layout = try calculateOffset(allocator, base, meta, layout, types, errors);
            let arr_align = elem_layout.alignment;
            if (layout == .Std140) {
                arr_align = roundUp(16, arr_align);
            }
            const computed_stride = if (stride > 0) stride else roundUp(arr_align, elem_layout.size);
            const total_size: u32 = switch (size) {
                .Constant(n) => n * computed_stride,
                .Pending | .Dynamic => computed_stride,
            };
            break :blk GlslTypeLayout{
                size: total_size,
                alignment: arr_align,
            };
        },
        .Struct { members, span } => blk: {
            let max_align: u32 = if (layout == .Std140) 16 else 1;
            let offset: u32 = 0;
            for (m of members) {
                const ml = try calculateOffset(allocator, m.ty, meta, layout, types, errors);
                if (ml.alignment > max_align) {
                    max_align = ml.alignment;
                }
                offset = roundUp(ml.alignment, offset);
                offset += ml.size;
            }
            const total = if (span > 0) span else roundUp(max_align, offset);
            break :blk GlslTypeLayout{
                size: total,
                alignment: max_align,
            };
        },
        else => GlslTypeLayout{
            size: 0,
            alignment: 1,
        },
    };
}

/// Computes aligned member offsets and total struct span for `members` under `layout`.
pub fn layoutStructMembers(
    allocator: std.mem.Allocator,
    members: []StructMember,
    meta: Span,
    layout: StructLayout,
    types: *UniqueArena(Type),
    errors: *ManagedVec<GlslError>,
): GlslTypeLayout! {
    let max_align: u32 = if (layout == .Std140) 16 else 1;
    let offset: u32 = 0;
    let m_ptr = members.ptr;
    let mi: usize = 0;
    while (mi < members.len) {
        const ml = try calculateOffset(allocator, m_ptr[mi].ty, meta, layout, types, errors);
        if (ml.alignment > max_align) {
            max_align = ml.alignment;
        }
        offset = roundUp(ml.alignment, offset);
        m_ptr[mi].offset = offset;
        offset += ml.size;
        mi += 1;
    }
    const span = roundUp(max_align, offset);
    return GlslTypeLayout{
        size: span,
        alignment: max_align,
    };
}
