// TIFF, BigTIFF, and HEIF/AVIF/HEIC container dimension detectors.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { View, ImageDim, ImageResult, ImageSizeError, BoxInfo, fourCC, findBox } from "./view.cp";

// --- TIFF & BigTIFF ---
const TAG_WIDTH: u16 = 256;
const TAG_HEIGHT: u16 = 257;
const TAG_COMPRESSION: u16 = 259;
const TAG_ORIENTATION: u16 = 274;

const TYPE_SHORT: u16 = 3;
const TYPE_LONG: u16 = 4;
const TYPE_LONG8: u16 = 16;

pub fn validateTiff(view: View): bool {
    const sig = view.u32be(0) catch return false;
    return sig == 0x49492A00 || sig == 0x4D4D002A || sig == 0x49492B00 || sig == 0x4D4D002B;
}

fn readTiffTagValue(view: View, field_type: u16, offset: usize, le: bool): ImageSizeError!u64 {
    if (field_type == TYPE_SHORT) return (try view.getU16(offset, le)) as u64;
    if (field_type == TYPE_LONG) return (try view.getU32(offset, le)) as u64;
    if (field_type == TYPE_LONG8) return try view.getU64(offset, le);
    return 0;
}

pub fn calcTiff(view: View): ImageSizeError!ImageResult {
    const is_big_endian = view.is(0, "MM");
    const le = !is_big_endian;
    const version = try view.getU16(2, le);
    const is_big_tiff = version == 43;
    if (is_big_tiff) {
        const byte_size = try view.getU16(4, le);
        const reserved = try view.getU16(6, le);
        if (byte_size != 8 || reserved != 0) return ImageSizeError.InvalidImage;
    }
    const count_size: usize = if (is_big_tiff) 8 else 2;
    const entry_size: usize = if (is_big_tiff) 20 else 12;
    const value_offset: usize = if (is_big_tiff) 12 else 8;
    const ifd_offset: usize = if (is_big_tiff)
        @intCast(try view.getU64(8, le))
    else
        (try view.getU32(4, le)) as usize;

    let width: u32 = 0;
    let height: u32 = 0;
    let compression: u32? = null;
    let orientation: u16? = null;

    let offset = ifd_offset + count_size;
    while (offset + entry_size <= view.len()) {
        const code = try view.getU16(offset, le);
        if (code == 0) break;
        const field_type = try view.getU16(offset + 2, le);
        const count: u64 = if (is_big_tiff)
            try view.getU64(offset + 4, le)
        else
            (try view.getU32(offset + 4, le)) as u64;

        const valid_type = field_type == TYPE_SHORT || field_type == TYPE_LONG || (is_big_tiff && field_type == TYPE_LONG8);
        if (count == 1 && valid_type) {
            const val = try readTiffTagValue(view, field_type, offset + value_offset, le);
            if (code == TAG_WIDTH) { width = @intCast(val); }
            else if (code == TAG_HEIGHT) { height = @intCast(val); }
            else if (code == TAG_COMPRESSION) { compression = @intCast(val); }
            else if (code == TAG_ORIENTATION) { orientation = @intCast(val); }
        }
        offset += entry_size;
    }

    if (width == 0 || height == 0) return ImageSizeError.InvalidImage;
    return ImageResult {
        width: width,
        height: height,
        type_name: if (is_big_tiff) "bigtiff" else "tiff",
        orientation: orientation,
        compression: compression,
    };
}

// --- HEIF / AVIF / HEIC ---
fn lookupHeifBrand(code: u32): ([]const u8)? {
    if (code == fourCC("avif") || code == fourCC("avis")) return "avif";
    if (code == fourCC("mif1") || code == fourCC("msf1")) return "heif";
    if (code == fourCC("heic") || code == fourCC("heix") || code == fourCC("hevc") || code == fourCC("hevx")) return "heic";
    return null;
}

fn toHeifOrientation(irot: u8?, imir: u8?): u16 {
    const rot: usize = (irot orelse 0) as usize;
    if (imir == null) {
        const tbl: [4]u16 = [1, 8, 3, 6];
        return tbl[rot & 3];
    }
    if (imir.? == 0) {
        const tbl: [4]u16 = [2, 5, 4, 7];
        return tbl[rot & 3];
    }
    const tbl: [4]u16 = [4, 7, 2, 5];
    return tbl[rot & 3];
}

