// Mnemonist 0.40.8 — StaticIntervalTree
// Migrated from static-interval-tree.js.
// Centered static interval tree for fast point stabbing and interval overlap queries.

const std = @import("std");

// ============================================================================
// 1. Interval<T> & StaticIntervalTree<T> (static-interval-tree.js)
// ============================================================================

const IT_NONE: usize = std.math.maxInt(usize);

/// Closed interval `[start, end]` carrying an associated payload `value`.
pub struct Interval<T> {
    start: f64,
    end: f64,
    value: T,

    /// Create a normalized closed interval `[min(a, b), max(a, b)]`.
    pub static fn init(a: f64, b: f64, value: T): Interval<T> {
        if (a <= b) {
            return Interval<T>{ start: a, end: b, value: value };
        }
        return Interval<T>{ start: b, end: a, value: value };
    }

    /// Returns true if `point` lies within `[start, end]`.
    pub fn containsPoint(point: f64): bool {
        return point >= _.start && point <= _.end;
    }

    /// Returns true if this interval overlaps `[q_start, q_end]`.
    pub fn overlaps(q_start: f64, q_end: f64): bool {
        return _.start <= q_end && _.end >= q_start;
    }

    /// Returns true if this interval is completely contained within `[q_start, q_end]`.
    pub fn containedIn(q_start: f64, q_end: f64): bool {
        return _.start >= q_start && _.end <= q_end;
    }

    /// Span length `end - start`.
    pub fn span(): f64 {
        return _.end - _.start;
    }

    /// Midpoint `(start + end) * 0.5`.
    pub fn midpoint(): f64 {
        return (_.start + _.end) * 0.5;
    }
}

/// Internal node of a centered StaticIntervalTree.
pub struct IntervalTreeNode<T> {
    center: f64 = 0.0,
    left: usize = IT_NONE,
    right: usize = IT_NONE,
    /// Intervals overlapping `center`, sorted ascending by `start`.
    by_start: []Interval<T> = [],
    /// Intervals overlapping `center`, sorted descending by `end`.
    by_end: []Interval<T> = [],
}

/// Sort a slice of `Interval<T>` ascending by `start` (tie-break by `end`).
fn sortIntervalsByStart(comptime T: type, slice: []Interval<T>) {
    if (slice.len <= 1) return;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && (slice[j - 1].start > key.start || (slice[j - 1].start == key.start && slice[j - 1].end > key.end))) : (j -= 1) {
            slice[j] = slice[j - 1];
        }
        slice[j] = key;
    }
}

/// Sort a slice of `Interval<T>` descending by `end` (tie-break by `start`).
fn sortIntervalsByEndDesc(comptime T: type, slice: []Interval<T>) {
    if (slice.len <= 1) return;
    let i: usize = 1;
    while (i < slice.len) : (i += 1) {
        const key = slice[i];
        let j: usize = i;
        while (j > 0 && (slice[j - 1].end < key.end || (slice[j - 1].end == key.end && slice[j - 1].start > key.start))) : (j -= 1) {
            slice[j] = slice[j - 1];
        }
        slice[j] = key;
    }
}

/// Sort a slice of f64 endpoints ascending (insertion/shell sort for small/medium arrays).
fn sortEndpointsAsc(slice: []f64) {
    const n = slice.len;
    if (n <= 1) return;
    let gap: usize = n >> 1;
    while (gap > 0) : (gap >>= 1) {
        let i: usize = gap;
        while (i < n) : (i += 1) {
            const temp = slice[i];
            let j = i;
            while (j >= gap && slice[j - gap] > temp) : (j -= gap) {
                slice[j] = slice[j - gap];
            }
            slice[j] = temp;
        }
    }
}

/// Centered Static Interval Tree supporting O(log N + K) point stabbing and
/// interval overlap queries over an immutable collection of intervals.
pub struct StaticIntervalTree<T> {
    nodes: std.ArrayListUnmanaged(IntervalTreeNode<T>) = .empty,
    root: usize = IT_NONE,
    count: usize = 0,
    min_start: f64 = 0.0,
    max_end: f64 = 0.0,
    allocator: std.mem.Allocator = std.heap.page_allocator,

    /// Build a StaticIntervalTree from a slice of `Interval<T>`.
    pub static fn fromIntervals(allocator: std.mem.Allocator, intervals: []const Interval<T>): StaticIntervalTree<T>! {
        let tree = StaticIntervalTree<T>{
            nodes: .empty,
            root: IT_NONE,
            count: intervals.len,
            min_start: 0.0,
            max_end: 0.0,
            allocator: allocator,
        };
        if (intervals.len == 0) return tree;

        let min_s = intervals[0].start;
        let max_e = intervals[0].end;
        let i: usize = 1;
        while (i < intervals.len) : (i += 1) {
            if (intervals[i].start < min_s) min_s = intervals[i].start;
            if (intervals[i].end > max_e) max_e = intervals[i].end;
        }
        tree.min_start = min_s;
        tree.max_end = max_e;

        tree.root = try tree.buildNode(intervals);
        return tree;
    }

