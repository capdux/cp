// PDF 1.5 Object Streams (/ObjStm), Cross-Reference Streams (/XRef), Linearization, and IncrementalDocument
// Ported from crates.io/lopdf@0.48.0 src/{object_stream,linearization,incremental_document,reader}.rs
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { PdfErr, ObjectId, Object, ObjectKind, Dictionary, Stream } from "./object.cp";
import { Xref, XrefEntry, XrefType } from "./xref.cp";
import { PdfParser } from "./parser.cp";
import { writeInlineObject } from "./content.cp";
import { flateDecompress, pngPredictorDecode } from "./filters.cp";
import { Document } from "./document.cp";

pub struct ObjectStreamHeaderEntry {
    pub obj_num: u32;
    pub rel_offset: usize;
}

// Parse a PDF 1.5 Object Stream (/Type /ObjStm) into individual (ObjectId -> Object) entries
pub struct ObjectStream {
    pub alloc: std.mem.Allocator;
    pub objects: std.AutoHashMapUnmanaged(u32, Object);

    pub static fn init(alloc: std.mem.Allocator): ObjectStream {
        return ObjectStream{
            alloc: alloc,
            objects: std.AutoHashMapUnmanaged(u32, Object).empty,
        };
    }

    pub fn deinit(*_) {
        let it = _.objects.valueIterator();
        while (ptr := it.next()) {
            ptr.deinit(_.alloc);
        }
        _.objects.deinit(_.alloc);
    }

    pub static fn fromStream(alloc: std.mem.Allocator, st: *const Stream): !ObjectStream {
        const n_val = st.dict.getInteger("N")?;
        const first_val = st.dict.getInteger("First")?;
        if (n_val < 0 || first_val < 0) {
            return PdfErr.InvalidStream;
        }
        const n = n_val as usize;
        const first = first_val as usize;

        let raw: []const u8 = st.content;
        let decomp: ([]u8)? = null;
        defer {
            if (d := decomp) { unsafe { alloc.free(d); } }
        }
        if (fname := st.dict.getName("Filter") catch null) {
            if (std.mem.eql(u8, fname, "FlateDecode")) {
                const d = flateDecompress(alloc, st.content)?;
                decomp = d;
                raw = d;
            }
        }
        if (first > raw.len) {
            return PdfErr.InvalidStream;
        }

        let entries = unsafe { alloc.alloc(ObjectStreamHeaderEntry, n) }?;
        defer { unsafe { alloc.free(entries); } }

        let hdr_parser = PdfParser.init(alloc, raw[0..first]);
        let i: usize = 0;
        while (i < n) {
            const t_num = hdr_parser.readToken();
            const t_off = hdr_parser.readToken();
            const onum = std.fmt.parseInt(u32, t_num, 10) catch return PdfErr.InvalidStream;
            const roff = std.fmt.parseInt(usize, t_off, 10) catch return PdfErr.InvalidStream;
            entries[i] = ObjectStreamHeaderEntry{ obj_num: onum, rel_offset: roff };
            i += 1;
        }

        let os = ObjectStream.init(alloc);
        errdefer os.deinit();

        i = 0;
        while (i < n) {
            const abs_start = first + entries[i].rel_offset;
            if (abs_start >= raw.len) { return PdfErr.InvalidStream; }
            const abs_end = if (i + 1 < n) (first + entries[i + 1].rel_offset) else raw.len;
            const slice_end = if (abs_end <= raw.len && abs_end > abs_start) abs_end else raw.len;
            let op = PdfParser.init(alloc, raw[abs_start..slice_end]);
            const obj = op.parseObject()?;
            os.objects.put(alloc, entries[i].obj_num, obj)?;
            i += 1;
        }
        return os;
    }

    // Build a PDF /ObjStm Stream from a map of object numbers -> Objects
    pub fn buildStream(alloc: std.mem.Allocator): !Stream {
        let header = OwnedBytes.init(alloc);
        let body = std.ArrayListUnmanaged(u8).empty;
        defer body.deinit(alloc);

        let count: usize = 0;
        let it = _.objects.iterator();
        while (entry := it.next()) {
            const offset = body.items.len;
            let hbuf: [48]u8 = [0; 48];
            const hs = std.fmt.bufPrint(&hbuf, "{d} {d} ", .{ entry.key_ptr.*, offset }) catch return PdfErr.OutOfMemory;
            header.appendSlice(hs)?;
            writeInlineObject(alloc, &body, entry.value_ptr)?;
            body.append(alloc, '\n')?;
            count += 1;
        }

        const first_off = header.items.len;
        let combined = unsafe { alloc.alloc(u8, first_off + body.items.len) }?;
        defer { unsafe { alloc.free(combined); } }
        @memcpy(combined[0..first_off], header.items);
        @memcpy(combined[first_off..], body.items);

        let d = Dictionary.init(alloc);
        errdefer d.deinit();
        d.set("Type", Object.name(alloc, "ObjStm")?)?;
        d.set("N", Object.integer(count as i64))?;
        d.set("First", Object.integer(first_off as i64))?;
        return Stream.init(alloc, d, combined);
    }
}

