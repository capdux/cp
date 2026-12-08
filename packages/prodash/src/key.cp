// Hierarchical 6-level tree Key and Adjacency calculations (crates.io/prodash@31.0.1)
const std = @import("std");

pub type Level = u8;
pub type KeyId = u16;

/// Determines whether a sibling exists above or below at a given hierarchy level.
pub enum SiblingLocation {
    Above,
    Below,
    AboveAndBelow,
    NotFound,

    pub fn merge(*_, other: SiblingLocation) {
        if (other == SiblingLocation.NotFound) return;
        if (_.* == SiblingLocation.NotFound) {
            _.* = other;
            return;
        }
        if (_.* == SiblingLocation.AboveAndBelow || other == SiblingLocation.AboveAndBelow) {
            _.* = SiblingLocation.AboveAndBelow;
            return;
        }
        if ((_.* == SiblingLocation.Above && other == SiblingLocation.Below) ||
            (_.* == SiblingLocation.Below && other == SiblingLocation.Above))
        {
            _.* = SiblingLocation.AboveAndBelow;
        }
    }

    pub fn hasAbove(): bool {
        return _ == SiblingLocation.Above || _ == SiblingLocation.AboveAndBelow;
    }

    pub fn hasBelow(): bool {
        return _ == SiblingLocation.Below || _ == SiblingLocation.AboveAndBelow;
    }
}

/// Tracks sibling presence at each of the 6 hierarchy levels for tree-line drawing.
pub struct Adjacency {
    pub levels: [6]SiblingLocation,

    pub static fn default(): Adjacency {
        return Adjacency{
            levels: [
                SiblingLocation.NotFound,
                SiblingLocation.NotFound,
                SiblingLocation.NotFound,
                SiblingLocation.NotFound,
                SiblingLocation.NotFound,
                SiblingLocation.NotFound,
            ],
        };
    }

    pub fn level(): Level {
        for (i of 0..6) {
            if (_.levels[i] == SiblingLocation.NotFound) {
                return @intCast(i);
            }
        }
        return 6;
    }

    pub fn get(lvl: Level): SiblingLocation? {
        if (lvl >= 1 && lvl <= 6) return _.levels[lvl - 1];
        return null;
    }

    pub fn set(*_, lvl: Level, loc: SiblingLocation) {
        if (lvl >= 1 && lvl <= 6) {
            _.levels[lvl - 1] = loc;
        }
    }

    pub fn mergeAt(*_, lvl: Level, loc: SiblingLocation) {
        if (lvl >= 1 && lvl <= 6) {
            _.levels[lvl - 1].merge(loc);
        }
    }

    pub fn eql(other: Adjacency): bool {
        for (i of 0..6) {
            if (_.levels[i] != other.levels[i]) return false;
        }
        return true;
    }
}

/// Identifies a position in the 6-level progress hierarchy.
pub struct Key {
    pub slots: [6](KeyId?),

    pub static fn default(): Key {
        return Key{ slots: [null, null, null, null, null, null] };
    }

    pub static fn root(): Key {
        return Key.default();
    }

    pub static fn fromSlice(ids: []const KeyId): Key {
        let k = Key.default();
        const n = if (ids.len < 6) ids.len else 6;
        for (i of 0..n) {
            k.slots[i] = ids[i];
        }
        return k;
    }

    /// Return a new key for a child identified by `child_id` one level deeper.
    pub fn addChild(child_id: KeyId): Key {
        let next = Key{ slots: _.slots };
        for (i of 0..6) {
            if (next.slots[i] == null) {
                next.slots[i] = child_id;
                return next;
            }
        }
        // Maximum nesting level reached: place at slot 5
        next.slots[5] = child_id;
        return next;
    }

    /// Number of populated hierarchy components (0..=6).
    pub fn level(): Level {
        let count: Level = 0;
        for (i of 0..6) {
            if (_.slots[i] != null) {
                count += 1;
            } else {
                break;
            }
        }
        return count;
    }

