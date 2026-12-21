// Source: npm/sparse-bitfield@3.0.3 (https://github.com/mafintosh/sparse-bitfield, MIT) | Upstream LOC: 95 -> CP LOC: 112 (117.9%)
const std = @import("std");

pub const BitfieldError = error { InvalidPageSize, OutOfMemory };

pub struct Options {
    pub page_offset: usize = 0,
    pub page_size: usize = 1024,
    pub track_updates: bool = false,
    pub buffer: ([]const u8)? = null,
}

pub struct Page {
    pub offset: usize,
    pub buffer: []u8,
    pub updated: bool = false,
}

pub struct Bitfield {
    pub allocator: std.mem.Allocator,
    pub page_offset: usize,
    pub page_size: usize,
    pub page_mask: usize,
    pub page_count: usize,
    pub byte_length: usize,
    pub length: usize,
    pub track_updates: bool,
    pub pages: std.AutoHashMap(usize, Page),

    pub static fn init(allocator: std.mem.Allocator, opts: Options): BitfieldError!Bitfield {
        if (!powerOfTwo(opts.page_size)) return error.InvalidPageSize;
        let bf = Bitfield {
            allocator: allocator, page_offset: opts.page_offset, page_size: opts.page_size,
            page_mask: opts.page_size - 1, page_count: 0, byte_length: 0, length: 0,
            track_updates: opts.track_updates, pages: std.AutoHashMap(usize, Page).init(allocator),
        };
        errdefer bf.deinit();
        if (buf := opts.buffer) {
            let i: usize = 0;
            while (i < buf.len) {
                const end = @min(i + bf.page_size, buf.len);
                const page = try bf.getOrCreatePage(i / bf.page_size);
                @memcpy(page.buffer[bf.page_offset .. bf.page_offset + (end - i)], buf[i..end]);
                i += bf.page_size;
            }
            bf.byte_length = buf.len;
            bf.length = 8 * bf.byte_length;
        }
        return bf;
    }

    pub fn deinit(*_) {
        let it = _.pages.valueIterator();
        while (page := it.next()) unsafe { _.allocator.free(page.buffer); }
        _.pages.deinit();
    }

    fn getOrCreatePage(*_, index: usize): BitfieldError!*Page {
        const gop = try _.pages.getOrPut(index);
        if (!gop.found_existing) {
            const mem = try unsafe { _.allocator.alloc(u8, _.page_offset + _.page_size) };
            @memset(mem, 0);
            gop.value_ptr.* = Page { offset: index * _.page_size, buffer: mem, updated: false };
            if (index + 1 > _.page_count) _.page_count = index + 1;
        }
        return gop.value_ptr;
    }

    pub fn get(i: usize): bool {
        const o: u3 = @intCast(i & 7);
        return (_.getByte(i >> 3) & (@as(u8, 128) >> o)) != 0;
    }

    pub fn getByte(i: usize): u8 {
        const o = i & _.page_mask;
        if (page := _.pages.get((i - o) / _.page_size)) return page.buffer[o + _.page_offset];
        return 0;
    }

    pub fn set(*_, i: usize, v: bool): !bool {
        const o: u3 = @intCast(i & 7);
        const j = i >> 3;
        const b = _.getByte(j);
        const mask = @as(u8, 128) >> o;
        return try _.setByte(j, if (v) (b | mask) else (b & ~mask));
    }

    pub fn setByte(*_, i: usize, b: u8): !bool {
        const o = i & _.page_mask;
        let page = try _.getOrCreatePage((i - o) / _.page_size);
        const idx = o + _.page_offset;
        if (page.buffer[idx] == b) return false;
        page.buffer[idx] = b;
        if (i >= _.byte_length) { _.byte_length = i + 1; _.length = _.byte_length * 8; }
        if (_.track_updates) page.updated = true;
        return true;
    }

    pub fn toBuffer(allocator: std.mem.Allocator): ![]u8 {
        let all = try unsafe { allocator.alloc(u8, _.page_count * _.page_size) };
        @memset(all, 0);
        for (i of 0.._.page_count) {
            if (page := _.pages.get(i)) {
                const dst = i * _.page_size;
                @memcpy(all[dst .. dst + _.page_size], page.buffer[_.page_offset .. _.page_offset + _.page_size]);
            }
        }
        return all;
    }
}

fn powerOfTwo(x: usize): bool { return x > 0 && (x & (x - 1)) == 0; }
