// packages/actix-router/src/path.cp — Path, PathItem, PathIter, and ResourcePath trait
// Ported 1:1 from actix-router 0.5.6 `src/path.rs` & `src/resource_path.rs`

import { sliceEq } from "./pattern.cp";

/// Maximum number of dynamic segments captured in a single `Path`.
pub const MAX_PATH_SEGMENTS: usize = 32;

/// Trait for types that expose a URL path string slice.
pub trait ResourcePath {
    fn path(): []const u8;
}

/// Discriminant for `PathItem`.
pub enum PathItemKind {
    /// Static borrowed string value.
    Static,
    /// Byte range `[start, end)` inside the parent `Path` string.
    Segment,
}

/// Stored value for a single captured dynamic segment.
pub struct PathItem {
    /// Whether this item holds a static string or a byte range into the path.
    pub kind: PathItemKind,
    /// Static string slice when `kind == PathItemKind.Static`.
    pub static_val: []const u8,
    /// Start byte offset when `kind == PathItemKind.Segment`.
    pub start: u16,
    /// End byte offset when `kind == PathItemKind.Segment`.
    pub end: u16,

    /// Construct a default empty static `PathItem`.
    pub static fn default(): PathItem {
        return PathItem {
            kind: PathItemKind.Static,
            static_val: "",
            start: 0,
            end: 0,
        };
    }

    /// Construct a `PathItem::Static(val)`.
    pub static fn staticItem(val: []const u8): PathItem {
        return PathItem {
            kind: PathItemKind.Static,
            static_val: val,
            start: 0,
            end: 0,
        };
    }

    /// Construct a `PathItem::Segment(start, end)`.
    pub static fn segment(start: u16, end: u16): PathItem {
        return PathItem {
            kind: PathItemKind.Segment,
            static_val: "",
            start: start,
            end: end,
        };
    }
}

/// A named captured dynamic segment entry inside `Path`.
pub struct PathSegment {
    /// Parameter name (e.g. `"id"`, `"tail"`).
    pub name: []const u8,
    /// Captured value descriptor.
    pub item: PathItem,

    /// Default empty segment.
    pub static fn empty(): PathSegment {
        return PathSegment {
            name: "",
            item: PathItem.default(),
        };
    }
}

/// Clamp `idx` to a valid UTF-8 character boundary `<= path.len`.
pub fn clampToCharBoundary(path: []const u8, idx_in: u16): u16 {
    let idx = usize(idx_in);
    if (idx > path.len) idx = path.len;
    // UTF-8 continuation bytes have top 2 bits == 0b10 (0x80..=0xBF).
    while (idx > 0 && idx < path.len && (path[idx] & 0xC0) == 0x80) {
        idx -= 1;
    }
    return idx as u16;
}

/// Key-value pair yielded by `PathIter`.
pub struct PathParam {
    /// Parameter name.
    pub name: []const u8,
    /// Matched parameter value slice.
    pub value: []const u8,
}

/// Resource path match information.
///
/// Stores the underlying path string, the `skip` cursor for incremental prefix
/// routing, and the list of captured dynamic `(name, value)` segments.
pub struct Path {
    /// Full path representation.
    pub raw_path: []const u8,
    /// Number of bytes in `raw_path` that have already been processed into segments.
    pub skip_pos: u16,
    /// Captured dynamic segments (`name -> PathItem`).
    pub segments: [32]PathSegment,
    /// Active count of captured segments.
    pub seg_count: usize,

    /// Create a new `Path` wrapping `path_str`.
    pub static fn new(path_str: []const u8): Path {
        return Path {
            raw_path: path_str,
            skip_pos: 0,
            segments: [PathSegment.empty(); 32],
            seg_count: 0,
        };
    }

    /// Create an empty default `Path`.
    pub static fn default(): Path {
        return Path.new("");
    }

    /// Returns the full path as a string slice.
    pub fn asStr(): []const u8 {
        return _.raw_path;
    }

    /// Returns the unprocessed remainder of the path.
    ///
    /// Returns `""` if the entire path has been consumed.
    pub fn unprocessed(): []const u8 {
        let s = usize(_.skip_pos);
        if (s > _.raw_path.len) s = _.raw_path.len;
        return _.raw_path[s.._.raw_path.len];
    }

    /// Replace the path and clear all captured segments and skip offset.
    pub fn set(*_, new_path: []const u8) {
        _.raw_path = new_path;
        _.skip_pos = 0;
        _.seg_count = 0;
    }

