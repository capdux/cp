// Overload resolution sets (`ScalarSet`, `ConstructorSet`, `Regular`, `OverloadList`,
// `AnyOverloadSet`, `MathFunction` overload database), index bounds checking (`GuardedIndex`,
// `findCheckedIndexes`, `accessNeedsCheck`, `oobLocalTypes`), and extended constant-evaluation
// math/vector/matrix helpers.
// Ported from `naga-31.0.1/src/proc/overloads/*`, `src/proc/index.rs`,
// and extended `src/proc/constant_evaluator.rs` operations.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, Arena, UniqueArena, HandleSet, HandleVec } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
    ArraySize,
} from "./ir_types.cp";
import {
    Literal,
    Expression,
    MathFunction,
    SwizzleComponent,
    Override,
    Constant,
} from "./ir_expr.cp";
import {
    Function,
    Module,
    Statement,
    Block,
    SpecialTypes,
    PredeclaredType,
} from "./ir_stmt.cp";
import { TypeResolution } from "./proc_typifier.cp";
import {
    BoundsCheckPolicy,
    BoundsCheckPolicies,
    IndexableLength,
    IndexableLengthError,
    compareTypes,
} from "./proc_emitter.cp";
import { FunctionInfo } from "./valid_types.cp";
import { CONCRETE_INT_SCALARS, CONCRETE_FLOAT_SCALARS, VECTOR_SIZES } from "./common.cp";

// ============================================================================
// Part 1: OneBitsIter, ScalarSet, ConstructorSet & ConstructorSize
// ============================================================================

/// Iterator yielding each set bit of a `u64` mask as a single-bit power-of-two `u64`,
/// from least-significant bit to most-significant bit.
/// Mirrors `naga::proc::overloads::one_bits_iter::OneBitsIter`.
pub struct OneBitsIter {
    remaining: u64,

    static fn new(bits: u64): OneBitsIter {
        return OneBitsIter{ remaining: bits };
    }

    fn next(*_): u64? {
        if (_.remaining == 0) {
            return null;
        }
        const lowest = _.remaining & (0 -% _.remaining);
        _.remaining &= ~lowest;
        return lowest;
    }

    fn count(): u32 {
        return @popCount(_.remaining);
    }

    fn isEmpty(): bool {
        return _.remaining == 0;
    }
}

/// Bit positions for `ScalarSet`, ordered so that if scalar A is automatically convertible
/// to scalar B, A appears at a lower bit index than B.
/// Mirrors `naga::proc::overloads::scalar_set::ScalarSetBits`.
pub const SCALAR_FOR_BIT: [12]Scalar = [
    Scalar.ABSTRACT_INT,
    Scalar.ABSTRACT_FLOAT,
    Scalar.I32,
    Scalar.I16,
    Scalar.I64,
    Scalar.U32,
    Scalar.U16,
    Scalar.U64,
    Scalar.F32,
    Scalar.F16,
    Scalar.F64,
    Scalar.BOOL,
];

/// Bitset of `Scalar` types ordered by WGSL automatic conversion rank.
/// Mirrors `naga::proc::overloads::scalar_set::ScalarSet`.
pub struct ScalarSet {
    bits: u16 = 0,

    pub const EMPTY: ScalarSet = ScalarSet{ bits: 0 };
    pub const ABSTRACT_INT: ScalarSet = ScalarSet{ bits: 1 << 0 };
    pub const ABSTRACT_FLOAT: ScalarSet = ScalarSet{ bits: 1 << 1 };
    pub const I32: ScalarSet = ScalarSet{ bits: 1 << 2 };
    pub const I16: ScalarSet = ScalarSet{ bits: 1 << 3 };
    pub const I64: ScalarSet = ScalarSet{ bits: 1 << 4 };
    pub const U32: ScalarSet = ScalarSet{ bits: 1 << 5 };
    pub const U16: ScalarSet = ScalarSet{ bits: 1 << 6 };
    pub const U64: ScalarSet = ScalarSet{ bits: 1 << 7 };
    pub const F32: ScalarSet = ScalarSet{ bits: 1 << 8 };
    pub const F16: ScalarSet = ScalarSet{ bits: 1 << 9 };
    pub const F64: ScalarSet = ScalarSet{ bits: 1 << 10 };
    pub const BOOL: ScalarSet = ScalarSet{ bits: 1 << 11 };

    pub const ALL: ScalarSet = ScalarSet{ bits: 0x0FFF };
    pub const FLOAT: ScalarSet = ScalarSet{ bits: (1 << 1) | (1 << 8) | (1 << 9) | (1 << 10) };
    pub const INTEGER: ScalarSet = ScalarSet{
        bits: (1 << 0) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5) | (1 << 6) | (1 << 7),
    };
    pub const NUMERIC: ScalarSet = ScalarSet{
        bits: (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5) | (1 << 6) | (1 << 7) | (1 << 8) | (1 << 9) | (1 << 10),
    };
    pub const SIGNED_NUMERIC: ScalarSet = ScalarSet{
        bits: (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 8) | (1 << 9) | (1 << 10),
    };
    pub const ABSTRACT: ScalarSet = ScalarSet{ bits: (1 << 0) | (1 << 1) };
    pub const CONCRETE: ScalarSet = ScalarSet{ bits: 0x0FFC };
    pub const CONCRETE_INTEGER: ScalarSet = ScalarSet{
        bits: (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5) | (1 << 6) | (1 << 7),
    };
    pub const CONCRETE_FLOAT: ScalarSet = ScalarSet{ bits: (1 << 8) | (1 << 9) | (1 << 10) };
    pub const FLOAT_ABSTRACT_UNIMPLEMENTED: ScalarSet = ScalarSet{ bits: (1 << 8) | (1 << 9) | (1 << 10) };
    pub const FLOAT_NOT_F64: ScalarSet = ScalarSet{ bits: (1 << 1) | (1 << 8) | (1 << 9) };

    static fn empty(): ScalarSet {
        return ScalarSet.EMPTY;
    }

    static fn fromBits(b: u16): ScalarSet {
        return ScalarSet{ bits: b & 0x0FFF };
    }

    static fn singleton(sc: Scalar): ScalarSet {
        return switch (sc.kind) {
            .AbstractInt => ScalarSet.ABSTRACT_INT,
            .AbstractFloat => ScalarSet.ABSTRACT_FLOAT,
            .Sint => switch (sc.width) {
                2 => ScalarSet.I16,
                4 => ScalarSet.I32,
                8 => ScalarSet.I64,
                else => ScalarSet.EMPTY,
            },
            .Uint => switch (sc.width) {
                2 => ScalarSet.U16,
                4 => ScalarSet.U32,
                8 => ScalarSet.U64,
                else => ScalarSet.EMPTY,
            },
            .Float => switch (sc.width) {
                2 => ScalarSet.F16,
                4 => ScalarSet.F32,
                8 => ScalarSet.F64,
                else => ScalarSet.EMPTY,
            },
            .Bool => ScalarSet.BOOL,
        };
    }

    /// Returns the set of scalars to which `sc` can automatically convert.
    static fn convertibleFrom(sc: Scalar): ScalarSet {
        return switch (sc.kind) {
            .AbstractInt => ScalarSet.NUMERIC,
            .AbstractFloat => ScalarSet.FLOAT,
            else => ScalarSet.singleton(sc),
        };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn isSingleton(): bool {
        return _.bits != 0 && (_.bits & (_.bits - 1)) == 0;
    }

    fn count(): u32 {
        return @popCount(_.bits);
    }

    fn contains(other: ScalarSet): bool {
        return (_.bits & other.bits) == other.bits;
    }

    fn unionWith(other: ScalarSet): ScalarSet {
        return ScalarSet{ bits: _.bits | other.bits };
    }

    fn intersection(other: ScalarSet): ScalarSet {
        return ScalarSet{ bits: _.bits & other.bits };
    }

    fn difference(other: ScalarSet): ScalarSet {
        return ScalarSet{ bits: _.bits & ~other.bits };
    }

    fn eql(other: ScalarSet): bool {
        return _.bits == other.bits;
    }

    /// Returns the lowest-ranked (most general) member of this set, or null if empty.
    fn mostGeneralScalar(): Scalar? {
        if (_.bits == 0) {
            return null;
        }
        const lowest: usize = @ctz(_.bits);
        if (lowest >= SCALAR_FOR_BIT.len) {
            return null;
        }
        return SCALAR_FOR_BIT[lowest];
    }

    /// Returns an iterator over singleton `ScalarSet` members from most general to least.
    fn iter(): ScalarSetIter {
        return ScalarSetIter{ inner: OneBitsIter.new(u64(_.bits)) };
    }
}

/// Iterator over members of a `ScalarSet`.
pub struct ScalarSetIter {
    inner: OneBitsIter,

    fn next(*_): Scalar? {
        if (bit := _.inner.next()) {
            const idx: usize = @ctz(bit);
            if (idx < SCALAR_FOR_BIT.len) {
                return SCALAR_FOR_BIT[idx];
            }
        }
        return null;
    }
}

/// The shape of a type constructor in `ConstructorSet`.
/// Mirrors `naga::proc::overloads::constructor_set::ConstructorSize`.
pub enum ConstructorSize {
    Scalar,
    Vector: VectorSize,
    Matrix: {
        columns: VectorSize,
        rows: VectorSize,
    },

    fn toInner(scalar: Scalar): TypeInner {
        return switch (_) {
            .Scalar => .Scalar(scalar),
            .Vector(size) => .Vector { size: size, scalar: scalar },
            .Matrix { columns, rows } => .Matrix {
                columns: columns,
                rows: rows,
                scalar: scalar,
            },
        };
    }

