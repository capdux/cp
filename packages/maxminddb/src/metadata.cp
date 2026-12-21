// MaxMind DB metadata discovery, decoding, and structural validation,
// ported from maxminddb-rust (src/metadata.rs & src/reader.rs).

const std = @import("std");
import { MaxMindDbError } from "./error.cp";
import { Value } from "./value.cp";
import { Decoder } from "./decoder.cp";

/// 14-byte magic marker preceding the metadata map (`\xab\xcd\xefMaxMind.com`).
pub const METADATA_START_MARKER: [14]u8 = [
    0xab, 0xcd, 0xef, 'M', 'a', 'x', 'M', 'i', 'n', 'd', '.', 'c', 'o', 'm',
];

/// Maximum trailing window scanned when searching for `METADATA_START_MARKER` (128 KiB).
pub const MAX_METADATA_SEARCH_BYTES: usize = 128 * 1024;

/// Size of the all-zero separator between the search tree and data section.
pub const DATA_SECTION_SEPARATOR_SIZE: usize = 16;

/// Localized database description entry (`lang_code -> description`).
pub struct DescriptionEntry {
    pub lang: []const u8,
    pub text: []const u8,
}

/// Metadata describing a MaxMind DB v2 file.
pub struct Metadata {
    /// Major version of the binary format (always 2).
    pub binary_format_major_version: u16,
    /// Minor version of the binary format.
    pub binary_format_minor_version: u16,
    /// Unix timestamp (seconds since epoch) when the database was built.
    pub build_epoch: u64,
    /// Database type string (e.g. `"GeoIP2-City"`, `"GeoLite2-Country"`).
    pub database_type: []const u8,
    /// Localized descriptions keyed by language tag (e.g. `"en"`).
    pub description: []const DescriptionEntry,
    /// IP version supported by the search tree (`4` or `6`).
    pub ip_version: u16,
    /// Language codes available in the database.
    pub languages: []const []const u8,
    /// Number of nodes in the binary search tree.
    pub node_count: u32,
    /// Size of each record in bits (`24`, `28`, or `32`).
    pub record_size: u16,

    /// Release heap slices owned by `Metadata` (`description` and `languages` arrays).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.description.len > 0) {
            unsafe { alloc.free(_.description); }
            _.description = [];
        }
        if (_.languages.len > 0) {
            unsafe { alloc.free(_.languages); }
            _.languages = [];
        }
    }

    /// Size of one search-tree node in bytes (`record_size * 2 / 8`).
    pub fn nodeByteSize(): usize {
        return (@as(usize, _.record_size) * 2) / 8;
    }

    /// Total byte size of the binary search tree (`node_count * nodeByteSize()`).
    pub fn searchTreeSize(): usize {
        return @as(usize, _.node_count) * _.nodeByteSize();
    }

    /// Byte offset where the data section begins (after the 16-byte separator).
    pub fn dataSectionStart(): usize {
        return _.searchTreeSize() + DATA_SECTION_SEPARATOR_SIZE;
    }

    /// Look up the database description for a specific language code (e.g. `"en"`).
    pub fn descriptionFor(lang: []const u8): ([]const u8)? {
        for (i of 0.._.description.len) {
            if (std.mem.eql(u8, _.description[i].lang, lang)) {
                return _.description[i].text;
            }
        }
        return null;
    }

    /// Validate structural invariants required by the MMDB v2 specification.
    pub fn validate(total_buf_len: usize, metadata_marker_offset: usize): MaxMindDbError!void {
        if (_.binary_format_major_version != 2) {
            return MaxMindDbError.UnsupportedFormat;
        }
        if (_.record_size != 24 and _.record_size != 28 and _.record_size != 32) {
            return MaxMindDbError.UnsupportedFormat;
        }
        if (_.ip_version != 4 and _.ip_version != 6) {
            return MaxMindDbError.InvalidDatabase;
        }
        const tree_size = _.searchTreeSize();
        const data_start = tree_size + DATA_SECTION_SEPARATOR_SIZE;
        if (data_start > metadata_marker_offset or data_start > total_buf_len) {
            return MaxMindDbError.InvalidDatabase;
        }
    }
}

