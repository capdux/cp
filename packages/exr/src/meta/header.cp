// OpenEXR Header, ImageAttributes, LayerAttributes, validation, and binary read/write.
// Ported from crates.io/exr@1.74.3 `src/meta/header.rs`.

const std = @import("std");
import {
    ExrError,
    i32ToUsize,
    usizeToI32,
    checkedAddI32,
    checkedMulUsize,
} from "../error.cp";
import { Vec2Usize, Vec2I32, Vec2F32, RoundingMode } from "../math.cp";
import { SliceReader, BufferWriter } from "../io.cp";
import {
    Text,
    TextVector,
    Rational,
    IntegerBounds,
    ChannelList,
    Compression,
    LineOrder,
    LevelMode,
    TileDescription,
    Chromaticities,
    EnvironmentMap,
    KeyCode,
    TimeCode,
    Preview,
    Matrix4x4,
    BlockType,
    AttributeValue,
    AttributeMap,
    MAX_TEXT_LEN_SHORT,
    MAX_TEXT_LEN_LONG,
} from "./attribute.cp";
import { writeAttribute, readAttribute } from "./attribute_io.cp";

/// Whether a header stores scanlines or tiles (with tile dimensions & level mode).
pub union BlockDescription {
    scan_lines: void,
    tiles: TileDescription,

    pub fn isTiled(): bool {
        return _ == .tiles;
    }

    pub fn tileDescription(): TileDescription? {
        if (_ == .tiles) return _.tiles;
        return null;
    }

    pub fn eql(other: BlockDescription): bool {
        return switch (_) {
            .scan_lines => other == .scan_lines,
            .tiles => |td| switch (other) {
                .tiles => |otd| td.eql(otd),
                else => false,
            },
        };
    }
}

/// Attributes shared across all layers (parts) of a single OpenEXR image file.
pub struct ImageAttributes {
    /// Display window rectangle defining the viewing frame.
    pub display_window: IntegerBounds,
    /// Pixel aspect ratio (`width / height`, default `1.0`).
    pub pixel_aspect: f32,
    /// Optional CIE chromaticities of the color space primaries and white point.
    pub chromaticities: Chromaticities?,
    /// Optional SMPTE time code.
    pub time_code: TimeCode?,
    /// Any additional custom attributes shared at image level.
    pub other: AttributeMap,

    pub static fn new(display_window: IntegerBounds): ImageAttributes {
        return ImageAttributes {
            display_window: display_window,
            pixel_aspect: 1.0,
            chromaticities: null,
            time_code: null,
            other: AttributeMap.init(),
        };
    }

    pub static fn withSize(size: Vec2Usize): ImageAttributes {
        return ImageAttributes.new(IntegerBounds.fromDimensions(size));
    }

    pub fn validate(strict: bool): void ! ExrError {
        _.display_window.validate(null) catch return ExrError.InvalidHeader;
        if (strict) {
            if (!std.math.isFinite(_.pixel_aspect) || _.pixel_aspect <= 0.0) {
                return ExrError.InvalidHeader;
            }
        }
    }

