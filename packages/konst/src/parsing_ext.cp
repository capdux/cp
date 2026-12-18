// konst/src/parsing_ext.cp — Extended Parser helpers: delimited list parsers, key-value parsing, bookmarks, and float/string slice ops.
// Ported from crates.io/konst@0.4.3 (`src/parsing/parser_method_macro.rs`, `src/parsing/parsing_polymorphism_macros.rs`).

import { CpVec } from "cap:col";
import { Ordering, eqBytes, cmpBytes } from "./ordering.cp";
import { ParseError, ParseErrorKind, ParseDirection, ParseResult } from "./primitive_parse.cp";
import { Parser } from "./parsing.cp";

pub struct ParserBookmark {
    saved_str: []const u8 = "";
    saved_offset: usize = 0;
    saved_dir: ParseDirection = ParseDirection.FromStart;

    pub static fn capture(p: Parser): ParserBookmark {
        return ParserBookmark{
            saved_str: p.str_data,
            saved_offset: p.start_offset,
            saved_dir: p.parse_direction,
        };
    }

    pub fn restore(p: *Parser) {
        p.str_data = _.saved_str;
        p.start_offset = _.saved_offset;
        p.parse_direction = _.saved_dir;
    }
}

pub struct KvPair {
    key: []const u8 = "";
    val: []const u8 = "";
}

pub fn parseKvPair(p: *Parser, sep: []const u8): ParseResult<KvPair> {
    const k_res = p.split(sep);
    if (!k_res.ok) {
        return ParseResult<KvPair>.fail(k_res.err);
    }
    const v = p.remainder();
    * = p.skip(v.len);
    return ParseResult<KvPair>.success(KvPair{ key: k_res.value, val: v });
}

pub fn sliceEqStrs(a: []const []const u8, b: []const []const u8): bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        if (!eqBytes(a[i], b[i])) { return false; }
        i += 1;
    }
    return true;
}

pub fn sliceCmpStrs(a: []const []const u8, b: []const []const u8): Ordering {
    let m = a.len;
    if (b.len < m) { m = b.len; }
    let i: usize = 0;
    while (i < m) {
        const c = cmpBytes(a[i], b[i]);
        if (c != Ordering.Equal) { return c; }
        i += 1;
    }
    if (a.len < b.len) { return Ordering.Less; }
    if (a.len > b.len) { return Ordering.Greater; }
    return Ordering.Equal;
}

pub fn sliceFindStr(s: []const []const u8, target: []const u8): usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (eqBytes(s[i], target)) { return i; }
        i += 1;
    }
    return null;
}

pub fn sliceContainsStr(s: []const []const u8, target: []const u8): bool {
    return sliceFindStr(s, target) != null;
}

pub fn sliceIsSortedStrs(s: []const []const u8): bool {
    let i: usize = 1;
    while (i < s.len) {
        if (cmpBytes(s[i], s[i - 1]) == Ordering.Less) { return false; }
        i += 1;
    }
    return true;
}

pub type ParsedVecU8 = CpVec<u8>;
pub fn parseDelimitedU8(src: []const u8, delim: []const u8): ParseResult<ParsedVecU8> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<u8>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecU8>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseU8();
        if (!v_res.ok) { return ParseResult<ParsedVecU8>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecU8>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecU8>.success(out);
}

pub fn parseDelimitedRadixU8(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecU8> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<u8>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecU8>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseU8Radix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecU8>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecU8>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecU8>.success(out);
}

pub fn parseWithPrefixU8(src: []const u8, prefix: []const u8): ParseResult<u8> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<u8>.fail(sp.err); }
    * = p.trimStart();
    return p.parseU8();
}

pub fn parseBracketedListU8(src: []const u8): ParseResult<ParsedVecU8> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecU8>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecU8>.fail(close.err); }
    return parseDelimitedU8(p.remainder(), ",");
}

