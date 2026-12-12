// SPIR-V image operations: sampling, gathering, loading, storing, querying, and image atomics,
// including coordinate composition, array layer packing, level/gradient/offset operands, and bounds checks.
// Ported from `naga-31.0.1/src/back/spv/image.rs`.

const std = @import("std");
import {
    Scalar,
    ScalarKind,
    VectorSize,
    ImageDimension,
    ImageClass,
} from "./ir_types.cp";
import {
    SampleLevel,
    ImageQuery,
    SwizzleComponent,
} from "./ir_expr.cp";
import {
    Word,
    ImageOperands,
    Scope,
    MemorySemantics,
    Op,
    GLSLstd450,
} from "./back_spv_defs.cp";
import {
    Instruction,
    SpvBlock,
    SpvFunction,
    BoundsCheckPolicy,
    SpvBackError,
} from "./back_spv_instruction.cp";
import {
    IdGenerator,
} from "./back_spv_helpers.cp";
import { Selection } from "./back_spv_selection.cp";

/// Common SPIR-V type and constant IDs used across image operations.
pub struct ImageTypeContext {
    bool_type_id: Word,
    u32_type_id: Word,
    i32_type_id: Word,
    f32_type_id: Word,
    vec2_u32_type_id: Word,
    vec3_u32_type_id: Word,
    vec4_u32_type_id: Word,
    vec2_i32_type_id: Word,
    vec3_i32_type_id: Word,
    vec4_i32_type_id: Word,
    vec2_f32_type_id: Word,
    vec3_f32_type_id: Word,
    vec4_f32_type_id: Word,
    zero_u32_id: Word,
    one_u32_id: Word,
    zero_i32_id: Word,
    zero_f32_id: Word,
    half_f32_id: Word,
    one_f32_id: Word,
    glsl_ext_id: Word,

    fn vecTypeFor(kind: ScalarKind, count: u32): Word {
        return switch (kind) {
            .Float => switch (count) {
                2 => _.vec2_f32_type_id,
                3 => _.vec3_f32_type_id,
                4 => _.vec4_f32_type_id,
                else => _.f32_type_id,
            },
            .Sint => switch (count) {
                2 => _.vec2_i32_type_id,
                3 => _.vec3_i32_type_id,
                4 => _.vec4_i32_type_id,
                else => _.i32_type_id,
            },
            .Uint => switch (count) {
                2 => _.vec2_u32_type_id,
                3 => _.vec3_u32_type_id,
                4 => _.vec4_u32_type_id,
                else => _.u32_type_id,
            },
            else => _.u32_type_id,
        };
    }
}

/// Returns the number of spatial coordinate components for `dim` (excluding array layer).
pub fn imageBaseCoordCount(dim: ImageDimension): u32 {
    return switch (dim) {
        .D1 => 1,
        .D2 => 2,
        .D3 | .Cube => 3,
    };
}

/// Returns the total coordinate components including array layer if `arrayed` is true.
pub fn imageFullCoordCount(dim: ImageDimension, arrayed: bool): u32 {
    return imageBaseCoordCount(dim) + (if (arrayed) u32(1) else u32(0));
}

/// Returns the number of size components returned by `OpImageQuerySize` / `OpImageQuerySizeLod`.
/// Note: `Cube` images return a 2-component size (width, height), plus 1 if arrayed.
pub fn imageQuerySizeCount(dim: ImageDimension, arrayed: bool): u32 {
    const base: u32 = switch (dim) {
        .D1 => 1,
        .D2 | .Cube => 2,
        .D3 => 3,
    };
    return base + (if (arrayed) u32(1) else u32(0));
}