    pub fn clone(allocator: std.mem.Allocator): ImageAttributes ! ExrError {
        const other_copy = _.other.clone(allocator) catch |e| return e;
        return ImageAttributes {
            display_window: _.display_window,
            pixel_aspect: _.pixel_aspect,
            chromaticities: _.chromaticities,
            time_code: _.time_code,
            other: other_copy,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.other.deinit(allocator);
    }
}

/// Attributes specific to a single layer (part) in an OpenEXR file.
pub struct LayerAttributes {
    /// Optional layer name (required for multi-part files).
    pub layer_name: Text?,
    /// Top-left position of this layer's `dataWindow` in display-window coordinates.
    pub layer_position: Vec2I32,
    /// Center of the perspective projection screen window (default `(0, 0)`).
    pub screen_window_center: Vec2F32,
    /// Width of the perspective projection screen window (default `1.0`).
    pub screen_window_width: f32,
    /// Optional owner string.
    pub owner: Text?,
    /// Optional comments string.
    pub comments: Text?,
    /// Optional capture date (`YYYY:MM:DD HH:MM:SS`).
    pub capture_date: Text?,
    /// Optional UTC offset in seconds.
    pub utc_offset: f32?,
    /// Optional GPS longitude in degrees.
    pub longitude: f32?,
    /// Optional GPS latitude in degrees.
    pub latitude: f32?,
    /// Optional GPS altitude in meters.
    pub altitude: f32?,
    /// Optional camera focus distance in meters.
    pub focus: f32?,
    /// Optional exposure time in seconds.
    pub exposure: f32?,
    /// Optional lens f-number aperture.
    pub aperture: f32?,
    /// Optional ISO film/sensor speed.
    pub iso_speed: f32?,
    /// Optional environment map projection type.
    pub environment_map: EnvironmentMap?,
    /// Optional motion picture key code.
    pub key_code: KeyCode?,
    /// Optional white luminance in candelas per square meter.
    pub white_luminance: f32?,
    /// Optional adopted neutral chromaticity.
    pub adopted_neutral: Vec2F32?,
    /// Optional ACES rendering transform name.
    pub rendering_transform_name: Text?,
    /// Optional ACES look modification transform name.
    pub look_modification_transform_name: Text?,
    /// Optional horizontal pixel density (pixels per inch).
    pub horizontal_density: f32?,
    /// Optional frames per second rational.
    pub frames_per_second: Rational?,
    /// Optional stereo / multi-view names.
    pub multi_view_names: TextVector?,
    /// Optional 4x4 world-to-camera transform matrix.
    pub world_to_camera: Matrix4x4?,
    /// Optional 4x4 world-to-NDC transform matrix.
    pub world_to_ndc: Matrix4x4?,
    /// Optional deep image state string (`"messy"` or `"tidy"`).
    pub deep_image_state: Text?,
    /// Optional original data window prior to cropping.
    pub original_data_window: IntegerBounds?,
    /// Optional DWA/DWAA/DWAB compression quality level (default `45.0`).
    pub dwa_compression_level: f32?,
    /// Optional embedded thumbnail preview.
    pub preview: Preview?,
    /// Optional software / writer identification string.
    pub software_name: Text?,
    /// Optional multi-part stereo view name (`view` attribute).
    pub view_name: Text?,
    /// Additional custom per-layer attributes.
    pub other: AttributeMap,

    pub static fn init(): LayerAttributes {
        return LayerAttributes {
            layer_name: null,
            layer_position: Vec2I32.zero(),
            screen_window_center: Vec2F32.zero(),
            screen_window_width: 1.0,
            owner: null,
            comments: null,
            capture_date: null,
            utc_offset: null,
            longitude: null,
            latitude: null,
            altitude: null,
            focus: null,
            exposure: null,
            aperture: null,
            iso_speed: null,
            environment_map: null,
            key_code: null,
            white_luminance: null,
            adopted_neutral: null,
            rendering_transform_name: null,
            look_modification_transform_name: null,
            horizontal_density: null,
            frames_per_second: null,
            multi_view_names: null,
            world_to_camera: null,
            world_to_ndc: null,
            deep_image_state: null,
            original_data_window: null,
            dwa_compression_level: null,
            preview: null,
            software_name: null,
            view_name: null,
            other: AttributeMap.init(),
        };
    }

    pub static fn named(allocator: std.mem.Allocator, name: []const u8): LayerAttributes ! ExrError {
        let attrs = LayerAttributes.init();
        attrs.layer_name = Text.fromSlice(allocator, name) catch |e| return e;
        return attrs;
    }

    pub fn hasLongNames(): bool {
        if (ln := _.layer_name) {
            if (ln.isLong()) return true;
        }
        return _.other.hasLongNames();
    }

