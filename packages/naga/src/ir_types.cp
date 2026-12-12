// Core Naga IR type system: scalars, vectors, matrices, address spaces, built-ins,
// interpolation, sampling, bindings, images, storage formats, structs, arrays, and TypeInner.
// Ported from `naga-31.0.1/src/ir/mod.rs` and `src/proc/type_methods.rs`.

const std = @import("std");
import { Handle, Arena, UniqueArena } from "./arena.cp";

/// Number of bytes per scalar.
pub type Bytes = u8;

/// Forward handle index for `Override` references inside `ArraySize.Pending`.
/// Matches `Handle<Override>` without introducing a circular module import.
pub struct OverrideRef {
    index_val: u32,

    static fn fromU32(idx: u32): OverrideRef {
        return OverrideRef{ index_val: idx };
    }

    static fn fromUsize(idx: usize): OverrideRef {
        return OverrideRef{ index_val: u32(idx) };
    }

    fn index(): usize {
        return usize(_.index_val);
    }

    fn raw(): u32 {
        return _.index_val;
    }

    fn eql(other: OverrideRef): bool {
        return _.index_val == other.index_val;
    }
}

/// Bitflags describing storage access permissions.
/// Mirrors `naga::StorageAccess`.
pub struct StorageAccess {
    bits: u32 = 0,

    pub const EMPTY: StorageAccess = StorageAccess{ bits: 0 };
    pub const LOAD: StorageAccess = StorageAccess{ bits: 0x1 };
    pub const STORE: StorageAccess = StorageAccess{ bits: 0x2 };
    pub const ATOMIC: StorageAccess = StorageAccess{ bits: 0x4 };
    pub const LOAD_STORE: StorageAccess = StorageAccess{ bits: 0x3 };
    pub const ALL: StorageAccess = StorageAccess{ bits: 0x7 };

    static fn fromBits(bits: u32): StorageAccess {
        return StorageAccess{ bits: bits & 0x7 };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: StorageAccess): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn intersects(other: StorageAccess): bool {
        return (_.bits & other.bits) != 0;
    }

    fn unionWith(other: StorageAccess): StorageAccess {
        return StorageAccess{ bits: _.bits | other.bits };
    }

    fn intersection(other: StorageAccess): StorageAccess {
        return StorageAccess{ bits: _.bits & other.bits };
    }

    fn difference(other: StorageAccess): StorageAccess {
        return StorageAccess{ bits: _.bits & ~other.bits };
    }

    fn eql(other: StorageAccess): bool {
        return _.bits == other.bits;
    }
}

/// Memory decorations for global variables (`@coherent`, `@volatile`).
/// Mirrors `naga::MemoryDecorations`.
pub struct MemoryDecorations {
    bits: u8 = 0,

    pub const EMPTY: MemoryDecorations = MemoryDecorations{ bits: 0 };
    pub const COHERENT: MemoryDecorations = MemoryDecorations{ bits: 0x1 };
    pub const VOLATILE: MemoryDecorations = MemoryDecorations{ bits: 0x2 };
    pub const ALL: MemoryDecorations = MemoryDecorations{ bits: 0x3 };

    static fn fromBits(bits: u8): MemoryDecorations {
        return MemoryDecorations{ bits: bits & 0x3 };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn contains(other: MemoryDecorations): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: MemoryDecorations): MemoryDecorations {
        return MemoryDecorations{ bits: _.bits | other.bits };
    }

    fn eql(other: MemoryDecorations): bool {
        return _.bits == other.bits;
    }
}

/// Resource binding point (`@group(g) @binding(b)`).
/// Mirrors `naga::ResourceBinding`.
pub struct ResourceBinding {
    group: u32,
    binding: u32,

    static fn new(group: u32, binding: u32): ResourceBinding {
        return ResourceBinding{ group: group, binding: binding };
    }

    fn eql(other: ResourceBinding): bool {
        return _.group == other.group && _.binding == other.binding;
    }

    fn order(other: ResourceBinding): std.math.Order {
        const g = std.math.order(_.group, other.group);
        if (g != .eq) {
            return g;
        }
        return std.math.order(_.binding, other.binding);
    }
}

