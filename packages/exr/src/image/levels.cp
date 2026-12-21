// Multi-resolution MipMap and RipMap level containers, pyramid generators, and indexing helpers.
// Ported from crates.io/exr@1.74.3 `src/image/mod.rs` (`Levels`, `RipMaps`) and `src/image/read/levels.rs`.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../error.cp";
import { Vec2Usize, F16, RoundingMode, minUsize } from "../math.cp";
import { LevelMode, SampleType } from "../meta/attribute.cp";
import { computeLevelCount, computeLevelSize } from "../meta/mod.cp";
import { FlatSamples } from "./mod.cp";

/// A single resolution level storing dimensions and flat sample data.
pub struct LevelData {
    pub level_index: Vec2Usize,
    pub size: Vec2Usize,
    pub samples: FlatSamples,

    pub fn clone(allocator: std.mem.Allocator): LevelData ! ExrError {
        const s = _.samples.clone(allocator) catch |e| return e;
        return LevelData {
            level_index: _.level_index,
            size: _.size,
            samples: s,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.samples.deinit(allocator);
        _.size = Vec2Usize.zero();
    }
}

/// 2D grid of independent X/Y resolution levels (`map_data[ly * level_count.x + lx]`).
pub struct RipMaps {
    pub level_count: Vec2Usize,
    pub rounding_mode: RoundingMode,
    pub map_data: []LevelData,

    /// Look up the `LevelData` at `(level_x, level_y)`.
    pub fn getLevel(level_x: usize, level_y: usize): LevelData? {
        if (level_x >= _.level_count.x || level_y >= _.level_count.y) return null;
        return _.map_data[level_y * _.level_count.x + level_x];
    }

    /// Base (full-resolution) level `(0, 0)`.
    pub fn baseLevel(): LevelData? {
        return _.getLevel(0, 0);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.map_data.len) : (i += 1) {
            _.map_data[i].deinit(allocator);
        }
        if (_.map_data.len > 0) unsafe { allocator.free(_.map_data); }
        _.map_data = &[];
        _.level_count = Vec2Usize.zero();
    }
}

/// Resolution pyramid for a single channel: either singular, mipmaps, or ripmaps.
pub union(enum) Levels {
    singular: LevelData,
    mip_maps: struct {
        rounding_mode: RoundingMode,
        level_data: []LevelData,
    },
    rip_maps: RipMaps,

    pub fn levelMode(): LevelMode {
        return switch (_) {
            .singular => .singular,
            .mip_maps => .mip_map,
            .rip_maps => .rip_map,
        };
    }

    /// Return the base (full-resolution) `LevelData`.
    pub fn baseLevel(): LevelData? {
        return switch (_) {
            .singular => |lvl| lvl,
            .mip_maps => |mm| if (mm.level_data.len > 0) mm.level_data[0] else null,
            .rip_maps => |rm| rm.baseLevel(),
        };
    }

    /// Total number of stored resolution levels.
    pub fn totalLevelCount(): usize {
        return switch (_) {
            .singular => 1,
            .mip_maps => |mm| mm.level_data.len,
            .rip_maps => |rm| rm.map_data.len,
        };
    }

    /// Fetch a specific level `(lx, ly)` if present.
    pub fn getLevel(lx: usize, ly: usize): LevelData? {
        return switch (_) {
            .singular => |lvl| if (lx == 0 && ly == 0) lvl else null,
            .mip_maps => |mm| if (lx == ly && lx < mm.level_data.len) mm.level_data[lx] else null,
            .rip_maps => |rm| rm.getLevel(lx, ly),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .singular => |*lvl| lvl.deinit(allocator),
            .mip_maps => |*mm| {
                let i: usize = 0;
                while (i < mm.level_data.len) : (i += 1) {
                    mm.level_data[i].deinit(allocator);
                }
                if (mm.level_data.len > 0) unsafe { allocator.free(mm.level_data); }
                mm.level_data = &[];
            },
            .rip_maps => |*rm| rm.deinit(allocator),
        }
    }
}