pub fn parsePairU8(src: []const u8, sep: []const u8): ParseResult<[2]u8> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseU8();
    if (!a.ok) { return ParseResult<[2]u8>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]u8>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseU8();
    if (!b.ok) { return ParseResult<[2]u8>.fail(b.err); }
    const __p: [2]u8 = [a.value, b.value]; return ParseResult<[2]u8>.success(__p);
}

pub fn parseTripleU8(src: []const u8, sep: []const u8): ParseResult<[3]u8> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseU8();
    if (!a.ok) { return ParseResult<[3]u8>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]u8>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseU8();
    if (!b.ok) { return ParseResult<[3]u8>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]u8>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseU8();
    if (!c.ok) { return ParseResult<[3]u8>.fail(c.err); }
    const __t: [3]u8 = [a.value, b.value, c.value]; return ParseResult<[3]u8>.success(__t);
}

pub fn parseRangeExprU8(src: []const u8): ParseResult<[2]u8> {
    return parsePairU8(src, "..");
}

pub type ParsedVecU16 = CpVec<u16>;
pub fn parseDelimitedU16(src: []const u8, delim: []const u8): ParseResult<ParsedVecU16> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<u16>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecU16>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseU16();
        if (!v_res.ok) { return ParseResult<ParsedVecU16>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecU16>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecU16>.success(out);
}

pub fn parseDelimitedRadixU16(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecU16> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<u16>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecU16>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseU16Radix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecU16>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecU16>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecU16>.success(out);
}

pub fn parseWithPrefixU16(src: []const u8, prefix: []const u8): ParseResult<u16> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<u16>.fail(sp.err); }
    * = p.trimStart();
    return p.parseU16();
}

pub fn parseBracketedListU16(src: []const u8): ParseResult<ParsedVecU16> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecU16>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecU16>.fail(close.err); }
    return parseDelimitedU16(p.remainder(), ",");
}

pub fn parsePairU16(src: []const u8, sep: []const u8): ParseResult<[2]u16> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseU16();
    if (!a.ok) { return ParseResult<[2]u16>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]u16>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseU16();
    if (!b.ok) { return ParseResult<[2]u16>.fail(b.err); }
    const __p: [2]u16 = [a.value, b.value]; return ParseResult<[2]u16>.success(__p);
}

pub fn parseTripleU16(src: []const u8, sep: []const u8): ParseResult<[3]u16> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseU16();
    if (!a.ok) { return ParseResult<[3]u16>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]u16>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseU16();
    if (!b.ok) { return ParseResult<[3]u16>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]u16>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseU16();
    if (!c.ok) { return ParseResult<[3]u16>.fail(c.err); }
    const __t: [3]u16 = [a.value, b.value, c.value]; return ParseResult<[3]u16>.success(__t);
}

pub fn parseRangeExprU16(src: []const u8): ParseResult<[2]u16> {
    return parsePairU16(src, "..");
}

pub type ParsedVecU32 = CpVec<u32>;
pub fn parseDelimitedU32(src: []const u8, delim: []const u8): ParseResult<ParsedVecU32> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<u32>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecU32>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseU32();
        if (!v_res.ok) { return ParseResult<ParsedVecU32>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecU32>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecU32>.success(out);
}

pub fn parseDelimitedRadixU32(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecU32> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<u32>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecU32>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseU32Radix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecU32>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecU32>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecU32>.success(out);
}

pub fn parseWithPrefixU32(src: []const u8, prefix: []const u8): ParseResult<u32> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<u32>.fail(sp.err); }
    * = p.trimStart();
    return p.parseU32();
}

pub fn parseBracketedListU32(src: []const u8): ParseResult<ParsedVecU32> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecU32>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecU32>.fail(close.err); }
    return parseDelimitedU32(p.remainder(), ",");
}

pub fn parsePairU32(src: []const u8, sep: []const u8): ParseResult<[2]u32> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseU32();
    if (!a.ok) { return ParseResult<[2]u32>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]u32>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseU32();
    if (!b.ok) { return ParseResult<[2]u32>.fail(b.err); }
    const __p: [2]u32 = [a.value, b.value]; return ParseResult<[2]u32>.success(__p);
}

