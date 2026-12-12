// Memory layout computation (alignment, size, stride) per WGSL §4.3.7.
// Ported from `naga-31.0.1/src/proc/layouter.rs`.

const std = @import("std");
import { Handle, UniqueArena, HandleVec } from "./arena.cp";
import {
    Type,
    TypeInner,
    Scalar,
    VectorSize,
    CooperativeSize,
    ArraySize,
    Bytes,
} from "./ir_types.cp";

/// Maximum allowed byte size for any single type (2^31 - 1).
pub const MAX_TYPE_SIZE: u32 = 0x7FFF_FFFF;

/// Rounds `offset` up to the next multiple of `alignment` (must be power of 2).
pub fn roundUp(alignment: u32, offset: u32): u32 {
    if (alignment <= 1) {
        return offset;
    }
    const mask = alignment - 1;
    return (offset + mask) & ~mask;
}

/// A power-of-two byte alignment (`>= 1`).
/// Mirrors `naga::proc::Alignment`.
pub struct Alignment {
    value: u32,

    pub const ONE: Alignment = Alignment{ value: 1 };
    pub const TWO: Alignment = Alignment{ value: 2 };
    pub const FOUR: Alignment = Alignment{ value: 4 };
    pub const EIGHT: Alignment = Alignment{ value: 8 };
    pub const SIXTEEN: Alignment = Alignment{ value: 16 };
    pub const MIN_UNIFORM: Alignment = Alignment{ value: 16 };

    static fn new(n: u32): Alignment? {
        if (n > 0 && (n & (n - 1)) == 0) {
            return Alignment{ value: n };
        }
        return null;
    }

    static fn fromWidth(width: Bytes): Alignment {
        return Alignment.new(u32(width)) ?? Alignment.ONE;
    }

    static fn fromVectorSize(size: VectorSize): Alignment {
        return switch (size) {
            .Bi => Alignment.TWO,
            .Tri => Alignment.FOUR,
            .Quad => Alignment.FOUR,
        };
    }

    static fn fromCooperativeSize(size: CooperativeSize): Alignment {
        return Alignment{ value: size.asU32() };
    }

    fn get(): u32 {
        return _.value;
    }

    fn isAligned(n: u32): bool {
        return (n & (_.value - 1)) == 0;
    }

    fn roundUp(n: u32): u32 {
        const mask = _.value - 1;
        return (n + mask) & ~mask;
    }

    fn mulU32(rhs: u32): u32 {
        return _.value * rhs;
    }

    fn mul(rhs: Alignment): Alignment {
        return Alignment{ value: _.value * rhs.value };
    }

    fn max(other: Alignment): Alignment {
        return if (_.value >= other.value) _ else other;
    }

    fn eql(other: Alignment): bool {
        return _.value == other.value;
    }
}

/// Byte size and alignment for a Naga IR type.
/// Mirrors `naga::proc::TypeLayout`.
pub struct TypeLayout {
    size: u32,
    alignment: Alignment,

    static fn new(size: u32, alignment: Alignment): TypeLayout {
        return TypeLayout{ size: size, alignment: alignment };
    }

    /// Stride when this type is the element of an array.
    fn toStride(): u32 {
        return _.alignment.roundUp(_.size);
    }

    fn eql(other: TypeLayout): bool {
        return _.size == other.size && _.alignment.eql(other.alignment);
    }
}

/// Detailed cause of a `LayoutError`.
/// Mirrors `naga::proc::LayoutErrorInner`.
pub enum LayoutErrorInner {
    InvalidArrayElementType: Handle(Type),
    InvalidStructMemberType: {
        member_index: u32,
        ty: Handle(Type),
    },
    NonPowerOfTwoWidth,
    TooLarge,
}

/// Error produced by `Layouter.update`.
/// Mirrors `naga::proc::LayoutError`.
pub struct LayoutError {
    ty: Handle(Type),
    inner: LayoutErrorInner,
}

/// Error set for `Layouter.update`.
pub err LayouterErr {
    InvalidArrayElementType,
    InvalidStructMemberType,
    NonPowerOfTwoWidth,
    TooLarge,
    OutOfMemory,
}

/// Computes and caches `TypeLayout` for every `Type` in a `UniqueArena(Type)`.
/// Mirrors `naga::proc::Layouter`.
pub struct Layouter {
    layouts: HandleVec(Type, TypeLayout) = HandleVec(Type, TypeLayout).init(),
    last_error: LayoutError? = null,