// Parse big-endian unsigned integer of width `w` bytes (0..8) for PDF 1.5 Cross-Reference Streams
pub fn readBeVarUint(slice: []const u8, w: usize, default_val: u64): u64 {
    if (w == 0) { return default_val; }
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < w && i < slice.len) {
        acc = (acc << 8) | (slice[i] as u64);
        i += 1;
    }
    return acc;
}

// Decode PDF 1.5 Cross-Reference Stream binary payload given /W [w0, w1, w2] and /Index [first, count]
pub fn decodeXrefStreamEntries(
    alloc: std.mem.Allocator,
    raw: []const u8,
    w: [3]usize,
    first_id: u32,
    entry_count: usize,
): !Xref {
    const stride = w[0] + w[1] + w[2];
    if (stride == 0) { return PdfErr.InvalidXref; }
    let xref = Xref.init(alloc, first_id + (entry_count as u32), .CrossReferenceStream);
    errdefer xref.deinit();
    let i: usize = 0;
    while (i < entry_count && (i + 1) * stride <= raw.len) {
        const row = raw[(i * stride)..((i + 1) * stride)];
        const f0 = readBeVarUint(row[0..w[0]], w[0], 1);
        const f1 = readBeVarUint(row[w[0]..(w[0] + w[1])], w[1], 0);
        const f2 = readBeVarUint(row[(w[0] + w[1])..stride], w[2], 0);
        const obj_id = first_id + (i as u32);
        if (f0 == 0) {
            xref.insert(obj_id, XrefEntry{ kind: .Free, offset: f1 as u32, generation: f2 as u16 })?;
        } else if (f0 == 1) {
            xref.insert(obj_id, XrefEntry.normal(f1 as u32, f2 as u16))?;
        } else if (f0 == 2) {
            xref.insert(obj_id, XrefEntry.compressed(f1 as u32, f2 as u16))?;
        }
        i += 1;
    }
    return xref;
}

// PDF Linearization (Fast Web View) dictionary metadata (ISO 32000-1 Annex F)
pub struct LinearizationInfo {
    pub version: f64 = 1.0;
    pub file_length: i64 = 0;
    pub first_page_end: i64 = 0;
    pub page_count: i64 = 0;
    pub first_page_object: i64 = 0;

    pub static fn fromDictionary(dict: *const Dictionary): !LinearizationInfo {
        const lin_obj = dict.get("Linearized") orelse return PdfErr.DictKeyNotFound;
        return LinearizationInfo{
            version: lin_obj.asF64()?,
            file_length: dict.getInteger("L") catch 0,
            first_page_end: dict.getInteger("E") catch 0,
            page_count: dict.getInteger("N") catch 0,
            first_page_object: dict.getInteger("O") catch 0,
        };
    }
}

// Incremental PDF update writer: appends modified objects + incremental xref + /Prev trailer
pub fn appendIncrementalUpdate(
    alloc: std.mem.Allocator,
    original_pdf: []const u8,
    prev_xref_offset: usize,
    updated_ids: []const ObjectId,
    doc: *const Document,
): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, original_pdf)?;
    if (out.items.len > 0 && out.items[out.items.len - 1] != '\n') {
        out.append(alloc, '\n')?;
    }

    let offs = unsafe { alloc.alloc(usize, updated_ids.len) }?;
    defer { unsafe { alloc.free(offs); } }
    let i: usize = 0;
    while (i < updated_ids.len) {
        offs[i] = out.items.len;
        const oid = updated_ids[i];
        let hdr_buf: [48]u8 = [0; 48];
        const hdr = std.fmt.bufPrint(&hdr_buf, "{d} {d} obj\n", .{ oid.num, oid.gen }) catch return PdfErr.OutOfMemory;
        out.appendSlice(alloc, hdr)?;
        if (obj_ptr := doc.getObject(oid)) {
            writeInlineObject(alloc, &out, obj_ptr)?;
        }
        out.appendSlice(alloc, "\nendobj\n")?;
        i += 1;
    }

    const new_xref_off = out.items.len;
    out.appendSlice(alloc, "xref\n")?;
    i = 0;
    while (i < updated_ids.len) {
        let sub_buf: [64]u8 = [0; 64];
        const sub = std.fmt.bufPrint(&sub_buf, "{d} 1\n{d:0>10} {d:0>5} n \n", .{
            updated_ids[i].num, offs[i], updated_ids[i].gen,
        }) catch return PdfErr.OutOfMemory;
        out.appendSlice(alloc, sub)?;
        i += 1;
    }

    out.appendSlice(alloc, "trailer\n")?;
    let tr = doc.trailer.clone(alloc)?;
    defer tr.deinit();
    tr.set("Size", Object.integer((doc.max_id + 1) as i64))?;
    tr.set("Prev", Object.integer(prev_xref_offset as i64))?;
    let tr_obj = Object.dictionary(tr);
    writeInlineObject(alloc, &out, &tr_obj)?;
    tr_obj.dict_val = null;

    let tail_buf: [64]u8 = [0; 64];
    const tail = std.fmt.bufPrint(&tail_buf, "\nstartxref\n{d}\n%%EOF\n", .{new_xref_off}) catch return PdfErr.OutOfMemory;
    out.appendSlice(alloc, tail)?;
    return out.toOwnedSlice(alloc);
}
