// WGSL Abstract Syntax Tree (AST), directives, enable/language extensions, and numeric literal representation.
// Ported from `naga-31.0.1/src/front/wgsl/parse/{ast,directive,directive/enable_extension,number}.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Span } from "./span.cp";
import { Handle, Arena } from "./arena.cp";
import {
    BuiltIn,
    Interpolation,
    Sampling,
    MemoryDecorations,
    Scalar,
    ScalarKind,
} from "./ir_types.cp";
import {
    UnaryOperator,
    BinaryOperator,
    Literal as IrLiteral,
} from "./ir_expr.cp";
import {
    ShaderStage,
    EarlyDepthTest,
    DiagnosticFilterNode,
} from "./ir_stmt.cp";

// ============================================================================
// WGSL Numeric Literal Representation
// ============================================================================

/// A parsed WGSL numeric literal value before lowering to Naga IR `Literal`.
/// Mirrors `naga::front::wgsl::parse::number::Number`.
pub enum Number {
    /// Abstract integer (`i64` range in WGSL).
    AbstractInt: i64,
    /// Abstract floating-point (`f64` precision in WGSL).
    AbstractFloat: f64,
    /// Concrete 32-bit IEEE 754 float (`f` suffix).
    F32: f32,
    /// Concrete 16-bit IEEE 754 float (`h` suffix, stored as f16 bits or f32).
    F16: f16,
    /// Concrete 64-bit IEEE 754 float (`lf` suffix, extension).
    F64: f64,
    /// Concrete 32-bit signed integer (`i` suffix).
    I32: i32,
    /// Concrete 32-bit unsigned integer (`u` suffix).
    U32: u32,
    /// Concrete 64-bit signed integer (`li` suffix, extension).
    I64: i64,
    /// Concrete 64-bit unsigned integer (`lu` suffix, extension).
    U64: u64,

    fn scalar(): Scalar {
        return switch (_) {
            .AbstractInt => Scalar.ABSTRACT_INT,
            .AbstractFloat => Scalar.ABSTRACT_FLOAT,
            .F32 => Scalar.F32,
            .F16 => Scalar.F16,
            .F64 => Scalar.F64,
            .I32 => Scalar.I32,
            .U32 => Scalar.U32,
            .I64 => Scalar.I64,
            .U64 => Scalar.U64,
        };
    }

    fn isAbstract(): bool {
        return switch (_) {
            .AbstractInt | .AbstractFloat => true,
            else => false,
        };
    }

    fn isFloat(): bool {
        return switch (_) {
            .AbstractFloat | .F32 | .F16 | .F64 => true,
            else => false,
        };
    }

    fn isInt(): bool {
        return !_.isFloat();
    }

    fn toIrLiteral(): IrLiteral {
        return switch (_) {
            .AbstractInt(v) => .AbstractInt(v),
            .AbstractFloat(v) => .AbstractFloat(v),
            .F32(v) => .F32(v),
            .F16(v) => .F16(v),
            .F64(v) => .F64(v),
            .I32(v) => .I32(v),
            .U32(v) => .U32(v),
            .I64(v) => .I64(v),
            .U64(v) => .U64(v),
        };
    }

    fn toU32(): u32? {
        return switch (_) {
            .AbstractInt(v) => if (v >= 0 && v <= i64(std.math.maxInt(u32))) u32(v) else null,
            .U32(v) => v,
            .I32(v) => if (v >= 0) u32(v) else null,
            .U64(v) => if (v <= u64(std.math.maxInt(u32))) u32(v) else null,
            .I64(v) => if (v >= 0 && v <= i64(std.math.maxInt(u32))) u32(v) else null,
            else => null,
        };
    }

    fn toI64(): i64? {
        return switch (_) {
            .AbstractInt(v) => v,
            .I32(v) => i64(v),
            .U32(v) => i64(v),
            .I64(v) => v,
            .U64(v) => if (v <= u64(std.math.maxInt(i64))) i64(v) else null,
            else => null,
        };
    }

    fn toF64(): f64? {
        return switch (_) {
            .AbstractFloat(v) => v,
            .AbstractInt(v) => f64(v),
            .F32(v) => f64(v),
            .F16(v) => f64(v),
            .F64(v) => v,
            else => null,
        };
    }

    fn eql(other: Number): bool {
        return std.meta.eql(_, other);
    }
}

// ============================================================================
// WGSL Directives & Extensions
// ============================================================================

/// A parsed sentinel word indicating the type of global directive to parse.
/// Mirrors `naga::front::wgsl::parse::directive::DirectiveKind`.
pub enum DirectiveKind: u8 {
    Diagnostic = 0,
    Enable = 1,
    Requires = 2,

