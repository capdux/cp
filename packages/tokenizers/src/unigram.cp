// Unigram (SentencePiece) language model: Lattice DAG, Viterbi optimal decoding,
// forward-backward log-sum-exp, prefix lookup, and UnigramTrainer
// Ported from crates.io/tokenizers@0.23.2 src/models/unigram/{model,lattice,trie,trainer}.rs
const std = @import("std");
import { ManagedVec } from "cap:col";

import { TokErr, Offsets, Token, decodeUtf8Char } from "./types.cp";

pub const UNIGRAM_MIN_SCORE: f64 = -1.0e18;
pub const UNIGRAM_UNK_PENALTY: f64 = 10.0;

pub struct UnigramPiece {
    pub token: []u8;
    pub score: f64;
    pub id: u32;
}

pub struct LatticeNode {
    pub id: u32;
    pub node_id: usize;
    pub pos: usize;
    pub length: usize;
    pub score: f64;
    pub backtrace_score: f64 = UNIGRAM_MIN_SCORE;
    pub prev_node: usize? = null;
}

// SentencePiece Lattice DAG over a UTF-8 sentence for O(N * L) Viterbi decoding
pub struct Lattice {
    pub alloc: std.mem.Allocator;
    pub sentence: []const u8;
    pub nodes: std.ArrayListUnmanaged(LatticeNode);
    pub begin_nodes: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize));
    pub end_nodes: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize));
    pub bos_node_id: usize = 0;
    pub eos_node_id: usize = 1;

    pub static fn init(alloc: std.mem.Allocator, sentence: []const u8, bos_id: u32, eos_id: u32): !Lattice {
        const len = sentence.len;
        let nodes = ManagedVec<LatticeNode>.init(alloc);
        let begin_nodes = std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)).empty;
        errdefer begin_nodes.deinit(alloc);
        let end_nodes = std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)).empty;
        errdefer end_nodes.deinit(alloc);

        let i: usize = 0;
        while (i <= len) {
            begin_nodes.append(alloc, std.ArrayListUnmanaged(usize).empty)?;
            end_nodes.append(alloc, std.ArrayListUnmanaged(usize).empty)?;
            i += 1;
        }

        // Node 0: BOS at pos 0, length 0, backtrace_score = 0.0
        nodes.push(LatticeNode{
            id: bos_id,
            node_id: 0,
            pos: 0,
            length: 0,
            score: 0.0,
            backtrace_score: 0.0,
            prev_node: null,
        })?;
        end_nodes.items[0].append(alloc, 0)?;

        // Node 1: EOS at pos len, length 0
        nodes.push(LatticeNode{
            id: eos_id,
            node_id: 1,
            pos: len,
            length: 0,
            score: 0.0,
            backtrace_score: UNIGRAM_MIN_SCORE,
            prev_node: null,
        })?;
        begin_nodes.items[len].append(alloc, 1)?;

        return Lattice{
            alloc: alloc,
            sentence: sentence,
            nodes: nodes,
            begin_nodes: begin_nodes,
            end_nodes: end_nodes,
            bos_node_id: 0,
            eos_node_id: 1,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.begin_nodes.items.len) {
            _.begin_nodes.items[i].deinit(_.alloc);
            i += 1;
        }
        i = 0;
        while (i < _.end_nodes.items.len) {
            _.end_nodes.items[i].deinit(_.alloc);
            i += 1;
        }
        _.begin_nodes.deinit(_.alloc);
        _.end_nodes.deinit(_.alloc);
        _.nodes.deinit(_.alloc);
    }

    pub fn insert(*_, pos: usize, length: usize, score: f64, id: u32): !void {
        const nid = _.nodes.items.len;
        _.nodes.append(_.alloc, LatticeNode{
            id: id,
            node_id: nid,
            pos: pos,
            length: length,
            score: score,
            backtrace_score: UNIGRAM_MIN_SCORE,
            prev_node: null,
        })?;
        _.begin_nodes.items[pos].append(_.alloc, nid)?;
        _.end_nodes.items[pos + length].append(_.alloc, nid)?;
    }

    // Run Viterbi dynamic programming to find maximum-likelihood segmentation
    pub fn viterbi(*_, alloc: std.mem.Allocator): ![]LatticeNode {
        const len = _.sentence.len;
        let pos: usize = 0;
        while (pos <= len) {
            const b_list = _.begin_nodes.items[pos].items;
            const e_list = _.end_nodes.items[pos].items;
            let bi: usize = 0;
            while (bi < b_list.len) {
                const rnode_id = b_list[bi];
                let best_score = UNIGRAM_MIN_SCORE;
                let best_prev: usize? = null;
                let ei: usize = 0;
                while (ei < e_list.len) {
                    const lnode_id = e_list[ei];
                    const lnode = _.nodes.items[lnode_id];
                    if (lnode.backtrace_score > UNIGRAM_MIN_SCORE / 2.0) {
                        const cand = lnode.backtrace_score + _.nodes.items[rnode_id].score;
                        if (best_prev == null || cand > best_score) {
                            best_score = cand;
                            best_prev = lnode_id;
                        }
                    }
                    ei += 1;
                }
                _.nodes.items[rnode_id].backtrace_score = best_score;
                _.nodes.items[rnode_id].prev_node = best_prev;
                bi += 1;
            }
            pos += 1;
        }

        // Backtrace from EOS to BOS
        let rev = ManagedVec<LatticeNode>.init(alloc);
        let cur = _.nodes.items[_.eos_node_id].prev_node;
        while (nid := cur) {
            if (nid == _.bos_node_id) { break; }
            rev.push(_.nodes.items[nid])?;
            cur = _.nodes.items[nid].prev_node;
        }
        // Reverse into forward order
        let out = unsafe { alloc.alloc(LatticeNode, rev.items.len) }?;
        let i: usize = 0;
        while (i < rev.items.len) {
            out[i] = rev.items[rev.items.len - 1 - i];
            i += 1;
        }
        return out;
    }

    // Log-sum-exp numerical stability helper for forward-backward EM
    pub static fn logSumExp(a: f64, b: f64): f64 {
        if (a <= UNIGRAM_MIN_SCORE / 2.0) { return b; }
        if (b <= UNIGRAM_MIN_SCORE / 2.0) { return a; }
        const m = if (a > b) a else b;
        return m + @log(@exp(a - m) + @exp(b - m));
    }

    // Compute total log-likelihood Z = log sum_{path} exp(score(path)) via forward pass
    pub fn forwardLogLikelihood(*_, alloc: std.mem.Allocator): !f64 {
        let alpha = unsafe { alloc.alloc(f64, _.nodes.items.len) }?;
        defer { unsafe { alloc.free(alpha); } }
        let k: usize = 0;
        while (k < alpha.len) {
            alpha[k] = UNIGRAM_MIN_SCORE;
            k += 1;
        }
        alpha[_.bos_node_id] = 0.0;
        const len = _.sentence.len;
        let pos: usize = 0;
        while (pos <= len) {
            const b_list = _.begin_nodes.items[pos].items;
            const e_list = _.end_nodes.items[pos].items;
            let bi: usize = 0;
            while (bi < b_list.len) {
                const rnode_id = b_list[bi];
                let acc = UNIGRAM_MIN_SCORE;
                let ei: usize = 0;
                while (ei < e_list.len) {
                    const lnode_id = e_list[ei];
                    acc = Lattice.logSumExp(acc, alpha[lnode_id] + _.nodes.items[rnode_id].score);
                    ei += 1;
                }
                alpha[rnode_id] = acc;
                bi += 1;
            }
            pos += 1;
        }
        return alpha[_.eos_node_id];
    }
}