/// Address space of a pointer or variable.
/// Mirrors `naga::AddressSpace`.
pub enum AddressSpace {
    /// Function locals.
    Function,
    /// Private data, per invocation, mutable.
    Private,
    /// Workgroup shared data, mutable.
    WorkGroup,
    /// Uniform buffer data.
    Uniform,
    /// Storage buffer data, potentially mutable.
    Storage: { access: StorageAccess },
    /// Opaque handles, such as samplers and images.
    Handle,
    /// Immediate data (push constants).
    Immediate,
    /// Task shader to mesh shader payload.
    TaskPayload,
    /// Ray tracing payload, for inputting in TraceRays.
    RayPayload,
    /// Ray tracing payload, for entrypoints invoked by a TraceRays call.
    IncomingRayPayload,

    fn access(): StorageAccess {
        return switch (_) {
            .Function | .Private | .WorkGroup | .TaskPayload | .RayPayload | .IncomingRayPayload => StorageAccess.LOAD_STORE,
            .Uniform | .Handle | .Immediate => StorageAccess.LOAD,
            .Storage { access: acc } => acc,
        };
    }

    fn isWriteable(): bool {
        return _.access().contains(StorageAccess.STORE);
    }

    fn isHostShareable(): bool {
        return switch (_) {
            .Uniform | .Storage | .Immediate => true,
            else => false,
        };
    }

    fn eql(other: AddressSpace): bool {
        return switch (_) {
            .Function => other == .Function,
            .Private => other == .Private,
            .WorkGroup => other == .WorkGroup,
            .Uniform => other == .Uniform,
            .Handle => other == .Handle,
            .Immediate => other == .Immediate,
            .TaskPayload => other == .TaskPayload,
            .RayPayload => other == .RayPayload,
            .IncomingRayPayload => other == .IncomingRayPayload,
            .Storage { access: acc } => switch (other) {
                .Storage { access: other_acc } => acc.eql(other_acc),
                else => false,
            },
        };
    }
}

/// Built-in shader inputs and outputs.
/// Mirrors `naga::BuiltIn`.
pub enum BuiltIn {
    PrimitiveIndex,
    Position: { invariant: bool },
    ViewIndex,
    BaseInstance,
    BaseVertex,
    ClipDistances,
    CullDistance,
    InstanceIndex,
    PointSize,
    VertexIndex,
    DrawIndex,
    FragDepth,
    PointCoord,
    FrontFacing,
    Barycentric: { perspective: bool },
    SampleIndex,
    SampleMask,
    GlobalInvocationId,
    LocalInvocationId,
    LocalInvocationIndex,
    WorkGroupId,
    WorkGroupSize,
    NumWorkGroups,
    NumSubgroups,
    SubgroupId,
    SubgroupSize,
    SubgroupInvocationId,
    MeshTaskSize,
    CullPrimitive,
    PointIndex,
    LineIndices,
    TriangleIndices,
    VertexCount,
    Vertices,
    PrimitiveCount,
    Primitives,
    RayInvocationId,
    NumRayInvocations,
    InstanceCustomData,
    GeometryIndex,
    WorldRayOrigin,
    WorldRayDirection,
    ObjectRayOrigin,
    ObjectRayDirection,
    RayTmin,
    RayTCurrentMax,
    ObjectToWorld,
    WorldToObject,
    HitKind,
    HitBarycentrics,

    fn eql(other: BuiltIn): bool {
        return std.meta.eql(_, other);
    }
}

/// Number of components in a vector.
/// Mirrors `naga::VectorSize`.
pub enum VectorSize: u8 {
    Bi = 2,
    Tri = 3,
    Quad = 4,

    pub const MAX: usize = 4;

    fn asU8(): u8 {
        return _ as u8;
    }

    fn asU32(): u32 {
        return u32(_ as u8);
    }

    fn asUsize(): usize {
        return usize(_ as u8);
    }

    static fn fromU32(n: u32): VectorSize? {
        return switch (n) {
            2 => .Bi,
            3 => .Tri,
            4 => .Quad,
            else => null,
        };
    }

    static fn fromUsize(n: usize): VectorSize? {
        return switch (n) {
            2 => .Bi,
            3 => .Tri,
            4 => .Quad,
            else => null,
        };
    }
}

/// Number of components in a cooperative vector/matrix dimension.
/// Mirrors `naga::CooperativeSize`.
pub enum CooperativeSize: u8 {
    Eight = 8,
    Sixteen = 16,

