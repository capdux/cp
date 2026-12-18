// packages/onig/src/region.cp — Capture group Region and CaptureTreeNode hierarchy
// Ported 1:1 from crates.io/onig@6.5.3 (src/region.rs & src/tree.rs)

import { CpVec } from "cap:col";
import { TraverseCallbackAt } from "./flags.cp";

/// Sentinel index representing an unmatched capture group (`ONIG_REGION_NOTPOS = -1`).
pub const REGION_NOTPOS: i64 = -1;

/// Byte-offset span `(start, end)` of a matched capture group.
pub struct RegionPos {
    pub start: usize;
    pub end: usize;

    pub static fn create(start: usize, end: usize): RegionPos {
        return RegionPos { start: start, end: end };
    }

    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    pub fn eq(other: RegionPos): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// Forward iterator over matched capture group positions in a `Region` (mirrors `RegionIter`).
pub struct RegionIter {
    pub starts: []const i64;
    pub ends: []const i64;
    pub index: usize;

    pub fn next(*_): RegionPos? {
        while (_.index < _.starts.len) {
            const idx = _.index;
            _.index += 1;
            const b = _.starts[idx];
            const e = _.ends[idx];
            if (b != REGION_NOTPOS && e != REGION_NOTPOS) {
                return RegionPos.create(b as usize, e as usize);
            }
        }
        return null;
    }
}

/// Capture history tree node (mirrors `onig::CaptureTreeNode` in `src/tree.rs`).
pub struct CaptureTreeNode {
    pub group: usize;
    pub start: usize;
    pub end: usize;
    pub child_indices: CpVec<usize>;

    pub static fn new(group: usize, start: usize, end: usize): CaptureTreeNode {
        return CaptureTreeNode {
            group: group,
            start: start,
            end: end,
            child_indices: CpVec<usize>.new(),
        };
    }

    pub fn deinit(*_) {
        _.child_indices.deinit();
    }

    pub fn pos(): RegionPos {
        return RegionPos.create(_.start, _.end);
    }

    pub fn len(): usize {
        return _.child_indices.len;
    }

    pub fn isEmpty(): bool {
        return _.child_indices.len == 0;
    }

    pub fn addChildIndex(*_, child_idx: usize) {
        _.child_indices.push(child_idx);
    }
}

/// Arena storing a `CaptureTreeNode` hierarchy for capture-history inspection.
pub struct CaptureTree {
    pub nodes: CpVec<CaptureTreeNode>;

    pub static fn new(): CaptureTree {
        return CaptureTree { nodes: CpVec<CaptureTreeNode>.new() };
    }

    pub fn deinit(*_) {
        while (_.nodes.len > 0) {
            const last = _.nodes.len - 1;
            if (n := _.nodes.getMut(last)) {
                n.deinit();
            }
            * = _.nodes.pop();
        }
        _.nodes.deinit();
    }

    pub fn addNode(*_, group: usize, start: usize, end: usize): usize {
        const idx = _.nodes.len;
        _.nodes.push(CaptureTreeNode.new(group, start, end));
        return idx;
    }

    pub fn linkChild(*_, parent_idx: usize, child_idx: usize) {
        if (p := _.nodes.getMut(parent_idx)) {
            p.addChildIndex(child_idx);
        }
    }

    pub fn len(): usize {
        return _.nodes.len;
    }

    pub fn isEmpty(): bool {
        return _.nodes.len == 0;
    }

    pub fn clear(*_) {
        while (_.nodes.len > 0) {
            const last = _.nodes.len - 1;
            if (n := _.nodes.getMut(last)) {
                n.deinit();
            }
            * = _.nodes.pop();
        }
    }
}

/// Represents a set of capture groups found in a search or match (mirrors `onig::Region`).
pub struct Region {
    pub beg: CpVec<i64>;
    pub end: CpVec<i64>;

    /// Creates a new empty `Region` (mirrors `Region::new()`).
    pub static fn new(): Region {
        return Region {
            beg: CpVec<i64>.new(),
            end: CpVec<i64>.new(),
        };
    }

