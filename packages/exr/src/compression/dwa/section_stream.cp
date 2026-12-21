// DWA v2 channel-rule wire serialization, section stream framing, and error-bound tables.
// Ported from crates.io/exr@1.74.3 `src/compression/dwa/section_stream.rs` and `channel_rules.rs`.

const std = @import("std");
import { ExrError, u64ToUsize } from "../../error.cp";
import { SliceReader, BufferWriter } from "../../io.cp";
import { DwaCompressionScheme } from "./channel_rules.cp";

/// On-disk DWA v2 channel classification rule entry (stored in the rule table for DWA v2 streams).
pub struct DwaChannelRule {
    pub suffix: []const u8,
    pub scheme: DwaCompressionScheme,
    pub csc_index: i32,
    pub case_sensitive: bool,

    /// Match this rule against a channel's leaf suffix.
    pub fn matches(channel_suffix: []const u8): bool {
        if (_.case_sensitive) {
            return std.mem.eql(u8, _.suffix, channel_suffix);
        }
        if (_.suffix.len != channel_suffix.len) return false;
        let i: usize = 0;
        while (i < _.suffix.len) : (i += 1) {
            if (std.ascii.toLower(_.suffix[i]) != std.ascii.toLower(channel_suffix[i])) {
                return false;
            }
        }
        return true;
    }
}

/// Standard OpenEXR DWA v2 default channel rule table.
pub const DEFAULT_DWA_RULES: [12]DwaChannelRule = [
    DwaChannelRule { suffix: "R", scheme: .lossy_dct, csc_index: 0, case_sensitive: false },
    DwaChannelRule { suffix: "red", scheme: .lossy_dct, csc_index: 0, case_sensitive: false },
    DwaChannelRule { suffix: "G", scheme: .lossy_dct, csc_index: 1, case_sensitive: false },
    DwaChannelRule { suffix: "green", scheme: .lossy_dct, csc_index: 1, case_sensitive: false },
    DwaChannelRule { suffix: "B", scheme: .lossy_dct, csc_index: 2, case_sensitive: false },
    DwaChannelRule { suffix: "blue", scheme: .lossy_dct, csc_index: 2, case_sensitive: false },
    DwaChannelRule { suffix: "Y", scheme: .lossy_dct, csc_index: -1, case_sensitive: false },
    DwaChannelRule { suffix: "RY", scheme: .lossy_dct, csc_index: -1, case_sensitive: true },
    DwaChannelRule { suffix: "BY", scheme: .lossy_dct, csc_index: -1, case_sensitive: true },
    DwaChannelRule { suffix: "A", scheme: .rle, csc_index: -1, case_sensitive: false },
    DwaChannelRule { suffix: "alpha", scheme: .rle, csc_index: -1, case_sensitive: false },
    DwaChannelRule { suffix: "Z", scheme: .unknown, csc_index: -1, case_sensitive: false },
];

/// Look up the matching default DWA rule for a channel suffix.
pub fn findDefaultDwaRule(suffix: []const u8): DwaChannelRule? {
    for (rule of DEFAULT_DWA_RULES) {
        if (rule.matches(suffix)) return rule;
    }
    return null;
}

/// Zero-copy slicer over the four consecutive payload sections of a DWA chunk
/// (`unknown`, `ac`, `dc`, `rle`).
pub struct DwaSectionSlices {
    pub unknown_data: []const u8,
    pub ac_data: []const u8,
    pub dc_data: []const u8,
    pub rle_data: []const u8,

    /// Split `payload` (immediately following the 88-byte `DwaHeader`) into its four sections.
    pub static fn split(
        payload: []const u8,
        unknown_size: usize,
        ac_size: usize,
        dc_size: usize,
        rle_size: usize,
        pedantic: bool,
    ): DwaSectionSlices ! ExrError {
        let reader = SliceReader.init(payload);
        const unk = reader.readSlice(unknown_size) catch return ExrError.InvalidDwaData;
        const ac = reader.readSlice(ac_size) catch return ExrError.InvalidDwaData;
        const dc = reader.readSlice(dc_size) catch return ExrError.InvalidDwaData;
        const rle = reader.readSlice(rle_size) catch return ExrError.InvalidDwaData;

        if (pedantic && reader.remaining() != 0) {
            return ExrError.InvalidDwaData;
        }

        return DwaSectionSlices {
            unknown_data: unk,
            ac_data: ac,
            dc_data: dc,
            rle_data: rle,
        };
    }