/// Composes spatial coordinate `coord_id` with an optional `array_index_id` into a single
/// SPIR-V coordinate vector suitable for `OpImageSample*`, `OpImageFetch`, `OpImageRead`, or `OpImageWrite`.
pub fn composeImageCoordinates(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    ctx: ImageTypeContext,
    dim: ImageDimension,
    coord_kind: ScalarKind,
    coord_id: Word,
    array_index_id: Word?,
    array_index_is_signed: bool,
): Word! {
    const arr_id = array_index_id ?? return coord_id;

    // Convert array index to match coordinate scalar kind
    let layer_id = arr_id;
    switch (coord_kind) {
        .Float => {
            layer_id = id_gen.next();
            const conv_op: Op = if (array_index_is_signed) .ConvertSToF else .ConvertUToF;
            try block.push(
                allocator,
                try Instruction.unary(allocator, conv_op, ctx.f32_type_id, layer_id, arr_id),
            );
        },
        .Sint => {
            if (!array_index_is_signed) {
                layer_id = id_gen.next();
                try block.push(
                    allocator,
                    try Instruction.unary(allocator, .Bitcast, ctx.i32_type_id, layer_id, arr_id),
                );
            }
        },
        .Uint => {
            if (array_index_is_signed) {
                layer_id = id_gen.next();
                try block.push(
                    allocator,
                    try Instruction.unary(allocator, .Bitcast, ctx.u32_type_id, layer_id, arr_id),
                );
            }
        },
        else => {},
    }

    const total_components = imageFullCoordCount(dim, true);
    const full_vec_type_id = ctx.vecTypeFor(coord_kind, total_components);
    const composed_id = id_gen.next();
    const parts: [2]Word = [coord_id, layer_id];
    try block.push(
        allocator,
        try Instruction.compositeConstruct(allocator, full_vec_type_id, composed_id, &parts),
    );
    return composed_id;
}

/// Resolved operands for `emitImageSample`.
pub struct ImageSampleParams {
    /// Loaded `OpTypeImage` SSA ID.
    image_id: Word,
    /// Loaded `OpTypeSampler` SSA ID.
    sampler_id: Word,
    /// `OpTypeSampledImage` type ID for this image.
    sampled_image_type_id: Word,
    /// Image dimension and class.
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    /// Coordinate SSA ID (f32 or vecN<f32>).
    coordinate_id: Word,
    /// Optional array layer SSA ID.
    array_index_id: Word? = null,
    array_index_is_signed: bool = false,
    /// Optional constant offset SSA ID.
    offset_id: Word? = null,
    /// Sample level kind and resolved operand IDs.
    level_kind: SampleLevelKind = .Auto,
    level_expr_id: Word? = null,
    grad_x_id: Word? = null,
    grad_y_id: Word? = null,
    /// Optional depth comparison reference SSA ID.
    depth_ref_id: Word? = null,
    /// Optional gather component constant SSA ID (0..3).
    gather_component_id: Word? = null,
    /// Clamp coordinates to half-texel inset `[0.5 / size, 1.0 - 0.5 / size]`.
    clamp_to_edge: bool = false,
    /// SPIR-V result type ID (vec4<T> or f32 for depth).
    result_type_id: Word,
    /// SPIR-V vec4<f32> type ID (used for intermediate sampling before extracting scalar).
    vec4_result_type_id: Word,
}

/// Flattened `SampleLevel` discriminator for `ImageSampleParams`.
pub enum SampleLevelKind: u8 {
    Auto = 0,
    Zero = 1,
    Exact = 2,
    Bias = 3,
    Gradient = 4,
}

