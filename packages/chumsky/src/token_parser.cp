// packages/chumsky/src/token_parser.cp — Bit-level binary reader, TLV framing, and indentation block tree parser
// Extends chumsky's binary (`number`) and semantic-indentation (`text`) parsing capabilities.

const std = @import("std");
import { bytesEq } from "cap:bin";
import { SimpleSpan } from "./span.cp";
import { Rich } from "./error.cp";

/// Bit-level & byte-level binary cursor supporting big/little endian, varints (LEB128),
/// length-prefixed slices, and NUL-terminated C strings.
pub struct BinaryCursor {
    data: []const u8 = "",
    byte_pos: usize = 0,
    bit_pos: u3 = 0,

    static fn init(data: []const u8): BinaryCursor {
        return BinaryCursor{
            data: data,
            byte_pos: 0,
            bit_pos: 0,
        };
    }

    fn remainingBytes(): usize {
        if (_.byte_pos >= _.data.len) return 0;
        return _.data.len - _.byte_pos;
    }

    fn isAtEnd(): bool {
        return _.byte_pos >= _.data.len;
    }

    fn offset(): usize {
        return _.byte_pos;
    }

    fn alignToByte(*_) {
        if (_.bit_pos != 0) {
            _.bit_pos = 0;
            _.byte_pos += 1;
        }
    }

    /// Read `count` bits (1..=64) in MSB-first order.
    fn readBits(*_, count: u7): u64? {
        if (count == 0 || count > 64) return null;
        let acc: u64 = 0;
        let rem: u7 = count;
        while (rem > 0) {
            if (_.byte_pos >= _.data.len) return null;
            const b = _.data[_.byte_pos];
            const shift: u3 = 7 - _.bit_pos;
            const bit = u64((b >> shift) & 1);
            acc = (acc << 1) | bit;
            if (_.bit_pos == 7) {
                _.bit_pos = 0;
                _.byte_pos += 1;
            } else {
                _.bit_pos += 1;
            }
            rem -= 1;
        }
        return acc;
    }

    fn readBoolBit(*_): bool? {
        const v = _.readBits(1) ?? return null;
        return v != 0;
    }

    fn readU8(*_): u8? {
        _.alignToByte();
        if (_.byte_pos >= _.data.len) return null;
        const v = _.data[_.byte_pos];
        _.byte_pos += 1;
        return v;
    }

    fn readU16Be(*_): u16? {
        _.alignToByte();
        if (_.remainingBytes() < 2) return null;
        const v = (u16(_.data[_.byte_pos]) << 8) | u16(_.data[_.byte_pos + 1]);
        _.byte_pos += 2;
        return v;
    }

    fn readU16Le(*_): u16? {
        _.alignToByte();
        if (_.remainingBytes() < 2) return null;
        const v = u16(_.data[_.byte_pos]) | (u16(_.data[_.byte_pos + 1]) << 8);
        _.byte_pos += 2;
        return v;
    }

    fn readU32Be(*_): u32? {
        _.alignToByte();
        if (_.remainingBytes() < 4) return null;
        const p = _.byte_pos;
        const v = (u32(_.data[p]) << 24) | (u32(_.data[p + 1]) << 16) | (u32(_.data[p + 2]) << 8) | u32(_.data[p + 3]);
        _.byte_pos += 4;
        return v;
    }

    fn readU32Le(*_): u32? {
        _.alignToByte();
        if (_.remainingBytes() < 4) return null;
        const p = _.byte_pos;
        const v = u32(_.data[p]) | (u32(_.data[p + 1]) << 8) | (u32(_.data[p + 2]) << 16) | (u32(_.data[p + 3]) << 24);
        _.byte_pos += 4;
        return v;
    }

    /// Read an unsigned LEB128 varint (up to 10 bytes).
    fn readVarintU64(*_): u64? {
        _.alignToByte();
        let result: u64 = 0;
        let shift: u6 = 0;
        let steps: usize = 0;
        while (steps < 10) : (steps += 1) {
            const b = _.readU8() ?? return null;
            result |= u64(b & 0x7F) << shift;
            if ((b & 0x80) == 0) return result;
            if (shift >= 57) return null;
            shift += 7;
        }
        return null;
    }

    /// Read a ZigZag-encoded signed varint.
    fn readVarintI64(*_): i64? {
        const u = _.readVarintU64() ?? return null;
        const shifted = (u >> 1) as i64;
        const mask = -((u & 1) as i64);
        return shifted ^ mask;
    }

    /// Read an exact slice of `n` bytes without copying.
    fn readSlice(*_, n: usize): ([]const u8)? {
        _.alignToByte();
        if (_.remainingBytes() < n) return null;
        const sl = _.data[_.byte_pos .. _.byte_pos + n];
        _.byte_pos += n;
        return sl;
    }

    /// Read a u16-BE length-prefixed byte slice.
    fn readLengthPrefixedU16Be(*_): ([]const u8)? {
        const n = _.readU16Be() ?? return null;
        return _.readSlice(usize(n));
    }