    static fn fromIdent(s: string): DirectiveKind? {
        if (std.mem.eql(u8, s, "diagnostic")) {
            return .Diagnostic;
        }
        if (std.mem.eql(u8, s, "enable")) {
            return .Enable;
        }
        if (std.mem.eql(u8, s, "requires")) {
            return .Requires;
        }
        return null;
    }

    fn asStr(): string {
        return switch (_) {
            .Diagnostic => "diagnostic",
            .Enable => "enable",
            .Requires => "requires",
        };
    }
}

/// Enable-extensions implemented by Naga's WGSL frontend.
/// Mirrors `ImplementedEnableExtension`.
pub enum ImplementedEnableExtension: u8 {
    WgpuMeshShader = 0,
    WgpuRayQueryVertexReturn = 1,
    WgpuCooperativeMatrix = 2,
    DualSourceBlending = 3,
    F16 = 4,
    ClipDistances = 5,
    Subgroups = 6,
    PrimitiveIndex = 7,
    F64 = 8,
    AtomicInt64 = 9,
    DrawIndex = 10,
    WgpuPerVertex = 11,
    WgpuRayQuery = 12,
    WgpuRayTracingPipeline = 13,
    WgpuRayTracingInvocationReorder = 14,
    WgpuBindingArray = 15,
    WgpuInt16 = 16,

    fn toIdent(): string {
        return switch (_) {
            .WgpuMeshShader => "wgpu_mesh_shader",
            .WgpuRayQueryVertexReturn => "wgpu_ray_query_vertex_return",
            .WgpuCooperativeMatrix => "wgpu_cooperative_matrix",
            .DualSourceBlending => "dual_source_blending",
            .F16 => "f16",
            .ClipDistances => "clip_distances",
            .Subgroups => "subgroups",
            .PrimitiveIndex => "primitive_index",
            .F64 => "f64",
            .AtomicInt64 => "atomic_int64",
            .DrawIndex => "draw_index",
            .WgpuPerVertex => "wgpu_per_vertex",
            .WgpuRayQuery => "wgpu_ray_query",
            .WgpuRayTracingPipeline => "wgpu_ray_tracing_pipeline",
            .WgpuRayTracingInvocationReorder => "wgpu_ray_tracing_invocation_reorder",
            .WgpuBindingArray => "wgpu_binding_array",
            .WgpuInt16 => "wgpu_int16",
        };
    }

    fn bitMask(): u32 {
        return u32(1) << u5(@intFromEnum(_));
    }
}

/// Known WGSL enable-extensions that are not yet implemented.
/// Mirrors `UnimplementedEnableExtension`.
pub enum UnimplementedEnableExtension: u8 {
    SubgroupsF16 = 0,
    ChromiumExperimentalBarycentricCoord = 1,
    ChromiumExperimentalFramebufferFetch = 2,
    ChromiumExperimentalPixelLocal = 3,
    ChromiumInternalGraphite = 4,
    ChromiumInternalInputAttachments = 5,

    fn toIdent(): string {
        return switch (_) {
            .SubgroupsF16 => "subgroups_f16",
            .ChromiumExperimentalBarycentricCoord => "chromium_experimental_barycentric_coord",
            .ChromiumExperimentalFramebufferFetch => "chromium_experimental_framebuffer_fetch",
            .ChromiumExperimentalPixelLocal => "chromium_experimental_pixel_local",
            .ChromiumInternalGraphite => "chromium_internal_graphite",
            .ChromiumInternalInputAttachments => "chromium_internal_input_attachments",
        };
    }

    fn trackingIssueNum(): u32 {
        return switch (_) {
            .SubgroupsF16 => 5555,
            .ChromiumExperimentalBarycentricCoord => 4386,
            .ChromiumExperimentalFramebufferFetch => 4387,
            .ChromiumExperimentalPixelLocal => 4388,
            .ChromiumInternalGraphite => 4389,
            .ChromiumInternalInputAttachments => 4390,
        };
    }
}

/// Any recognized WGSL `enable` extension.
/// Mirrors `EnableExtension`.
pub enum EnableExtension {
    Implemented: ImplementedEnableExtension,
    Unimplemented: UnimplementedEnableExtension,

