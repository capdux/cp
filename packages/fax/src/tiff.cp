// Minimal TIFF wrapper for CCITT Group 4 streams — 1:1 port of crates.io/fax@0.3.0 src/tiff.rs.
const std = @import("std");

union(enum) IfdValue {
    Short: u16,
    Long: u32,
    Rational: struct { nom: u32, denom: u32 },
    DataOffset: void,
}

struct IfdEntry {
    tag: u16,
    val: IfdValue,
}

fn appendU16Le(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u16): !void {
    let buf: [2]u8 = undefined;
    std.mem.writeInt(u16, &buf, v, .little);
    try out.appendSlice(alloc, &buf);
}

fn appendU32Le(alloc: std.mem.Allocator, out: *std.ArrayList(u8), v: u32): !void {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, v, .little);
    try out.appendSlice(alloc, &buf);
}

/// Wraps raw CCITT Group 4 compressed image bytes into a valid little-endian TIFF file.
///
/// Mirrors `fax::tiff::wrap`.
pub fn wrapTiff(alloc: std.mem.Allocator, data: []const u8, width: u32, height: u32): ![]u8 {
    const header_data: [11]IfdEntry = [
        IfdEntry { tag: 256, val: IfdValue { Long: width } },               // ImageWidth
        IfdEntry { tag: 257, val: IfdValue { Long: height } },              // ImageLength
        IfdEntry { tag: 259, val: IfdValue { Short: 4 } },                  // Compression (CCITT Group 4)
        IfdEntry { tag: 262, val: IfdValue { Short: 0 } },                  // PhotometricInterpretation
        IfdEntry { tag: 273, val: IfdValue { DataOffset: {} } },            // StripOffsets
        IfdEntry { tag: 274, val: IfdValue { Short: 1 } },                  // Orientation
        IfdEntry { tag: 278, val: IfdValue { Long: height } },              // RowsPerStrip
        IfdEntry { tag: 279, val: IfdValue { Long: @intCast(data.len) } },  // StripByteCounts
        IfdEntry { tag: 282, val: IfdValue { Rational: .{ .nom = 200, .denom = 1 } } }, // XResolution
        IfdEntry { tag: 283, val: IfdValue { Rational: .{ .nom = 200, .denom = 1 } } }, // YResolution
        IfdEntry { tag: 296, val: IfdValue { Short: 2 } },                  // ResolutionUnit
    ];

    const rat_data_len: usize = 2 * 8;
    const ifd_end: usize = 4 + 4 + 2 + 12 * header_data.len + 4;
    const header_size: usize = ifd_end + rat_data_len;

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    try out.ensureTotalCapacity(alloc, header_size + data.len);

    // Little-endian TIFF magic ("II", 42)
    const tiff_magic: [4]u8 = [73, 73, 42, 0];
    try out.appendSlice(alloc, &tiff_magic);
    // IFD offset = 8
    try appendU32Le(alloc, &out, 8);
    // Number of IFD entries
    try appendU16Le(alloc, &out, @intCast(header_data.len));

    let num_rat: usize = 0;
    for (i of 0..header_data.len) {
        const entry = header_data[i];
        let typ_num: u16 = 0;
        let val_u32: u32 = 0;
        switch (entry.val) {
            .Short => |n| {
                typ_num = 3;
                val_u32 = @as(u32, n);
            },
            .Long => |n| {
                typ_num = 4;
                val_u32 = n;
            },
            .Rational => {
                typ_num = 5;
                val_u32 = @intCast(ifd_end + 8 * num_rat);
                num_rat += 1;
            },
            .DataOffset => {
                typ_num = 4;
                val_u32 = @intCast(header_size);
            },
        }
        try appendU16Le(alloc, &out, entry.tag);
        try appendU16Le(alloc, &out, typ_num);
        try appendU32Le(alloc, &out, 1);
        try appendU32Le(alloc, &out, val_u32);
    }

    // NULL next-IFD pointer
    try appendU32Le(alloc, &out, 0);

    // Write additional Rational values
    for (i of 0..header_data.len) {
        switch (header_data[i].val) {
            .Rational => |r| {
                try appendU32Le(alloc, &out, r.nom);
                try appendU32Le(alloc, &out, r.denom);
            },
            else => {},
        }
    }

    try out.appendSlice(alloc, data);
    return out.toOwnedSlice(alloc);
}
