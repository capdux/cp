// WordPiece (BERT) and WordLevel tokenization models & trainers
// Ported from crates.io/tokenizers@0.23.2 src/models/wordpiece/*.rs & src/models/wordlevel/*.rs
const std = @import("std");
import { ManagedVec, OwnedBytes, ManagedStringMap, ManagedAutoMap } from "cap:col";

import { TokErr, Offsets, Token, decodeUtf8Char, utf8CharCount } from "./types.cp";

pub struct WordPiece {
    pub alloc: std.mem.Allocator;
    pub vocab: ManagedStringMap<u32>;
    pub vocab_r: ManagedAutoMap<u32, []u8>;
    pub unk_token: []u8;
    pub continuing_subword_prefix: []u8;
    pub max_input_chars_per_word: usize = 100;

    pub static fn init(alloc: std.mem.Allocator): !WordPiece {
        const unk = unsafe { alloc.dupe(u8, "[UNK]") }?;
        errdefer { unsafe { alloc.free(unk); } }
        const prefix = unsafe { alloc.dupe(u8, "##") }?;
        return WordPiece{
            alloc: alloc,
            vocab: ManagedStringMap<u32>.init(alloc),
            vocab_r: ManagedAutoMap<u32, []u8>.init(alloc),
            unk_token: unk,
            continuing_subword_prefix: prefix,
            max_input_chars_per_word: 100,
        };
    }

    pub fn deinit(*_) {
        let s: usize = 0;
        while (s < _.vocab_r.slotCount()) {
            if (_.vocab_r.isOccupied(s)) {
                unsafe { _.alloc.free(_.vocab_r.valueAt(s)); }
            }
            s += 1;
        }
        _.vocab.deinit();
        _.vocab_r.deinit();
        unsafe { _.alloc.free(_.unk_token); }
        unsafe { _.alloc.free(_.continuing_subword_prefix); }
    }

    pub fn addVocabToken(*_, token: string, id: u32): !void {
        if (_.vocab.contains(token)) { return; }
        const dup = unsafe { _.alloc.dupe(u8, token) }?;
        errdefer { unsafe { _.alloc.free(dup); } }
        _.vocab.put(token, id)?;
        _.vocab_r.put(id, dup)?;
    }

    pub fn setUnkToken(*_, unk: string): !void {
        const dup = unsafe { _.alloc.dupe(u8, unk) }?;
        unsafe { _.alloc.free(_.unk_token); }
        _.unk_token = dup;
    }

    pub fn setContinuingSubwordPrefix(*_, prefix: string): !void {
        const dup = unsafe { _.alloc.dupe(u8, prefix) }?;
        unsafe { _.alloc.free(_.continuing_subword_prefix); }
        _.continuing_subword_prefix = dup;
    }

    pub fn tokenToId(token: string): u32? {
        return _.vocab.get(token);
    }

    pub fn idToToken(id: u32): string? {
        if (s := _.vocab_r.get(id)) { return s; }
        return null;
    }

    pub fn getVocabSize(): usize {
        return _.vocab.count();
    }

    // Greedy longest-match-first WordPiece algorithm (Devlin et al., BERT)
    pub fn tokenize(alloc: std.mem.Allocator, sequence: string): ![]Token {
        if (sequence.len == 0) {
            return unsafe { alloc.alloc(Token, 0) };
        }
        const char_len = utf8CharCount(sequence);
        if (char_len > _.max_input_chars_per_word) {
            const unk_id = _.vocab.get(_.unk_token) orelse return TokErr.MissingUnkToken;
            let out = unsafe { alloc.alloc(Token, 1) }?;
            out[0] = Token.init(unk_id, unsafe { alloc.dupe(u8, _.unk_token) }?, Offsets.init(0, sequence.len));
            return out;
        }

        // Collect UTF-8 character byte boundaries
        let boundaries = ManagedVec<usize>.init(alloc);
        let pos: usize = 0;
        while (pos < sequence.len) {
            boundaries.push(pos)?;
            const dc = decodeUtf8Char(sequence[pos..]);
            pos += if (dc.byte_len == 0) 1 as usize else dc.byte_len;
        }
        boundaries.push(sequence.len)?;

        let sub_tokens = ManagedVec<Token>.init(alloc);
        errdefer {
            let k: usize = 0;
            while (k < sub_tokens.items.len) {
                sub_tokens.items[k].deinit(alloc);
                k += 1;
            }
            sub_tokens.deinit();
        }

        let is_bad = false;
        let start_char: usize = 0;
        const total_chars = boundaries.items.len - 1;
        let candidate_buf = OwnedBytes.init(alloc);

        while (start_char < total_chars) {
            let end_char = total_chars;
            let found_id: u32? = null;
            let found_str: ([]u8)? = null;
            let found_end_byte: usize = 0;
            const start_byte = boundaries.items[start_char];

            while (start_char < end_char) {
                const end_byte = boundaries.items[end_char];
                candidate_buf.clearRetainingCapacity();
                if (start_char > 0) {
                    candidate_buf.appendSlice(_.continuing_subword_prefix)?;
                }
                candidate_buf.appendSlice(sequence[start_byte..end_byte])?;
                if (tid := _.vocab.get(candidate_buf.items)) {
                    found_id = tid;
                    found_str = unsafe { alloc.dupe(u8, candidate_buf.items) }?;
                    found_end_byte = end_byte;
                    break;
                }
                end_char -= 1;
            }

            if (tid := found_id) {
                const fstr = found_str orelse unreachable;
                sub_tokens.push(Token.init(tid, fstr, Offsets.init(start_byte, found_end_byte)))?;
                start_char = end_char;
            } else {
                is_bad = true;
                break;
            }
        }

        if (is_bad) {
            let k: usize = 0;
            while (k < sub_tokens.items.len) {
                sub_tokens.items[k].deinit(alloc);
                k += 1;
            }
            sub_tokens.deinit();
            const unk_id = _.vocab.get(_.unk_token) orelse return TokErr.MissingUnkToken;
            let out = unsafe { alloc.alloc(Token, 1) }?;
            out[0] = Token.init(unk_id, unsafe { alloc.dupe(u8, _.unk_token) }?, Offsets.init(0, sequence.len));
            return out;
        }
        return sub_tokens.toOwnedSlice();
    }
}

