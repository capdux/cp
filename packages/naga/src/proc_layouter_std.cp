// Source: crates.io/naga@31.0.1 (https://github.com/gfx-rs/wgpu, MIT OR Apache-2.0)
// Memory layout calculator: WGSL/std140/std430 alignment & size rules for scalars, vectors,
// matrices, arrays, atomics, and structs, plus buffer-layout compatibility validation.
// Ported from `src/proc/layouter.rs` and `src/valid/type.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import {
    Scalar,
    ScalarKind,
    VectorSize,
    AddressSpace,
} from "./ir_types.cp";

// ---------------------------------------------------------------------------
// Alignment & TypeLayout Primitives (`src/proc/layouter.rs`)
// ---------------------------------------------------------------------------

pub struct LayoutAlignment {
    pub bytes: u32,

    pub static fn one() -> LayoutAlignment { return LayoutAlignment{ bytes: 1 }; }
    pub static fn two() -> LayoutAlignment { return LayoutAlignment{ bytes: 2 }; }
    pub static fn four() -> LayoutAlignment { return LayoutAlignment{ bytes: 4 }; }
    pub static fn eight() -> LayoutAlignment { return LayoutAlignment{ bytes: 8 }; }
    pub static fn sixteen() -> LayoutAlignment { return LayoutAlignment{ bytes: 16 }; }

    pub static fn fromPowerOfTwo(n: u32) -> LayoutAlignment? {
        if (n == 0 or (n & (n - 1)) != 0) return null;
        return LayoutAlignment{ bytes: n };
    }

    pub fn roundUp(value: u32) -> u32 {
        const mask = _.bytes - 1;
        return (value + mask) & ~mask;
    }

    pub fn isAligned(offset: u32) -> bool {
        return (offset & (_.bytes - 1)) == 0;
    }

    pub fn max(other: LayoutAlignment) -> LayoutAlignment {
        return LayoutAlignment{ bytes: if (_.bytes >= other.bytes) _.bytes else other.bytes };
    }
}

pub struct ComputedTypeLayout {
    pub size: u32,
    pub alignment: LayoutAlignment,
    pub is_sized: bool,

    pub static fn sized(size: u32, align_bytes: u32) -> ComputedTypeLayout {
        return ComputedTypeLayout{
            size: size,
            alignment: LayoutAlignment{ bytes: align_bytes },
            is_sized: true,
        };
    }

    pub static fn unsized(min_size: u32, align_bytes: u32) -> ComputedTypeLayout {
        return ComputedTypeLayout{
            size: min_size,
            alignment: LayoutAlignment{ bytes: align_bytes },
            is_sized: false,
        };
    }

    pub fn paddedSize() -> u32 {
        return _.alignment.roundUp(_.size);
    }

    pub fn arrayStride() -> u32 {
        return _.alignment.roundUp(_.size);
    }
}

// ---------------------------------------------------------------------------
// WGSL / std430 / std140 Layout Rules
// ---------------------------------------------------------------------------

pub enum LayoutStandard: u8 {
    Wgsl,
    Std140,
    Std430,
}

pub fn vectorCount(sz: VectorSize) -> u32 {
    return switch (sz) {
        .Bi => 2,
        .Tri => 3,
        .Quad => 4,
    };
}

/// Compute WGSL/std430/std140 layout for a scalar type.
pub fn layoutScalar(s: Scalar) -> ComputedTypeLayout {
    const w: u32 = if (s.kind == ScalarKind.Bool) 4 else @as(u32, s.width);
    return ComputedTypeLayout.sized(w, w);
}

/// Compute layout for a vector type (`vec2`, `vec3`, `vec4`).
/// Per WGSL/std140/std430, `vec3<T>` has size `3 * sizeof(T)` and alignment `4 * sizeof(T)`.
pub fn layoutVector(s: Scalar, sz: VectorSize) -> ComputedTypeLayout {
    const w: u32 = @as(u32, s.width);
    const n = vectorCount(sz);
    const align_n: u32 = if (n == 3) 4 else n;
    return ComputedTypeLayout.sized(n * w, align_n * w);
}

/// Compute layout for a column-major matrix `matCxR<T>`.
pub fn layoutMatrix(s: Scalar, cols: VectorSize, rows: VectorSize, std_mode: LayoutStandard) -> ComputedTypeLayout {
    const col_layout = layoutVector(s, rows);
    let col_align = col_layout.alignment;
    if (std_mode == LayoutStandard.Std140) {
        col_align = col_align.max(LayoutAlignment.sixteen());
    }
    const col_stride = col_align.roundUp(col_layout.size);
    return ComputedTypeLayout.sized(vectorCount(cols) * col_stride, col_align.bytes);
}

/// Compute layout for a fixed-size or runtime-sized array.
pub fn layoutArray(elem: ComputedTypeLayout, count: u32?, std_mode: LayoutStandard) -> ComputedTypeLayout {
    let eff_align = elem.alignment;
    if (std_mode == LayoutStandard.Std140) {
        eff_align = eff_align.max(LayoutAlignment.sixteen());
    }
    const stride = eff_align.roundUp(elem.size);
    if (n := count) {
        return ComputedTypeLayout.sized(n * stride, eff_align.bytes);
    }
    return ComputedTypeLayout.unsized(stride, eff_align.bytes);
}

/// Compute layout for an atomic scalar (`atomic<i32>`, `atomic<u32>`, `atomic<i64>`, `atomic<u64>`).
pub fn layoutAtomic(s: Scalar) -> ComputedTypeLayout {
    const w: u32 = @as(u32, s.width);
    return ComputedTypeLayout.sized(w, w);
}