/// Emits a complete SPIR-V image sampling or gather sequence (`OpSampledImage` + `OpImageSample*` / `OpImageGather`).
pub fn emitImageSample(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    ctx: ImageTypeContext,
    params: ImageSampleParams,
): Word! {
    // 1. Combine image + sampler into OpSampledImage
    const sampled_image_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.sampledImage(
            allocator,
            params.sampled_image_type_id,
            sampled_image_id,
            params.image_id,
            params.sampler_id,
        ),
    );

    // 2. Optionally clamp coordinates to half-texel inset for 2D clamp_to_edge
    let coord_id = params.coordinate_id;
    if (params.clamp_to_edge && params.dim == .D2 && !params.arrayed) {
        coord_id = try emitClampToEdge2D(allocator, id_gen, block, ctx, params.image_id, coord_id);
    }

    // 3. Compose spatial coordinates + optional array index
    const full_coord_id = try composeImageCoordinates(
        allocator,
        id_gen,
        block,
        ctx,
        params.dim,
        .Float,
        coord_id,
        params.array_index_id,
        params.array_index_is_signed,
    );

    // 4. Build ImageOperands mask and extra operand IDs in SPIR-V bit-order:
    //    Bias (0x1), Lod (0x2), Grad (0x4), ConstOffset (0x8)
    let operands = ImageOperands.NONE;
    let extra_ids = std.ArrayListUnmanaged(Word).empty;
    defer extra_ids.deinit(allocator);

    let is_explicit = false;
    switch (params.level_kind) {
        .Auto => {},
        .Zero => {
            is_explicit = true;
            operands = operands.unionWith(ImageOperands.LOD);
            try extra_ids.append(allocator, ctx.zero_f32_id);
        },
        .Exact => {
            is_explicit = true;
            operands = operands.unionWith(ImageOperands.LOD);
            try extra_ids.append(allocator, params.level_expr_id ?? ctx.zero_f32_id);
        },
        .Bias => {
            operands = operands.unionWith(ImageOperands.BIAS);
            try extra_ids.append(allocator, params.level_expr_id ?? ctx.zero_f32_id);
        },
        .Gradient => {
            is_explicit = true;
            operands = operands.unionWith(ImageOperands.GRAD);
            try extra_ids.append(allocator, params.grad_x_id ?? ctx.zero_f32_id);
            try extra_ids.append(allocator, params.grad_y_id ?? ctx.zero_f32_id);
        },
    }

    if (off_id := params.offset_id) {
        operands = operands.unionWith(ImageOperands.CONST_OFFSET);
        try extra_ids.append(allocator, off_id);
    }

    // 5. Emit Gather or Sample instruction
    const sample_id = id_gen.next();
    if (gather_comp_id := params.gather_component_id) {
        if (dref := params.depth_ref_id) {
            try block.push(
                allocator,
                try Instruction.imageDrefGather(
                    allocator,
                    params.result_type_id,
                    sample_id,
                    sampled_image_id,
                    full_coord_id,
                    dref,
                    operands,
                    extra_ids.items,
                ),
            );
        } else {
            try block.push(
                allocator,
                try Instruction.imageGather(
                    allocator,
                    params.result_type_id,
                    sample_id,
                    sampled_image_id,
                    full_coord_id,
                    gather_comp_id,
                    operands,
                    extra_ids.items,
                ),
            );
        }
        return sample_id;
    }

    if (dref := params.depth_ref_id) {
        const op: Op = if (is_explicit) .ImageSampleDrefExplicitLod else .ImageSampleDrefImplicitLod;
        try block.push(
            allocator,
            try Instruction.imageSample(
                allocator,
                op,
                params.result_type_id,
                sample_id,
                sampled_image_id,
                full_coord_id,
                dref,
                operands,
                extra_ids.items,
            ),
        );
        return sample_id;
    }

    const op: Op = if (is_explicit) .ImageSampleExplicitLod else .ImageSampleImplicitLod;
    const is_depth_scalar = params.class.isDepth();
    const raw_type_id = if (is_depth_scalar) params.vec4_result_type_id else params.result_type_id;

    try block.push(
        allocator,
        try Instruction.imageSample(
            allocator,
            op,
            raw_type_id,
            sample_id,
            sampled_image_id,
            full_coord_id,
            null,
            operands,
            extra_ids.items,
        ),
    );

    if (is_depth_scalar) {
        const extracted_id = id_gen.next();
        const idx0: [1]Word = [Word(0)];
        try block.push(
            allocator,
            try Instruction.compositeExtract(allocator, params.result_type_id, extracted_id, sample_id, &idx0),
        );
        return extracted_id;
    }
    return sample_id;
}