    static fn fromIdent(ident: string): EnableExtension? {
        if (std.mem.eql(u8, ident, "f16")) {
            return .Implemented(.F16);
        }
        if (std.mem.eql(u8, ident, "f64")) {
            return .Implemented(.F64);
        }
        if (std.mem.eql(u8, ident, "dual_source_blending")) {
            return .Implemented(.DualSourceBlending);
        }
        if (std.mem.eql(u8, ident, "clip_distances")) {
            return .Implemented(.ClipDistances);
        }
        if (std.mem.eql(u8, ident, "subgroups")) {
            return .Implemented(.Subgroups);
        }
        if (std.mem.eql(u8, ident, "primitive_index")) {
            return .Implemented(.PrimitiveIndex);
        }
        if (std.mem.eql(u8, ident, "wgpu_mesh_shader")) {
            return .Implemented(.WgpuMeshShader);
        }
        if (std.mem.eql(u8, ident, "wgpu_ray_query_vertex_return")) {
            return .Implemented(.WgpuRayQueryVertexReturn);
        }
        if (std.mem.eql(u8, ident, "wgpu_cooperative_matrix")) {
            return .Implemented(.WgpuCooperativeMatrix);
        }
        if (std.mem.eql(u8, ident, "atomic_int64")) {
            return .Implemented(.AtomicInt64);
        }
        if (std.mem.eql(u8, ident, "draw_index")) {
            return .Implemented(.DrawIndex);
        }
        if (std.mem.eql(u8, ident, "wgpu_per_vertex")) {
            return .Implemented(.WgpuPerVertex);
        }
        if (std.mem.eql(u8, ident, "wgpu_ray_query")) {
            return .Implemented(.WgpuRayQuery);
        }
        if (std.mem.eql(u8, ident, "wgpu_ray_tracing_pipeline")) {
            return .Implemented(.WgpuRayTracingPipeline);
        }
        if (std.mem.eql(u8, ident, "wgpu_ray_tracing_invocation_reorder")) {
            return .Implemented(.WgpuRayTracingInvocationReorder);
        }
        if (std.mem.eql(u8, ident, "wgpu_binding_array")) {
            return .Implemented(.WgpuBindingArray);
        }
        if (std.mem.eql(u8, ident, "wgpu_int16")) {
            return .Implemented(.WgpuInt16);
        }
        if (std.mem.eql(u8, ident, "subgroups_f16")) {
            return .Unimplemented(.SubgroupsF16);
        }
        if (std.mem.eql(u8, ident, "chromium_experimental_barycentric_coord")) {
            return .Unimplemented(.ChromiumExperimentalBarycentricCoord);
        }
        if (std.mem.eql(u8, ident, "chromium_experimental_framebuffer_fetch")) {
            return .Unimplemented(.ChromiumExperimentalFramebufferFetch);
        }
        if (std.mem.eql(u8, ident, "chromium_experimental_pixel_local")) {
            return .Unimplemented(.ChromiumExperimentalPixelLocal);
        }
        if (std.mem.eql(u8, ident, "chromium_internal_graphite")) {
            return .Unimplemented(.ChromiumInternalGraphite);
        }
        if (std.mem.eql(u8, ident, "chromium_internal_input_attachments")) {
            return .Unimplemented(.ChromiumInternalInputAttachments);
        }
        return null;
    }

    fn toIdent(): string {
        return switch (_) {
            .Implemented(e) => e.toIdent(),
            .Unimplemented(e) => e.toIdent(),
        };
    }

    fn eql(other: EnableExtension): bool {
        return std.meta.eql(_, other);
    }
}

/// Bitset of enabled `ImplementedEnableExtension` flags for a module.
/// Mirrors `EnableExtensions`.
pub struct EnableExtensions {
    bits: u32 = 0,

    pub const EMPTY: EnableExtensions = EnableExtensions{ bits: 0 };
    pub const ALL: EnableExtensions = EnableExtensions{ bits: 0x0001_FFFF };

    static fn empty(): EnableExtensions {
        return EnableExtensions{ bits: 0 };
    }

    static fn all(): EnableExtensions {
        return EnableExtensions.ALL;
    }

    fn add(*_, ext: ImplementedEnableExtension) {
        _.bits |= ext.bitMask();
    }

    fn remove(*_, ext: ImplementedEnableExtension) {
        _.bits &= ~ext.bitMask();
    }

    fn contains(ext: ImplementedEnableExtension): bool {
        return (_.bits & ext.bitMask()) != 0;
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn unionWith(other: EnableExtensions): EnableExtensions {
        return EnableExtensions{ bits: _.bits | other.bits };
    }

    fn eql(other: EnableExtensions): bool {
        return _.bits == other.bits;
    }
}

/// Language extensions implemented by Naga's WGSL frontend (`requires ...;`).
/// Mirrors `ImplementedLanguageExtension`.
pub enum ImplementedLanguageExtension: u8 {
    ReadonlyAndReadwriteStorageTextures = 0,
    Packed4x8IntegerDotProduct = 1,
    UnrestrictedPointerParameters = 2,
    PointerCompositeAccess = 3,