/// Downsample an `f32` plane from `src_size` to `dst_size` using a 2D linear box filter.
pub fn downsampleBoxF32(
    allocator: std.mem.Allocator,
    src: []const f32,
    src_size: Vec2Usize,
    dst_size: Vec2Usize,
): ([]f32) ! ExrError {
    const dst_count = checkedMulUsize(dst_size.x, dst_size.y) catch return ExrError.IntegerOverflow;
    let dst = unsafe { allocator.alloc(f32, dst_count) } catch return ExrError.OutOfMemory;

    const scale_x: f32 = (src_size.x as f32) / (dst_size.x as f32);
    const scale_y: f32 = (src_size.y as f32) / (dst_size.y as f32);

    let dy: usize = 0;
    while (dy < dst_size.y) : (dy += 1) {
        const sy0: usize = @intFromFloat(@floor((dy as f32) * scale_y));
        const sy1_raw: usize = @intFromFloat(@ceil(((dy + 1) as f32) * scale_y));
        const sy1 = minUsize(if (sy1_raw > sy0) sy1_raw else sy0 + 1, src_size.y);

        let dx: usize = 0;
        while (dx < dst_size.x) : (dx += 1) {
            const sx0: usize = @intFromFloat(@floor((dx as f32) * scale_x));
            const sx1_raw: usize = @intFromFloat(@ceil(((dx + 1) as f32) * scale_x));
            const sx1 = minUsize(if (sx1_raw > sx0) sx1_raw else sx0 + 1, src_size.x);

            let sum: f32 = 0.0;
            let count: usize = 0;
            let sy = sy0;
            while (sy < sy1) : (sy += 1) {
                let sx = sx0;
                while (sx < sx1) : (sx += 1) {
                    sum += src[sy * src_size.x + sx];
                    count += 1;
                }
            }
            dst[dy * dst_size.x + dx] = if (count > 0) sum / (count as f32) else 0.0;
        }
    }
    return dst;
}

/// Downsample an `F16` plane from `src_size` to `dst_size` in linear `f32` precision, then round back to `F16`.
pub fn downsampleBoxF16(
    allocator: std.mem.Allocator,
    src: []const F16,
    src_size: Vec2Usize,
    dst_size: Vec2Usize,
): ([]F16) ! ExrError {
    const dst_count = checkedMulUsize(dst_size.x, dst_size.y) catch return ExrError.IntegerOverflow;
    let dst = unsafe { allocator.alloc(F16, dst_count) } catch return ExrError.OutOfMemory;

    const scale_x: f32 = (src_size.x as f32) / (dst_size.x as f32);
    const scale_y: f32 = (src_size.y as f32) / (dst_size.y as f32);

    let dy: usize = 0;
    while (dy < dst_size.y) : (dy += 1) {
        const sy0: usize = @intFromFloat(@floor((dy as f32) * scale_y));
        const sy1_raw: usize = @intFromFloat(@ceil(((dy + 1) as f32) * scale_y));
        const sy1 = minUsize(if (sy1_raw > sy0) sy1_raw else sy0 + 1, src_size.y);

        let dx: usize = 0;
        while (dx < dst_size.x) : (dx += 1) {
            const sx0: usize = @intFromFloat(@floor((dx as f32) * scale_x));
            const sx1_raw: usize = @intFromFloat(@ceil(((dx + 1) as f32) * scale_x));
            const sx1 = minUsize(if (sx1_raw > sx0) sx1_raw else sx0 + 1, src_size.x);

            let sum: f32 = 0.0;
            let count: usize = 0;
            let sy = sy0;
            while (sy < sy1) : (sy += 1) {
                let sx = sx0;
                while (sx < sx1) : (sx += 1) {
                    sum += src[sy * src_size.x + sx].toF32();
                    count += 1;
                }
            }
            dst[dy * dst_size.x + dx] = F16.fromF32(if (count > 0) sum / (count as f32) else 0.0);
        }
    }
    return dst;
}

