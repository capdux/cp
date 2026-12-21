// Byte-Pair Encoding (BPE) model, Word doubly-linked symbol list, MergeMap, and BpeTrainer
// Ported from crates.io/tokenizers@0.23.2 src/models/bpe/{model,word,trainer}.rs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { TokErr, Offsets, Token, decodeUtf8Char, fnv1a64 } from "./types.cp";

pub struct Symbol {
    pub c: u32;
    pub prev: i32;
    pub next: i32;
    pub len: usize;

    pub fn mergeWith(*_, other: *const Symbol, new_c: u32) {
        _.c = new_c;
        _.len += other.len;
        _.next = other.next;
    }
}

pub struct MergeKey {
    pub a: u32;
    pub b: u32;

    pub fn pack(): u64 {
        return ((_.a as u64) << 32) | (_.b as u64);
    }
}

pub struct MergeVal {
    pub rank: u32;
    pub new_id: u32;
}

pub struct BpeWord {
    pub alloc: std.mem.Allocator;
    pub symbols: std.ArrayListUnmanaged(Symbol);

    pub static fn init(alloc: std.mem.Allocator): BpeWord {
        return BpeWord{
            alloc: alloc,
            symbols: std.ArrayListUnmanaged(Symbol).empty,
        };
    }

    pub fn deinit(*_) {
        _.symbols.deinit(_.alloc);
    }

    pub fn add(*_, c: u32, byte_len: usize): !void {
        const idx = _.symbols.items.len as i32;
        const prev: i32 = if (idx == 0) -1 else idx - 1;
        if (idx > 0) {
            _.symbols.items[(idx - 1) as usize].next = idx;
        }
        _.symbols.append(_.alloc, Symbol{
            c: c,
            prev: prev,
            next: -1,
            len: byte_len,
        })?;
    }

    // Iteratively merge lowest-rank adjacent symbol pairs according to `merges`
    pub fn mergeAll(*_, merges: *const std.AutoHashMapUnmanaged(u64, MergeVal)) {
        if (_.symbols.items.len < 2) {
            return;
        }
        while (true) {
            let best_rank: u32 = 0xffffffff;
            let best_new_id: u32 = 0;
            let best_pos: i32 = -1;

            let cur: i32 = 0;
            while (cur >= 0) {
                const sym = _.symbols.items[cur as usize];
                if (sym.next < 0) { break; }
                const nxt = _.symbols.items[sym.next as usize];
                const key = (MergeKey{ a: sym.c, b: nxt.c }).pack();
                if (mv := merges.get(key)) {
                    if (mv.rank < best_rank) {
                        best_rank = mv.rank;
                        best_new_id = mv.new_id;
                        best_pos = cur;
                    }
                }
                cur = sym.next;
            }
            if (best_pos < 0) {
                break;
            }
            // Apply all non-overlapping occurrences of the best pair in left-to-right pass
            const target_a = _.symbols.items[best_pos as usize].c;
            const target_next_idx = _.symbols.items[best_pos as usize].next;
            const target_b = _.symbols.items[target_next_idx as usize].c;
            let scan: i32 = best_pos;
            while (scan >= 0) {
                let s_cur = &_.symbols.items[scan as usize];
                if (s_cur.next < 0) { break; }
                const n_idx = s_cur.next;
                let s_nxt = &_.symbols.items[n_idx as usize];
                if (s_cur.c == target_a && s_nxt.c == target_b) {
                    s_cur.mergeWith(s_nxt, best_new_id);
                    if (s_cur.next >= 0) {
                        _.symbols.items[s_cur.next as usize].prev = scan;
                    }
                    // Mark merged node as detached
                    s_nxt.len = 0;
                    scan = s_cur.next;
                } else {
                    scan = n_idx;
                }
            }
        }
    }
}

pub struct BPE {
    pub alloc: std.mem.Allocator;
    pub vocab: std.StringHashMapUnmanaged(u32);
    pub vocab_r: std.AutoHashMapUnmanaged(u32, []u8);
    pub merges: std.AutoHashMapUnmanaged(u64, MergeVal);
    pub unk_token: ([]u8)? = null;
    pub continuing_subword_prefix: ([]u8)? = null;
    pub end_of_word_suffix: ([]u8)? = null;
    pub fuse_unk: bool = false;
    pub byte_fallback: bool = false;
    pub ignore_merges: bool = false;

