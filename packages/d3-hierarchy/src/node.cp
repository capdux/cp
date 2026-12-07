const std = @import("std");

pub const HierarchyError = error {
    DuplicateId,
    MissingParent,
    AmbiguousRoot,
    NoRoot,
    CycleDetected,
    InvalidPath,
};

pub struct Link {
    pub source: usize,
    pub target: usize,
}

pub struct Node {
    pub id: []const u8 = "",
    pub data_value: f64 = 0.0,
    pub value: f64 = 0.0,
    pub depth: usize = 0,
    pub height: usize = 0,
    pub parent: usize? = null,
    pub children: std.ArrayListUnmanaged(usize) = .empty,
    pub x: f64 = 0.0,
    pub y: f64 = 0.0,
    pub r: f64 = 0.0,
    pub x0: f64 = 0.0,
    pub y0: f64 = 0.0,
    pub x1: f64 = 0.0,
    pub y1: f64 = 0.0,
}

pub struct Hierarchy {
    pub allocator: std.mem.Allocator,
    pub nodes: std.ArrayListUnmanaged(Node),
    pub root: usize,

    pub static fn init(allocator: std.mem.Allocator, root_id: []const u8, root_val: f64): !Hierarchy {
        let h = Hierarchy {
            allocator: allocator,
            nodes: .empty,
            root: 0,
        };
        try h.nodes.append(allocator, Node {
            id: root_id,
            data_value: root_val,
            value: root_val,
            depth: 0,
            height: 0,
        });
        return h;
    }

    pub fn deinit(*_) {
        for (i of 0.._.nodes.items.len) {
            _.nodes.items[i].children.deinit(_.allocator);
        }
        _.nodes.deinit(_.allocator);
    }

    pub fn addChild(*_, parent_idx: usize, id: []const u8, val: f64): !usize {
        const idx = _.nodes.items.len;
        const p_depth = _.nodes.items[parent_idx].depth;
        try _.nodes.append(_.allocator, Node {
            id: id,
            data_value: val,
            value: val,
            depth: p_depth + 1,
            height: 0,
            parent: parent_idx,
        });
        try _.nodes.items[parent_idx].children.append(_.allocator, idx);
        _.updateHeightsFrom(idx);
        return idx;
    }

    pub fn updateHeightsFrom(*_, start_idx: usize) {
        let cur: usize? = start_idx;
        let h: usize = 0;
        while (cur != null) {
            const idx = cur.?;
            if (h > _.nodes.items[idx].height) {
                _.nodes.items[idx].height = h;
            }
            cur = _.nodes.items[idx].parent;
            h += 1;
        }
    }

    pub fn computeHeights(*_) {
        for (i of 0.._.nodes.items.len) {
            _.nodes.items[i].height = 0;
        }
        for (i of 0.._.nodes.items.len) {
            if (_.nodes.items[i].children.items.len == 0) {
                _.updateHeightsFrom(i);
            }
        }
    }

    pub fn count(*_): !void {
        const order = try _.postOrder(_.allocator, _.root);
        defer _.allocator.free(order);
        for (i of 0..order.len) {
            const idx = order[i];
            const ch = _.nodes.items[idx].children.items;
            if (ch.len == 0) {
                _.nodes.items[idx].value = 1.0;
            } else {
                let total: f64 = 0.0;
                for (j of 0..ch.len) {
                    total += _.nodes.items[ch[j]].value;
                }
                _.nodes.items[idx].value = total;
            }
        }
    }

    pub fn sum(*_): !void {
        const order = try _.postOrder(_.allocator, _.root);
        defer _.allocator.free(order);
        for (i of 0..order.len) {
            const idx = order[i];
            let total: f64 = _.nodes.items[idx].data_value;
            const ch = _.nodes.items[idx].children.items;
            for (j of 0..ch.len) {
                total += _.nodes.items[ch[j]].value;
            }
            _.nodes.items[idx].value = total;
        }
    }

