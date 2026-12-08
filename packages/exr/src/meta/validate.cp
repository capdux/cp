// Detailed OpenEXR 2.x metadata validation, compatibility diagnostics, and summary inspection.
// Ported and extended from crates.io/exr@1.74.3 `src/meta/mod.rs` and `src/meta/header.rs`.

const std = @import("std");
import { ExrError, checkedMulUsize } from "../error.cp";
import { Vec2Usize, Vec2I32, RoundingMode } from "../math.cp";
import {
    Text,
    IntegerBounds,
    Compression,
    LineOrder,
    LevelMode,
    SampleType,
    ChannelDescription,
    ChannelList,
    TileDescription,
    MAX_TEXT_LEN_SHORT,
    MAX_TEXT_LEN_LONG,
} from "./attribute.cp";
import { Header, BlockDescription } from "./header.cp";
import { MetaData, Requirements, computeLevelCount, computeLevelSize } from "./mod.cp";

/// Severity of a metadata validation finding.
pub enum ValidationSeverity: u8 {
    warning = 0,
    err = 1,
}

/// Specific OpenEXR specification rule code for structured validation reporting.
pub enum ValidationCode: u16 {
    empty_headers = 1,
    invalid_data_window = 2,
    invalid_display_window = 3,
    empty_channel_list = 4,
    duplicate_channel_name = 5,
    unsorted_channel_list = 6,
    invalid_channel_sampling = 7,
    subsampling_not_allowed = 8,
    unsupported_deep_compression = 9,
    invalid_tile_size = 10,
    invalid_line_order = 11,
    missing_multipart_name = 12,
    duplicate_multipart_name = 13,
    non_finite_pixel_aspect = 14,
    non_finite_screen_window = 15,
    invalid_preview_size = 16,
    chunk_count_mismatch = 17,
    name_exceeds_short_limit = 18,
    name_exceeds_long_limit = 19,
    deep_version_unsupported = 20,
    invalid_dwa_level = 21,
    conflicting_version_flags = 22,
}

/// A single validation issue discovered while inspecting a `Header` or `MetaData`.
pub struct ValidationIssue {
    pub severity: ValidationSeverity,
    pub code: ValidationCode,
    pub layer_index: usize?,
    pub message: []const u8,
}

/// Collection of all warnings and errors produced by `validateMetaDataDetailed`.
pub struct ValidationReport {
    pub issues: std.ArrayListUnmanaged(ValidationIssue),

    pub static fn init(): ValidationReport {
        return ValidationReport {
            issues: std.ArrayListUnmanaged(ValidationIssue).empty,
        };
    }

    pub fn addError(*_, allocator: std.mem.Allocator, code: ValidationCode, layer: usize?, msg: []const u8): void ! ExrError {
        _.issues.append(allocator, ValidationIssue {
            severity: .err,
            code: code,
            layer_index: layer,
            message: msg,
        }) catch return ExrError.OutOfMemory;
    }

    pub fn addWarning(*_, allocator: std.mem.Allocator, code: ValidationCode, layer: usize?, msg: []const u8): void ! ExrError {
        _.issues.append(allocator, ValidationIssue {
            severity: .warning,
            code: code,
            layer_index: layer,
            message: msg,
        }) catch return ExrError.OutOfMemory;
    }

    pub fn errorCount(): usize {
        let count: usize = 0;
        for (it of _.issues.items) {
            if (it.severity == .err) count += 1;
        }
        return count;
    }

    pub fn warningCount(): usize {
        let count: usize = 0;
        for (it of _.issues.items) {
            if (it.severity == .warning) count += 1;
        }
        return count;
    }

    pub fn isValid(): bool {
        return _.errorCount() == 0;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.issues.deinit(allocator);
    }
}

/// Summary statistics computed across all headers of an OpenEXR file.
pub struct MetaDataSummary {
    pub part_count: usize,
    pub total_chunks: usize,
    pub total_channels: usize,
    pub total_pixels: usize,
    pub estimated_uncompressed_bytes: usize,
    pub has_tiled_parts: bool,
    pub has_scanline_parts: bool,
    pub has_deep_parts: bool,
    pub has_mipmaps: bool,
    pub has_ripmaps: bool,
    pub requires_long_names: bool,
}