    fn eql(other: ConstructorSize): bool {
        let eq = false;
        switch (_) {
            .Scalar => eq = (other == .Scalar),
            .Vector(sa) => {
                switch (other) {
                    .Vector(sb) => eq = (sa == sb),
                    else => {},
                }
            },
            .Matrix { columns: ca, rows: ra } => {
                switch (other) {
                    .Matrix { columns: cb, rows: rb } => eq = (ca == cb && ra == rb),
                    else => {},
                }
            },
        }
        return eq;
    }
}

/// Bitset of scalar/vector/matrix type constructors.
/// Mirrors `naga::proc::overloads::constructor_set::ConstructorSet`.
pub struct ConstructorSet {
    bits: u16 = 0,

    pub const EMPTY: ConstructorSet = ConstructorSet{ bits: 0 };
    pub const SCALAR: ConstructorSet = ConstructorSet{ bits: 1 << 0 };
    pub const VEC2: ConstructorSet = ConstructorSet{ bits: 1 << 1 };
    pub const VEC3: ConstructorSet = ConstructorSet{ bits: 1 << 2 };
    pub const VEC4: ConstructorSet = ConstructorSet{ bits: 1 << 3 };
    pub const MAT2X2: ConstructorSet = ConstructorSet{ bits: 1 << 4 };
    pub const MAT2X3: ConstructorSet = ConstructorSet{ bits: 1 << 5 };
    pub const MAT2X4: ConstructorSet = ConstructorSet{ bits: 1 << 6 };
    pub const MAT3X2: ConstructorSet = ConstructorSet{ bits: 1 << 7 };
    pub const MAT3X3: ConstructorSet = ConstructorSet{ bits: 1 << 8 };
    pub const MAT3X4: ConstructorSet = ConstructorSet{ bits: 1 << 9 };
    pub const MAT4X2: ConstructorSet = ConstructorSet{ bits: 1 << 10 };
    pub const MAT4X3: ConstructorSet = ConstructorSet{ bits: 1 << 11 };
    pub const MAT4X4: ConstructorSet = ConstructorSet{ bits: 1 << 12 };

    pub const VECN: ConstructorSet = ConstructorSet{ bits: (1 << 1) | (1 << 2) | (1 << 3) };
    pub const SCALAR_OR_VECN: ConstructorSet = ConstructorSet{ bits: (1 << 0) | (1 << 1) | (1 << 2) | (1 << 3) };
    pub const SQUARE_MAT: ConstructorSet = ConstructorSet{ bits: (1 << 4) | (1 << 8) | (1 << 12) };
    pub const ALL_MAT: ConstructorSet = ConstructorSet{ bits: 0x1FF0 };

    static fn empty(): ConstructorSet {
        return ConstructorSet.EMPTY;
    }

    static fn singleton(inner: TypeInner): ConstructorSet {
        return switch (inner) {
            .Scalar => ConstructorSet.SCALAR,
            .Vector { size: vs } => switch (vs) {
                .Bi => ConstructorSet.VEC2,
                .Tri => ConstructorSet.VEC3,
                .Quad => ConstructorSet.VEC4,
            },
            .Matrix { columns, rows } => switch (columns) {
                .Bi => switch (rows) {
                    .Bi => ConstructorSet.MAT2X2,
                    .Tri => ConstructorSet.MAT2X3,
                    .Quad => ConstructorSet.MAT2X4,
                },
                .Tri => switch (rows) {
                    .Bi => ConstructorSet.MAT3X2,
                    .Tri => ConstructorSet.MAT3X3,
                    .Quad => ConstructorSet.MAT3X4,
                },
                .Quad => switch (rows) {
                    .Bi => ConstructorSet.MAT4X2,
                    .Tri => ConstructorSet.MAT4X3,
                    .Quad => ConstructorSet.MAT4X4,
                },
            },
            else => ConstructorSet.EMPTY,
        };
    }

    fn isEmpty(): bool {
        return _.bits == 0;
    }

    fn isSingleton(): bool {
        return _.bits != 0 && (_.bits & (_.bits - 1)) == 0;
    }

    fn count(): u32 {
        return @popCount(_.bits);
    }

    fn unionWith(other: ConstructorSet): ConstructorSet {
        return ConstructorSet{ bits: _.bits | other.bits };
    }

    fn intersection(other: ConstructorSet): ConstructorSet {
        return ConstructorSet{ bits: _.bits & other.bits };
    }

    fn eql(other: ConstructorSet): bool {
        return _.bits == other.bits;
    }

    /// Returns the `ConstructorSize` for a singleton set, or null if not singleton.
    fn size(): ConstructorSize? {
        if (!_.isSingleton()) {
            return null;
        }
        return switch (_.bits) {
            1 => .Scalar,
            2 => .Vector(.Bi),
            4 => .Vector(.Tri),
            8 => .Vector(.Quad),
            16 => .Matrix { columns: .Bi, rows: .Bi },
            32 => .Matrix { columns: .Bi, rows: .Tri },
            64 => .Matrix { columns: .Bi, rows: .Quad },
            128 => .Matrix { columns: .Tri, rows: .Bi },
            256 => .Matrix { columns: .Tri, rows: .Tri },
            512 => .Matrix { columns: .Tri, rows: .Quad },
            1024 => .Matrix { columns: .Quad, rows: .Bi },
            2048 => .Matrix { columns: .Quad, rows: .Tri },
            4096 => .Matrix { columns: .Quad, rows: .Quad },
            else => null,
        };
    }

    fn iter(): ConstructorSetIter {
        return ConstructorSetIter{ inner: OneBitsIter.new(u64(_.bits)) };
    }
}

/// Iterator over `ConstructorSize` members of a `ConstructorSet`.
pub struct ConstructorSetIter {
    inner: OneBitsIter,

    fn next(*_): ConstructorSize? {
        if (bit := _.inner.next()) {
            const single = ConstructorSet{ bits: u16(bit) };
            return single.size();
        }
        return null;
    }
}

// ============================================================================
// Part 2: Rule, Conclusion, Regular, OverloadList & AnyOverloadSet
// ============================================================================

/// Error returned when a predeclared special type is not registered in `SpecialTypes`.
pub err OverloadErr {
    MissingSpecialType,
    NoMatchingOverload,
    AmbiguousOverload,
    OutOfMemory,
}

/// Result type of an overload `Rule`.
/// Mirrors `naga::proc::overloads::rule::Conclusion`.
pub enum Conclusion {
    /// A type directly characterized by a `TypeInner`.
    Value: TypeInner,
    /// A predeclared struct type registered in `Module.special_types` (e.g., `frexp`/`modf`).
    Predeclared: PredeclaredType,

    static fn forFrexpModf(
        fun: MathFunction,
        size: ConstructorSize,
        scalar: Scalar,
    ): Conclusion {
        const vec_size: VectorSize? = switch (size) {
            .Scalar => null,
            .Vector(vs) => vs,
            .Matrix => null,
        };
        const pt: PredeclaredType = switch (fun) {
            .Frexp => .FrexpResult { size: vec_size, scalar: scalar },
            .Modf => .ModfResult { size: vec_size, scalar: scalar },
            else => .FrexpResult { size: vec_size, scalar: scalar },
        };
        return .Predeclared(pt);
    }

    fn intoResolution(special_types: *const SpecialTypes): OverloadErr!TypeResolution {
        switch (_) {
            .Value(inner) => return .Value(inner),
            .Predeclared(pt) => {
                if (h := special_types.getPredeclared(pt)) {
                    return .Handle(h);
                }
                return error.MissingSpecialType;
            },
        }
    }
}

/// A single type rule `(arguments...) -> conclusion`.
/// Supports up to 4 arguments inline without heap allocation.
/// Mirrors `naga::proc::overloads::rule::Rule`.
pub struct OverloadRule {
    args: [4]TypeResolution = [.Value(.Scalar(Scalar.BOOL)); 4],
    arity: u8 = 0,
    conclusion: Conclusion,

    static fn init1(a0: TypeInner, conclusion: Conclusion): OverloadRule {
        let r = OverloadRule{
            args: [.Value(a0), .Value(.Scalar(Scalar.BOOL)), .Value(.Scalar(Scalar.BOOL)), .Value(.Scalar(Scalar.BOOL))],
            arity: 1,
            conclusion: conclusion,
        };
        return r;
    }

    static fn init2(a0: TypeInner, a1: TypeInner, conclusion: Conclusion): OverloadRule {
        return OverloadRule{
            args: [.Value(a0), .Value(a1), .Value(.Scalar(Scalar.BOOL)), .Value(.Scalar(Scalar.BOOL))],
            arity: 2,
            conclusion: conclusion,
        };
    }

    static fn init3(a0: TypeInner, a1: TypeInner, a2: TypeInner, conclusion: Conclusion): OverloadRule {
        return OverloadRule{
            args: [.Value(a0), .Value(a1), .Value(a2), .Value(.Scalar(Scalar.BOOL))],
            arity: 3,
            conclusion: conclusion,
        };
    }

    static fn init4(a0: TypeInner, a1: TypeInner, a2: TypeInner, a3: TypeInner, conclusion: Conclusion): OverloadRule {
        return OverloadRule{
            args: [.Value(a0), .Value(a1), .Value(a2), .Value(a3)],
            arity: 4,
            conclusion: conclusion,
        };
    }

    static fn initUniform(arity: u8, arg_ty: TypeInner, conclusion: Conclusion): OverloadRule {
        return OverloadRule{
            args: [.Value(arg_ty), .Value(arg_ty), .Value(arg_ty), .Value(arg_ty)],
            arity: arity,
            conclusion: conclusion,
        };
    }

    fn argCount(): usize {
        return usize(_.arity);
    }