pub fn parseTripleU32(src: []const u8, sep: []const u8): ParseResult<[3]u32> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseU32();
    if (!a.ok) { return ParseResult<[3]u32>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]u32>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseU32();
    if (!b.ok) { return ParseResult<[3]u32>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]u32>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseU32();
    if (!c.ok) { return ParseResult<[3]u32>.fail(c.err); }
    const __t: [3]u32 = [a.value, b.value, c.value]; return ParseResult<[3]u32>.success(__t);
}

pub fn parseRangeExprU32(src: []const u8): ParseResult<[2]u32> {
    return parsePairU32(src, "..");
}

pub type ParsedVecU64 = CpVec<u64>;
pub fn parseDelimitedU64(src: []const u8, delim: []const u8): ParseResult<ParsedVecU64> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<u64>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecU64>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseU64();
        if (!v_res.ok) { return ParseResult<ParsedVecU64>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecU64>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecU64>.success(out);
}

pub fn parseDelimitedRadixU64(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecU64> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<u64>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecU64>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseU64Radix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecU64>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecU64>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecU64>.success(out);
}

pub fn parseWithPrefixU64(src: []const u8, prefix: []const u8): ParseResult<u64> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<u64>.fail(sp.err); }
    * = p.trimStart();
    return p.parseU64();
}

pub fn parseBracketedListU64(src: []const u8): ParseResult<ParsedVecU64> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecU64>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecU64>.fail(close.err); }
    return parseDelimitedU64(p.remainder(), ",");
}

pub fn parsePairU64(src: []const u8, sep: []const u8): ParseResult<[2]u64> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseU64();
    if (!a.ok) { return ParseResult<[2]u64>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]u64>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseU64();
    if (!b.ok) { return ParseResult<[2]u64>.fail(b.err); }
    const __p: [2]u64 = [a.value, b.value]; return ParseResult<[2]u64>.success(__p);
}

pub fn parseTripleU64(src: []const u8, sep: []const u8): ParseResult<[3]u64> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseU64();
    if (!a.ok) { return ParseResult<[3]u64>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]u64>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseU64();
    if (!b.ok) { return ParseResult<[3]u64>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]u64>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseU64();
    if (!c.ok) { return ParseResult<[3]u64>.fail(c.err); }
    const __t: [3]u64 = [a.value, b.value, c.value]; return ParseResult<[3]u64>.success(__t);
}

pub fn parseRangeExprU64(src: []const u8): ParseResult<[2]u64> {
    return parsePairU64(src, "..");
}

pub type ParsedVecUsize = CpVec<usize>;
pub fn parseDelimitedUsize(src: []const u8, delim: []const u8): ParseResult<ParsedVecUsize> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<usize>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecUsize>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseUsize();
        if (!v_res.ok) { return ParseResult<ParsedVecUsize>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecUsize>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecUsize>.success(out);
}

pub fn parseDelimitedRadixUsize(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecUsize> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<usize>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecUsize>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseUsizeRadix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecUsize>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecUsize>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecUsize>.success(out);
}

pub fn parseWithPrefixUsize(src: []const u8, prefix: []const u8): ParseResult<usize> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<usize>.fail(sp.err); }
    * = p.trimStart();
    return p.parseUsize();
}

pub fn parseBracketedListUsize(src: []const u8): ParseResult<ParsedVecUsize> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecUsize>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecUsize>.fail(close.err); }
    return parseDelimitedUsize(p.remainder(), ",");
}

pub fn parsePairUsize(src: []const u8, sep: []const u8): ParseResult<[2]usize> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseUsize();
    if (!a.ok) { return ParseResult<[2]usize>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]usize>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseUsize();
    if (!b.ok) { return ParseResult<[2]usize>.fail(b.err); }
    const __p: [2]usize = [a.value, b.value]; return ParseResult<[2]usize>.success(__p);
}