    pub static fn init(alloc: std.mem.Allocator): BPE {
        return BPE{
            alloc: alloc,
            vocab: std.StringHashMapUnmanaged(u32).empty,
            vocab_r: std.AutoHashMapUnmanaged(u32, []u8).empty,
            merges: std.AutoHashMapUnmanaged(u64, MergeVal).empty,
        };
    }

    pub fn deinit(*_) {
        let it = _.vocab_r.valueIterator();
        while (ptr := it.next()) {
            unsafe { _.alloc.free(ptr.*); }
        }
        _.vocab.deinit(_.alloc);
        _.vocab_r.deinit(_.alloc);
        _.merges.deinit(_.alloc);
        if (u := _.unk_token) { unsafe { _.alloc.free(u); } }
        if (p := _.continuing_subword_prefix) { unsafe { _.alloc.free(p); } }
        if (s := _.end_of_word_suffix) { unsafe { _.alloc.free(s); } }
    }

    pub fn addVocabToken(*_, token: string, id: u32): !void {
        if (_.vocab.contains(token)) {
            return;
        }
        const dup = unsafe { _.alloc.dupe(u8, token) }?;
        errdefer { unsafe { _.alloc.free(dup); } }
        _.vocab.put(_.alloc, dup, id)?;
        _.vocab_r.put(_.alloc, id, dup)?;
    }

    pub fn addMerge(*_, a: string, b: string, rank: u32): !void {
        const id_a = _.vocab.get(a) orelse return TokErr.TokenNotFound;
        const id_b = _.vocab.get(b) orelse return TokErr.TokenNotFound;
        let merged = unsafe { _.alloc.alloc(u8, a.len + b.len) }?;
        defer { unsafe { _.alloc.free(merged); } }
        @memcpy(merged[0..a.len], a);
        @memcpy(merged[a.len..], b);
        const new_id = _.vocab.get(merged) orelse return TokErr.TokenNotFound;
        const key = (MergeKey{ a: id_a, b: id_b }).pack();
        _.merges.put(_.alloc, key, MergeVal{ rank: rank, new_id: new_id })?;
    }

    pub fn setUnkToken(*_, unk: string): !void {
        if (old := _.unk_token) { unsafe { _.alloc.free(old); } }
        _.unk_token = unsafe { _.alloc.dupe(u8, unk) }?;
    }

    pub fn setEndOfWordSuffix(*_, suffix: string): !void {
        if (old := _.end_of_word_suffix) { unsafe { _.alloc.free(old); } }
        _.end_of_word_suffix = unsafe { _.alloc.dupe(u8, suffix) }?;
    }

    pub fn tokenToId(token: string): u32? {
        return _.vocab.get(token);
    }

    pub fn idToToken(id: u32): string? {
        if (s := _.vocab_r.get(id)) {
            return s;
        }
        return null;
    }

    pub fn getVocabSize(): usize {
        return _.vocab.count();
    }

