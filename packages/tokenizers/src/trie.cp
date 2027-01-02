// Compact Byte-Level Prefix Trie (for Unigram commonPrefixSearch, AddedVocabulary, and Precompiled Charsmap)
// Ported from crates.io/tokenizers@0.23.2 src/models/unigram/trie.rs & src/normalizers/precompiled.rs
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { TokErr } from "./types.cp";

pub struct TrieEdge {
    pub byte: u8;
    pub child: usize;
}

pub struct TrieNode {
    pub edges: ManagedVec<TrieEdge>;
    pub value: u32? = null;
    pub score: f64 = 0.0;

    pub static fn init(alloc: std.mem.Allocator): TrieNode {
        return TrieNode{
            edges: ManagedVec<TrieEdge>.init(alloc),
            value: null,
            score: 0.0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.edges.deinit();
    }

    pub fn findChild(b: u8): usize? {
        let i: usize = 0;
        while (i < _.edges.items.len) {
            if (_.edges.items[i].byte == b) {
                return _.edges.items[i].child;
            }
            i += 1;
        }
        return null;
    }
}

pub struct PrefixMatch {
    pub length: usize;
    pub value: u32;
    pub score: f64;
}

pub struct PrefixTrie {
    pub alloc: std.mem.Allocator;
    pub nodes: ManagedVec<TrieNode>;
    pub entry_count: usize = 0;

    pub static fn init(alloc: std.mem.Allocator): !PrefixTrie {
        let nodes = ManagedVec<TrieNode>.init(alloc);
        nodes.push(TrieNode.init(alloc))?;
        return PrefixTrie{
            alloc: alloc,
            nodes: nodes,
            entry_count: 0,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(_.alloc);
            i += 1;
        }
        _.nodes.deinit();
    }

    pub fn len(): usize {
        return _.entry_count;
    }

    pub fn insert(*_, key: []const u8, value: u32, score: f64): !void {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < key.len) {
            const b = key[i];
            if (child := _.nodes.items[cur].findChild(b)) {
                cur = child;
            } else {
                const new_idx = _.nodes.items.len;
                _.nodes.push(TrieNode.init(_.alloc))?;
                _.nodes.items[cur].edges.push(TrieEdge{ byte: b, child: new_idx })?;
                cur = new_idx;
            }
            i += 1;
        }
        if (_.nodes.items[cur].value == null) {
            _.entry_count += 1;
        }
        _.nodes.items[cur].value = value;
        _.nodes.items[cur].score = score;
    }

    pub fn exactMatch(key: []const u8): u32? {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < key.len) {
            if (child := _.nodes.items[cur].findChild(key[i])) {
                cur = child;
            } else {
                return null;
            }
            i += 1;
        }
        return _.nodes.items[cur].value;
    }

    // Collect all dictionary entries that are prefixes of `input`
    pub fn commonPrefixSearch(alloc: std.mem.Allocator, input: []const u8): ![]PrefixMatch {
        let out = ManagedVec<PrefixMatch>.init(alloc);
        let cur: usize = 0;
        let i: usize = 0;
        while (i < input.len) {
            if (child := _.nodes.items[cur].findChild(input[i])) {
                cur = child;
                i += 1;
                if (val := _.nodes.items[cur].value) {
                    out.push(PrefixMatch{
                        length: i,
                        value: val,
                        score: _.nodes.items[cur].score,
                    })?;
                }
            } else {
                break;
            }
        }
        return out.toOwnedSlice();
    }

    // Find the single longest prefix match of `input`
    pub fn longestPrefixMatch(input: []const u8): PrefixMatch? {
        let cur: usize = 0;
        let i: usize = 0;
        let best: PrefixMatch? = null;
        while (i < input.len) {
            if (child := _.nodes.items[cur].findChild(input[i])) {
                cur = child;
                i += 1;
                if (val := _.nodes.items[cur].value) {
                    best = PrefixMatch{
                        length: i,
                        value: val,
                        score: _.nodes.items[cur].score,
                    };
                }
            } else {
                break;
            }
        }
        return best;
    }
}

// SentencePiece-style Precompiled Charsmap Normalizer using PrefixTrie for longest-match replacement
pub struct PrecompiledCharsmap {
    pub alloc: std.mem.Allocator;
    pub trie: PrefixTrie;
    pub replacements: ManagedVec<[]u8>;

    pub static fn init(alloc: std.mem.Allocator): !PrecompiledCharsmap {
        return PrecompiledCharsmap{
            alloc: alloc,
            trie: PrefixTrie.init(alloc)?,
            replacements: ManagedVec<[]u8>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.trie.deinit();
        let i: usize = 0;
        while (i < _.replacements.items.len) {
            unsafe { _.alloc.free(_.replacements.items[i]); }
            i += 1;
        }
        _.replacements.deinit();
    }

    pub fn addRule(*_, src: string, dst: string): !void {
        const idx = _.replacements.items.len as u32;
        const dup = unsafe { _.alloc.dupe(u8, dst) }?;
        errdefer { unsafe { _.alloc.free(dup); } }
        _.replacements.push(dup)?;
        _.trie.insert(src, idx, 0.0)?;
    }

    pub fn transform(alloc: std.mem.Allocator, input: string): ![]u8 {
        let out = OwnedBytes.init(alloc);
        let pos: usize = 0;
        while (pos < input.len) {
            if (m := _.trie.longestPrefixMatch(input[pos..])) {
                out.appendSlice(_.replacements.items[m.value as usize])?;
                pos += m.length;
            } else {
                out.appendByte(input[pos])?;
                pos += 1;
            }
        }
        return out.toOwnedSlice();
    }
}