    fn asU32(): u32 {
        return u32(_ as u8);
    }

    fn asUsize(): usize {
        return usize(_ as u8);
    }
}

/// Role of a cooperative matrix in `A * B + C`.
/// Mirrors `naga::CooperativeRole`.
pub enum CooperativeRole: u8 {
    A = 0,
    B = 1,
    C = 2,
}

/// Primitive kind of a scalar.
/// Mirrors `naga::ScalarKind`.
pub enum ScalarKind: u8 {
    Sint = 0,
    Uint = 1,
    Float = 2,
    Bool = 3,
    AbstractInt = 4,
    AbstractFloat = 5,

    fn isAbstract(): bool {
        return _ == .AbstractInt || _ == .AbstractFloat;
    }

    fn isNumeric(): bool {
        return _ != .Bool;
    }

    fn isInt(): bool {
        return _ == .Sint || _ == .Uint || _ == .AbstractInt;
    }

    fn isFloat(): bool {
        return _ == .Float || _ == .AbstractFloat;
    }

    fn isSigned(): bool {
        return _ == .Sint || _ == .Float || _ == .AbstractInt || _ == .AbstractFloat;
    }
}

/// Characteristics of a scalar type (`kind` + byte `width`).
/// Mirrors `naga::Scalar`.
pub struct Scalar {
    kind: ScalarKind,
    width: Bytes,

    pub const I32: Scalar = Scalar{ kind: .Sint, width: 4 };
    pub const U32: Scalar = Scalar{ kind: .Uint, width: 4 };
    pub const F32: Scalar = Scalar{ kind: .Float, width: 4 };
    pub const F16: Scalar = Scalar{ kind: .Float, width: 2 };
    pub const F64: Scalar = Scalar{ kind: .Float, width: 8 };
    pub const I64: Scalar = Scalar{ kind: .Sint, width: 8 };
    pub const U64: Scalar = Scalar{ kind: .Uint, width: 8 };
    pub const BOOL: Scalar = Scalar{ kind: .Bool, width: 1 };
    pub const ABSTRACT_INT: Scalar = Scalar{ kind: .AbstractInt, width: 8 };
    pub const ABSTRACT_FLOAT: Scalar = Scalar{ kind: .AbstractFloat, width: 8 };

    static fn new(kind: ScalarKind, width: Bytes): Scalar {
        return Scalar{ kind: kind, width: width };
    }

    static fn sint(width: Bytes): Scalar {
        return Scalar{ kind: .Sint, width: width };
    }

    static fn uint(width: Bytes): Scalar {
        return Scalar{ kind: .Uint, width: width };
    }

    static fn float(width: Bytes): Scalar {
        return Scalar{ kind: .Float, width: width };
    }

    fn isAbstract(): bool {
        return _.kind.isAbstract();
    }

    fn isNumeric(): bool {
        return _.kind.isNumeric();
    }

    fn isInt(): bool {
        return _.kind.isInt();
    }

    fn isFloat(): bool {
        return _.kind.isFloat();
    }

    fn bitWidth(): u32 {
        return u32(_.width) * 8;
    }

    fn isValidConcrete(): bool {
        return switch (_.kind) {
            .Sint | .Uint => _.width == 4 || _.width == 8,
            .Float => _.width == 2 || _.width == 4 || _.width == 8,
            .Bool => _.width == 1,
            .AbstractInt | .AbstractFloat => false,
        };
    }

    /// Returns true if `self` can automatically convert to `target` per WGSL rules.
    fn automaticallyConvertsTo(target: Scalar): bool {
        if (_.eql(target)) {
            return true;
        }
        return switch (_.kind) {
            .AbstractInt => switch (target.kind) {
                .Sint | .Uint | .Float | .AbstractFloat => true,
                else => false,
            },
            .AbstractFloat => target.kind == .Float,
            else => false,
        };
    }

    fn eql(other: Scalar): bool {
        return _.kind == other.kind && _.width == other.width;
    }
}

/// Size of an array type.
/// Mirrors `naga::ArraySize`.
pub enum ArraySize {
    /// Compile-time constant positive length (`NonZeroU32`).
    Constant: u32,
    /// Pipeline-overridable expression length (`Handle<Override>`).
    Pending: OverrideRef,
    /// Runtime-sized array.
    Dynamic,

