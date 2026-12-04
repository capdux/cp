// Type definitions for CP

export class TrieNode {
    ch: u8,
    has_value: bool,
    value: u32,
    first_child: i32,
    next_sibling: i32,
    fn empty(): TrieNode;
}

export class PrefixMatch {
    matched_len: usize,
    value: u32,
    found: bool,
}

export fn findChild(nodes: &[]TrieNode, parent: usize, ch: u8): i32;
export class LegacyZeroTrie {
    node_count: usize,
    key_count: usize,
    fn new(): LegacyZeroTrie;
    fn init(_: auto, nodes: []TrieNode): bool;
    fn get(nodes: &[]TrieNode, key: string): i64;
}