    /// Read a varint length-prefixed byte slice.
    fn readLengthPrefixedVarint(*_): ([]const u8)? {
        const n = _.readVarintU64() ?? return null;
        return _.readSlice(usize(n));
    }

    /// Read a NUL-terminated C string slice (excluding the trailing `\0`).
    fn readCString(*_): string? {
        _.alignToByte();
        const start = _.byte_pos;
        while (_.byte_pos < _.data.len && _.data[_.byte_pos] != 0) : (_.byte_pos += 1) {}
        if (_.byte_pos >= _.data.len) return null;
        const res = _.data[start.._.byte_pos];
        _.byte_pos += 1;
        return res;
    }

    /// Check and consume an exact magic byte sequence.
    fn expectMagic(*_, magic: []const u8): bool {
        _.alignToByte();
        if (_.remainingBytes() < magic.len) return false;
        if (!bytesEq(_.data[_.byte_pos .. _.byte_pos + magic.len], magic)) return false;
        _.byte_pos += magic.len;
        return true;
    }
}

/// Tag-Length-Value binary record decoded by `TlvParser`.
pub struct TlvRecord {
    tag: u16,
    value: []const u8,
    span: SimpleSpan,
}

/// Parse a sequence of big-endian `[u16 tag][u16 len][len bytes]` TLV records.
pub fn parseTlvStream(alloc: std.mem.Allocator, data: []const u8): ([]TlvRecord)! {
    let out: std.ArrayListUnmanaged(TlvRecord) = .empty;
    errdefer out.deinit(alloc);
    let cur = BinaryCursor.init(data);
    while (!cur.isAtEnd()) {
        const start = cur.offset();
        const tag = cur.readU16Be() ?? break;
        const val = cur.readLengthPrefixedU16Be() ?? break;
        try out.append(alloc, TlvRecord{
            tag: tag,
            value: val,
            span: SimpleSpan.new(start, cur.offset()),
        });
    }
    return out.toOwnedSlice(alloc);
}

/// Node in an indentation-structured line tree (e.g. Python/YAML blocks).
pub struct IndentBlock {
    indent: usize,
    header: string,
    span: SimpleSpan,
    children: std.ArrayListUnmanaged(IndentBlock) = .empty,

    static fn init(indent: usize, header: string, span: SimpleSpan): IndentBlock {
        return IndentBlock{
            indent: indent,
            header: header,
            span: span,
            children: .empty,
        };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.children.items.len) : (i += 1) {
            _.children.items[i].deinit(alloc);
        }
        _.children.deinit(alloc);
    }

    fn childCount(): usize {
        return _.children.items.len;
    }
}

/// Parse indentation-delimited text into a hierarchical forest of `IndentBlock` trees.
pub fn parseIndentBlocks(alloc: std.mem.Allocator, source: string): ([]IndentBlock)! {
    let lines: std.ArrayListUnmanaged(IndentLine) = .empty;
    defer lines.deinit(alloc);

    let pos: usize = 0;
    while (pos < source.len) {
        const line_start = pos;
        while (pos < source.len && source[pos] != '\n') : (pos += 1) {}
        let line_end = pos;
        if (pos < source.len && source[pos] == '\n') pos += 1;
        if (line_end > line_start && source[line_end - 1] == '\r') line_end -= 1;

        let ind: usize = 0;
        let text_start = line_start;
        while (text_start < line_end && (source[text_start] == ' ' || source[text_start] == '\t')) : (text_start += 1) {
            ind += if (source[text_start] == '\t') usize(4) else usize(1);
        }
        if (text_start < line_end) {
            try lines.append(alloc, IndentLine{
                indent: ind,
                text: source[text_start..line_end],
                span: SimpleSpan.new(line_start, line_end),
            });
        }
    }

    let roots: std.ArrayListUnmanaged(IndentBlock) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < roots.items.len) : (k += 1) roots.items[k].deinit(alloc);
        roots.deinit(alloc);
    }

    let idx: usize = 0;
    try buildIndentChildren(alloc, lines.items, *idx, 0, true, *roots);
    return roots.toOwnedSlice(alloc);
}

struct IndentLine {
    indent: usize,
    text: string,
    span: SimpleSpan,
}

fn buildIndentChildren(
    alloc: std.mem.Allocator,
    lines: []const IndentLine,
    idx: *usize,
    parent_indent: usize,
    is_root: bool,
    out: *std.ArrayListUnmanaged(IndentBlock),
)! {
    while (idx.* < lines.len) {
        const ln = lines[idx.*];
        if (!is_root && ln.indent <= parent_indent) break;
        idx.* += 1;
        let blk = IndentBlock.init(ln.indent, ln.text, ln.span);
        errdefer blk.deinit(alloc);
        try buildIndentChildren(alloc, lines, idx, ln.indent, false, *blk.children);
        try out.append(alloc, blk);
    }
}
