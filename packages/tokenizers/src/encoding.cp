// `Encoding` representing the complete tokenized output (ids, type_ids, tokens, words, offsets, masks, overflowing)
// Ported from crates.io/tokenizers@0.23.2 src/tokenizer/encoding.rs
const std = @import("std");
import { TokErr, Offsets, Token } from "./types.cp";

pub enum PaddingDirection {
    Left,
    Right,
}

pub enum TruncationDirection {
    Left,
    Right,
}

pub struct SequenceRange {
    pub seq_id: usize;
    pub start: usize;
    pub end: usize;
}

pub struct Encoding {
    pub alloc: std.mem.Allocator;
    pub ids: std.ArrayListUnmanaged(u32);
    pub type_ids: std.ArrayListUnmanaged(u32);
    pub tokens: std.ArrayListUnmanaged([]u8);
    pub words: std.ArrayListUnmanaged(u32?);
    pub offsets: std.ArrayListUnmanaged(Offsets);
    pub special_tokens_mask: std.ArrayListUnmanaged(u32);
    pub attention_mask: std.ArrayListUnmanaged(u32);
    pub overflowing: std.ArrayListUnmanaged(Encoding);
    pub sequence_ranges: std.ArrayListUnmanaged(SequenceRange);

    pub static fn init(alloc: std.mem.Allocator): Encoding {
        return Encoding{
            alloc: alloc,
            ids: std.ArrayListUnmanaged(u32).empty,
            type_ids: std.ArrayListUnmanaged(u32).empty,
            tokens: std.ArrayListUnmanaged([]u8).empty,
            words: std.ArrayListUnmanaged(u32?).empty,
            offsets: std.ArrayListUnmanaged(Offsets).empty,
            special_tokens_mask: std.ArrayListUnmanaged(u32).empty,
            attention_mask: std.ArrayListUnmanaged(u32).empty,
            overflowing: std.ArrayListUnmanaged(Encoding).empty,
            sequence_ranges: std.ArrayListUnmanaged(SequenceRange).empty,
        };
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, cap: usize): !Encoding {
        let enc = Encoding.init(alloc);
        errdefer enc.deinit();
        enc.ids.ensureTotalCapacity(alloc, cap)?;
        enc.type_ids.ensureTotalCapacity(alloc, cap)?;
        enc.tokens.ensureTotalCapacity(alloc, cap)?;
        enc.words.ensureTotalCapacity(alloc, cap)?;
        enc.offsets.ensureTotalCapacity(alloc, cap)?;
        enc.special_tokens_mask.ensureTotalCapacity(alloc, cap)?;
        enc.attention_mask.ensureTotalCapacity(alloc, cap)?;
        return enc;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.tokens.items.len) {
            if (_.tokens.items[i].len > 0) {
                unsafe { _.alloc.free(_.tokens.items[i]); }
            }
            i += 1;
        }
        let j: usize = 0;
        while (j < _.overflowing.items.len) {
            _.overflowing.items[j].deinit();
            j += 1;
        }
        _.ids.deinit(_.alloc);
        _.type_ids.deinit(_.alloc);
        _.tokens.deinit(_.alloc);
        _.words.deinit(_.alloc);
        _.offsets.deinit(_.alloc);
        _.special_tokens_mask.deinit(_.alloc);
        _.attention_mask.deinit(_.alloc);
        _.overflowing.deinit(_.alloc);
        _.sequence_ranges.deinit(_.alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !Encoding {
        let out = Encoding.withCapacity(alloc, _.ids.items.len)?;
        errdefer out.deinit();
        out.ids.appendSlice(alloc, _.ids.items)?;
        out.type_ids.appendSlice(alloc, _.type_ids.items)?;
        let i: usize = 0;
        while (i < _.tokens.items.len) {
            const dup = unsafe { alloc.dupe(u8, _.tokens.items[i]) }?;
            out.tokens.append(alloc, dup)?;
            i += 1;
        }
        out.words.appendSlice(alloc, _.words.items)?;
        out.offsets.appendSlice(alloc, _.offsets.items)?;
        out.special_tokens_mask.appendSlice(alloc, _.special_tokens_mask.items)?;
        out.attention_mask.appendSlice(alloc, _.attention_mask.items)?;
        out.sequence_ranges.appendSlice(alloc, _.sequence_ranges.items)?;
        let j: usize = 0;
        while (j < _.overflowing.items.len) {
            const ov = _.overflowing.items[j].clone(alloc)?;
            out.overflowing.append(alloc, ov)?;
            j += 1;
        }
        return out;
    }

    pub fn len(): usize {
        return _.ids.items.len;
    }

    pub fn isEmpty(): bool {
        return _.ids.items.len == 0;
    }

    pub fn getIds(): []const u32 { return _.ids.items; }
    pub fn getTypeIds(): []const u32 { return _.type_ids.items; }
    pub fn getTokens(): []const []u8 { return _.tokens.items; }
    pub fn getWordIds(): []const u32? { return _.words.items; }
    pub fn getOffsets(): []const Offsets { return _.offsets.items; }
    pub fn getSpecialTokensMask(): []const u32 { return _.special_tokens_mask.items; }
    pub fn getAttentionMask(): []const u32 { return _.attention_mask.items; }

    pub fn push(
        *_,
        id: u32,
        token: string,
        offsets: Offsets,
        type_id: u32,
        word_id: u32?,
        is_special: bool,
        attention: u32,
    ): !void {
        const dup = unsafe { _.alloc.dupe(u8, token) }?;
        errdefer { unsafe { _.alloc.free(dup); } }
        _.ids.append(_.alloc, id)?;
        _.type_ids.append(_.alloc, type_id)?;
        _.tokens.append(_.alloc, dup)?;
        _.words.append(_.alloc, word_id)?;
        _.offsets.append(_.alloc, offsets)?;
        _.special_tokens_mask.append(_.alloc, if (is_special) 1 else 0)?;
        _.attention_mask.append(_.alloc, attention)?;
    }

    pub fn setTypeIds(*_, type_id: u32) {
        let i: usize = 0;
        while (i < _.type_ids.items.len) {
            _.type_ids.items[i] = type_id;
            i += 1;
        }
    }

    pub fn setSequenceId(*_, seq_id: usize): !void {
        _.sequence_ranges.clearRetainingCapacity();
        if (_.ids.items.len > 0) {
            _.sequence_ranges.append(_.alloc, SequenceRange{
                seq_id: seq_id,
                start: 0,
                end: _.ids.items.len,
            })?;
        }
    }

    pub fn nSequences(): usize {
        if (_.sequence_ranges.items.len == 0) {
            return if (_.ids.items.len > 0) 1 else 0;
        }
        return _.sequence_ranges.items.len;
    }

    // Merge another Encoding onto the end of this one (optionally shifting offsets)
    pub fn mergeWith(*_, other: *const Encoding, growing_offsets: bool): !void {
        const prev_len = _.ids.items.len;
        let offset_shift: usize = 0;
        if (growing_offsets && _.offsets.items.len > 0) {
            offset_shift = _.offsets.items[_.offsets.items.len - 1].end;
        }
        let i: usize = 0;
        while (i < other.ids.items.len) {
            const off = if (growing_offsets) other.offsets.items[i].shift(offset_shift) else other.offsets.items[i];
            _.push(
                other.ids.items[i],
                other.tokens.items[i],
                off,
                other.type_ids.items[i],
                other.words.items[i],
                other.special_tokens_mask.items[i] != 0,
                other.attention_mask.items[i],
            )?;
            i += 1;
        }
        let r: usize = 0;
        while (r < other.sequence_ranges.items.len) {
            const sr = other.sequence_ranges.items[r];
            _.sequence_ranges.append(_.alloc, SequenceRange{
                seq_id: sr.seq_id,
                start: sr.start + prev_len,
                end: sr.end + prev_len,
            })?;
            r += 1;
        }
    }

    // Pad this Encoding to `target_length` on either Left or Right
    pub fn pad(
        *_,
        target_length: usize,
        pad_id: u32,
        pad_type_id: u32,
        pad_token: string,
        direction: PaddingDirection,
    ): !void {
        const cur_len = _.ids.items.len;
        if (cur_len >= target_length) {
            return;
        }
        const pad_count = target_length - cur_len;
        if (direction == .Right) {
            let k: usize = 0;
            while (k < pad_count) {
                _.push(pad_id, pad_token, Offsets.init(0, 0), pad_type_id, null, true, 0)?;
                k += 1;
            }
            return;
        }
        // Left padding: rebuild arrays with padding prefix
        let new_enc = Encoding.withCapacity(_.alloc, target_length)?;
        errdefer new_enc.deinit();
        let k: usize = 0;
        while (k < pad_count) {
            new_enc.push(pad_id, pad_token, Offsets.init(0, 0), pad_type_id, null, true, 0)?;
            k += 1;
        }
        let i: usize = 0;
        while (i < cur_len) {
            new_enc.push(
                _.ids.items[i],
                _.tokens.items[i],
                _.offsets.items[i],
                _.type_ids.items[i],
                _.words.items[i],
                _.special_tokens_mask.items[i] != 0,
                _.attention_mask.items[i],
            )?;
            i += 1;
        }
        let r: usize = 0;
        while (r < _.sequence_ranges.items.len) {
            const sr = _.sequence_ranges.items[r];
            new_enc.sequence_ranges.append(_.alloc, SequenceRange{
                seq_id: sr.seq_id,
                start: sr.start + pad_count,
                end: sr.end + pad_count,
            })?;
            r += 1;
        }
        _.deinit();
        _.* = new_enc;
    }

    // Truncate this Encoding to `max_len` with optional `stride` overflow chunks
    pub fn truncate(*_, max_len: usize, stride: usize, direction: TruncationDirection): !void {
        const cur_len = _.ids.items.len;
        if (max_len >= cur_len) {
            return;
        }
        if (max_len == 0) {
            _.deinit();
            _.* = Encoding.init(_.alloc);
            return;
        }
        const eff_stride = if (stride >= max_len) 0 else stride;
        const step = max_len - eff_stride;

        if (direction == .Right) {
            // Collect overflow windows
            let start = step;
            while (start < cur_len && step > 0) {
                const end = if (start + max_len < cur_len) start + max_len else cur_len;
                let ov = _.sliceEncoding(_.alloc, start, end)?;
                _.overflowing.append(_.alloc, ov)?;
                if (end == cur_len) { break; }
                start += step;
            }
            // Shrink primary encoding to [0..max_len)
            let i = max_len;
            while (i < cur_len) {
                if (_.tokens.items[i].len > 0) {
                    unsafe { _.alloc.free(_.tokens.items[i]); }
                }
                i += 1;
            }
            _.ids.shrinkRetainingCapacity(max_len);
            _.type_ids.shrinkRetainingCapacity(max_len);
            _.tokens.shrinkRetainingCapacity(max_len);
            _.words.shrinkRetainingCapacity(max_len);
            _.offsets.shrinkRetainingCapacity(max_len);
            _.special_tokens_mask.shrinkRetainingCapacity(max_len);
            _.attention_mask.shrinkRetainingCapacity(max_len);
            return;
        }
        // Left truncation: keep last `max_len` tokens
        const keep_start = cur_len - max_len;
        let kept = _.sliceEncoding(_.alloc, keep_start, cur_len)?;
        _.deinit();
        _.* = kept;
    }

    pub fn sliceEncoding(alloc: std.mem.Allocator, start: usize, end: usize): !Encoding {
        if (start > end || end > _.ids.items.len) {
            return TokErr.InvalidRange;
        }
        let out = Encoding.withCapacity(alloc, end - start)?;
        errdefer out.deinit();
        let i = start;
        while (i < end) {
            out.push(
                _.ids.items[i],
                _.tokens.items[i],
                _.offsets.items[i],
                _.type_ids.items[i],
                _.words.items[i],
                _.special_tokens_mask.items[i] != 0,
                _.attention_mask.items[i],
            )?;
            i += 1;
        }
        return out;
    }

    // Lookup token index containing original byte position `pos`
    pub fn charToToken(pos: usize): usize? {
        let i: usize = 0;
        while (i < _.offsets.items.len) {
            const off = _.offsets.items[i];
            if (_.special_tokens_mask.items[i] == 0 && pos >= off.start && pos < off.end) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    pub fn tokenToChars(token_idx: usize): Offsets? {
        if (token_idx >= _.offsets.items.len) { return null; }
        if (_.special_tokens_mask.items[token_idx] != 0) { return null; }
        return _.offsets.items[token_idx];
    }

    pub fn tokenToWord(token_idx: usize): u32? {
        if (token_idx >= _.words.items.len) { return null; }
        return _.words.items[token_idx];
    }

    pub fn wordToTokens(word_idx: u32): Offsets? {
        let start: usize? = null;
        let end: usize = 0;
        let i: usize = 0;
        while (i < _.words.items.len) {
            if (w := _.words.items[i]) {
                if (w == word_idx) {
                    if (start == null) { start = i; }
                    end = i + 1;
                }
            }
            i += 1;
        }
        if (s := start) {
            return Offsets.init(s, end);
        }
        return null;
    }

    pub fn tokenToSequence(token_idx: usize): usize? {
        if (token_idx >= _.ids.items.len) { return null; }
        if (_.special_tokens_mask.items[token_idx] != 0) { return null; }
        let i: usize = 0;
        while (i < _.sequence_ranges.items.len) {
            const sr = _.sequence_ranges.items[i];
            if (token_idx >= sr.start && token_idx < sr.end) {
                return sr.seq_id;
            }
            i += 1;
        }
        return 0;
    }
}
