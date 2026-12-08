// Mnemonist 0.40.8 — Trie, TrieMap & SemiDynamicTrie
// Migrated from trie.js, trie-map.js, semi-dynamic-trie.js.

const std = @import("std");

// ============================================================================
// 1. Trie (trie.js) — Arena-Backed Prefix Tree for Byte Strings
// ============================================================================

/// Child edge inside a Trie node.
pub struct TrieEdge {
    byte: u8,
    child: usize,
}

/// Internal node of arena-backed Trie.
pub struct TrieNode {
    edges: std.ArrayListUnmanaged(TrieEdge) = .empty,
    is_terminal: bool = false,
}

/// Prefix Trie for storing and querying byte strings with O(|key|) lookup
/// and fast prefix enumeration (`find`, `countPrefix`, `longestPrefix`).
pub struct Trie {
    nodes: std.ArrayListUnmanaged(TrieNode) = .empty,
    count: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty Trie with an initialized root node.
    pub static fn init(allocator: std.mem.Allocator): Trie! {
        let t = Trie{
            nodes: .empty,
            count: 0,
            allocator: allocator,
        };
        try t.nodes.append(allocator, TrieNode{ edges: .empty, is_terminal: false });
        return t;
    }

    /// Create a Trie populated from a slice of strings.
    pub static fn fromSlice(allocator: std.mem.Allocator, words: []const []const u8): Trie! {
        let t = try Trie.init(allocator);
        let i: usize = 0;
        while (i < words.len) : (i += 1) {
            * = try t.add(words[i]);
        }
        return t;
    }

    /// Free all node edge lists and node arena.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].edges.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
        _.count = 0;
    }

    /// Number of distinct strings stored in the trie.
    pub fn size(): usize {
        return _.count;
    }

    /// Returns true if the trie is empty.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Find child node index for byte `b` on `node_idx`, or null.
    fn findChild(node_idx: usize, b: u8): usize? {
        const edges = _.nodes.items[node_idx].edges.items;
        let i: usize = 0;
        while (i < edges.len) : (i += 1) {
            if (edges[i].byte == b) return edges[i].child;
        }
        return null;
    }

    /// Insert `word` into the trie. Returns true if newly added, false if already present.
    pub fn add(*_, word: []const u8): bool! {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < word.len) : (i += 1) {
            const b = word[i];
            if (nxt := _.findChild(cur, b)) {
                cur = nxt;
            } else {
                const new_idx = _.nodes.items.len;
                try _.nodes.append(_.allocator, TrieNode{ edges: .empty, is_terminal: false });
                try _.nodes.items[cur].edges.append(_.allocator, TrieEdge{
                    byte: b,
                    child: new_idx,
                });
                cur = new_idx;
            }
        }
        if (_.nodes.items[cur].is_terminal) return false;
        _.nodes.items[cur].is_terminal = true;
        _.count += 1;
        return true;
    }

    /// Returns true if `word` is stored in the trie.
    pub fn has(word: []const u8): bool {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < word.len) : (i += 1) {
            if (nxt := _.findChild(cur, word[i])) {
                cur = nxt;
            } else {
                return false;
            }
        }
        return _.nodes.items[cur].is_terminal;
    }

    /// Returns true if at least one stored string starts with `prefix`.
    pub fn hasPrefix(prefix: []const u8): bool {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            if (nxt := _.findChild(cur, prefix[i])) {
                cur = nxt;
            } else {
                return false;
            }
        }
        return _.countSubtree(cur) > 0;
    }

    /// Remove `word` from the trie. Returns true if it was present.
    pub fn remove(*_, word: []const u8): bool {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < word.len) : (i += 1) {
            if (nxt := _.findChild(cur, word[i])) {
                cur = nxt;
            } else {
                return false;
            }
        }
        if (!_.nodes.items[cur].is_terminal) return false;
        _.nodes.items[cur].is_terminal = false;
        _.count -= 1;
        return true;
    }

    /// Alias for `remove`.
    pub fn delete(*_, word: []const u8): bool {
        return _.remove(word);
    }

    /// Count all terminal strings in the subtree rooted at `node_idx`.
    fn countSubtree(node_idx: usize): usize {
        let total: usize = if (_.nodes.items[node_idx].is_terminal) 1 else 0;
        const edges = _.nodes.items[node_idx].edges.items;
        let i: usize = 0;
        while (i < edges.len) : (i += 1) {
            total += _.countSubtree(edges[i].child);
        }
        return total;
    }

    /// Count how many stored strings start with `prefix`.
    pub fn countPrefix(prefix: []const u8): usize {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            if (nxt := _.findChild(cur, prefix[i])) {
                cur = nxt;
            } else {
                return 0;
            }
        }
        return _.countSubtree(cur);
    }

    /// Return the length of the longest stored string that is a prefix of `text`, or null.
    pub fn longestPrefixLen(text: []const u8): usize? {
        let cur: usize = 0;
        let best: usize? = if (_.nodes.items[0].is_terminal) 0 else null;
        let i: usize = 0;
        while (i < text.len) : (i += 1) {
            if (nxt := _.findChild(cur, text[i])) {
                cur = nxt;
                if (_.nodes.items[cur].is_terminal) {
                    best = i + 1;
                }
            } else {
                break;
            }
        }
        return best;
    }

    /// Return the longest stored prefix of `text` as a slice of `text`, or null.
    pub fn longestPrefix(text: []const u8): ([]const u8)? {
        if (len_val := _.longestPrefixLen(text)) {
            return text[0..len_val];
        }
        return null;
    }

    /// Recursive DFS helper collecting owned strings with `buf` prefix.
    fn collectSubtree(
        allocator: std.mem.Allocator,
        node_idx: usize,
        buf: *std.ArrayListUnmanaged(u8),
        out: *std.ArrayListUnmanaged([]u8),
    )! {
        if (_.nodes.items[node_idx].is_terminal) {
            let copy = try allocator.alloc(u8, buf.items.len);
            if (buf.items.len > 0) {
                @memcpy(copy, buf.items);
            }
            try out.append(allocator, copy);
        }
        const edges = _.nodes.items[node_idx].edges.items;
        let i: usize = 0;
        while (i < edges.len) : (i += 1) {
            try buf.append(allocator, edges[i].byte);
            try _.collectSubtree(allocator, edges[i].child, buf, out);
            * = buf.pop();
        }
    }

    /// Find all stored strings starting with `prefix`. Caller owns returned slices and outer array.
    pub fn find(allocator: std.mem.Allocator, prefix: []const u8): ([][]u8)! {
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        let cur: usize = 0;
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            if (nxt := _.findChild(cur, prefix[i])) {
                cur = nxt;
            } else {
                return try out.toOwnedSlice(allocator);
            }
        }
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        defer buf.deinit(allocator);
        try buf.appendSlice(allocator, prefix);
        try _.collectSubtree(allocator, cur, *buf, *out);
        return try out.toOwnedSlice(allocator);
    }

    /// Clear all stored strings, resetting to an empty root node.
    pub fn clear(*_)! {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].edges.deinit(_.allocator);
        }
        _.nodes.clearRetainingCapacity();
        try _.nodes.append(_.allocator, TrieNode{ edges: .empty, is_terminal: false });
        _.count = 0;
    }
}