pub fn parseTripleUsize(src: []const u8, sep: []const u8): ParseResult<[3]usize> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseUsize();
    if (!a.ok) { return ParseResult<[3]usize>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]usize>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseUsize();
    if (!b.ok) { return ParseResult<[3]usize>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]usize>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseUsize();
    if (!c.ok) { return ParseResult<[3]usize>.fail(c.err); }
    const __t: [3]usize = [a.value, b.value, c.value]; return ParseResult<[3]usize>.success(__t);
}

pub fn parseRangeExprUsize(src: []const u8): ParseResult<[2]usize> {
    return parsePairUsize(src, "..");
}

pub type ParsedVecI8 = CpVec<i8>;
pub fn parseDelimitedI8(src: []const u8, delim: []const u8): ParseResult<ParsedVecI8> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<i8>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecI8>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseI8();
        if (!v_res.ok) { return ParseResult<ParsedVecI8>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecI8>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecI8>.success(out);
}

pub fn parseDelimitedRadixI8(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecI8> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<i8>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecI8>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseI8Radix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecI8>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecI8>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecI8>.success(out);
}

pub fn parseWithPrefixI8(src: []const u8, prefix: []const u8): ParseResult<i8> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<i8>.fail(sp.err); }
    * = p.trimStart();
    return p.parseI8();
}

pub fn parseBracketedListI8(src: []const u8): ParseResult<ParsedVecI8> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecI8>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecI8>.fail(close.err); }
    return parseDelimitedI8(p.remainder(), ",");
}

pub fn parsePairI8(src: []const u8, sep: []const u8): ParseResult<[2]i8> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseI8();
    if (!a.ok) { return ParseResult<[2]i8>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]i8>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseI8();
    if (!b.ok) { return ParseResult<[2]i8>.fail(b.err); }
    const __p: [2]i8 = [a.value, b.value]; return ParseResult<[2]i8>.success(__p);
}

pub fn parseTripleI8(src: []const u8, sep: []const u8): ParseResult<[3]i8> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseI8();
    if (!a.ok) { return ParseResult<[3]i8>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]i8>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseI8();
    if (!b.ok) { return ParseResult<[3]i8>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]i8>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseI8();
    if (!c.ok) { return ParseResult<[3]i8>.fail(c.err); }
    const __t: [3]i8 = [a.value, b.value, c.value]; return ParseResult<[3]i8>.success(__t);
}

pub fn parseRangeExprI8(src: []const u8): ParseResult<[2]i8> {
    return parsePairI8(src, "..");
}

pub type ParsedVecI16 = CpVec<i16>;
pub fn parseDelimitedI16(src: []const u8, delim: []const u8): ParseResult<ParsedVecI16> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<i16>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecI16>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseI16();
        if (!v_res.ok) { return ParseResult<ParsedVecI16>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecI16>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecI16>.success(out);
}

pub fn parseDelimitedRadixI16(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecI16> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<i16>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecI16>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseI16Radix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecI16>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecI16>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecI16>.success(out);
}

pub fn parseWithPrefixI16(src: []const u8, prefix: []const u8): ParseResult<i16> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<i16>.fail(sp.err); }
    * = p.trimStart();
    return p.parseI16();
}

pub fn parseBracketedListI16(src: []const u8): ParseResult<ParsedVecI16> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecI16>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecI16>.fail(close.err); }
    return parseDelimitedI16(p.remainder(), ",");
}

pub fn parsePairI16(src: []const u8, sep: []const u8): ParseResult<[2]i16> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseI16();
    if (!a.ok) { return ParseResult<[2]i16>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]i16>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseI16();
    if (!b.ok) { return ParseResult<[2]i16>.fail(b.err); }
    const __p: [2]i16 = [a.value, b.value]; return ParseResult<[2]i16>.success(__p);
}