/// Clamps 2D texture coordinates to `[0.5 / size, 1.0 - 0.5 / size]` for `clamp_to_edge`.
fn emitClampToEdge2D(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    ctx: ImageTypeContext,
    image_id: Word,
    coord_id: Word,
): Word! {
    const size_u32_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.imageQuery(allocator, .ImageQuerySizeLod, ctx.vec2_u32_type_id, size_u32_id, image_id, ctx.zero_i32_id),
    );
    const size_f32_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.unary(allocator, .ConvertUToF, ctx.vec2_f32_type_id, size_f32_id, size_u32_id),
    );

    const half_vec_id = id_gen.next();
    const half_parts: [2]Word = [ctx.half_f32_id, ctx.half_f32_id];
    try block.push(
        allocator,
        try Instruction.compositeConstruct(allocator, ctx.vec2_f32_type_id, half_vec_id, &half_parts),
    );

    const one_vec_id = id_gen.next();
    const one_parts: [2]Word = [ctx.one_f32_id, ctx.one_f32_id];
    try block.push(
        allocator,
        try Instruction.compositeConstruct(allocator, ctx.vec2_f32_type_id, one_vec_id, &one_parts),
    );

    const half_texel_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.binary(allocator, .FDiv, ctx.vec2_f32_type_id, half_texel_id, half_vec_id, size_f32_id),
    );

    const max_coord_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.binary(allocator, .FSub, ctx.vec2_f32_type_id, max_coord_id, one_vec_id, half_texel_id),
    );

    const clamped_id = id_gen.next();
    const clamp_args: [3]Word = [coord_id, half_texel_id, max_coord_id];
    try block.push(
        allocator,
        try Instruction.extInstGlsl(allocator, ctx.glsl_ext_id, .FClamp, ctx.vec2_f32_type_id, clamped_id, &clamp_args),
    );
    return clamped_id;
}

/// Resolved parameters for `emitImageLoad`.
pub struct ImageLoadParams {
    image_id: Word,
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    coordinate_id: Word,
    coord_is_signed: bool = true,
    array_index_id: Word? = null,
    array_index_is_signed: bool = true,
    sample_id: Word? = null,
    level_id: Word? = null,
    result_type_id: Word,
    vec4_result_type_id: Word,
    zero_result_id: Word,
    bounds_check_policy: BoundsCheckPolicy = .Unchecked,
}

/// Emits SPIR-V `OpImageFetch` (sampled/depth) or `OpImageRead` (storage), with optional bounds checks.
pub fn emitImageLoad(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    func: *SpvFunction,
    block: *SpvBlock,
    ctx: ImageTypeContext,
    params: ImageLoadParams,
): Word! {
    const coord_kind: ScalarKind = if (params.coord_is_signed) .Sint else .Uint;
    let full_coord_id = try composeImageCoordinates(
        allocator,
        id_gen,
        block,
        ctx,
        params.dim,
        coord_kind,
        params.coordinate_id,
        params.array_index_id,
        params.array_index_is_signed,
    );

    let level_id = params.level_id;
    let sample_id = params.sample_id;
    let in_bounds_cond: Word? = null;

    // Apply image_load bounds checking if Restrict or ReadZeroSkipWrite
    if (params.bounds_check_policy != .Unchecked) {
        const checked = try emitImageBoundsCheck(
            allocator,
            id_gen,
            block,
            ctx,
            params.image_id,
            params.dim,
            params.arrayed,
            params.class,
            full_coord_id,
            coord_kind,
            level_id,
            sample_id,
            params.bounds_check_policy,
        );
        full_coord_id = checked.coord_id;
        level_id = checked.level_id;
        sample_id = checked.sample_id;
        in_bounds_cond = checked.in_bounds_cond_id;
    }

    let operands = ImageOperands.NONE;
    let extra_ids = std.ArrayListUnmanaged(Word).empty;
    defer extra_ids.deinit(allocator);

    if (lvl := level_id) {
        operands = operands.unionWith(ImageOperands.LOD);
        try extra_ids.append(allocator, lvl);
    }
    if (smp := sample_id) {
        operands = operands.unionWith(ImageOperands.SAMPLE);
        try extra_ids.append(allocator, smp);
    }

    const op: Op = switch (params.class) {
        .Storage => .ImageRead,
        else => .ImageFetch,
    };
    const is_depth_scalar = params.class.isDepth();
    const raw_type_id = if (is_depth_scalar) params.vec4_result_type_id else params.result_type_id;

    if (cond_id := in_bounds_cond) {
        let sel = Selection.init();
        defer sel.deinit(allocator);
        try sel.ifTrue(allocator, id_gen, func, block, cond_id, params.zero_result_id);

        const fetch_id = id_gen.next();
        try block.push(
            allocator,
            try Instruction.imageFetchOrRead(allocator, op, raw_type_id, fetch_id, params.image_id, full_coord_id, operands, extra_ids.items),
        );
        let val_id = fetch_id;
        if (is_depth_scalar) {
            val_id = id_gen.next();
            const idx0: [1]Word = [Word(0)];
            try block.push(
                allocator,
                try Instruction.compositeExtract(allocator, params.result_type_id, val_id, fetch_id, &idx0),
            );
        }
        const merged = try sel.finish(allocator, id_gen, func, block, params.result_type_id, val_id);
        return merged ?? val_id;
    }

    const fetch_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.imageFetchOrRead(allocator, op, raw_type_id, fetch_id, params.image_id, full_coord_id, operands, extra_ids.items),
    );
    if (is_depth_scalar) {
        const extracted_id = id_gen.next();
        const idx0: [1]Word = [Word(0)];
        try block.push(
            allocator,
            try Instruction.compositeExtract(allocator, params.result_type_id, extracted_id, fetch_id, &idx0),
        );
        return extracted_id;
    }
    return fetch_id;
}

