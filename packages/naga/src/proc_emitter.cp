// Expression emitter, bounds check policies, indexable length queries, and terminator utilities.
// Ported from `naga-31.0.1/src/proc/{emitter,index,terminator,mod}.rs`.

const std = @import("std");
import { Span } from "./span.cp";
import { Handle, Range, Arena, UniqueArena } from "./arena.cp";
import { Type, TypeInner, ArraySize, VectorSize } from "./ir_types.cp";
import { Expression, Override } from "./ir_expr.cp";
import { Block, Statement, Module } from "./ir_stmt.cp";

/// Tracks a pending range of expressions to be emitted as a `Statement.Emit`.
/// Mirrors `naga::proc::Emitter`.
pub struct Emitter {
    start_len: usize? = null,

    static fn init(): Emitter {
        return Emitter{ start_len: null };
    }

    /// Starts recording expressions at the current end of `arena`.
    fn start(*_, arena: *const Arena(Expression)) {
        _.start_len = arena.len();
    }

    /// Finishes the current range and returns a `Statement.Emit` if any expressions were appended.
    fn finish(*_, arena: *const Arena(Expression)): Statement? {
        const start_len = _.start_len ?? return null;
        _.start_len = null;
        if (start_len == arena.len()) {
            return null;
        }
        return .Emit(arena.rangeFrom(start_len));
    }

    /// Returns true if the emitter is currently active.
    fn isRunning(): bool {
        return _.start_len != null;
    }

    /// Convenience helper: finishes the pending range and pushes `Statement.Emit` into `block`.
    fn finishInto(
        *_,
        allocator: std.mem.Allocator,
        arena: *const Arena(Expression),
        block: *Block,
        span: Span,
    ): void! {
        if (stmt := _.finish(arena)) {
            try block.push(allocator, stmt, span);
        }
    }
}

/// Strategy for handling out-of-bounds memory/index accesses in generated shaders.
/// Mirrors `naga::proc::BoundsCheckPolicy`.
pub enum BoundsCheckPolicy: u8 {
    /// Replace out-of-bounds indices with the nearest in-bounds index (clamp).
    Restrict = 0,
    /// Out-of-bounds reads return zero; out-of-bounds writes are skipped.
    ReadZeroSkipWrite = 1,
    /// Emit no bounds checks (rely on hardware or caller guarantees).
    Unchecked = 2,
}

/// Per-operation bounds checking policy configuration for backends.
/// Mirrors `naga::proc::BoundsCheckPolicies`.
pub struct BoundsCheckPolicies {
    /// How to check indices into arrays, vectors, and matrices.
    index: BoundsCheckPolicy = .Unchecked,
    /// How to check loads/stores through pointers into buffers.
    buffer: BoundsCheckPolicy = .Unchecked,
    /// How to check coordinates for `ImageLoad`.
    image_load: BoundsCheckPolicy = .Unchecked,
    /// How to check indices into binding arrays.
    binding_array: BoundsCheckPolicy = .Unchecked,

    pub const UNCHECKED: BoundsCheckPolicies = BoundsCheckPolicies{
        index: .Unchecked,
        buffer: .Unchecked,
        image_load: .Unchecked,
        binding_array: .Unchecked,
    };

    pub const RESTRICT: BoundsCheckPolicies = BoundsCheckPolicies{
        index: .Restrict,
        buffer: .Restrict,
        image_load: .Restrict,
        binding_array: .Restrict,
    };

    pub const READ_ZERO_SKIP_WRITE: BoundsCheckPolicies = BoundsCheckPolicies{
        index: .ReadZeroSkipWrite,
        buffer: .ReadZeroSkipWrite,
        image_load: .ReadZeroSkipWrite,
        binding_array: .ReadZeroSkipWrite,
    };

    fn contains(policy: BoundsCheckPolicy): bool {
        return _.index == policy ||
            _.buffer == policy ||
            _.image_load == policy ||
            _.binding_array == policy;
    }

    fn eql(other: BoundsCheckPolicies): bool {
        return _.index == other.index &&
            _.buffer == other.buffer &&
            _.image_load == other.image_load &&
            _.binding_array == other.binding_array;
    }
}

/// The length of an indexable type (`Vector`, `Matrix`, `Array`, `BindingArray`).
/// Mirrors `naga::proc::IndexableLength`.
pub enum IndexableLength {
    /// Known statically at compile time.
    Known: u32,
    /// Known only at runtime (dynamic array or pending override).
    Dynamic,

    fn known(): u32? {
        return switch (_) {
            .Known(n) => n,
            .Dynamic => null,
        };
    }

    fn eql(other: IndexableLength): bool {
        return std.meta.eql(_, other);
    }
}

/// Error returned when querying the length of a non-indexable or unresolved type.
/// Mirrors `naga::proc::IndexableLengthError`.
pub enum IndexableLengthError: u8 {
    /// The type is not a vector, matrix, array, or binding array.
    TypeNotIndexable = 0,
    /// The array length is an unresolved pipeline override.
    Pending = 1,
    /// The array length is dynamically sized, but a static length was required.
    Dynamic = 2,
}

/// Returns the `IndexableLength` of `inner` (dereferencing pointers if needed).
pub fn indexableLength(
    inner: TypeInner,
    types: *const UniqueArena(Type),
): IndexableLength? {
    return switch (inner) {
        .Vector { size } => .Known(size.asU32()),
        .Matrix { columns } => .Known(columns.asU32()),
        .Array { size } => switch (size) {
            .Constant(n) => .Known(n),
            .Pending | .Dynamic => .Dynamic,
        },
        .BindingArray { size } => switch (size) {
            .Constant(n) => .Known(n),
            .Pending | .Dynamic => .Dynamic,
        },
        .Pointer { base } => indexableLength(types.get(base).inner, types),
        .ValuePointer { size } => if (vs := size) .Known(vs.asU32()) else null,
        else => null,
    };
}

/// Returns the statically known length of `inner`, or an `IndexableLengthError`.
pub fn indexableLengthKnown(
    inner: TypeInner,
    types: *const UniqueArena(Type),
): u32? {
    const len = indexableLength(inner, types) ?? return null;
    return len.known();
}

/// Ensures every non-empty `Block` that can fall through in a void function or switch case
/// has an explicit terminator when required by backends (e.g., SPIR-V).
/// Mirrors `naga::proc::ensure_block_returns`.
pub fn ensureBlockReturns(allocator: std.mem.Allocator, block: *Block): void! {
    if (block.len() == 0) {
        try block.push(allocator, .Return { value: null }, Span.UNDEFINED);
        return;
    }
    const last = block.body.items[block.body.items.len - 1];
    switch (last) {
        .Block => {
            try ensureBlockReturns(allocator, &block.body.items[block.body.items.len - 1].Block);
        },
        .Return | .Kill | .Break | .Continue => {},
        else => {
            try block.push(allocator, .Return { value: null }, Span.UNDEFINED);
        },
    }
}

/// Returns true if a `Module` contains any pipeline-overridable constants (`Override`).
/// Mirrors `naga::proc::overridable`.
pub fn overridable(module: *const Module): bool {
    return module.overrides.len() > 0;
}

/// Returns true if two `TypeInner` values are equivalent within `types`,
/// handling structs by handle identity and pointers/value-pointers equivalently.
/// Mirrors `naga::proc::compare_types`.
pub fn compareTypes(
    a: TypeInner,
    b: TypeInner,
    types: *const UniqueArena(Type),
): bool {
    return switch (a) {
        .Struct => switch (b) {
            .Struct => a.eql(b),
            else => false,
        },
        else => a.nonStructEquivalent(b, types),
    };
}