    pub fn tokenize(alloc: std.mem.Allocator, sequence: string): ![]Token {
        if (sequence.len == 0) {
            return unsafe { alloc.alloc(Token, 0) };
        }
        // Fast path: ignore_merges checks whole word directly
        if (_.ignore_merges) {
            if (whole_id := _.vocab.get(sequence)) {
                let out = unsafe { alloc.alloc(Token, 1) }?;
                out[0] = Token.init(whole_id, unsafe { alloc.dupe(u8, sequence) }?, Offsets.init(0, sequence.len));
                return out;
            }
        }

        let word = BpeWord.init(alloc);
        defer word.deinit();

        let i: usize = 0;
        let pending_unk_len: usize = 0;
        let unk_id_opt: u32? = null;
        if (u := _.unk_token) {
            unk_id_opt = _.vocab.get(u);
        }

        while (i < sequence.len) {
            const dc = decodeUtf8Char(sequence[i..]);
            const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            const is_last = (i + step) >= sequence.len;
            const ch_slice = sequence[i..(i + step)];

            let id_opt: u32? = null;
            if (is_last) {
                if (suf := _.end_of_word_suffix) {
                    let tmp = unsafe { alloc.alloc(u8, step + suf.len) }?;
                    defer { unsafe { alloc.free(tmp); } }
                    @memcpy(tmp[0..step], ch_slice);
                    @memcpy(tmp[step..], suf);
                    id_opt = _.vocab.get(tmp);
                }
            }
            if (id_opt == null) {
                id_opt = _.vocab.get(ch_slice);
            }

            if (tid := id_opt) {
                if (pending_unk_len > 0) {
                    if (uid := unk_id_opt) {
                        word.add(uid, pending_unk_len)?;
                    }
                    pending_unk_len = 0;
                }
                word.add(tid, step)?;
            } else if (_.byte_fallback) {
                // Emit <0xNN> byte fallback tokens for each byte in the codepoint
                let b_idx: usize = 0;
                while (b_idx < step) {
                    let hex_tok: [6]u8 = [ '<', '0', 'x', '0', '0', '>' ];
                    const hex_digits = "0123456789ABCDEF";
                    const bv = sequence[i + b_idx];
                    hex_tok[3] = hex_digits[(bv >> 4) as usize];
                    hex_tok[4] = hex_digits[(bv & 0x0f) as usize];
                    if (bid := _.vocab.get(&hex_tok)) {
                        word.add(bid, 1)?;
                    } else if (uid := unk_id_opt) {
                        word.add(uid, 1)?;
                    }
                    b_idx += 1;
                }
            } else if (_.fuse_unk) {
                pending_unk_len += step;
            } else {
                if (uid := unk_id_opt) {
                    word.add(uid, step)?;
                } else {
                    return TokErr.MissingUnkToken;
                }
            }
            i += step;
        }
        if (pending_unk_len > 0) {
            if (uid := unk_id_opt) {
                word.add(uid, pending_unk_len)?;
            }
        }

        word.mergeAll(&_.merges);

        let result = std.ArrayListUnmanaged(Token).empty;
        errdefer result.deinit(alloc);
        let cur: i32 = 0;
        let offset: usize = 0;
        while (cur >= 0 && (cur as usize) < word.symbols.items.len) {
            const sym = word.symbols.items[cur as usize];
            if (sym.len > 0) {
                const tok_str = _.idToToken(sym.c) orelse "";
                const dup = unsafe { alloc.dupe(u8, tok_str) }?;
                result.append(alloc, Token.init(sym.c, dup, Offsets.init(offset, offset + sym.len)))?;
                offset += sym.len;
            }
            cur = sym.next;
        }
        return result.toOwnedSlice(alloc);
    }
}

// BPE Trainer: learns vocabulary and merge rules from a corpus of words
pub struct BpeTrainer {
    pub vocab_size: usize = 30000;
    pub min_frequency: u64 = 2;
    pub special_tokens: []const string = &.{},
    pub end_of_word_suffix: string? = null;

    pub static fn init(vocab_size: usize, min_frequency: u64): BpeTrainer {
        return BpeTrainer{
            vocab_size: vocab_size,
            min_frequency: min_frequency,
        };
    }