    static fn constant(len: u32): ArraySize {
        return .Constant(len);
    }

    static fn pending(ov: OverrideRef): ArraySize {
        return .Pending(ov);
    }

    fn isDynamic(): bool {
        return _ == .Dynamic;
    }

    fn constantLen(): u32? {
        return switch (_) {
            .Constant(n) => n,
            else => null,
        };
    }

    fn eql(other: ArraySize): bool {
        return switch (_) {
            .Constant(a) => switch (other) {
                .Constant(b) => a == b,
                else => false,
            },
            .Pending(a) => switch (other) {
                .Pending(b) => a.eql(b),
                else => false,
            },
            .Dynamic => other == .Dynamic,
        };
    }
}

/// Interpolation qualifier for a location binding.
/// Mirrors `naga::Interpolation`.
pub enum Interpolation: u8 {
    Perspective = 0,
    Linear = 1,
    Flat = 2,
    PerVertex = 3,
}

/// Sampling qualifier for a location binding.
/// Mirrors `naga::Sampling`.
pub enum Sampling: u8 {
    Center = 0,
    Centroid = 1,
    Sample = 2,
    First = 3,
    Either = 4,
}

/// Describes how a shader input/output variable or struct member is bound.
/// Mirrors `naga::Binding`.
pub enum Binding {
    BuiltIn: BuiltIn,
    Location: {
        location: u32,
        interpolation: Interpolation?,
        sampling: Sampling?,
        blend_src: u32?,
        per_primitive: bool,
    },

    static fn builtIn(b: BuiltIn): Binding {
        return .BuiltIn(b);
    }

    static fn location(loc: u32, interp: Interpolation?, samp: Sampling?): Binding {
        return .Location {
            location: loc,
            interpolation: interp,
            sampling: samp,
            blend_src: null,
            per_primitive: false,
        };
    }

    fn eql(other: Binding): bool {
        return std.meta.eql(_, other);
    }
}

/// A member of a user-defined structure.
/// Mirrors `naga::StructMember`.
pub struct StructMember {
    name: string? = null,
    ty: Handle(Type),
    binding: Binding? = null,
    offset: u32 = 0,

    fn eql(other: StructMember): bool {
        const name_eq = if (a := _.name) (if (b := other.name) std.mem.eql(u8, a, b) else false) else (other.name == null);
        if (!name_eq) {
            return false;
        }
        if (!_.ty.eql(other.ty) || _.offset != other.offset) {
            return false;
        }
        if (ba := _.binding) {
            if (bb := other.binding) {
                return ba.eql(bb);
            }
            return false;
        }
        return other.binding == null;
    }
}

/// Number of dimensions an image has.
/// Mirrors `naga::ImageDimension`.
pub enum ImageDimension: u8 {
    D1 = 0,
    D2 = 1,
    D3 = 2,
    Cube = 3,

    fn requiredCoordinateSize(): VectorSize? {
        return switch (_) {
            .D1 => null,
            .D2 => .Bi,
            .D3 | .Cube => .Tri,
        };
    }

    fn coordinateCount(): u32 {
        return switch (_) {
            .D1 => 1,
            .D2 => 2,
            .D3 | .Cube => 3,
        };
    }
}

/// Storage texture format.
/// Mirrors `naga::StorageFormat`.
pub enum StorageFormat: u8 {
    // 8-bit formats
    R8Unorm = 0,
    R8Snorm = 1,
    R8Uint = 2,
    R8Sint = 3,

    // 16-bit formats
    R16Uint = 4,
    R16Sint = 5,
    R16Float = 6,
    Rg8Unorm = 7,
    Rg8Snorm = 8,
    Rg8Uint = 9,
    Rg8Sint = 10,

    // 32-bit formats
    R32Uint = 11,
    R32Sint = 12,
    R32Float = 13,
    Rg16Uint = 14,
    Rg16Sint = 15,
    Rg16Float = 16,
    Rgba8Unorm = 17,
    Rgba8Snorm = 18,
    Rgba8Uint = 19,
    Rgba8Sint = 20,
    Bgra8Unorm = 21,

    // Packed 32-bit formats
    Rgb10a2Uint = 22,
    Rgb10a2Unorm = 23,
    Rg11b10Ufloat = 24,