    fn toIdent(): string {
        return switch (_) {
            .ReadonlyAndReadwriteStorageTextures => "readonly_and_readwrite_storage_textures",
            .Packed4x8IntegerDotProduct => "packed_4x8_integer_dot_product",
            .UnrestrictedPointerParameters => "unrestricted_pointer_parameters",
            .PointerCompositeAccess => "pointer_composite_access",
        };
    }
}

/// Known WGSL language extensions not yet implemented.
/// Mirrors `UnimplementedLanguageExtension`.
pub enum UnimplementedLanguageExtension: u8 {
    SizedBindingArray = 0,
    TexelBuffers = 1,
    UniformBufferStandardLayout = 2,
    SubgroupId = 3,

    fn toIdent(): string {
        return switch (_) {
            .SizedBindingArray => "sized_binding_array",
            .TexelBuffers => "texel_buffers",
            .UniformBufferStandardLayout => "uniform_buffer_standard_layout",
            .SubgroupId => "subgroup_id",
        };
    }

    fn trackingIssueNum(): u32 {
        return switch (_) {
            .SizedBindingArray => 6217,
            .TexelBuffers => 7211,
            .UniformBufferStandardLayout => 7540,
            .SubgroupId => 7541,
        };
    }
}

/// Any recognized WGSL `requires` language extension.
/// Mirrors `LanguageExtension`.
pub enum LanguageExtension {
    Implemented: ImplementedLanguageExtension,
    Unimplemented: UnimplementedLanguageExtension,

    static fn fromIdent(ident: string): LanguageExtension? {
        if (std.mem.eql(u8, ident, "readonly_and_readwrite_storage_textures")) {
            return .Implemented(.ReadonlyAndReadwriteStorageTextures);
        }
        if (std.mem.eql(u8, ident, "packed_4x8_integer_dot_product")) {
            return .Implemented(.Packed4x8IntegerDotProduct);
        }
        if (std.mem.eql(u8, ident, "unrestricted_pointer_parameters")) {
            return .Implemented(.UnrestrictedPointerParameters);
        }
        if (std.mem.eql(u8, ident, "pointer_composite_access")) {
            return .Implemented(.PointerCompositeAccess);
        }
        if (std.mem.eql(u8, ident, "sized_binding_array")) {
            return .Unimplemented(.SizedBindingArray);
        }
        if (std.mem.eql(u8, ident, "texel_buffers")) {
            return .Unimplemented(.TexelBuffers);
        }
        if (std.mem.eql(u8, ident, "uniform_buffer_standard_layout")) {
            return .Unimplemented(.UniformBufferStandardLayout);
        }
        if (std.mem.eql(u8, ident, "subgroup_id")) {
            return .Unimplemented(.SubgroupId);
        }
        return null;
    }

    fn toIdent(): string {
        return switch (_) {
            .Implemented(e) => e.toIdent(),
            .Unimplemented(e) => e.toIdent(),
        };
    }
}

// ============================================================================
// Identifiers, Dependencies & Template-Elaborated Identifiers
// ============================================================================

/// A source-located identifier token.
/// Mirrors `naga::front::wgsl::parse::ast::Ident`.
pub struct Ident {
    name: string,
    span: Span,

    static fn new(name: string, span: Span): Ident {
        return Ident{ name: name, span: span };
    }

    fn eqlName(other_name: string): bool {
        return std.mem.eql(u8, _.name, other_name);
    }

    fn eql(other: Ident): bool {
        return std.mem.eql(u8, _.name, other.name) && _.span.eql(other.span);
    }
}

/// Placeholder struct for local variable / parameter handles in the AST.
/// Mirrors `naga::front::wgsl::parse::ast::Local`.
pub struct Local {
    dummy: u8 = 0,
}

/// An identifier that resolves either to a module-scope/predeclared name
/// or to a function-local declaration.
/// Mirrors `naga::front::wgsl::parse::ast::IdentExpr`.
pub enum IdentExpr {
    Unresolved: string,
    Local: Handle(Local),

    fn isLocal(): bool {
        return switch (_) {
            .Local => true,
            .Unresolved => false,
        };
    }