/// Output of `emitImageBoundsCheck`.
pub struct ImageBoundsCheckResult {
    coord_id: Word,
    level_id: Word?,
    sample_id: Word?,
    in_bounds_cond_id: Word?,
}

/// Emits bounds checking for image coordinates, mip level, and sample index.
fn emitImageBoundsCheck(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    ctx: ImageTypeContext,
    image_id: Word,
    dim: ImageDimension,
    arrayed: bool,
    img_class: ImageClass,
    full_coord_id: Word,
    coord_kind: ScalarKind,
    level_id: Word?,
    sample_id: Word?,
    policy: BoundsCheckPolicy,
): ImageBoundsCheckResult! {
    let out_coord_id = full_coord_id;
    let out_level_id = level_id;
    let out_sample_id = sample_id;
    let conds = std.ArrayListUnmanaged(Word).empty;
    defer conds.deinit(allocator);

    // 1. Check mip level if mipmapped
    if (lvl := level_id) {
        if (img_class.isMipmapped()) {
            const num_levels_id = id_gen.next();
            try block.push(
                allocator,
                try Instruction.imageQuery(allocator, .ImageQueryLevels, ctx.u32_type_id, num_levels_id, image_id, null),
            );
            if (policy == .Restrict) {
                const max_lvl_id = id_gen.next();
                try block.push(
                    allocator,
                    try Instruction.binary(allocator, .ISub, ctx.u32_type_id, max_lvl_id, num_levels_id, ctx.one_u32_id),
                );
                const clamped_lvl_id = id_gen.next();
                const args: [2]Word = [lvl, max_lvl_id];
                try block.push(
                    allocator,
                    try Instruction.extInstGlsl(allocator, ctx.glsl_ext_id, .UMin, ctx.u32_type_id, clamped_lvl_id, &args),
                );
                out_level_id = clamped_lvl_id;
            } else if (policy == .ReadZeroSkipWrite) {
                const lvl_ok_id = id_gen.next();
                try block.push(
                    allocator,
                    try Instruction.binary(allocator, .ULessThan, ctx.bool_type_id, lvl_ok_id, lvl, num_levels_id),
                );
                try conds.append(allocator, lvl_ok_id);
            }
        }
    }

    // 2. Check sample index if multisampled
    if (smp := sample_id) {
        if (img_class.isMultisampled()) {
            const num_samples_id = id_gen.next();
            try block.push(
                allocator,
                try Instruction.imageQuery(allocator, .ImageQuerySamples, ctx.u32_type_id, num_samples_id, image_id, null),
            );
            if (policy == .Restrict) {
                const max_smp_id = id_gen.next();
                try block.push(
                    allocator,
                    try Instruction.binary(allocator, .ISub, ctx.u32_type_id, max_smp_id, num_samples_id, ctx.one_u32_id),
                );
                const clamped_smp_id = id_gen.next();
                const args: [2]Word = [smp, max_smp_id];
                try block.push(
                    allocator,
                    try Instruction.extInstGlsl(allocator, ctx.glsl_ext_id, .UMin, ctx.u32_type_id, clamped_smp_id, &args),
                );
                out_sample_id = clamped_smp_id;
            } else if (policy == .ReadZeroSkipWrite) {
                const smp_ok_id = id_gen.next();
                try block.push(
                    allocator,
                    try Instruction.binary(allocator, .ULessThan, ctx.bool_type_id, smp_ok_id, smp, num_samples_id),
                );
                try conds.append(allocator, smp_ok_id);
            }
        }
    }

    // 3. Check spatial + array coordinates against image size
    const size_count = imageQuerySizeCount(dim, arrayed);
    const full_count = imageFullCoordCount(dim, arrayed);
    if (size_count == full_count) {
        const size_type_id = ctx.vecTypeFor(.Uint, size_count);
        const size_id = id_gen.next();
        if (img_class.isMipmapped()) {
            const query_lod = out_level_id ?? ctx.zero_i32_id;
            try block.push(
                allocator,
                try Instruction.imageQuery(allocator, .ImageQuerySizeLod, size_type_id, size_id, image_id, query_lod),
            );
        } else {
            try block.push(
                allocator,
                try Instruction.imageQuery(allocator, .ImageQuerySize, size_type_id, size_id, image_id, null),
            );
        }

        // Bitcast signed coordinates to unsigned so negative coordinates fail unsigned comparison
        let u_coord_id = out_coord_id;
        if (coord_kind == .Sint) {
            u_coord_id = id_gen.next();
            try block.push(
                allocator,
                try Instruction.unary(allocator, .Bitcast, size_type_id, u_coord_id, out_coord_id),
            );
        }

        if (policy == .Restrict) {
            // Splat 1 to match size_type_id
            let one_vec_id = ctx.one_u32_id;
            if (size_count > 1) {
                one_vec_id = id_gen.next();
                let ones: [4]Word = [ctx.one_u32_id, ctx.one_u32_id, ctx.one_u32_id, ctx.one_u32_id];
                try block.push(
                    allocator,
                    try Instruction.compositeConstruct(allocator, size_type_id, one_vec_id, ones[0..usize(size_count)]),
                );
            }
            const max_coord_id = id_gen.next();
            try block.push(
                allocator,
                try Instruction.binary(allocator, .ISub, size_type_id, max_coord_id, size_id, one_vec_id),
            );
            const clamped_u_id = id_gen.next();
            const args: [2]Word = [u_coord_id, max_coord_id];
            try block.push(
                allocator,
                try Instruction.extInstGlsl(allocator, ctx.glsl_ext_id, .UMin, size_type_id, clamped_u_id, &args),
            );
            if (coord_kind == .Sint) {
                const orig_ty = ctx.vecTypeFor(.Sint, size_count);
                out_coord_id = id_gen.next();
                try block.push(
                    allocator,
                    try Instruction.unary(allocator, .Bitcast, orig_ty, out_coord_id, clamped_u_id),
                );
            } else {
                out_coord_id = clamped_u_id;
            }
        } else if (policy == .ReadZeroSkipWrite) {
            const cmp_id = id_gen.next();
            const cmp_ty = if (size_count == 1) ctx.bool_type_id else ctx.bool_type_id;
            * = cmp_ty;
            // Compare scalar or component-wise
            if (size_count == 1) {
                try block.push(
                    allocator,
                    try Instruction.binary(allocator, .ULessThan, ctx.bool_type_id, cmp_id, u_coord_id, size_id),
                );
                try conds.append(allocator, cmp_id);
            } else {
                // Compare each component individually so we don't require a separate bvecN type ID here
                let c_idx: u32 = 0;
                while (c_idx < size_count) {
                    const comp_c = id_gen.next();
                    const comp_s = id_gen.next();
                    const idx_arr: [1]Word = [c_idx];
                    try block.push(
                        allocator,
                        try Instruction.compositeExtract(allocator, ctx.u32_type_id, comp_c, u_coord_id, &idx_arr),
                    );
                    try block.push(
                        allocator,
                        try Instruction.compositeExtract(allocator, ctx.u32_type_id, comp_s, size_id, &idx_arr),
                    );
                    const comp_ok = id_gen.next();
                    try block.push(
                        allocator,
                        try Instruction.binary(allocator, .ULessThan, ctx.bool_type_id, comp_ok, comp_c, comp_s),
                    );
                    try conds.append(allocator, comp_ok);
                    c_idx += 1;
                }
            }
        }
    }

    let final_cond: Word? = null;
    if (conds.items.len > 0) {
        let acc = conds.items[0];
        let i: usize = 1;
        while (i < conds.items.len) {
            const next_c = id_gen.next();
            try block.push(
                allocator,
                try Instruction.binary(allocator, .LogicalAnd, ctx.bool_type_id, next_c, acc, conds.items[i]),
            );
            acc = next_c;
            i += 1;
        }
        final_cond = acc;
    }

    return ImageBoundsCheckResult{
        coord_id: out_coord_id,
        level_id: out_level_id,
        sample_id: out_sample_id,
        in_bounds_cond_id: final_cond,
    };
}