    pub fn sortByValueDesc(*_) {
        for (i of 0.._.nodes.items.len) {
            let ch = _.nodes.items[i].children.items;
            if (ch.len <= 1) continue;
            // Insertion sort descending by (height, value) or value desc
            for (a of 1..ch.len) {
                const key = ch[a];
                const key_val = _.nodes.items[key].value;
                let b: usize = a;
                while (b > 0 && _.nodes.items[ch[b - 1]].value < key_val) {
                    ch[b] = ch[b - 1];
                    b -= 1;
                }
                ch[b] = key;
            }
        }
    }

    pub fn sortByHeightThenValueDesc(*_) {
        for (i of 0.._.nodes.items.len) {
            let ch = _.nodes.items[i].children.items;
            if (ch.len <= 1) continue;
            for (a of 1..ch.len) {
                const key = ch[a];
                const kh = _.nodes.items[key].height;
                const kv = _.nodes.items[key].value;
                let b: usize = a;
                while (b > 0) {
                    const prev = ch[b - 1];
                    const ph = _.nodes.items[prev].height;
                    const pv = _.nodes.items[prev].value;
                    if (ph < kh || (ph == kh && pv < kv)) {
                        ch[b] = prev;
                        b -= 1;
                    } else {
                        break;
                    }
                }
                ch[b] = key;
            }
        }
    }

