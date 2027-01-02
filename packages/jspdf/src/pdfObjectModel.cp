// Pure CP PDF Object Model (PdfDict, PdfArray, PdfIndirectRef, PdfStream) and PDF binary structure validator/inspector.
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { JsPdfError } from "./types.cp";
import { pdfEscape, bytesToHex } from "./utils.cp";

/// PDF indirect object reference (`N G R`).
pub struct PdfIndirectRef {
    obj_num: u32,
    gen_num: u16 = 0,

    pub fn format(alloc: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(alloc, "{d} {d} R", .{ _.obj_num, _.gen_num });
    }
}

/// Key-value entry inside a `PdfDictBuilder`.
pub struct PdfDictEntry {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
    }
}

/// Structured builder for PDF dictionaries (`<< /Key Value ... >>`).
pub struct PdfDictBuilder {
    entries: ManagedVec<PdfDictEntry>? = null,

    pub static fn init(): PdfDictBuilder {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entries != null) {
            let i: usize = 0;
            while (i < _.entries.?.items.len) {
                _.entries.?.items[i].deinit(alloc);
                i += 1;
            }
            _.entries.?.deinit();
            _.entries = null;
        }
    }

    pub fn putRaw(*_, alloc: std.mem.Allocator, key: []const u8, raw_val: []const u8): !void {
        const k_copy = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k_copy); } }
        const v_copy = try unsafe { alloc.dupe(u8, raw_val) };
        errdefer { unsafe { alloc.free(v_copy); } }
        if (_.entries == null) {
            _.entries = ManagedVec<PdfDictEntry>.init(alloc);
        }
        try _.entries.?.push(.{ .key = k_copy, .value = v_copy });
    }

    pub fn putName(*_, alloc: std.mem.Allocator, key: []const u8, name: []const u8): !void {
        const val = try std.fmt.allocPrint(alloc, "/{s}", .{name});
        defer { unsafe { alloc.free(val); } }
        try _.putRaw(alloc, key, val);
    }

    pub fn putString(*_, alloc: std.mem.Allocator, key: []const u8, text: []const u8): !void {
        const esc = try pdfEscape(alloc, text);
        defer { unsafe { alloc.free(esc); } }
        const val = try std.fmt.allocPrint(alloc, "({s})", .{esc});
        defer { unsafe { alloc.free(val); } }
        try _.putRaw(alloc, key, val);
    }

    pub fn putHexString(*_, alloc: std.mem.Allocator, key: []const u8, bytes: []const u8): !void {
        const hex = try bytesToHex(alloc, bytes);
        defer { unsafe { alloc.free(hex); } }
        const val = try std.fmt.allocPrint(alloc, "<{s}>", .{hex});
        defer { unsafe { alloc.free(val); } }
        try _.putRaw(alloc, key, val);
    }

    pub fn putInt(*_, alloc: std.mem.Allocator, key: []const u8, num: i64): !void {
        const val = try std.fmt.allocPrint(alloc, "{d}", .{num});
        defer { unsafe { alloc.free(val); } }
        try _.putRaw(alloc, key, val);
    }

    pub fn putFloat(*_, alloc: std.mem.Allocator, key: []const u8, num: f64): !void {
        const val = try std.fmt.allocPrint(alloc, "{d:.3}", .{num});
        defer { unsafe { alloc.free(val); } }
        try _.putRaw(alloc, key, val);
    }

    pub fn putBool(*_, alloc: std.mem.Allocator, key: []const u8, b: bool): !void {
        try _.putRaw(alloc, key, if (b) "true" else "false");
    }

    pub fn putRef(*_, alloc: std.mem.Allocator, key: []const u8, iref: PdfIndirectRef): !void {
        const val = try iref.format(alloc);
        defer { unsafe { alloc.free(val); } }
        try _.putRaw(alloc, key, val);
    }

    pub fn serialize(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("<<");
        if (_.entries != null) {
            for (e of _.entries.?.items) {
                try out.appendSlice(" /");
                try out.appendSlice(e.key);
                try out.appendByte(' ');
                try out.appendSlice(e.value);
            }
        }
        try out.appendSlice(" >>");
        return out.toOwnedSlice();
    }
}

/// Structured builder for PDF arrays (`[ v1 v2 ... ]`).
pub struct PdfArrayBuilder {
    items: ManagedVec<[]u8>? = null,

    pub static fn init(): PdfArrayBuilder {
        return .{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.items != null) {
            for (s of _.items.?.items) unsafe { alloc.free(s); }
            _.items.?.deinit();
            _.items = null;
        }
    }

    pub fn pushRaw(*_, alloc: std.mem.Allocator, raw: []const u8): !void {
        if (_.items == null) {
            _.items = ManagedVec<[]u8>.init(alloc);
        }
        try _.items.?.push(try unsafe { alloc.dupe(u8, raw) });
    }

