// Image Generation (generateImage, size/aspect-ratio helpers, batching)
// (1:1 port of ai@7.1.1 src/generate-image/*).

import { AIError, noImageGeneratedError } from "./errors.cp";
import {
    ImageModelV2,
    ImageModelV2CallOptions,
    GeneratedFile,
    CallWarning,
    ProviderMetadata,
    ResponseMetadata,
} from "./types.cp";
import { HeaderPair, indexOfChar } from "./util.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

pub struct ImageSize {
    width: u32 = 1024,
    height: u32 = 1024,

    pub fn format(allocator: std.mem.Allocator): !string {
        return try std.fmt.allocPrint(allocator, "{d}x{d}", .{ _.width, _.height });
    }

    pub fn aspectRatioValue(): f64 {
        if (_.height == 0) return 1.0;
        return @as(f64, @floatFromInt(_.width)) / @as(f64, @floatFromInt(_.height));
    }

    pub fn pixelCount(): u64 {
        return @as(u64, _.width) * @as(u64, _.height);
    }
}

pub fn parseImageSize(s: string): ImageSize? {
    let sep = indexOfChar(s, 'x') orelse indexOfChar(s, 'X');
    if (sep == null) return null;
    let idx = sep.?;
    let w = std.fmt.parseInt(u32, s[0..idx], 10) catch return null;
    let h = std.fmt.parseInt(u32, s[idx + 1 ..], 10) catch return null;
    if (w == 0 || h == 0) return null;
    return ImageSize{ width: w, height: h };
}

pub struct AspectRatio {
    width_ratio: u32 = 1,
    height_ratio: u32 = 1,

    pub fn format(allocator: std.mem.Allocator): !string {
        return try std.fmt.allocPrint(allocator, "{d}:{d}", .{ _.width_ratio, _.height_ratio });
    }

    pub fn toSizeForWidth(target_width: u32): ImageSize {
        if (_.width_ratio == 0) return ImageSize{ width: target_width, height: target_width };
        let h: u32 = @intCast((@as(u64, target_width) * @as(u64, _.height_ratio)) / @as(u64, _.width_ratio));
        return ImageSize{ width: target_width, height: if (h == 0) 1 else h };
    }
}

pub fn parseAspectRatio(s: string): AspectRatio? {
    let sep = indexOfChar(s, ':');
    if (sep == null) return null;
    let idx = sep.?;
    let wr = std.fmt.parseInt(u32, s[0..idx], 10) catch return null;
    let hr = std.fmt.parseInt(u32, s[idx + 1 ..], 10) catch return null;
    if (wr == 0 || hr == 0) return null;
    return AspectRatio{ width_ratio: wr, height_ratio: hr };
}

pub struct GenerateImageOptions {
    model: ImageModelV2,
    prompt: string,
    n: usize = 1,
    max_images_per_call: usize? = null,
    size: string = "",
    aspect_ratio: string = "",
    seed: i64? = null,
    max_retries: usize = 2,
    headers: []const HeaderPair = [],
    provider_options: ProviderMetadata = ProviderMetadata.empty(),
    abort_signal: AbortSignal? = null,
}

pub struct GenerateImageResult {
    image: GeneratedFile? = null,
    images: []const GeneratedFile = [],
    warnings: []const CallWarning = [],
    responses: []const ResponseMetadata = [],
    provider_metadata: ProviderMetadata = ProviderMetadata.empty(),
    err_info: AIError? = null,
}

pub fn generateImage(allocator: std.mem.Allocator, opts: GenerateImageOptions): !GenerateImageResult {
    if (sig := opts.abort_signal) {
        try sig.checkAborted();
    }
    let gen_fn = opts.model.do_generate;
    if (gen_fn == null) {
        return GenerateImageResult{
            err_info: noImageGeneratedError("Image model does not implement do_generate.", ""),
        };
    }

    let total_requested = if (opts.n == 0) 1 else opts.n;
    let per_call = opts.max_images_per_call orelse opts.model.max_images_per_call;
    if (per_call == 0) per_call = 1;

    let all_images = std.ArrayListUnmanaged(GeneratedFile).empty;
    errdefer all_images.deinit(allocator);
    let all_warnings = std.ArrayListUnmanaged(CallWarning).empty;
    errdefer all_warnings.deinit(allocator);
    let all_responses = std.ArrayListUnmanaged(ResponseMetadata).empty;
    errdefer all_responses.deinit(allocator);
    let last_meta = ProviderMetadata.empty();

    let remaining = total_requested;
    while (remaining > 0) {
        if (sig := opts.abort_signal) {
            try sig.checkAborted();
        }
        let batch_n = if (remaining < per_call) remaining else per_call;
        let res = try gen_fn.?(allocator, opts.model.ctx_id, ImageModelV2CallOptions{
            prompt: opts.prompt,
            n: batch_n,
            size: opts.size,
            aspect_ratio: opts.aspect_ratio,
            seed: opts.seed,
            headers: opts.headers,
            provider_options: opts.provider_options,
        });
        if (ei := res.err_info) {
            return GenerateImageResult{
                images: try all_images.toOwnedSlice(allocator),
                warnings: try all_warnings.toOwnedSlice(allocator),
                responses: try all_responses.toOwnedSlice(allocator),
                err_info: ei,
            };
        }
        for (raw_bytes of res.images_bytes) {
            let gf = try GeneratedFile.fromBytes(allocator, raw_bytes, res.media_type);
            try all_images.append(allocator, gf);
        }
        for (b64 of res.images_base64) {
            let gf = try GeneratedFile.fromBase64(allocator, b64, res.media_type);
            try all_images.append(allocator, gf);
        }
        for (w of res.warnings) {
            try all_warnings.append(allocator, w);
        }
        try all_responses.append(allocator, res.response);
        last_meta = res.provider_metadata;
        remaining -= batch_n;
    }

    let owned_images = try all_images.toOwnedSlice(allocator);
    if (owned_images.len == 0) {
        return GenerateImageResult{
            warnings: try all_warnings.toOwnedSlice(allocator),
            responses: try all_responses.toOwnedSlice(allocator),
            err_info: noImageGeneratedError("No images returned by image model.", ""),
        };
    }

    return GenerateImageResult{
        image: owned_images[0],
        images: owned_images,
        warnings: try all_warnings.toOwnedSlice(allocator),
        responses: try all_responses.toOwnedSlice(allocator),
        provider_metadata: last_meta,
    };
}