/// Compute high-level summary statistics for `meta`.
pub fn inspectMetaDataSummary(meta: MetaData): MetaDataSummary {
    let summary = MetaDataSummary {
        part_count: meta.headers.len,
        total_chunks: 0,
        total_channels: 0,
        total_pixels: 0,
        estimated_uncompressed_bytes: 0,
        has_tiled_parts: false,
        has_scanline_parts: false,
        has_deep_parts: false,
        has_mipmaps: false,
        has_ripmaps: false,
        requires_long_names: meta.requirements.has_long_names,
    };

    for (h of meta.headers) {
        summary.total_chunks += h.computeChunkCount();
        summary.total_channels += h.channels.len();
        const px = h.layer_size.area();
        summary.total_pixels += px;
        summary.estimated_uncompressed_bytes += px * h.channels.bytes_per_pixel;
        if (h.deep) summary.has_deep_parts = true;
        if (h.hasLongNames()) summary.requires_long_names = true;

        switch (h.blocks) {
            .scan_lines => summary.has_scanline_parts = true,
            .tiles => |td| {
                summary.has_tiled_parts = true;
                if (td.level_mode == .mip_map) summary.has_mipmaps = true;
                if (td.level_mode == .rip_map) summary.has_ripmaps = true;
            },
        }
    }

    return summary;
}

/// Validate a single `Header` in detail, appending all errors and warnings into `report`.
pub fn validateHeaderDetailed(
    allocator: std.mem.Allocator,
    header: Header,
    layer_index: usize,
    is_multilayer: bool,
    allow_long_names: bool,
    report: *ValidationReport,
): void ! ExrError {
    const max_name_len = if (allow_long_names) MAX_TEXT_LEN_LONG else MAX_TEXT_LEN_SHORT;

    // 1. Data window and display window
    if (header.layer_size.x == 0 || header.layer_size.y == 0) {
        report.addError(allocator, .invalid_data_window, layer_index, "dataWindow has zero width or height") catch |e| return e;
    } else {
        const dw = header.dataWindow();
        dw.validate(null) catch {
            report.addError(allocator, .invalid_data_window, layer_index, "dataWindow overflows i32 bounds") catch |e| return e;
        };
    }

    header.shared_attributes.display_window.validate(null) catch {
        report.addError(allocator, .invalid_display_window, layer_index, "displayWindow has invalid bounds") catch |e| return e;
    };

    // 2. Pixel aspect ratio and screen window
    if (!std.math.isFinite(header.shared_attributes.pixel_aspect) || header.shared_attributes.pixel_aspect <= 0.0) {
        report.addError(allocator, .non_finite_pixel_aspect, layer_index, "pixelAspectRatio must be positive and finite") catch |e| return e;
    }
    if (!std.math.isFinite(header.own_attributes.screen_window_width)) {
        report.addError(allocator, .non_finite_screen_window, layer_index, "screenWindowWidth must be finite") catch |e| return e;
    }

    // 3. Channel list validation
    if (header.channels.list.len == 0) {
        report.addError(allocator, .empty_channel_list, layer_index, "channel list must not be empty") catch |e| return e;
    } else {
        const allow_sampling = !header.isTiled() && !header.deep && header.compression.supportsSubsampling();
        let i: usize = 0;
        while (i < header.channels.list.len) : (i += 1) {
            const ch = header.channels.list[i];
            if (ch.name.len() > MAX_TEXT_LEN_LONG) {
                report.addError(allocator, .name_exceeds_long_limit, layer_index, "channel name exceeds 255 bytes") catch |e| return e;
            } else if (ch.name.len() > max_name_len) {
                report.addWarning(allocator, .name_exceeds_short_limit, layer_index, "channel name requires long_names flag") catch |e| return e;
            }

            if (ch.sampling.x == 0 || ch.sampling.y == 0) {
                report.addError(allocator, .invalid_channel_sampling, layer_index, "channel sampling factor must be >= 1") catch |e| return e;
            } else if (!allow_sampling && (ch.sampling.x != 1 || ch.sampling.y != 1)) {
                report.addError(allocator, .subsampling_not_allowed, layer_index, "subsampling is not allowed for tiled, deep, or B44/DWA images") catch |e| return e;
            }

            if (i > 0) {
                const ord = header.channels.list[i - 1].name.order(ch.name);
                if (ord == .eq) {
                    report.addError(allocator, .duplicate_channel_name, layer_index, "duplicate channel name in header") catch |e| return e;
                } else if (ord == .gt) {
                    report.addWarning(allocator, .unsorted_channel_list, layer_index, "channels are not sorted lexicographically") catch |e| return e;
                }
            }
        }
    }

    // 4. Compression and deep data rules
    if (header.deep) {
        if (!header.compression.supportsDeepData()) {
            report.addError(allocator, .unsupported_deep_compression, layer_index, "deep data only supports uncompressed, RLE, or ZIPS compression") catch |e| return e;
        }
        if (ver := header.deep_data_version) {
            if (ver != 1) {
                report.addError(allocator, .deep_version_unsupported, layer_index, "deep data version must be 1") catch |e| return e;
            }
        }
    }

    // 5. Tile description & line order
    if (td := header.blocks.tileDescription()) {
        td.validate() catch {
            report.addError(allocator, .invalid_tile_size, layer_index, "tile dimensions must be positive u32 values") catch |e| return e;
        };
    } else {
        if (header.line_order == .unspecified) {
            report.addError(allocator, .invalid_line_order, layer_index, "scanline images cannot use random/unspecified lineOrder") catch |e| return e;
        }
    }

    // 6. Multi-part name & chunk count
    if (is_multilayer && header.own_attributes.layer_name == null) {
        report.addError(allocator, .missing_multipart_name, layer_index, "multi-part header requires a 'name' attribute") catch |e| return e;
    }

    const expected_chunks = header.computeChunkCount();
    if (header.chunk_count != expected_chunks) {
        report.addWarning(allocator, .chunk_count_mismatch, layer_index, "header chunkCount differs from computed chunk count") catch |e| return e;
    }

    // 7. Optional preview & DWA compression level
    if (p := header.own_attributes.preview) {
        p.validate() catch {
            report.addError(allocator, .invalid_preview_size, layer_index, "preview pixel_data length does not match width * height * 4") catch |e| return e;
        };
    }

    if (dwa_lvl := header.own_attributes.dwa_compression_level) {
        if (!std.math.isFinite(dwa_lvl) || dwa_lvl < 0.0) {
            report.addWarning(allocator, .invalid_dwa_level, layer_index, "dwaCompressionLevel should be finite and non-negative") catch |e| return e;
        }
    }
}