    pub fn clone(allocator: std.mem.Allocator): LayerAttributes ! ExrError {
        let out = LayerAttributes.init();
        errdefer out.deinit(allocator);

        out.layer_position = _.layer_position;
        out.screen_window_center = _.screen_window_center;
        out.screen_window_width = _.screen_window_width;
        out.utc_offset = _.utc_offset;
        out.longitude = _.longitude;
        out.latitude = _.latitude;
        out.altitude = _.altitude;
        out.focus = _.focus;
        out.exposure = _.exposure;
        out.aperture = _.aperture;
        out.iso_speed = _.iso_speed;
        out.environment_map = _.environment_map;
        out.key_code = _.key_code;
        out.white_luminance = _.white_luminance;
        out.adopted_neutral = _.adopted_neutral;
        out.horizontal_density = _.horizontal_density;
        out.frames_per_second = _.frames_per_second;
        out.world_to_camera = _.world_to_camera;
        out.world_to_ndc = _.world_to_ndc;
        out.original_data_window = _.original_data_window;
        out.dwa_compression_level = _.dwa_compression_level;

        if (v := _.layer_name) out.layer_name = v.clone(allocator) catch |e| return e;
        if (v := _.owner) out.owner = v.clone(allocator) catch |e| return e;
        if (v := _.comments) out.comments = v.clone(allocator) catch |e| return e;
        if (v := _.capture_date) out.capture_date = v.clone(allocator) catch |e| return e;
        if (v := _.rendering_transform_name) out.rendering_transform_name = v.clone(allocator) catch |e| return e;
        if (v := _.look_modification_transform_name) out.look_modification_transform_name = v.clone(allocator) catch |e| return e;
        if (v := _.multi_view_names) out.multi_view_names = v.clone(allocator) catch |e| return e;
        if (v := _.deep_image_state) out.deep_image_state = v.clone(allocator) catch |e| return e;
        if (v := _.preview) out.preview = v.clone(allocator) catch |e| return e;
        if (v := _.software_name) out.software_name = v.clone(allocator) catch |e| return e;
        if (v := _.view_name) out.view_name = v.clone(allocator) catch |e| return e;
        out.other = _.other.clone(allocator) catch |e| return e;

        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (v := &_.layer_name) {
            if (t := v.*) {
                let mut_t = t;
                mut_t.deinit(allocator);
                v.* = null;
            }
        }
        if (t := _.owner) { let m = t; m.deinit(allocator); _.owner = null; }
        if (t := _.comments) { let m = t; m.deinit(allocator); _.comments = null; }
        if (t := _.capture_date) { let m = t; m.deinit(allocator); _.capture_date = null; }
        if (t := _.rendering_transform_name) { let m = t; m.deinit(allocator); _.rendering_transform_name = null; }
        if (t := _.look_modification_transform_name) { let m = t; m.deinit(allocator); _.look_modification_transform_name = null; }
        if (tv := _.multi_view_names) { let m = tv; m.deinit(allocator); _.multi_view_names = null; }
        if (t := _.deep_image_state) { let m = t; m.deinit(allocator); _.deep_image_state = null; }
        if (p := _.preview) { let m = p; m.deinit(allocator); _.preview = null; }
        if (t := _.software_name) { let m = t; m.deinit(allocator); _.software_name = null; }
        if (t := _.view_name) { let m = t; m.deinit(allocator); _.view_name = null; }
        _.other.deinit(allocator);
    }
}

/// Complete OpenEXR part header describing channels, dimensions, compression, tiling, and attributes.
pub struct Header {
    pub channels: ChannelList,
    pub compression: Compression,
    pub blocks: BlockDescription,
    pub line_order: LineOrder,
    pub layer_size: Vec2Usize,
    pub shared_attributes: ImageAttributes,
    pub own_attributes: LayerAttributes,
    pub chunk_count: usize,
    pub deep: bool,
    pub deep_data_version: i32?,
    pub max_samples_per_pixel: usize?,

    /// Construct a standard flat scanline `Header` with the given dimensions, channels, and compression.
    pub static fn newScanline(
        size: Vec2Usize,
        channels: ChannelList,
        compression: Compression,
    ): Header {
        let h = Header {
            channels: channels,
            compression: compression,
            blocks: BlockDescription { scan_lines: {} },
            line_order: .increasing,
            layer_size: size,
            shared_attributes: ImageAttributes.withSize(size),
            own_attributes: LayerAttributes.init(),
            chunk_count: 0,
            deep: false,
            deep_data_version: null,
            max_samples_per_pixel: null,
        };
        h.chunk_count = h.computeChunkCount();
        return h;
    }

    /// Construct a tiled `Header` with the given dimensions, tile description, channels, and compression.
    pub static fn newTiled(
        size: Vec2Usize,
        tile_desc: TileDescription,
        channels: ChannelList,
        compression: Compression,
    ): Header {
        let h = Header {
            channels: channels,
            compression: compression,
            blocks: BlockDescription { tiles: tile_desc },
            line_order: .increasing,
            layer_size: size,
            shared_attributes: ImageAttributes.withSize(size),
            own_attributes: LayerAttributes.init(),
            chunk_count: 0,
            deep: false,
            deep_data_version: null,
            max_samples_per_pixel: null,
        };
        h.chunk_count = h.computeChunkCount();
        return h;
    }

    /// Return this header's `dataWindow` (`layer_position` + `layer_size`).
    pub fn dataWindow(): IntegerBounds {
        return IntegerBounds {
            position: _.own_attributes.layer_position,
            size: _.layer_size,
        };
    }

    /// Return `true` if this header uses tiled storage.
    pub fn isTiled(): bool {
        return _.blocks.isTiled();
    }

    /// Return the OpenEXR `BlockType` for this header.
    pub fn blockType(): BlockType {
        if (_.deep) {
            return if (_.isTiled()) .deep_tile else .deep_scan_line;
        }
        return if (_.isTiled()) .tile else .scan_line;
    }