    /// Total combined byte length of all four sections.
    pub fn totalLen(): usize {
        return _.unknown_data.len + _.ac_data.len + _.dc_data.len + _.rle_data.len;
    }
}

/// Owned DWA rule-table entry parsed from a DWA v2 wire rule table.
pub struct WireChannelRule {
    pub name: []u8,
    pub scheme: DwaCompressionScheme,
    pub csc_index: i8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { allocator.free(_.name); }
        _.name = &[];
    }
}

/// Serialize a list of `DwaChannelRule` entries in OpenEXR DWA v2 rule-table wire format:
/// `[u64 rule_table_byte_size] [name\0, u8 flags, u8 csc_idx]*`.
pub fn writeRuleTable(
    writer: *BufferWriter,
    rules: []const DwaChannelRule,
): void ! ExrError {
    const size_pos = writer.bytePosition();
    writer.writeU64Le(0) catch |e| return e;

    const body_start = writer.bytePosition();
    for (r of rules) {
        writer.writeNullTerminated(r.suffix) catch |e| return e;
        const scheme_bits: u8 = @intFromEnum(r.scheme) & 0x0F;
        const cs_bit: u8 = if (r.case_sensitive) 0x10 else 0x00;
        writer.writeU8(scheme_bits | cs_bit) catch |e| return e;
        const csc_byte: i8 = r.csc_index as i8;
        writer.writeI8(csc_byte) catch |e| return e;
    }
    const body_len = writer.bytePosition() - body_start;
    return writer.patchU64LeAt(size_pos, body_len as u64);
}

/// Parse an OpenEXR DWA v2 rule table from `reader`.
pub fn readRuleTable(
    allocator: std.mem.Allocator,
    reader: *SliceReader,
): ([]WireChannelRule) ! ExrError {
    const byte_len_u64 = reader.readU64Le() catch return ExrError.InvalidDwaData;
    const byte_len = u64ToUsize(byte_len_u64) catch return ExrError.InvalidDwaData;
    if (byte_len > reader.remaining()) return ExrError.InvalidDwaData;

    const end_pos = reader.bytePosition() + byte_len;
    let out = std.ArrayListUnmanaged(WireChannelRule).empty;
    errdefer {
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) out.items[i].deinit(allocator);
        out.deinit(allocator);
    }

    while (reader.bytePosition() < end_pos) {
        const suffix = reader.readNullTerminated(255) catch return ExrError.InvalidDwaData;
        const flags = reader.readU8() catch return ExrError.InvalidDwaData;
        const csc_i8 = reader.readI8() catch return ExrError.InvalidDwaData;

        const scheme: DwaCompressionScheme = switch (flags & 0x0F) {
            0 => .unknown,
            1 => .lossy_dct,
            2 => .rle,
            else => return ExrError.InvalidDwaData,
        };

        const name_copy = unsafe { allocator.alloc(u8, suffix.len) } catch return ExrError.OutOfMemory;
        @memcpy(name_copy, suffix);

        out.append(allocator, WireChannelRule {
            name: name_copy,
            scheme: scheme,
            csc_index: csc_i8,
        }) catch {
            unsafe { allocator.free(name_copy); }
            return ExrError.OutOfMemory;
        };
    }

    if (reader.bytePosition() != end_pos) return ExrError.InvalidDwaData;
    return out.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
}

/// Compute DWA quantization scale factor from `dwaCompressionLevel` (default 45.0).
pub fn dwaErrorTolerance(compression_level: f32): f32 {
    if (!std.math.isFinite(compression_level) || compression_level <= 0.0) return 0.0;
    return compression_level / 100000.0;
}