    // 64-bit formats
    R64Uint = 25,
    Rg32Uint = 26,
    Rg32Sint = 27,
    Rg32Float = 28,
    Rgba16Uint = 29,
    Rgba16Sint = 30,
    Rgba16Float = 31,

    // 128-bit formats
    Rgba32Uint = 32,
    Rgba32Sint = 33,
    Rgba32Float = 34,

    // Normalized 16-bit per channel formats
    R16Unorm = 35,
    R16Snorm = 36,
    Rg16Unorm = 37,
    Rg16Snorm = 38,
    Rgba16Unorm = 39,
    Rgba16Snorm = 40,

    fn scalar(): Scalar {
        return switch (_) {
            .R8Uint | .R16Uint | .Rg8Uint | .R32Uint | .Rg16Uint | .Rgba8Uint | .Rgb10a2Uint | .Rg32Uint | .Rgba16Uint | .Rgba32Uint => Scalar.U32,
            .R64Uint => Scalar.U64,
            .R8Sint | .R16Sint | .Rg8Sint | .R32Sint | .Rg16Sint | .Rgba8Sint | .Rg32Sint | .Rgba16Sint | .Rgba32Sint => Scalar.I32,
            .R8Unorm | .R8Snorm | .R16Float | .Rg8Unorm | .Rg8Snorm | .R32Float | .Rg16Float | .Rgba8Unorm | .Rgba8Snorm | .Bgra8Unorm | .Rgb10a2Unorm | .Rg11b10Ufloat | .Rg32Float | .Rgba16Float | .Rgba32Float | .R16Unorm | .R16Snorm | .Rg16Unorm | .Rg16Snorm | .Rgba16Unorm | .Rgba16Snorm => Scalar.F32,
        };
    }

    fn scalarKind(): ScalarKind {
        return _.scalar().kind;
    }

    fn components(): u32 {
        return switch (_) {
            .R8Unorm | .R8Snorm | .R8Uint | .R8Sint | .R16Uint | .R16Sint | .R16Float | .R32Uint | .R32Sint | .R32Float | .R64Uint | .R16Unorm | .R16Snorm => 1,
            .Rg8Unorm | .Rg8Snorm | .Rg8Uint | .Rg8Sint | .Rg16Uint | .Rg16Sint | .Rg16Float | .Rg32Uint | .Rg32Sint | .Rg32Float | .Rg16Unorm | .Rg16Snorm => 2,
            .Rg11b10Ufloat => 3,
            else => 4,
        };
    }
}

/// Sub-class of an image type.
/// Mirrors `naga::ImageClass`.
pub enum ImageClass {
    Sampled: {
        kind: ScalarKind,
        multi: bool,
    },
    Depth: {
        multi: bool,
    },
    External,
    Storage: {
        format: StorageFormat,
        access: StorageAccess,
    },

    fn isMultisampled(): bool {
        return switch (_) {
            .Sampled { multi } => multi,
            .Depth { multi } => multi,
            .External | .Storage => false,
        };
    }

    fn isMipmapped(): bool {
        return switch (_) {
            .Sampled { multi } => !multi,
            .Depth { multi } => !multi,
            .External | .Storage => false,
        };
    }

    fn isDepth(): bool {
        return switch (_) {
            .Depth => true,
            else => false,
        };
    }

    fn sampledKind(): ScalarKind? {
        return switch (_) {
            .Sampled { kind } => kind,
            .Depth => .Float,
            .External => .Float,
            .Storage { format } => format.scalarKind(),
        };
    }

    fn eql(other: ImageClass): bool {
        return std.meta.eql(_, other);
    }
}

/// Inner representation of a Naga IR type.
/// Mirrors `naga::TypeInner`.
pub enum TypeInner {
    Scalar: Scalar,
    Vector: {
        size: VectorSize,
        scalar: Scalar,
    },
    Matrix: {
        columns: VectorSize,
        rows: VectorSize,
        scalar: Scalar,
    },
    CooperativeMatrix: {
        columns: CooperativeSize,
        rows: CooperativeSize,
        scalar: Scalar,
        role: CooperativeRole,
    },
    Atomic: Scalar,
    Pointer: {
        base: Handle(Type),
        space: AddressSpace,
    },
    ValuePointer: {
        size: VectorSize?,
        scalar: Scalar,
        space: AddressSpace,
    },
    Array: {
        base: Handle(Type),
        size: ArraySize,
        stride: u32,
    },
    Struct: {
        members: []const StructMember,
        span: u32,
    },
    Image: {
        dim: ImageDimension,
        arrayed: bool,
        class: ImageClass,
    },
    Sampler: {
        comparison: bool,
    },
    AccelerationStructure: {
        vertex_return: bool,
    },
    RayQuery: {
        vertex_return: bool,
    },
    HitObject,
    BindingArray: {
        base: Handle(Type),
        size: ArraySize,
    },