// ---------------------------------------------------------------------------
// Struct Field Layout & Padding Planner
// ---------------------------------------------------------------------------

pub struct StructFieldLayoutInput {
    pub member_layout: ComputedTypeLayout,
    pub explicit_align: u32?,
    pub explicit_size: u32?,
}

pub struct ComputedMemberOffset {
    pub offset: u32,
    pub size: u32,
    pub alignment: u32,
    pub padding_before: u32,
}

pub struct ComputedStructLayout {
    pub total_size: u32,
    pub alignment: LayoutAlignment,
    pub is_sized: bool,
    pub trailing_padding: u32,
    pub members: ManagedVec<ComputedMemberOffset>,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.members.deinit();
    }
}

/// Compute member offsets, inter-field padding, and trailing struct padding per `std_mode`.
pub fn computeStructLayout(
    allocator: std.mem.Allocator,
    fields: []const StructFieldLayoutInput,
    std_mode: LayoutStandard,
) -> ComputedStructLayout! {
    let out = ComputedStructLayout{
        total_size: 0,
        alignment: LayoutAlignment.one(),
        is_sized: true,
        trailing_padding: 0,
        members: ManagedVec<ComputedMemberOffset>.init(allocator),
    };
    errdefer out.deinit(allocator);

    let cursor: u32 = 0;
    for (f of fields) {
        let eff_align = f.member_layout.alignment;
        if (ea := f.explicit_align) {
            if (parsed := LayoutAlignment.fromPowerOfTwo(ea)) {
                eff_align = eff_align.max(parsed);
            }
        }
        const aligned_offset = eff_align.roundUp(cursor);
        const pad_before = aligned_offset - cursor;
        let eff_size = f.member_layout.size;
        if (es := f.explicit_size) {
            if (es > eff_size) eff_size = es;
        }
        try out.members.push(ComputedMemberOffset{
            offset: aligned_offset,
            size: eff_size,
            alignment: eff_align.bytes,
            padding_before: pad_before,
        });
        out.alignment = out.alignment.max(eff_align);
        if (!f.member_layout.is_sized) {
            out.is_sized = false;
        }
        cursor = aligned_offset + eff_size;
    }

    if (std_mode == LayoutStandard.Std140) {
        out.alignment = out.alignment.max(LayoutAlignment.sixteen());
    }
    const final_size = out.alignment.roundUp(cursor);
    out.trailing_padding = final_size - cursor;
    out.total_size = final_size;
    return out;
}

// ---------------------------------------------------------------------------
// Uniform & Storage Address-Space Layout Compatibility Checks (`valid/type.rs`)
// ---------------------------------------------------------------------------

pub enum LayoutCheckError: u8 {
    Ok,
    UnsizedNotAllowedInUniform,
    MisalignedMemberOffset,
    OverlappingMembers,
    UniformArrayStrideNotMultipleOf16,
    UniformStructMemberNotMultipleOf16,
    BoolNotHostShareable,
    AbstractTypeNotHostShareable,
    EmptyStructNotHostShareable,
}

/// Check whether a scalar type is host-shareable (valid in uniform/storage/immediate buffers).
pub fn isScalarHostShareable(s: Scalar) -> LayoutCheckError {
    return switch (s.kind) {
        .Bool => LayoutCheckError.BoolNotHostShareable,
        .AbstractInt, .AbstractFloat => LayoutCheckError.AbstractTypeNotHostShareable,
        .Sint, .Uint, .Float => LayoutCheckError.Ok,
    };
}

/// Validate that an array stride satisfies WGSL uniform address-space constraints
/// (must be a multiple of 16 bytes for `AddressSpace::Uniform`).
pub fn validateArrayStrideForSpace(stride: u32, elem_align: u32, space: AddressSpace) -> LayoutCheckError {
    if (elem_align == 0 or (stride % elem_align) != 0) {
        return LayoutCheckError.MisalignedMemberOffset;
    }
    if (space == .Uniform and (stride % 16) != 0) {
        return LayoutCheckError.UniformArrayStrideNotMultipleOf16;
    }
    return LayoutCheckError.Ok;
}

/// Validate that struct member offsets are strictly non-overlapping and properly aligned.
pub fn validateStructMemberOffsets(
    members: []const ComputedMemberOffset,
    space: AddressSpace,
) -> LayoutCheckError {
    if (members.len == 0) {
        return LayoutCheckError.EmptyStructNotHostShareable;
    }
    let min_next: u32 = 0;
    for (m of members) {
        if (m.offset < min_next) {
            return LayoutCheckError.OverlappingMembers;
        }
        if (m.alignment == 0 or (m.offset % m.alignment) != 0) {
            return LayoutCheckError.MisalignedMemberOffset;
        }
        min_next = m.offset + m.size;
    }
    * = space;
    return LayoutCheckError.Ok;
}

/// Compute the minimum binding size required for a buffer of layout `layout`.
pub fn requiredBindingSizeBytes(layout: ComputedTypeLayout) -> u64 {
    return @as(u64, layout.paddedSize());
}

/// Check whether a struct requires explicit padding fields when emitted to MSL/HLSL.
pub fn structNeedsExplicitPadding(layout: *const ComputedStructLayout) -> bool {
    if (layout.trailing_padding > 0) return true;
    for (m of layout.members.items) {
        if (m.padding_before > 0) return true;
    }
    return false;
}
