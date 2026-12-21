// X11 XCursor binary file format parser (header, TOC, image chunks, comment chunks).
// Ported from Rust `xcursor` v0.3.12 (`src/parser.rs`).

const std = @import("std");
import { ManagedVec } from "cap:col";

import { readU32LE, bytesEq } from "cap:bin";

pub const MAX_IMAGE_BYTES: usize = (~@as(usize, 0)) >> 1;
pub const MAX_PREALLOC_BYTES: usize = 64 * 1024;
pub const READ_CHUNK_BYTES: usize = 8 * 1024;
pub const MAX_INITIAL_IMAGES: usize = 64;

pub const XCURSOR_MAGIC: []const u8 = "Xcur";
pub const CHUNK_TYPE_COMMENT: u32 = 0xfffd_0001;
pub const CHUNK_TYPE_IMAGE: u32 = 0xfffd_0002;
pub const COMMENT_HEADER_SIZE: u32 = 0x14;
pub const IMAGE_HEADER_SIZE: u32 = 0x24;
pub const COMMENT_VERSION: u32 = 1;
pub const IMAGE_VERSION: u32 = 1;
pub const COMMENT_SUBTYPE_COPYRIGHT: u32 = 1;
pub const COMMENT_SUBTYPE_LICENSE: u32 = 2;
pub const COMMENT_SUBTYPE_OTHER: u32 = 3;
pub const MAX_IMAGE_DIM: u32 = 0x7fff;
pub const MAX_COMMENT_LENGTH: u32 = 0x100000;

/// Errors returned while parsing an XCursor binary file.
pub error XcursorError {
    UnexpectedEof,
    TagMismatch,
    InvalidHeader,
    ImageTooLarge,
    ZeroDimension,
    HotspotOutsideImage,
    CommentTooLong,
    InvalidOffset,
}

/// Parsed 16-byte XCursor file header.
pub struct FileHeader {
    header_size: u32,
    version: u32,
    ntoc: u32,
}

/// A single 12-byte Table of Contents entry.
pub struct Toc {
    toctype: u32,
    subtype: u32,
    pos: u32,
}

/// Parsed XCursor comment chunk (`0xfffd0001`).
pub struct CommentChunk {
    subtype: u32,
    text: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
        _.text = "";
    }
}

/// A parsed XCursor image frame (stores both RGBA and ARGB pixel buffers).
pub struct Image {
    size: u32,
    width: u32,
    height: u32,
    xhot: u32,
    yhot: u32,
    delay: u32,
    pixels_rgba: []u8,
    pixels_argb: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.pixels_rgba); }
        unsafe { alloc.free(_.pixels_argb); }
    }

    pub fn formatSummary(buf: []u8): ![]const u8 {
        return std.fmt.bufPrint(
            buf,
            "Image {{ size: {d}, width: {d}, height: {d}, xhot: {d}, yhot: {d}, delay: {d} }}",
            .{ _.size, _.width, _.height, _.xhot, _.yhot, _.delay },
        );
    }
}

/// In-memory seekable byte cursor mirroring `std::io::Cursor<&[u8]>`.
pub struct CursorReader {
    data: []const u8,
    pos: usize = 0,

    pub static fn init(data: []const u8): CursorReader {
        return CursorReader { data: data, pos: 0 };
    }

    pub fn position(): usize {
        return _.pos;
    }

    pub fn seekStart(*_, offset: usize): !void {
        if (offset > _.data.len) return XcursorError.InvalidOffset;
        _.pos = offset;
    }

    pub fn readTag(*_, expected: []const u8): !void {
        if (_.pos + expected.len > _.data.len) return XcursorError.UnexpectedEof;
        if (!bytesEq(_.data[_.pos.._.pos + expected.len], expected)) {
            return XcursorError.TagMismatch;
        }
        _.pos += expected.len;
    }

    pub fn readU32(*_): !u32 {
        const val = readU32LE(_.data, _.pos) orelse return XcursorError.UnexpectedEof;
        _.pos += 4;
        return val;
    }

    pub fn takeBytes(*_, alloc: std.mem.Allocator, len: usize): ![]u8 {
        if (len > _.data.len - _.pos) return XcursorError.UnexpectedEof;
        const out = try unsafe { alloc.alloc(u8, len) };
        @memcpy(out, _.data[_.pos.._.pos + len]);
        _.pos += len;
        return out;
    }
}

/// Parse the 16-byte XCursor file header from `reader`.
pub fn parseHeader(reader: *CursorReader): !FileHeader {
    try reader.readTag(XCURSOR_MAGIC);
    const header_size = try reader.readU32();
    const version = try reader.readU32();
    const ntoc = try reader.readU32();
    return FileHeader { header_size: header_size, version: version, ntoc: ntoc };
}

/// Parse a single 12-byte Table of Contents entry from `reader`.
pub fn parseToc(reader: *CursorReader): !Toc {
    const toctype = try reader.readU32();
    const subtype = try reader.readU32();
    const pos = try reader.readU32();
    return Toc { toctype: toctype, subtype: subtype, pos: pos };
}

/// Convert an RGBA byte slice into an ARGB byte buffer (ignoring trailing <4 bytes).
pub fn rgbaToArgb(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    const usable = (input.len / 4) * 4;
    let res = try unsafe { alloc.alloc(u8, usable) };
    let idx: usize = 0;
    while (idx < usable) {
        res[idx] = input[idx + 3];
        res[idx + 1] = input[idx];
        res[idx + 2] = input[idx + 1];
        res[idx + 3] = input[idx + 2];
        idx += 4;
    }
    return res;
}

