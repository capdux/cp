// Core binary view, ISO-BMFF box scanner, EXIF orientation reader, and BitReader for image-size.
const std = @import("std");
import {
    bytesEq,
    readU16BE,
    readU16LE,
    readU32BE,
    readU32LE,
    readU64BE,
    readU64LE,
} from "cap:bin";

pub const ImageSizeError = error{
    UnsupportedType,
    DisabledType,
    InvalidImage,
    TruncatedInput,
    OutOfMemory,
};

pub struct ImageDim {
    width: u32,
    height: u32,
    type_name: ([]const u8)? = null,
}

pub struct ImageResult {
    width: u32,
    height: u32,
    type_name: []const u8,
    orientation: u16? = null,
    compression: u32? = null,
    images: []ImageDim = [],

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.images.len > 0) {
            unsafe { alloc.free(_.images); }
            _.images = [];
        }
    }
}

pub struct View {
    data: []const u8,

    pub static fn from(data: []const u8): View {
        return View { data: data };
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn u8At(offset: usize): ImageSizeError!u8 {
        if (offset >= _.data.len) return ImageSizeError.TruncatedInput;
        return _.data[offset];
    }

    pub fn u16be(offset: usize): ImageSizeError!u16 {
        return readU16BE(_.data, offset) orelse return ImageSizeError.TruncatedInput;
    }

    pub fn u16le(offset: usize): ImageSizeError!u16 {
        return readU16LE(_.data, offset) orelse return ImageSizeError.TruncatedInput;
    }

    pub fn i16le(offset: usize): ImageSizeError!i16 {
        const raw = try _.u16le(offset);
        return @bitCast(raw);
    }

    pub fn u24le(offset: usize): ImageSizeError!u32 {
        if (offset + 3 > _.data.len) return ImageSizeError.TruncatedInput;
        return (_.data[offset] as u32)
            | ((_.data[offset + 1] as u32) << 8)
            | ((_.data[offset + 2] as u32) << 16);
    }

    pub fn u32be(offset: usize): ImageSizeError!u32 {
        return readU32BE(_.data, offset) orelse return ImageSizeError.TruncatedInput;
    }

    pub fn u32le(offset: usize): ImageSizeError!u32 {
        return readU32LE(_.data, offset) orelse return ImageSizeError.TruncatedInput;
    }

    pub fn i32le(offset: usize): ImageSizeError!i32 {
        const raw = try _.u32le(offset);
        return @bitCast(raw);
    }

    pub fn u64be(offset: usize): ImageSizeError!u64 {
        return readU64BE(_.data, offset) orelse return ImageSizeError.TruncatedInput;
    }

    pub fn u64le(offset: usize): ImageSizeError!u64 {
        return readU64LE(_.data, offset) orelse return ImageSizeError.TruncatedInput;
    }

    pub fn getU16(offset: usize, le: bool): ImageSizeError!u16 {
        return if (le) try _.u16le(offset) else try _.u16be(offset);
    }

    pub fn getU32(offset: usize, le: bool): ImageSizeError!u32 {
        return if (le) try _.u32le(offset) else try _.u32be(offset);
    }

    pub fn getU64(offset: usize, le: bool): ImageSizeError!u64 {
        return if (le) try _.u64le(offset) else try _.u64be(offset);
    }

    pub fn is(offset: usize, expected: []const u8): bool {
        if (offset + expected.len > _.data.len) return false;
        return bytesEq(_.data[offset .. offset + expected.len], expected);
    }

    pub fn subview(offset: usize, length: usize): ImageSizeError!View {
        if (offset + length > _.data.len) return ImageSizeError.TruncatedInput;
        return View { data: _.data[offset .. offset + length] };
    }
}

pub struct BoxInfo {
    offset: usize,
    size: usize,
}

const BOX_HEADER_SIZE: usize = 8;

pub fn fourCC(text: []const u8): u32 {
    if (text.len < 4) return 0;
    return ((text[0] as u32) << 24)
        | ((text[1] as u32) << 16)
        | ((text[2] as u32) << 8)
        | (text[3] as u32);
}

pub fn findBox(view: View, box_name: []const u8, start_offset: usize): BoxInfo? {
    const target_code = fourCC(box_name);
    let cur = start_offset;
    while (cur < view.len()) {
        if (view.len() - cur < 4) break;
        const box_size = (view.u32be(cur) catch break) as usize;
        if (box_size < BOX_HEADER_SIZE) {
            cur += BOX_HEADER_SIZE;
            continue;
        }
        if (view.len() - cur < box_size) break;
        const code = view.u32be(cur + 4) catch break;
        if (code == target_code) {
            return BoxInfo { offset: cur, size: box_size };
        }
        cur += box_size;
    }
    return null;
}

pub fn readExifOrientation(view: View, offset: usize): u16? {
    const le = view.is(offset, "II");
    if (!le && !view.is(offset, "MM")) return null;
    if (offset + 8 > view.len()) return null;
    const ifd_off = (view.getU32(offset + 4, le) catch return null) as usize;
    if (offset + ifd_off + 2 > view.len()) return null;
    const entry_count = (view.getU16(offset + ifd_off, le) catch return null) as usize;
    let pos = offset + ifd_off + 2;
    for (i of 0..entry_count) {
        * = i;
        if (pos + 12 > view.len()) break;
        const tag = view.getU16(pos, le) catch break;
        const field_type = view.getU16(pos + 2, le) catch break;
        const count = view.getU32(pos + 4, le) catch break;
        if (tag == 274 && field_type == 3 && count == 1) {
            return view.getU16(pos + 8, le) catch return null;
        }
        pos += 12;
    }
    return null;
}

pub struct BitReader {
    input: []const u8,
    little_endian: bool,
    byte_offset: usize = 2,
    bit_offset: u4 = 0,

    pub static fn init(input: []const u8, little_endian: bool): BitReader {
        return BitReader { input: input, little_endian: little_endian };
    }

    pub fn getBits(*_, length: u6): ImageSizeError!u32 {
        let result: u32 = 0;
        let bits_read: u6 = 0;
        while (bits_read < length) {
            if (_.byte_offset >= _.input.len) return ImageSizeError.TruncatedInput;
            const current_byte: u32 = _.input[_.byte_offset] as u32;
            const bits_left: u6 = (8 - (_.bit_offset as u6));
            const rem: u6 = length - bits_read;
            const take: u6 = if (rem < bits_left) rem else bits_left;
            if (_.little_endian) {
                const shift_amt: u5 = _.bit_offset as u5;
                const mask: u32 = ((1 as u32) << (take as u5)) - 1;
                const bits = (current_byte >> shift_amt) & mask;
                result |= bits << (bits_read as u5);
            } else {
                const rshift: u5 = (8 - (_.bit_offset as u6) - take) as u5;
                const mask: u32 = (((1 as u32) << (take as u5)) - 1) << rshift;
                const bits = (current_byte & mask) >> rshift;
                result = (result << (take as u5)) | bits;
            }
            bits_read += take;
            const next_bit: u6 = (_.bit_offset as u6) + take;
            if (next_bit == 8) {
                _.byte_offset += 1;
                _.bit_offset = 0;
            } else {
                _.bit_offset = next_bit as u4;
            }
        }
        return result;
    }
}
