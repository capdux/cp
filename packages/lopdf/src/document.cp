// PDF Document, Writer, DateTime, ToUnicode CMap, and Bookmarks/Outlines
// Ported from crates.io/lopdf@0.48.0 src/{document,writer,creator,datetime,encodings/cmap,bookmarks,outlines,toc}.rs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { PdfErr, ObjectId, Object, ObjectKind, Dictionary, Stream } from "./object.cp";
import { Xref, XrefEntry, XrefType } from "./xref.cp";
import { Operation, Content, writeInlineObject } from "./content.cp";
import { PdfParser } from "./parser.cp";
import { flateCompress, flateDecompress } from "./filters.cp";

pub struct SaveOptions {
    pub use_object_streams: bool = false;
    pub compress_streams: bool = false;
}

pub struct Document {
    pub alloc: std.mem.Allocator;
    pub version: []u8;
    pub trailer: Dictionary;
    pub reference_table: Xref;
    pub objects: std.AutoHashMapUnmanaged(u64, Object);
    pub max_id: u32 = 0;

    pub static fn withVersion(alloc: std.mem.Allocator, version: string): !Document {
        return Document{
            alloc: alloc,
            version: unsafe { alloc.dupe(u8, version) }?,
            trailer: Dictionary.init(alloc),
            reference_table: Xref.init(alloc, 0, .CrossReferenceTable),
            objects: std.AutoHashMapUnmanaged(u64, Object).empty,
            max_id: 0,
        };
    }

    pub static fn init(alloc: std.mem.Allocator): !Document {
        return Document.withVersion(alloc, "1.5");
    }

    pub fn deinit(*_) {
        if (_.version.len > 0) {
            unsafe { _.alloc.free(_.version); }
        }
        _.trailer.deinit();
        _.reference_table.deinit();
        let it = _.objects.valueIterator();
        while (ptr := it.next()) {
            ptr.deinit(_.alloc);
        }
        _.objects.deinit(_.alloc);
    }

    pub fn newObjectId(*_): ObjectId {
        _.max_id += 1;
        return ObjectId.init(_.max_id, 0);
    }

    pub fn addObject(*_, obj: Object): !ObjectId {
        const id = _.newObjectId();
        _.objects.put(_.alloc, id.pack(), obj)?;
        return id;
    }

    pub fn setObject(*_, id: ObjectId, obj: Object): !void {
        if (id.num > _.max_id) {
            _.max_id = id.num;
        }
        if (old := _.objects.getPtr(id.pack())) {
            old.deinit(_.alloc);
            old.* = obj;
        } else {
            _.objects.put(_.alloc, id.pack(), obj)?;
        }
    }

    pub fn getObject(id: ObjectId): (*Object)? {
        return _.objects.getPtr(id.pack());
    }

    pub fn objectCount(): usize {
        return _.objects.count();
    }