// ============================================================================
// 2. TrieMap<V> (trie-map.js) — Prefix Trie Mapping Strings to Values
// ============================================================================

/// Entry returned by `TrieMap.find(prefix)`.
pub struct TrieMapEntry<V> {
    key: []u8,
    value: V,
}

/// Internal node for TrieMap<V>.
pub struct TrieMapNode<V> {
    edges: std.ArrayListUnmanaged(TrieEdge) = .empty,
    has_value: bool = false,
    value: V = undefined,
}

/// Prefix TrieMap<V> mapping byte strings to values of type `V` with O(|key|)
/// lookup/update/delete and prefix search (`find`, `longestPrefix`).
pub struct TrieMap<V> {
    nodes: std.ArrayListUnmanaged(TrieMapNode<V>) = .empty,
    count: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty TrieMap.
    pub static fn init(allocator: std.mem.Allocator): TrieMap<V>! {
        let tm = TrieMap<V>{
            nodes: .empty,
            count: 0,
            allocator: allocator,
        };
        try tm.nodes.append(allocator, TrieMapNode<V>{
            edges: .empty,
            has_value: false,
        });
        return tm;
    }

    /// Free all node edge lists and arena.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].edges.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
        _.count = 0;
    }

    /// Number of key-value pairs stored.
    pub fn size(): usize {
        return _.count;
    }

    /// Returns true if empty.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    fn findChild(node_idx: usize, b: u8): usize? {
        const edges = _.nodes.items[node_idx].edges.items;
        let i: usize = 0;
        while (i < edges.len) : (i += 1) {
            if (edges[i].byte == b) return edges[i].child;
        }
        return null;
    }

    /// Insert or update `(key, value)` in the TrieMap.
    pub fn set(*_, key: []const u8, value: V)! {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < key.len) : (i += 1) {
            const b = key[i];
            if (nxt := _.findChild(cur, b)) {
                cur = nxt;
            } else {
                const new_idx = _.nodes.items.len;
                try _.nodes.append(_.allocator, TrieMapNode<V>{
                    edges: .empty,
                    has_value: false,
                });
                try _.nodes.items[cur].edges.append(_.allocator, TrieEdge{
                    byte: b,
                    child: new_idx,
                });
                cur = new_idx;
            }
        }
        if (!_.nodes.items[cur].has_value) {
            _.nodes.items[cur].has_value = true;
            _.count += 1;
        }
        _.nodes.items[cur].value = value;
    }

    /// Retrieve value associated with `key`, or null if absent.
    pub fn get(key: []const u8): V? {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < key.len) : (i += 1) {
            if (nxt := _.findChild(cur, key[i])) {
                cur = nxt;
            } else {
                return null;
            }
        }
        if (!_.nodes.items[cur].has_value) return null;
        return _.nodes.items[cur].value;
    }

    /// Returns true if `key` exists in the TrieMap.
    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    /// Update value for `key` via `updater(current_val?) -> new_val`.
    pub fn update(*_, key: []const u8, updater: fn(V?) V)! {
        const cur = _.get(key);
        const next_val = updater(cur);
        try _.set(key, next_val);
    }

    /// Delete `key` from the TrieMap. Returns true if it existed.
    pub fn delete(*_, key: []const u8): bool {
        let cur: usize = 0;
        let i: usize = 0;
        while (i < key.len) : (i += 1) {
            if (nxt := _.findChild(cur, key[i])) {
                cur = nxt;
            } else {
                return false;
            }
        }
        if (!_.nodes.items[cur].has_value) return false;
        _.nodes.items[cur].has_value = false;
        _.count -= 1;
        return true;
    }

    /// Alias for `delete`.
    pub fn remove(*_, key: []const u8): bool {
        return _.delete(key);
    }

    /// Collect all `(key, value)` entries in subtree `node_idx`.
    fn collectEntries(
        allocator: std.mem.Allocator,
        node_idx: usize,
        buf: *std.ArrayListUnmanaged(u8),
        out: *std.ArrayListUnmanaged(TrieMapEntry<V>),
    )! {
        if (_.nodes.items[node_idx].has_value) {
            let copy = try allocator.alloc(u8, buf.items.len);
            if (buf.items.len > 0) {
                @memcpy(copy, buf.items);
            }
            try out.append(allocator, TrieMapEntry<V>{
                key: copy,
                value: _.nodes.items[node_idx].value,
            });
        }
        const edges = _.nodes.items[node_idx].edges.items;
        let i: usize = 0;
        while (i < edges.len) : (i += 1) {
            try buf.append(allocator, edges[i].byte);
            try _.collectEntries(allocator, edges[i].child, buf, out);
            * = buf.pop();
        }
    }

    /// Return all `(key, value)` entries whose keys start with `prefix`.
    pub fn find(allocator: std.mem.Allocator, prefix: []const u8): ([]TrieMapEntry<V>)! {
        let out: std.ArrayListUnmanaged(TrieMapEntry<V>) = .empty;
        let cur: usize = 0;
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            if (nxt := _.findChild(cur, prefix[i])) {
                cur = nxt;
            } else {
                return try out.toOwnedSlice(allocator);
            }
        }
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        defer buf.deinit(allocator);
        try buf.appendSlice(allocator, prefix);
        try _.collectEntries(allocator, cur, *buf, *out);
        return try out.toOwnedSlice(allocator);
    }

    /// Clear all entries retaining root node.
    pub fn clear(*_)! {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            _.nodes.items[i].edges.deinit(_.allocator);
        }
        _.nodes.clearRetainingCapacity();
        try _.nodes.append(_.allocator, TrieMapNode<V>{
            edges: .empty,
            has_value: false,
        });
        _.count = 0;
    }
}