fn applyClap(view: View, clap: BoxInfo, max_w: u32, max_h: u32): ImageDim? {
    if (clap.size < 40) return null;
    const wn = view.u32be(clap.offset + 8) catch return null;
    const wd = view.u32be(clap.offset + 12) catch return null;
    const hn = view.u32be(clap.offset + 16) catch return null;
    const hd = view.u32be(clap.offset + 20) catch return null;
    if (wd == 0 || hd == 0) return null;
    const w: u32 = @intFromFloat(@round((wn as f64) / (wd as f64)));
    const h: u32 = @intFromFloat(@round((hn as f64) / (hd as f64)));
    if (w == 0 || h == 0 || w > max_w || h > max_h) return null;
    return ImageDim { width: w, height: h };
}

struct PropEntryBox {
    prop_index: u32,
    box: BoxInfo,
}

struct PropEntryU8 {
    prop_index: u32,
    value: u8,
}

struct ItemAssoc {
    item_id: u32,
    props: []u32,
}

fn findBoxByProp(list: []const PropEntryBox, prop_idx: u32): BoxInfo? {
    for (i of 0..list.len) {
        if (list[i].prop_index == prop_idx) return list[i].box;
    }
    return null;
}

fn findU8ByProp(list: []const PropEntryU8, prop_idx: u32): u8? {
    for (i of 0..list.len) {
        if (list[i].prop_index == prop_idx) return list[i].value;
    }
    return null;
}

fn assocContains(props: []const u32, target: u32): bool {
    for (i of 0..props.len) {
        if (props[i] == target) return true;
    }
    return false;
}

fn readIpma(
    alloc: std.mem.Allocator,
    view: View,
    iprp: BoxInfo,
    ipco: BoxInfo,
): !std.ArrayList(ItemAssoc) {
    let result = std.ArrayList(ItemAssoc).empty;
    const ipma = findBox(view, "ipma", ipco.offset + ipco.size) orelse return result;
    if (ipma.offset + ipma.size > iprp.offset + iprp.size) return result;
    const flags = view.u8At(ipma.offset + 11) catch return result;
    const entries = (view.u32be(ipma.offset + 12) catch return result) as usize;
    let off = ipma.offset + 16;
    for (i of 0..entries) {
        * = i;
        if (off + 2 > view.len()) break;
        const id: u32 = if ((flags & 1) != 0)
            (view.u32be(off) catch break)
        else
            ((view.u16be(off) catch break) as u32);
        off += if ((flags & 1) != 0) 4 else 2;
        if (off + 1 > view.len()) break;
        const count = (view.u8At(off) catch break) as usize;
        off += 1;
        let p_list = try unsafe { alloc.alloc(u32, count) };
        let filled: usize = 0;
        for (j of 0..count) {
            * = j;
            if ((flags & 1) != 0) {
                if (off + 2 > view.len()) break;
                p_list[filled] = ((view.u16be(off) catch break) & 0x7FFF) as u32;
                off += 2;
            } else {
                if (off + 1 > view.len()) break;
                p_list[filled] = ((view.u8At(off) catch break) & 0x7F) as u32;
                off += 1;
            }
            filled += 1;
        }
        try result.append(alloc, ItemAssoc { item_id: id, props: p_list[0..filled] });
    }
    return result;
}

pub fn validateHeif(view: View): bool {
    if (!view.is(4, "ftyp")) return false;
    const ftyp = findBox(view, "ftyp", 0) orelse return false;
    const brand_code = view.u32be(ftyp.offset + 8) catch return false;
    return lookupHeifBrand(brand_code) != null;
}