    // Serialize the complete PDF document to bytes (%PDF-x.y + objects + xref + trailer + startxref + %%EOF)
    pub fn saveToBytes(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        // 1. Header + binary comment
        out.appendSlice(alloc, "%PDF-")?;
        out.appendSlice(alloc, _.version)?;
        out.appendSlice(alloc, "\n%\xe2\xe3\xcf\xd3\n")?;

        // 2. Collect and sort object IDs
        let ids = ManagedVec<ObjectId>.init(alloc);
        let it = _.objects.keyIterator();
        while (k := it.next()) {
            ids.push(ObjectId.unpack(k.*))?;
        }
        // Simple insertion sort by object number
        let i: usize = 1;
        while (i < ids.items.len) {
            const key = ids.items[i];
            let j = i;
            while (j > 0 && ids.items[j - 1].num > key.num) {
                ids.items[j] = ids.items[j - 1];
                j -= 1;
            }
            ids.items[j] = key;
            i += 1;
        }

        // 3. Write indirect objects and record byte offsets
        let offsets = std.AutoHashMapUnmanaged(u32, usize).empty;
        defer offsets.deinit(alloc);
        let idx: usize = 0;
        while (idx < ids.items.len) {
            const oid = ids.items[idx];
            offsets.put(alloc, oid.num, out.items.len)?;
            let hdr_buf: [48]u8 = [0; 48];
            const hdr = std.fmt.bufPrint(&hdr_buf, "{d} {d} obj\n", .{ oid.num, oid.gen }) catch return PdfErr.OutOfMemory;
            out.appendSlice(alloc, hdr)?;
            if (obj_ptr := _.objects.getPtr(oid.pack())) {
                writeInlineObject(alloc, &out, obj_ptr)?;
            }
            out.appendSlice(alloc, "\nendobj\n")?;
            idx += 1;
        }

        // 4. Write xref table
        const xref_offset = out.items.len;
        const size_val = _.max_id + 1;
        let xref_hdr: [48]u8 = [0; 48];
        const xh = std.fmt.bufPrint(&xref_hdr, "xref\n0 {d}\n0000000000 65535 f \n", .{size_val}) catch return PdfErr.OutOfMemory;
        out.appendSlice(alloc, xh)?;
        let obj_num: u32 = 1;
        while (obj_num < size_val) {
            let line_buf: [32]u8 = [0; 32];
            if (off := offsets.get(obj_num)) {
                const line = std.fmt.bufPrint(&line_buf, "{d:0>10} 00000 n \n", .{off}) catch return PdfErr.OutOfMemory;
                out.appendSlice(alloc, line)?;
            } else {
                out.appendSlice(alloc, "0000000000 65535 f \n")?;
            }
            obj_num += 1;
        }

        // 5. Write trailer dictionary
        out.appendSlice(alloc, "trailer\n")?;
        let tr = _.trailer.clone(alloc)?;
        defer tr.deinit();
        tr.set("Size", Object.integer(size_val as i64))?;
        let tr_obj = Object.dictionary(tr);
        writeInlineObject(alloc, &out, &tr_obj)?;
        // Avoid double-free of tr since tr_obj doesn't own it after defer
        tr_obj.dict_val = null;

        let tail_buf: [64]u8 = [0; 64];
        const tail = std.fmt.bufPrint(&tail_buf, "\nstartxref\n{d}\n%%EOF\n", .{xref_offset}) catch return PdfErr.OutOfMemory;
        out.appendSlice(alloc, tail)?;
        return out.toOwnedSlice(alloc);
    }

    // Load a PDF Document from raw bytes
    pub static fn loadFromBytes(alloc: std.mem.Allocator, data: []const u8): !Document {
        let parser = PdfParser.init(alloc, data);
        const ver = parser.parseHeader()?;
        let doc = Document{
            alloc: alloc,
            version: ver,
            trailer: Dictionary.init(alloc),
            reference_table: Xref.init(alloc, 0, .CrossReferenceTable),
            objects: std.AutoHashMapUnmanaged(u64, Object).empty,
            max_id: 0,
        };
        errdefer doc.deinit();

        // Scan indirect objects ("N G obj ... endobj") and trailer dictionary
        let pos: usize = 0;
        while (pos < data.len) {
            if (pos + 7 <= data.len && std.mem.eql(u8, data[pos..(pos + 7)], "trailer")) {
                let tp = PdfParser.init(alloc, data[(pos + 7)..]);
                tp.skipWhitespaceAndComments();
                if (tr := tp.parseDictionary() catch null) {
                    doc.trailer.deinit();
                    doc.trailer = tr;
                    pos += 7 + tp.pos;
                    continue;
                }
            }
            // Look for " obj" preceded by "<num> <gen>"
            if (data[pos] >= '0' && data[pos] <= '9' && (pos == 0 || data[pos - 1] == '\n' || data[pos - 1] == '\r')) {
                let lp = PdfParser.init(alloc, data[pos..]);
                const t1 = lp.readToken();
                const t2 = lp.readToken();
                const t3 = lp.readToken();
                if (std.mem.eql(u8, t3, "obj")) {
                    if (num := std.fmt.parseInt(u32, t1, 10) catch null) {
                        if (gen := std.fmt.parseInt(u16, t2, 10) catch null) {
                            if (obj := lp.parseObject() catch null) {
                                doc.setObject(ObjectId.init(num, gen), obj)?;
                                doc.reference_table.insert(num, XrefEntry.normal(pos as u32, gen))?;
                                pos += lp.pos;
                                continue;
                            }
                        }
                    }
                }
            }
            pos += 1;
        }
        return doc;
    }

