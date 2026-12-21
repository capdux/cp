// HuggingFace `tokenizer.json` v1.0 serializer/deserializer, vocab.json codec, and StreamingDecoder / LruTokenCache
const std = @import("std");
import { TokErr, Offsets, Token, AddedToken, decodeUtf8Char, fnv1a64 } from "./types.cp";
import { Encoding } from "./encoding.cp";
import { BPE } from "./bpe.cp";
import { WordPiece, WordLevel } from "./wordpiece.cp";
import { Unigram } from "./unigram.cp";
import { Tokenizer, ModelKind } from "./tokenizer.cp";

// Append a JSON-escaped string literal (with surrounding quotes) to `out`
pub fn appendJsonString(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        switch (c) {
            '"' => out.appendSlice(alloc, "\\\"")?,
            '\\' => out.appendSlice(alloc, "\\\\")?,
            '\n' => out.appendSlice(alloc, "\\n")?,
            '\r' => out.appendSlice(alloc, "\\r")?,
            '\t' => out.appendSlice(alloc, "\\t")?,
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    const esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(c >> 4) as usize], hex[(c & 0x0f) as usize] ];
                    out.appendSlice(alloc, &esc)?;
                } else {
                    out.append(alloc, c)?;
                }
            },
        }
        i += 1;
    }
    out.append(alloc, '"')?;
}

fn appendU64Dec(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [24]u8 = [0; 24];
    let pos: usize = 24;
    let tmp = v;
    if (tmp == 0) {
        out.append(alloc, '0')?;
        return;
    }
    while (tmp > 0) {
        pos -= 1;
        buf[pos] = ('0' as u8) + ((tmp % 10) as u8);
        tmp /= 10;
    }
    out.appendSlice(alloc, buf[pos..24])?;
}