/// Parse a single XCursor image chunk (`0xfffd0002`) from `reader`.
pub fn parseImg(alloc: std.mem.Allocator, reader: *CursorReader): !Image {
    if ((try reader.readU32()) != IMAGE_HEADER_SIZE) return XcursorError.TagMismatch;
    if ((try reader.readU32()) != CHUNK_TYPE_IMAGE) return XcursorError.TagMismatch;
    const size = try reader.readU32();
    if ((try reader.readU32()) != IMAGE_VERSION) return XcursorError.TagMismatch;

    const width = try reader.readU32();
    const height = try reader.readU32();
    const xhot = try reader.readU32();
    const yhot = try reader.readU32();
    const delay = try reader.readU32();

    if (width > MAX_IMAGE_DIM or height > MAX_IMAGE_DIM) return XcursorError.ImageTooLarge;
    if (width == 0 or height == 0) return XcursorError.ZeroDimension;
    if (xhot > width or yhot > height) return XcursorError.HotspotOutsideImage;

    const img_length_u64: u64 = @as(u64, width) * @as(u64, height) * 4;
    if (img_length_u64 > @as(u64, MAX_IMAGE_BYTES)) return XcursorError.ImageTooLarge;
    const pixels_rgba = try reader.takeBytes(alloc, @intCast(img_length_u64));
    errdefer { unsafe { alloc.free(pixels_rgba); } }
    const pixels_argb = try rgbaToArgb(alloc, pixels_rgba);

    return Image {
        size: size,
        width: width,
        height: height,
        xhot: xhot,
        yhot: yhot,
        delay: delay,
        pixels_rgba: pixels_rgba,
        pixels_argb: pixels_argb,
    };
}

/// Parse a single XCursor comment chunk (`0xfffd0001`) from `reader`.
pub fn parseComment(alloc: std.mem.Allocator, reader: *CursorReader): !CommentChunk {
    if ((try reader.readU32()) != COMMENT_HEADER_SIZE) return XcursorError.TagMismatch;
    if ((try reader.readU32()) != CHUNK_TYPE_COMMENT) return XcursorError.TagMismatch;
    const subtype = try reader.readU32();
    if ((try reader.readU32()) != COMMENT_VERSION) return XcursorError.TagMismatch;
    const text_len = try reader.readU32();
    if (text_len > MAX_COMMENT_LENGTH) return XcursorError.CommentTooLong;
    const text = try reader.takeBytes(alloc, @intCast(text_len));
    return CommentChunk { subtype: subtype, text: text };
}

/// Parse all image chunks from an XCursor stream.
pub fn parseXcursorStream(alloc: std.mem.Allocator, reader: *CursorReader): ![]Image {
    const hdr = try parseHeader(reader);
    try reader.seekStart(@intCast(hdr.header_size));

    let img_positions = ManagedVec<u32>.init(alloc);

    let i: u32 = 0;
    while (i < hdr.ntoc) {
        const toc = try parseToc(reader);
        if (toc.toctype == CHUNK_TYPE_IMAGE) {
            try img_positions.push(toc.pos);
        }
        i += 1;
    }

    let imgs = std.ArrayList(Image).empty;
    errdefer {
        for (item of imgs.items) {
            let mut_item = item;
            mut_item.deinit(alloc);
        }
        imgs.deinit(alloc);
    }

    for (pos of img_positions.items) {
        try reader.seekStart(@intCast(pos));
        try imgs.append(alloc, try parseImg(alloc, reader));
    }
    return imgs.toOwnedSlice(alloc);
}

/// Parse an XCursor binary buffer into a slice of `Image` values, returning `null` on error.
pub fn parseXcursor(alloc: std.mem.Allocator, content: []const u8): ([]Image)? {
    let reader = CursorReader.init(content);
    return parseXcursorStream(alloc, &reader) catch null;
}

/// Parse all comment chunks (`0xfffd0001`) from an XCursor binary buffer.
pub fn parseXcursorComments(alloc: std.mem.Allocator, content: []const u8): ![]CommentChunk {
    let reader = CursorReader.init(content);
    const hdr = try parseHeader(&reader);
    try reader.seekStart(@intCast(hdr.header_size));

    let comment_positions = ManagedVec<u32>.init(alloc);

    let i: u32 = 0;
    while (i < hdr.ntoc) {
        const toc = try parseToc(&reader);
        if (toc.toctype == CHUNK_TYPE_COMMENT) {
            try comment_positions.push(toc.pos);
        }
        i += 1;
    }

    let comments = std.ArrayList(CommentChunk).empty;
    errdefer {
        for (c of comments.items) {
            let mut_c = c;
            mut_c.deinit(alloc);
        }
        comments.deinit(alloc);
    }

    for (pos of comment_positions.items) {
        try reader.seekStart(@intCast(pos));
        try comments.append(alloc, try parseComment(alloc, &reader));
    }
    return comments.toOwnedSlice(alloc);
}

/// Free a slice of `Image` values returned by `parseXcursor` / `parseXcursorStream`.
pub fn freeImages(alloc: std.mem.Allocator, imgs: []Image) {
    for (img of imgs) {
        let mut_img = img;
        mut_img.deinit(alloc);
    }
    unsafe { alloc.free(imgs); }
}

/// Free a slice of `CommentChunk` values returned by `parseXcursorComments`.
pub fn freeComments(alloc: std.mem.Allocator, comments: []CommentChunk) {
    for (c of comments) {
        let mut_c = c;
        mut_c.deinit(alloc);
    }
    unsafe { alloc.free(comments); }
}
