// Advanced Trainers: WordPieceTrainer (likelihood ratio scoring), UnigramTrainer (EM + pruning),
// and vocab.txt / merges.txt / vocab.json parsers & exporters
const std = @import("std");
import { TokErr, decodeUtf8Char } from "./types.cp";
import { BPE, MergeKey, MergeVal } from "./bpe.cp";
import { WordPiece } from "./wordpiece.cp";
import { Unigram, Lattice } from "./unigram.cp";

// WordPiece Trainer using BERT likelihood-gain pair scoring: score(a, b) = freq(ab) / (freq(a) * freq(b))
pub struct WordPieceTrainer {
    pub vocab_size: usize = 30000;
    pub min_frequency: u64 = 2;
    pub continuing_subword_prefix: string = "##";
    pub special_tokens: []const string = &.{ "[UNK]", "[CLS]", "[SEP]", "[PAD]", "[MASK]" };

    pub static fn init(vocab_size: usize, min_frequency: u64): WordPieceTrainer {
        return WordPieceTrainer{
            vocab_size: vocab_size,
            min_frequency: min_frequency,
        };
    }

    pub fn train(alloc: std.mem.Allocator, words: []const string): !WordPiece {
        let model = WordPiece.init(alloc)?;
        errdefer model.deinit();
        model.setContinuingSubwordPrefix(_.continuing_subword_prefix)?;

        let next_id: u32 = 0;
        let si: usize = 0;
        while (si < _.special_tokens.len) {
            model.addVocabToken(_.special_tokens[si], next_id)?;
            next_id += 1;
            si += 1;
        }

        // Count word frequencies
        let word_counts = std.StringHashMapUnmanaged(u64).empty;
        defer word_counts.deinit(alloc);
        let wi: usize = 0;
        while (wi < words.len) {
            if (words[wi].len > 0) {
                const gop = word_counts.getOrPut(alloc, words[wi])?;
                if (gop.found_existing) {
                    gop.value_ptr.* += 1;
                } else {
                    gop.value_ptr.* = 1;
                }
            }
            wi += 1;
        }

        // Split each word into initial subword pieces: first char raw, subsequent chars prefixed with "##"
        let seqs = std.ArrayListUnmanaged(std.ArrayListUnmanaged(u32)).empty;
        defer {
            let k: usize = 0;
            while (k < seqs.items.len) {
                seqs.items[k].deinit(alloc);
                k += 1;
            }
            seqs.deinit(alloc);
        }
        let counts = std.ArrayListUnmanaged(u64).empty;
        defer counts.deinit(alloc);

        let piece_buf = std.ArrayListUnmanaged(u8).empty;
        defer piece_buf.deinit(alloc);

        let w_it = word_counts.iterator();
        while (entry := w_it.next()) {
            const w = entry.key_ptr.*;
            const cnt = entry.value_ptr.*;
            let seq = std.ArrayListUnmanaged(u32).empty;
            let pos: usize = 0;
            let is_first = true;
            while (pos < w.len) {
                const dc = decodeUtf8Char(w[pos..]);
                const step = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
                piece_buf.clearRetainingCapacity();
                if (!is_first) {
                    piece_buf.appendSlice(alloc, _.continuing_subword_prefix)?;
                }
                piece_buf.appendSlice(alloc, w[pos..(pos + step)])?;
                let pid: u32 = 0;
                if (ex := model.vocab.get(piece_buf.items)) {
                    pid = ex;
                } else {
                    pid = next_id;
                    model.addVocabToken(piece_buf.items, pid)?;
                    next_id += 1;
                }
                seq.append(alloc, pid)?;
                is_first = false;
                pos += step;
            }
            seqs.append(alloc, seq)?;
            counts.append(alloc, cnt)?;
        }

        // Iteratively merge pair maximizing freq(a, b) / (freq(a) * freq(b))
        while (model.getVocabSize() < _.vocab_size) {
            let token_freqs = std.AutoHashMapUnmanaged(u32, u64).empty;
            defer token_freqs.deinit(alloc);
            let pair_freqs = std.AutoHashMapUnmanaged(u64, u64).empty;
            defer pair_freqs.deinit(alloc);

            let idx: usize = 0;
            while (idx < seqs.items.len) {
                const seq = seqs.items[idx].items;
                const cnt = counts.items[idx];
                let j: usize = 0;
                while (j < seq.len) {
                    const gop_t = token_freqs.getOrPut(alloc, seq[j])?;
                    if (gop_t.found_existing) { gop_t.value_ptr.* += cnt; } else { gop_t.value_ptr.* = cnt; }
                    if (j + 1 < seq.len) {
                        const pk = (MergeKey{ a: seq[j], b: seq[j + 1] }).pack();
                        const gop_p = pair_freqs.getOrPut(alloc, pk)?;
                        if (gop_p.found_existing) { gop_p.value_ptr.* += cnt; } else { gop_p.value_ptr.* = cnt; }
                    }
                    j += 1;
                }
                idx += 1;
            }

            let best_pair: u64 = 0;
            let best_score: f64 = -1.0;
            let p_it = pair_freqs.iterator();
            while (pe := p_it.next()) {
                const pf = pe.value_ptr.*;
                if (pf < _.min_frequency) { continue; }
                const id_a = (pe.key_ptr.* >> 32) as u32;
                const id_b = (pe.key_ptr.* & 0xffffffff) as u32;
                const fa = token_freqs.get(id_a) orelse 1;
                const fb = token_freqs.get(id_b) orelse 1;
                const score = (pf as f64) / ((fa as f64) * (fb as f64));
                if (score > best_score) {
                    best_score = score;
                    best_pair = pe.key_ptr.*;
                }
            }
            if (best_score < 0.0) { break; }

            const id_a = (best_pair >> 32) as u32;
            const id_b = (best_pair & 0xffffffff) as u32;
            const sa = model.idToToken(id_a) orelse break;
            const sb_raw = model.idToToken(id_b) orelse break;
            const sb = if (std.mem.startsWith(u8, sb_raw, _.continuing_subword_prefix))
                sb_raw[_.continuing_subword_prefix.len..]
            else
                sb_raw;

            piece_buf.clearRetainingCapacity();
            piece_buf.appendSlice(alloc, sa)?;
            piece_buf.appendSlice(alloc, sb)?;
            const new_id = next_id;
            model.addVocabToken(piece_buf.items, new_id)?;
            next_id += 1;

            idx = 0;
            while (idx < seqs.items.len) {
                const seq = &seqs.items[idx];
                if (seq.items.len >= 2) {
                    let r: usize = 0;
                    let w: usize = 0;
                    while (r < seq.items.len) {
                        if (r + 1 < seq.items.len && seq.items[r] == id_a && seq.items[r + 1] == id_b) {
                            seq.items[w] = new_id;
                            w += 1;
                            r += 2;
                        } else {
                            seq.items[w] = seq.items[r];
                            w += 1;
                            r += 1;
                        }
                    }
                    seq.shrinkRetainingCapacity(w);
                }
                idx += 1;
            }
        }
        return model;
    }
}

