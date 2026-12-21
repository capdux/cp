// High-level Deep Scanline OpenEXR image container, read/write round-trip, and flat compositing.

const std = @import("std");
import { ExrError, checkedMulUsize, usizeToI32 } from "../error.cp";
import { Vec2Usize } from "../math.cp";
import {
    Text,
    Compression,
    SampleType,
    ChannelDescription,
    ChannelList,
} from "../meta/attribute.cp";
import { Header, ImageAttributes, LayerAttributes, BlockDescription } from "../meta/header.cp";
import { MetaData } from "../meta/mod.cp";
import { Chunk, CompressedBlock } from "../block/chunk.cp";
import { BlockReader } from "../block/reader.cp";
import { BlockWriter } from "../block/writer.cp";
import {
    DeepSampleCountTable,
    DeepScanLineBlock,
    DeepRgbaSample,
    compositeDeepSamplesFrontToBack,
    sortDeepSamplesByDepth,
} from "../block/deep.cp";
import { RgbaF32 } from "./recursive.cp";
import { PixelVecRgbaF32 } from "./pixel_vec.cp";

/// High-level deep RGBA+Z scanline image storing variable-length depth samples per pixel.
pub struct DeepRgbaImage {
    pub resolution: Vec2Usize,
    pub compression: Compression,
    pub pixels: []std.ArrayListUnmanaged(DeepRgbaSample),