/// Resolved parameters for `emitImageStore`.
pub struct ImageStoreParams {
    image_id: Word,
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    coordinate_id: Word,
    coord_is_signed: bool = true,
    array_index_id: Word? = null,
    array_index_is_signed: bool = true,
    value_id: Word,
    bounds_check_policy: BoundsCheckPolicy = .Unchecked,
}

/// Emits SPIR-V `OpImageWrite` for storage textures, with optional bounds checks.
pub fn emitImageStore(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    func: *SpvFunction,
    block: *SpvBlock,
    ctx: ImageTypeContext,
    params: ImageStoreParams,
): void! {
    const coord_kind: ScalarKind = if (params.coord_is_signed) .Sint else .Uint;
    let full_coord_id = try composeImageCoordinates(
        allocator,
        id_gen,
        block,
        ctx,
        params.dim,
        coord_kind,
        params.coordinate_id,
        params.array_index_id,
        params.array_index_is_signed,
    );

    let in_bounds_cond: Word? = null;
    if (params.bounds_check_policy != .Unchecked) {
        const checked = try emitImageBoundsCheck(
            allocator,
            id_gen,
            block,
            ctx,
            params.image_id,
            params.dim,
            params.arrayed,
            params.class,
            full_coord_id,
            coord_kind,
            null,
            null,
            params.bounds_check_policy,
        );
        full_coord_id = checked.coord_id;
        in_bounds_cond = checked.in_bounds_cond_id;
    }

    const empty_extra: [0]Word = [];
    if (cond_id := in_bounds_cond) {
        let sel = Selection.init();
        defer sel.deinit(allocator);
        try sel.ifTrue(allocator, id_gen, func, block, cond_id, null);
        try block.push(
            allocator,
            try Instruction.imageWrite(allocator, params.image_id, full_coord_id, params.value_id, ImageOperands.NONE, &empty_extra),
        );
        try sel.finishVoid(allocator, func, block);
        return;
    }

    try block.push(
        allocator,
        try Instruction.imageWrite(allocator, params.image_id, full_coord_id, params.value_id, ImageOperands.NONE, &empty_extra),
    );
}