    /// Reset skip offset and clear captured segments while keeping `raw_path`.
    pub fn reset(*_) {
        _.skip_pos = 0;
        _.seg_count = 0;
    }

    /// Advance the processed prefix cursor by `n` bytes.
    pub fn skip(*_, n: u16) {
        _.skip_pos += n;
    }

    /// Add a captured `PathItem` under `name`, adjusting `Segment` offsets by `skip_pos`.
    pub fn add(*_, name: []const u8, item: PathItem) {
        if (_.seg_count >= MAX_PATH_SEGMENTS) return;
        if (item.kind == PathItemKind.Static) {
            _.segments[_.seg_count] = PathSegment {
                name: name,
                item: item,
            };
        } else {
            _.segments[_.seg_count] = PathSegment {
                name: name,
                item: PathItem.segment(_.skip_pos + item.start, _.skip_pos + item.end),
            };
        }
        _.seg_count += 1;
    }

    /// Add a static key-value segment directly.
    pub fn addStatic(*_, name: []const u8, value: []const u8) {
        _.add(name, PathItem.staticItem(value));
    }

    /// Set a new path while remapping existing segment byte indices via a `delta` shift
    /// (or custom reindex function `reindex_fn`), clamping to UTF-8 char boundaries.
    pub fn updateWithReindex(*_, new_path: []const u8, reindex_fn: fn(u16): u16) {
        _.skip_pos = reindex_fn(_.skip_pos);
        let i: usize = 0;
        while (i < _.seg_count) {
            if (_.segments[i].item.kind == PathItemKind.Segment) {
                let st = reindex_fn(_.segments[i].item.start);
                let en = reindex_fn(_.segments[i].item.end);
                if (st > en) st = en;
                _.segments[i].item.start = st;
                _.segments[i].item.end = en;
            }
            i += 1;
        }

        _.raw_path = new_path;
        _.skip_pos = clampToCharBoundary(_.raw_path, _.skip_pos);
        i = 0;
        while (i < _.seg_count) {
            if (_.segments[i].item.kind == PathItemKind.Segment) {
                let st = clampToCharBoundary(_.raw_path, _.segments[i].item.start);
                let en = clampToCharBoundary(_.raw_path, _.segments[i].item.end);
                if (st > en) st = en;
                _.segments[i].item.start = st;
                _.segments[i].item.end = en;
            }
            i += 1;
        }
    }

    /// Returns `true` if no dynamic segments have been captured.
    pub fn isEmpty(): bool {
        return _.seg_count == 0;
    }

    /// Returns the number of captured dynamic segments.
    pub fn segmentCount(): usize {
        return _.seg_count;
    }

    /// Resolve the value of segment at position `idx`, or `null` if out of bounds.
    pub fn at(idx: usize): ([]const u8)? {
        if (idx >= _.seg_count) return null;
        const item = _.segments[idx].item;
        if (item.kind == PathItemKind.Static) {
            return item.static_val;
        }
        const st = usize(item.start);
        const en = usize(item.end);
        if (st > en || en > _.raw_path.len) return "";
        return _.raw_path[st..en];
    }

    /// Resolve the name of segment at position `idx`, or `null` if out of bounds.
    pub fn nameAt(idx: usize): ([]const u8)? {
        if (idx >= _.seg_count) return null;
        return _.segments[idx].name;
    }

    /// Get matched parameter value by `name`, or `null` if not found.
    pub fn get(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.seg_count) {
            if (sliceEq(_.segments[i].name, name)) {
                return _.at(i);
            }
            i += 1;
        }
        return null;
    }

    /// Get matched parameter value by `name`, defaulting to `""` if absent.
    pub fn query(key: []const u8): []const u8 {
        return _.get(key) orelse "";
    }

    /// Return an iterator over all `(name, value)` captured segments.
    pub fn iter(): PathIter {
        return PathIter {
            path_ref: _.*,
            idx: 0,
        };
    }
}

/// Iterator over `(name, value)` pairs captured in a `Path`.
pub struct PathIter {
    path_ref: Path,
    idx: usize,

    /// Yield the next `PathParam`, or `null` when finished.
    pub fn next(*_): PathParam? {
        if (_.idx >= _.path_ref.seg_count) return null;
        const i = _.idx;
        _.idx += 1;
        const val = _.path_ref.at(i) orelse "";
        return PathParam {
            name: _.path_ref.segments[i].name,
            value: val,
        };
    }
}