    pub fn preOrder(alloc: std.mem.Allocator, start: usize): ![]usize {
        let out: std.ArrayListUnmanaged(usize) = .empty;
        errdefer out.deinit(alloc);
        let stack: std.ArrayListUnmanaged(usize) = .empty;
        defer stack.deinit(alloc);
        try stack.append(alloc, start);
        while (stack.items.len > 0) {
            const idx = stack.pop().?;
            try out.append(alloc, idx);
            const ch = _.nodes.items[idx].children.items;
            let k: usize = ch.len;
            while (k > 0) {
                k -= 1;
                try stack.append(alloc, ch[k]);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn postOrder(alloc: std.mem.Allocator, start: usize): ![]usize {
        let stack: std.ArrayListUnmanaged(usize) = .empty;
        defer stack.deinit(alloc);
        let rev: std.ArrayListUnmanaged(usize) = .empty;
        errdefer rev.deinit(alloc);
        try stack.append(alloc, start);
        while (stack.items.len > 0) {
            const idx = stack.pop().?;
            try rev.append(alloc, idx);
            const ch = _.nodes.items[idx].children.items;
            for (i of 0..ch.len) {
                try stack.append(alloc, ch[i]);
            }
        }
        let out = try rev.toOwnedSlice(alloc);
        std.mem.reverse(usize, out);
        return out;
    }

    pub fn bfsOrder(alloc: std.mem.Allocator, start: usize): ![]usize {
        let out: std.ArrayListUnmanaged(usize) = .empty;
        errdefer out.deinit(alloc);
        try out.append(alloc, start);
        let head: usize = 0;
        while (head < out.items.len) {
            const idx = out.items[head];
            head += 1;
            const ch = _.nodes.items[idx].children.items;
            for (i of 0..ch.len) {
                try out.append(alloc, ch[i]);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn ancestors(alloc: std.mem.Allocator, start: usize): ![]usize {
        let out: std.ArrayListUnmanaged(usize) = .empty;
        errdefer out.deinit(alloc);
        let cur: usize? = start;
        while (cur != null) {
            try out.append(alloc, cur.?);
            cur = _.nodes.items[cur.?].parent;
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn descendants(alloc: std.mem.Allocator, start: usize): ![]usize {
        return try _.bfsOrder(alloc, start);
    }

    pub fn leaves(alloc: std.mem.Allocator, start: usize): ![]usize {
        const order = try _.preOrder(alloc, start);
        defer alloc.free(order);
        let out: std.ArrayListUnmanaged(usize) = .empty;
        errdefer out.deinit(alloc);
        for (i of 0..order.len) {
            if (_.nodes.items[order[i]].children.items.len == 0) {
                try out.append(alloc, order[i]);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn links(alloc: std.mem.Allocator, start: usize): ![]Link {
        const order = try _.preOrder(alloc, start);
        defer alloc.free(order);
        let out: std.ArrayListUnmanaged(Link) = .empty;
        errdefer out.deinit(alloc);
        for (i of 0..order.len) {
            const idx = order[i];
            if (idx != start && _.nodes.items[idx].parent != null) {
                try out.append(alloc, Link { source: _.nodes.items[idx].parent.?, target: idx });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    pub fn leastCommonAncestor(a_in: usize, b_in: usize): usize {
        let a = a_in;
        let b = b_in;
        if (a == b) return a;
        while (_.nodes.items[a].depth > _.nodes.items[b].depth) {
            a = _.nodes.items[a].parent orelse break;
        }
        while (_.nodes.items[b].depth > _.nodes.items[a].depth) {
            b = _.nodes.items[b].parent orelse break;
        }
        while (a != b) {
            const pa = _.nodes.items[a].parent;
            const pb = _.nodes.items[b].parent;
            if (pa == null || pb == null) break;
            a = pa.?;
            b = pb.?;
        }
        return a;
    }

    pub fn pathBetween(alloc: std.mem.Allocator, start: usize, end: usize): ![]usize {
        const lca = _.leastCommonAncestor(start, end);
        let out: std.ArrayListUnmanaged(usize) = .empty;
        errdefer out.deinit(alloc);
        let cur = start;
        try out.append(alloc, cur);
        while (cur != lca) {
            cur = _.nodes.items[cur].parent orelse break;
            try out.append(alloc, cur);
        }
        const k = out.items.len;
        cur = end;
        while (cur != lca) {
            try out.append(alloc, cur);
            cur = _.nodes.items[cur].parent orelse break;
        }
        std.mem.reverse(usize, out.items[k..out.items.len]);
        return try out.toOwnedSlice(alloc);
    }

    pub fn findById(target_id: []const u8): usize? {
        for (i of 0.._.nodes.items.len) {
            if (std.mem.eql(u8, _.nodes.items[i].id, target_id)) return i;
        }
        return null;
    }
}

pub struct StratifyRow {
    pub id: []const u8,
    pub parent_id: ([]const u8)? = null,
    pub value: f64 = 0.0,
}

pub fn stratify(allocator: std.mem.Allocator, rows: []const StratifyRow): !Hierarchy {
    let h = Hierarchy {
        allocator: allocator,
        nodes: .empty,
        root: 0,
    };
    errdefer h.deinit();

    let id_map: std.StringHashMapUnmanaged(usize) = .{};
    defer id_map.deinit(allocator);

    for (i of 0..rows.len) {
        if (id_map.contains(rows[i].id)) return HierarchyError.DuplicateId;
        try id_map.put(allocator, rows[i].id, i);
        try h.nodes.append(allocator, Node {
            id: rows[i].id,
            data_value: rows[i].value,
            value: rows[i].value,
        });
    }

    let root_opt: usize? = null;
    for (i of 0..rows.len) {
        const pid = rows[i].parent_id;
        if (pid == null || pid.?.len == 0) {
            if (root_opt != null) return HierarchyError.AmbiguousRoot;
            root_opt = i;
        } else {
            const p_idx = id_map.get(pid.?) orelse return HierarchyError.MissingParent;
            h.nodes.items[i].parent = p_idx;
            try h.nodes.items[p_idx].children.append(allocator, i);
        }
    }

    if (root_opt == null) return HierarchyError.NoRoot;
    h.root = root_opt.?;

    // Compute depths via BFS & detect cycles
    let queue: std.ArrayListUnmanaged(usize) = .empty;
    defer queue.deinit(allocator);
    try queue.append(allocator, h.root);
    let head: usize = 0;
    while (head < queue.items.len) {
        const idx = queue.items[head];
        head += 1;
        const d = h.nodes.items[idx].depth;
        const ch = h.nodes.items[idx].children.items;
        for (j of 0..ch.len) {
            if (h.nodes.items[ch[j]].depth != 0 || ch[j] == h.root) {
                return HierarchyError.CycleDetected;
            }
            h.nodes.items[ch[j]].depth = d + 1;
            try queue.append(allocator, ch[j]);
        }
    }
    if (queue.items.len != rows.len) return HierarchyError.CycleDetected;
    h.computeHeights();
    return h;
}
