// packages/ico/src/icondir.cp — ICO/CUR container (IconDir and IconDirEntry)
const std = @import("std");
import { IcoError, ByteReader, ByteWriter } from "./errors.cp";
import { Dimensions, Hotspot, IconImage, ImageStats } from "./image.cp";
import { ResourceType } from "./restype.cp";

const PNG_SIGNATURE: [4]u8 = [0x89, 'P', 'N', 'G'];

struct EntrySpan {
    offset: u32,
    size: u32,
}

/// One entry in an ICO or CUR file representing a single icon or cursor image.
pub struct IconDirEntry {
    allocator: std.mem.Allocator,
    restype: ResourceType,
    entry_width: u32,
    entry_height: u32,
    num_colors: u8,
    color_planes: u16,
    bpp: u16,
    raw_data: []u8,

    /// Frees the raw encoded image data owned by this entry.
    pub fn deinit(*_) {
        if (_.raw_data.len > 0) {
            unsafe { _.allocator.free(_.raw_data); }
            _.raw_data = &.{};
        }
    }

    /// Clones this entry using the same allocator.
    pub fn clone(): IcoError!IconDirEntry {
        const dup = unsafe { _.allocator.dupe(u8, _.raw_data) } catch return IcoError.OutOfMemory;
        return IconDirEntry {
            allocator: _.allocator,
            restype: _.restype,
            entry_width: _.entry_width,
            entry_height: _.entry_height,
            num_colors: _.num_colors,
            color_planes: _.color_planes,
            bpp: _.bpp,
            raw_data: dup,
        };
    }

    /// Returns the resource type of this entry (Icon or Cursor).
    pub fn resourceType(): ResourceType {
        return _.restype;
    }

    /// Returns the width of the image in pixels.
    pub fn width(): u32 {
        return _.entry_width;
    }

    /// Returns the height of the image in pixels.
    pub fn height(): u32 {
        return _.entry_height;
    }

    /// Returns the bits-per-pixel of the image, or `0` for cursors (which store hotspot coordinates).
    pub fn bitsPerPixel(): u16 {
        if (_.restype == ResourceType.Cursor) return 0;
        return _.bpp;
    }

    /// Returns the cursor hotspot `(x, y)` or `null` if this entry is an Icon.
    pub fn cursorHotspot(): Hotspot? {
        if (_.restype == ResourceType.Cursor) {
            return Hotspot { x: _.color_planes, y: _.bpp };
        }
        return null;
    }

    /// Returns true if the entry payload begins with the PNG signature.
    pub fn isPng(): bool {
        return _.raw_data.len >= 4 && std.mem.eql(u8, _.raw_data[0..4], &PNG_SIGNATURE);
    }

    /// Returns the raw encoded BMP or PNG payload bytes.
    pub fn data(): []const u8 {
        return _.raw_data;
    }

    /// Decodes just enough of the entry payload to determine actual pixel dimensions.
    pub fn decodeSize(): IcoError!Dimensions {
        if (_.isPng()) {
            return IconImage.readPngSize(_.raw_data);
        }
        let reader = ByteReader.init(_.raw_data);
        return IconImage.readBmpSize(&reader);
    }

    /// Decodes this entry into an `IconImage` with RGBA pixel data.
    pub fn decode(allocator: std.mem.Allocator): IcoError!IconImage {
        let img = if (_.isPng())
            try IconImage.readPng(allocator, _.raw_data)
        else
            try IconImage.readBmp(allocator, _.raw_data);
        errdefer img.deinit();

        if (img.width() != _.entry_width || img.height() != _.entry_height) {
            return IcoError.InvalidData;
        }
        img.setCursorHotspot(_.cursorHotspot());
        return img;
    }