    /// Initialize an empty `DeepRgbaImage` with zero samples per pixel.
    pub static fn init(
        allocator: std.mem.Allocator,
        resolution: Vec2Usize,
        compression: Compression,
    ): DeepRgbaImage ! ExrError {
        if (!compression.supportsDeepData()) return ExrError.InvalidDeepData;
        const count = checkedMulUsize(resolution.x, resolution.y) catch return ExrError.IntegerOverflow;
        let pixels = unsafe { allocator.alloc(std.ArrayListUnmanaged(DeepRgbaSample), count) } catch return ExrError.OutOfMemory;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            pixels[i] = std.ArrayListUnmanaged(DeepRgbaSample).empty;
        }
        return DeepRgbaImage {
            resolution: resolution,
            compression: compression,
            pixels: pixels,
        };
    }

    /// Append a deep sample `(z, r, g, b, a)` to pixel `(x, y)`.
    pub fn addSample(
        *_,
        allocator: std.mem.Allocator,
        x: usize,
        y: usize,
        sample: DeepRgbaSample,
    ): void ! ExrError {
        if (x >= _.resolution.x || y >= _.resolution.y) return ExrError.InvalidBounds;
        _.pixels[y * _.resolution.x + x].append(allocator, sample) catch return ExrError.OutOfMemory;
    }

    /// Return the slice of deep samples at pixel `(x, y)`.
    pub fn samplesAt(x: usize, y: usize): []const DeepRgbaSample {
        if (x >= _.resolution.x || y >= _.resolution.y) return &[];
        return _.pixels[y * _.resolution.x + x].items;
    }

    /// Total number of deep samples across the entire image.
    pub fn totalSampleCount(): usize {
        let total: usize = 0;
        for (p of _.pixels) {
            total += p.items.len;
        }
        return total;
    }

    /// Maximum sample count in any single pixel.
    pub fn maxSamplesPerPixel(): usize {
        let max_c: usize = 0;
        for (p of _.pixels) {
            if (p.items.len > max_c) max_c = p.items.len;
        }
        return max_c;
    }

    /// Sort all pixels' deep samples front-to-back by ascending `z`.
    pub fn sortAllByDepth(*_) {
        let i: usize = 0;
        while (i < _.pixels.len) : (i += 1) {
            sortDeepSamplesByDepth(_.pixels[i].items);
        }
    }

    /// Flatten this deep image into a standard 2D `PixelVecRgbaF32` by sorting each pixel's
    /// samples by depth and applying front-to-back Porter-Duff `over` compositing.
    pub fn flattenToRgba(allocator: std.mem.Allocator): PixelVecRgbaF32 ! ExrError {
        let out = PixelVecRgbaF32.init(allocator, _.resolution, RgbaF32.zero()) catch |e| return e;
        let tmp = std.ArrayListUnmanaged(DeepRgbaSample).empty;
        defer tmp.deinit(allocator);

        let y: usize = 0;
        while (y < _.resolution.y) : (y += 1) {
            let x: usize = 0;
            while (x < _.resolution.x) : (x += 1) {
                const items = _.pixels[y * _.resolution.x + x].items;
                if (items.len == 0) continue;
                tmp.clearRetainingCapacity();
                tmp.appendSlice(allocator, items) catch {
                    out.deinit(allocator);
                    return ExrError.OutOfMemory;
                };
                sortDeepSamplesByDepth(tmp.items);
                out.setPixel(x, y, compositeDeepSamplesFrontToBack(tmp.items));
            }
        }
        return out;
    }

    /// Encode this `DeepRgbaImage` into a spec-compliant OpenEXR 2.0 Deep Scanline byte buffer
    /// (5 `f32` channels sorted alphabetically: `A`, `B`, `G`, `R`, `Z`).
    pub fn writeToBuffer(allocator: std.mem.Allocator): ([]u8) ! ExrError {
        const ch_names: [5][]const u8 = ["A", "B", "G", "R", "Z"];
        let descs = unsafe { allocator.alloc(ChannelDescription, 5) } catch return ExrError.OutOfMemory;
        let ci: usize = 0;
        errdefer {
            let j: usize = 0;
            while (j < ci) : (j += 1) descs[j].deinit(allocator);
            unsafe { allocator.free(descs); }
        }
        while (ci < 5) : (ci += 1) {
            const t = Text.fromSlice(allocator, ch_names[ci]) catch |e| return e;
            descs[ci] = ChannelDescription.new(t, .f32, ci == 0);
        }

        let cl = ChannelList.fromOwned(descs);
        let header = Header.newScanline(_.resolution, cl, _.compression);
        header.deep = true;
        header.deep_data_version = 1;
        header.max_samples_per_pixel = _.maxSamplesPerPixel();
        header.refreshChunkCount();

        let meta = MetaData.fromSingleHeader(allocator, header) catch |e| {
            header.deinit(allocator);
            return e;
        };
        defer meta.deinit(allocator);

        let bw = BlockWriter.init(allocator, meta, true) catch |e| return e;
        defer bw.deinit();

        let row_counts = unsafe { allocator.alloc(u32, _.resolution.x) } catch return ExrError.OutOfMemory;
        defer { unsafe { allocator.free(row_counts); } }

        let y: usize = 0;
        while (y < _.resolution.y) : (y += 1) {
            let row_total: usize = 0;
            let x: usize = 0;
            while (x < _.resolution.x) : (x += 1) {
                const cnt = _.pixels[y * _.resolution.x + x].items.len;
                row_counts[x] = cnt as u32;
                row_total += cnt;
            }

            let tbl = DeepSampleCountTable.fromPerPixelCounts(
                allocator,
                Vec2Usize.new(_.resolution.x, 1),
                row_counts,
            ) catch |e| return e;
            defer tbl.deinit(allocator);

            // Pack channel-planar sample data for this scanline: A, B, G, R, Z (each row_total * 4 bytes)
            let data = unsafe { allocator.alloc(u8, row_total * 5 * 4) } catch return ExrError.OutOfMemory;
            defer { unsafe { allocator.free(data); } }

            let ch: usize = 0;
            while (ch < 5) : (ch += 1) {
                let sample_idx: usize = 0;
                const ch_base = ch * row_total * 4;
                x = 0;
                while (x < _.resolution.x) : (x += 1) {
                    for (s of _.pixels[y * _.resolution.x + x].items) {
                        const val: f32 = switch (ch) {
                            0 => s.a,
                            1 => s.b,
                            2 => s.g,
                            3 => s.r,
                            else => s.z,
                        };
                        const off = ch_base + sample_idx * 4;
                        std.mem.writeInt(u32, data[off .. off + 4][0..4], @bitCast(val), .little);
                        sample_idx += 1;
                    }
                }
            }

            const blk = DeepScanLineBlock {
                y_coordinate: usizeToI32(y) catch return ExrError.IntegerOverflow,
                sample_counts: tbl,
                sample_data_le: data,
            };
            let cmp = blk.compress(allocator, _.compression) catch |e| return e;
            let chunk = Chunk {
                layer_index: 0,
                compressed_block: CompressedBlock { deep_scan_line: cmp },
            };
            defer chunk.deinit(allocator);

            bw.writeChunk(chunk) catch |e| return e;
        }

        return bw.finish();
    }

    /// Decode an OpenEXR 2.0 Deep Scanline byte buffer (with `A, B, G, R, Z` channels) into a `DeepRgbaImage`.
    pub static fn readFromSlice(
        allocator: std.mem.Allocator,
        data: []const u8,
        pedantic: bool,
    ): DeepRgbaImage ! ExrError {
        let br = BlockReader.fromSlice(allocator, data, pedantic) catch |e| return e;
        defer br.deinit();

        if (br.meta_data.headers.len == 0) return ExrError.InvalidHeader;
        const header = br.meta_data.headers[0];
        if (!header.deep || header.isTiled()) return ExrError.InvalidDeepData;

        const a_idx = header.channels.findIndex("A") orelse return ExrError.InvalidChannelList;
        const b_idx = header.channels.findIndex("B") orelse return ExrError.InvalidChannelList;
        const g_idx = header.channels.findIndex("G") orelse return ExrError.InvalidChannelList;
        const r_idx = header.channels.findIndex("R") orelse return ExrError.InvalidChannelList;
        const z_idx = header.channels.findIndex("Z") orelse return ExrError.InvalidChannelList;

        let img = DeepRgbaImage.init(allocator, header.layer_size, header.compression) catch |e| return e;
        errdefer img.deinit(allocator);

        while (true) {
            const maybe_chunk = br.nextChunk() catch |e| return e;
            if (c := maybe_chunk) {
                let chunk = c;
                defer chunk.deinit(allocator);
                if (chunk.compressed_block != .deep_scan_line) return ExrError.InvalidDeepData;

                let blk = DeepScanLineBlock.decompress(
                    allocator,
                    chunk.compressed_block.deep_scan_line,
                    header,
                    pedantic,
                ) catch |e| return e;
                defer blk.deinit(allocator);

                const rel_y = blk.y_coordinate - header.own_attributes.layer_position.y;
                if (rel_y < 0 || (rel_y as usize) >= header.layer_size.y) return ExrError.InvalidChunk;
                const y = rel_y as usize;
                const row_total = blk.sample_counts.totalSamples();
                if (row_total == 0) continue;

                // Compute channel byte offsets within this scanline
                let ch_offsets: [5]usize = [0; 5];
                let byte_cur: usize = 0;
                let ci: usize = 0;
                while (ci < header.channels.list.len) : (ci += 1) {
                    if (ci == a_idx) ch_offsets[0] = byte_cur;
                    if (ci == b_idx) ch_offsets[1] = byte_cur;
                    if (ci == g_idx) ch_offsets[2] = byte_cur;
                    if (ci == r_idx) ch_offsets[3] = byte_cur;
                    if (ci == z_idx) ch_offsets[4] = byte_cur;
                    byte_cur += row_total * header.channels.list[ci].sample_type.bytesPerSample();
                }

                let x: usize = 0;
                while (x < header.layer_size.x) : (x += 1) {
                    const start = blk.sample_counts.sampleStartAt(x);
                    const count = blk.sample_counts.sampleCountAt(x);
                    let k: usize = 0;
                    while (k < count) : (k += 1) {
                        const si = start + k;
                        const av = readDeepF32(blk.sample_data_le, ch_offsets[0] + si * 4);
                        const bv = readDeepF32(blk.sample_data_le, ch_offsets[1] + si * 4);
                        const gv = readDeepF32(blk.sample_data_le, ch_offsets[2] + si * 4);
                        const rv = readDeepF32(blk.sample_data_le, ch_offsets[3] + si * 4);
                        const zv = readDeepF32(blk.sample_data_le, ch_offsets[4] + si * 4);
                        img.addSample(allocator, x, y, DeepRgbaSample {
                            z: zv,
                            r: rv,
                            g: gv,
                            b: bv,
                            a: av,
                        }) catch |e| return e;
                    }
                }
            } else {
                break;
            }
        }

        return img;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.pixels.len) : (i += 1) {
            _.pixels[i].deinit(allocator);
        }
        if (_.pixels.len > 0) unsafe { allocator.free(_.pixels); }
        _.pixels = &[];
        _.resolution = Vec2Usize.zero();
    }
}

fn readDeepF32(buf: []const u8, offset: usize): f32 {
    if (offset + 4 > buf.len) return 0.0;
    const bits = std.mem.readInt(u32, buf[offset .. offset + 4][0..4], .little);
    return @bitCast(bits);
}