    pub fn pushFloat(*_, alloc: std.mem.Allocator, num: f64): !void {
        if (_.items == null) {
            _.items = ManagedVec<[]u8>.init(alloc);
        }
        try _.items.?.push(try std.fmt.allocPrint(alloc, "{d:.3}", .{num}));
    }

    pub fn pushInt(*_, alloc: std.mem.Allocator, num: i64): !void {
        if (_.items == null) {
            _.items = ManagedVec<[]u8>.init(alloc);
        }
        try _.items.?.push(try std.fmt.allocPrint(alloc, "{d}", .{num}));
    }

    pub fn pushRef(*_, alloc: std.mem.Allocator, iref: PdfIndirectRef): !void {
        if (_.items == null) {
            _.items = ManagedVec<[]u8>.init(alloc);
        }
        try _.items.?.push(try iref.format(alloc));
    }

    pub fn serialize(alloc: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(alloc);
        try out.appendByte('[');
        if (_.items != null) {
            let i: usize = 0;
            while (i < _.items.?.items.len) {
                if (i > 0) try out.appendByte(' ');
                try out.appendSlice(_.items.?.items[i]);
                i += 1;
            }
        }
        try out.appendByte(']');
        return out.toOwnedSlice();
    }
}

/// Structural validation summary returned by `validatePdfStructure`.
pub struct PdfValidationReport {
    is_valid: bool = false,
    version_major: u8 = 0,
    version_minor: u8 = 0,
    object_count: usize = 0,
    page_count: usize = 0,
    has_xref: bool = false,
    has_trailer: bool = false,
    has_eof: bool = false,
    has_catalog: bool = false,
    has_encrypt: bool = false,
    has_acroform: bool = false,
    has_outlines: bool = false,
    xref_offset: usize = 0,
}

/// Inspect and validate a generated PDF binary buffer (checks header, indirect objects, xref offset, trailer, %%EOF).
pub fn validatePdfStructure(pdf_bytes: []const u8): PdfValidationReport {
    let rep = PdfValidationReport{};
    if (pdf_bytes.len < 20) return rep;
    if (!std.mem.startsWith(u8, pdf_bytes, "%PDF-")) return rep;

    if (pdf_bytes.len >= 8 and pdf_bytes[5] >= '0' and pdf_bytes[5] <= '9' and
        pdf_bytes[6] == '.' and pdf_bytes[7] >= '0' and pdf_bytes[7] <= '9')
    {
        rep.version_major = pdf_bytes[5] - '0';
        rep.version_minor = pdf_bytes[7] - '0';
    }

    rep.has_eof = std.mem.lastIndexOf(u8, pdf_bytes, "%%EOF") != null;
    rep.has_trailer = std.mem.lastIndexOf(u8, pdf_bytes, "trailer") != null;
    rep.has_catalog = std.mem.indexOf(u8, pdf_bytes, "/Type /Catalog") != null;
    rep.has_encrypt = std.mem.indexOf(u8, pdf_bytes, "/Encrypt ") != null;
    rep.has_acroform = std.mem.indexOf(u8, pdf_bytes, "/AcroForm ") != null;
    rep.has_outlines = std.mem.indexOf(u8, pdf_bytes, "/Outlines ") != null;

    if (sx := std.mem.lastIndexOf(u8, pdf_bytes, "startxref")) {
        const after = std.mem.trim(u8, pdf_bytes[sx + 9 ..], " \t\r\n");
        let end: usize = 0;
        while (end < after.len and after[end] >= '0' and after[end] <= '9') {
            end += 1;
        }
        if (end > 0) {
            const off = std.fmt.parseInt(usize, after[0..end], 10) catch 0;
            rep.xref_offset = off;
            if (off + 4 <= pdf_bytes.len and std.mem.eql(u8, pdf_bytes[off .. off + 4], "xref")) {
                rep.has_xref = true;
            }
        }
    }

    // Count indirect objects (" 0 obj") and Page objects ("/Type /Page ")
    let pos: usize = 0;
    while (pos < pdf_bytes.len) {
        if (found := std.mem.indexOfPos(u8, pdf_bytes, pos, " 0 obj")) {
            rep.object_count += 1;
            pos = found + 6;
        } else {
            break;
        }
    }
    pos = 0;
    while (pos < pdf_bytes.len) {
        if (found := std.mem.indexOfPos(u8, pdf_bytes, pos, "/Type /Page ")) {
            rep.page_count += 1;
            pos = found + 12;
        } else {
            break;
        }
    }

    rep.is_valid = rep.version_major == 1 and
        rep.has_xref and
        rep.has_trailer and
        rep.has_eof and
        rep.has_catalog and
        rep.object_count > 0;
    return rep;
}