    /// Recursive builder partitioning intervals around the median endpoint.
    fn buildNode(*_, intervals: []const Interval<T>): usize! {
        if (intervals.len == 0) return IT_NONE;

        // Collect all endpoints to find the median center
        let endpoints = try _.allocator.alloc(f64, intervals.len * 2);
        defer _.allocator.free(endpoints);
        let i: usize = 0;
        while (i < intervals.len) : (i += 1) {
            endpoints[i * 2] = intervals[i].start;
            endpoints[i * 2 + 1] = intervals[i].end;
        }
        sortEndpointsAsc(endpoints);
        const center = endpoints[endpoints.len >> 1];

        let left_list: std.ArrayListUnmanaged(Interval<T>) = .empty;
        defer left_list.deinit(_.allocator);
        let right_list: std.ArrayListUnmanaged(Interval<T>) = .empty;
        defer right_list.deinit(_.allocator);
        let center_list: std.ArrayListUnmanaged(Interval<T>) = .empty;
        defer center_list.deinit(_.allocator);

        i = 0;
        while (i < intervals.len) : (i += 1) {
            const iv = intervals[i];
            if (iv.end < center) {
                try left_list.append(_.allocator, iv);
            } else if (iv.start > center) {
                try right_list.append(_.allocator, iv);
            } else {
                try center_list.append(_.allocator, iv);
            }
        }

        // Guard against degenerate recursion where all intervals fall on one side
        if (center_list.items.len == 0) {
            // Fall back to midpoint of first interval
            const fallback_center = intervals[0].midpoint();
            left_list.clearRetainingCapacity();
            right_list.clearRetainingCapacity();
            i = 0;
            while (i < intervals.len) : (i += 1) {
                const iv = intervals[i];
                if (iv.end < fallback_center) {
                    try left_list.append(_.allocator, iv);
                } else if (iv.start > fallback_center) {
                    try right_list.append(_.allocator, iv);
                } else {
                    try center_list.append(_.allocator, iv);
                }
            }
            return try _.finalizeNode(fallback_center, center_list.items, left_list.items, right_list.items);
        }

        return try _.finalizeNode(center, center_list.items, left_list.items, right_list.items);
    }

    fn finalizeNode(
        *_,
        center: f64,
        center_items: []const Interval<T>,
        left_items: []const Interval<T>,
        right_items: []const Interval<T>,
    ): usize! {
        let by_start = try _.allocator.alloc(Interval(T), center_items.len);
        let by_end = try _.allocator.alloc(Interval(T), center_items.len);
        if (center_items.len > 0) {
            @memcpy(by_start, center_items);
            @memcpy(by_end, center_items);
            sortIntervalsByStart(T, by_start);
            sortIntervalsByEndDesc(T, by_end);
        }

        const node_idx = _.nodes.items.len;
        try _.nodes.append(_.allocator, IntervalTreeNode<T>{
            center: center,
            left: IT_NONE,
            right: IT_NONE,
            by_start: by_start,
            by_end: by_end,
        });

        const left_idx = if (left_items.len > 0) try _.buildNode(left_items) else IT_NONE;
        const right_idx = if (right_items.len > 0) try _.buildNode(right_items) else IT_NONE;
        _.nodes.items[node_idx].left = left_idx;
        _.nodes.items[node_idx].right = right_idx;
        return node_idx;
    }