    /// Return `true` if any attribute or channel name in this header exceeds 31 bytes.
    pub fn hasLongNames(): bool {
        if (_.channels.hasLongNames()) return true;
        if (_.own_attributes.hasLongNames()) return true;
        if (_.shared_attributes.other.hasLongNames()) return true;
        return false;
    }

    /// Compute the exact number of chunks belonging to this header.
    pub fn computeChunkCount(): usize {
        if (_.layer_size.x == 0 || _.layer_size.y == 0) return 0;
        switch (_.blocks) {
            .scan_lines => {
                const lines_per_block = _.compression.scanLinesPerBlock();
                return (_.layer_size.y + lines_per_block - 1) / lines_per_block;
            },
            .tiles => |td| {
                return computeTiledChunkCount(_.layer_size, td);
            },
        }
    }

    /// Recompute and update `_.chunk_count`.
    pub fn refreshChunkCount(*_) {
        _.chunk_count = _.computeChunkCount();
    }

    /// Return maximum uncompressed byte size of a single block in this header.
    pub fn maxBlockByteSize(): usize ! ExrError {
        switch (_.blocks) {
            .scan_lines => {
                const lines = _.compression.scanLinesPerBlock();
                const block_h = if (lines < _.layer_size.y) lines else _.layer_size.y;
                return _.channels.bytesPerBlock(Vec2Usize.new(_.layer_size.x, block_h));
            },
            .tiles => |td| {
                const w = if (td.tile_size.x < _.layer_size.x) td.tile_size.x else _.layer_size.x;
                const h = if (td.tile_size.y < _.layer_size.y) td.tile_size.y else _.layer_size.y;
                return _.channels.bytesPerBlock(Vec2Usize.new(w, h));
            },
        }
    }

    /// Return the DWA compression level (defaults to `45.0` per OpenEXR spec).
    pub fn dwaCompressionLevel(): f32 {
        if (lvl := _.own_attributes.dwa_compression_level) return lvl;
        return 45.0;
    }

    /// Validate all invariants of this header according to the OpenEXR 2.x specification.
    pub fn validate(is_multilayer: bool, strict: bool): void ! ExrError {
        if (_.layer_size.x == 0 || _.layer_size.y == 0) return ExrError.InvalidHeader;
        const dw = _.dataWindow();
        dw.validate(null) catch return ExrError.InvalidHeader;
        _.shared_attributes.validate(strict) catch return ExrError.InvalidHeader;

        const allow_sampling = !_.isTiled() && !_.deep && _.compression.supportsSubsampling();
        _.channels.validate(allow_sampling, dw, strict) catch return ExrError.InvalidChannelList;

        if (_.deep && !_.compression.supportsDeepData()) {
            return ExrError.InvalidHeader;
        }

        if (td := _.blocks.tileDescription()) {
            td.validate() catch return ExrError.InvalidTileDescription;
        }

        if (!_.isTiled() && _.line_order == .unspecified) {
            return ExrError.InvalidHeader;
        }

        if (is_multilayer) {
            if (_.own_attributes.layer_name == null) {
                if (strict) return ExrError.InvalidHeader;
            }
        }

        if (strict) {
            if (!std.math.isFinite(_.own_attributes.screen_window_width)) {
                return ExrError.InvalidHeader;
            }
            if (p := _.own_attributes.preview) {
                p.validate() catch return ExrError.InvalidHeader;
            }
        }
    }

