// Source: crates.io/esaxx-rs@0.1.10 (https://github.com/Narsil/esaxx-rs, Apache-2.0) | Upstream LOC: 726 -> CP LOC: 831 (114.5%)
//
// Pure-CP port of sentencepiece's esaxx enhanced suffix array algorithm (`esaxx-rs`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { decodeCodepoint, encodeCodepoint } from "cap:utf8";

export {
    MAX_UCS4_ALPHABET,
    SuffixError,
    StringT,
    StringTMut,
    SArray,
    Bucket,
    SuffixItem,
    SuffixNode,
    validateAlphabet,
    minimalAlphabetSize,
} from "./types.cp";

export {
    hasHighBit,
    getCounts,
    getBuckets,
    induceSa,
    computeBwt,
    saisxx,
    saisxxBwt,
} from "./sais.cp";

export {
    computeLcpArray,
    suffixTree,
    esaxxRs,
} from "./esa.cp";

pub fn decodeUtf8Codepoints(allocator: std.mem.Allocator, input: []const u8): ![]u32 {
    let out: std.ArrayListUnmanaged(u32) = .empty;
    errdefer out.deinit(allocator);

    let offset: usize = 0;
    while (offset < input.len) {
        const decoded = decodeCodepoint(input, offset);
        if (decoded.len == 0) break;
        out.append(allocator, decoded.codepoint) catch return error.OutOfMemory;
        offset += decoded.len;
    }

    return out.toOwnedSlice(allocator) catch return error.OutOfMemory;
}

pub fn encodeUtf8Codepoints(allocator: std.mem.Allocator, chars: []const u32): ![]u8 {
    let out = OwnedBytes.init(allocator);

    let buf: [4]u8 = undefined;
    for (cp of chars) {
        const n = encodeCodepoint(cp, buf[0..]);
        if (n > 0) {
            out.appendSlice(buf[0..n]) catch return error.OutOfMemory;
        }
    }

    return out.toOwnedSlice() catch return error.OutOfMemory;
}

pub struct Suffix {
    allocator: std.mem.Allocator,
    pub chars: []u32,
    pub sa: []usize,
    pub l: []usize,
    pub r: []usize,
    pub d: []usize,
    pub node_num: usize,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.chars); }
        unsafe { _.allocator.free(_.sa); }
        unsafe { _.allocator.free(_.l); }
        unsafe { _.allocator.free(_.r); }
        unsafe { _.allocator.free(_.d); }
        _.chars = &.{};
        _.sa = &.{};
        _.l = &.{};
        _.r = &.{};
        _.d = &.{};
        _.node_num = 0;
    }

    pub fn len(): usize {
        return _.node_num;
    }

    pub fn isEmpty(): bool {
        return _.node_num == 0;
    }

    pub fn getNode(index: usize): SuffixNode? {
        if (index >= _.node_num) return null;
        return SuffixNode{ left: _.l[index], right: _.r[index], depth: _.d[index] };
    }

    pub fn getItem(index: usize): SuffixItem? {
        if (index >= _.node_num) return null;
        const left_idx: usize = _.l[index];
        const offset: usize = _.sa[left_idx];
        const sub_len: usize = _.d[index];
        const freq: u32 = u32(_.r[index] - _.l[index]);
        return SuffixItem{
            chars: _.chars[offset..offset + sub_len],
            offset: offset,
            len: sub_len,
            freq: freq,
        };
    }

    pub fn iter(): SuffixIterator {
        return SuffixIterator{
            i: 0,
            chars: _.chars,
            sa: _.sa,
            l: _.l,
            r: _.r,
            d: _.d,
            node_num: _.node_num,
        };
    }
}

pub struct SuffixIterator {
    i: usize,
    chars: []const u32,
    sa: []const usize,
    l: []const usize,
    r: []const usize,
    d: []const usize,
    node_num: usize,

    pub fn next(*_): SuffixItem? {
        const index: usize = _.i;
        if (index >= _.node_num) return null;
        const left_idx: usize = _.l[index];
        const offset: usize = _.sa[left_idx];
        const sub_len: usize = _.d[index];
        const freq: u32 = u32(_.r[index] - _.l[index]);
        _.i += 1;
        return SuffixItem{
            chars: _.chars[offset..offset + sub_len],
            offset: offset,
            len: sub_len,
            freq: freq,
        };
    }

    pub fn remaining(): usize {
        if (_.i >= _.node_num) return 0;
        return _.node_num - _.i;
    }

    pub fn reset(*_) {
        _.i = 0;
    }
}

pub fn suffixFromCodepoints(allocator: std.mem.Allocator, input_chars: []const u32): !Suffix {
    const n: usize = input_chars.len;
    let chars = unsafe { allocator.alloc(u32, n) } catch return error.OutOfMemory;
    errdefer { unsafe { allocator.free(chars); } }
    for (i of 0..n) {
        chars[i] = input_chars[i];
    }

    let sa = unsafe { allocator.alloc(usize, n) } catch return error.OutOfMemory;
    errdefer { unsafe { allocator.free(sa); } }
    let l = unsafe { allocator.alloc(usize, n) } catch return error.OutOfMemory;
    errdefer { unsafe { allocator.free(l); } }
    let r = unsafe { allocator.alloc(usize, n) } catch return error.OutOfMemory;
    errdefer { unsafe { allocator.free(r); } }
    let d = unsafe { allocator.alloc(usize, n) } catch return error.OutOfMemory;
    errdefer { unsafe { allocator.free(d); } }

    for (i of 0..n) {
        sa[i] = 0;
        l[i] = 0;
        r[i] = 0;
        d[i] = 0;
    }

    const min_k: usize = minimalAlphabetSize(chars);
    const alphabet_size: usize = if (min_k > 256) min_k else 256;
    const node_num: usize = try esaxxRs(allocator, chars, sa, l, r, d, alphabet_size);

    return Suffix{
        allocator: allocator,
        chars: chars,
        sa: sa,
        l: l,
        r: r,
        d: d,
        node_num: node_num,
    };
}

pub fn suffixRs(allocator: std.mem.Allocator, text: []const u8): !Suffix {
    const chars = try decodeUtf8Codepoints(allocator, text);
    defer { unsafe { allocator.free(chars); } }
    return try suffixFromCodepoints(allocator, chars);
}

pub fn suffix(allocator: std.mem.Allocator, text: []const u8): !Suffix {
    return try suffixRs(allocator, text);
}