pub fn calcHeif(alloc: std.mem.Allocator, view: View): ImageSizeError!ImageResult {
    const meta = findBox(view, "meta", 0) orelse return ImageSizeError.InvalidImage;
    const iprp = findBox(view, "iprp", meta.offset + 12) orelse return ImageSizeError.InvalidImage;
    const ipco = findBox(view, "ipco", iprp.offset + 8) orelse return ImageSizeError.InvalidImage;
    const brand_name = lookupHeifBrand(try view.u32be(8)) orelse "heif";

    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    const tmp = arena.allocator();

    let images = ManagedVec<ImageDim>.init(tmp);
    let raw_sizes = ManagedVec<ImageDim>.init(tmp);
    let ispe_indices = ManagedVec<u32>.init(tmp);
    let claps = ManagedVec<PropEntryBox>.init(tmp);
    let irots = ManagedVec<PropEntryU8>.init(tmp);
    let imirs = ManagedVec<PropEntryU8>.init(tmp);

    let orientation: u16 = 1;
    let pending_irot: u8? = null;
    let pending_imir: u8? = null;
    let prop_idx: u32 = 1;
    let off = ipco.offset + 8;
    const end = ipco.offset + ipco.size;

    while (off + 8 <= end) {
        const size = (try view.u32be(off)) as usize;
        if (size < 8 || off + size > end) break;
        if (view.is(off + 4, "ispe")) {
            if (size < 20) return ImageSizeError.InvalidImage;
            const rw = try view.u32be(off + 12);
            const rh = try view.u32be(off + 16);
            orientation = toHeifOrientation(pending_irot, pending_imir);
            const dim = ImageDim { width: rw, height: rh };
            images.push(dim) catch return ImageSizeError.OutOfMemory;
            raw_sizes.push(dim) catch return ImageSizeError.OutOfMemory;
            ispe_indices.push(prop_idx) catch return ImageSizeError.OutOfMemory;
            pending_irot = null;
            pending_imir = null;
        } else if (view.is(off + 4, "clap")) {
            claps.push(PropEntryBox { prop_index: prop_idx, box: BoxInfo { offset: off, size: size } }) catch return ImageSizeError.OutOfMemory;
        } else if (view.is(off + 4, "irot")) {
            const angle = (try view.u8At(off + 8)) & 0x03;
            pending_irot = angle;
            irots.push(PropEntryU8 { prop_index: prop_idx, value: angle }) catch return ImageSizeError.OutOfMemory;
        } else if (view.is(off + 4, "imir")) {
            const axis = (try view.u8At(off + 8)) & 0x01;
            pending_imir = axis;
            imirs.push(PropEntryU8 { prop_index: prop_idx, value: axis }) catch return ImageSizeError.OutOfMemory;
        }
        prop_idx += 1;
        off += size;
    }

    const assocs = readIpma(tmp, view, iprp, ipco) catch return ImageSizeError.OutOfMemory;
    if (assocs.items.len > 0) {
        for (i of 0..images.items.len) {
            for (a of 0..assocs.items.len) {
                if (assocContains(assocs.items[a].props, ispe_indices.items[i])) {
                    for (p of 0..assocs.items[a].props.len) {
                        if (cb := findBoxByProp(claps.items, assocs.items[a].props[p])) {
                            if (clapped := applyClap(view, cb, raw_sizes.items[i].width, raw_sizes.items[i].height)) {
                                images.items[i] = clapped;
                            }
                            break;
                        }
                    }
                    break;
                }
            }
        }
        if (pitm := findBox(view, "pitm", meta.offset + 12)) {
            const ver = view.u8At(pitm.offset + 8) catch 0;
            const prim_id: u32 = if (ver == 0) ((view.u16be(pitm.offset + 12) catch 0) as u32) else (view.u32be(pitm.offset + 12) catch 0);
            for (a of 0..assocs.items.len) {
                if (assocs.items[a].item_id == prim_id) {
                    let p_irot: u8? = null;
                    let p_imir: u8? = null;
                    for (p of 0..assocs.items[a].props.len) {
                        const pi = assocs.items[a].props[p];
                        if (p_irot == null) p_irot = findU8ByProp(irots.items, pi);
                        if (p_imir == null) p_imir = findU8ByProp(imirs.items, pi);
                    }
                    if (p_irot != null || p_imir != null) {
                        orientation = toHeifOrientation(p_irot, p_imir);
                    }
                    break;
                }
            }
        }
    }

    if (images.items.len == 0) return ImageSizeError.InvalidImage;
    const w0 = images.items[0].width;
    const h0 = images.items[0].height;
    if (images.items.len == 1) {
        return ImageResult { width: w0, height: h0, type_name: brand_name, orientation: orientation };
    }
    const out_imgs = unsafe { alloc.dupe(ImageDim, images.items) } catch return ImageSizeError.OutOfMemory;
    return ImageResult { width: w0, height: h0, type_name: brand_name, orientation: orientation, images: out_imgs };
}