pub struct Unigram {
    pub alloc: std.mem.Allocator;
    pub pieces: std.ArrayListUnmanaged(UnigramPiece);
    pub token_to_ids: std.StringHashMapUnmanaged(u32);
    pub unk_id: u32? = null;
    pub min_score: f64 = 0.0;
    pub max_piece_len: usize = 0;
    pub byte_fallback: bool = false;

    pub static fn init(alloc: std.mem.Allocator): Unigram {
        return Unigram{
            alloc: alloc,
            pieces: std.ArrayListUnmanaged(UnigramPiece).empty,
            token_to_ids: std.StringHashMapUnmanaged(u32).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.pieces.items.len) {
            unsafe { _.alloc.free(_.pieces.items[i].token); }
            i += 1;
        }
        _.pieces.deinit(_.alloc);
        _.token_to_ids.deinit(_.alloc);
    }

    pub fn addPiece(*_, token: string, score: f64): !u32 {
        const id = _.pieces.items.len as u32;
        const dup = unsafe { _.alloc.dupe(u8, token) }?;
        errdefer { unsafe { _.alloc.free(dup); } }
        _.pieces.append(_.alloc, UnigramPiece{ token: dup, score: score, id: id })?;
        _.token_to_ids.put(_.alloc, dup, id)?;
        if (score < _.min_score || id == 0) {
            _.min_score = score;
        }
        if (token.len > _.max_piece_len) {
            _.max_piece_len = token.len;
        }
        return id;
    }