    fn argAt(i: usize): TypeResolution? {
        if (i >= usize(_.arity)) {
            return null;
        }
        return _.args[i];
    }
}

/// How a `Regular` overload set computes its return `Conclusion` from argument shape and scalar.
/// Mirrors `naga::proc::overloads::regular::ConclusionRule`.
pub enum ConclusionRule: u8 {
    ArgumentType,
    Scalar,
    Frexp,
    Modf,
    U32,
    I32,
    Vec2F,
    Vec4F,
    Vec4I,
    Vec4U,

    fn conclude(size: ConstructorSize, scalar: Scalar): Conclusion {
        return switch (_) {
            .ArgumentType => .Value(size.toInner(scalar)),
            .Scalar => .Value(.Scalar(scalar)),
            .Frexp => Conclusion.forFrexpModf(.Frexp, size, scalar),
            .Modf => Conclusion.forFrexpModf(.Modf, size, scalar),
            .U32 => .Value(.Scalar(Scalar.U32)),
            .I32 => .Value(.Scalar(Scalar.I32)),
            .Vec2F => .Value(.Vector { size: .Bi, scalar: Scalar.F32 }),
            .Vec4F => .Value(.Vector { size: .Quad, scalar: Scalar.F32 }),
            .Vec4I => .Value(.Vector { size: .Quad, scalar: Scalar.I32 }),
            .Vec4U => .Value(.Vector { size: .Quad, scalar: Scalar.U32 }),
        };
    }
}

/// Checks if a `TypeInner` is abstract (contains `AbstractInt` or `AbstractFloat`).
pub fn typeInnerIsAbstract(inner: TypeInner, types: *const UniqueArena(Type)): bool {
    return switch (inner) {
        .Scalar(sc) => sc.isAbstract(),
        .Vector { scalar } => scalar.isAbstract(),
        .Matrix { scalar } => scalar.isAbstract(),
        .Array { base } => if (base.index() < types.len())
            typeInnerIsAbstract(types.get(base).inner, types)
        else
            false,
        else => false,
    };
}

/// Extracts the scalar used for automatic conversion matching on `TypeInner`.
pub fn scalarForConversions(inner: TypeInner, types: *const UniqueArena(Type)): Scalar? {
    return switch (inner) {
        .Scalar(sc) => sc,
        .Vector { scalar } => scalar,
        .Matrix { scalar } => scalar,
        .Array { base } => if (base.index() < types.len())
            scalarForConversions(types.get(base).inner, types)
        else
            null,
        else => null,
    };
}

/// Checks whether `src` can automatically convert to `dst` under WGSL abstract-type rules.
pub fn automaticallyConvertsTo(
    src: TypeInner,
    dst: TypeInner,
    types: *const UniqueArena(Type),
): bool {
    const src_ctor = ConstructorSet.singleton(src);
    const dst_ctor = ConstructorSet.singleton(dst);
    if (src_ctor.isEmpty() || !src_ctor.eql(dst_ctor)) {
        return false;
    }
    const src_sc = scalarForConversions(src, types) ?? return false;
    const dst_sc = scalarForConversions(dst, types) ?? return false;
    const allowed = ScalarSet.convertibleFrom(src_sc);
    return allowed.contains(ScalarSet.singleton(dst_sc));
}

/// Compact Cartesian-product overload set: `arity` uniform arguments over `constructors x scalars`.
/// Mirrors `naga::proc::overloads::regular::Regular`.
pub struct RegularOverloads {
    arity: u8,
    constructors: ConstructorSet,
    scalars: ScalarSet,
    conclude: ConclusionRule,

    pub const EMPTY: RegularOverloads = RegularOverloads{
        arity: 0,
        constructors: ConstructorSet.EMPTY,
        scalars: ScalarSet.EMPTY,
        conclude: .ArgumentType,
    };

    static fn new(
        arity: u8,
        constructors: ConstructorSet,
        scalars: ScalarSet,
        conclude: ConclusionRule,
    ): RegularOverloads {
        return RegularOverloads{
            arity: arity,
            constructors: constructors,
            scalars: scalars,
            conclude: conclude,
        };
    }

    fn isEmpty(): bool {
        return _.constructors.isEmpty() || _.scalars.isEmpty();
    }

    fn minArguments(): usize {
        return usize(_.arity);
    }

    fn maxArguments(): usize {
        return usize(_.arity);
    }

    fn arg(i: usize, ty: TypeInner, types: *const UniqueArena(Type)): RegularOverloads {
        if (i >= usize(_.arity)) {
            return RegularOverloads.EMPTY;
        }
        const ctor = ConstructorSet.singleton(ty);
        const sc_set = if (sc := scalarForConversions(ty, types))
            ScalarSet.convertibleFrom(sc)
        else
            ScalarSet.EMPTY;
        return RegularOverloads{
            arity: _.arity,
            constructors: _.constructors.intersection(ctor),
            scalars: _.scalars.intersection(sc_set),
            conclude: _.conclude,
        };
    }

    fn concreteOnly(): RegularOverloads {
        return RegularOverloads{
            arity: _.arity,
            constructors: _.constructors,
            scalars: _.scalars.intersection(ScalarSet.CONCRETE),
            conclude: _.conclude,
        };
    }

    fn mostPreferred(): OverloadRule? {
        if (_.isEmpty() || !_.constructors.isSingleton()) {
            return null;
        }
        const sz = _.constructors.size() ?? return null;
        const sc = _.scalars.mostGeneralScalar() ?? return null;
        return OverloadRule.initUniform(_.arity, sz.toInner(sc), _.conclude.conclude(sz, sc));
    }

    fn collectRules(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(OverloadRule),
    ): void! {
        let ctor_it = _.constructors.iter();
        while (sz := ctor_it.next()) {
            let sc_it = _.scalars.iter();
            while (sc := sc_it.next()) {
                try out.append(
                    allocator,
                    OverloadRule.initUniform(_.arity, sz.toInner(sc), _.conclude.conclude(sz, sc)),
                );
            }
        }
    }

    fn allowedArgs(
        allocator: std.mem.Allocator,
        i: usize,
        out: *std.ArrayListUnmanaged(TypeResolution),
    ): void! {
        if (i >= usize(_.arity)) {
            return;
        }
        let ctor_it = _.constructors.iter();
        while (sz := ctor_it.next()) {
            let sc_it = _.scalars.iter();
            while (sc := sc_it.next()) {
                try out.append(allocator, .Value(sz.toInner(sc)));
            }
        }
    }
}

/// Bitmask-filtered list of up to 63 ordered `OverloadRule` entries (most preferred first).
/// Mirrors `naga::proc::overloads::list::List`.
pub struct OverloadList {
    members: u64 = 0,
    rules: std.ArrayListUnmanaged(OverloadRule) = std.ArrayListUnmanaged(OverloadRule).empty,

    static fn init(): OverloadList {
        return OverloadList{
            members: 0,
            rules: std.ArrayListUnmanaged(OverloadRule).empty,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.rules.deinit(allocator);
    }

    fn pushRule(*_, allocator: std.mem.Allocator, rule: OverloadRule): void! {
        const idx = _.rules.items.len;
        if (idx >= 63) {
            return;
        }
        try _.rules.append(allocator, rule);
        _.members |= (u64(1) << @intCast(idx));
    }

    fn isEmpty(): bool {
        return _.members == 0;
    }

    fn count(): u32 {
        return @popCount(_.members);
    }

    fn minArguments(): usize {
        let best: usize = 255;
        let it = OneBitsIter.new(_.members);
        while (mask := it.next()) {
            const idx: usize = @ctz(mask);
            const arity = _.rules.items[idx].argCount();
            if (arity < best) {
                best = arity;
            }
        }
        return if (best == 255) 0 else best;
    }

    fn maxArguments(): usize {
        let best: usize = 0;
        let it = OneBitsIter.new(_.members);
        while (mask := it.next()) {
            const idx: usize = @ctz(mask);
            const arity = _.rules.items[idx].argCount();
            if (arity > best) {
                best = arity;
            }
        }
        return best;
    }

    fn filterArg(*_, i: usize, arg_ty: TypeInner, types: *const UniqueArena(Type)) {
        let next_members: u64 = 0;
        let it = OneBitsIter.new(_.members);
        while (mask := it.next()) {
            const idx: usize = @ctz(mask);
            const rule = _.rules.items[idx];
            if (rule_arg := rule.argAt(i)) {
                const rule_inner = rule_arg.innerWith(types);
                if (compareTypes(arg_ty, rule_inner, types) || automaticallyConvertsTo(arg_ty, rule_inner, types)) {
                    next_members |= mask;
                }
            }
        }
        _.members = next_members;
    }

    fn filterConcreteOnly(*_, types: *const UniqueArena(Type)) {
        let next_members: u64 = 0;
        let it = OneBitsIter.new(_.members);
        while (mask := it.next()) {
            const idx: usize = @ctz(mask);
            const rule = _.rules.items[idx];
            let all_concrete = true;
            let ai: usize = 0;
            while (ai < rule.argCount()) {
                if (typeInnerIsAbstract(rule.args[ai].innerWith(types), types)) {
                    all_concrete = false;
                    break;
                }
                ai += 1;
            }
            if (all_concrete) {
                next_members |= mask;
            }
        }
        _.members = next_members;
    }

    fn mostPreferred(): OverloadRule? {
        if (_.members == 0) {
            return null;
        }
        const idx: usize = @ctz(_.members);
        if (idx >= _.rules.items.len) {
            return null;
        }
        return _.rules.items[idx];
    }

    fn collectRules(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(OverloadRule),
    ): void! {
        let it = OneBitsIter.new(_.members);
        while (mask := it.next()) {
            const idx: usize = @ctz(mask);
            try out.append(allocator, _.rules.items[idx]);
        }
    }

    fn allowedArgs(
        allocator: std.mem.Allocator,
        i: usize,
        out: *std.ArrayListUnmanaged(TypeResolution),
    ): void! {
        let it = OneBitsIter.new(_.members);
        while (mask := it.next()) {
            const idx: usize = @ctz(mask);
            if (a := _.rules.items[idx].argAt(i)) {
                try out.append(allocator, a);
            }
        }
    }
}

/// Unified overload set dispatching between `RegularOverloads` and `OverloadList`.
/// Mirrors `naga::proc::overloads::any_overload_set::AnyOverloadSet`.
pub enum AnyOverloadSet {
    Regular: RegularOverloads,
    List: OverloadList,

    fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .List => |*l| l.deinit(allocator),
            .Regular => {},
        }
    }

    fn isEmpty(): bool {
        return switch (_) {
            .Regular(r) => r.isEmpty(),
            .List(l) => l.isEmpty(),
        };
    }

    fn minArguments(): usize {
        return switch (_) {
            .Regular(r) => r.minArguments(),
            .List(l) => l.minArguments(),
        };
    }

    fn maxArguments(): usize {
        return switch (_) {
            .Regular(r) => r.maxArguments(),
            .List(l) => l.maxArguments(),
        };
    }

    fn applyArg(*_, i: usize, ty: TypeInner, types: *const UniqueArena(Type)) {
        switch (_.*) {
            .Regular => |*r| {
                r.* = r.arg(i, ty, types);
            },
            .List => |*l| {
                l.filterArg(i, ty, types);
            },
        }
    }

    fn applyConcreteOnly(*_, types: *const UniqueArena(Type)) {
        switch (_.*) {
            .Regular => |*r| {
                r.* = r.concreteOnly();
            },
            .List => |*l| {
                l.filterConcreteOnly(types);
            },
        }
    }

    fn mostPreferred(): OverloadRule? {
        return switch (_) {
            .Regular(r) => r.mostPreferred(),
            .List(l) => l.mostPreferred(),
        };
    }

    fn collectRules(
        allocator: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(OverloadRule),
    ): void! {
        switch (_) {
            .Regular(r) => try r.collectRules(allocator, out),
            .List(l) => try l.collectRules(allocator, out),
        }
    }

    fn allowedArgs(
        allocator: std.mem.Allocator,
        i: usize,
        out: *std.ArrayListUnmanaged(TypeResolution),
    ): void! {
        switch (_) {
            .Regular(r) => try r.allowedArgs(allocator, i, out),
            .List(l) => try l.allowedArgs(allocator, i, out),
        }
    }
}

// ============================================================================
// Part 3: MathFunction Overload Database (`proc/overloads/mathfunction.rs`)
// ============================================================================

const ALL_FLOAT_SCALARS: [4]Scalar = [
    Scalar.ABSTRACT_FLOAT,
    Scalar.F32,
    Scalar.F16,
    Scalar.F64,
];

fn appendScalarOrVecN(
    allocator: std.mem.Allocator,
    scalar: Scalar,
    out: *std.ArrayListUnmanaged(TypeInner),
): void! {
    try out.append(allocator, .Scalar(scalar));
    for (vs of VECTOR_SIZES) {
        try out.append(allocator, .Vector { size: vs, scalar: scalar });
    }
}

fn buildLdexpOverloads(allocator: std.mem.Allocator): OverloadList! {
    let list = OverloadList.init();
    for (mant_sc of CONCRETE_FLOAT_SCALARS) {
        const exp_sc = Scalar.I32;
        try list.pushRule(
            allocator,
            OverloadRule.init2(.Scalar(mant_sc), .Scalar(exp_sc), .Value(.Scalar(mant_sc))),
        );
        for (vs of VECTOR_SIZES) {
            const mant_ty: TypeInner = .Vector { size: vs, scalar: mant_sc };
            const exp_ty: TypeInner = .Vector { size: vs, scalar: exp_sc };
            try list.pushRule(allocator, OverloadRule.init2(mant_ty, exp_ty, .Value(mant_ty)));
        }
    }
    return list;
}

fn buildOuterOverloads(allocator: std.mem.Allocator): OverloadList! {
    let list = OverloadList.init();
    for (cols of VECTOR_SIZES) {
        for (rows of VECTOR_SIZES) {
            for (sc of CONCRETE_FLOAT_SCALARS) {
                const left: TypeInner = .Vector { size: cols, scalar: sc };
                const right: TypeInner = .Vector { size: rows, scalar: sc };
                const result: TypeInner = .Matrix { columns: cols, rows: rows, scalar: sc };
                try list.pushRule(allocator, OverloadRule.init2(left, right, .Value(result)));
            }
        }
    }
    return list;
}

fn buildRefractOverloads(allocator: std.mem.Allocator): OverloadList! {
    let list = OverloadList.init();
    for (vs of VECTOR_SIZES) {
        for (sc of CONCRETE_FLOAT_SCALARS) {
            const vec_ty: TypeInner = .Vector { size: vs, scalar: sc };
            const ratio_ty: TypeInner = .Scalar(sc);
            try list.pushRule(allocator, OverloadRule.init3(vec_ty, vec_ty, ratio_ty, .Value(vec_ty)));
        }
    }
    return list;
}

fn buildTransposeOverloads(allocator: std.mem.Allocator): OverloadList! {
    let list = OverloadList.init();
    for (cols of VECTOR_SIZES) {
        for (rows of VECTOR_SIZES) {
            for (sc of ALL_FLOAT_SCALARS) {
                const input_ty: TypeInner = .Matrix { columns: cols, rows: rows, scalar: sc };
                const output_ty: TypeInner = .Matrix { columns: rows, rows: cols, scalar: sc };
                try list.pushRule(allocator, OverloadRule.init1(input_ty, .Value(output_ty)));
            }
        }
    }
    return list;
}

fn buildExtractBitsOverloads(allocator: std.mem.Allocator): OverloadList! {
    let list = OverloadList.init();
    const u32_ty: TypeInner = .Scalar(Scalar.U32);
    for (sc of CONCRETE_INT_SCALARS) {
        const sc_ty: TypeInner = .Scalar(sc);
        try list.pushRule(allocator, OverloadRule.init3(sc_ty, u32_ty, u32_ty, .Value(sc_ty)));
        for (vs of VECTOR_SIZES) {
            const vec_ty: TypeInner = .Vector { size: vs, scalar: sc };
            try list.pushRule(allocator, OverloadRule.init3(vec_ty, u32_ty, u32_ty, .Value(vec_ty)));
        }
    }
    return list;
}

fn buildInsertBitsOverloads(allocator: std.mem.Allocator): OverloadList! {
    let list = OverloadList.init();
    const u32_ty: TypeInner = .Scalar(Scalar.U32);
    for (sc of CONCRETE_INT_SCALARS) {
        const sc_ty: TypeInner = .Scalar(sc);
        try list.pushRule(allocator, OverloadRule.init4(sc_ty, sc_ty, u32_ty, u32_ty, .Value(sc_ty)));
        for (vs of VECTOR_SIZES) {
            const vec_ty: TypeInner = .Vector { size: vs, scalar: sc };
            try list.pushRule(allocator, OverloadRule.init4(vec_ty, vec_ty, u32_ty, u32_ty, .Value(vec_ty)));
        }
    }
    return list;
}

fn buildMixOverloads(allocator: std.mem.Allocator): OverloadList! {
    let list = OverloadList.init();
    for (sc of ALL_FLOAT_SCALARS) {
        const sc_ty: TypeInner = .Scalar(sc);
        try list.pushRule(allocator, OverloadRule.init3(sc_ty, sc_ty, sc_ty, .Value(sc_ty)));
        for (vs of VECTOR_SIZES) {
            const vec_ty: TypeInner = .Vector { size: vs, scalar: sc };
            try list.pushRule(allocator, OverloadRule.init3(vec_ty, vec_ty, vec_ty, .Value(vec_ty)));
            try list.pushRule(allocator, OverloadRule.init3(vec_ty, vec_ty, sc_ty, .Value(vec_ty)));
        }
    }
    return list;
}