    /// Serialize this header (all attributes followed by a terminating NUL byte) into `writer`.
    pub fn write(writer: *BufferWriter, is_multilayer: bool): void ! ExrError {
        // Required attributes
        writeAttribute(writer, "channels", AttributeValue { channel_list: _.channels }) catch |e| return e;
        writeAttribute(writer, "compression", AttributeValue { compression: _.compression }) catch |e| return e;
        writeAttribute(writer, "dataWindow", AttributeValue { int_rect: _.dataWindow() }) catch |e| return e;
        writeAttribute(writer, "displayWindow", AttributeValue { int_rect: _.shared_attributes.display_window }) catch |e| return e;
        writeAttribute(writer, "lineOrder", AttributeValue { line_order: _.line_order }) catch |e| return e;
        writeAttribute(writer, "pixelAspectRatio", AttributeValue { f32_val: _.shared_attributes.pixel_aspect }) catch |e| return e;
        writeAttribute(writer, "screenWindowCenter", AttributeValue { float_vec2: _.own_attributes.screen_window_center }) catch |e| return e;
        writeAttribute(writer, "screenWindowWidth", AttributeValue { f32_val: _.own_attributes.screen_window_width }) catch |e| return e;

        if (td := _.blocks.tileDescription()) {
            writeAttribute(writer, "tiles", AttributeValue { tile_description: td }) catch |e| return e;
        }

        // Multi-part / deep required attributes
        if (is_multilayer || _.deep) {
            writeAttribute(writer, "type", AttributeValue { block_type: _.blockType() }) catch |e| return e;
            const cc_i32 = usizeToI32(_.computeChunkCount()) catch return ExrError.IntegerOverflow;
            writeAttribute(writer, "chunkCount", AttributeValue { i32_val: cc_i32 }) catch |e| return e;
        }
        if (ln := _.own_attributes.layer_name) {
            writeAttribute(writer, "name", AttributeValue { text: ln }) catch |e| return e;
        }
        if (vn := _.own_attributes.view_name) {
            writeAttribute(writer, "view", AttributeValue { text: vn }) catch |e| return e;
        }
        if (_.deep) {
            const ver = _.deep_data_version orelse 1;
            writeAttribute(writer, "version", AttributeValue { i32_val: ver }) catch |e| return e;
            if (ms := _.max_samples_per_pixel) {
                const ms_i32 = usizeToI32(ms) catch return ExrError.IntegerOverflow;
                writeAttribute(writer, "maxSamplesPerPixel", AttributeValue { i32_val: ms_i32 }) catch |e| return e;
            }
        }

        // Optional shared attributes
        if (c := _.shared_attributes.chromaticities) {
            writeAttribute(writer, "chromaticities", AttributeValue { chromaticities: c }) catch |e| return e;
        }
        if (tc := _.shared_attributes.time_code) {
            writeAttribute(writer, "timeCode", AttributeValue { time_code: tc }) catch |e| return e;
        }

        // Optional layer attributes
        if (v := _.own_attributes.owner) writeAttribute(writer, "owner", AttributeValue { text: v }) catch |e| return e;
        if (v := _.own_attributes.comments) writeAttribute(writer, "comments", AttributeValue { text: v }) catch |e| return e;
        if (v := _.own_attributes.capture_date) writeAttribute(writer, "capDate", AttributeValue { text: v }) catch |e| return e;
        if (v := _.own_attributes.utc_offset) writeAttribute(writer, "utcOffset", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.longitude) writeAttribute(writer, "longitude", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.latitude) writeAttribute(writer, "latitude", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.altitude) writeAttribute(writer, "altitude", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.focus) writeAttribute(writer, "focus", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.exposure) writeAttribute(writer, "expTime", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.aperture) writeAttribute(writer, "aperture", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.iso_speed) writeAttribute(writer, "isoSpeed", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.environment_map) writeAttribute(writer, "envmap", AttributeValue { environment_map: v }) catch |e| return e;
        if (v := _.own_attributes.key_code) writeAttribute(writer, "keyCode", AttributeValue { key_code: v }) catch |e| return e;
        if (v := _.own_attributes.white_luminance) writeAttribute(writer, "whiteLuminance", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.adopted_neutral) writeAttribute(writer, "adoptedNeutral", AttributeValue { float_vec2: v }) catch |e| return e;
        if (v := _.own_attributes.rendering_transform_name) writeAttribute(writer, "renderingTransform", AttributeValue { text: v }) catch |e| return e;
        if (v := _.own_attributes.look_modification_transform_name) writeAttribute(writer, "lookModTransform", AttributeValue { text: v }) catch |e| return e;
        if (v := _.own_attributes.horizontal_density) writeAttribute(writer, "xDensity", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.frames_per_second) writeAttribute(writer, "framesPerSecond", AttributeValue { rational: v }) catch |e| return e;
        if (v := _.own_attributes.multi_view_names) writeAttribute(writer, "multiView", AttributeValue { text_vector: v }) catch |e| return e;
        if (v := _.own_attributes.world_to_camera) writeAttribute(writer, "worldToCamera", AttributeValue { matrix4x4: v }) catch |e| return e;
        if (v := _.own_attributes.world_to_ndc) writeAttribute(writer, "worldToNDC", AttributeValue { matrix4x4: v }) catch |e| return e;
        if (v := _.own_attributes.deep_image_state) writeAttribute(writer, "deepImageState", AttributeValue { text: v }) catch |e| return e;
        if (v := _.own_attributes.original_data_window) writeAttribute(writer, "originalDataWindow", AttributeValue { int_rect: v }) catch |e| return e;
        if (v := _.own_attributes.dwa_compression_level) writeAttribute(writer, "dwaCompressionLevel", AttributeValue { f32_val: v }) catch |e| return e;
        if (v := _.own_attributes.preview) writeAttribute(writer, "preview", AttributeValue { preview: v }) catch |e| return e;
        if (v := _.own_attributes.software_name) writeAttribute(writer, "writer", AttributeValue { text: v }) catch |e| return e;

        // Custom attributes
        for (entry of _.shared_attributes.other.entries.items) {
            writeAttribute(writer, entry.name.slice(), entry.value) catch |e| return e;
        }
        for (entry of _.own_attributes.other.entries.items) {
            writeAttribute(writer, entry.name.slice(), entry.value) catch |e| return e;
        }

        // End of header marker
        return writer.writeU8(0);
    }