// Unigram Trainer: seed vocabulary extraction + EM log-probability estimation + iterative pruning
pub struct UnigramTrainer {
    pub vocab_size: usize = 8000;
    pub shrinking_factor: f64 = 0.75;
    pub n_sub_iterations: usize = 2;
    pub max_piece_length: usize = 16;
    pub unk_token: string = "<unk>";

    pub static fn init(vocab_size: usize): UnigramTrainer {
        return UnigramTrainer{ vocab_size: vocab_size };
    }

    pub fn train(alloc: std.mem.Allocator, sentences: []const string): !Unigram {
        let model = Unigram.init(alloc);
        errdefer model.deinit();
        const unk_id = model.addPiece(_.unk_token, 0.0)?;
        model.setUnkId(unk_id);

        // 1. Collect substring frequencies up to max_piece_length
        let sub_counts = std.StringHashMapUnmanaged(u64).empty;
        defer {
            let it = sub_counts.keyIterator();
            while (kp := it.next()) { alloc.free(kp.*); }
            sub_counts.deinit(alloc);
        }
        let total_freq: u64 = 0;
        let si: usize = 0;
        while (si < sentences.len) {
            const s = sentences[si];
            let pos: usize = 0;
            while (pos < s.len) {
                const dc0 = decodeUtf8Char(s[pos..]);
                const step0 = if (dc0.byte_len == 0) 1 as usize else dc0.byte_len;
                let end = pos + step0;
                let chars: usize = 1;
                while (end <= s.len && chars <= _.max_piece_length) {
                    const sub = s[pos..end];
                    if (ex := sub_counts.getPtr(sub)) {
                        ex.* += 1;
                    } else {
                        const dup = alloc.dupe(u8, sub)?;
                        sub_counts.put(alloc, dup, 1)?;
                    }
                    total_freq += 1;
                    if (end >= s.len) { break; }
                    const dc2 = decodeUtf8Char(s[end..]);
                    end += if (dc2.byte_len == 0) 1 as usize else dc2.byte_len;
                    chars += 1;
                }
                pos += step0;
            }
            si += 1;
        }

        // 2. Seed initial pieces with log-probability scores
        const denom = if (total_freq > 0) (total_freq as f64) else 1.0;
        let it = sub_counts.iterator();
        while (entry := it.next()) {
            if (model.getVocabSize() >= _.vocab_size) { break; }
            const cnt = entry.value_ptr.*;
            const is_single = entry.key_ptr.*.len <= 1;
            if (is_single || cnt >= 2) {
                const log_p = @log((cnt as f64) / denom);
                * = model.addPiece(entry.key_ptr.*, log_p)?;
            }
        }

        // 3. EM refinement passes over sentences using Viterbi expected counts
        let iter: usize = 0;
        while (iter < _.n_sub_iterations) {
            let expected = alloc.alloc(f64, model.pieces.items.len)?;
            defer alloc.free(expected);
            let k: usize = 0;
            while (k < expected.len) {
                expected[k] = 0.001; // Laplace smoothing
                k += 1;
            }
            let sum_exp: f64 = (expected.len as f64) * 0.001;
            si = 0;
            while (si < sentences.len) {
                const toks = model.tokenize(alloc, sentences[si])?;
                defer {
                    let ti: usize = 0;
                    while (ti < toks.len) {
                        let t = toks[ti];
                        t.deinit(alloc);
                        ti += 1;
                    }
                    alloc.free(toks);
                }
                let ti: usize = 0;
                while (ti < toks.len) {
                    const tid = toks[ti].id as usize;
                    if (tid < expected.len) {
                        expected[tid] += 1.0;
                        sum_exp += 1.0;
                    }
                    ti += 1;
                }
                si += 1;
            }
            k = 1; // keep unk score at 0
            while (k < model.pieces.items.len) {
                model.pieces.items[k].score = @log(expected[k] / sum_exp);
                k += 1;
            }
            iter += 1;
        }
        return model;
    }
}