    // Collect all /Page object IDs in document order
    pub fn getPages(alloc: std.mem.Allocator): ![]ObjectId {
        let pages = std.ArrayListUnmanaged(ObjectId).empty;
        errdefer pages.deinit(alloc);
        let it = _.objects.iterator();
        while (entry := it.next()) {
            const obj = entry.value_ptr;
            if (obj.kind == .Dictionary) {
                if (d := obj.dict_val) {
                    if (tname := d.getName("Type") catch null) {
                        if (std.mem.eql(u8, tname, "Page")) {
                            pages.append(alloc, ObjectId.unpack(entry.key_ptr.*))?;
                        }
                    }
                }
            }
        }
        return pages.toOwnedSlice(alloc);
    }

    // Extract text from a specific page object ID
    pub fn extractPageText(alloc: std.mem.Allocator, page_id: ObjectId): ![]u8 {
        const page_obj = _.getObject(page_id) orelse return PdfErr.ObjectNotFound;
        if (page_obj.kind != .Dictionary) { return PdfErr.TypeMismatch; }
        const pdict = page_obj.dict_val orelse return PdfErr.TypeMismatch;
        const contents_ref = pdict.getReference("Contents")?;
        const stream_obj = _.getObject(contents_ref) orelse return PdfErr.ObjectNotFound;
        if (stream_obj.kind != .Stream) { return PdfErr.TypeMismatch; }
        const st = stream_obj.stream_val orelse return PdfErr.InvalidStream;
        let raw_bytes: []const u8 = st.content;
        let decompressed: ([]u8)? = null;
        defer {
            if (dc := decompressed) { unsafe { alloc.free(dc); } }
        }
        if (fname := st.dict.getName("Filter") catch null) {
            if (std.mem.eql(u8, fname, "FlateDecode")) {
                const dec_buf = flateDecompress(alloc, st.content)?;
                decompressed = dec_buf;
                raw_bytes = dec_buf;
            }
        }
        let content = PdfParser.parseContentStream(alloc, raw_bytes)?;
        defer content.deinit();
        return content.extractText(alloc);
    }
}

// PDF DateTime parser/formatter: D:YYYYMMDDHHmmSSOHH'mm' (ISO 32000-1 7.9.4)
pub struct PdfDateTime {
    pub year: u16 = 1970;
    pub month: u8 = 1;
    pub day: u8 = 1;
    pub hour: u8 = 0;
    pub minute: u8 = 0;
    pub second: u8 = 0;
    pub tz_sign: u8 = 'Z';
    pub tz_hour: u8 = 0;
    pub tz_minute: u8 = 0;