// WordLevel model: direct 1-to-1 vocabulary lookup with fallback to unk_token
pub struct WordLevel {
    pub alloc: std.mem.Allocator;
    pub vocab: ManagedStringMap<u32>;
    pub vocab_r: ManagedAutoMap<u32, []u8>;
    pub unk_token: []u8;

    pub static fn init(alloc: std.mem.Allocator): !WordLevel {
        const unk = unsafe { alloc.dupe(u8, "<unk>") }?;
        return WordLevel{
            alloc: alloc,
            vocab: ManagedStringMap<u32>.init(alloc),
            vocab_r: ManagedAutoMap<u32, []u8>.init(alloc),
            unk_token: unk,
        };
    }

    pub fn deinit(*_) {
        let s: usize = 0;
        while (s < _.vocab_r.slotCount()) {
            if (_.vocab_r.isOccupied(s)) {
                unsafe { _.alloc.free(_.vocab_r.valueAt(s)); }
            }
            s += 1;
        }
        _.vocab.deinit();
        _.vocab_r.deinit();
        unsafe { _.alloc.free(_.unk_token); }
    }

    pub fn addVocabToken(*_, token: string, id: u32): !void {
        if (_.vocab.contains(token)) { return; }
        const dup = unsafe { _.alloc.dupe(u8, token) }?;
        errdefer { unsafe { _.alloc.free(dup); } }
        _.vocab.put(token, id)?;
        _.vocab_r.put(id, dup)?;
    }

    pub fn setUnkToken(*_, unk: string): !void {
        const dup = unsafe { _.alloc.dupe(u8, unk) }?;
        unsafe { _.alloc.free(_.unk_token); }
        _.unk_token = dup;
    }

    pub fn tokenToId(token: string): u32? { return _.vocab.get(token); }

    pub fn idToToken(id: u32): string? {
        if (s := _.vocab_r.get(id)) { return s; }
        return null;
    }

    pub fn getVocabSize(): usize { return _.vocab.count(); }

    pub fn tokenize(alloc: std.mem.Allocator, sequence: string): ![]Token {
        if (sequence.len == 0) {
            return unsafe { alloc.alloc(Token, 0) };
        }
        let out = unsafe { alloc.alloc(Token, 1) }?;
        if (tid := _.vocab.get(sequence)) {
            out[0] = Token.init(tid, unsafe { alloc.dupe(u8, sequence) }?, Offsets.init(0, sequence.len));
            return out;
        }
        const unk_id = _.vocab.get(_.unk_token) orelse {
            unsafe { alloc.free(out); }
            return TokErr.MissingUnkToken;
        };
        out[0] = Token.init(unk_id, unsafe { alloc.dupe(u8, _.unk_token) }?, Offsets.init(0, sequence.len));
        return out;
    }
}

pub struct WordLevelTrainer {
    pub vocab_size: usize = 30000;
    pub min_frequency: u64 = 1;
    pub special_tokens: []const string = &.{},

    pub static fn init(vocab_size: usize, min_frequency: u64): WordLevelTrainer {
        return WordLevelTrainer{ vocab_size: vocab_size, min_frequency: min_frequency };
    }

    pub fn train(alloc: std.mem.Allocator, words: []const string): !WordLevel {
        let model = WordLevel.init(alloc)?;
        errdefer model.deinit();
        let next_id: u32 = 0;
        let i: usize = 0;
        while (i < _.special_tokens.len) {
            model.addVocabToken(_.special_tokens[i], next_id)?;
            next_id += 1;
            i += 1;
        }
        let counts = ManagedStringMap<u64>.init(alloc);
        i = 0;
        while (i < words.len) {
            if (p := counts.getPtr(words[i])) {
                p.* += 1;
            } else {
                counts.put(words[i], 1)?;
            }
            i += 1;
        }
        let s: usize = 0;
        while (s < counts.slotCount()) {
            if (model.getVocabSize() >= _.vocab_size) { break; }
            if (counts.isOccupied(s)) {
                if (counts.valueAt(s) >= _.min_frequency) {
                    const k = counts.keyAt(s);
                    if (!model.vocab.contains(k)) {
                        model.addVocabToken(k, next_id)?;
                        next_id += 1;
                    }
                }
            }
            s += 1;
        }
        return model;
    }
}
