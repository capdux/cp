// YUV4MPEG2 (Y4M) frame encoding/decoding, JSON results serialization, and CLI argument parsing.
const std = @import("std");
import { Frame, FrameBuilder, ChromaSubsampling, assertPixelType } from "v-frame";
import { Rational32 } from "./math.cp";
import { SceneDetectionSpeed } from "./analyze/fast.cp";
import { DetectionOptions, DetectionResults, Y4mHeader, parseY4mHeader } from "./analyze/detector.cp";

/// Streaming YUV4MPEG2 (`.y4m`) memory buffer decoder.
pub const Y4mDecoder = struct {
    data: []const u8,
    pos: usize,
    header: Y4mHeader,
    frames_read: usize,

    pub static fn init(data: []const u8): !Y4mDecoder {
        const nl = std.mem.indexOfScalar(u8, data, '\n') orelse return error.InvalidY4mHeader;
        const header = parseY4mHeader(data[0..nl])?;
        return Y4mDecoder {
            data: data,
            pos: nl + 1,
            header: header,
            frames_read: 0,
        };
    }

    pub fn bytesPerFrame(): usize {
        const sample_bytes: usize = if (_.header.bit_depth > 8) 2 else 1;
        const y_bytes = _.header.width * _.header.height * sample_bytes;
        if (chroma_dims := _.header.chroma_sampling.chromaDimensions(_.header.width, _.header.height)) {
            const uv_bytes = chroma_dims.width * chroma_dims.height * sample_bytes;
            return y_bytes + 2 * uv_bytes;
        }
        return y_bytes;
    }

    /// Reads the next `Frame(T)` from the Y4M stream, returning `null` at EOF.
    pub fn readFrame(*_, comptime T: type, allocator: std.mem.Allocator): !((Frame(T))?) {
        assertPixelType(T);
        if (_.pos >= _.data.len) return null;

        // Expect "FRAME...\n" header line
        const rest = _.data[_.pos..];
        const nl = std.mem.indexOfScalar(u8, rest, '\n') orelse return error.UnexpectedEof;
        if (!std.mem.startsWith(u8, rest[0..nl], "FRAME")) return error.InvalidY4mFrame;
        _.pos += nl + 1;

        const needed = _.bytesPerFrame();
        if (_.pos + needed > _.data.len) return error.UnexpectedEof;
        const payload = _.data[_.pos .. _.pos + needed];
        _.pos += needed;

        const builder = FrameBuilder.new(_.header.width, _.header.height, _.header.chroma_sampling, _.header.bit_depth);
        let frame = builder.build(T, allocator)?;
        errdefer frame.deinit();

        const sample_bytes: usize = if (T == u8) 1 else 2;
        const y_w = _.header.width;
        const y_h = _.header.height;
        const y_stride = frame.y_plane.geometry().stride();
        const y_origin = frame.y_plane.geometry().dataOrigin();
        let y_dst = frame.y_plane.dataMut();

        let p_off: usize = 0;
        let r: usize = 0;
        while (r < y_h) {
            let c: usize = 0;
            while (c < y_w) {
                if (comptime T == u8) {
                    y_dst[y_origin + r * y_stride + c] = payload[p_off];
                } else {
                    y_dst[y_origin + r * y_stride + c] = std.mem.readInt(u16, payload[p_off .. p_off + 2][0..2], .little);
                }
                p_off += sample_bytes;
                c += 1;
            }
            r += 1;
        }

        if (frame.u_plane != null and frame.v_plane != null) {
            const cw = frame.u_plane.?.width();
            const ch = frame.u_plane.?.height();
            const u_stride = frame.u_plane.?.geometry().stride();
            const u_origin = frame.u_plane.?.geometry().dataOrigin();
            let u_dst = frame.u_plane.?.dataMut();
            let ur: usize = 0;
            while (ur < ch) {
                let uc: usize = 0;
                while (uc < cw) {
                    if (comptime T == u8) {
                        u_dst[u_origin + ur * u_stride + uc] = payload[p_off];
                    } else {
                        u_dst[u_origin + ur * u_stride + uc] = std.mem.readInt(u16, payload[p_off .. p_off + 2][0..2], .little);
                    }
                    p_off += sample_bytes;
                    uc += 1;
                }
                ur += 1;
            }

            const v_stride = frame.v_plane.?.geometry().stride();
            const v_origin = frame.v_plane.?.geometry().dataOrigin();
            let v_dst = frame.v_plane.?.dataMut();
            let vr: usize = 0;
            while (vr < ch) {
                let vc: usize = 0;
                while (vc < cw) {
                    if (comptime T == u8) {
                        v_dst[v_origin + vr * v_stride + vc] = payload[p_off];
                    } else {
                        v_dst[v_origin + vr * v_stride + vc] = std.mem.readInt(u16, payload[p_off .. p_off + 2][0..2], .little);
                    }
                    p_off += sample_bytes;
                    vc += 1;
                }
                vr += 1;
            }
        }

        _.frames_read += 1;
        return frame;
    }
};

