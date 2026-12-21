// Doubly-linked-list LRU cache for AWS4 derived signing keys (port of aws4/lru.js)
const std = @import("std");

pub struct LruNode {
    pub key: []u8,
    pub val: [32]u8,
    pub prev: (*LruNode)? = null,
    pub next: (*LruNode)? = null,
}

pub struct LruCache {
    pub alloc: std.mem.Allocator,
    pub capacity: usize,
    pub remaining: usize,
    pub map: std.StringHashMap(*LruNode),
    pub first: (*LruNode)? = null,
    pub last: (*LruNode)? = null,

    pub static fn init(alloc: std.mem.Allocator, capacity: usize): LruCache {
        return LruCache { alloc: alloc, capacity: capacity, remaining: capacity, map: std.StringHashMap(*LruNode).init(alloc) };
    }

    pub fn deinit(*_) {
        let cur = _.first;
        while (node := cur) {
            cur = node.next;
            unsafe { _.alloc.free(node.key); }
            unsafe { _.alloc.destroy(node); }
        }
        _.map.deinit();
        _.first = null;
        _.last = null;
    }

    pub fn count(): usize { return _.map.count(); }

    pub fn get(*_, key: []const u8): ([32]u8)? {
        const node = _.map.get(key) ?? return null;
        _.moveToFront(node);
        return node.val;
    }

    pub fn set(*_, key: []const u8, val: [32]u8): !bool {
        if (node := _.map.get(key)) {
            node.val = val;
            _.moveToFront(node);
            return true;
        }
        if (_.remaining == 0) _.prune();
        if (_.remaining == 0) return false;
        const key_dup = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(key_dup); } }
        let node = try unsafe { _.alloc.create(LruNode) };
        errdefer { unsafe { _.alloc.destroy(node); } }
        node.* = LruNode { key: key_dup, val: val };
        try _.map.put(key_dup, node);
        _.remaining -= 1;
        _.moveToFront(node);
        return true;
    }

    pub fn prune(*_) {
        const last_node = _.last ?? return;
        _.removeNode(last_node);
        * = _.map.remove(last_node.key);
        unsafe { _.alloc.free(last_node.key); }
        unsafe { _.alloc.destroy(last_node); }
        _.remaining += 1;
    }

    fn moveToFront(*_, node: *LruNode) {
        if (_.first == node) return;
        _.removeNode(node);
        if (head := _.first) {
            node.prev = null;
            head.prev = node;
            node.next = head;
            _.first = node;
        } else {
            _.first = node;
            _.last = node;
        }
    }

    fn removeNode(*_, node: *LruNode) {
        if (_.first == node) { _.first = node.next; } else if (p := node.prev) { p.next = node.next; }
        if (_.last == node) { _.last = node.prev; } else if (n := node.next) { n.prev = node.prev; }
        node.prev = null;
        node.next = null;
    }
}