    /// Encodes an `IconImage` into a new `IconDirEntry`, automatically selecting PNG or BMP.
    pub static fn encode(allocator: std.mem.Allocator, img: *const IconImage): IcoError!IconDirEntry {
        let stats = try img.computeStats(allocator);
        defer stats.deinit();
        // Use PNG for non-binary alpha or large (>64x64) images; BMP otherwise.
        const use_png = stats.has_nonbinary_alpha || (@as(u64, img.width()) * @as(u64, img.height()) > 64 * 64);
        if (use_png) {
            return IconDirEntry.encodeAsPngInternal(allocator, img, &stats);
        }
        return IconDirEntry.encodeAsBmpInternal(allocator, img, &stats);
    }

    /// Encodes an `IconImage` as BMP DIB in a new `IconDirEntry`.
    pub static fn encodeAsBmp(allocator: std.mem.Allocator, img: *const IconImage): IcoError!IconDirEntry {
        let stats = try img.computeStats(allocator);
        defer stats.deinit();
        return IconDirEntry.encodeAsBmpInternal(allocator, img, &stats);
    }

    static fn encodeAsBmpInternal(allocator: std.mem.Allocator, img: *const IconImage, stats: *const ImageStats): IcoError!IconDirEntry {
        const res = try img.writeBmpInternal(allocator, stats);
        const hs = img.cursorHotspot();
        const planes: u16 = if (h := hs) h.x else 1;
        const bpp_val: u16 = if (h := hs) h.y else res.bits_per_pixel;
        const rtype = if (hs != null) ResourceType.Cursor else ResourceType.Icon;
        return IconDirEntry {
            allocator: allocator,
            restype: rtype,
            entry_width: img.width(),
            entry_height: img.height(),
            num_colors: res.num_colors,
            color_planes: planes,
            bpp: bpp_val,
            raw_data: res.data,
        };
    }

    /// Encodes an `IconImage` as PNG in a new `IconDirEntry`.
    pub static fn encodeAsPng(allocator: std.mem.Allocator, img: *const IconImage): IcoError!IconDirEntry {
        let stats = try img.computeStats(allocator);
        defer stats.deinit();
        return IconDirEntry.encodeAsPngInternal(allocator, img, &stats);
    }

    static fn encodeAsPngInternal(allocator: std.mem.Allocator, img: *const IconImage, stats: *const ImageStats): IcoError!IconDirEntry {
        const res = try img.writePngInternal(allocator, stats);
        const hs = img.cursorHotspot();
        const planes: u16 = if (h := hs) h.x else 0;
        const bpp_val: u16 = if (h := hs) h.y else res.bits_per_pixel;
        const rtype = if (hs != null) ResourceType.Cursor else ResourceType.Icon;
        return IconDirEntry {
            allocator: allocator,
            restype: rtype,
            entry_width: img.width(),
            entry_height: img.height(),
            num_colors: 0,
            color_planes: planes,
            bpp: bpp_val,
            raw_data: res.data,
        };
    }
}

/// A collection of images representing the contents of a single ICO or CUR file.
pub struct IconDir {
    allocator: std.mem.Allocator,
    restype: ResourceType,
    items: std.ArrayListUnmanaged(IconDirEntry),

    /// Creates a new, empty collection of icons or cursors.
    pub static fn init(allocator: std.mem.Allocator, resource_type: ResourceType): IconDir {
        return IconDir {
            allocator: allocator,
            restype: resource_type,
            items: .empty,
        };
    }

