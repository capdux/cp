// Video frame diff-based AV1 film grain generator mirroring `crates.io/av1-grain@0.5.0/src/diff.rs`.

const std = @import("std");
import { GrainTableSegment, Rational64, FrameU8, FrameU16, frameU16ToU8 } from "./types.cp";
import { FlatBlockFinder, NoiseModel, NoiseStatus } from "./solver.cp";

pub enum DiffErrorKind {
    None,
    LumaDimensionMismatch,
    ChromaDimensionMismatch,
    AllocationFailed,
}

pub struct DiffError {
    pub kind: DiffErrorKind,
    pub msg: []const u8,

    pub static fn ok(): DiffError {
        return DiffError { kind: DiffErrorKind.None, msg: "" };
    }
    pub static fn lumaMismatch(): DiffError {
        return DiffError { kind: DiffErrorKind.LumaDimensionMismatch, msg: "Luma resolutions were not equal" };
    }
    pub static fn chromaMismatch(): DiffError {
        return DiffError { kind: DiffErrorKind.ChromaDimensionMismatch, msg: "Chroma resolutions were not equal" };
    }
    pub static fn allocFailed(): DiffError {
        return DiffError { kind: DiffErrorKind.AllocationFailed, msg: "out of memory" };
    }
    pub fn isOk(): bool {
        return _.kind == DiffErrorKind.None;
    }
}

/// Verifies that `source` and `denoised` frames have identical luma & chroma resolutions.
pub fn verifyDimensionsMatch(source: *const FrameU8, denoised: *const FrameU8): DiffError {
    if (source.y_plane.width != denoised.y_plane.width or source.y_plane.height != denoised.y_plane.height) {
        return DiffError.lumaMismatch();
    }
    const su_w: usize = if (source.u_plane != null) source.u_plane.?.width else 0;
    const su_h: usize = if (source.u_plane != null) source.u_plane.?.height else 0;
    const du_w: usize = if (denoised.u_plane != null) denoised.u_plane.?.width else 0;
    const du_h: usize = if (denoised.u_plane != null) denoised.u_plane.?.height else 0;
    if (su_w != du_w or su_h != du_h) {
        return DiffError.chromaMismatch();
    }
    return DiffError.ok();
}

/// Stateful video grain table generator comparing sequential `(source, denoised)` frame pairs.
pub struct DiffGenerator {
    alloc: std.mem.Allocator,
    pub fps: Rational64,
    pub source_bit_depth: usize,
    pub denoised_bit_depth: usize,
    pub frame_count: usize,
    pub prev_timestamp: u64,
    flat_block_finder: FlatBlockFinder,
    noise_model: NoiseModel,
    grain_table: std.ArrayList(GrainTableSegment),

    pub static fn new(
        alloc: std.mem.Allocator,
        fps: Rational64,
        source_bit_depth: usize,
        denoised_bit_depth: usize,
    ): DiffGenerator {
        return DiffGenerator {
            alloc: alloc,
            fps: fps,
            source_bit_depth: source_bit_depth,
            denoised_bit_depth: denoised_bit_depth,
            frame_count: 0,
            prev_timestamp: 0,
            flat_block_finder: FlatBlockFinder.new(),
            noise_model: NoiseModel.new(),
            grain_table: .empty,
        };
    }

    /// Process one 8-bit `(source, denoised)` frame pair and update the noise model.
    pub fn diffFrame(*_, source: *const FrameU8, denoised: *const FrameU8): DiffError {
        const dim_err = verifyDimensionsMatch(source, denoised);
        if (!dim_err.isOk()) return dim_err;

        let flat = _.flat_block_finder.run(_.alloc, &source.y_plane) catch {
            return DiffError.allocFailed();
        };
        defer flat.deinit(_.alloc);

        const status = _.noise_model.update(source, denoised, &flat);
        if (status == NoiseStatus.DifferentType) {
            const cur_ts: u64 = (@as(u64, @intCast(_.frame_count)) * 10_000_000 * @as(u64, @intCast(_.fps.denom)))
                / @as(u64, @intCast(_.fps.numer));
            const seg = _.noise_model.getGrainParameters(_.prev_timestamp, cur_ts);
            _.grain_table.append(_.alloc, seg) catch return DiffError.allocFailed();
            _.noise_model.saveLatest();
            _.prev_timestamp = cur_ts;
        }
        _.frame_count += 1;
        return DiffError.ok();
    }

    /// Process one 10/12/16-bit `(source, denoised)` frame pair by downscaling to 8-bit first.
    pub fn diffFrameU16(*_, source: *const FrameU16, denoised: *const FrameU16): DiffError {
        let src8 = frameU16ToU8(_.alloc, source, _.source_bit_depth) catch return DiffError.allocFailed();
        defer src8.deinit(_.alloc);
        let den8 = frameU16ToU8(_.alloc, denoised, _.denoised_bit_depth) catch return DiffError.allocFailed();
        defer den8.deinit(_.alloc);
        return _.diffFrame(&src8, &den8);
    }

    /// Finalize the generator, emitting the trailing segment up to `i64::MAX`, and return all segments.
    pub fn finish(*_): ![]GrainTableSegment {
        const final_seg = _.noise_model.getGrainParameters(_.prev_timestamp, @as(u64, @intCast(std.math.maxInt(i64))));
        try _.grain_table.append(_.alloc, final_seg);
        return try _.grain_table.toOwnedSlice(_.alloc);
    }

    pub fn deinit(*_) {
        _.grain_table.deinit(_.alloc);
    }
}
