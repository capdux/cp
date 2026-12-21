// Multi-resolution (MipMap and RipMap) tiled OpenEXR reader.
// Ported from crates.io/exr@1.74.3 `src/image/read/levels.rs`.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../../error.cp";
import { Vec2Usize } from "../../math.cp";
import { LevelMode, Text } from "../../meta/attribute.cp";
import { Header } from "../../meta/header.cp";
import { computeLevelCount, computeLevelSize } from "../../meta/mod.cp";
import { BlockReader } from "../../block/reader.cp";
import { FlatSamples } from "../mod.cp";
import { LevelData, RipMaps, Levels } from "../levels.cp";

/// A single channel decoded across all its resolution levels (`singular`, `mip_maps`, or `rip_maps`).
pub struct MultiLevelChannel {
    pub name: Text,
    pub levels: Levels,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.name.deinit(allocator);
        _.levels.deinit(allocator);
    }
}

/// Complete multi-resolution layer decoded from a tiled OpenEXR part.
pub struct MultiLevelLayer {
    pub base_size: Vec2Usize,
    pub level_mode: LevelMode,
    pub channels: []MultiLevelChannel,

    pub fn findChannel(name: []const u8): MultiLevelChannel? {
        for (ch of _.channels) {
            if (ch.name.eqlSlice(name)) return ch;
        }
        return null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.channels.len) : (i += 1) {
            _.channels[i].deinit(allocator);
        }
        if (_.channels.len > 0) unsafe { allocator.free(_.channels); }
        _.channels = &[];
    }
}

/// Allocate empty `Levels` matching `header`'s `BlockDescription` and channel `ch_idx`.
fn allocEmptyLevelsForChannel(
    allocator: std.mem.Allocator,
    header: Header,
    ch_idx: usize,
): Levels ! ExrError {
    const ch = header.channels.list[ch_idx];
    switch (header.blocks) {
        .scan_lines => {
            const cnt = checkedMulUsize(header.layer_size.x, header.layer_size.y) catch return ExrError.IntegerOverflow;
            const s = FlatSamples.allocZero(allocator, ch.sample_type, cnt) catch |e| return e;
            return Levels {
                singular: LevelData {
                    level_index: Vec2Usize.zero(),
                    size: header.layer_size,
                    samples: s,
                },
            };
        },
        .tiles => |td| {
            switch (td.level_mode) {
                .singular => {
                    const cnt = checkedMulUsize(header.layer_size.x, header.layer_size.y) catch return ExrError.IntegerOverflow;
                    const s = FlatSamples.allocZero(allocator, ch.sample_type, cnt) catch |e| return e;
                    return Levels {
                        singular: LevelData {
                            level_index: Vec2Usize.zero(),
                            size: header.layer_size,
                            samples: s,
                        },
                    };
                },
                .mip_map => {
                    const max_dim = if (header.layer_size.x > header.layer_size.y) header.layer_size.x else header.layer_size.y;
                    const n = computeLevelCount(td.rounding_mode, max_dim);
                    let arr = unsafe { allocator.alloc(LevelData, n) } catch return ExrError.OutOfMemory;
                    let built: usize = 0;
                    errdefer {
                        let j: usize = 0;
                        while (j < built) : (j += 1) arr[j].deinit(allocator);
                        unsafe { allocator.free(arr); }
                    }
                    while (built < n) : (built += 1) {
                        const lw = computeLevelSize(td.rounding_mode, header.layer_size.x, built);
                        const lh = computeLevelSize(td.rounding_mode, header.layer_size.y, built);
                        const cnt = checkedMulUsize(lw, lh) catch return ExrError.IntegerOverflow;
                        const s = FlatSamples.allocZero(allocator, ch.sample_type, cnt) catch |e| return e;
                        arr[built] = LevelData {
                            level_index: Vec2Usize.new(built, built),
                            size: Vec2Usize.new(lw, lh),
                            samples: s,
                        };
                    }
                    return Levels {
                        mip_maps: .{
                            rounding_mode: td.rounding_mode,
                            level_data: arr,
                        },
                    };
                },
                .rip_map => {
                    const nx = computeLevelCount(td.rounding_mode, header.layer_size.x);
                    const ny = computeLevelCount(td.rounding_mode, header.layer_size.y);
                    const total = checkedMulUsize(nx, ny) catch return ExrError.IntegerOverflow;
                    let arr = unsafe { allocator.alloc(LevelData, total) } catch return ExrError.OutOfMemory;
                    let built: usize = 0;
                    errdefer {
                        let j: usize = 0;
                        while (j < built) : (j += 1) arr[j].deinit(allocator);
                        unsafe { allocator.free(arr); }
                    }
                    let ly: usize = 0;
                    while (ly < ny) : (ly += 1) {
                        const lh = computeLevelSize(td.rounding_mode, header.layer_size.y, ly);
                        let lx: usize = 0;
                        while (lx < nx) : (lx += 1) {
                            const lw = computeLevelSize(td.rounding_mode, header.layer_size.x, lx);
                            const cnt = checkedMulUsize(lw, lh) catch return ExrError.IntegerOverflow;
                            const s = FlatSamples.allocZero(allocator, ch.sample_type, cnt) catch |e| return e;
                            arr[built] = LevelData {
                                level_index: Vec2Usize.new(lx, ly),
                                size: Vec2Usize.new(lw, lh),
                                samples: s,
                            };
                            built += 1;
                        }
                    }
                    return Levels {
                        rip_maps: RipMaps {
                            level_count: Vec2Usize.new(nx, ny),
                            rounding_mode: td.rounding_mode,
                            map_data: arr,
                        },
                    };
                },
            }
        },
    }
}