pub fn parseTripleI16(src: []const u8, sep: []const u8): ParseResult<[3]i16> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseI16();
    if (!a.ok) { return ParseResult<[3]i16>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]i16>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseI16();
    if (!b.ok) { return ParseResult<[3]i16>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]i16>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseI16();
    if (!c.ok) { return ParseResult<[3]i16>.fail(c.err); }
    const __t: [3]i16 = [a.value, b.value, c.value]; return ParseResult<[3]i16>.success(__t);
}

pub fn parseRangeExprI16(src: []const u8): ParseResult<[2]i16> {
    return parsePairI16(src, "..");
}

pub type ParsedVecI32 = CpVec<i32>;
pub fn parseDelimitedI32(src: []const u8, delim: []const u8): ParseResult<ParsedVecI32> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<i32>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecI32>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseI32();
        if (!v_res.ok) { return ParseResult<ParsedVecI32>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecI32>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecI32>.success(out);
}

pub fn parseDelimitedRadixI32(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecI32> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<i32>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecI32>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseI32Radix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecI32>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecI32>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecI32>.success(out);
}

pub fn parseWithPrefixI32(src: []const u8, prefix: []const u8): ParseResult<i32> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<i32>.fail(sp.err); }
    * = p.trimStart();
    return p.parseI32();
}

pub fn parseBracketedListI32(src: []const u8): ParseResult<ParsedVecI32> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecI32>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecI32>.fail(close.err); }
    return parseDelimitedI32(p.remainder(), ",");
}

pub fn parsePairI32(src: []const u8, sep: []const u8): ParseResult<[2]i32> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseI32();
    if (!a.ok) { return ParseResult<[2]i32>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]i32>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseI32();
    if (!b.ok) { return ParseResult<[2]i32>.fail(b.err); }
    const __p: [2]i32 = [a.value, b.value]; return ParseResult<[2]i32>.success(__p);
}

pub fn parseTripleI32(src: []const u8, sep: []const u8): ParseResult<[3]i32> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseI32();
    if (!a.ok) { return ParseResult<[3]i32>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]i32>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseI32();
    if (!b.ok) { return ParseResult<[3]i32>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]i32>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseI32();
    if (!c.ok) { return ParseResult<[3]i32>.fail(c.err); }
    const __t: [3]i32 = [a.value, b.value, c.value]; return ParseResult<[3]i32>.success(__t);
}

pub fn parseRangeExprI32(src: []const u8): ParseResult<[2]i32> {
    return parsePairI32(src, "..");
}

pub type ParsedVecI64 = CpVec<i64>;
pub fn parseDelimitedI64(src: []const u8, delim: []const u8): ParseResult<ParsedVecI64> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<i64>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecI64>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseI64();
        if (!v_res.ok) { return ParseResult<ParsedVecI64>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecI64>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecI64>.success(out);
}

pub fn parseDelimitedRadixI64(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecI64> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<i64>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecI64>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseI64Radix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecI64>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecI64>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecI64>.success(out);
}

pub fn parseWithPrefixI64(src: []const u8, prefix: []const u8): ParseResult<i64> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<i64>.fail(sp.err); }
    * = p.trimStart();
    return p.parseI64();
}

pub fn parseBracketedListI64(src: []const u8): ParseResult<ParsedVecI64> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecI64>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecI64>.fail(close.err); }
    return parseDelimitedI64(p.remainder(), ",");
}

pub fn parsePairI64(src: []const u8, sep: []const u8): ParseResult<[2]i64> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseI64();
    if (!a.ok) { return ParseResult<[2]i64>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]i64>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseI64();
    if (!b.ok) { return ParseResult<[2]i64>.fail(b.err); }
    const __p: [2]i64 = [a.value, b.value]; return ParseResult<[2]i64>.success(__p);
}

pub fn parseTripleI64(src: []const u8, sep: []const u8): ParseResult<[3]i64> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseI64();
    if (!a.ok) { return ParseResult<[3]i64>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]i64>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseI64();
    if (!b.ok) { return ParseResult<[3]i64>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]i64>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseI64();
    if (!c.ok) { return ParseResult<[3]i64>.fail(c.err); }
    const __t: [3]i64 = [a.value, b.value, c.value]; return ParseResult<[3]i64>.success(__t);
}