    fn asUnresolved(): string? {
        return switch (_) {
            .Unresolved(ident_name) => ident_name,
            .Local => null,
        };
    }
}

/// An identifier with optional WGSL template parameter expressions (`ident<T1, T2, ...>`).
/// Mirrors `naga::front::wgsl::parse::ast::TemplateElaboratedIdent`.
pub struct TemplateElaboratedIdent {
    ident: IdentExpr,
    ident_span: Span,
    template_list: ManagedVec<Handle(Expression)> = ManagedVec<Handle(Expression)>.init(std.heap.page_allocator),
    template_list_span: Span = Span.UNDEFINED,

    static fn simple(ident: IdentExpr, span: Span): TemplateElaboratedIdent {
        return TemplateElaboratedIdent{
            ident: ident,
            ident_span: span,
            template_list: ManagedVec<Handle(Expression)>.init(std.heap.page_allocator),
            template_list_span: Span.UNDEFINED,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.template_list.deinit();
    }

    fn hasTemplateArgs(): bool {
        return _.template_list.items.len > 0;
    }

    fn totalSpan(): Span {
        if (_.template_list_span.isDefined()) {
            return _.ident_span.merged(_.template_list_span);
        }
        return _.ident_span;
    }
}

/// A function call or value constructor phrase (`fn_or_type<...>(arg0, arg1, ...)`).
/// Mirrors `naga::front::wgsl::parse::ast::CallPhrase`.
pub struct CallPhrase {
    function: TemplateElaboratedIdent,
    arguments: ManagedVec<Handle(Expression)> = ManagedVec<Handle(Expression)>.init(std.heap.page_allocator),

    static fn init(function: TemplateElaboratedIdent): CallPhrase {
        return CallPhrase{
            function: function,
            arguments: ManagedVec<Handle(Expression)>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.function.deinit(allocator);
        _.arguments.deinit();
    }
}

/// A reference from one global declaration to a module-scope or predeclared identifier.
/// Mirrors `naga::front::wgsl::parse::ast::Dependency`.
pub struct Dependency {
    ident: string,
    usage: Span,

    static fn new(ident: string, usage: Span): Dependency {
        return Dependency{ ident: ident, usage: usage };
    }
}

/// Deduplicated ordered list of `Dependency` references for a `GlobalDecl`.
pub struct DependencySet {
    items: ManagedVec<Dependency> = ManagedVec<Dependency>.init(std.heap.page_allocator),

    static fn init(): DependencySet {
        return DependencySet{
            items: ManagedVec<Dependency>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.items.deinit();
    }

    fn insert(*_, allocator: std.mem.Allocator, ident: string, usage: Span): void! {
        for (dep of _.items.items) {
            if (std.mem.eql(u8, dep.ident, ident)) {
                return;
            }
        }
        if (_.items.capacity() == 0) {
            _.items.alloc = allocator;
        }
        try _.items.push(Dependency.new(ident, usage));
    }

    fn contains(ident: string): bool {
        for (dep of _.items.items) {
            if (std.mem.eql(u8, dep.ident, ident)) {
                return true;
            }
        }
        return false;
    }

    fn len(): usize {
        return _.items.items.len;
    }

    fn slice(): []const Dependency {
        return _.items.items;
    }
}

// ============================================================================
// Bindings & Attributes
// ============================================================================

/// AST representation of shader I/O binding attributes (`@builtin`, `@location`, etc.).
/// Mirrors `naga::front::wgsl::parse::ast::Binding`.
pub enum Binding {
    BuiltIn: BuiltIn,
    Location: {
        location: Handle(Expression),
        interpolation: Interpolation?,
        sampling: Sampling?,
        blend_src: Handle(Expression)?,
        per_primitive: bool,
    },
}

/// AST representation of `@group(G) @binding(B)`.
/// Mirrors `naga::front::wgsl::parse::ast::ResourceBinding`.
pub struct ResourceBinding {
    group: Handle(Expression),
    binding: Handle(Expression),
}

// ============================================================================
// Expressions & Literals
// ============================================================================

/// A WGSL literal expression value (boolean or numeric).
/// Mirrors `naga::front::wgsl::parse::ast::Literal`.
pub enum Literal {
    Bool: bool,
    Number: Number,
}

/// An expression node in the WGSL AST.
/// Mirrors `naga::front::wgsl::parse::ast::Expression`.
pub enum Expression {
    Literal: Literal,
    Ident: TemplateElaboratedIdent,
    Unary: {
        op: UnaryOperator,
        expr: Handle(Expression),
    },
    AddrOf: Handle(Expression),
    Deref: Handle(Expression),
    Binary: {
        op: BinaryOperator,
        left: Handle(Expression),
        right: Handle(Expression),
    },
    Call: CallPhrase,
    Index: {
        base: Handle(Expression),
        index: Handle(Expression),
    },
    Member: {
        base: Handle(Expression),
        field: Ident,
    },
    String: string,
    Bitcast: {
        ty: TemplateElaboratedIdent,
        expr: Handle(Expression),
    },

    fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .Ident => |*id| id.deinit(allocator),
            .Call => |*c| c.deinit(allocator),
            .Bitcast => |*b| b.ty.deinit(allocator),
            else => {},
        }
    }
}

// ============================================================================
// Local Declarations & Statements
// ============================================================================

/// A function-local `var` declaration.
/// Mirrors `naga::front::wgsl::parse::ast::LocalVariable`.
pub struct LocalVariable {
    name: Ident,
    ty: TemplateElaboratedIdent? = null,
    init: Handle(Expression)? = null,
    handle: Handle(Local),

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.ty != null) {
            _.ty.?.deinit(allocator);
        }
    }
}

/// A function-local `let` immutable value binding.
/// Mirrors `naga::front::wgsl::parse::ast::Let`.
pub struct Let {
    name: Ident,
    ty: TemplateElaboratedIdent? = null,
    init: Handle(Expression),
    handle: Handle(Local),

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.ty != null) {
            _.ty.?.deinit(allocator);
        }
    }
}

/// A function-local `const` compile-time constant declaration.
/// Mirrors `naga::front::wgsl::parse::ast::LocalConst`.
pub struct LocalConst {
    name: Ident,
    ty: TemplateElaboratedIdent? = null,
    init: Handle(Expression),
    handle: Handle(Local),

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.ty != null) {
            _.ty.?.deinit(allocator);
        }
    }
}

/// Tagged union of local variable / value / constant declarations.
/// Mirrors `naga::front::wgsl::parse::ast::LocalDecl`.
pub enum LocalDecl {
    Var: LocalVariable,
    Let: Let,
    Const: LocalConst,

    fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .Var => |*v| v.deinit(allocator),
            .Let => |*l| l.deinit(allocator),
            .Const => |*c| c.deinit(allocator),
        }
    }

    fn name(): Ident {
        return switch (_) {
            .Var(v) => v.name,
            .Let(l) => l.name,
            .Const(c) => c.name,
        };
    }

    fn handle(): Handle(Local) {
        return switch (_) {
            .Var(v) => v.handle,
            .Let(l) => l.handle,
            .Const(c) => c.handle,
        };
    }
}

/// A selector value in a WGSL `switch` case clause.
/// Mirrors `naga::front::wgsl::parse::ast::SwitchValue`.
pub enum SwitchValue {
    Expr: Handle(Expression),
    Default,
}

/// A single `case` or `default` arm in a WGSL `switch` statement.
/// Mirrors `naga::front::wgsl::parse::ast::SwitchCase`.
pub struct SwitchCase {
    value: SwitchValue,
    body: Block,
    fall_through: bool = false,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.body.deinit(allocator);
    }
}

/// A compound block `{ stmt0; stmt1; ... }` of AST statements.
/// Mirrors `naga::front::wgsl::parse::ast::Block`.
pub struct Block {
    stmts: ManagedVec<Statement> = ManagedVec<Statement>.init(std.heap.page_allocator),

    static fn init(): Block {
        return Block{
            stmts: ManagedVec<Statement>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*s of _.stmts.items) {
            s.deinit(allocator);
        }
        _.stmts.deinit();
    }

    fn push(*_, allocator: std.mem.Allocator, stmt: Statement): void! {
        if (_.stmts.capacity() == 0) {
            _.stmts.alloc = allocator;
        }
        try _.stmts.push(stmt);
    }

    fn isEmpty(): bool {
        return _.stmts.items.len == 0;
    }

    fn len(): usize {
        return _.stmts.items.len;
    }
}

/// A WGSL statement with its source span.
/// Mirrors `naga::front::wgsl::parse::ast::Statement`.
pub struct Statement {
    kind: StatementKind,
    span: Span,

    static fn new(kind: StatementKind, span: Span): Statement {
        return Statement{ kind: kind, span: span };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.kind.deinit(allocator);
    }
}