    pub fn setUnkId(*_, id: u32) {
        _.unk_id = id;
    }

    pub fn tokenToId(token: string): u32? {
        return _.token_to_ids.get(token);
    }

    pub fn idToToken(id: u32): string? {
        if ((id as usize) >= _.pieces.items.len) { return null; }
        return _.pieces.items[id as usize].token;
    }

    pub fn getVocabSize(): usize {
        return _.pieces.items.len;
    }

    pub fn populateLattice(lattice: *Lattice): !void {
        const s = lattice.sentence;
        const unk_score = _.min_score - UNIGRAM_UNK_PENALTY;
        const unk_id = _.unk_id orelse 0;

        let pos: usize = 0;
        while (pos < s.len) {
            const dc = decodeUtf8Char(s[pos..]);
            const char_len = if (dc.byte_len == 0) 1 as usize else dc.byte_len;
            let has_single = false;

            const max_end = if (pos + _.max_piece_len < s.len) pos + _.max_piece_len else s.len;
            let end = pos + char_len;
            while (end <= max_end) {
                const sub = s[pos..end];
                if (tid := _.token_to_ids.get(sub)) {
                    const sc = _.pieces.items[tid as usize].score;
                    lattice.insert(pos, end - pos, sc, tid)?;
                    if (end == pos + char_len) {
                        has_single = true;
                    }
                }
                if (end >= max_end) { break; }
                const dc2 = decodeUtf8Char(s[end..]);
                end += if (dc2.byte_len == 0) 1 as usize else dc2.byte_len;
            }
            if (!has_single) {
                lattice.insert(pos, char_len, unk_score, unk_id)?;
            }
            pos += char_len;
        }
    }

    pub fn tokenize(alloc: std.mem.Allocator, sequence: string): ![]Token {
        if (sequence.len == 0) {
            return unsafe { alloc.alloc(Token, 0) };
        }
        let lattice = Lattice.init(alloc, sequence, 0, 0)?;
        defer lattice.deinit();
        _.populateLattice(&lattice)?;
        const path = lattice.viterbi(alloc)?;
        defer { unsafe { alloc.free(path); } }

        let out = unsafe { alloc.alloc(Token, path.len) }?;
        let i: usize = 0;
        while (i < path.len) {
            const node = path[i];
            const tok_str = _.idToToken(node.id) orelse sequence[node.pos..(node.pos + node.length)];
            out[i] = Token.init(
                node.id,
                unsafe { alloc.dupe(u8, tok_str) }?,
                Offsets.init(node.pos, node.pos + node.length),
            );
            i += 1;
        }
        return out;
    }
}