/// Returns the complete `AnyOverloadSet` for any `MathFunction`.
/// Mirrors `ir::MathFunction::overloads`.
pub fn mathFunctionOverloads(
    allocator: std.mem.Allocator,
    fun: MathFunction,
): AnyOverloadSet! {
    let set: AnyOverloadSet = .Regular(RegularOverloads.EMPTY);
    switch (fun) {
        // Component-wise unary numeric
        .Abs => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.NUMERIC, .ArgumentType)),
        .Sign => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.SIGNED_NUMERIC, .ArgumentType)),

        // Component-wise binary numeric
        .Min | .Max => set = .Regular(RegularOverloads.new(2, ConstructorSet.SCALAR_OR_VECN, ScalarSet.NUMERIC, .ArgumentType)),

        // Component-wise ternary numeric
        .Clamp => set = .Regular(RegularOverloads.new(3, ConstructorSet.SCALAR_OR_VECN, ScalarSet.NUMERIC, .ArgumentType)),

        // Component-wise unary float (all float widths)
        .Saturate | .Ceil | .Floor | .Round | .Fract | .Trunc | .Sqrt | .InverseSqrt => {
            set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT, .ArgumentType));
        },

        // Component-wise unary float without f64 (GLSL.std.450 restriction)
        .Sin | .Cos | .Tan | .Asin | .Acos | .Atan | .Sinh | .Cosh | .Tanh | .Asinh | .Acosh | .Atanh | .Radians | .Degrees | .Exp | .Exp2 | .Log | .Log2 => {
            set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT_NOT_F64, .ArgumentType));
        },

        // Component-wise binary float
        .Step => set = .Regular(RegularOverloads.new(2, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT, .ArgumentType)),
        .Atan2 | .Pow => set = .Regular(RegularOverloads.new(2, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT_NOT_F64, .ArgumentType)),

        // Component-wise ternary float
        .Fma | .SmoothStep => set = .Regular(RegularOverloads.new(3, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT, .ArgumentType)),

        // Component-wise unary concrete integer
        .CountTrailingZeros | .CountLeadingZeros | .CountOneBits | .ReverseBits | .FirstTrailingBit | .FirstLeadingBit => {
            set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.CONCRETE_INTEGER, .ArgumentType));
        },

        // Packing
        .Pack4x8snorm | .Pack4x8unorm => set = .Regular(RegularOverloads.new(1, ConstructorSet.VEC4, ScalarSet.F32, .U32)),
        .Pack2x16snorm | .Pack2x16unorm | .Pack2x16float => set = .Regular(RegularOverloads.new(1, ConstructorSet.VEC2, ScalarSet.F32, .U32)),
        .Pack4xI8 | .Pack4xI8Clamp => set = .Regular(RegularOverloads.new(1, ConstructorSet.VEC4, ScalarSet.I32, .U32)),
        .Pack4xU8 | .Pack4xU8Clamp => set = .Regular(RegularOverloads.new(1, ConstructorSet.VEC4, ScalarSet.U32, .U32)),

        // Unpacking
        .Unpack4x8snorm | .Unpack4x8unorm => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR, ScalarSet.U32, .Vec4F)),
        .Unpack2x16snorm | .Unpack2x16unorm | .Unpack2x16float => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR, ScalarSet.U32, .Vec2F)),
        .Unpack4xI8 => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR, ScalarSet.U32, .Vec4I)),
        .Unpack4xU8 => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR, ScalarSet.U32, .Vec4U)),
        .Dot4I8Packed => set = .Regular(RegularOverloads.new(2, ConstructorSet.SCALAR, ScalarSet.U32, .I32)),
        .Dot4U8Packed => set = .Regular(RegularOverloads.new(2, ConstructorSet.SCALAR, ScalarSet.U32, .U32)),

        // One-off / custom list operations
        .Dot => set = .Regular(RegularOverloads.new(2, ConstructorSet.VECN, ScalarSet.NUMERIC, .Scalar)),
        .Modf => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT_ABSTRACT_UNIMPLEMENTED, .Modf)),
        .Frexp => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT_ABSTRACT_UNIMPLEMENTED, .Frexp)),
        .Ldexp => set = .List(try buildLdexpOverloads(allocator)),
        .Outer => set = .List(try buildOuterOverloads(allocator)),
        .Cross => set = .Regular(RegularOverloads.new(2, ConstructorSet.VEC3, ScalarSet.FLOAT, .ArgumentType)),
        .Distance => set = .Regular(RegularOverloads.new(2, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT_ABSTRACT_UNIMPLEMENTED, .Scalar)),
        .Length => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.FLOAT, .Scalar)),
        .Normalize => set = .Regular(RegularOverloads.new(1, ConstructorSet.VECN, ScalarSet.FLOAT, .ArgumentType)),
        .FaceForward => set = .Regular(RegularOverloads.new(3, ConstructorSet.VECN, ScalarSet.FLOAT_ABSTRACT_UNIMPLEMENTED, .ArgumentType)),
        .Reflect => set = .Regular(RegularOverloads.new(2, ConstructorSet.VECN, ScalarSet.FLOAT_ABSTRACT_UNIMPLEMENTED, .ArgumentType)),
        .Refract => set = .List(try buildRefractOverloads(allocator)),
        .Mix => set = .List(try buildMixOverloads(allocator)),
        .Inverse => set = .Regular(RegularOverloads.new(1, ConstructorSet.SQUARE_MAT, ScalarSet.FLOAT, .ArgumentType)),
        .Transpose => set = .List(try buildTransposeOverloads(allocator)),
        .Determinant => set = .Regular(RegularOverloads.new(1, ConstructorSet.SQUARE_MAT, ScalarSet.FLOAT, .Scalar)),
        .QuantizeToF16 => set = .Regular(RegularOverloads.new(1, ConstructorSet.SCALAR_OR_VECN, ScalarSet.F32, .ArgumentType)),
        .ExtractBits => set = .List(try buildExtractBitsOverloads(allocator)),
        .InsertBits => set = .List(try buildInsertBitsOverloads(allocator)),
    }
    return set;
}

/// Resolves the most-preferred overload `OverloadRule` for `fun` given concrete/abstract argument types.
pub fn resolveMathFunctionOverload(
    allocator: std.mem.Allocator,
    fun: MathFunction,
    arg_types: []const TypeInner,
    types: *const UniqueArena(Type),
    require_concrete: bool,
): OverloadErr!OverloadRule {
    let set = mathFunctionOverloads(allocator, fun) catch return error.OutOfMemory;
    defer set.deinit(allocator);

    let i: usize = 0;
    while (i < arg_types.len) {
        set.applyArg(i, arg_types[i], types);
        if (set.isEmpty()) {
            return error.NoMatchingOverload;
        }
        i += 1;
    }

    if (arg_types.len < set.minArguments() || arg_types.len > set.maxArguments()) {
        return error.NoMatchingOverload;
    }

    if (require_concrete) {
        set.applyConcreteOnly(types);
        if (set.isEmpty()) {
            return error.NoMatchingOverload;
        }
    }

    if (best := set.mostPreferred()) {
        return best;
    }
    return error.AmbiguousOverload;
}

// ============================================================================
// Part 4: Index Bounds Checking (`proc/index.rs`)
// ============================================================================

/// An index that may be statically known (`Known`) or computed at runtime (`Expression`).
/// Mirrors `naga::proc::index::GuardedIndex`.
pub enum GuardedIndex {
    Known: u32,
    Expression: Handle(Expression),

    /// Extracts a statically known `u32` constant from `expr` if possible; otherwise returns `.Expression(expr)`.
    static fn fromExpression(
        expr: Handle(Expression),
        expressions: *const Arena(Expression),
        module: *const Module,
    ): GuardedIndex {
        if (val := evalConstIndexU32(expr, expressions, module)) {
            return .Known(val);
        }
        return .Expression(expr);
    }

    /// Resolves `.Expression(e)` to `.Known(n)` in place if `e` evaluates to a constant `u32`.
    fn tryResolveToConstant(
        *_,
        expressions: *const Arena(Expression),
        module: *const Module,
    ) {
        switch (_.*) {
            .Expression(h) => {
                _.* = GuardedIndex.fromExpression(h, expressions, module);
            },
            .Known => {},
        }
    }

    fn isKnown(): bool {
        return _ == .Known;
    }
}

/// Evaluates an expression handle in `expressions` (or `module.global_expressions` via `Constant`)
/// to a non-negative `u32` index if statically constant.
pub fn evalConstIndexU32(
    expr_h: Handle(Expression),
    expressions: *const Arena(Expression),
    module: *const Module,
): u32? {
    if (expr_h.index() >= expressions.len()) {
        return null;
    }
    switch (expressions.get(expr_h)) {
        .Literal(lit) => {
            return switch (lit) {
                .U32(v) => v,
                .I32(v) => if (v >= 0) u32(v) else null,
                .U64(v) => if (v <= 4294967295) u32(v) else null,
                .I64(v) => if (v >= 0 && v <= 4294967295) u32(v) else null,
                .AbstractInt(v) => if (v >= 0 && v <= 4294967295) u32(v) else null,
                else => null,
            };
        },
        .Constant(ch) => {
            if (ch.index() >= module.constants.len()) {
                return null;
            }
            const c = module.constants.get(ch);
            return evalConstIndexU32(c.init, &module.global_expressions, module);
        },
        .ZeroValue(ty_h) => {
            if (ty_h.index() < module.types.len()) {
                if (sc := module.types.get(ty_h).inner.scalar()) {
                    if (sc.isInt()) {
                        return 0;
                    }
                }
            }
            return null;
        },
        else => return null,
    }
}

/// Resolves the length of an `ArraySize`, returning `.Dynamic` for runtime arrays and
/// attempting to resolve `.Pending(override)` if `resolve_overrides` is true.
pub fn arraySizeToIndexableLength(
    size: ArraySize,
    module: *const Module,
    resolve_overrides: bool,
): IndexableLength? {
    switch (size) {
        .Constant(n) => return .Known(n.get()),
        .Dynamic => return .Dynamic,
        .Pending(ov_ref) => {
            if (!resolve_overrides) {
                return .Dynamic;
            }
            const oh = Handle(Override).fromU32(ov_ref.raw);
            if (oh.index() >= module.overrides.len()) {
                return null;
            }
            if (init_h := module.overrides.get(oh).init) {
                if (val := evalConstIndexU32(init_h, &module.global_expressions, module)) {
                    return .Known(val);
                }
            }
            return null;
        },
    }
}

/// Computes the indexable length of `inner`, treating pending override-sized arrays as `.Dynamic`.
/// Mirrors `TypeInner::indexable_length_pending`.
pub fn indexableLengthPending(inner: TypeInner, module: *const Module): IndexableLength? {
    return indexableLengthWithMode(inner, module, false);
}

/// Computes the indexable length of `inner`, requiring pending override-sized arrays to be resolved.
/// Mirrors `TypeInner::indexable_length_resolved`.
pub fn indexableLengthResolved(inner: TypeInner, module: *const Module): IndexableLength? {
    return indexableLengthWithMode(inner, module, true);
}