/// Locate the byte offset immediately after the LAST occurrence of
/// `METADATA_START_MARKER` within the trailing 128 KiB of `buf`.
pub fn findMetadataStart(buf: []const u8): MaxMindDbError!struct { marker_offset: usize, value_offset: usize } {
    if (buf.len < METADATA_START_MARKER.len) {
        return MaxMindDbError.MetadataNotFound;
    }
    const window_start = if (buf.len > MAX_METADATA_SEARCH_BYTES)
        buf.len - MAX_METADATA_SEARCH_BYTES
    else
        0;

    let pos = buf.len - METADATA_START_MARKER.len;
    while (true) {
        if (std.mem.eql(u8, buf[pos..pos + METADATA_START_MARKER.len], &METADATA_START_MARKER)) {
            return .{
                .marker_offset = pos,
                .value_offset = pos + METADATA_START_MARKER.len,
            };
        }
        if (pos == window_start) {
            break;
        }
        pos -= 1;
    }
    return MaxMindDbError.MetadataNotFound;
}

/// Decode `Metadata` from the MMDB metadata section starting at `value_offset`.
pub fn decodeMetadata(alloc: std.mem.Allocator, buf: []const u8, value_offset: usize): MaxMindDbError!Metadata {
    const meta_slice = buf[value_offset..];
    const decoder = Decoder.init(meta_slice, 0);
    let root = try decoder.decodeValue(alloc, 0);
    defer root.value.deinit(alloc);

    const map_entries = root.value.asMap() orelse return MaxMindDbError.InvalidDatabase;

    let major: u16? = null;
    let minor: u16? = null;
    let build_epoch: u64? = null;
    let database_type: ([]const u8)? = null;
    let ip_version: u16? = null;
    let node_count: u32? = null;
    let record_size: u16? = null;
    let descriptions: []const DescriptionEntry = [];
    let languages: []const []const u8 = [];

    errdefer {
        if (descriptions.len > 0) unsafe { alloc.free(descriptions); }
        if (languages.len > 0) unsafe { alloc.free(languages); }
    }

    for (i of 0..map_entries.len) {
        const entry = map_entries[i];
        if (std.mem.eql(u8, entry.key, "binary_format_major_version")) {
            major = entry.value.asU16() orelse return MaxMindDbError.DecodingError;
        } else if (std.mem.eql(u8, entry.key, "binary_format_minor_version")) {
            minor = entry.value.asU16() orelse return MaxMindDbError.DecodingError;
        } else if (std.mem.eql(u8, entry.key, "build_epoch")) {
            build_epoch = entry.value.asU64() orelse return MaxMindDbError.DecodingError;
        } else if (std.mem.eql(u8, entry.key, "database_type")) {
            database_type = entry.value.asStr() orelse return MaxMindDbError.DecodingError;
        } else if (std.mem.eql(u8, entry.key, "ip_version")) {
            ip_version = entry.value.asU16() orelse return MaxMindDbError.DecodingError;
        } else if (std.mem.eql(u8, entry.key, "node_count")) {
            node_count = entry.value.asU32() orelse return MaxMindDbError.DecodingError;
        } else if (std.mem.eql(u8, entry.key, "record_size")) {
            record_size = entry.value.asU16() orelse return MaxMindDbError.DecodingError;
        } else if (std.mem.eql(u8, entry.key, "description")) {
            const desc_map = entry.value.asMap() orelse return MaxMindDbError.DecodingError;
            if (descriptions.len > 0) unsafe { alloc.free(descriptions); }
            let out = try unsafe { alloc.alloc(DescriptionEntry, desc_map.len) };
            for (j of 0..desc_map.len) {
                const txt = desc_map[j].value.asStr() orelse {
                    unsafe { alloc.free(out); }
                    return MaxMindDbError.DecodingError;
                };
                out[j] = DescriptionEntry {
                    lang: desc_map[j].key,
                    text: txt,
                };
            }
            descriptions = out;
        } else if (std.mem.eql(u8, entry.key, "languages")) {
            const lang_arr = entry.value.asArray() orelse return MaxMindDbError.DecodingError;
            if (languages.len > 0) unsafe { alloc.free(languages); }
            let out = try unsafe { alloc.alloc([]const u8, lang_arr.len) };
            for (j of 0..lang_arr.len) {
                const s = lang_arr[j].asStr() orelse {
                    unsafe { alloc.free(out); }
                    return MaxMindDbError.DecodingError;
                };
                out[j] = s;
            }
            languages = out;
        }
    }

    return Metadata {
        binary_format_major_version: major orelse return MaxMindDbError.InvalidDatabase,
        binary_format_minor_version: minor orelse return MaxMindDbError.InvalidDatabase,
        build_epoch: build_epoch orelse 0,
        database_type: database_type orelse "",
        description: descriptions,
        ip_version: ip_version orelse return MaxMindDbError.InvalidDatabase,
        languages: languages,
        node_count: node_count orelse return MaxMindDbError.InvalidDatabase,
        record_size: record_size orelse return MaxMindDbError.InvalidDatabase,
    };
}