/// Read all resolution levels of part `layer_index` from an in-memory OpenEXR byte slice.
pub fn readAllLevelsFromSlice(
    allocator: std.mem.Allocator,
    data: []const u8,
    layer_index: usize,
    pedantic: bool,
): MultiLevelLayer ! ExrError {
    let br = BlockReader.fromSlice(allocator, data, pedantic) catch |e| return e;
    defer br.deinit();

    if (layer_index >= br.meta_data.headers.len) return ExrError.InvalidChunk;
    const header = br.meta_data.headers[layer_index];
    if (header.deep) return ExrError.NotSupported;

    const ch_count = header.channels.list.len;
    let channels = unsafe { allocator.alloc(MultiLevelChannel, ch_count) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) channels[j].deinit(allocator);
        unsafe { allocator.free(channels); }
    }

    while (built < ch_count) : (built += 1) {
        let lvls = allocEmptyLevelsForChannel(allocator, header, built) catch |e| return e;
        errdefer lvls.deinit(allocator);
        const cname = header.channels.list[built].name.clone(allocator) catch |e| return e;
        channels[built] = MultiLevelChannel {
            name: cname,
            levels: lvls,
        };
    }

    const blocks = br.readAllBlocksForLayer(layer_index) catch |e| return e;
    defer {
        let i: usize = 0;
        while (i < blocks.len) : (i += 1) {
            let b = blocks[i];
            b.deinit(allocator);
        }
        unsafe { allocator.free(blocks); }
    }

    for (blk of blocks) {
        const lines = blk.enumerateLines(allocator, header) catch |e| return e;
        defer { unsafe { allocator.free(lines); } }

        for (lr of lines) {
            const ci = lr.location.channel;
            if (ci >= channels.len) continue;
            const maybe_lvl = channels[ci].levels.getLevel(lr.location.level.x, lr.location.level.y);
            if (lvl := maybe_lvl) {
                const start_idx = lr.location.position.y * lvl.size.x + lr.location.position.x;
                const end_idx = start_idx + lr.location.sample_count;
                const line_ref = blk.lineRef(lr);

                switch (lvl.samples) {
                    .f16_samples => |buf| {
                        if (end_idx > buf.len) return ExrError.InvalidChunk;
                        line_ref.readIntoF16(buf[start_idx..end_idx]) catch |e| return e;
                    },
                    .f32_samples => |buf| {
                        if (end_idx > buf.len) return ExrError.InvalidChunk;
                        line_ref.readIntoF32(buf[start_idx..end_idx]) catch |e| return e;
                    },
                    .u32_samples => |buf| {
                        if (end_idx > buf.len) return ExrError.InvalidChunk;
                        line_ref.readIntoU32(buf[start_idx..end_idx]) catch |e| return e;
                    },
                }
            }
        }
    }

    const mode: LevelMode = if (td := header.blocks.tileDescription()) td.level_mode else .singular;
    return MultiLevelLayer {
        base_size: header.layer_size,
        level_mode: mode,
        channels: channels,
    };
}