    /// Read a single part `Header` from `reader` (stops after consuming the header's terminating NUL byte).
    pub static fn read(
        allocator: std.mem.Allocator,
        reader: *SliceReader,
        max_name_len: usize,
        is_multilayer: bool,
        strict: bool,
    ): Header ! ExrError {
        let channels: ChannelList? = null;
        let compression: Compression? = null;
        let data_window: IntegerBounds? = null;
        let display_window: IntegerBounds? = null;
        let line_order: LineOrder? = null;
        let pixel_aspect: f32? = null;
        let screen_window_center: Vec2F32? = null;
        let screen_window_width: f32? = null;
        let tiles: TileDescription? = null;
        let block_type_attr: BlockType? = null;
        let chunk_count_attr: usize? = null;
        let deep_version: i32? = null;
        let max_samples: usize? = null;

        let shared = ImageAttributes.new(IntegerBounds.fromDimensions(Vec2Usize.new(1, 1)));
        let layer_attrs = LayerAttributes.init();

        errdefer {
            if (cl := channels) {
                let mut_cl = cl;
                mut_cl.deinit(allocator);
            }
            shared.deinit(allocator);
            layer_attrs.deinit(allocator);
        }

        while (true) {
            const is_end = reader.skipIfEq(0) catch |e| return e;
            if (is_end) break;

            let attr = readAttribute(allocator, reader, max_name_len) catch |e| return e;
            const attr_name = attr.name.slice();

            if (std.mem.eql(u8, attr_name, "channels")) {
                if (attr.value == .channel_list) {
                    if (old := channels) { let m = old; m.deinit(allocator); }
                    channels = attr.value.channel_list;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "compression")) {
                if (attr.value == .compression) {
                    compression = attr.value.compression;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "dataWindow")) {
                if (attr.value == .int_rect) {
                    data_window = attr.value.int_rect;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "displayWindow")) {
                if (attr.value == .int_rect) {
                    display_window = attr.value.int_rect;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "lineOrder")) {
                if (attr.value == .line_order) {
                    line_order = attr.value.line_order;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "pixelAspectRatio")) {
                if (attr.value == .f32_val) {
                    pixel_aspect = attr.value.f32_val;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "screenWindowCenter")) {
                if (attr.value == .float_vec2) {
                    screen_window_center = attr.value.float_vec2;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "screenWindowWidth")) {
                if (attr.value == .f32_val) {
                    screen_window_width = attr.value.f32_val;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "tiles")) {
                if (attr.value == .tile_description) {
                    tiles = attr.value.tile_description;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "type")) {
                if (attr.value == .block_type) {
                    block_type_attr = attr.value.block_type;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "chunkCount")) {
                if (attr.value == .i32_val) {
                    chunk_count_attr = i32ToUsize(attr.value.i32_val) catch {
                        attr.deinit(allocator);
                        return ExrError.InvalidHeader;
                    };
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "name")) {
                if (attr.value == .text) {
                    if (old := layer_attrs.layer_name) { let m = old; m.deinit(allocator); }
                    layer_attrs.layer_name = attr.value.text;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                    return ExrError.InvalidHeader;
                }
            } else if (std.mem.eql(u8, attr_name, "view")) {
                if (attr.value == .text) {
                    if (old := layer_attrs.view_name) { let m = old; m.deinit(allocator); }
                    layer_attrs.view_name = attr.value.text;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                }
            } else if (std.mem.eql(u8, attr_name, "version")) {
                if (attr.value == .i32_val) {
                    deep_version = attr.value.i32_val;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                }
            } else if (std.mem.eql(u8, attr_name, "maxSamplesPerPixel")) {
                if (attr.value == .i32_val) {
                    max_samples = i32ToUsize(attr.value.i32_val) catch null;
                    attr.name.deinit(allocator);
                } else {
                    attr.deinit(allocator);
                }
            } else if (std.mem.eql(u8, attr_name, "chromaticities") && attr.value == .chromaticities) {
                shared.chromaticities = attr.value.chromaticities;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "timeCode") && attr.value == .time_code) {
                shared.time_code = attr.value.time_code;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "owner") && attr.value == .text) {
                if (old := layer_attrs.owner) { let m = old; m.deinit(allocator); }
                layer_attrs.owner = attr.value.text;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "comments") && attr.value == .text) {
                if (old := layer_attrs.comments) { let m = old; m.deinit(allocator); }
                layer_attrs.comments = attr.value.text;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "capDate") && attr.value == .text) {
                if (old := layer_attrs.capture_date) { let m = old; m.deinit(allocator); }
                layer_attrs.capture_date = attr.value.text;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "utcOffset") && attr.value == .f32_val) {
                layer_attrs.utc_offset = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "longitude") && attr.value == .f32_val) {
                layer_attrs.longitude = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "latitude") && attr.value == .f32_val) {
                layer_attrs.latitude = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "altitude") && attr.value == .f32_val) {
                layer_attrs.altitude = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "focus") && attr.value == .f32_val) {
                layer_attrs.focus = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "expTime") && attr.value == .f32_val) {
                layer_attrs.exposure = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "aperture") && attr.value == .f32_val) {
                layer_attrs.aperture = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "isoSpeed") && attr.value == .f32_val) {
                layer_attrs.iso_speed = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "envmap") && attr.value == .environment_map) {
                layer_attrs.environment_map = attr.value.environment_map;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "keyCode") && attr.value == .key_code) {
                layer_attrs.key_code = attr.value.key_code;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "whiteLuminance") && attr.value == .f32_val) {
                layer_attrs.white_luminance = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "adoptedNeutral") && attr.value == .float_vec2) {
                layer_attrs.adopted_neutral = attr.value.float_vec2;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "renderingTransform") && attr.value == .text) {
                if (old := layer_attrs.rendering_transform_name) { let m = old; m.deinit(allocator); }
                layer_attrs.rendering_transform_name = attr.value.text;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "lookModTransform") && attr.value == .text) {
                if (old := layer_attrs.look_modification_transform_name) { let m = old; m.deinit(allocator); }
                layer_attrs.look_modification_transform_name = attr.value.text;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "xDensity") && attr.value == .f32_val) {
                layer_attrs.horizontal_density = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "framesPerSecond") && attr.value == .rational) {
                layer_attrs.frames_per_second = attr.value.rational;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "multiView") && attr.value == .text_vector) {
                if (old := layer_attrs.multi_view_names) { let m = old; m.deinit(allocator); }
                layer_attrs.multi_view_names = attr.value.text_vector;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "worldToCamera") && attr.value == .matrix4x4) {
                layer_attrs.world_to_camera = attr.value.matrix4x4;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "worldToNDC") && attr.value == .matrix4x4) {
                layer_attrs.world_to_ndc = attr.value.matrix4x4;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "deepImageState") && attr.value == .text) {
                if (old := layer_attrs.deep_image_state) { let m = old; m.deinit(allocator); }
                layer_attrs.deep_image_state = attr.value.text;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "originalDataWindow") && attr.value == .int_rect) {
                layer_attrs.original_data_window = attr.value.int_rect;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "dwaCompressionLevel") && attr.value == .f32_val) {
                layer_attrs.dwa_compression_level = attr.value.f32_val;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "preview") && attr.value == .preview) {
                if (old := layer_attrs.preview) { let m = old; m.deinit(allocator); }
                layer_attrs.preview = attr.value.preview;
                attr.name.deinit(allocator);
            } else if (std.mem.eql(u8, attr_name, "writer") && attr.value == .text) {
                if (old := layer_attrs.software_name) { let m = old; m.deinit(allocator); }
                layer_attrs.software_name = attr.value.text;
                attr.name.deinit(allocator);
            } else {
                // Store unrecognized attributes in `layer_attrs.other`
                layer_attrs.other.entries.append(allocator, attr) catch {
                    attr.deinit(allocator);
                    return ExrError.OutOfMemory;
                };
            }
        }

        // Verify required attributes
        const ch_list = channels orelse return ExrError.InvalidHeader;
        const comp = compression orelse return ExrError.InvalidHeader;
        const dw = data_window orelse return ExrError.InvalidHeader;
        const disp = display_window orelse return ExrError.InvalidHeader;
        const lo = line_order orelse return ExrError.InvalidHeader;
        const pa = pixel_aspect orelse return ExrError.InvalidHeader;
        const swc = screen_window_center orelse return ExrError.InvalidHeader;
        const sww = screen_window_width orelse return ExrError.InvalidHeader;

        shared.display_window = disp;
        shared.pixel_aspect = pa;
        layer_attrs.layer_position = dw.position;
        layer_attrs.screen_window_center = swc;
        layer_attrs.screen_window_width = sww;

        const is_deep = if (bt := block_type_attr) bt.isDeep() else false;
        const blocks: BlockDescription = if (td := tiles)
            BlockDescription { tiles: td }
        else
            BlockDescription { scan_lines: {} };

        let h = Header {
            channels: ch_list,
            compression: comp,
            blocks: blocks,
            line_order: lo,
            layer_size: dw.size,
            shared_attributes: shared,
            own_attributes: layer_attrs,
            chunk_count: 0,
            deep: is_deep,
            deep_data_version: deep_version,
            max_samples_per_pixel: max_samples,
        };
        const expected_chunks = h.computeChunkCount();
        if (cc := chunk_count_attr) {
            if (strict && cc != expected_chunks) {
                h.deinit(allocator);
                return ExrError.InvalidHeader;
            }
            h.chunk_count = cc;
        } else {
            h.chunk_count = expected_chunks;
        }

        h.validate(is_multilayer, strict) catch |e| {
            h.deinit(allocator);
            return e;
        };
        return h;
    }

    pub fn clone(allocator: std.mem.Allocator): Header ! ExrError {
        let ch = _.channels.clone(allocator) catch |e| return e;
        errdefer ch.deinit(allocator);
        let sh = _.shared_attributes.clone(allocator) catch |e| return e;
        errdefer sh.deinit(allocator);
        const ow = _.own_attributes.clone(allocator) catch |e| return e;
        return Header {
            channels: ch,
            compression: _.compression,
            blocks: _.blocks,
            line_order: _.line_order,
            layer_size: _.layer_size,
            shared_attributes: sh,
            own_attributes: ow,
            chunk_count: _.chunk_count,
            deep: _.deep,
            deep_data_version: _.deep_data_version,
            max_samples_per_pixel: _.max_samples_per_pixel,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.channels.deinit(allocator);
        _.shared_attributes.deinit(allocator);
        _.own_attributes.deinit(allocator);
    }
}

