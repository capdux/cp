// Fluent builder-style OpenEXR reader matching upstream `exr::prelude::read()`.
// Ported from crates.io/exr@1.74.3 `src/image/read/image.rs`, `layers.rs`, `any_channels.rs`.

const std = @import("std");
import { ExrError } from "../../error.cp";
import { readFileBytes } from "../../io.cp";
import { MetaData } from "../../meta/mod.cp";
import { ProgressCallback } from "../../block/reader.cp";
import { FlatImage, RgbaImage, RgbImage } from "../mod.cp";
import {
    ReadConfig,
    readMetaDataFromSlice,
    readFirstFlatLayerFromSlice,
    readAllFlatLayersFromSlice,
    readFirstRgbaLayerFromSlice,
    readFirstRgbLayerFromSlice,
} from "./mod.cp";
import {
    ChannelRequest,
    ExtractedChannels,
    readSpecificChannelsFromSlice,
    readSpecificChannelsFromNamedLayer,
} from "./specific_channels.cp";
import { MultiLevelLayer, readAllLevelsFromSlice } from "./levels.cp";

/// Fluent configuration builder for reading OpenEXR files or byte slices.
pub struct ReadBuilder {
    pub config: ReadConfig,
    pub layer_index: usize,

    /// Start building an OpenEXR read operation with default non-strict settings.
    pub static fn init(): ReadBuilder {
        return ReadBuilder {
            config: ReadConfig.default(),
            layer_index: 0,
        };
    }

    /// Enable strict OpenEXR specification checks during reading.
    pub fn pedantic(): ReadBuilder {
        return ReadBuilder {
            config: ReadConfig {
                pedantic: true,
                on_progress: _.config.on_progress,
            },
            layer_index: _.layer_index,
        };
    }

    /// Disable strict validation (accepts minor non-conformances in third-party EXR files).
    pub fn nonStrict(): ReadBuilder {
        return ReadBuilder {
            config: ReadConfig {
                pedantic: false,
                on_progress: _.config.on_progress,
            },
            layer_index: _.layer_index,
        };
    }

    /// Attach a progress callback receiving values in `0.0..=1.0`.
    pub fn withProgress(cb: ProgressCallback): ReadBuilder {
        return ReadBuilder {
            config: ReadConfig {
                pedantic: _.config.pedantic,
                on_progress: cb,
            },
            layer_index: _.layer_index,
        };
    }

    /// Select a specific layer (part) index for single-layer / multi-level reads.
    pub fn layer(index: usize): ReadBuilder {
        return ReadBuilder {
            config: _.config,
            layer_index: index,
        };
    }

    /// Parse only the `MetaData` (headers and attributes) from `data`.
    pub fn metaDataFromSlice(allocator: std.mem.Allocator, data: []const u8): MetaData ! ExrError {
        return readMetaDataFromSlice(allocator, data, _.config.pedantic);
    }

    /// Parse only the `MetaData` from a file at `path`.
    pub fn metaDataFromFile(allocator: std.mem.Allocator, path: []const u8): MetaData ! ExrError {
        const bytes = readFileBytes(allocator, path) catch |e| return e;
        defer { unsafe { allocator.free(bytes); } }
        return readMetaDataFromSlice(allocator, bytes, _.config.pedantic);
    }

    /// Read the first flat layer from `data`.
    pub fn firstFlatLayerFromSlice(allocator: std.mem.Allocator, data: []const u8): FlatImage ! ExrError {
        return readFirstFlatLayerFromSlice(allocator, data, _.config);
    }

    /// Read all flat layers from `data`.
    pub fn allFlatLayersFromSlice(allocator: std.mem.Allocator, data: []const u8): FlatImage ! ExrError {
        return readAllFlatLayersFromSlice(allocator, data, _.config);
    }

    /// Read the first layer as an `RgbaImage` from `data`.
    pub fn firstRgbaLayerFromSlice(allocator: std.mem.Allocator, data: []const u8): RgbaImage ! ExrError {
        return readFirstRgbaLayerFromSlice(allocator, data, _.config);
    }

    /// Read the first layer as an `RgbImage` from `data`.
    pub fn firstRgbLayerFromSlice(allocator: std.mem.Allocator, data: []const u8): RgbImage ! ExrError {
        return readFirstRgbLayerFromSlice(allocator, data, _.config);
    }

    /// Read specific named channels from the first layer of `data`.
    pub fn specificChannelsFromSlice(
        allocator: std.mem.Allocator,
        data: []const u8,
        requests: []const ChannelRequest,
    ): ExtractedChannels ! ExrError {
        return readSpecificChannelsFromSlice(allocator, data, requests, _.config);
    }

    /// Read specific named channels from a named part in a multi-part EXR slice.
    pub fn specificChannelsFromNamedLayer(
        allocator: std.mem.Allocator,
        data: []const u8,
        layer_name: []const u8,
        requests: []const ChannelRequest,
    ): ExtractedChannels ! ExrError {
        return readSpecificChannelsFromNamedLayer(allocator, data, layer_name, requests, _.config);
    }

    /// Read all mipmap/ripmap resolution levels of `_.layer_index` from `data`.
    pub fn allLevelsFromSlice(allocator: std.mem.Allocator, data: []const u8): MultiLevelLayer ! ExrError {
        return readAllLevelsFromSlice(allocator, data, _.layer_index, _.config.pedantic);
    }

    /// Read the first flat layer from a file at `path`.
    pub fn firstFlatLayerFromFile(allocator: std.mem.Allocator, path: []const u8): FlatImage ! ExrError {
        const bytes = readFileBytes(allocator, path) catch |e| return e;
        defer { unsafe { allocator.free(bytes); } }
        return readFirstFlatLayerFromSlice(allocator, bytes, _.config);
    }

    /// Read all flat layers from a file at `path`.
    pub fn allFlatLayersFromFile(allocator: std.mem.Allocator, path: []const u8): FlatImage ! ExrError {
        const bytes = readFileBytes(allocator, path) catch |e| return e;
        defer { unsafe { allocator.free(bytes); } }
        return readAllFlatLayersFromSlice(allocator, bytes, _.config);
    }

    /// Read the first RGBA layer from a file at `path`.
    pub fn firstRgbaLayerFromFile(allocator: std.mem.Allocator, path: []const u8): RgbaImage ! ExrError {
        const bytes = readFileBytes(allocator, path) catch |e| return e;
        defer { unsafe { allocator.free(bytes); } }
        return readFirstRgbaLayerFromSlice(allocator, bytes, _.config);
    }
}

/// Convenience entry point matching upstream `exr::prelude::read()`.
pub fn read(): ReadBuilder {
    return ReadBuilder.init();
}