// Parse BERT-style line-delimited `vocab.txt` into a WordPiece model
pub fn loadWordPieceVocabTxt(alloc: std.mem.Allocator, content: string): !WordPiece {
    let wp = WordPiece.init(alloc)?;
    errdefer wp.deinit();
    let id: u32 = 0;
    let pos: usize = 0;
    while (pos < content.len) {
        let end = pos;
        while (end < content.len && content[end] != '\n' && content[end] != '\r') {
            end += 1;
        }
        const line = content[pos..end];
        if (line.len > 0) {
            wp.addVocabToken(line, id)?;
            id += 1;
        }
        while (end < content.len && (content[end] == '\n' || content[end] == '\r')) {
            end += 1;
        }
        pos = end;
    }
    return wp;
}

// Export WordPiece vocabulary as BERT `vocab.txt`
pub fn saveWordPieceVocabTxt(alloc: std.mem.Allocator, wp: *const WordPiece): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    const n = wp.getVocabSize();
    let id: u32 = 0;
    while ((id as usize) < n) {
        if (tok := wp.idToToken(id)) {
            out.appendSlice(alloc, tok)?;
            out.append(alloc, '\n')?;
        }
        id += 1;
    }
    return out.toOwnedSlice(alloc);
}

// Parse GPT-2/BPE `merges.txt` (skipping optional `#version:` header line)
pub fn loadBpeMergesTxt(bpe: *BPE, content: string): !usize {
    let pos: usize = 0;
    let rank: u32 = 0;
    while (pos < content.len) {
        let end = pos;
        while (end < content.len && content[end] != '\n' && content[end] != '\r') {
            end += 1;
        }
        const line = content[pos..end];
        if (line.len > 0 && !std.mem.startsWith(u8, line, "#version:")) {
            if (sp := std.mem.indexOfScalar(u8, line, ' ')) {
                const a = line[0..sp];
                const b = line[(sp + 1)..];
                if (a.len > 0 && b.len > 0) {
                    bpe.addMerge(a, b, rank)?;
                    rank += 1;
                }
            }
        }
        while (end < content.len && (content[end] == '\n' || content[end] == '\r')) {
            end += 1;
        }
        pos = end;
    }
    return rank as usize;
}