/// Encodes a slice of `v-frame` `Frame(T)` frames into a complete YUV4MPEG2 byte buffer.
pub fn encodeY4m(
    comptime T: type,
    allocator: std.mem.Allocator,
    frames: []const Frame(T),
    fps: Rational32,
): ![]u8 {
    assertPixelType(T);
    if (frames.len == 0) return error.EmptyInput;
    const first = &frames[0];
    const w = first.y_plane.width();
    const h = first.y_plane.height();
    const cs = first.subsampling;
    const bd = first.bit_depth;

    const cs_tag: []const u8 = switch (cs) {
        .Yuv420 => if (bd == 10) "420p10" else "420",
        .Yuv422 => if (bd == 10) "422p10" else "422",
        .Yuv444 => if (bd == 10) "444p10" else "444",
        .Monochrome => "mono",
    };

    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let hdr_buf: [128]u8 = undefined;
    const hdr = std.fmt.bufPrint(
        &hdr_buf,
        "YUV4MPEG2 W{d} H{d} F{d}:{d} Ip C{s}\n",
        .{ w, h, fps.numer, fps.denom, cs_tag },
    )?;
    out.appendSlice(allocator, hdr)?;

    for (f in frames) {
        out.appendSlice(allocator, "FRAME\n")?;
        const y_s = f.y_plane.geometry().stride();
        const y_o = f.y_plane.geometry().dataOrigin();
        const y_d = f.y_plane.data();
        let r: usize = 0;
        while (r < h) {
            let c: usize = 0;
            while (c < w) {
                if (comptime T == u8) {
                    out.append(allocator, y_d[y_o + r * y_s + c])?;
                } else {
                    let b2: [2]u8 = undefined;
                    std.mem.writeInt(u16, &b2, y_d[y_o + r * y_s + c], .little);
                    out.appendSlice(allocator, &b2)?;
                }
                c += 1;
            }
            r += 1;
        }
        if (f.u_plane != null and f.v_plane != null) {
            const u_p = &f.u_plane.?;
            const v_p = &f.v_plane.?;
            const cw = u_p.width();
            const ch = u_p.height();
            let ur: usize = 0;
            while (ur < ch) {
                let uc: usize = 0;
                while (uc < cw) {
                    const val = u_p.pixel(uc, ur).?;
                    if (comptime T == u8) {
                        out.append(allocator, val)?;
                    } else {
                        let b2: [2]u8 = undefined;
                        std.mem.writeInt(u16, &b2, val, .little);
                        out.appendSlice(allocator, &b2)?;
                    }
                    uc += 1;
                }
                ur += 1;
            }
            let vr: usize = 0;
            while (vr < ch) {
                let vc: usize = 0;
                while (vc < cw) {
                    const val = v_p.pixel(vc, vr).?;
                    if (comptime T == u8) {
                        out.append(allocator, val)?;
                    } else {
                        let b2: [2]u8 = undefined;
                        std.mem.writeInt(u16, &b2, val, .little);
                        out.appendSlice(allocator, &b2)?;
                    }
                    vc += 1;
                }
                vr += 1;
            }
        }
    }

    return out.toOwnedSlice(allocator);
}

