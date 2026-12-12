// Heap-accelerated BPE Parity Trainer, Chat Template Special Token Presets, and Prompt Budget Clipper
// Ported from crates.io/tokenizers@0.23.2 src/models/bpe/parity_trainer.rs & utils
const std = @import("std");
import { TokErr, Offsets, decodeUtf8Char } from "./types.cp";
import { BPE, MergeKey, MergeVal } from "./bpe.cp";
import { Tokenizer } from "./tokenizer.cp";

pub struct HeapPairItem {
    pub count: u64;
    pub pair_key: u64;
}

// Binary Max-Heap for O(log N) top-pair selection in BPE training
pub struct PairMaxHeap {
    pub alloc: std.mem.Allocator;
    pub items: std.ArrayListUnmanaged(HeapPairItem);

    pub static fn init(alloc: std.mem.Allocator): PairMaxHeap {
        return PairMaxHeap{
            alloc: alloc,
            items: std.ArrayListUnmanaged(HeapPairItem).empty,
        };
    }

    pub fn deinit(*_) {
        _.items.deinit(_.alloc);
    }

    pub fn len(): usize { return _.items.items.len; }
    pub fn isEmpty(): bool { return _.items.items.len == 0; }

    static fn greater(a: HeapPairItem, b: HeapPairItem): bool {
        if (a.count != b.count) {
            return a.count > b.count;
        }
        // Deterministic tie-breaking: smaller pair_key wins
        return a.pair_key < b.pair_key;
    }

