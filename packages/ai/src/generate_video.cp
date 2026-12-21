// Video Generation (generateVideo, GeneratedVideoFile, resolution & duration helpers)
// (1:1 port of ai@7.1.1 src/generate-video/*).

import { AIError, noVideoGeneratedError } from "./errors.cp";
import {
    VideoModelV2,
    VideoModelV2CallOptions,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
} from "./types.cp";
import { HeaderPair, encodeBase64, detectMediaType, indexOfChar } from "./util.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

pub struct VideoResolution {
    width: u32 = 1280,
    height: u32 = 720,

    pub fn format(allocator: std.mem.Allocator): !string {
        return try std.fmt.allocPrint(allocator, "{d}x{d}", .{ _.width, _.height });
    }
}

pub fn parseVideoResolution(s: string): VideoResolution? {
    let sep = indexOfChar(s, 'x') orelse indexOfChar(s, 'X');
    if (sep == null) return null;
    let idx = sep.?;
    let w = std.fmt.parseInt(u32, s[0..idx], 10) catch return null;
    let h = std.fmt.parseInt(u32, s[idx + 1 ..], 10) catch return null;
    if (w == 0 || h == 0) return null;
    return VideoResolution{ width: w, height: h };
}

pub struct GeneratedVideoFile {
    base64_data: string = "",
    bytes: []const u8 = [],
    media_type: string = "video/mp4",
    duration_seconds: f64 = 5.0,
    fps: u32 = 24,
    width: u32 = 1280,
    height: u32 = 720,

    pub fn estimatedFrameCount(): u64 {
        let frames_f = _.duration_seconds * @as(f64, @floatFromInt(_.fps));
        if (frames_f < 0.0) return 0;
        return @intFromFloat(frames_f + 0.5);
    }

    pub fn byteLen(): usize {
        return _.bytes.len;
    }
}

pub struct GenerateVideoOptions {
    model: VideoModelV2,
    prompt: string,
    n: usize = 1,
    aspect_ratio: string = "16:9",
    resolution: string = "1280x720",
    duration_seconds: f64 = 5.0,
    fps: u32 = 24,
    seed: i64? = null,
    max_retries: usize = 2,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
}

pub struct GenerateVideoResult {
    video: GeneratedVideoFile? = null,
    videos: []const GeneratedVideoFile = [],
    warnings: []const CallWarning = [],
    responses: []const ResponseMetadata = [],
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub fn generateVideo(allocator: std.mem.Allocator, opts: GenerateVideoOptions): !GenerateVideoResult {
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }
    let gen_fn = opts.model.do_generate;
    if (gen_fn == null) {
        return GenerateVideoResult{
            err_info: noVideoGeneratedError("Video model does not implement do_generate."),
        };
    }

    let res = try gen_fn.?(allocator, opts.model.ctx_id, VideoModelV2CallOptions{
        prompt: opts.prompt,
        n: if (opts.n == 0) 1 else opts.n,
        aspect_ratio: opts.aspect_ratio,
        resolution: opts.resolution,
        duration_seconds: opts.duration_seconds,
        fps: opts.fps,
        seed: opts.seed,
        headers: opts.headers,
        provider_options: opts.provider_options,
    });
    if (ei := res.err_info) {
        return GenerateVideoResult{ err_info: ei };
    }
    if (res.videos_bytes.len == 0) {
        return GenerateVideoResult{
            warnings: res.warnings,
            err_info: noVideoGeneratedError("No videos returned by video model."),
        };
    }

    let parsed_res = parseVideoResolution(opts.resolution) orelse VideoResolution{};
    let videos = try unsafe { allocator.alloc(GeneratedVideoFile, res.videos_bytes.len) };
    let i: usize = 0;
    while (i < res.videos_bytes.len) {
        let raw = res.videos_bytes[i];
        let b64 = try encodeBase64(allocator, raw);
        let mt = if (res.media_type.len > 0) res.media_type else detectMediaType(raw);
        videos[i] = GeneratedVideoFile{
            base64_data: b64,
            bytes: raw,
            media_type: mt,
            duration_seconds: res.duration_seconds,
            fps: res.fps,
            width: parsed_res.width,
            height: parsed_res.height,
        };
        i += 1;
    }

    let responses = try unsafe { allocator.alloc(ResponseMetadata, 1) };
    responses[0] = res.response;

    return GenerateVideoResult{
        video: videos[0],
        videos: videos,
        warnings: res.warnings,
        responses: responses,
        provider_metadata: res.provider_metadata,
    };
}
