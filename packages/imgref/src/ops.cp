// imgref/src/ops.cp — Pixel/row indexing, PartialEq/Eq, and deterministic hashing.
import { ImgRef, ImgRefMut, ImgVec, MAX_DIMENSION } from "./img.cp";

pub fn indexFail(row_idx: usize): noreturn { * = row_idx; @panic("row is out of range"); }

pub fn indexPixel(comptime T: type, img: ImgRef<T>, x: usize, y: usize): T {
    const s = img.stride();
    if (x >= s) @panic("x coordinate exceeds stride");
    return img.buf()[y * s + x];
}

pub fn indexPixelU32(comptime T: type, img: ImgRef<T>, x: u32, y: u32): T {
    if (img.stride() > MAX_DIMENSION) @panic("stride exceeds u32 range");
    return indexPixel(T, img, @as(usize, @intCast(x)), @as(usize, @intCast(y)));
}

pub fn indexPixelMut(comptime T: type, img: *ImgRefMut<T>, x: usize, y: usize): *T {
    const s = img.stride();
    if (x >= s) @panic("x coordinate exceeds stride");
    return &img.bufMut()[y * s + x];
}

pub fn indexPixelU32Mut(comptime T: type, img: *ImgRefMut<T>, x: u32, y: u32): *T {
    if (img.stride() > MAX_DIMENSION) @panic("stride exceeds u32 range");
    return indexPixelMut(T, img, @as(usize, @intCast(x)), @as(usize, @intCast(y)));
}

pub fn indexRow(comptime T: type, img: ImgRef<T>, row_idx: usize): []const T {
    const start = row_idx * img.stride();
    const w = img.width();
    const data = img.buf();
    if (start + w > data.len) indexFail(row_idx);
    return data[start .. start + w];
}

pub fn indexRowMut(comptime T: type, img: *ImgRefMut<T>, row_idx: usize): []T {
    const start = row_idx * img.stride();
    const w = img.width();
    let data = img.bufMut();
    if (start + w > data.len) indexFail(row_idx);
    return data[start .. start + w];
}

pub fn getPixelChecked(comptime T: type, img: ImgRef<T>, x: usize, y: usize): T? {
    if (x >= img.width() || y >= img.height()) return null;
    const idx = y * img.stride() + x;
    return if (idx < img.buf().len) img.buf()[idx] else null;
}

pub fn getRowChecked(comptime T: type, img: ImgRef<T>, row_idx: usize): ([]const T)? {
    if (row_idx >= img.height()) return null;
    const start = row_idx * img.stride();
    const w = img.width();
    return if (start + w <= img.buf().len) img.buf()[start .. start + w] else null;
}

pub fn imgRefEql(comptime T: type, a: ImgRef<T>, b: ImgRef<T>): bool {
    if (a.inner_width != b.inner_width || a.inner_height != b.inner_height) return false;
    let rows_a = a.rows();
    let rows_b = b.rows();
    while (ra := rows_a.next()) {
        const rb = rows_b.next() orelse return false;
        if (ra.len != rb.len) return false;
        let i: usize = 0;
        while (i < ra.len) {
            if (!std.meta.eql(ra[i], rb[i])) return false;
            i += 1;
        }
    }
    return rows_b.next() == null;
}

pub fn imgRefMutEql(comptime T: type, a: ImgRefMut<T>, b: ImgRefMut<T>): bool { return imgRefEql(T, a.asRef(), b.asRef()); }
pub fn imgVecEql(comptime T: type, a: ImgVec<T>, b: ImgVec<T>): bool { return imgRefEql(T, a.asRef(), b.asRef()); }
pub fn imgVecEqlRef(comptime T: type, a: ImgVec<T>, b: ImgRef<T>): bool { return imgRefEql(T, a.asRef(), b); }
pub fn imgRefEqlVec(comptime T: type, a: ImgRef<T>, b: ImgVec<T>): bool { return imgRefEql(T, a, b.asRef()); }
pub fn imgRefMutEqlRef(comptime T: type, a: ImgRefMut<T>, b: ImgRef<T>): bool { return imgRefEql(T, a.asRef(), b); }
pub fn imgRefEqlMut(comptime T: type, a: ImgRef<T>, b: ImgRefMut<T>): bool { return imgRefEql(T, a, b.asRef()); }

pub struct ImgHasher {
    pub state: u64,
    pub static fn new(): ImgHasher { return ImgHasher { state: 0xcbf29ce484222325 }; }
    pub fn write(*_, bytes: []const u8) {
        for (b of bytes) { _.state ^= @as(u64, b); _.state = _.state *% 0x100000001b3; }
    }
    pub fn writeU32(*_, val: u32) {
        const b: [4]u8 = [ @truncate(val), @truncate(val >> 8), @truncate(val >> 16), @truncate(val >> 24) ];
        _.write(&b);
    }
    pub fn finish(): u64 { return _.state; }
}

pub fn imgRefHash(comptime T: type, img: ImgRef<T>): u64 {
    let hasher = ImgHasher.new();
    hasher.writeU32(img.inner_width);
    hasher.writeU32(img.inner_height);
    let it = img.rows();
    while (r := it.next()) hasher.write(std.mem.sliceAsBytes(r));
    return hasher.finish();
}
pub fn imgRefMutHash(comptime T: type, img: ImgRefMut<T>): u64 { return imgRefHash(T, img.asRef()); }
pub fn imgVecHash(comptime T: type, img: ImgVec<T>): u64 { return imgRefHash(T, img.asRef()); }