fn indexableLengthWithMode(
    inner: TypeInner,
    module: *const Module,
    resolve_overrides: bool,
): IndexableLength? {
    let res: IndexableLength? = null;
    switch (inner) {
        .Vector { size } => res = .Known(u32(size.asUsize())),
        .Matrix { columns } => res = .Known(u32(columns.asUsize())),
        .Array { size } => res = arraySizeToIndexableLength(size, module, resolve_overrides),
        .BindingArray { size } => res = arraySizeToIndexableLength(size, module, resolve_overrides),
        .ValuePointer { size } => {
            if (vs := size) {
                res = .Known(u32(vs.asUsize()));
            }
        },
        .Pointer { base } => {
            if (base.index() < module.types.len()) {
                const base_inner = module.types.get(base).inner;
                switch (base_inner) {
                    .Vector { size } => res = .Known(u32(size.asUsize())),
                    .Matrix { columns } => res = .Known(u32(columns.asUsize())),
                    .Array { size } => res = arraySizeToIndexableLength(size, module, resolve_overrides),
                    .BindingArray { size } => res = arraySizeToIndexableLength(size, module, resolve_overrides),
                    else => {},
                }
            }
        },
        else => {},
    }
    return res;
}

/// Selects the applicable `BoundsCheckPolicy` for indexing `base_inner`.
/// Mirrors `BoundsCheckPolicies::choose_policy`.
pub fn chooseBoundsCheckPolicy(
    policies: BoundsCheckPolicies,
    base_inner: TypeInner,
): BoundsCheckPolicy {
    if (base_inner == .BindingArray) {
        return policies.binding_array;
    }
    if (space := base_inner.pointerSpace()) {
        switch (space) {
            .Storage | .Uniform => return policies.buffer,
            else => return policies.index,
        }
    }
    return policies.index;
}

/// Returns `null` if `index` is statically known to be in bounds for `base`,
/// or `Some(length)` if a runtime bounds check against `length` is required.
/// Mirrors `naga::proc::index::access_needs_check`.
pub fn accessNeedsCheck(
    base: Handle(Expression),
    index_in: GuardedIndex,
    module: *const Module,
    expressions: *const Arena(Expression),
    resolved_types: *const HandleVec(Expression, TypeResolution),
): IndexableLength? {
    const base_res = resolved_types.get(base) ?? return null;
    const base_inner = base_res.innerWith(&module.types);
    const length = indexableLengthResolved(base_inner, module) ?? return null;
    let index = index_in;
    index.tryResolveToConstant(expressions, module);
    switch (index) {
        .Known(idx_val) => {
            switch (length) {
                .Known(len_val) => {
                    if (idx_val < len_val) {
                        return null;
                    }
                },
                .Dynamic => {},
            }
        },
        .Expression => {},
    }
    return length;
}

/// A single runtime bounds check needed along an access chain.
/// Mirrors `naga::proc::index::BoundsCheck`.
pub struct BoundsCheckItem {
    base: Handle(Expression),
    index: GuardedIndex,
    length: IndexableLength,
}

/// Collects all runtime bounds checks required along a chain of `Access` and `AccessIndex`
/// expressions starting at `chain`. Struct field accesses are skipped.
/// Mirrors `naga::proc::index::bounds_check_iter`.
pub fn collectBoundsChecks(
    allocator: std.mem.Allocator,
    chain_start: Handle(Expression),
    module: *const Module,
    function: *const Function,
    resolved_types: *const HandleVec(Expression, TypeResolution),
    out: *std.ArrayListUnmanaged(BoundsCheckItem),
): void! {
    let cur = chain_start;
    let depth: usize = 0;
    const max_depth = function.expressions.len() + 1;
    while (depth < max_depth) {
        if (cur.index() >= function.expressions.len()) {
            break;
        }
        let next_base: Handle(Expression)? = null;
        let check_idx: GuardedIndex? = null;
        switch (function.expressions.get(cur)) {
            .Access { base, index } => {
                next_base = base;
                check_idx = .Expression(index);
            },
            .AccessIndex { base, index } => {
                next_base = base;
                let is_struct = false;
                if (base_res := resolved_types.get(base)) {
                    let base_inner = base_res.innerWith(&module.types);
                    switch (base_inner) {
                        .Pointer { base: pbase } => {
                            if (pbase.index() < module.types.len()) {
                                base_inner = module.types.get(pbase).inner;
                            }
                        },
                        else => {},
                    }
                    if (base_inner == .Struct) {
                        is_struct = true;
                    }
                }
                if (!is_struct) {
                    check_idx = .Known(index);
                }
            },
            else => {},
        }
        if (nb := next_base) {
            if (ci := check_idx) {
                if (len := accessNeedsCheck(nb, ci, module, &function.expressions, resolved_types)) {
                    try out.append(allocator, BoundsCheckItem{
                        base: nb,
                        index: ci,
                        length: len,
                    });
                }
            }
            cur = nb;
        } else {
            break;
        }
        depth += 1;
    }
}

/// Builds the set of expression handles in `function` that must be cached in temporary
/// variables because they are used as guarded indices under `ReadZeroSkipWrite`.
/// Mirrors `naga::proc::index::find_checked_indexes`.
pub fn findCheckedIndexes(
    allocator: std.mem.Allocator,
    module: *const Module,
    function: *const Function,
    resolved_types: *const HandleVec(Expression, TypeResolution),
    policies: BoundsCheckPolicies,
): HandleSet(Expression)! {
    let guarded = try HandleSet(Expression).forArena(allocator, &function.expressions);
    if (!policies.contains(.ReadZeroSkipWrite)) {
        return guarded;
    }

    let idx: usize = 0;
    while (idx < function.expressions.len()) {
        const expr = function.expressions.get(Handle(Expression).fromUsize(idx));
        switch (expr) {
            .Access { base, index } => {
                if (base_res := resolved_types.get(base)) {
                    const base_inner = base_res.innerWith(&module.types);
                    if (chooseBoundsCheckPolicy(policies, base_inner) == .ReadZeroSkipWrite) {
                        if (accessNeedsCheck(base, .Expression(index), module, &function.expressions, resolved_types) != null) {
                            * = guarded.insert(index);
                        }
                    }
                }
            },
            .ImageLoad { coordinate, array_index, sample, level } => {
                if (policies.image_load == .ReadZeroSkipWrite) {
                    * = guarded.insert(coordinate);
                    if (ai := array_index) * = guarded.insert(ai);
                    if (sp := sample) * = guarded.insert(sp);
                    if (lv := level) * = guarded.insert(lv);
                }
            },
            else => {},
        }
        idx += 1;
    }

    return guarded;
}

/// Finds all pointee types for which a backend needs synthetic out-of-bounds local variables
/// when passing pointer arguments under `BoundsCheckPolicy.ReadZeroSkipWrite`.
/// Mirrors `naga::proc::index::oob_local_types`.
pub fn findOobLocalTypes(
    allocator: std.mem.Allocator,
    module: *const Module,
    function: *const Function,
    resolved_types: *const HandleVec(Expression, TypeResolution),
    policies: BoundsCheckPolicies,
): HandleSet(Type)! {
    let result = try HandleSet(Type).forArena(allocator, &module.types);
    if (policies.index != .ReadZeroSkipWrite) {
        return result;
    }

    let checks = std.ArrayListUnmanaged(BoundsCheckItem).empty;
    defer checks.deinit(allocator);

    try findOobLocalTypesInBlock(allocator, module, function, &function.body, resolved_types, &checks, &result);
    return result;
}

fn findOobLocalTypesInBlock(
    allocator: std.mem.Allocator,
    module: *const Module,
    function: *const Function,
    block: *const Block,
    resolved_types: *const HandleVec(Expression, TypeResolution),
    checks: *std.ArrayListUnmanaged(BoundsCheckItem),
    result: *HandleSet(Type),
): void! {
    for (stmt of block.slice()) {
        switch (stmt) {
            .Block(sub) => {
                try findOobLocalTypesInBlock(allocator, module, function, &sub, resolved_types, checks, result);
            },
            .If { accept, reject } => {
                try findOobLocalTypesInBlock(allocator, module, function, &accept, resolved_types, checks, result);
                try findOobLocalTypesInBlock(allocator, module, function, &reject, resolved_types, checks, result);
            },
            .Switch { cases } => {
                for (c of cases.items) {
                    try findOobLocalTypesInBlock(allocator, module, function, &c.body, resolved_types, checks, result);
                }
            },
            .Loop { body, continuing } => {
                try findOobLocalTypesInBlock(allocator, module, function, &body, resolved_types, checks, result);
                try findOobLocalTypesInBlock(allocator, module, function, &continuing, resolved_types, checks, result);
            },
            .Call { function: callee_h, arguments } => {
                if (callee_h.index() < module.functions.len()) {
                    const callee = module.functions.getConstPtr(callee_h);
                    let ai: usize = 0;
                    while (ai < callee.arguments.items.len && ai < arguments.items.len) {
                        const param_ty = callee.arguments.items[ai].ty;
                        if (param_ty.index() < module.types.len()) {
                            switch (module.types.get(param_ty).inner) {
                                .Pointer { base } => {
                                    checks.clearRetainingCapacity();
                                    try collectBoundsChecks(
                                        allocator,
                                        arguments.items[ai],
                                        module,
                                        function,
                                        resolved_types,
                                        checks,
                                    );
                                    if (checks.items.len > 0) {
                                        * = result.insert(base);
                                    }
                                },
                                else => {},
                            }
                        }
                        ai += 1;
                    }
                }
            },
            else => {},
        }
    }
}