/// Serializes `DetectionResults` into JSON matching upstream `av-scenechange --output` format.
pub fn serializeResultsJson(allocator: std.mem.Allocator, results: *const DetectionResults): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    out.appendSlice(allocator, "{\"scene_changes\":[")?;
    let i: usize = 0;
    while (i < results.scene_changes.items.len) {
        if (i > 0) out.append(allocator, ',')?;
        let num_buf: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&num_buf, "{d}", .{results.scene_changes.items[i]})?;
        out.appendSlice(allocator, s)?;
        i += 1;
    }
    let tail_buf: [64]u8 = undefined;
    const tail = std.fmt.bufPrint(&tail_buf, "],\"frame_count\":{d}}}", .{results.frame_count})?;
    out.appendSlice(allocator, tail)?;
    return out.toOwnedSlice(allocator);
}

/// Parsed CLI configuration corresponding to upstream `av-scenechange` binary flags.
pub const CliConfig = struct {
    input_path: []const u8,
    output_path: ([]const u8)?,
    speed_mode: SceneDetectionSpeed,
    no_flash_detection: bool,
    min_scenecut: usize?,
    max_scenecut: usize?,
    frame_limit: usize?,

    pub static fn default(input_path: []const u8): CliConfig {
        return CliConfig {
            input_path: input_path,
            output_path: null,
            speed_mode: .Standard,
            no_flash_detection: false,
            min_scenecut: null,
            max_scenecut: null,
            frame_limit: null,
        };
    }

    pub fn toDetectionOptions(): DetectionOptions {
        return DetectionOptions {
            analysis_speed: _.speed_mode,
            detect_flashes: !_.no_flash_detection,
            min_scenecut_distance: _.min_scenecut,
            max_scenecut_distance: _.max_scenecut,
            lookahead_distance: 5,
        };
    }

    /// Parses CLI flag arguments matching `av-scenechange` (`-s`, `--no-flash-detection`, `--min-scenecut`, `--max-scenecut`, `--limit`, `-o`).
    pub static fn parseArgs(args: []const []const u8): !CliConfig {
        let cfg = CliConfig.default("");
        let i: usize = 0;
        while (i < args.len) {
            const arg = args[i];
            if (std.mem.eql(u8, arg, "-s") or std.mem.eql(u8, arg, "--speed")) {
                if (i + 1 >= args.len) return error.MissingArgument;
                i += 1;
                if (std.mem.eql(u8, args[i], "0")) {
                    cfg.speed_mode = .Standard;
                } else if (std.mem.eql(u8, args[i], "1")) {
                    cfg.speed_mode = .Fast;
                } else {
                    return error.InvalidSpeedMode;
                }
            } else if (std.mem.eql(u8, arg, "--no-flash-detection")) {
                cfg.no_flash_detection = true;
            } else if (std.mem.eql(u8, arg, "--min-scenecut")) {
                if (i + 1 >= args.len) return error.MissingArgument;
                i += 1;
                cfg.min_scenecut = std.fmt.parseInt(usize, args[i], 10) catch return error.InvalidArgument;
            } else if (std.mem.eql(u8, arg, "--max-scenecut")) {
                if (i + 1 >= args.len) return error.MissingArgument;
                i += 1;
                cfg.max_scenecut = std.fmt.parseInt(usize, args[i], 10) catch return error.InvalidArgument;
            } else if (std.mem.eql(u8, arg, "--limit")) {
                if (i + 1 >= args.len) return error.MissingArgument;
                i += 1;
                cfg.frame_limit = std.fmt.parseInt(usize, args[i], 10) catch return error.InvalidArgument;
            } else if (std.mem.eql(u8, arg, "-o") or std.mem.eql(u8, arg, "--output")) {
                if (i + 1 >= args.len) return error.MissingArgument;
                i += 1;
                cfg.output_path = args[i];
            } else if (arg.len > 0 and arg[0] != '-') {
                cfg.input_path = arg;
            }
            i += 1;
        }
        return cfg;
    }
};