// ============================================================================
// 3. SemiDynamicTrie (semi-dynamic-trie.js) — Compact Append-Only Flat Trie
// ============================================================================

const SDT_NONE: u32 = std.math.maxInt(u32);

/// Flat node for SemiDynamicTrie using first-child / next-sibling pointers
/// for cache-friendly compact memory layout (zero per-node ArrayList overhead).
pub struct SemiDynamicNode {
    byte: u8 = 0,
    is_terminal: bool = false,
    first_child: u32 = SDT_NONE,
    next_sibling: u32 = SDT_NONE,
}

/// SemiDynamicTrie: compact append-only trie using flat parallel node storage
/// (left-child right-sibling representation), matching mnemonist `semi-dynamic-trie.js`.
pub struct SemiDynamicTrie {
    nodes: std.ArrayListUnmanaged(SemiDynamicNode) = .empty,
    count: usize = 0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Create an empty SemiDynamicTrie.
    pub static fn init(allocator: std.mem.Allocator): SemiDynamicTrie! {
        let t = SemiDynamicTrie{
            nodes: .empty,
            count: 0,
            allocator: allocator,
        };
        try t.nodes.append(allocator, SemiDynamicNode{});
        return t;
    }

    /// Free node array.
    pub fn deinit(*_) {
        _.nodes.deinit(_.allocator);
        _.count = 0;
    }

