// Source: npm/minimalistic-crypto-utils@1.0.1 (https://github.com/indutny/minimalistic-crypto-utils, MIT) | Upstream LOC: 58 -> CP LOC: 59 (101.7%)
const std = @import("std");
import { isAlnum, hexVal, strEq } from "cap:ascii";
import { Hex } from "cap:encoding";

pub fn toArrayBytes(alloc: std.mem.Allocator, msg: []const u8): ![]u8 {
    return alloc.dupe(u8, msg);
}

pub fn toArray(alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): ![]u8 {
    if (msg.len == 0) return alloc.alloc(u8, 0);
    let res: std.ArrayListUnmanaged(u8) = .empty;
    errdefer res.deinit(alloc);
    if (enc != null && strEq(enc.?, "hex")) {
        let clean: std.ArrayListUnmanaged(u8) = .empty;
        defer clean.deinit(alloc);
        for (c of msg) {
            if (isAlnum(c)) try clean.append(alloc, c);
        }
        if ((clean.items.len & 1) != 0) try clean.insert(alloc, 0, '0');
        let i: usize = 0;
        while (i < clean.items.len) : (i += 2) {
            const hi = hexVal(clean.items[i]) ?? 0;
            const lo = hexVal(clean.items[i + 1]) ?? 0;
            try res.append(alloc, (hi << 4) | lo);
        }
    } else {
        const view = std.unicode.Utf8View.initUnchecked(msg);
        let it = view.iterator();
        while (cp := it.nextCodepoint()) {
            const hi: u8 = @intCast((cp >> 8) & 0xFF);
            const lo: u8 = @intCast(cp & 0xFF);
            if (hi != 0) try res.append(alloc, hi);
            try res.append(alloc, lo);
        }
    }
    return res.toOwnedSlice(alloc);
}

pub fn zero2(alloc: std.mem.Allocator, word: []const u8): ![]u8 {
    if (word.len == 1) {
        let out = try alloc.alloc(u8, 2);
        out[0] = '0';
        out[1] = word[0];
        return out;
    }
    return alloc.dupe(u8, word);
}

pub fn toHex(alloc: std.mem.Allocator, msg: []const u8): ![]u8 {
    return Hex.encodeAlloc(alloc, msg);
}

pub fn encode(alloc: std.mem.Allocator, arr: []const u8, enc: ([]const u8)?): ![]u8 {
    if (enc != null && strEq(enc.?, "hex")) {
        return toHex(alloc, arr);
    }
    return alloc.dupe(u8, arr);
}