// Serialize a Tokenizer into HuggingFace `tokenizer.json` v1.0 format
pub fn tokenizerToJson(alloc: std.mem.Allocator, tok: *const Tokenizer): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    out.appendSlice(alloc, "{\"version\":\"1.0\",\"truncation\":")?;
    if (tr := tok.truncation) {
        out.appendSlice(alloc, "{\"max_length\":")?;
        appendU64Dec(alloc, &out, tr.max_length as u64)?;
        out.appendSlice(alloc, ",\"stride\":")?;
        appendU64Dec(alloc, &out, tr.stride as u64)?;
        out.append(alloc, '}')?;
    } else {
        out.appendSlice(alloc, "null")?;
    }

    out.appendSlice(alloc, ",\"padding\":")?;
    if (pad := tok.padding) {
        out.appendSlice(alloc, "{\"pad_id\":")?;
        appendU64Dec(alloc, &out, pad.pad_id as u64)?;
        out.appendSlice(alloc, ",\"pad_token\":")?;
        appendJsonString(alloc, &out, pad.pad_token)?;
        out.append(alloc, '}')?;
    } else {
        out.appendSlice(alloc, "null")?;
    }

    // Added tokens
    out.appendSlice(alloc, ",\"added_tokens\":[")?;
    let ai: usize = 0;
    while (ai < tok.added_vocab.entries.items.len) {
        if (ai > 0) { out.append(alloc, ',')?; }
        const entry = tok.added_vocab.entries.items[ai];
        out.appendSlice(alloc, "{\"id\":")?;
        appendU64Dec(alloc, &out, entry.id as u64)?;
        out.appendSlice(alloc, ",\"content\":")?;
        appendJsonString(alloc, &out, entry.token.content)?;
        out.appendSlice(alloc, ",\"special\":")?;
        out.appendSlice(alloc, if (entry.token.special) "true" else "false")?;
        out.append(alloc, '}')?;
        ai += 1;
    }
    out.appendSlice(alloc, "],\"model\":{\"type\":")?;

    switch (tok.model_kind) {
        .Bpe => {
            out.appendSlice(alloc, "\"BPE\",\"vocab\":{")?;
            if (m := tok.bpe) {
                let first = true;
                let id: u32 = 0;
                const cap = m.getVocabSize();
                while ((id as usize) < cap + 64) {
                    if (t := m.idToToken(id)) {
                        if (!first) { out.append(alloc, ',')?; }
                        appendJsonString(alloc, &out, t)?;
                        out.append(alloc, ':')?;
                        appendU64Dec(alloc, &out, id as u64)?;
                        first = false;
                    }
                    id += 1;
                }
            }
            out.appendSlice(alloc, "}}")?;
        },
        .WordPiece => {
            out.appendSlice(alloc, "\"WordPiece\",\"vocab\":{")?;
            if (m := tok.wordpiece) {
                let first = true;
                let id: u32 = 0;
                const cap = m.getVocabSize();
                while ((id as usize) < cap + 64) {
                    if (t := m.idToToken(id)) {
                        if (!first) { out.append(alloc, ',')?; }
                        appendJsonString(alloc, &out, t)?;
                        out.append(alloc, ':')?;
                        appendU64Dec(alloc, &out, id as u64)?;
                        first = false;
                    }
                    id += 1;
                }
            }
            out.appendSlice(alloc, "}}")?;
        },
        .WordLevel => {
            out.appendSlice(alloc, "\"WordLevel\",\"vocab\":{")?;
            if (m := tok.wordlevel) {
                let first = true;
                let id: u32 = 0;
                const cap = m.getVocabSize();
                while ((id as usize) < cap + 64) {
                    if (t := m.idToToken(id)) {
                        if (!first) { out.append(alloc, ',')?; }
                        appendJsonString(alloc, &out, t)?;
                        out.append(alloc, ':')?;
                        appendU64Dec(alloc, &out, id as u64)?;
                        first = false;
                    }
                    id += 1;
                }
            }
            out.appendSlice(alloc, "}}")?;
        },
        .Unigram => {
            out.appendSlice(alloc, "\"Unigram\",\"vocab\":[")?;
            if (m := tok.unigram) {
                let i: usize = 0;
                while (i < m.pieces.items.len) {
                    if (i > 0) { out.append(alloc, ',')?; }
                    out.append(alloc, '[')?;
                    appendJsonString(alloc, &out, m.pieces.items[i].token)?;
                    out.append(alloc, ',')?;
                    const sc_i64: i64 = @intFromFloat(m.pieces.items[i].score * 1000.0);
                    if (sc_i64 < 0) {
                        out.append(alloc, '-')?;
                        appendU64Dec(alloc, &out, (-sc_i64) as u64)?;
                    } else {
                        appendU64Dec(alloc, &out, sc_i64 as u64)?;
                    }
                    out.append(alloc, ']')?;
                    i += 1;
                }
            }
            out.appendSlice(alloc, "]}")?;
        },
    }
    out.append(alloc, '}')?;
    return out.toOwnedSlice(alloc);
}

// Streaming incremental UTF-8 token decoder (holds back incomplete multi-byte UTF-8 sequences across tokens)
pub struct StreamingDecoder {
    pub alloc: std.mem.Allocator;
    pub pending_bytes: std.ArrayListUnmanaged(u8);
    pub emitted_tokens: usize = 0;