    /// Returns the underlying `Scalar` for scalar, vector, matrix, atomic, or value pointer types.
    fn scalar(): Scalar? {
        return switch (_) {
            .Scalar(s) => s,
            .Vector { scalar: sc } => sc,
            .Matrix { scalar: sc } => sc,
            .CooperativeMatrix { scalar: sc } => sc,
            .Atomic(s) => s,
            .ValuePointer { scalar: sc } => sc,
            else => null,
        };
    }

    fn scalarKind(): ScalarKind? {
        if (s := _.scalar()) {
            return s.kind;
        }
        return null;
    }

    fn scalarWidth(): Bytes? {
        if (s := _.scalar()) {
            return s.width;
        }
        return null;
    }

    /// Returns the `AddressSpace` if this type is a `Pointer` or `ValuePointer`.
    fn pointerSpace(): AddressSpace? {
        return switch (_) {
            .Pointer { space } => space,
            .ValuePointer { space } => space,
            else => null,
        };
    }

    /// Returns the pointed-to `Handle(Type)` if this is a `Pointer`.
    fn pointerBaseType(): Handle(Type)? {
        return switch (_) {
            .Pointer { base } => base,
            else => null,
        };
    }

    /// Returns true if this type is a pointer to an atomic scalar.
    fn isAtomicPointer(types: *const UniqueArena(Type)): bool {
        return switch (_) {
            .Pointer { base } => switch (types.get(base).inner) {
                .Atomic => true,
                else => false,
            },
            else => false,
        };
    }

    /// Returns true if this type is dynamically sized.
    fn isDynamicallySized(types: *const UniqueArena(Type)): bool {
        return switch (_) {
            .Array { size: arr_sz } => arr_sz.isDynamic(),
            .Struct { members } => blk: {
                if (members.len == 0) {
                    break :blk false;
                }
                const last = members[members.len - 1];
                break :blk types.get(last.ty).inner.isDynamicallySized(types);
            },
            .BindingArray { size: arr_sz } => arr_sz.isDynamic(),
            else => false,
        };
    }

    /// Returns the byte size of this type (with zero-length assumed for dynamic arrays).
    fn size(): u32 {
        return switch (_) {
            .Scalar(s) => u32(s.width),
            .Vector { size: vs, scalar: s } => vs.asU32() * u32(s.width),
            .Matrix { columns, rows, scalar: s } => blk: {
                const col_stride: u32 = if (rows == .Tri) 4 * u32(s.width) else rows.asU32() * u32(s.width);
                break :blk columns.asU32() * col_stride;
            },
            .Atomic(s) => u32(s.width),
            .Pointer | .ValuePointer => 4,
            .Array { size: arr_sz, stride } => switch (arr_sz) {
                .Constant(count) => count * stride,
                .Pending | .Dynamic => stride,
            },
            .Struct { span } => span,
            .Image | .Sampler | .AccelerationStructure | .RayQuery | .HitObject | .BindingArray | .CooperativeMatrix => 0,
        };
    }

    /// Returns the natural alignment of a scalar, vector, matrix, or atomic type.
    fn naturalAlignment(): u32 {
        return switch (_) {
            .Scalar(s) => u32(s.width),
            .Atomic(s) => u32(s.width),
            .Vector { size: vs, scalar: s } => blk: {
                const count: u32 = if (vs == .Tri) 4 else vs.asU32();
                break :blk count * u32(s.width);
            },
            .Matrix { rows, scalar: s } => blk: {
                const count: u32 = if (rows == .Tri) 4 else rows.asU32();
                break :blk count * u32(s.width);
            },
            else => 1,
        };
    }

