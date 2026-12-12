// `NormalizedString` with bidirectional original <-> normalized byte offset alignment tracking
// Ported from crates.io/tokenizers@0.23.2 src/tokenizer/normalizer.rs
const std = @import("std");
import {
    TokErr, Offsets, SplitDelimiterBehavior, OffsetReferential,
    decodeUtf8Char, encodeUtf8Char, isWhitespaceCp, isControlCp,
    isCombiningMarkCp, toLowerCp, toUpperCp, stripAccentCp, isChineseCp,
} from "./types.cp";

pub struct NormalizedString {
    pub alloc: std.mem.Allocator;
    pub original: []u8;
    pub normalized: std.ArrayListUnmanaged(u8);
    // For each byte in `normalized`, stores the original byte range [start, end)
    pub alignments: std.ArrayListUnmanaged(Offsets);
    pub original_shift: usize = 0;

    pub static fn init(alloc: std.mem.Allocator, text: string): !NormalizedString {
        const orig = alloc.dupe(u8, text)?;
        errdefer alloc.free(orig);
        let norm = std.ArrayListUnmanaged(u8).empty;
        errdefer norm.deinit(alloc);
        norm.appendSlice(alloc, text)?;
        let aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer aligns.deinit(alloc);
        aligns.ensureTotalCapacity(alloc, text.len)?;
        let i: usize = 0;
        while (i < text.len) {
            const dc = decodeUtf8Char(text[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            const span = Offsets.init(i, i + step);
            let k: usize = 0;
            while (k < step) {
                aligns.appendAssumeCapacity(span);
                k += 1;
            }
            i += step;
        }
        return NormalizedString{
            alloc: alloc,
            original: orig,
            normalized: norm,
            alignments: aligns,
            original_shift: 0,
        };
    }

    pub fn deinit(*_) {
        if (_.original.len > 0) {
            _.alloc.free(_.original);
        }
        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !NormalizedString {
        const orig = alloc.dupe(u8, _.original)?;
        errdefer alloc.free(orig);
        let norm = std.ArrayListUnmanaged(u8).empty;
        errdefer norm.deinit(alloc);
        norm.appendSlice(alloc, _.normalized.items)?;
        let aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer aligns.deinit(alloc);
        aligns.appendSlice(alloc, _.alignments.items)?;
        return NormalizedString{
            alloc: alloc,
            original: orig,
            normalized: norm,
            alignments: aligns,
            original_shift: _.original_shift,
        };
    }

    pub fn get(): string {
        return _.normalized.items;
    }

    pub fn getOriginal(): string {
        return _.original;
    }

    pub fn len(): usize {
        return _.normalized.items.len;
    }

    pub fn lenOriginal(): usize {
        return _.original.len;
    }

    pub fn isEmpty(): bool {
        return _.normalized.items.len == 0;
    }

    // Convert a normalized byte range into the corresponding original byte range
    pub fn convertOffsets(norm_range: Offsets): Offsets {
        if (_.alignments.items.len == 0) {
            return Offsets.init(_.original_shift, _.original_shift);
        }
        const s = if (norm_range.start < _.alignments.items.len) norm_range.start else _.alignments.items.len - 1;
        if (norm_range.end <= norm_range.start) {
            const o = _.alignments.items[s];
            return Offsets.init(o.start + _.original_shift, o.start + _.original_shift);
        }
        const e_idx = if (norm_range.end - 1 < _.alignments.items.len) norm_range.end - 1 else _.alignments.items.len - 1;
        const start_orig = _.alignments.items[s].start + _.original_shift;
        const end_orig = _.alignments.items[e_idx].end + _.original_shift;
        return Offsets.init(start_orig, end_orig);
    }

    pub fn originalOffsets(): Offsets {
        if (_.alignments.items.len == 0) {
            return Offsets.init(_.original_shift, _.original_shift);
        }
        return _.convertOffsets(Offsets.init(0, _.normalized.items.len));
    }

    // Prepend string to normalized view (aligned to original start 0)
    pub fn prepend(*_, prefix: string): !void {
        if (prefix.len == 0) { return; }
        let new_norm = std.ArrayListUnmanaged(u8).empty;
        errdefer new_norm.deinit(_.alloc);
        new_norm.ensureTotalCapacity(_.alloc, prefix.len + _.normalized.items.len)?;
        new_norm.appendSliceAssumeCapacity(prefix);
        new_norm.appendSliceAssumeCapacity(_.normalized.items);

        let new_aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer new_aligns.deinit(_.alloc);
        new_aligns.ensureTotalCapacity(_.alloc, prefix.len + _.alignments.items.len)?;
        const first_orig = if (_.alignments.items.len > 0) _.alignments.items[0].start else 0;
        const zero_span = Offsets.init(first_orig, first_orig);
        let k: usize = 0;
        while (k < prefix.len) {
            new_aligns.appendAssumeCapacity(zero_span);
            k += 1;
        }
        new_aligns.appendSliceAssumeCapacity(_.alignments.items);

        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
        _.normalized = new_norm;
        _.alignments = new_aligns;
    }

    // Append string to normalized view (aligned to original end)
    pub fn append(*_, suffix: string): !void {
        if (suffix.len == 0) { return; }
        const end_orig = if (_.alignments.items.len > 0)
            _.alignments.items[_.alignments.items.len - 1].end
        else
            _.original.len;
        const end_span = Offsets.init(end_orig, end_orig);
        _.normalized.appendSlice(_.alloc, suffix)?;
        let k: usize = 0;
        while (k < suffix.len) {
            _.alignments.append(_.alloc, end_span)?;
            k += 1;
        }
    }

    // Lowercase all codepoints while preserving exact alignments
    pub fn lowercase(*_): !void {
        let new_norm = std.ArrayListUnmanaged(u8).empty;
        errdefer new_norm.deinit(_.alloc);
        let new_aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer new_aligns.deinit(_.alloc);
        let i: usize = 0;
        const src = _.normalized.items;
        while (i < src.len) {
            const dc = decodeUtf8Char(src[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            const orig_span = _.alignments.items[i];
            const low = toLowerCp(dc.cp);
            let enc_buf: [4]u8 = [0; 4];
            const n = encodeUtf8Char(low, &enc_buf);
            new_norm.appendSlice(_.alloc, enc_buf[0..n])?;
            let k: usize = 0;
            while (k < n) {
                new_aligns.append(_.alloc, orig_span)?;
                k += 1;
            }
            i += step;
        }
        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
        _.normalized = new_norm;
        _.alignments = new_aligns;
    }

    // Uppercase all codepoints while preserving alignments
    pub fn uppercase(*_): !void {
        let new_norm = std.ArrayListUnmanaged(u8).empty;
        errdefer new_norm.deinit(_.alloc);
        let new_aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer new_aligns.deinit(_.alloc);
        let i: usize = 0;
        const src = _.normalized.items;
        while (i < src.len) {
            const dc = decodeUtf8Char(src[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            const orig_span = _.alignments.items[i];
            const up = toUpperCp(dc.cp);
            let enc_buf: [4]u8 = [0; 4];
            const n = encodeUtf8Char(up, &enc_buf);
            new_norm.appendSlice(_.alloc, enc_buf[0..n])?;
            let k: usize = 0;
            while (k < n) {
                new_aligns.append(_.alloc, orig_span)?;
                k += 1;
            }
            i += step;
        }
        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
        _.normalized = new_norm;
        _.alignments = new_aligns;
    }

    // Strip leading and/or trailing whitespace
    pub fn strip(*_, left: bool, right: bool): !void {
        const src = _.normalized.items;
        let start: usize = 0;
        if (left) {
            while (start < src.len) {
                const dc = decodeUtf8Char(src[start..]);
                if (dc.byte_len == 0 || !isWhitespaceCp(dc.cp)) { break; }
                start += dc.byte_len;
            }
        }
        let end: usize = src.len;
        if (right) {
            while (end > start) {
                // Step back to UTF-8 char boundary
                let prev = end - 1;
                while (prev > start && (src[prev] & 0xc0) == 0x80) {
                    prev -= 1;
                }
                const dc = decodeUtf8Char(src[prev..end]);
                if (!isWhitespaceCp(dc.cp)) { break; }
                end = prev;
            }
        }
        if (start == 0 && end == src.len) { return; }
        let new_norm = std.ArrayListUnmanaged(u8).empty;
        errdefer new_norm.deinit(_.alloc);
        new_norm.appendSlice(_.alloc, src[start..end])?;
        let new_aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer new_aligns.deinit(_.alloc);
        new_aligns.appendSlice(_.alloc, _.alignments.items[start..end])?;
        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
        _.normalized = new_norm;
        _.alignments = new_aligns;
    }

    // Strip combining accent marks and map precomposed accented Latin letters to base ASCII
    pub fn stripAccents(*_): !void {
        let new_norm = std.ArrayListUnmanaged(u8).empty;
        errdefer new_norm.deinit(_.alloc);
        let new_aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer new_aligns.deinit(_.alloc);
        let i: usize = 0;
        const src = _.normalized.items;
        while (i < src.len) {
            const dc = decodeUtf8Char(src[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            if (isCombiningMarkCp(dc.cp)) {
                i += step;
                continue;
            }
            const orig_span = _.alignments.items[i];
            const mapped = stripAccentCp(dc.cp);
            let enc_buf: [4]u8 = [0; 4];
            const n = encodeUtf8Char(mapped, &enc_buf);
            new_norm.appendSlice(_.alloc, enc_buf[0..n])?;
            let k: usize = 0;
            while (k < n) {
                new_aligns.append(_.alloc, orig_span)?;
                k += 1;
            }
            i += step;
        }
        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
        _.normalized = new_norm;
        _.alignments = new_aligns;
    }

    // BERT clean_text: remove control chars and convert all whitespace to ASCII space ' '
    pub fn cleanText(*_): !void {
        let new_norm = std.ArrayListUnmanaged(u8).empty;
        errdefer new_norm.deinit(_.alloc);
        let new_aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer new_aligns.deinit(_.alloc);
        let i: usize = 0;
        const src = _.normalized.items;
        while (i < src.len) {
            const dc = decodeUtf8Char(src[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            if (isControlCp(dc.cp)) {
                i += step;
                continue;
            }
            const orig_span = _.alignments.items[i];
            if (isWhitespaceCp(dc.cp)) {
                new_norm.append(_.alloc, ' ')?;
                new_aligns.append(_.alloc, orig_span)?;
            } else {
                new_norm.appendSlice(_.alloc, src[i..(i + step)])?;
                let k: usize = 0;
                while (k < step) {
                    new_aligns.append(_.alloc, orig_span)?;
                    k += 1;
                }
            }
            i += step;
        }
        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
        _.normalized = new_norm;
        _.alignments = new_aligns;
    }

    // BERT handle_chinese_chars: surround each CJK character with spaces
    pub fn handleChineseChars(*_): !void {
        let new_norm = std.ArrayListUnmanaged(u8).empty;
        errdefer new_norm.deinit(_.alloc);
        let new_aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer new_aligns.deinit(_.alloc);
        let i: usize = 0;
        const src = _.normalized.items;
        while (i < src.len) {
            const dc = decodeUtf8Char(src[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            const orig_span = _.alignments.items[i];
            if (isChineseCp(dc.cp)) {
                new_norm.append(_.alloc, ' ')?;
                new_aligns.append(_.alloc, Offsets.init(orig_span.start, orig_span.start))?;
                new_norm.appendSlice(_.alloc, src[i..(i + step)])?;
                let k: usize = 0;
                while (k < step) {
                    new_aligns.append(_.alloc, orig_span)?;
                    k += 1;
                }
                new_norm.append(_.alloc, ' ')?;
                new_aligns.append(_.alloc, Offsets.init(orig_span.end, orig_span.end))?;
            } else {
                new_norm.appendSlice(_.alloc, src[i..(i + step)])?;
                let k: usize = 0;
                while (k < step) {
                    new_aligns.append(_.alloc, orig_span)?;
                    k += 1;
                }
            }
            i += step;
        }
        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
        _.normalized = new_norm;
        _.alignments = new_aligns;
    }

    // Literal substring replacement while maintaining alignments
    pub fn replaceLiteral(*_, pattern: string, replacement: string): !void {
        if (pattern.len == 0) { return; }
        let new_norm = std.ArrayListUnmanaged(u8).empty;
        errdefer new_norm.deinit(_.alloc);
        let new_aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer new_aligns.deinit(_.alloc);
        const src = _.normalized.items;
        let i: usize = 0;
        while (i < src.len) {
            if (i + pattern.len <= src.len && std.mem.eql(u8, src[i..(i + pattern.len)], pattern)) {
                const start_orig = _.alignments.items[i].start;
                const end_orig = _.alignments.items[i + pattern.len - 1].end;
                const span = Offsets.init(start_orig, end_orig);
                new_norm.appendSlice(_.alloc, replacement)?;
                let k: usize = 0;
                while (k < replacement.len) {
                    new_aligns.append(_.alloc, span)?;
                    k += 1;
                }
                i += pattern.len;
            } else {
                new_norm.append(_.alloc, src[i])?;
                new_aligns.append(_.alloc, _.alignments.items[i])?;
                i += 1;
            }
        }
        _.normalized.deinit(_.alloc);
        _.alignments.deinit(_.alloc);
        _.normalized = new_norm;
        _.alignments = new_aligns;
    }

    // Slice a sub-NormalizedString by normalized byte range [start, end)
    pub fn slice(alloc: std.mem.Allocator, start: usize, end: usize): !NormalizedString {
        if (start > end || end > _.normalized.items.len) {
            return TokErr.InvalidRange;
        }
        const orig_span = _.convertOffsets(Offsets.init(start, end));
        const orig_start_local = if (orig_span.start >= _.original_shift) orig_span.start - _.original_shift else 0;
        const orig_end_local = if (orig_span.end >= _.original_shift) orig_span.end - _.original_shift else 0;
        const clamped_end = if (orig_end_local <= _.original.len) orig_end_local else _.original.len;
        const clamped_start = if (orig_start_local <= clamped_end) orig_start_local else clamped_end;

        const orig_dup = alloc.dupe(u8, _.original[clamped_start..clamped_end])?;
        errdefer alloc.free(orig_dup);
        let norm = std.ArrayListUnmanaged(u8).empty;
        errdefer norm.deinit(alloc);
        norm.appendSlice(alloc, _.normalized.items[start..end])?;
        let aligns = std.ArrayListUnmanaged(Offsets).empty;
        errdefer aligns.deinit(alloc);
        aligns.ensureTotalCapacity(alloc, end - start)?;
        let i = start;
        while (i < end) {
            const a = _.alignments.items[i];
            const rel_s = if (a.start >= clamped_start) a.start - clamped_start else 0;
            const rel_e = if (a.end >= clamped_start) a.end - clamped_start else 0;
            aligns.appendAssumeCapacity(Offsets.init(rel_s, rel_e));
            i += 1;
        }
        return NormalizedString{
            alloc: alloc,
            original: orig_dup,
            normalized: norm,
            alignments: aligns,
            original_shift: _.original_shift + clamped_start,
        };
    }
}