    /// Free all node buffers and tree arena.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            if (_.nodes.items[i].by_start.len > 0) {
                _.allocator.free(_.nodes.items[i].by_start);
            }
            if (_.nodes.items[i].by_end.len > 0) {
                _.allocator.free(_.nodes.items[i].by_end);
            }
        }
        _.nodes.deinit(_.allocator);
        _.root = IT_NONE;
        _.count = 0;
    }

    /// Total number of intervals stored in the tree.
    pub fn size(): usize {
        return _.count;
    }

    /// Returns true if the tree contains no intervals.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Minimum start coordinate across all intervals (0.0 if empty).
    pub fn minBound(): f64 {
        return _.min_start;
    }

    /// Maximum end coordinate across all intervals (0.0 if empty).
    pub fn maxBound(): f64 {
        return _.max_end;
    }

    /// Return all intervals containing `point` (`start <= point <= end`).
    pub fn intervalsContainingPoint(allocator: std.mem.Allocator, point: f64): ([]Interval<T>)! {
        let out: std.ArrayListUnmanaged(Interval<T>) = .empty;
        if (_.root == IT_NONE || point < _.min_start || point > _.max_end) {
            return try out.toOwnedSlice(allocator);
        }

        let cur = _.root;
        while (cur != IT_NONE) {
            const node = _.nodes.items[cur];
            if (point < node.center) {
                let i: usize = 0;
                while (i < node.by_start.len) : (i += 1) {
                    const iv = node.by_start[i];
                    if (iv.start <= point) {
                        try out.append(allocator, iv);
                    } else {
                        break;
                    }
                }
                cur = node.left;
            } else if (point > node.center) {
                let i: usize = 0;
                while (i < node.by_end.len) : (i += 1) {
                    const iv = node.by_end[i];
                    if (iv.end >= point) {
                        try out.append(allocator, iv);
                    } else {
                        break;
                    }
                }
                cur = node.right;
            } else {
                // point == node.center: every interval at this node contains center
                let i: usize = 0;
                while (i < node.by_start.len) : (i += 1) {
                    try out.append(allocator, node.by_start[i]);
                }
                break;
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Count how many intervals contain `point` without allocating.
    pub fn pointCount(point: f64): usize {
        if (_.root == IT_NONE || point < _.min_start || point > _.max_end) return 0;
        let total: usize = 0;
        let cur = _.root;
        while (cur != IT_NONE) {
            const node = _.nodes.items[cur];
            if (point < node.center) {
                let i: usize = 0;
                while (i < node.by_start.len) : (i += 1) {
                    if (node.by_start[i].start <= point) {
                        total += 1;
                    } else {
                        break;
                    }
                }
                cur = node.left;
            } else if (point > node.center) {
                let i: usize = 0;
                while (i < node.by_end.len) : (i += 1) {
                    if (node.by_end[i].end >= point) {
                        total += 1;
                    } else {
                        break;
                    }
                }
                cur = node.right;
            } else {
                total += node.by_start.len;
                break;
            }
        }
        return total;
    }

    /// Return all intervals overlapping the closed range `[low, high]`.
    pub fn intervalsOverlappingInterval(allocator: std.mem.Allocator, low_in: f64, high_in: f64): ([]Interval<T>)! {
        let out: std.ArrayListUnmanaged(Interval<T>) = .empty;
        if (_.root == IT_NONE) return try out.toOwnedSlice(allocator);
        const low = if (low_in <= high_in) low_in else high_in;
        const high = if (low_in <= high_in) high_in else low_in;
        if (high < _.min_start || low > _.max_end) {
            return try out.toOwnedSlice(allocator);
        }

        let stack: std.ArrayListUnmanaged(usize) = .empty;
        defer stack.deinit(allocator);
        try stack.append(allocator, _.root);

        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            const node = _.nodes.items[cur];

            if (high < node.center) {
                // Query lies strictly left of center: check intervals with start <= high
                let i: usize = 0;
                while (i < node.by_start.len) : (i += 1) {
                    const iv = node.by_start[i];
                    if (iv.start <= high) {
                        try out.append(allocator, iv);
                    } else {
                        break;
                    }
                }
                if (node.left != IT_NONE) try stack.append(allocator, node.left);
            } else if (low > node.center) {
                // Query lies strictly right of center: check intervals with end >= low
                let i: usize = 0;
                while (i < node.by_end.len) : (i += 1) {
                    const iv = node.by_end[i];
                    if (iv.end >= low) {
                        try out.append(allocator, iv);
                    } else {
                        break;
                    }
                }
                if (node.right != IT_NONE) try stack.append(allocator, node.right);
            } else {
                // Query spans node.center: all intervals at this node overlap [low, high]
                let i: usize = 0;
                while (i < node.by_start.len) : (i += 1) {
                    try out.append(allocator, node.by_start[i]);
                }
                if (node.left != IT_NONE) try stack.append(allocator, node.left);
                if (node.right != IT_NONE) try stack.append(allocator, node.right);
            }
        }
        return try out.toOwnedSlice(allocator);
    }

    /// Count intervals overlapping `[low_in, high_in]`.
    pub fn overlapCount(allocator: std.mem.Allocator, low_in: f64, high_in: f64): usize! {
        const res = try _.intervalsOverlappingInterval(allocator, low_in, high_in);
        const n = res.len;
        allocator.free(res);
        return n;
    }

    /// Return all intervals completely contained within `[low_in, high_in]`.
    pub fn intervalsContainedInInterval(allocator: std.mem.Allocator, low_in: f64, high_in: f64): ([]Interval<T>)! {
        const low = if (low_in <= high_in) low_in else high_in;
        const high = if (low_in <= high_in) high_in else low_in;
        const overlapping = try _.intervalsOverlappingInterval(allocator, low, high);
        defer allocator.free(overlapping);

        let out: std.ArrayListUnmanaged(Interval<T>) = .empty;
        let i: usize = 0;
        while (i < overlapping.len) : (i += 1) {
            if (overlapping[i].containedIn(low, high)) {
                try out.append(allocator, overlapping[i]);
            }
        }
        return try out.toOwnedSlice(allocator);
    }
}