    // Train a BPE model from whitespace-separated word corpus
    pub fn train(alloc: std.mem.Allocator, words: []const string): !BPE {
        let model = BPE.init(alloc);
        errdefer model.deinit();
        if (suf := _.end_of_word_suffix) {
            model.setEndOfWordSuffix(suf)?;
        }

        let next_id: u32 = 0;
        // 1. Add special tokens first
        let sp_i: usize = 0;
        while (sp_i < _.special_tokens.len) {
            if (!model.vocab.contains(_.special_tokens[sp_i])) {
                model.addVocabToken(_.special_tokens[sp_i], next_id)?;
                next_id += 1;
            }
            sp_i += 1;
        }

        // 2. Count word frequencies & collect initial character alphabet
        let word_counts = std.StringHashMapUnmanaged(u64).empty;
        defer word_counts.deinit(alloc);
        let wi: usize = 0;
        while (wi < words.len) {
            const w = words[wi];
            if (w.len > 0) {
                const gop = word_counts.getOrPut(alloc, w)?;
                if (gop.found_existing) {
                    gop.value_ptr.* += 1;
                } else {
                    gop.value_ptr.* = 1;
                }
            }
            wi += 1;
        }

        // Build tokenized word sequences (lists of symbol IDs)
        let seqs = std.ArrayListUnmanaged(std.ArrayListUnmanaged(u32)).empty;
        defer {
            let si: usize = 0;
            while (si < seqs.items.len) {
                seqs.items[si].deinit(alloc);
                si += 1;
            }
            seqs.deinit(alloc);
        }
        let counts = ManagedVec<u64>.init(alloc);

        let w_it = word_counts.iterator();
        while (entry := w_it.next()) {
            const w = entry.key_ptr.*;
            const cnt = entry.value_ptr.*;
            let seq = ManagedVec<u32>.init(alloc);
            let pos: usize = 0;
            while (pos < w.len) {
                const dc = decodeUtf8Char(w[pos..]);
                const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                const ch = w[pos..(pos + step)];
                let cid: u32 = 0;
                if (existing := model.vocab.get(ch)) {
                    cid = existing;
                } else {
                    cid = next_id;
                    model.addVocabToken(ch, cid)?;
                    next_id += 1;
                }
                seq.push(cid)?;
                pos += step;
            }
            seqs.append(alloc, seq)?;
            counts.push(cnt)?;
        }

        // 3. Iteratively find most frequent adjacent pair and merge
        let rank: u32 = 0;
        while (model.getVocabSize() < _.vocab_size) {
            let pair_counts = std.AutoHashMapUnmanaged(u64, u64).empty;
            defer pair_counts.deinit(alloc);

            let si: usize = 0;
            while (si < seqs.items.len) {
                const seq = seqs.items[si].items;
                const cnt = counts.items[si];
                if (seq.len >= 2) {
                    let j: usize = 0;
                    while (j + 1 < seq.len) {
                        const pk = (MergeKey{ a: seq[j], b: seq[j + 1] }).pack();
                        const gop = pair_counts.getOrPut(alloc, pk)?;
                        if (gop.found_existing) {
                            gop.value_ptr.* += cnt;
                        } else {
                            gop.value_ptr.* = cnt;
                        }
                        j += 1;
                    }
                }
                si += 1;
            }

            let best_pair: u64 = 0;
            let best_count: u64 = 0;
            let p_it = pair_counts.iterator();
            while (pe := p_it.next()) {
                if (pe.value_ptr.* > best_count) {
                    best_count = pe.value_ptr.*;
                    best_pair = pe.key_ptr.*;
                }
            }
            if (best_count < _.min_frequency) {
                break;
            }

            const id_a = (best_pair >> 32) as u32;
            const id_b = (best_pair & 0xffffffff) as u32;
            const str_a = model.idToToken(id_a) orelse break;
            const str_b = model.idToToken(id_b) orelse break;
            let merged_str = unsafe { alloc.alloc(u8, str_a.len + str_b.len) }?;
            defer { unsafe { alloc.free(merged_str); } }
            @memcpy(merged_str[0..str_a.len], str_a);
            @memcpy(merged_str[str_a.len..], str_b);

            const new_id = next_id;
            model.addVocabToken(merged_str, new_id)?;
            next_id += 1;
            model.merges.put(alloc, best_pair, MergeVal{ rank: rank, new_id: new_id })?;
            rank += 1;

            // Replace pair in all word sequences
            si = 0;
            while (si < seqs.items.len) {
                const seq = &seqs.items[si];
                if (seq.items.len >= 2) {
                    let read_i: usize = 0;
                    let write_i: usize = 0;
                    while (read_i < seq.items.len) {
                        if (read_i + 1 < seq.items.len && seq.items[read_i] == id_a && seq.items[read_i + 1] == id_b) {
                            seq.items[write_i] = new_id;
                            write_i += 1;
                            read_i += 2;
                        } else {
                            seq.items[write_i] = seq.items[read_i];
                            write_i += 1;
                            read_i += 1;
                        }
                    }
                    seq.shrinkRetainingCapacity(write_i);
                }
                si += 1;
            }
        }
        return model;
    }
}