/// Compute total tile chunk count across all resolution levels for a tiled header.
pub fn computeTiledChunkCount(full_size: Vec2Usize, td: TileDescription): usize {
    if (full_size.x == 0 || full_size.y == 0 || td.tile_size.x == 0 || td.tile_size.y == 0) return 0;
    switch (td.level_mode) {
        .singular => {
            const tx = (full_size.x + td.tile_size.x - 1) / td.tile_size.x;
            const ty = (full_size.y + td.tile_size.y - 1) / td.tile_size.y;
            return tx * ty;
        },
        .mip_map => {
            const max_dim = if (full_size.x > full_size.y) full_size.x else full_size.y;
            const num_levels = (td.rounding_mode.log2(max_dim as u32) as usize) + 1;
            let total: usize = 0;
            let lvl: usize = 0;
            while (lvl < num_levels) : (lvl += 1) {
                const lw = computeLevelDim(td.rounding_mode, full_size.x, lvl);
                const lh = computeLevelDim(td.rounding_mode, full_size.y, lvl);
                const tx = (lw + td.tile_size.x - 1) / td.tile_size.x;
                const ty = (lh + td.tile_size.y - 1) / td.tile_size.y;
                total += tx * ty;
            }
            return total;
        },
        .rip_map => {
            const nx = (td.rounding_mode.log2(full_size.x as u32) as usize) + 1;
            const ny = (td.rounding_mode.log2(full_size.y as u32) as usize) + 1;
            let total: usize = 0;
            let ly: usize = 0;
            while (ly < ny) : (ly += 1) {
                const lh = computeLevelDim(td.rounding_mode, full_size.y, ly);
                const ty = (lh + td.tile_size.y - 1) / td.tile_size.y;
                let lx: usize = 0;
                while (lx < nx) : (lx += 1) {
                    const lw = computeLevelDim(td.rounding_mode, full_size.x, lx);
                    const tx = (lw + td.tile_size.x - 1) / td.tile_size.x;
                    total += tx * ty;
                }
            }
            return total;
        },
    }
}

fn computeLevelDim(round: RoundingMode, full_res: usize, level_index: usize): usize {
    if (level_index == 0) return full_res;
    if (level_index >= 31) return 1;
    const shift: u5 = level_index as u5;
    const denom: usize = (@as(usize, 1) << shift);
    const val = round.divideUsize(full_res, denom);
    return if (val > 0) val else 1;
}