    /// Creates a new `Region` pre-sized with `capacity` unmatched slots (`Region::with_capacity`).
    pub static fn withCapacity(capacity: usize): Region {
        let r = Region.new();
        r.reserve(capacity);
        return r;
    }

    pub fn deinit(*_) {
        _.beg.deinit();
        _.end.deinit();
    }

    /// Resets all slots in the region to `REGION_NOTPOS` (`Region::clear`).
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.beg.len) {
            _.beg.set(i, REGION_NOTPOS);
            _.end.set(i, REGION_NOTPOS);
            i += 1;
        }
    }

    /// Resizes the region to hold `new_len` capture group registers (`Region::reserve`).
    pub fn reserve(*_, new_len: usize) {
        while (_.beg.len < new_len) {
            _.beg.push(REGION_NOTPOS);
            _.end.push(REGION_NOTPOS);
        }
    }

    /// Returns the number of capture registers in this region (`Region::len`).
    pub fn len(): usize {
        return _.beg.len;
    }

    /// Returns true if this region has zero registers (`Region::is_empty`).
    pub fn isEmpty(): bool {
        return _.beg.len == 0;
    }

    /// Returns the `(start, end)` byte positions of capture group `index`, or `null` if unmatched.
    pub fn pos(index: usize): RegionPos? {
        if (index >= _.beg.len) {
            return null;
        }
        const b = _.beg.get(index) ?? REGION_NOTPOS;
        const e = _.end.get(index) ?? REGION_NOTPOS;
        if (b == REGION_NOTPOS || e == REGION_NOTPOS) {
            return null;
        }
        return RegionPos.create(b as usize, e as usize);
    }

    /// Sets the `(start, end)` byte positions of capture group `index`, growing if needed.
    pub fn setPos(*_, index: usize, start: usize, end: usize) {
        if (index >= _.beg.len) {
            _.reserve(index + 1);
        }
        _.beg.set(index, start as i64);
        _.end.set(index, end as i64);
    }

    /// Marks capture group `index` as unmatched (`REGION_NOTPOS`).
    pub fn unsetPos(*_, index: usize) {
        if (index < _.beg.len) {
            _.beg.set(index, REGION_NOTPOS);
            _.end.set(index, REGION_NOTPOS);
        }
    }

    /// Returns an iterator over all matched capture positions (`Region::iter`).
    pub fn iter(): RegionIter {
        return RegionIter {
            starts: _.beg.asSlice(),
            ends: _.end.asSlice(),
            index: 0,
        };
    }

    /// Clones this `Region` into an independent owned copy.
    pub fn clone(): Region {
        let out = Region.withCapacity(_.beg.len);
        let i: usize = 0;
        while (i < _.beg.len) {
            const b = _.beg.get(i) ?? REGION_NOTPOS;
            const e = _.end.get(i) ?? REGION_NOTPOS;
            out.beg.set(i, b);
            out.end.set(i, e);
            i += 1;
        }
        return out;
    }

    /// Compares two regions for exact slot-by-slot equality.
    pub fn eq(other: Region): bool {
        if (_.beg.len != other.beg.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.beg.len) {
            const b1 = _.beg.get(i) ?? REGION_NOTPOS;
            const b2 = other.beg.get(i) ?? REGION_NOTPOS;
            const e1 = _.end.get(i) ?? REGION_NOTPOS;
            const e2 = other.end.get(i) ?? REGION_NOTPOS;
            if (b1 != b2 || e1 != e2) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Builds a `CaptureTree` from the matched nested spans in this `Region`.
    pub fn buildCaptureTree(): CaptureTree {
        let tree = CaptureTree.new();
        if (root_pos := _.pos(0)) {
            const root_idx = tree.addNode(0, root_pos.start, root_pos.end);
            let g: usize = 1;
            while (g < _.beg.len) {
                if (gp := _.pos(g)) {
                    const cidx = tree.addNode(g, gp.start, gp.end);
                    tree.linkChild(root_idx, cidx);
                }
                g += 1;
            }
        }
        return tree;
    }
}