    /// Frees all entries and the entry list.
    pub fn deinit(*_) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit();
        }
        _.items.deinit(_.allocator);
    }

    /// Returns the resource type of this collection.
    pub fn resourceType(): ResourceType {
        return _.restype;
    }

    /// Returns a slice of all entries in this collection.
    pub fn entries(): []const IconDirEntry {
        return _.items.items;
    }

    /// Adds an entry to the collection. Returns `ResourceTypeMismatch` if resource types differ.
    pub fn addEntry(*_, entry: IconDirEntry): IcoError!void {
        if (_.restype != entry.resourceType()) {
            return IcoError.ResourceTypeMismatch;
        }
        _.items.append(_.allocator, entry) catch return IcoError.OutOfMemory;
    }

    /// Reads an ICO or CUR file from a byte slice into memory.
    pub static fn read(allocator: std.mem.Allocator, bytes: []const u8): IcoError!IconDir {
        let reader = ByteReader.init(bytes);
        const reserved = try reader.readU16Le();
        if (reserved != 0) return IcoError.InvalidData;

        const restype_num = try reader.readU16Le();
        const restype = ResourceType.fromNumber(restype_num) orelse return IcoError.InvalidData;

        const num_entries: usize = @as(usize, try reader.readU16Le());
        let dir = IconDir.init(allocator, restype);
        errdefer dir.deinit();

        let spans = unsafe { allocator.alloc(EntrySpan, num_entries) } catch return IcoError.OutOfMemory;
        defer { unsafe { allocator.free(spans); } }

        for (i of 0..num_entries) {
            const width_byte = try reader.readU8();
            const height_byte = try reader.readU8();
            const num_colors = try reader.readU8();
            const entry_reserved = try reader.readU8();
            if (entry_reserved != 0) return IcoError.InvalidData;

            const color_planes = try reader.readU16Le();
            const bpp_val = try reader.readU16Le();
            const data_size = try reader.readU32Le();
            const data_offset = try reader.readU32Le();

            if (@as(u64, data_offset) + @as(u64, data_size) > @as(u64, bytes.len)) {
                return IcoError.InvalidData;
            }

            const w: u32 = if (width_byte == 0) 256 else @as(u32, width_byte);
            const h: u32 = if (height_byte == 0) 256 else @as(u32, height_byte);
            spans[i] = EntrySpan { offset: data_offset, size: data_size };

            const entry = IconDirEntry {
                allocator: allocator,
                restype: restype,
                entry_width: w,
                entry_height: h,
                num_colors: num_colors,
                color_planes: color_planes,
                bpp: bpp_val,
                raw_data: &.{},
            };
            dir.items.append(allocator, entry) catch return IcoError.OutOfMemory;
        }

        // Copy each entry's payload and update actual width/height from BMP/PNG header.
        for (i of 0..num_entries) {
            const sp = spans[i];
            const start: usize = @intCast(sp.offset);
            const end: usize = start + @as(usize, @intCast(sp.size));
            const payload = unsafe { allocator.dupe(u8, bytes[start..end]) } catch return IcoError.OutOfMemory;
            dir.items.items[i].raw_data = payload;

            // If payload header is valid, refine width/height; otherwise defer error until decode().
            const dims_opt: Dimensions? = dir.items.items[i].decodeSize() catch null;
            if (dims := dims_opt) {
                dir.items.items[i].entry_width = dims.width;
                dir.items.items[i].entry_height = dims.height;
            }
        }

        return dir;
    }

    /// Serializes this `IconDir` into an ICO or CUR byte slice.
    pub fn write(allocator: std.mem.Allocator): IcoError![]u8 {
        if (_.items.items.len > 65535) return IcoError.TooManyEntries;

        let writer = ByteWriter.init(allocator);
        errdefer writer.deinit();

        try writer.writeU16Le(0); // reserved
        try writer.writeU16Le(_.restype.number());
        try writer.writeU16Le(@intCast(_.items.items.len));

        let data_offset: u32 = 6 + 16 * @as(u32, @intCast(_.items.items.len));
        for (entry of _.items.items) {
            const w_byte: u8 = if (entry.entry_width > 255) 0 else @intCast(entry.entry_width);
            const h_byte: u8 = if (entry.entry_height > 255) 0 else @intCast(entry.entry_height);
            try writer.writeU8(w_byte);
            try writer.writeU8(h_byte);
            try writer.writeU8(entry.num_colors);
            try writer.writeU8(0); // reserved
            try writer.writeU16Le(entry.color_planes);
            try writer.writeU16Le(entry.bpp);
            const data_size: u32 = @intCast(entry.raw_data.len);
            try writer.writeU32Le(data_size);
            try writer.writeU32Le(data_offset);
            data_offset += data_size;
        }

        for (entry of _.items.items) {
            try writer.writeAll(entry.raw_data);
        }

        return writer.toOwnedSlice();
    }
}
