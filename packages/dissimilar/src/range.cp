// packages/dissimilar/src/range.cp — Character slice range abstraction & UTF-8 decoding.
import { CpVec } from "cap:collections";
import { find as findChars, charsSliceEqual } from "./find.cp";

const EMPTY_CHARS: [1]u32 = [0];

pub fn utf8CharLen(ch: u32): usize {
    if (ch < 0x80) return 1;
    if (ch < 0x800) return 2;
    if (ch < 0x10000) return 3;
    return 4;
}

pub fn decodeUtf8Chars(text: []const u8): CpVec<u32> {
    let out: CpVec<u32> = CpVec<u32>.new();
    let i: usize = 0;
    while (i < text.len) {
        const b0 = text[i];
        if (b0 < 0x80) {
            out.push(b0 as u32);
            i += 1;
        } else if ((b0 & 0xE0) == 0xC0 && i + 1 < text.len) {
            out.push((((b0 & 0x1F) as u32) << 6) | ((text[i + 1] & 0x3F) as u32));
            i += 2;
        } else if ((b0 & 0xF0) == 0xE0 && i + 2 < text.len) {
            out.push((((b0 & 0x0F) as u32) << 12) | (((text[i + 1] & 0x3F) as u32) << 6) | ((text[i + 2] & 0x3F) as u32));
            i += 3;
        } else if ((b0 & 0xF8) == 0xF0 && i + 3 < text.len) {
            out.push((((b0 & 0x07) as u32) << 18) | (((text[i + 1] & 0x3F) as u32) << 12) | (((text[i + 2] & 0x3F) as u32) << 6) | ((text[i + 3] & 0x3F) as u32));
            i += 4;
        } else {
            out.push(b0 as u32);
            i += 1;
        }
    }
    return out;
}

pub struct IndexSpan { pub offset: usize = 0; pub len: usize = 0; }
pub enum RangeBoundsKind { Bounded, From, To, Full }

pub struct RangeBounds {
    pub kind: RangeBoundsKind = RangeBoundsKind.Full;
    pub start: usize = 0;
    pub end: usize = 0;

    pub static fn range(start: usize, end: usize): RangeBounds { return RangeBounds { kind: RangeBoundsKind.Bounded, start: start, end: end }; }
    pub static fn from(start: usize): RangeBounds { return RangeBounds { kind: RangeBoundsKind.From, start: start, end: 0 }; }
    pub static fn to(end: usize): RangeBounds { return RangeBounds { kind: RangeBoundsKind.To, start: 0, end: end }; }
    pub static fn full(): RangeBounds { return RangeBounds { kind: RangeBoundsKind.Full, start: 0, end: 0 }; }

    pub fn tryIndex(total_len: usize): IndexSpan? {
        return switch (_.kind) {
            RangeBoundsKind.Bounded => if (_.start <= _.end && _.end <= total_len) IndexSpan { offset: _.start, len: _.end - _.start } else null,
            RangeBoundsKind.From => if (_.start <= total_len) IndexSpan { offset: _.start, len: total_len - _.start } else null,
            RangeBoundsKind.To => if (_.end <= total_len) IndexSpan { offset: 0, len: _.end } else null,
            RangeBoundsKind.Full => IndexSpan { offset: 0, len: total_len },
        };
    }
}

pub struct RangePair { pub first: Range; pub second: Range; }

pub struct Range {
    pub doc: []const u32;
    pub offset: usize = 0;
    pub len: usize = 0;

    pub static fn empty(): Range { return Range { doc: EMPTY_CHARS[0..0], offset: 0, len: 0 }; }
    pub static fn new(doc: []const u32): Range { return Range { doc: doc, offset: 0, len: doc.len }; }
    pub static fn fromBounds(doc: []const u32, bounds: RangeBounds): Range {
        if (span := bounds.tryIndex(doc.len)) return Range { doc: doc, offset: span.offset, len: span.len };
        return Range.empty();
    }

    pub fn isEmpty(): bool { return _.len == 0; }
    pub fn lenBytes(): usize {
        let total: usize = 0;
        for (i of 0.._.len) total += utf8CharLen(_.doc[_.offset + i]);
        return total;
    }
    pub fn asSlice(): []const u32 { return if (_.len == 0) EMPTY_CHARS[0..0] else _.doc[_.offset..(_.offset + _.len)]; }
    pub fn substringBounds(bounds: RangeBounds): Range {
        if (span := bounds.tryIndex(_.len)) return Range { doc: _.doc, offset: _.offset + span.offset, len: span.len };
        return Range.empty();
    }
    pub fn substring(start: usize, end: usize): Range { return _.substringBounds(RangeBounds.range(start, end)); }
    pub fn substringFrom(start: usize): Range { return _.substringBounds(RangeBounds.from(start)); }
    pub fn substringTo(end: usize): Range { return _.substringBounds(RangeBounds.to(end)); }
    pub fn get(bounds: RangeBounds): Range? {
        if (span := bounds.tryIndex(_.len)) return Range { doc: _.doc, offset: _.offset + span.offset, len: span.len };
        return null;
    }
    pub fn getFrom(start: usize): Range? { return _.get(RangeBounds.from(start)); }
    pub fn splitAt(mid: usize): RangePair { return RangePair { first: _.substringTo(mid), second: _.substringFrom(mid) }; }
    pub fn charAt(idx: usize): u32 { return _.doc[_.offset + idx]; }
    pub fn firstChar(): u32? { return if (_.len == 0) null else _.doc[_.offset]; }
    pub fn lastChar(): u32? { return if (_.len == 0) null else _.doc[_.offset + _.len - 1]; }
    pub fn startsWithSlice(prefix: []const u32): bool {
        if (prefix.len > _.len) return false;
        return charsSliceEqual(_.doc[_.offset..(_.offset + prefix.len)], prefix);
    }
    pub fn startsWith(prefix_range: Range): bool { return _.startsWithSlice(prefix_range.asSlice()); }
    pub fn endsWithSlice(suffix: []const u32): bool {
        if (suffix.len > _.len) return false;
        const start = _.offset + _.len - suffix.len;
        return charsSliceEqual(_.doc[start..(start + suffix.len)], suffix);
    }
    pub fn endsWith(suffix_range: Range): bool { return _.endsWithSlice(suffix_range.asSlice()); }
    pub fn findSlice(needle_slice: []const u32): usize? { return findChars(_.asSlice(), needle_slice); }
    pub fn findRange(needle_range: Range): usize? { return findChars(_.asSlice(), needle_range.asSlice()); }
}

pub fn slice(range: Range): []const u32 { return range.asSlice(); }