    /// Number of distinct strings inserted.
    pub fn size(): usize {
        return _.count;
    }

    /// Total number of internal trie nodes allocated.
    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    fn findChild(parent_idx: u32, b: u8): u32? {
        let cur = _.nodes.items[usize(parent_idx)].first_child;
        while (cur != SDT_NONE) {
            if (_.nodes.items[usize(cur)].byte == b) return cur;
            cur = _.nodes.items[usize(cur)].next_sibling;
        }
        return null;
    }

    /// Add `word` to the SemiDynamicTrie. Returns true if newly added.
    pub fn add(*_, word: []const u8): bool! {
        let cur: u32 = 0;
        let i: usize = 0;
        while (i < word.len) : (i += 1) {
            const b = word[i];
            if (nxt := _.findChild(cur, b)) {
                cur = nxt;
            } else {
                const new_idx: u32 = u32(_.nodes.items.len);
                const old_first = _.nodes.items[usize(cur)].first_child;
                try _.nodes.append(_.allocator, SemiDynamicNode{
                    byte: b,
                    is_terminal: false,
                    first_child: SDT_NONE,
                    next_sibling: old_first,
                });
                _.nodes.items[usize(cur)].first_child = new_idx;
                cur = new_idx;
            }
        }
        if (_.nodes.items[usize(cur)].is_terminal) return false;
        _.nodes.items[usize(cur)].is_terminal = true;
        _.count += 1;
        return true;
    }

    /// Check if `word` exists in the trie.
    pub fn has(word: []const u8): bool {
        let cur: u32 = 0;
        let i: usize = 0;
        while (i < word.len) : (i += 1) {
            if (nxt := _.findChild(cur, word[i])) {
                cur = nxt;
            } else {
                return false;
            }
        }
        return _.nodes.items[usize(cur)].is_terminal;
    }

    fn collectDFS(
        allocator: std.mem.Allocator,
        node_idx: u32,
        buf: *std.ArrayListUnmanaged(u8),
        out: *std.ArrayListUnmanaged([]u8),
    )! {
        const node = _.nodes.items[usize(node_idx)];
        if (node.is_terminal) {
            let copy = try allocator.alloc(u8, buf.items.len);
            if (buf.items.len > 0) @memcpy(copy, buf.items);
            try out.append(allocator, copy);
        }
        let child = node.first_child;
        while (child != SDT_NONE) {
            const ch_node = _.nodes.items[usize(child)];
            try buf.append(allocator, ch_node.byte);
            try _.collectDFS(allocator, child, buf, out);
            * = buf.pop();
            child = ch_node.next_sibling;
        }
    }

    /// Return all strings starting with `prefix`.
    pub fn find(allocator: std.mem.Allocator, prefix: []const u8): ([][]u8)! {
        let out: std.ArrayListUnmanaged([]u8) = .empty;
        let cur: u32 = 0;
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            if (nxt := _.findChild(cur, prefix[i])) {
                cur = nxt;
            } else {
                return try out.toOwnedSlice(allocator);
            }
        }
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        defer buf.deinit(allocator);
        try buf.appendSlice(allocator, prefix);
        try _.collectDFS(allocator, cur, *buf, *out);
        return try out.toOwnedSlice(allocator);
    }

    /// Clear all nodes and reset to root.
    pub fn clear(*_)! {
        _.nodes.clearRetainingCapacity();
        try _.nodes.append(_.allocator, SemiDynamicNode{});
        _.count = 0;
    }
}
