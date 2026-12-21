// PDF Bookmarks, Outlines, Table of Contents (TOC), XObjects (Image & Form), and Document manipulation
// Ported from crates.io/lopdf@0.48.0 src/{bookmarks,outlines,toc,xobject,processor,destinations}.rs
const std = @import("std");
import { PdfErr, ObjectId, Object, Dictionary, Stream } from "./object.cp";
import { Document } from "./document.cp";
import { flateCompress, flateDecompress } from "./filters.cp";

pub struct Bookmark {
    pub title: []u8;
    pub page_id: ObjectId;
    pub color: [3]f64 = [0.0, 0.0, 0.0];
    pub bold: bool = false;
    pub italic: bool = false;
    pub children: std.ArrayListUnmanaged(u32);

    pub static fn init(alloc: std.mem.Allocator, title: string, page_id: ObjectId): !Bookmark {
        return Bookmark{
            title: unsafe { alloc.dupe(u8, title) }?,
            page_id: page_id,
            children: std.ArrayListUnmanaged(u32).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.title.len > 0) { unsafe { alloc.free(_.title); } }
        _.children.deinit(alloc);
    }

    pub fn flags(): i64 {
        let f: i64 = 0;
        if (_.italic) { f |= 1; }
        if (_.bold) { f |= 2; }
        return f;
    }
}

pub struct TocEntry {
    pub level: usize;
    pub title: []u8;
    pub page_number: u32;
}

pub struct Toc {
    pub alloc: std.mem.Allocator;
    pub entries: std.ArrayListUnmanaged(TocEntry);

    pub static fn init(alloc: std.mem.Allocator): Toc {
        return Toc{
            alloc: alloc,
            entries: std.ArrayListUnmanaged(TocEntry).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { _.alloc.free(_.entries.items[i].title); }
            i += 1;
        }
        _.entries.deinit(_.alloc);
    }

    pub fn add(*_, level: usize, title: string, page_number: u32): !void {
        _.entries.append(_.alloc, TocEntry{
            level: level,
            title: unsafe { _.alloc.dupe(u8, title) }?,
            page_number: page_number,
        })?;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }
}

// Build a PDF Image XObject stream (DeviceRGB / DeviceGray / DeviceCMYK)
pub fn buildImageXObject(
    alloc: std.mem.Allocator,
    width: i64,
    height: i64,
    bits_per_component: i64,
    color_space: string,
    pixels: []const u8,
    compress_flate: bool,
): !Stream {
    let d = Dictionary.init(alloc);
    errdefer d.deinit();
    d.set("Type", Object.name(alloc, "XObject")?)?;
    d.set("Subtype", Object.name(alloc, "Image")?)?;
    d.set("Width", Object.integer(width))?;
    d.set("Height", Object.integer(height))?;
    d.set("BitsPerComponent", Object.integer(bits_per_component))?;
    d.set("ColorSpace", Object.name(alloc, color_space)?)?;

    if (compress_flate) {
        const zipped = flateCompress(alloc, pixels)?;
        defer { unsafe { alloc.free(zipped); } }
        d.set("Filter", Object.name(alloc, "FlateDecode")?)?;
        return Stream.init(alloc, d, zipped);
    }
    return Stream.init(alloc, d, pixels);
}

// Build a PDF Form XObject stream with BBox [x0, y0, x1, y1]
pub fn buildFormXObject(
    alloc: std.mem.Allocator,
    bbox: [4]f64,
    content_bytes: []const u8,
): !Stream {
    let d = Dictionary.init(alloc);
    errdefer d.deinit();
    d.set("Type", Object.name(alloc, "XObject")?)?;
    d.set("Subtype", Object.name(alloc, "Form")?)?;
    d.set("FormType", Object.integer(1))?;
    let box_arr = Object.array();
    box_arr.arrayPush(alloc, Object.real(bbox[0]))?;
    box_arr.arrayPush(alloc, Object.real(bbox[1]))?;
    box_arr.arrayPush(alloc, Object.real(bbox[2]))?;
    box_arr.arrayPush(alloc, Object.real(bbox[3]))?;
    d.set("BBox", box_arr)?;
    return Stream.init(alloc, d, content_bytes);
}

// Compress all uncompressed streams in a Document using FlateDecode
pub fn compressDocumentStreams(doc: *Document): !usize {
    let count: usize = 0;
    let it = doc.objects.valueIterator();
    while (obj := it.next()) {
        if (obj.kind == .Stream) {
            if (st := obj.stream_val) {
                let st_mut = st;
                if (!st_mut.isCompressed() && st_mut.allows_compression && st_mut.content.len > 0) {
                    const zipped = flateCompress(doc.alloc, st_mut.content)?;
                    defer { unsafe { doc.alloc.free(zipped); } }
                    st_mut.setContent(doc.alloc, zipped)?;
                    st_mut.dict.set("Filter", Object.name(doc.alloc, "FlateDecode")?)?;
                    obj.stream_val = st_mut;
                    count += 1;
                }
            }
        }
    }
    return count;
}

// Decompress all FlateDecode streams in a Document
pub fn decompressDocumentStreams(doc: *Document): !usize {
    let count: usize = 0;
    let it = doc.objects.valueIterator();
    while (obj := it.next()) {
        if (obj.kind == .Stream) {
            if (st := obj.stream_val) {
                let st_mut = st;
                if (fname := st_mut.dict.getName("Filter") catch null) {
                    if (std.mem.eql(u8, fname, "FlateDecode")) {
                        const raw = flateDecompress(doc.alloc, st_mut.content)?;
                        defer { unsafe { doc.alloc.free(raw); } }
                        st_mut.setContent(doc.alloc, raw)?;
                        * = st_mut.dict.remove("Filter");
                        obj.stream_val = st_mut;
                        count += 1;
                    }
                }
            }
        }
    }
    return count;
}