    /// Return the component id at 1-based `lvl`.
    pub fn get(lvl: Level): KeyId? {
        if (lvl >= 1 && lvl <= 6) return _.slots[lvl - 1];
        return null;
    }

    /// Return the parent key (one level shallower), or `Key.root()` if at level 0.
    pub fn parent(): Key {
        let p = Key{ slots: _.slots };
        const lvl = _.level();
        if (lvl > 0) {
            p.slots[lvl - 1] = null;
        }
        return p;
    }

    /// Return true if `self` and `other` share the same parent at `parent_level`.
    pub fn sharesParentWith(other: Key, parent_level: Level): bool {
        if (parent_level == 0) return true;
        const limit: usize = if (parent_level > 6) 6 else parent_level;
        for (i of 0..limit) {
            const a = _.slots[i];
            const b = other.slots[i];
            if (a == null && b == null) continue;
            if (a == null || b == null) return false;
            if ((a ?? 0) != (b ?? 0)) return false;
        }
        return true;
    }

    /// Return true if `self` is a direct or indirect ancestor of `other`.
    pub fn isAncestorOf(other: Key): bool {
        const my_lvl = _.level();
        if (my_lvl >= other.level()) return false;
        return _.sharesParentWith(other, my_lvl);
    }

    /// Lexicographical comparison matching Rust's derived `Ord` on `Key(Option<u16>, ...)`.
    pub fn cmp(other: Key): i8 {
        for (i of 0..6) {
            const a = _.slots[i];
            const b = other.slots[i];
            if (a == null && b == null) continue;
            if (a == null) return -1;
            if (b == null) return 1;
            const av = a ?? 0;
            const bv = b ?? 0;
            if (av < bv) return -1;
            if (av > bv) return 1;
        }
        return 0;
    }

    pub fn eql(other: Key): bool {
        return _.cmp(other) == 0;
    }

    pub fn lessThan(other: Key): bool {
        return _.cmp(other) < 0;
    }

    /// Compute sibling `Adjacency` for the key at `index` inside a sorted slice of keys.
    pub static fn adjacency(sorted_keys: []const Key, index: usize): Adjacency {
        let adj = Adjacency.default();
        if (index >= sorted_keys.len) return adj;
        const cur = sorted_keys[index];
        const cur_level = cur.level();
        if (cur_level == 0) return adj;

        // Check each level 1..=cur_level
        for (lvl_idx of 0..cur_level) {
            const lvl: Level = @intCast(lvl_idx + 1);
            const parent_lvl: Level = lvl - 1;
            // Scan upward for siblings at this level sharing the same parent
            let k: usize = index;
            while (k > 0) {
                k -= 1;
                const cand = sorted_keys[k];
                if (!cur.sharesParentWith(cand, parent_lvl)) break;
                if (cand.level() == lvl) {
                    adj.mergeAt(lvl, SiblingLocation.Above);
                    break;
                }
            }
            // Scan downward for siblings at this level sharing the same parent
            let j: usize = index + 1;
            while (j < sorted_keys.len) {
                const cand = sorted_keys[j];
                if (!cur.sharesParentWith(cand, parent_lvl)) break;
                if (cand.level() == lvl) {
                    adj.mergeAt(lvl, SiblingLocation.Below);
                    break;
                }
                j += 1;
            }
        }
        return adj;
    }

    /// Format key as dot-separated path (e.g., "1.2.3" or "root") into `buf`.
    pub fn format(buf: []u8): []const u8 {
        const lvl = _.level();
        if (lvl == 0) {
            if (buf.len >= 4) {
                buf[0] = 'r';
                buf[1] = 'o';
                buf[2] = 'o';
                buf[3] = 't';
                return buf[0..4];
            }
            return "";
        }
        let pos: usize = 0;
        for (i of 0..lvl) {
            if (i > 0 && pos < buf.len) {
                buf[pos] = '.';
                pos += 1;
            }
            const id = _.slots[i] ?? 0;
            const rendered = std.fmt.bufPrint(buf[pos..buf.len], "{d}", .{id}) catch break;
            pos += rendered.len;
        }
        return buf[0..pos];
    }
}
