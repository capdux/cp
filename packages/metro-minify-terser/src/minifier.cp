// metro-minify-terser/src/minifier.cp — Metro Terser minifier adapter
const std = @import("std");
import { MinifyOptions, minifyJs } from "../../terser/src/index.cp";

pub struct TerserOutputConfig {
    pub comments: bool = false,
    pub preserve_legal_comments: bool = true,
    pub ascii_only: bool = false,
    pub keep_newlines: bool = false,
}

pub struct TerserMangleConfig {
    pub enabled: bool = true,
    pub toplevel: bool = false,
    pub reserved: []const []const u8 = &.{},
}

pub struct TerserSourceMapConfig {
    pub enabled: bool = true,
    pub include_sources: bool = false,
}

pub struct TerserConfig {
    pub output: TerserOutputConfig = TerserOutputConfig{},
    pub mangle: TerserMangleConfig = TerserMangleConfig{},
    pub source_map: TerserSourceMapConfig = TerserSourceMapConfig{},
}

pub struct MinifierOptions {
    pub code: []const u8,
    pub filename: []const u8 = "",
    pub map: ([]const u8)? = null,
    pub reserved: []const []const u8 = &.{},
    pub config: TerserConfig = TerserConfig{},
}

pub struct MinifierResult {
    pub code: []u8,
    pub map: ([]u8)? = null,
    pub decoded_map: ([]const u8)? = null,
    pub comments_removed: usize = 0,

    pub fn deinit(allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.code); }
        if (m := _.map) {
            unsafe { allocator.free(m); }
        }
    }

    pub fn getMap(): ([]const u8)? { return _.map; }
}

fn patchMapSources(allocator: std.mem.Allocator, raw_map: []const u8, filename: []const u8): ![]u8 {
    let trimmed = std.mem.trimEnd(u8, raw_map, " \t\r\n");
    if (trimmed.len >= 2 && trimmed[trimmed.len - 1] == '}') {
        return try std.fmt.allocPrint(allocator, "{s},\"sources\":[\"{s}\"]}}", .{ trimmed[0..trimmed.len - 1], filename });
    }
    return try std.fmt.allocPrint(allocator, "{{\"version\":3,\"sources\":[\"{s}\"],\"mappings\":\"\"}}", .{filename});
}

pub fn minify(allocator: std.mem.Allocator, options: MinifierOptions): !MinifierResult {
    let out_buf = try unsafe { allocator.alloc(u8, options.code.len + 16) };
    errdefer { unsafe { allocator.free(out_buf); } }
    const terser_opts = MinifyOptions{
        strip_comments: !options.config.output.comments,
        preserve_legal_comments: options.config.output.preserve_legal_comments,
        collapse_whitespace: true,
        keep_newlines: options.config.output.keep_newlines,
    };
    const stats = minifyJs(options.code, terser_opts, out_buf);
    const final_code = try unsafe { allocator.dupe(u8, out_buf[0..stats.output_len]) };
    unsafe { allocator.free(out_buf); }
    const wants_map = (options.map != null) && options.config.source_map.enabled;
    const result_map: ([]u8)? = if (wants_map) try patchMapSources(allocator, options.map.?, options.filename) else null;
    return MinifierResult{ code: final_code, map: result_map, decoded_map: null, comments_removed: stats.comments_removed };
}

pub fn minifier(allocator: std.mem.Allocator, options: MinifierOptions): !MinifierResult {
    return try minify(allocator, options);
}