    /// Structural equality for non-struct `TypeInner` values, treating `Pointer` and `ValuePointer`
    /// equivalently when given `types`.
    fn nonStructEquivalent(other: TypeInner, types: *const UniqueArena(Type)): bool {
        return switch (_) {
            .Scalar(a) => switch (other) {
                .Scalar(b) => a.eql(b),
                else => false,
            },
            .Vector { size: sa, scalar: sca } => switch (other) {
                .Vector { size: sb, scalar: scb } => sa == sb && sca.eql(scb),
                else => false,
            },
            .Matrix { columns: ca, rows: ra, scalar: sca } => switch (other) {
                .Matrix { columns: cb, rows: rb, scalar: scb } => ca == cb && ra == rb && sca.eql(scb),
                else => false,
            },
            .CooperativeMatrix { columns: ca, rows: ra, scalar: sca, role: rla } => switch (other) {
                .CooperativeMatrix { columns: cb, rows: rb, scalar: scb, role: rlb } => ca == cb && ra == rb && sca.eql(scb) && rla == rlb,
                else => false,
            },
            .Atomic(a) => switch (other) {
                .Atomic(b) => a.eql(b),
                else => false,
            },
            .Pointer { base: ba, space: spa } => switch (other) {
                .Pointer { base: bb, space: spb } => ba.eql(bb) && spa.eql(spb),
                .ValuePointer { size: vs, scalar: sc, space: spb } => blk: {
                    if (!spa.eql(spb)) {
                        break :blk false;
                    }
                    const base_inner = types.get(ba).inner;
                    if (vsize := vs) {
                        break :blk base_inner.nonStructEquivalent(.Vector { size: vsize, scalar: sc }, types);
                    }
                    break :blk base_inner.nonStructEquivalent(.Scalar(sc), types);
                },
                else => false,
            },
            .ValuePointer { size: vs, scalar: sc, space: spa } => switch (other) {
                .ValuePointer { size: vsb, scalar: scb, space: spb } => vs == vsb && sc.eql(scb) && spa.eql(spb),
                .Pointer { base: bb, space: spb } => other.nonStructEquivalent(_, types),
                else => false,
            },
            .Array { base: ba, size: sa, stride: sta } => switch (other) {
                .Array { base: bb, size: sb, stride: stb } => ba.eql(bb) && sa.eql(sb) && sta == stb,
                else => false,
            },
            .Image { dim: da, arrayed: aa, class: ca } => switch (other) {
                .Image { dim: db, arrayed: ab, class: cb } => da == db && aa == ab && ca.eql(cb),
                else => false,
            },
            .Sampler { comparison: ca } => switch (other) {
                .Sampler { comparison: cb } => ca == cb,
                else => false,
            },
            .AccelerationStructure { vertex_return: va } => switch (other) {
                .AccelerationStructure { vertex_return: vb } => va == vb,
                else => false,
            },
            .RayQuery { vertex_return: va } => switch (other) {
                .RayQuery { vertex_return: vb } => va == vb,
                else => false,
            },
            .HitObject => other == .HitObject,
            .BindingArray { base: ba, size: sa } => switch (other) {
                .BindingArray { base: bb, size: sb } => ba.eql(bb) && sa.eql(sb),
                else => false,
            },
            .Struct => false,
        };
    }

    fn eql(other: TypeInner): bool {
        return switch (_) {
            .Struct { members: ma, span: sa } => switch (other) {
                .Struct { members: mb, span: sb } => blk: {
                    if (sa != sb || ma.len != mb.len) {
                        break :blk false;
                    }
                    let i: usize = 0;
                    while (i < ma.len) {
                        if (!ma[i].eql(mb[i])) {
                            break :blk false;
                        }
                        i += 1;
                    }
                    break :blk true;
                },
                else => false,
            },
            else => std.meta.eql(_, other),
        };
    }
}

/// A data type declared in a Naga `Module`.
/// Mirrors `naga::Type`.
pub struct Type {
    name: string? = null,
    inner: TypeInner,

    static fn unnamed(inner: TypeInner): Type {
        return Type{ name: null, inner: inner };
    }

    static fn named(name: string, inner: TypeInner): Type {
        return Type{ name: name, inner: inner };
    }

    fn eql(other: Type): bool {
        const name_eq = if (a := _.name) (if (b := other.name) std.mem.eql(u8, a, b) else false) else (other.name == null);
        return name_eq && _.inner.eql(other.inner);
    }
}
