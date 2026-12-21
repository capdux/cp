// Specific-channel extraction reader for OpenEXR images (required & optional named channels).
// Ported from crates.io/exr@1.74.3 `src/image/read/specific_channels.rs`.

const std = @import("std");
import { ExrError } from "../../error.cp";
import { Vec2Usize } from "../../math.cp";
import { Text, SampleType } from "../../meta/attribute.cp";
import { FlatImage, Layer } from "../mod.cp";
import { ReadConfig, readFirstFlatLayerFromSlice, readAllFlatLayersFromSlice } from "./mod.cp";

/// Specification for one requested channel during specific-channel reading.
pub struct ChannelRequest {
    /// Exact or case-insensitive channel name to match (e.g. `"R"`, `"Z"`, `"diffuse.R"`).
    pub name: []const u8,
    /// When `true`, reading fails with `ExrError.InvalidChannelList` if this channel is absent.
    pub required: bool,
    /// Fallback fill value when `required == false` and the channel is missing from the file.
    pub default_value: f32,
    /// When `true`, fall back to ASCII case-insensitive matching if exact match fails.
    pub case_insensitive: bool,

    pub static fn requiredChannel(name: []const u8): ChannelRequest {
        return ChannelRequest {
            name: name,
            required: true,
            default_value: 0.0,
            case_insensitive: true,
        };
    }

    pub static fn optionalChannel(name: []const u8, default_value: f32): ChannelRequest {
        return ChannelRequest {
            name: name,
            required: false,
            default_value: default_value,
            case_insensitive: true,
        };
    }
}

/// Single extracted channel buffer normalized to `f32`.
pub struct ExtractedChannel {
    pub name: Text,
    pub found_in_file: bool,
    pub source_sample_type: SampleType?,
    pub samples: []f32,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.name.deinit(allocator);
        if (_.samples.len > 0) unsafe { allocator.free(_.samples); }
        _.samples = &[];
    }
}

/// Result of extracting a specific ordered set of channels from an OpenEXR layer.
pub struct ExtractedChannels {
    pub resolution: Vec2Usize,
    pub channels: []ExtractedChannel,

    pub fn channelCount(): usize {
        return _.channels.len;
    }

    pub fn find(name: []const u8): ExtractedChannel? {
        for (ch of _.channels) {
            if (ch.name.eqlSlice(name)) return ch;
        }
        return null;
    }

    /// Sample channel `channel_idx` at pixel `(x, y)`.
    pub fn sampleAt(channel_idx: usize, x: usize, y: usize): f32 {
        return _.channels[channel_idx].samples[y * _.resolution.x + x];
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.channels.len) : (i += 1) {
            _.channels[i].deinit(allocator);
        }
        if (_.channels.len > 0) unsafe { allocator.free(_.channels); }
        _.channels = &[];
        _.resolution = Vec2Usize.zero();
    }
}

/// Extract requested channels from a decoded `Layer`, converting all samples to `f32`.
pub fn extractSpecificChannelsFromLayer(
    allocator: std.mem.Allocator,
    layer: Layer,
    requests: []const ChannelRequest,
): ExtractedChannels ! ExrError {
    const pixel_count = layer.size.area();
    let out = unsafe { allocator.alloc(ExtractedChannel, requests.len) } catch return ExrError.OutOfMemory;
    let built: usize = 0;
    errdefer {
        let j: usize = 0;
        while (j < built) : (j += 1) out[j].deinit(allocator);
        unsafe { allocator.free(out); }
    }

    while (built < requests.len) : (built += 1) {
        const req = requests[built];
        let matched_idx = layer.channel_data.findIndex(req.name);
        if (matched_idx == null && req.case_insensitive) {
            matched_idx = layer.channel_data.findIndexCaseInsensitive(req.name);
        }

        if (idx := matched_idx) {
            const src_ch = layer.channel_data.list[idx];
            const f32_buf = src_ch.sample_data.toF32Slice(allocator) catch |e| return e;
            errdefer { unsafe { allocator.free(f32_buf); } }
            const ch_name = Text.fromSlice(allocator, req.name) catch |e| return e;
            out[built] = ExtractedChannel {
                name: ch_name,
                found_in_file: true,
                source_sample_type: src_ch.sample_data.sampleType(),
                samples: f32_buf,
            };
        } else {
            if (req.required) return ExrError.InvalidChannelList;
            let fill_buf = unsafe { allocator.alloc(f32, pixel_count) } catch return ExrError.OutOfMemory;
            errdefer { unsafe { allocator.free(fill_buf); } }
            @memset(fill_buf, req.default_value);
            const ch_name = Text.fromSlice(allocator, req.name) catch |e| return e;
            out[built] = ExtractedChannel {
                name: ch_name,
                found_in_file: false,
                source_sample_type: null,
                samples: fill_buf,
            };
        }
    }

    return ExtractedChannels {
        resolution: layer.size,
        channels: out,
    };
}

/// Read specific named channels from the first layer of an in-memory OpenEXR byte slice.
pub fn readSpecificChannelsFromSlice(
    allocator: std.mem.Allocator,
    data: []const u8,
    requests: []const ChannelRequest,
    config: ReadConfig,
): ExtractedChannels ! ExrError {
    let flat = readFirstFlatLayerFromSlice(allocator, data, config) catch |e| return e;
    defer flat.deinit(allocator);
    return extractSpecificChannelsFromLayer(allocator, flat.layers[0], requests);
}

/// Read specific named channels from a named layer (part) in a multi-part OpenEXR byte slice.
pub fn readSpecificChannelsFromNamedLayer(
    allocator: std.mem.Allocator,
    data: []const u8,
    layer_name: []const u8,
    requests: []const ChannelRequest,
    config: ReadConfig,
): ExtractedChannels ! ExrError {
    let flat = readAllFlatLayersFromSlice(allocator, data, config) catch |e| return e;
    defer flat.deinit(allocator);

    for (layer of flat.layers) {
        if (ln := layer.attributes.layer_name) {
            if (ln.eqlSlice(layer_name)) {
                return extractSpecificChannelsFromLayer(allocator, layer, requests);
            }
        }
    }
    return ExrError.InvalidHeader;
}