/// The discriminated payload of an AST `Statement`.
/// Mirrors `naga::front::wgsl::parse::ast::StatementKind`.
pub enum StatementKind {
    LocalDecl: LocalDecl,
    Block: Block,
    If: {
        condition: Handle(Expression),
        accept: Block,
        reject: Block,
    },
    Switch: {
        selector: Handle(Expression),
        cases: ManagedVec<SwitchCase>,
    },
    Loop: {
        body: Block,
        continuing: Block,
        break_if: Handle(Expression)?,
    },
    Break,
    Continue,
    Return: {
        value: Handle(Expression)?,
    },
    Kill,
    Call: CallPhrase,
    Assign: {
        target: Handle(Expression),
        op: BinaryOperator?,
        value: Handle(Expression),
    },
    Increment: Handle(Expression),
    Decrement: Handle(Expression),
    Phony: Handle(Expression),
    ConstAssert: Handle(Expression),

    fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .LocalDecl => |*d| d.deinit(allocator),
            .Block => |*b| b.deinit(allocator),
            .If => |*i| {
                i.accept.deinit(allocator);
                i.reject.deinit(allocator);
            },
            .Switch => |*sw| {
                for (*c of sw.cases.items) {
                    c.deinit(allocator);
                }
                sw.cases.deinit();
            },
            .Loop => |*lp| {
                lp.body.deinit(allocator);
                lp.continuing.deinit(allocator);
            },
            .Call => |*c| c.deinit(allocator),
            else => {},
        }
    }
}

// ============================================================================
// Global Declarations & Translation Unit
// ============================================================================

/// A function parameter in the WGSL AST.
/// Mirrors `naga::front::wgsl::parse::ast::FunctionArgument`.
pub struct FunctionArgument {
    name: Ident,
    ty: TemplateElaboratedIdent,
    binding: Binding? = null,
    handle: Handle(Local),

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.ty.deinit(allocator);
    }
}

/// A function return specification in the WGSL AST.
/// Mirrors `naga::front::wgsl::parse::ast::FunctionResult`.
pub struct FunctionResult {
    ty: TemplateElaboratedIdent,
    binding: Binding? = null,
    must_use: bool = false,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.ty.deinit(allocator);
    }
}

/// Entry-point stage attributes on a WGSL function.
/// Mirrors `naga::front::wgsl::parse::ast::EntryPoint`.
pub struct EntryPoint {
    stage: ShaderStage,
    early_depth_test: EarlyDepthTest? = null,
    workgroup_size: ([3](Handle(Expression)?))? = null,
    mesh_output_variable: Ident? = null,
    task_payload: Ident? = null,
    ray_incoming_payload: Ident? = null,
}

/// A WGSL function declaration.
/// Mirrors `naga::front::wgsl::parse::ast::Function`.
pub struct Function {
    entry_point: EntryPoint? = null,
    name: Ident,
    arguments: ManagedVec<FunctionArgument> = ManagedVec<FunctionArgument>.init(std.heap.page_allocator),
    result: FunctionResult? = null,
    body: Block = Block.init(),
    diagnostic_filter_leaf: Handle(DiagnosticFilterNode)? = null,
    doc_comments: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    static fn init(name: Ident): Function {
        return Function{
            entry_point: null,
            name: name,
            arguments: ManagedVec<FunctionArgument>.init(std.heap.page_allocator),
            result: null,
            body: Block.init(),
            diagnostic_filter_leaf: null,
            doc_comments: ManagedVec<string>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*a of _.arguments.items) {
            a.deinit(allocator);
        }
        _.arguments.deinit();
        if (_.result != null) {
            _.result.?.deinit(allocator);
        }
        _.body.deinit(allocator);
        _.doc_comments.deinit();
    }
}

/// A module-scope `var` declaration.
/// Mirrors `naga::front::wgsl::parse::ast::GlobalVariable`.
pub struct GlobalVariable {
    name: Ident,
    template_list: ManagedVec<Handle(Expression)> = ManagedVec<Handle(Expression)>.init(std.heap.page_allocator),
    binding: ResourceBinding? = null,
    ty: TemplateElaboratedIdent? = null,
    init: Handle(Expression)? = null,
    doc_comments: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),
    memory_decorations: MemoryDecorations = MemoryDecorations.EMPTY,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.template_list.deinit();
        if (_.ty != null) {
            _.ty.?.deinit(allocator);
        }
        _.doc_comments.deinit();
    }
}

/// A member of a WGSL `struct` declaration.
/// Mirrors `naga::front::wgsl::parse::ast::StructMember`.
pub struct StructMember {
    name: Ident,
    ty: TemplateElaboratedIdent,
    binding: Binding? = null,
    align: Handle(Expression)? = null,
    size: Handle(Expression)? = null,
    doc_comments: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.ty.deinit(allocator);
        _.doc_comments.deinit();
    }
}

