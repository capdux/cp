const std = @import("std");
import { Blob, blobFromBytes } from "./blob.cp";

pub enum BodyKind {
    none,
    text,
    bytes,
    blob,
    url_search_params,
}

pub struct BodyOptions {
    size: usize = 0,
    timeout: u64 = 0,
    contentType: string? = null,
}

pub struct Body {
    kind: BodyKind = BodyKind.none,
    data: string = "",
    owned: bool = false,
    contentType: string? = null,
    bodyUsed: bool = false,
    sizeLimit: usize = 0,
    timeoutMs: u64 = 0,
}

pub fn extractContentType(kind: BodyKind, explicitType: string?): string? {
    if (ct := explicitType) {
        if (ct.len > 0) return ct;
    }
    return switch (kind) {
        BodyKind.none => null,
        BodyKind.text => "text/plain;charset=UTF-8",
        BodyKind.bytes => null,
        BodyKind.blob => null,
        BodyKind.url_search_params => "application/x-www-form-urlencoded;charset=UTF-8",
    };
}

pub fn bodyEmpty(opts: BodyOptions): Body {
    return Body {
        kind: BodyKind.none,
        data: "",
        owned: false,
        contentType: opts.contentType,
        bodyUsed: false,
        sizeLimit: opts.size,
        timeoutMs: opts.timeout,
    };
}

pub fn bodyFromText(allocator: std.mem.Allocator, text: string, opts: BodyOptions): !Body {
    const dup = try unsafe { allocator.dupe(u8, text) };
    return Body {
        kind: BodyKind.text,
        data: dup,
        owned: true,
        contentType: opts.contentType orelse "text/plain;charset=UTF-8",
        bodyUsed: false,
        sizeLimit: opts.size,
        timeoutMs: opts.timeout,
    };
}

pub fn bodyFromBytes(allocator: std.mem.Allocator, bytes: string, opts: BodyOptions): !Body {
    const dup = try unsafe { allocator.dupe(u8, bytes) };
    return Body {
        kind: BodyKind.bytes,
        data: dup,
        owned: true,
        contentType: opts.contentType,
        bodyUsed: false,
        sizeLimit: opts.size,
        timeoutMs: opts.timeout,
    };
}

pub fn bodyFromBlob(allocator: std.mem.Allocator, b: *const Blob, opts: BodyOptions): !Body {
    const dup = try unsafe { allocator.dupe(u8, b.bytes) };
    const ct: string? = if (b.contentType.len > 0) b.contentType else opts.contentType;
    return Body {
        kind: BodyKind.blob,
        data: dup,
        owned: true,
        contentType: ct,
        bodyUsed: false,
        sizeLimit: opts.size,
        timeoutMs: opts.timeout,
    };
}

pub fn bodyDeinit(b: *Body, allocator: std.mem.Allocator) {
    if (b.owned) {
        unsafe { allocator.free(b.data); }
        b.data = "";
        b.owned = false;
    }
}

pub fn bodyGetTotalBytes(b: *const Body): usize? {
    if (b.kind == BodyKind.none) return 0;
    return b.data.len;
}

pub fn bodyClone(allocator: std.mem.Allocator, b: *const Body): !Body {
    if (b.bodyUsed) return error.BodyAlreadyUsed;
    if (!b.owned || b.kind == BodyKind.none) {
        return Body {
            kind: b.kind,
            data: "",
            owned: false,
            contentType: b.contentType,
            bodyUsed: false,
            sizeLimit: b.sizeLimit,
            timeoutMs: b.timeoutMs,
        };
    }
    const dup = try unsafe { allocator.dupe(u8, b.data) };
    return Body {
        kind: b.kind,
        data: dup,
        owned: true,
        contentType: b.contentType,
        bodyUsed: false,
        sizeLimit: b.sizeLimit,
        timeoutMs: b.timeoutMs,
    };
}

pub fn consumeBody(allocator: std.mem.Allocator, b: *Body): ![]u8 {
    if (b.bodyUsed) return error.BodyAlreadyUsed;
    b.bodyUsed = true;
    if (b.sizeLimit > 0 && b.data.len > b.sizeLimit) {
        return error.MaxSizeExceeded;
    }
    return try unsafe { allocator.dupe(u8, b.data) };
}

pub fn bodyBuffer(allocator: std.mem.Allocator, b: *Body): ![]u8 {
    return consumeBody(allocator, b);
}

pub fn bodyArrayBuffer(allocator: std.mem.Allocator, b: *Body): ![]u8 {
    return consumeBody(allocator, b);
}

pub fn bodyText(allocator: std.mem.Allocator, b: *Body): !string {
    return consumeBody(allocator, b);
}

pub fn bodyBlob(allocator: std.mem.Allocator, b: *Body, headerContentType: string?): !Blob {
    const raw = try consumeBody(allocator, b);
    defer { unsafe { allocator.free(raw); } }
    const ct = headerContentType orelse (b.contentType orelse "");
    return blobFromBytes(allocator, raw, ct);
}

pub fn bodyJson(allocator: std.mem.Allocator, b: *Body): !std.json.Parsed(std.json.Value) {
    const raw = try consumeBody(allocator, b);
    defer { unsafe { allocator.free(raw); } }
    return std.json.parseFromSlice(std.json.Value, allocator, raw, .{ .allocate = .alloc_always });
}
