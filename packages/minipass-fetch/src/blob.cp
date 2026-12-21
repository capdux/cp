const std = @import("std");

pub struct BlobOptions {
    contentType: string = "",
}

pub struct Blob {
    bytes: []u8,
    contentType: string,
    ownedType: bool = false,
}

fn isValidBlobTypeChar(ch: u8): bool {
    return ch >= 0x20 && ch <= 0x7e;
}

fn normalizeBlobType(allocator: std.mem.Allocator, raw: string): !string {
    if (raw.len == 0) return try unsafe { allocator.alloc(u8, 0) };
    for (ch of raw) {
        if (!isValidBlobTypeChar(ch)) {
            return try unsafe { allocator.alloc(u8, 0) };
        }
    }
    let out = try unsafe { allocator.alloc(u8, raw.len) };
    let i: usize = 0;
    while (i < raw.len) {
        const ch = raw[i];
        out[i] = if (ch >= 'A' && ch <= 'Z') ch + 32 else ch;
        i += 1;
    }
    return out;
}

pub fn blobFromParts(allocator: std.mem.Allocator, parts: []const string, opts: BlobOptions): !Blob {
    let totalLen: usize = 0;
    for (p of parts) {
        totalLen += p.len;
    }
    let buf = try unsafe { allocator.alloc(u8, totalLen) };
    errdefer { unsafe { allocator.free(buf); } }
    let pos: usize = 0;
    for (p of parts) {
        @memcpy(buf[pos .. pos + p.len], p);
        pos += p.len;
    }
    const normType = try normalizeBlobType(allocator, opts.contentType);
    return Blob {
        bytes: buf,
        contentType: normType,
        ownedType: true,
    };
}

pub fn blobFromBytes(allocator: std.mem.Allocator, data: string, contentType: string): !Blob {
    const parts: [1]string = [data];
    return blobFromParts(allocator, parts[0..], BlobOptions { contentType: contentType });
}

pub fn blobDeinit(b: *Blob, allocator: std.mem.Allocator) {
    unsafe { allocator.free(b.bytes); }
    if (b.ownedType) {
        unsafe { allocator.free(b.contentType); }
    }
}

pub fn blobSize(b: *const Blob): usize {
    return b.bytes.len;
}

pub fn blobType(b: *const Blob): string {
    return b.contentType;
}

pub fn blobSlice(allocator: std.mem.Allocator, b: *const Blob, startOpt: i64?, endOpt: i64?, contentType: string?): !Blob {
    const size = b.bytes.len as i64;
    let relStart: i64 = 0;
    if (s := startOpt) {
        relStart = if (s < 0) @max(size + s, @as(i64, 0)) else @min(s, size);
    }
    let relEnd: i64 = size;
    if (e := endOpt) {
        relEnd = if (e < 0) @max(size + e, @as(i64, 0)) else @min(e, size);
    }
    const span: usize = if (relEnd > relStart) (relEnd - relStart) as usize else 0;
    const startIdx = relStart as usize;
    const sliceBytes = b.bytes[startIdx .. startIdx + span];
    const nextType = contentType orelse "";
    return blobFromBytes(allocator, sliceBytes, nextType);
}

pub fn blobText(allocator: std.mem.Allocator, b: *const Blob): !string {
    return try unsafe { allocator.dupe(u8, b.bytes) };
}

pub fn blobArrayBuffer(allocator: std.mem.Allocator, b: *const Blob): ![]u8 {
    return try unsafe { allocator.dupe(u8, b.bytes) };
}