/// Downsample a `FlatSamples` plane from `src_size` to `dst_size`.
pub fn downsampleFlatSamples(
    allocator: std.mem.Allocator,
    src: FlatSamples,
    src_size: Vec2Usize,
    dst_size: Vec2Usize,
): FlatSamples ! ExrError {
    return switch (src) {
        .f32_samples => |s| FlatSamples {
            f32_samples: downsampleBoxF32(allocator, s, src_size, dst_size) catch |e| return e,
        },
        .f16_samples => |s| FlatSamples {
            f16_samples: downsampleBoxF16(allocator, s, src_size, dst_size) catch |e| return e,
        },
        .u32_samples => |s| {
            // Nearest-neighbor for integer ID channels
            const dst_count = checkedMulUsize(dst_size.x, dst_size.y) catch return ExrError.IntegerOverflow;
            let dst = unsafe { allocator.alloc(u32, dst_count) } catch return ExrError.OutOfMemory;
            let dy: usize = 0;
            while (dy < dst_size.y) : (dy += 1) {
                const sy = minUsize((dy * src_size.y) / dst_size.y, src_size.y - 1);
                let dx: usize = 0;
                while (dx < dst_size.x) : (dx += 1) {
                    const sx = minUsize((dx * src_size.x) / dst_size.x, src_size.x - 1);
                    dst[dy * dst_size.x + dx] = s[sy * src_size.x + sx];
                }
            }
            return FlatSamples { u32_samples: dst };
        },
    };
}

/// Generate a complete OpenEXR MipMap pyramid from a full-resolution `FlatSamples` plane.
pub fn generateMipMaps(
    allocator: std.mem.Allocator,
    base_size: Vec2Usize,
    base_samples: FlatSamples,
    rounding_mode: RoundingMode,
): Levels ! ExrError {
    const max_dim = if (base_size.x > base_size.y) base_size.x else base_size.y;
    const count = computeLevelCount(rounding_mode, max_dim);
    let levels = unsafe { allocator.alloc(LevelData, count) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) levels[j].deinit(allocator);
        unsafe { allocator.free(levels); }
    }

    const base_clone = base_samples.clone(allocator) catch |e| return e;
    levels[0] = LevelData {
        level_index: Vec2Usize.zero(),
        size: base_size,
        samples: base_clone,
    };
    built = 1;

    while (built < count) : (built += 1) {
        const lw = computeLevelSize(rounding_mode, base_size.x, built);
        const lh = computeLevelSize(rounding_mode, base_size.y, built);
        const dst_size = Vec2Usize.new(lw, lh);
        const prev = levels[built - 1];
        const ds = downsampleFlatSamples(allocator, prev.samples, prev.size, dst_size) catch |e| return e;
        levels[built] = LevelData {
            level_index: Vec2Usize.new(built, built),
            size: dst_size,
            samples: ds,
        };
    }

    return Levels {
        mip_maps: .{
            rounding_mode: rounding_mode,
            level_data: levels,
        },
    };
}

/// Generate a complete OpenEXR RipMap pyramid from a full-resolution `FlatSamples` plane.
pub fn generateRipMaps(
    allocator: std.mem.Allocator,
    base_size: Vec2Usize,
    base_samples: FlatSamples,
    rounding_mode: RoundingMode,
): Levels ! ExrError {
    const nx = computeLevelCount(rounding_mode, base_size.x);
    const ny = computeLevelCount(rounding_mode, base_size.y);
    const total = checkedMulUsize(nx, ny) catch return ExrError.IntegerOverflow;
    let levels = unsafe { allocator.alloc(LevelData, total) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) levels[j].deinit(allocator);
        unsafe { allocator.free(levels); }
    }

    let ly: usize = 0;
    while (ly < ny) : (ly += 1) {
        const lh = computeLevelSize(rounding_mode, base_size.y, ly);
        let lx: usize = 0;
        while (lx < nx) : (lx += 1) {
            const lw = computeLevelSize(rounding_mode, base_size.x, lx);
            const dst_size = Vec2Usize.new(lw, lh);
            const samples = if (lx == 0 && ly == 0)
                base_samples.clone(allocator) catch |e| return e
            else if (lx > 0) blk: {
                const prev = levels[ly * nx + (lx - 1)];
                break :blk downsampleFlatSamples(allocator, prev.samples, prev.size, dst_size) catch |e| return e;
            } else blk: {
                const prev = levels[(ly - 1) * nx + lx];
                break :blk downsampleFlatSamples(allocator, prev.samples, prev.size, dst_size) catch |e| return e;
            };

            levels[built] = LevelData {
                level_index: Vec2Usize.new(lx, ly),
                size: dst_size,
                samples: samples,
            };
            built += 1;
        }
    }

    return Levels {
        rip_maps: RipMaps {
            level_count: Vec2Usize.new(nx, ny),
            rounding_mode: rounding_mode,
            map_data: levels,
        },
    };
}
