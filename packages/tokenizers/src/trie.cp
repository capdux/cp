// Compact Byte-Level Prefix Trie (for Unigram commonPrefixSearch, AddedVocabulary, and Precompiled Charsmap)
// Ported from crates.io/tokenizers@0.23.2 src/models/unigram/trie.rs & src/normalizers/precompiled.rs
const std = @import("std");
import { TokErr } from "./types.cp";

pub struct TrieEdge {
    pub byte: u8;
    pub child: usize;
}

pub struct TrieNode {
    pub edges: std.ArrayListUnmanaged(TrieEdge);
    pub value: u32? = null;
    pub score: f64 = 0.0;

    pub static fn init(): TrieNode {
        return TrieNode{
            edges: std.ArrayListUnmanaged(TrieEdge).empty,
            value: null,
            score: 0.0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.edges.deinit(alloc);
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
    pub nodes: std.ArrayListUnmanaged(TrieNode);
    pub entry_count: usize = 0;

    pub static fn init(alloc: std.mem.Allocator): !PrefixTrie {
        let nodes = std.ArrayListUnmanaged(TrieNode).empty;
        errdefer nodes.deinit(alloc);
        nodes.append(alloc, TrieNode.init())?;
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
        _.nodes.deinit(_.alloc);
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
                _.nodes.append(_.alloc, TrieNode.init())?;
                _.nodes.items[cur].edges.append(_.alloc, TrieEdge{ byte: b, child: new_idx })?;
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
        let out = std.ArrayListUnmanaged(PrefixMatch).empty;
        errdefer out.deinit(alloc);
        let cur: usize = 0;
        let i: usize = 0;
        while (i < input.len) {
            if (child := _.nodes.items[cur].findChild(input[i])) {
                cur = child;
                i += 1;
                if (val := _.nodes.items[cur].value) {
                    out.append(alloc, PrefixMatch{
                        length: i,
                        value: val,
                        score: _.nodes.items[cur].score,
                    })?;
                }
            } else {
                break;
            }
        }
        return out.toOwnedSlice(alloc);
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
    pub replacements: std.ArrayListUnmanaged([]u8);

    pub static fn init(alloc: std.mem.Allocator): !PrecompiledCharsmap {
        return PrecompiledCharsmap{
            alloc: alloc,
            trie: PrefixTrie.init(alloc)?,
            replacements: std.ArrayListUnmanaged([]u8).empty,
        };
    }

    pub fn deinit(*_) {
        _.trie.deinit();
        let i: usize = 0;
        while (i < _.replacements.items.len) {
            _.alloc.free(_.replacements.items[i]);
            i += 1;
        }
        _.replacements.deinit(_.alloc);
    }

    pub fn addRule(*_, src: string, dst: string): !void {
        const idx = _.replacements.items.len as u32;
        const dup = _.alloc.dupe(u8, dst)?;
        errdefer _.alloc.free(dup);
        _.replacements.append(_.alloc, dup)?;
        _.trie.insert(src, idx, 0.0)?;
    }

    pub fn transform(alloc: std.mem.Allocator, input: string): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        let pos: usize = 0;
        while (pos < input.len) {
            if (m := _.trie.longestPrefixMatch(input[pos..])) {
                out.appendSlice(alloc, _.replacements.items[m.value as usize])?;
                pos += m.length;
            } else {
                out.append(alloc, input[pos])?;
                pos += 1;
            }
        }
        return out.toOwnedSlice(alloc);
    }
}