    pub static fn parse(s: string): !PdfDateTime {
        let rest = s;
        if (std.mem.startsWith(u8, rest, "D:")) {
            rest = rest[2..];
        }
        if (rest.len < 4) { return PdfErr.InvalidDateTime; }
        let dt = PdfDateTime{};
        dt.year = std.fmt.parseInt(u16, rest[0..4], 10) catch return PdfErr.InvalidDateTime;
        if (rest.len >= 6) { dt.month = std.fmt.parseInt(u8, rest[4..6], 10) catch return PdfErr.InvalidDateTime; }
        if (rest.len >= 8) { dt.day = std.fmt.parseInt(u8, rest[6..8], 10) catch return PdfErr.InvalidDateTime; }
        if (rest.len >= 10) { dt.hour = std.fmt.parseInt(u8, rest[8..10], 10) catch return PdfErr.InvalidDateTime; }
        if (rest.len >= 12) { dt.minute = std.fmt.parseInt(u8, rest[10..12], 10) catch return PdfErr.InvalidDateTime; }
        if (rest.len >= 14) { dt.second = std.fmt.parseInt(u8, rest[12..14], 10) catch return PdfErr.InvalidDateTime; }
        if (rest.len >= 15) {
            dt.tz_sign = rest[14];
            if (rest.len >= 17 && (dt.tz_sign == '+' || dt.tz_sign == '-')) {
                dt.tz_hour = std.fmt.parseInt(u8, rest[15..17], 10) catch 0;
            }
            if (rest.len >= 20 && rest[17] == '\'') {
                dt.tz_minute = std.fmt.parseInt(u8, rest[18..20], 10) catch 0;
            }
        }
        return dt;
    }

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        let buf: [32]u8 = [0; 32];
        const s = if (_.tz_sign == 'Z')
            std.fmt.bufPrint(&buf, "D:{d:0>4}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{d:0>2}Z", .{
                _.year, _.month, _.day, _.hour, _.minute, _.second,
            }) catch return PdfErr.OutOfMemory
        else
            std.fmt.bufPrint(&buf, "D:{d:0>4}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{d:0>2}{c}{d:0>2}'{d:0>2}'", .{
                _.year, _.month, _.day, _.hour, _.minute, _.second, _.tz_sign, _.tz_hour, _.tz_minute,
            }) catch return PdfErr.OutOfMemory;
        return unsafe { alloc.dupe(u8, s) };
    }
}

// ToUnicode CMap parser (beginbfchar / beginbfrange)
pub struct ToUnicodeCMap {
    pub alloc: std.mem.Allocator;
    pub map: std.AutoHashMapUnmanaged(u32, u32);

    pub static fn init(alloc: std.mem.Allocator): ToUnicodeCMap {
        return ToUnicodeCMap{
            alloc: alloc,
            map: std.AutoHashMapUnmanaged(u32, u32).empty,
        };
    }

    pub fn deinit(*_) {
        _.map.deinit(_.alloc);
    }

    pub fn lookup(code: u32): u32? {
        return _.map.get(code);
    }

    pub static fn parse(alloc: std.mem.Allocator, cmap_data: string): !ToUnicodeCMap {
        let cm = ToUnicodeCMap.init(alloc);
        errdefer cm.deinit();
        let pos: usize = 0;
        while (pos < cmap_data.len) {
            if (std.mem.startsWith(u8, cmap_data[pos..], "beginbfchar")) {
                pos += 11;
                while (pos < cmap_data.len && !std.mem.startsWith(u8, cmap_data[pos..], "endbfchar")) {
                    const h1 = nextHexAngle(cmap_data, &pos) orelse break;
                    const h2 = nextHexAngle(cmap_data, &pos) orelse break;
                    cm.map.put(alloc, h1, h2)?;
                }
            } else if (std.mem.startsWith(u8, cmap_data[pos..], "beginbfrange")) {
                pos += 12;
                while (pos < cmap_data.len && !std.mem.startsWith(u8, cmap_data[pos..], "endbfrange")) {
                    const lo = nextHexAngle(cmap_data, &pos) orelse break;
                    const hi = nextHexAngle(cmap_data, &pos) orelse break;
                    const dst = nextHexAngle(cmap_data, &pos) orelse break;
                    let code = lo;
                    let target = dst;
                    while (code <= hi) {
                        cm.map.put(alloc, code, target)?;
                        if (code == hi) { break; }
                        code += 1;
                        target += 1;
                    }
                }
            } else {
                pos += 1;
            }
        }
        return cm;
    }
}

fn nextHexAngle(data: string, pos: *usize): u32? {
    while (pos.* < data.len && data[pos.*] != '<') {
        if (std.mem.startsWith(u8, data[pos.*..], "endbf")) { return null; }
        pos.* += 1;
    }
    if (pos.* >= data.len) { return null; }
    pos.* += 1; // skip '<'
    const start = pos.*;
    while (pos.* < data.len && data[pos.*] != '>') {
        pos.* += 1;
    }
    const hex_str = data[start..pos.*];
    if (pos.* < data.len) { pos.* += 1; }
    return std.fmt.parseInt(u32, hex_str, 16) catch return null;
}