/// A WGSL `struct` declaration.
/// Mirrors `naga::front::wgsl::parse::ast::Struct`.
pub struct Struct {
    name: Ident,
    members: ManagedVec<StructMember> = ManagedVec<StructMember>.init(std.heap.page_allocator),
    doc_comments: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*m of _.members.items) {
            m.deinit(allocator);
        }
        _.members.deinit();
        _.doc_comments.deinit();
    }
}

/// A WGSL `alias` type declaration.
/// Mirrors `naga::front::wgsl::parse::ast::TypeAlias`.
pub struct TypeAlias {
    name: Ident,
    ty: TemplateElaboratedIdent,

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.ty.deinit(allocator);
    }
}

/// A module-scope `const` declaration.
/// Mirrors `naga::front::wgsl::parse::ast::Const`.
pub struct Const {
    name: Ident,
    ty: TemplateElaboratedIdent? = null,
    init: Handle(Expression),
    doc_comments: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.ty != null) {
            _.ty.?.deinit(allocator);
        }
        _.doc_comments.deinit();
    }
}

/// A module-scope pipeline-overridable `override` declaration.
/// Mirrors `naga::front::wgsl::parse::ast::Override`.
pub struct Override {
    name: Ident,
    id: Handle(Expression)? = null,
    ty: TemplateElaboratedIdent? = null,
    init: Handle(Expression)? = null,

    fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.ty != null) {
            _.ty.?.deinit(allocator);
        }
    }
}

/// Discriminated union of all WGSL module-scope declarations.
/// Mirrors `naga::front::wgsl::parse::ast::GlobalDeclKind`.
pub enum GlobalDeclKind {
    Fn: Function,
    Var: GlobalVariable,
    Const: Const,
    Override: Override,
    Struct: Struct,
    Type: TypeAlias,
    ConstAssert: Handle(Expression),

    fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .Fn => |*f| f.deinit(allocator),
            .Var => |*v| v.deinit(allocator),
            .Const => |*c| c.deinit(allocator),
            .Override => |*o| o.deinit(allocator),
            .Struct => |*s| s.deinit(allocator),
            .Type => |*t| t.deinit(allocator),
            .ConstAssert => {},
        }
    }

    fn ident(): Ident? {
        return switch (_) {
            .Fn(f) => f.name,
            .Var(v) => v.name,
            .Const(c) => c.name,
            .Override(o) => o.name,
            .Struct(s) => s.name,
            .Type(t) => t.name,
            .ConstAssert => null,
        };
    }
}

/// A module-scope declaration together with its set of unresolved dependencies.
/// Mirrors `naga::front::wgsl::parse::ast::GlobalDecl`.
pub struct GlobalDecl {
    kind: GlobalDeclKind,
    dependencies: DependencySet = DependencySet.init(),

    static fn init(kind: GlobalDeclKind, dependencies: DependencySet): GlobalDecl {
        return GlobalDecl{
            kind: kind,
            dependencies: dependencies,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.kind.deinit(allocator);
        _.dependencies.deinit(allocator);
    }

    fn ident(): Ident? {
        return _.kind.ident();
    }
}

/// Complete parsed WGSL translation unit (AST).
/// Mirrors `naga::front::wgsl::parse::ast::TranslationUnit`.
pub struct TranslationUnit {
    enable_extensions: EnableExtensions = EnableExtensions.empty(),
    decls: Arena(GlobalDecl) = Arena(GlobalDecl).init(),
    expressions: Arena(Expression) = Arena(Expression).init(),
    diagnostic_filters: Arena(DiagnosticFilterNode) = Arena(DiagnosticFilterNode).init(),
    diagnostic_filter_leaf: Handle(DiagnosticFilterNode)? = null,
    doc_comments: ManagedVec<string> = ManagedVec<string>.init(std.heap.page_allocator),

    static fn init(): TranslationUnit {
        return TranslationUnit{
            enable_extensions: EnableExtensions.empty(),
            decls: Arena(GlobalDecl).init(),
            expressions: Arena(Expression).init(),
            diagnostic_filters: Arena(DiagnosticFilterNode).init(),
            diagnostic_filter_leaf: null,
            doc_comments: ManagedVec<string>.init(std.heap.page_allocator),
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        for (*d of _.decls.sliceMut()) {
            d.deinit(allocator);
        }
        _.decls.deinit(allocator);
        for (*e of _.expressions.sliceMut()) {
            e.deinit(allocator);
        }
        _.expressions.deinit(allocator);
        _.diagnostic_filters.deinit(allocator);
        _.doc_comments.deinit();
    }
}