/// Resolved parameters for `emitImageQuery`.
pub struct ImageQueryParams {
    image_id: Word,
    dim: ImageDimension,
    arrayed: bool,
    class: ImageClass,
    query: ImageQuery,
    level_id: Word? = null,
    result_type_id: Word,
}

/// Emits SPIR-V `OpImageQuerySize`, `OpImageQuerySizeLod`, `OpImageQueryLevels`, or `OpImageQuerySamples`.
pub fn emitImageQuery(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    ctx: ImageTypeContext,
    params: ImageQueryParams,
): Word! {
    switch (params.query) {
        .Size => {
            const full_size_count = imageQuerySizeCount(params.dim, params.arrayed);
            const base_size_count = imageQuerySizeCount(params.dim, false);
            const full_size_type_id = ctx.vecTypeFor(.Uint, full_size_count);

            const raw_id = id_gen.next();
            if (params.class.isMipmapped()) {
                const lod_id = params.level_id ?? ctx.zero_i32_id;
                try block.push(
                    allocator,
                    try Instruction.imageQuery(allocator, .ImageQuerySizeLod, full_size_type_id, raw_id, params.image_id, lod_id),
                );
            } else {
                try block.push(
                    allocator,
                    try Instruction.imageQuery(allocator, .ImageQuerySize, full_size_type_id, raw_id, params.image_id, null),
                );
            }

            // If arrayed, strip the trailing array-layer component to return only spatial dimensions
            if (!params.arrayed) {
                return raw_id;
            }
            if (base_size_count == 1) {
                const ext_id = id_gen.next();
                const idx0: [1]Word = [Word(0)];
                try block.push(
                    allocator,
                    try Instruction.compositeExtract(allocator, params.result_type_id, ext_id, raw_id, &idx0),
                );
                return ext_id;
            }
            // base_size_count == 2 (2D/Cube arrayed -> vec3 -> swizzle xy)
            const shuf_id = id_gen.next();
            const comps: [2]Word = [Word(0), Word(1)];
            try block.push(
                allocator,
                try Instruction.vectorShuffle(allocator, params.result_type_id, shuf_id, raw_id, raw_id, &comps),
            );
            return shuf_id;
        },
        .NumLevels => {
            const id = id_gen.next();
            try block.push(
                allocator,
                try Instruction.imageQuery(allocator, .ImageQueryLevels, params.result_type_id, id, params.image_id, null),
            );
            return id;
        },
        .NumLayers => {
            const full_size_count = imageQuerySizeCount(params.dim, true);
            const full_size_type_id = ctx.vecTypeFor(.Uint, full_size_count);
            const raw_id = id_gen.next();
            if (params.class.isMipmapped()) {
                try block.push(
                    allocator,
                    try Instruction.imageQuery(allocator, .ImageQuerySizeLod, full_size_type_id, raw_id, params.image_id, ctx.zero_i32_id),
                );
            } else {
                try block.push(
                    allocator,
                    try Instruction.imageQuery(allocator, .ImageQuerySize, full_size_type_id, raw_id, params.image_id, null),
                );
            }
            const layer_idx = full_size_count - 1;
            const ext_id = id_gen.next();
            const idx_arr: [1]Word = [Word(layer_idx)];
            try block.push(
                allocator,
                try Instruction.compositeExtract(allocator, params.result_type_id, ext_id, raw_id, &idx_arr),
            );
            return ext_id;
        },
        .NumSamples => {
            const id = id_gen.next();
            try block.push(
                allocator,
                try Instruction.imageQuery(allocator, .ImageQuerySamples, params.result_type_id, id, params.image_id, null),
            );
            return id;
        },
    }
}

/// Emits `OpImageTexelPointer` for storage image atomic operations.
pub fn emitImageTexelPointer(
    allocator: std.mem.Allocator,
    id_gen: *IdGenerator,
    block: *SpvBlock,
    ctx: ImageTypeContext,
    image_ptr_id: Word,
    texel_ptr_type_id: Word,
    dim: ImageDimension,
    coordinate_id: Word,
    coord_is_signed: bool,
    array_index_id: Word?,
    array_index_is_signed: bool,
): Word! {
    const coord_kind: ScalarKind = if (coord_is_signed) .Sint else .Uint;
    const full_coord_id = try composeImageCoordinates(
        allocator,
        id_gen,
        block,
        ctx,
        dim,
        coord_kind,
        coordinate_id,
        array_index_id,
        array_index_is_signed,
    );
    const ptr_id = id_gen.next();
    try block.push(
        allocator,
        try Instruction.imageTexelPointer(
            allocator,
            texel_ptr_type_id,
            ptr_id,
            image_ptr_id,
            full_coord_id,
            ctx.zero_u32_id,
        ),
    );
    return ptr_id;
}