/// Run full OpenEXR 2.x specification validation on `meta`, returning a `ValidationReport`.
pub fn validateMetaDataDetailed(
    allocator: std.mem.Allocator,
    meta: MetaData,
): ValidationReport ! ExrError {
    let report = ValidationReport.init();
    errdefer report.deinit(allocator);

    if (meta.headers.len == 0) {
        report.addError(allocator, .empty_headers, null, "OpenEXR file must contain at least one header") catch |e| return e;
        return report;
    }

    // Check version flag consistency
    if (meta.requirements.is_single_layer_and_tiled &&
        (meta.requirements.is_multilayer || meta.requirements.has_deep_data))
    {
        report.addError(allocator, .conflicting_version_flags, null, "single-tiled flag cannot be combined with multipart or deep flags") catch |e| return e;
    }

    const is_multi = meta.headers.len > 1;
    let i: usize = 0;
    while (i < meta.headers.len) : (i += 1) {
        validateHeaderDetailed(
            allocator,
            meta.headers[i],
            i,
            is_multi,
            meta.requirements.has_long_names,
            &report,
        ) catch |e| return e;

        if (is_multi) {
            if (ni := meta.headers[i].own_attributes.layer_name) {
                let j: usize = 0;
                while (j < i) : (j += 1) {
                    if (nj := meta.headers[j].own_attributes.layer_name) {
                        if (ni.eql(nj)) {
                            report.addError(allocator, .duplicate_multipart_name, i, "duplicate part name in multi-part OpenEXR") catch |e| return e;
                        }
                    }
                }
            }
        }
    }

    return report;
}

/// Check whether two `Header`s have compatible dimensions and channel layouts for compositing.
pub fn headersHaveMatchingGeometry(a: Header, b: Header): bool {
    return a.layer_size.eql(b.layer_size) &&
        a.own_attributes.layer_position.eql(b.own_attributes.layer_position);
}

/// Compute total number of pixels across all resolution levels of a tiled header (including mip/rip levels).
pub fn totalPixelsAcrossLevels(header: Header): usize ! ExrError {
    switch (header.blocks) {
        .scan_lines => return header.layer_size.checkedArea(),
        .tiles => |td| {
            switch (td.level_mode) {
                .singular => return header.layer_size.checkedArea(),
                .mip_map => {
                    const max_dim = if (header.layer_size.x > header.layer_size.y) header.layer_size.x else header.layer_size.y;
                    const levels = computeLevelCount(td.rounding_mode, max_dim);
                    let total: usize = 0;
                    let l: usize = 0;
                    while (l < levels) : (l += 1) {
                        const lw = computeLevelSize(td.rounding_mode, header.layer_size.x, l);
                        const lh = computeLevelSize(td.rounding_mode, header.layer_size.y, l);
                        const area = checkedMulUsize(lw, lh) catch return ExrError.IntegerOverflow;
                        total += area;
                    }
                    return total;
                },
                .rip_map => {
                    const nx = computeLevelCount(td.rounding_mode, header.layer_size.x);
                    const ny = computeLevelCount(td.rounding_mode, header.layer_size.y);
                    let total: usize = 0;
                    let ly: usize = 0;
                    while (ly < ny) : (ly += 1) {
                        const lh = computeLevelSize(td.rounding_mode, header.layer_size.y, ly);
                        let lx: usize = 0;
                        while (lx < nx) : (lx += 1) {
                            const lw = computeLevelSize(td.rounding_mode, header.layer_size.x, lx);
                            const area = checkedMulUsize(lw, lh) catch return ExrError.IntegerOverflow;
                            total += area;
                        }
                    }
                    return total;
                },
            }
        },
    }
}