// ============================================================================
// Part 5: Extended Constant Evaluator Math, Vector, Matrix & Bitwise Helpers
// (from `proc/constant_evaluator.rs`)
// ============================================================================

/// Error set for constant-evaluation extended numeric operations.
pub err ConstMathErr {
    Overflow,
    DivisionByZero,
    InvalidArgument,
    NotFinite,
    UnsupportedOp,
}

/// Evaluates a scalar `f64` unary math function for constant folding.
pub fn evalUnaryFloatMath(fun: MathFunction, x: f64): ConstMathErr!f64 {
    const res: f64 = switch (fun) {
        .Abs => @abs(x),
        .Sign => if (x > 0.0) 1.0 else if (x < 0.0) -1.0 else 0.0,
        .Saturate => std.math.clamp(x, 0.0, 1.0),
        .Ceil => @ceil(x),
        .Floor => @floor(x),
        .Trunc => @trunc(x),
        .Fract => x - @floor(x),
        .Round => roundHalfToEven(x),
        .Sqrt => {
            if (x < 0.0) return error.InvalidArgument;
            return @sqrt(x);
        },
        .InverseSqrt => {
            if (x <= 0.0) return error.InvalidArgument;
            return 1.0 / @sqrt(x);
        },
        .Sin => @sin(x),
        .Cos => @cos(x),
        .Tan => @tan(x),
        .Asin => {
            if (x < -1.0 || x > 1.0) return error.InvalidArgument;
            return std.math.asin(x);
        },
        .Acos => {
            if (x < -1.0 || x > 1.0) return error.InvalidArgument;
            return std.math.acos(x);
        },
        .Atan => std.math.atan(x),
        .Sinh => std.math.sinh(x),
        .Cosh => std.math.cosh(x),
        .Tanh => std.math.tanh(x),
        .Asinh => std.math.asinh(x),
        .Acosh => {
            if (x < 1.0) return error.InvalidArgument;
            return std.math.acosh(x);
        },
        .Atanh => {
            if (x <= -1.0 || x >= 1.0) return error.InvalidArgument;
            return std.math.atanh(x);
        },
        .Radians => x * (std.math.pi / 180.0),
        .Degrees => x * (180.0 / std.math.pi),
        .Exp => @exp(x),
        .Exp2 => @exp2(x),
        .Log => {
            if (x <= 0.0) return error.InvalidArgument;
            return @log(x);
        },
        .Log2 => {
            if (x <= 0.0) return error.InvalidArgument;
            return @log2(x);
        },
        .QuantizeToF16 => {
            const h: f16 = @floatCast(x);
            return f64(h);
        },
        else => return error.UnsupportedOp,
    };
    if (!std.math.isFinite(res)) {
        return error.NotFinite;
    }
    return res;
}

/// WGSL `round`: rounds to nearest integer, ties to even.
pub fn roundHalfToEven(x: f64): f64 {
    const fl = @floor(x);
    const diff = x - fl;
    if (diff < 0.5) {
        return fl;
    }
    if (diff > 0.5) {
        return fl + 1.0;
    }
    // Exactly halfway: choose the even integer
    const half = fl * 0.5;
    if (half == @floor(half)) {
        return fl;
    }
    return fl + 1.0;
}

/// Evaluates a scalar `f64` binary math function for constant folding.
pub fn evalBinaryFloatMath(fun: MathFunction, x: f64, y: f64): ConstMathErr!f64 {
    const res: f64 = switch (fun) {
        .Min => @min(x, y),
        .Max => @max(x, y),
        .Step => if (y < x) 0.0 else 1.0,
        .Atan2 => std.math.atan2(x, y),
        .Pow => {
            if (x < 0.0 && @trunc(y) != y) return error.InvalidArgument;
            return std.math.pow(f64, x, y);
        },
        .Distance => @abs(x - y),
        else => return error.UnsupportedOp,
    };
    if (!std.math.isFinite(res)) {
        return error.NotFinite;
    }
    return res;
}

/// Evaluates a scalar `f64` ternary math function for constant folding.
pub fn evalTernaryFloatMath(fun: MathFunction, a: f64, b: f64, c: f64): ConstMathErr!f64 {
    const res: f64 = switch (fun) {
        .Clamp => {
            if (b > c) return error.InvalidArgument;
            return std.math.clamp(a, b, c);
        },
        .Fma => @mulAdd(f64, a, b, c),
        .Mix => a * (1.0 - c) + b * c,
        .SmoothStep => {
            if (a == b) return error.InvalidArgument;
            const t = std.math.clamp((c - a) / (b - a), 0.0, 1.0);
            return t * t * (3.0 - 2.0 * t);
        },
        else => return error.UnsupportedOp,
    };
    if (!std.math.isFinite(res)) {
        return error.NotFinite;
    }
    return res;
}

/// Evaluates WGSL `frexp(x)` into `{ fract, exp }` where `x == fract * 2^exp`.
pub struct FrexpEvalResult {
    fract: f64,
    exp: i32,
}

pub fn evalFrexp(x: f64): FrexpEvalResult {
    if (x == 0.0) {
        return FrexpEvalResult{ fract: x, exp: 0 };
    }
    const r = std.math.frexp(x);
    return FrexpEvalResult{
        fract: r.significand,
        exp: r.exponent,
    };
}

/// Evaluates WGSL `modf(x)` into `{ fract, whole }` where `x == whole + fract`.
pub struct ModfEvalResult {
    fract: f64,
    whole: f64,
}

pub fn evalModf(x: f64): ModfEvalResult {
    const whole = @trunc(x);
    return ModfEvalResult{
        fract: x - whole,
        whole: whole,
    };
}

/// Evaluates WGSL `ldexp(e1, e2) = e1 * 2^e2`.
pub fn evalLdexp(mantissa: f64, exponent: i32): ConstMathErr!f64 {
    const res = std.math.ldexp(mantissa, exponent);
    if (!std.math.isFinite(res)) {
        return error.NotFinite;
    }
    return res;
}

/// Evaluates WGSL `firstLeadingBit` for signed `i32`.
pub fn firstLeadingBitI32(x: i32): i32 {
    if (x == 0 || x == -1) {
        return -1;
    }
    const ux: u32 = @bitCast(x);
    const flipped = if (x < 0) ~ux else ux;
    return 31 - i32(@clz(flipped));
}

/// Evaluates WGSL `firstLeadingBit` for unsigned `u32`.
pub fn firstLeadingBitU32(x: u32): u32 {
    if (x == 0) {
        return 0xFFFFFFFF;
    }
    return 31 - u32(@clz(x));
}

/// Evaluates WGSL `firstTrailingBit` for unsigned `u32`.
pub fn firstTrailingBitU32(x: u32): u32 {
    if (x == 0) {
        return 0xFFFFFFFF;
    }
    return u32(@ctz(x));
}

/// Evaluates WGSL `firstTrailingBit` for signed `i32`.
pub fn firstTrailingBitI32(x: i32): i32 {
    if (x == 0) {
        return -1;
    }
    const ux: u32 = @bitCast(x);
    return i32(@ctz(ux));
}

/// Evaluates WGSL `extractBits(e, offset, count)` for unsigned `u32`.
pub fn extractBitsU32(e: u32, offset: u32, count: u32): u32 {
    const o = @min(offset, 32);
    const c = @min(count, 32 - o);
    if (c == 0) {
        return 0;
    }
    const shift_r: u5 = @intCast(o);
    const shifted = e >> shift_r;
    if (c >= 32) {
        return shifted;
    }
    const mask: u32 = (u32(1) << @intCast(c)) - 1;
    return shifted & mask;
}

/// Evaluates WGSL `extractBits(e, offset, count)` for signed `i32` (sign-extended).
pub fn extractBitsI32(e: i32, offset: u32, count: u32): i32 {
    const o = @min(offset, 32);
    const c = @min(count, 32 - o);
    if (c == 0) {
        return 0;
    }
    const ux: u32 = @bitCast(e);
    const left_shift: u5 = @intCast(32 - (o + c));
    const right_shift: u5 = @intCast(32 - c);
    const shifted_left: i32 = @bitCast(ux << left_shift);
    return shifted_left >> right_shift;
}

/// Evaluates WGSL `insertBits(e, newbits, offset, count)` for `u32`.
pub fn insertBitsU32(e: u32, newbits: u32, offset: u32, count: u32): u32 {
    const o = @min(offset, 32);
    const c = @min(count, 32 - o);
    if (c == 0) {
        return e;
    }
    if (c >= 32) {
        return newbits;
    }
    const low_mask: u32 = (u32(1) << @intCast(c)) - 1;
    const shift: u5 = @intCast(o);
    const field_mask = low_mask << shift;
    return (e & ~field_mask) | ((newbits & low_mask) << shift);
}

/// Evaluates WGSL `pack4x8snorm(v: vec4<f32>) -> u32`.
pub fn pack4x8snorm(v: [4]f32): u32 {
    let out: u32 = 0;
    let i: usize = 0;
    while (i < 4) {
        const clamped = std.math.clamp(v[i], -1.0, 1.0);
        const scaled = @round(clamped * 127.0);
        const iv: i8 = @intFromFloat(scaled);
        const bv: u8 = @bitCast(iv);
        out |= u32(bv) << @intCast(i * 8);
        i += 1;
    }
    return out;
}

/// Evaluates WGSL `pack4x8unorm(v: vec4<f32>) -> u32`.
pub fn pack4x8unorm(v: [4]f32): u32 {
    let out: u32 = 0;
    let i: usize = 0;
    while (i < 4) {
        const clamped = std.math.clamp(v[i], 0.0, 1.0);
        const scaled = @round(clamped * 255.0);
        const bv: u8 = @intFromFloat(scaled);
        out |= u32(bv) << @intCast(i * 8);
        i += 1;
    }
    return out;
}