pub fn parseRangeExprI64(src: []const u8): ParseResult<[2]i64> {
    return parsePairI64(src, "..");
}

pub type ParsedVecIsize = CpVec<isize>;
pub fn parseDelimitedIsize(src: []const u8, delim: []const u8): ParseResult<ParsedVecIsize> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<isize>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecIsize>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseIsize();
        if (!v_res.ok) { return ParseResult<ParsedVecIsize>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecIsize>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecIsize>.success(out);
}

pub fn parseDelimitedRadixIsize(src: []const u8, delim: []const u8, radix: u32): ParseResult<ParsedVecIsize> {
    let p = Parser.new(src);
    * = p.trim();
    let out = CpVec<isize>.new();
    if (p.isEmpty()) { return ParseResult<ParsedVecIsize>.success(out); }
    while (!p.isEmpty()) {
        * = p.trimStart();
        const v_res = p.parseIsizeRadix(radix);
        if (!v_res.ok) { return ParseResult<ParsedVecIsize>.fail(v_res.err); }
        out.push(v_res.value);
        * = p.trimStart();
        if (p.isEmpty()) { break; }
        const s_res = p.stripPrefix(delim);
        if (!s_res.ok) { return ParseResult<ParsedVecIsize>.fail(s_res.err); }
    }
    return ParseResult<ParsedVecIsize>.success(out);
}

pub fn parseWithPrefixIsize(src: []const u8, prefix: []const u8): ParseResult<isize> {
    let p = Parser.new(src);
    * = p.trim();
    const sp = p.stripPrefix(prefix);
    if (!sp.ok) { return ParseResult<isize>.fail(sp.err); }
    * = p.trimStart();
    return p.parseIsize();
}

pub fn parseBracketedListIsize(src: []const u8): ParseResult<ParsedVecIsize> {
    let p = Parser.new(src);
    * = p.trim();
    const open = p.stripPrefix("[");
    if (!open.ok) { return ParseResult<ParsedVecIsize>.fail(open.err); }
    const close = p.stripSuffix("]");
    if (!close.ok) { return ParseResult<ParsedVecIsize>.fail(close.err); }
    return parseDelimitedIsize(p.remainder(), ",");
}

pub fn parsePairIsize(src: []const u8, sep: []const u8): ParseResult<[2]isize> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseIsize();
    if (!a.ok) { return ParseResult<[2]isize>.fail(a.err); }
    * = p.trimStart();
    const sp = p.stripPrefix(sep);
    if (!sp.ok) { return ParseResult<[2]isize>.fail(sp.err); }
    * = p.trimStart();
    const b = p.parseIsize();
    if (!b.ok) { return ParseResult<[2]isize>.fail(b.err); }
    const __p: [2]isize = [a.value, b.value]; return ParseResult<[2]isize>.success(__p);
}

pub fn parseTripleIsize(src: []const u8, sep: []const u8): ParseResult<[3]isize> {
    let p = Parser.new(src);
    * = p.trim();
    const a = p.parseIsize();
    if (!a.ok) { return ParseResult<[3]isize>.fail(a.err); }
    * = p.trimStart();
    const s1 = p.stripPrefix(sep);
    if (!s1.ok) { return ParseResult<[3]isize>.fail(s1.err); }
    * = p.trimStart();
    const b = p.parseIsize();
    if (!b.ok) { return ParseResult<[3]isize>.fail(b.err); }
    * = p.trimStart();
    const s2 = p.stripPrefix(sep);
    if (!s2.ok) { return ParseResult<[3]isize>.fail(s2.err); }
    * = p.trimStart();
    const c = p.parseIsize();
    if (!c.ok) { return ParseResult<[3]isize>.fail(c.err); }
    const __t: [3]isize = [a.value, b.value, c.value]; return ParseResult<[3]isize>.success(__t);
}

pub fn parseRangeExprIsize(src: []const u8): ParseResult<[2]isize> {
    return parsePairIsize(src, "..");
}