    pub static fn init(alloc: std.mem.Allocator): StreamingDecoder {
        return StreamingDecoder{
            alloc: alloc,
            pending_bytes: std.ArrayListUnmanaged(u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.pending_bytes.deinit(_.alloc);
    }

    // Feed next decoded token bytes; returns complete valid UTF-8 chunk ready for display
    pub fn step(*_, alloc: std.mem.Allocator, token_bytes: []const u8): ![]u8 {
        _.pending_bytes.appendSlice(_.alloc, token_bytes)?;
        _.emitted_tokens += 1;

        const buf = _.pending_bytes.items;
        let valid_end: usize = 0;
        let i: usize = 0;
        while (i < buf.len) {
            const b0 = buf[i];
            let need: usize = 1;
            if (b0 < 0x80) {
                need = 1;
            } else if ((b0 & 0xe0) == 0xc0) {
                need = 2;
            } else if ((b0 & 0xf0) == 0xe0) {
                need = 3;
            } else if ((b0 & 0xf8) == 0xf0) {
                need = 4;
            } else {
                // Invalid lead byte: emit up to here
                i += 1;
                valid_end = i;
                continue;
            }
            if (i + need > buf.len) {
                break; // Incomplete UTF-8 sequence at tail; wait for next token
            }
            i += need;
            valid_end = i;
        }

        if (valid_end == 0) {
            return unsafe { alloc.alloc(u8, 0) };
        }
        const out = unsafe { alloc.dupe(u8, buf[0..valid_end]) }?;
        const rem = buf.len - valid_end;
        if (rem > 0) {
            std.mem.copyForwards(u8, _.pending_bytes.items[0..rem], buf[valid_end..buf.len]);
        }
        _.pending_bytes.shrinkRetainingCapacity(rem);
        return out;
    }

    pub fn flush(*_, alloc: std.mem.Allocator): ![]u8 {
        const out = unsafe { alloc.dupe(u8, _.pending_bytes.items) }?;
        _.pending_bytes.clearRetainingCapacity();
        return out;
    }
}

// Convert UTF-8 byte offsets in an Encoding into Unicode character indices
pub fn convertByteOffsetsToCharOffsets(
    alloc: std.mem.Allocator,
    original: string,
    byte_offsets: []const Offsets,
): ![]Offsets {
    // Build byte_pos -> char_index lookup table
    let map = unsafe { alloc.alloc(usize, original.len + 1) }?;
    defer { unsafe { alloc.free(map); } }
    let char_idx: usize = 0;
    let i: usize = 0;
    while (i < original.len) {
        const dc = decodeUtf8Char(original[i..]);
        const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
        let k: usize = 0;
        while (k < step && i + k < original.len) {
            map[i + k] = char_idx;
            k += 1;
        }
        i += step;
        char_idx += 1;
    }
    map[original.len] = char_idx;

    let out = unsafe { alloc.alloc(Offsets, byte_offsets.len) }?;
    let j: usize = 0;
    while (j < byte_offsets.len) {
        const bo = byte_offsets[j];
        const s = if (bo.start <= original.len) map[bo.start] else char_idx;
        const e = if (bo.end <= original.len) map[bo.end] else char_idx;
        out[j] = Offsets.init(s, e);
        j += 1;
    }
    return out;
}

// Direct-mapped token cache for accelerating repeated word tokenization (matching utils/cache.rs)
pub struct TokenCacheEntry {
    pub occupied: bool = false;
    pub key_hash: u64 = 0;
    pub key: []u8 = &.{},
    pub ids: []u32 = &.{},
}

pub struct TokenCache {
    pub alloc: std.mem.Allocator;
    pub entries: []TokenCacheEntry;
    pub mask: usize;
    pub hits: u64 = 0;
    pub misses: u64 = 0;

    pub static fn init(alloc: std.mem.Allocator, capacity_pow2: usize): !TokenCache {
        let cap: usize = 64;
        while (cap < capacity_pow2 && cap < (1 << 20)) {
            cap <<= 1;
        }
        let entries = unsafe { alloc.alloc(TokenCacheEntry, cap) }?;
        let i: usize = 0;
        while (i < cap) {
            entries[i] = TokenCacheEntry{};
            i += 1;
        }
        return TokenCache{
            alloc: alloc,
            entries: entries,
            mask: cap - 1,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries[i].occupied) {
                unsafe { _.alloc.free(_.entries[i].key); }
                unsafe { _.alloc.free(_.entries[i].ids); }
            }
            i += 1;
        }
        unsafe { _.alloc.free(_.entries); }
    }

    pub fn get(*_, key: string): ([]const u32)? {
        const kh = fnv1a64(key);
        const slot = (kh as usize) & _.mask;
        const e = &_.entries[slot];
        if (e.occupied && e.key_hash == kh && std.mem.eql(u8, e.key, key)) {
            _.hits += 1;
            return e.ids;
        }
        _.misses += 1;
        return null;
    }

    pub fn put(*_, key: string, ids: []const u32): !void {
        const kh = fnv1a64(key);
        const slot = (kh as usize) & _.mask;
        let e = &_.entries[slot];
        if (e.occupied) {
            unsafe { _.alloc.free(e.key); }
            unsafe { _.alloc.free(e.ids); }
            e.occupied = false;
        }
        const kdup = unsafe { _.alloc.dupe(u8, key) }?;
        errdefer { unsafe { _.alloc.free(kdup); } }
        const idup = unsafe { _.alloc.dupe(u32, ids) }?;
        e.key = kdup;
        e.ids = idup;
        e.key_hash = kh;
        e.occupied = true;
    }
}