    pub fn push(*_, item: HeapPairItem): !void {
        _.items.append(_.alloc, item)?;
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (PairMaxHeap.greater(_.items.items[idx], _.items.items[parent])) {
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[parent];
                _.items.items[parent] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    pub fn pop(*_): HeapPairItem? {
        if (_.items.items.len == 0) { return null; }
        const top = _.items.items[0];
        const last = _.items.pop() orelse unreachable;
        if (_.items.items.len > 0) {
            _.items.items[0] = last;
            let idx: usize = 0;
            const n = _.items.items.len;
            while (true) {
                const left = idx * 2 + 1;
                const right = left + 1;
                let best = idx;
                if (left < n && PairMaxHeap.greater(_.items.items[left], _.items.items[best])) {
                    best = left;
                }
                if (right < n && PairMaxHeap.greater(_.items.items[right], _.items.items[best])) {
                    best = right;
                }
                if (best == idx) { break; }
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[best];
                _.items.items[best] = tmp;
                idx = best;
            }
        }
        return top;
    }
}

// Parity BPE trainer with alphabet limit, initial alphabet, and heap-driven deterministic merge order
pub struct BpeParityTrainer {
    pub vocab_size: usize = 30000;
    pub min_frequency: u64 = 2;
    pub limit_alphabet: usize? = null;
    pub special_tokens: []const string = &.{};
    pub initial_alphabet: []const string = &.{};

    pub static fn init(vocab_size: usize, min_frequency: u64): BpeParityTrainer {
        return BpeParityTrainer{
            vocab_size: vocab_size,
            min_frequency: min_frequency,
        };
    }

    pub fn train(alloc: std.mem.Allocator, words: []const string): !BPE {
        let model = BPE.init(alloc);
        errdefer model.deinit();
        let next_id: u32 = 0;

        // 1. Register special tokens & initial alphabet
        let i: usize = 0;
        while (i < _.special_tokens.len) {
            if (!model.vocab.contains(_.special_tokens[i])) {
                model.addVocabToken(_.special_tokens[i], next_id)?;
                next_id += 1;
            }
            i += 1;
        }
        i = 0;
        while (i < _.initial_alphabet.len) {
            if (!model.vocab.contains(_.initial_alphabet[i])) {
                model.addVocabToken(_.initial_alphabet[i], next_id)?;
                next_id += 1;
            }
            i += 1;
        }

        // 2. Count word frequencies
        let word_counts = std.StringHashMapUnmanaged(u64).empty;
        defer word_counts.deinit(alloc);
        i = 0;
        while (i < words.len) {
            if (words[i].len > 0) {
                const gop = word_counts.getOrPut(alloc, words[i])?;
                if (gop.found_existing) { gop.value_ptr.* += 1; } else { gop.value_ptr.* = 1; }
            }
            i += 1;
        }

        // 3. Encode words into symbol ID sequences
        let seqs = std.ArrayListUnmanaged(std.ArrayListUnmanaged(u32)).empty;
        defer {
            let k: usize = 0;
            while (k < seqs.items.len) { seqs.items[k].deinit(alloc); k += 1; }
            seqs.deinit(alloc);
        }
        let counts = std.ArrayListUnmanaged(u64).empty;
        defer counts.deinit(alloc);

        let w_it = word_counts.iterator();
        while (entry := w_it.next()) {
            const w = entry.key_ptr.*;
            const cnt = entry.value_ptr.*;
            let seq = std.ArrayListUnmanaged(u32).empty;
            let pos: usize = 0;
            while (pos < w.len) {
                const dc = decodeUtf8Char(w[pos..]);
                const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                const ch = w[pos..(pos + step)];
                let cid: u32 = 0;
                if (ex := model.vocab.get(ch)) {
                    cid = ex;
                } else {
                    if (lim := _.limit_alphabet) {
                        if (model.getVocabSize() >= lim) {
                            pos += step;
                            continue;
                        }
                    }
                    cid = next_id;
                    model.addVocabToken(ch, cid)?;
                    next_id += 1;
                }
                seq.append(alloc, cid)?;
                pos += step;
            }
            if (seq.items.len > 0) {
                seqs.append(alloc, seq)?;
                counts.append(alloc, cnt)?;
            } else {
                seq.deinit(alloc);
            }
        }

        // 4. Build initial pair frequency map and push into MaxHeap
        let pair_counts = std.AutoHashMapUnmanaged(u64, u64).empty;
        defer pair_counts.deinit(alloc);
        let heap = PairMaxHeap.init(alloc);
        defer heap.deinit();

        let si: usize = 0;
        while (si < seqs.items.len) {
            const seq = seqs.items[si].items;
            const cnt = counts.items[si];
            let j: usize = 0;
            while (j + 1 < seq.len) {
                const pk = (MergeKey{ a: seq[j], b: seq[j + 1] }).pack();
                const gop = pair_counts.getOrPut(alloc, pk)?;
                if (gop.found_existing) { gop.value_ptr.* += cnt; } else { gop.value_ptr.* = cnt; }
                j += 1;
            }
            si += 1;
        }
        let p_it = pair_counts.iterator();
        while (pe := p_it.next()) {
            if (pe.value_ptr.* >= _.min_frequency) {
                heap.push(HeapPairItem{ count: pe.value_ptr.*, pair_key: pe.key_ptr.* })?;
            }
        }

        // 5. Lazy-deletion MaxHeap BPE merge loop
        let rank: u32 = 0;
        while (model.getVocabSize() < _.vocab_size) {
            let chosen_opt: HeapPairItem? = null;
            while (top := heap.pop()) {
                const actual = pair_counts.get(top.pair_key) orelse 0;
                if (actual != top.count) {
                    if (actual >= _.min_frequency) {
                        heap.push(HeapPairItem{ count: actual, pair_key: top.pair_key })?;
                    }
                    continue;
                }
                if (actual < _.min_frequency) {
                    break;
                }
                chosen_opt = top;
                break;
            }
            const chosen = chosen_opt orelse break;

            const id_a = (chosen.pair_key >> 32) as u32;
            const id_b = (chosen.pair_key & 0xffffffff) as u32;
            const str_a = model.idToToken(id_a) orelse break;
            const str_b = model.idToToken(id_b) orelse break;
            let merged_str = alloc.alloc(u8, str_a.len + str_b.len)?;
            defer alloc.free(merged_str);
            @memcpy(merged_str[0..str_a.len], str_a);
            @memcpy(merged_str[str_a.len..], str_b);

            const new_id = next_id;
            model.addVocabToken(merged_str, new_id)?;
            next_id += 1;
            model.merges.put(alloc, chosen.pair_key, MergeVal{ rank: rank, new_id: new_id })?;
            rank += 1;
            pair_counts.put(alloc, chosen.pair_key, 0)?;

            // Update affected word sequences and incrementally update neighbor pair counts
            let dirty_pairs = std.AutoHashMapUnmanaged(u64, bool).empty;
            defer dirty_pairs.deinit(alloc);

            si = 0;
            while (si < seqs.items.len) {
                const seq = &seqs.items[si];
                const cnt = counts.items[si];
                if (seq.items.len >= 2) {
                    let r: usize = 0;
                    let w: usize = 0;
                    let changed = false;
                    while (r < seq.items.len) {
                        if (r + 1 < seq.items.len && seq.items[r] == id_a && seq.items[r + 1] == id_b) {
                            if (w > 0) {
                                const prev_id = seq.items[w - 1];
                                const old_left = (MergeKey{ a: prev_id, b: id_a }).pack();
                                const new_left = (MergeKey{ a: prev_id, b: new_id }).pack();
                                decPairCount(&pair_counts, old_left, cnt);
                                incPairCount(alloc, &pair_counts, new_left, cnt)?;
                                dirty_pairs.put(alloc, new_left, true)?;
                            }
                            if (r + 2 < seq.items.len) {
                                const next_id_sym = seq.items[r + 2];
                                const old_right = (MergeKey{ a: id_b, b: next_id_sym }).pack();
                                const new_right = (MergeKey{ a: new_id, b: next_id_sym }).pack();
                                decPairCount(&pair_counts, old_right, cnt);
                                incPairCount(alloc, &pair_counts, new_right, cnt)?;
                                dirty_pairs.put(alloc, new_right, true)?;
                            }
                            seq.items[w] = new_id;
                            w += 1;
                            r += 2;
                            changed = true;
                        } else {
                            seq.items[w] = seq.items[r];
                            w += 1;
                            r += 1;
                        }
                    }
                    if (changed) {
                        seq.shrinkRetainingCapacity(w);
                    }
                }
                si += 1;
            }

            let d_it = dirty_pairs.keyIterator();
            while (dk := d_it.next()) {
                const cur_cnt = pair_counts.get(dk.*) orelse 0;
                if (cur_cnt >= _.min_frequency) {
                    heap.push(HeapPairItem{ count: cur_cnt, pair_key: dk.* })?;
                }
            }
        }
        return model;
    }
}

fn decPairCount(map: *std.AutoHashMapUnmanaged(u64, u64), key: u64, delta: u64) {
    if (ptr := map.getPtr(key)) {
        if (ptr.* > delta) {
            ptr.* -= delta;
        } else {
            ptr.* = 0;
        }
    }
}

fn incPairCount(alloc: std.mem.Allocator, map: *std.AutoHashMapUnmanaged(u64, u64), key: u64, delta: u64): !void {
    const gop = map.getOrPut(alloc, key)?;
    if (gop.found_existing) {
        gop.value_ptr.* += delta;
    } else {
        gop.value_ptr.* = delta;
    }
}

// Standard LLM special token presets (ChatML, Llama-3, BERT, RoBERTa)
pub const CHATML_SPECIAL_TOKENS: [3]string = [ "<|im_start|>", "<|im_end|>", "<|endoftext|>" ];
pub const LLAMA3_SPECIAL_TOKENS: [5]string = [
    "<|begin_of_text|>", "<|end_of_text|>", "<|start_header_id|>", "<|end_header_id|>", "<|eot_id|>",
];
pub const BERT_SPECIAL_TOKENS: [5]string = [ "[PAD]", "[UNK]", "[CLS]", "[SEP]", "[MASK]" ];
pub const ROBERTA_SPECIAL_TOKENS: [4]string = [ "<s>", "<pad>", "</s>", "<unk>" ];

// Format a ChatML message turn: "<|im_start|>{role}\n{content}<|im_end|>\n"
pub fn formatChatMlTurn(alloc: std.mem.Allocator, role: string, content: string): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "<|im_start|>")?;
    out.appendSlice(alloc, role)?;
    out.append(alloc, '\n')?;
    out.appendSlice(alloc, content)?;
    out.appendSlice(alloc, "<|im_end|>\n")?;
    return out.toOwnedSlice(alloc);
}

// Estimate token count and clip a text to fit within `max_tokens` using a Tokenizer
pub fn clipToTokenBudget(
    alloc: std.mem.Allocator,
    tok: *const Tokenizer,
    text: string,
    max_tokens: usize,
): ![]u8 {
    let enc = tok.encode(alloc, text, false)?;
    defer enc.deinit();
    if (enc.len() <= max_tokens) {
        return alloc.dupe(u8, text);
    }
    if (max_tokens == 0) {
        return alloc.alloc(u8, 0);
    }
    const last_off = enc.offsets.items[max_tokens - 1];
    const cut = if (last_off.end <= text.len) last_off.end else text.len;
    return alloc.dupe(u8, text[0..cut]);
}