    static fn init(): Layouter {
        return Layouter{
            layouts: HandleVec(Type, TypeLayout).init(),
            last_error: null,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.layouts.deinit(allocator);
    }

    fn clear(*_) {
        _.layouts.clear();
        _.last_error = null;
    }

    fn len(): usize {
        return _.layouts.len();
    }

    fn get(handle: Handle(Type)): TypeLayout {
        return _.layouts.get(handle);
    }

    fn tryGet(handle: Handle(Type)): TypeLayout? {
        if (ptr := _.layouts.tryGet(handle)) {
            return ptr.*;
        }
        return null;
    }

    /// Updates layouts for all newly added types in `types`.
    fn update(*_, allocator: std.mem.Allocator, types: *const UniqueArena(Type)): void! {
        let idx: usize = _.layouts.len();
        const total = types.len();
        while (idx < total) {
            const handle = Handle(Type).fromUsize(idx);
            const ty = types.get(handle);
            const layout = try _.computeLayout(handle, ty.inner);
            try _.layouts.insert(allocator, handle, layout);
            idx += 1;
        }
    }

    fn computeLayout(*_, handle: Handle(Type), inner: TypeInner): TypeLayout! {
        return switch (inner) {
            .Scalar(s) => blk: {
                if (al := Alignment.new(u32(s.width))) {
                    break :blk TypeLayout.new(u32(s.width), al);
                }
                _.last_error = LayoutError{ ty: handle, inner: .NonPowerOfTwoWidth };
                return error.NonPowerOfTwoWidth;
            },
            .Atomic(s) => blk: {
                if (al := Alignment.new(u32(s.width))) {
                    break :blk TypeLayout.new(u32(s.width), al);
                }
                _.last_error = LayoutError{ ty: handle, inner: .NonPowerOfTwoWidth };
                return error.NonPowerOfTwoWidth;
            },
            .Vector { size: vs, scalar: s } => blk: {
                if (scalar_align := Alignment.new(u32(s.width))) {
                    const vec_align = Alignment.fromVectorSize(vs).mul(scalar_align);
                    const byte_size: u32 = vs.asU32() * u32(s.width);
                    break :blk TypeLayout.new(byte_size, vec_align);
                }
                _.last_error = LayoutError{ ty: handle, inner: .NonPowerOfTwoWidth };
                return error.NonPowerOfTwoWidth;
            },
            .Matrix { columns, rows, scalar: s } => blk: {
                if (scalar_align := Alignment.new(u32(s.width))) {
                    const col_align = Alignment.fromVectorSize(rows).mul(scalar_align);
                    const col_stride = col_align.get();
                    const total_size: u64 = u64(columns.asU32()) * u64(col_stride);
                    if (total_size > MAX_TYPE_SIZE) {
                        _.last_error = LayoutError{ ty: handle, inner: .TooLarge };
                        return error.TooLarge;
                    }
                    break :blk TypeLayout.new(u32(total_size), col_align);
                }
                _.last_error = LayoutError{ ty: handle, inner: .NonPowerOfTwoWidth };
                return error.NonPowerOfTwoWidth;
            },
            .CooperativeMatrix { columns, rows, scalar: s } => blk: {
                if (scalar_align := Alignment.new(u32(s.width))) {
                    const al = Alignment.fromCooperativeSize(rows).mul(scalar_align);
                    const sz: u32 = columns.asU32() * rows.asU32() * u32(s.width);
                    break :blk TypeLayout.new(sz, al);
                }
                _.last_error = LayoutError{ ty: handle, inner: .NonPowerOfTwoWidth };
                return error.NonPowerOfTwoWidth;
            },
            .Pointer | .ValuePointer => TypeLayout.new(4, Alignment.FOUR),
            .Array { base, size: arr_sz, stride } => blk: {
                if (base.index() >= _.layouts.len()) {
                    _.last_error = LayoutError{ ty: handle, inner: .InvalidArrayElementType(base) };
                    return error.InvalidArrayElementType;
                }
                const base_layout = _.layouts.get(base);
                const elem_stride = if (stride > 0) stride else base_layout.toStride();
                const count: u64 = switch (arr_sz) {
                    .Constant(n) => u64(n),
                    .Pending | .Dynamic => 1,
                };
                const total_size: u64 = count * u64(elem_stride);
                if (total_size > MAX_TYPE_SIZE) {
                    _.last_error = LayoutError{ ty: handle, inner: .TooLarge };
                    return error.TooLarge;
                }
                break :blk TypeLayout.new(u32(total_size), base_layout.alignment);
            },
            .Struct { members, span } => blk: {
                let max_align = Alignment.ONE;
                let total_end: u64 = 0;
                let i: usize = 0;
                while (i < members.len) {
                    const m = members[i];
                    if (m.ty.index() >= _.layouts.len()) {
                        _.last_error = LayoutError{
                            ty: handle,
                            inner: .InvalidStructMemberType { member_index: u32(i), ty: m.ty },
                        };
                        return error.InvalidStructMemberType;
                    }
                    const ml = _.layouts.get(m.ty);
                    max_align = max_align.max(ml.alignment);
                    const member_end: u64 = u64(m.offset) + u64(ml.size);
                    if (member_end > total_end) {
                        total_end = member_end;
                    }
                    i += 1;
                }
                const raw_size: u64 = if (u64(span) > total_end) u64(span) else total_end;
                if (raw_size > MAX_TYPE_SIZE) {
                    _.last_error = LayoutError{ ty: handle, inner: .TooLarge };
                    return error.TooLarge;
                }
                const final_size = max_align.roundUp(u32(raw_size));
                if (final_size > MAX_TYPE_SIZE) {
                    _.last_error = LayoutError{ ty: handle, inner: .TooLarge };
                    return error.TooLarge;
                }
                break :blk TypeLayout.new(final_size, max_align);
            },
            .Image | .Sampler | .AccelerationStructure | .RayQuery | .HitObject | .BindingArray => TypeLayout.new(0, Alignment.ONE),
        };
    }
}