/// Evaluates WGSL `pack2x16snorm(v: vec2<f32>) -> u32`.
pub fn pack2x16snorm(v: [2]f32): u32 {
    let out: u32 = 0;
    let i: usize = 0;
    while (i < 2) {
        const clamped = std.math.clamp(v[i], -1.0, 1.0);
        const scaled = @round(clamped * 32767.0);
        const iv: i16 = @intFromFloat(scaled);
        const uv: u16 = @bitCast(iv);
        out |= u32(uv) << @intCast(i * 16);
        i += 1;
    }
    return out;
}

/// Evaluates WGSL `pack2x16unorm(v: vec2<f32>) -> u32`.
pub fn pack2x16unorm(v: [2]f32): u32 {
    let out: u32 = 0;
    let i: usize = 0;
    while (i < 2) {
        const clamped = std.math.clamp(v[i], 0.0, 1.0);
        const scaled = @round(clamped * 65535.0);
        const uv: u16 = @intFromFloat(scaled);
        out |= u32(uv) << @intCast(i * 16);
        i += 1;
    }
    return out;
}

/// Evaluates WGSL `pack2x16float(v: vec2<f32>) -> u32`.
pub fn pack2x16float(v: [2]f32): u32 {
    const h0: f16 = @floatCast(v[0]);
    const h1: f16 = @floatCast(v[1]);
    const b0: u16 = @bitCast(h0);
    const b1: u16 = @bitCast(h1);
    return u32(b0) | (u32(b1) << 16);
}

/// Evaluates WGSL `unpack4x8snorm(e: u32) -> vec4<f32>`.
pub fn unpack4x8snorm(e: u32): [4]f32 {
    let out: [4]f32 = [0.0, 0.0, 0.0, 0.0];
    let i: usize = 0;
    while (i < 4) {
        const bv: u8 = @truncate(e >> @intCast(i * 8));
        const iv: i8 = @bitCast(bv);
        out[i] = @max(f32(iv) / 127.0, -1.0);
        i += 1;
    }
    return out;
}

/// Evaluates WGSL `unpack4x8unorm(e: u32) -> vec4<f32>`.
pub fn unpack4x8unorm(e: u32): [4]f32 {
    let out: [4]f32 = [0.0, 0.0, 0.0, 0.0];
    let i: usize = 0;
    while (i < 4) {
        const bv: u8 = @truncate(e >> @intCast(i * 8));
        out[i] = f32(bv) / 255.0;
        i += 1;
    }
    return out;
}

/// Evaluates WGSL `unpack2x16snorm(e: u32) -> vec2<f32>`.
pub fn unpack2x16snorm(e: u32): [2]f32 {
    const lo: i16 = @bitCast(u16(@truncate(e)));
    const hi: i16 = @bitCast(u16(@truncate(e >> 16)));
    return [@max(f32(lo) / 32767.0, -1.0), @max(f32(hi) / 32767.0, -1.0)];
}

/// Evaluates WGSL `unpack2x16unorm(e: u32) -> vec2<f32>`.
pub fn unpack2x16unorm(e: u32): [2]f32 {
    const lo: u16 = @truncate(e);
    const hi: u16 = @truncate(e >> 16);
    return [f32(lo) / 65535.0, f32(hi) / 65535.0];
}

/// Evaluates WGSL `unpack2x16float(e: u32) -> vec2<f32>`.
pub fn unpack2x16float(e: u32): [2]f32 {
    const h0: f16 = @bitCast(u16(@truncate(e)));
    const h1: f16 = @bitCast(u16(@truncate(e >> 16)));
    return [f32(h0), f32(h1)];
}

/// Evaluates WGSL `dot4I8Packed(a, b) -> i32`.
pub fn dot4I8Packed(a: u32, b: u32): i32 {
    let sum: i32 = 0;
    let i: usize = 0;
    while (i < 4) {
        const ba: u8 = @truncate(a >> @intCast(i * 8));
        const bb: u8 = @truncate(b >> @intCast(i * 8));
        const ia: i8 = @bitCast(ba);
        const ib: i8 = @bitCast(bb);
        sum += i32(ia) * i32(ib);
        i += 1;
    }
    return sum;
}

/// Evaluates WGSL `dot4U8Packed(a, b) -> u32`.
pub fn dot4U8Packed(a: u32, b: u32): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < 4) {
        const ba: u8 = @truncate(a >> @intCast(i * 8));
        const bb: u8 = @truncate(b >> @intCast(i * 8));
        sum += u32(ba) * u32(bb);
        i += 1;
    }
    return sum;
}

/// Evaluates 3D cross product for `vec3<f64>`.
pub fn evalCrossVec3(a: [3]f64, b: [3]f64): [3]f64 {
    return [
        a[1] * b[2] - a[2] * b[1],
        a[2] * b[0] - a[0] * b[2],
        a[0] * b[1] - a[1] * b[0],
    ];
}

/// Evaluates dot product of two vectors of length `len <= 4`.
pub fn evalDotVec(a: [4]f64, b: [4]f64, len: usize): f64 {
    let sum: f64 = 0.0;
    let i: usize = 0;
    while (i < len && i < 4) {
        sum += a[i] * b[i];
        i += 1;
    }
    return sum;
}

/// Evaluates Euclidean length of a vector of length `len <= 4`.
pub fn evalLengthVec(a: [4]f64, len: usize): f64 {
    return @sqrt(evalDotVec(a, a, len));
}

/// Evaluates normalization of a vector of length `len <= 4`.
pub fn evalNormalizeVec(a: [4]f64, len: usize): ConstMathErr![4]f64 {
    const mag = evalLengthVec(a, len);
    if (mag == 0.0 || !std.math.isFinite(mag)) {
        return error.DivisionByZero;
    }
    let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
    let i: usize = 0;
    while (i < len && i < 4) {
        out[i] = a[i] / mag;
        i += 1;
    }
    return out;
}

/// Evaluates determinant of a 2x2 column-major matrix `[col0, col1]`.
pub fn evalDeterminant2x2(m: [2][2]f64): f64 {
    return m[0][0] * m[1][1] - m[1][0] * m[0][1];
}

/// Evaluates determinant of a 3x3 column-major matrix `[col0, col1, col2]`.
pub fn evalDeterminant3x3(m: [3][3]f64): f64 {
    const a = m[0][0] * (m[1][1] * m[2][2] - m[2][1] * m[1][2]);
    const b = m[1][0] * (m[0][1] * m[2][2] - m[2][1] * m[0][2]);
    const c = m[2][0] * (m[0][1] * m[1][2] - m[1][1] * m[0][2]);
    return a - b + c;
}

/// Evaluates determinant of a 4x4 column-major matrix `[col0..col3]`.
pub fn evalDeterminant4x4(m: [4][4]f64): f64 {
    const s0 = m[0][0] * m[1][1] - m[1][0] * m[0][1];
    const s1 = m[0][0] * m[1][2] - m[1][0] * m[0][2];
    const s2 = m[0][0] * m[1][3] - m[1][0] * m[0][3];
    const s3 = m[0][1] * m[1][2] - m[1][1] * m[0][2];
    const s4 = m[0][1] * m[1][3] - m[1][1] * m[0][3];
    const s5 = m[0][2] * m[1][3] - m[1][2] * m[0][3];

    const c5 = m[2][2] * m[3][3] - m[3][2] * m[2][3];
    const c4 = m[2][1] * m[3][3] - m[3][1] * m[2][3];
    const c3 = m[2][1] * m[3][2] - m[3][1] * m[2][2];
    const c2 = m[2][0] * m[3][3] - m[3][0] * m[2][3];
    const c1 = m[2][0] * m[3][2] - m[3][0] * m[2][2];
    const c0 = m[2][0] * m[3][1] - m[3][0] * m[2][1];

    return s0 * c5 - s1 * c4 + s2 * c3 + s3 * c2 - s4 * c1 + s5 * c0;
}

/// Evaluates WGSL `reflect(e1, e2) = e1 - 2 * dot(e2, e1) * e2`.
pub fn evalReflectVec(e1: [4]f64, e2: [4]f64, len: usize): [4]f64 {
    const d = 2.0 * evalDotVec(e2, e1, len);
    let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
    let i: usize = 0;
    while (i < len && i < 4) {
        out[i] = e1[i] - d * e2[i];
        i += 1;
    }
    return out;
}

/// Evaluates WGSL `refract(e1, e2, eta)`.
pub fn evalRefractVec(e1: [4]f64, e2: [4]f64, eta: f64, len: usize): [4]f64 {
    const n_dot_i = evalDotVec(e2, e1, len);
    const k = 1.0 - eta * eta * (1.0 - n_dot_i * n_dot_i);
    if (k < 0.0) {
        return [0.0, 0.0, 0.0, 0.0];
    }
    const factor = eta * n_dot_i + @sqrt(k);
    let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
    let i: usize = 0;
    while (i < len && i < 4) {
        out[i] = eta * e1[i] - factor * e2[i];
        i += 1;
    }
    return out;
}

/// Evaluates WGSL `faceForward(e1, e2, e3) = if dot(e3, e2) < 0 { e1 } else { -e1 }`.
pub fn evalFaceForwardVec(e1: [4]f64, e2: [4]f64, e3: [4]f64, len: usize): [4]f64 {
    const d = evalDotVec(e3, e2, len);
    let out: [4]f64 = [0.0, 0.0, 0.0, 0.0];
    let i: usize = 0;
    while (i < len && i < 4) {
        out[i] = if (d < 0.0) e1[i] else -e1[i];
        i += 1;
    }
    return out;
}
