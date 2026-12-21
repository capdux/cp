// Monomorphic radix-tree Node & parametric segment matcher (port of find-my-way lib/node.js)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { HandlerStorage, RouteHandler } from "./handler_storage.cp";
import { Constrainer } from "./constrainer.cp";

pub const NodeKind = enum(u8) {
    Static = 0,
    Parametric = 1,
    Wildcard = 2,
};

pub const PatternKind = enum(u8) {
    Any = 0,          // :id (matches any non-empty segment)
    Digits = 1,       // ^\d+$ or [0-9]+
    Hex = 2,          // ^[0-9a-fA-F]+$
    Alpha = 3,        // ^[a-zA-Z]+$
    Alnum = 4,        // ^\w+$ or [a-zA-Z0-9_]+
    EnumList = 5,     // ^(foo|bar|baz)$
    PrefixSuffix = 6, // literal prefix/suffix or multi-param separator
};

/// Describes a single parameter constraint inside a parametric or multi-parametric segment.
pub struct ParamConstraint {
    pub kind: PatternKind = PatternKind.Any,
    pub raw_pattern: []u8,
    pub min_len: usize = 1,
    pub max_len: usize = 0, // 0 means router default max_param_length
    pub enum_options: std.ArrayList([]u8),

    pub static fn initAny(alloc: std.mem.Allocator): !ParamConstraint {
        return ParamConstraint {
            kind: PatternKind.Any,
            raw_pattern: try unsafe { alloc.dupe(u8, "") },
            enum_options: std.ArrayList([]u8).empty,
        };
    }

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): !ParamConstraint {
        let pat = raw;
        if (pat.len > 0 && pat[0] == '^') pat = pat[1..];
        if (pat.len > 0 && pat[pat.len - 1] == '$') pat = pat[0 .. pat.len - 1];

        let pc = ParamConstraint {
            kind: PatternKind.Any,
            raw_pattern: try unsafe { alloc.dupe(u8, raw) },
            enum_options: std.ArrayList([]u8).empty,
        };
        errdefer pc.deinit(alloc);

        if (pat.len == 0 || std.mem.eql(u8, pat, ".+") || std.mem.eql(u8, pat, ".*")) {
            pc.kind = PatternKind.Any;
            if (std.mem.eql(u8, pat, ".*")) pc.min_len = 0;
            return pc;
        }

        if (std.mem.eql(u8, pat, "\\d+") || std.mem.eql(u8, pat, "[0-9]+")) {
            pc.kind = PatternKind.Digits;
            return pc;
        }
        if (std.mem.startsWith(u8, pat, "\\d{") && pat[pat.len - 1] == '}') {
            pc.kind = PatternKind.Digits;
            parseLengthQuantifier(pat[3 .. pat.len - 1], &pc.min_len, &pc.max_len);
            return pc;
        }
        if (std.mem.eql(u8, pat, "[0-9a-f]+") || std.mem.eql(u8, pat, "[0-9a-fA-F]+") || std.mem.eql(u8, pat, "[a-fA-F0-9]+")) {
            pc.kind = PatternKind.Hex;
            return pc;
        }
        if (std.mem.eql(u8, pat, "[a-z]+") || std.mem.eql(u8, pat, "[a-zA-Z]+") || std.mem.eql(u8, pat, "[A-Za-z]+")) {
            pc.kind = PatternKind.Alpha;
            return pc;
        }
        if (std.mem.eql(u8, pat, "\\w+") || std.mem.eql(u8, pat, "[a-zA-Z0-9_]+") || std.mem.eql(u8, pat, "[a-zA-Z0-9-]+")) {
            pc.kind = PatternKind.Alnum;
            return pc;
        }
        if (std.mem.indexOfScalar(u8, pat, '|') != null) {
            pc.kind = PatternKind.EnumList;
            let inner = pat;
            if (inner.len >= 2 && inner[0] == '(' && inner[inner.len - 1] == ')') {
                inner = inner[1 .. inner.len - 1];
            }
            let it = std.mem.splitScalar(u8, inner, '|');
            while (opt := it.next()) {
                try pc.enum_options.append(alloc, try unsafe { alloc.dupe(u8, opt) });
            }
            return pc;
        }
        return pc;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.raw_pattern); }
        for (opt of _.enum_options.items) unsafe { alloc.free(opt); }
        _.enum_options.deinit(alloc);
    }

    pub fn matches(val: []const u8, max_param_len: usize): bool {
        if (val.len < _.min_len) return false;
        const cap = if (_.max_len > 0) _.max_len else max_param_len;
        if (cap > 0 && val.len > cap) return false;

        return switch (_.kind) {
            PatternKind.Any, PatternKind.PrefixSuffix => true,
            PatternKind.Digits => blk: {
                for (c of val) {
                    if (c < '0' || c > '9') break :blk false;
                }
                break :blk true;
            },
            PatternKind.Hex => blk: {
                for (c of val) {
                    const ok = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
                    if (!ok) break :blk false;
                }
                break :blk true;
            },
            PatternKind.Alpha => blk: {
                for (c of val) {
                    const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
                    if (!ok) break :blk false;
                }
                break :blk true;
            },
            PatternKind.Alnum => blk: {
                for (c of val) {
                    const ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                        (c >= '0' && c <= '9') || c == '_' || c == '-';
                    if (!ok) break :blk false;
                }
                break :blk true;
            },
            PatternKind.EnumList => blk: {
                for (opt of _.enum_options.items) {
                    if (std.mem.eql(u8, val, opt)) break :blk true;
                }
                break :blk false;
            },
        };
    }

    pub fn eql(other: *const ParamConstraint): bool {
        return std.mem.eql(u8, _.raw_pattern, other.raw_pattern);
    }
}

fn parseLengthQuantifier(inner: []const u8, min_out: *usize, max_out: *usize) {
    if (comma := std.mem.indexOfScalar(u8, inner, ',')) {
        min_out.* = std.fmt.parseInt(usize, inner[0..comma], 10) catch 1;
        const hi = inner[comma + 1 ..];
        max_out.* = if (hi.len > 0) (std.fmt.parseInt(usize, hi, 10) catch 0) else 0;
    } else {
        const exact = std.fmt.parseInt(usize, inner, 10) catch 1;
        min_out.* = exact;
        max_out.* = exact;
    }
}

/// Multi-parametric segment descriptor, e.g. `:lat-:lng` or `:file.:ext` or `:id.png`.
pub struct SegmentSpec {
    pub param_count: usize = 1,
    pub separators: std.ArrayList([]u8),   // literal separators between params (len = param_count - 1)
    pub static_suffix: ([]u8)? = null,     // trailing literal suffix after last param (e.g. ".png")
    pub constraints: std.ArrayList(ParamConstraint),
    pub is_regex: bool = false,
    pub signature: []u8,                   // canonical key for deduplicating parametric child nodes

    pub static fn initSimple(alloc: std.mem.Allocator, static_suffix: ([]const u8)?, raw_regex: ([]const u8)?): !SegmentSpec {
        let constraints = ManagedVec<ParamConstraint>.init(alloc);
        errdefer {
            for (i of 0..constraints.items.len) constraints.items[i].deinit(alloc);
            constraints.deinit();
        }
        const pc = if (rx := raw_regex) try ParamConstraint.parse(alloc, rx) else try ParamConstraint.initAny(alloc);
        try constraints.push(pc);

        const suf_dup: ([]u8)? = if (s := static_suffix) (if (s.len > 0) try unsafe { alloc.dupe(u8, s) } else null) else null;
        errdefer if (s := suf_dup) unsafe { alloc.free(s); }

        const sig = try std.fmt.allocPrint(alloc, "p1|{s}|{s}", .{
            if (rx := raw_regex) rx else "",
            if (s := suf_dup) s else "",
        });

        return SegmentSpec {
            param_count: 1,
            separators: std.ArrayList([]u8).empty,
            static_suffix: suf_dup,
            constraints: constraints,
            is_regex: raw_regex != null,
            signature: sig,
        };
    }

    pub static fn initMulti(
        alloc: std.mem.Allocator,
        separators: []const []const u8,
        static_suffix: ([]const u8)?,
        raw_patterns: []const []const u8,
    ): !SegmentSpec {
        let seps = ManagedVec<[]u8>.init(alloc);
        errdefer {
            for (s of seps.items) unsafe { alloc.free(s); }
            seps.deinit();
        }
        for (s of separators) try seps.push(try unsafe { alloc.dupe(u8, s) });

        let constraints = ManagedVec<ParamConstraint>.init(alloc);
        errdefer {
            for (i of 0..constraints.items.len) constraints.items[i].deinit(alloc);
            constraints.deinit();
        }
        let has_rx = false;
        for (rp of raw_patterns) {
            if (rp.len > 0) has_rx = true;
            const pc = if (rp.len > 0) try ParamConstraint.parse(alloc, rp) else try ParamConstraint.initAny(alloc);
            try constraints.push(pc);
        }

        const suf_dup: ([]u8)? = if (s := static_suffix) (if (s.len > 0) try unsafe { alloc.dupe(u8, s) } else null) else null;
        errdefer if (s := suf_dup) unsafe { alloc.free(s); }

        let sig_buf = OwnedBytes.init(alloc);
        try sig_buf.appendSlice("pm");
        for (i of 0..raw_patterns.len) {
            try sig_buf.appendByte('|');
            try sig_buf.appendSlice(raw_patterns[i]);
            if (i < separators.len) {
                try sig_buf.appendByte(':');
                try sig_buf.appendSlice(separators[i]);
            }
        }
        if (s := suf_dup) {
            try sig_buf.appendSlice("|suf=");
            try sig_buf.appendSlice(s);
        }

        return SegmentSpec {
            param_count: raw_patterns.len,
            separators: seps,
            static_suffix: suf_dup,
            constraints: constraints,
            is_regex: has_rx || separators.len > 0,
            signature: try sig_buf.toOwnedSlice(),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (s of _.separators.items) unsafe { alloc.free(s); }
        _.separators.deinit(alloc);
        if (s := _.static_suffix) unsafe { alloc.free(s); }
        for (i of 0.._.constraints.items.len) _.constraints.items[i].deinit(alloc);
        _.constraints.deinit(alloc);
        unsafe { alloc.free(_.signature); }
    }

    /// Matches a path segment (between slashes) and extracts `param_count` slices into `out_vals`.
    pub fn matchSegment(segment: []const u8, max_param_len: usize, out_vals: [][]const u8): bool {
        if (_.param_count > out_vals.len) return false;
        let body = segment;
        if (suf := _.static_suffix) {
            if (!std.mem.endsWith(u8, body, suf)) return false;
            body = body[0 .. body.len - suf.len];
        }
        if (_.param_count == 1) {
            if (!_.constraints.items[0].matches(body, max_param_len)) return false;
            out_vals[0] = body;
            return true;
        }

        // Multi-parametric split using literal separators
        let cursor: usize = 0;
        for (i of 0.._.separators.items.len) {
            const sep = _.separators.items[i];
            const found = std.mem.indexOfPos(u8, body, cursor, sep) ?? return false;
            const part = body[cursor..found];
            if (!_.constraints.items[i].matches(part, max_param_len)) return false;
            out_vals[i] = part;
            cursor = found + sep.len;
        }
        const last = body[cursor..];
        if (!_.constraints.items[_.param_count - 1].matches(last, max_param_len)) return false;
        out_vals[_.param_count - 1] = last;
        return true;
    }
}

/// Monomorphic radix-tree node covering Static, Parametric, and Wildcard nodes.
pub struct Node {
    pub alloc: std.mem.Allocator,
    pub kind: NodeKind,
    pub prefix: []u8,
    pub is_leaf: bool = false,
    pub handler_storage: (*HandlerStorage)? = null,

    // Parallel arrays for static children (first-byte scan, matching upstream hot path)
    pub static_chars: std.ArrayList(u8),
    pub static_nodes: std.ArrayList(*Node),

    // Parametric and wildcard children (static/parametric nodes can both hold children)
    pub parametric_children: std.ArrayList(*Node),
    pub wildcard_child: (*Node)? = null,

    // Parametric node metadata
    pub segment_spec: SegmentSpec? = null,
    pub display_label: []u8,

    pub static fn initStatic(alloc: std.mem.Allocator, prefix: []const u8): !*Node {
        let n = try unsafe { alloc.create(Node) };
        errdefer { unsafe { alloc.destroy(n); } }
        const p_dup = try unsafe { alloc.dupe(u8, prefix) };
        errdefer { unsafe { alloc.free(p_dup); } }
        const lbl = try unsafe { alloc.dupe(u8, prefix) };
        errdefer { unsafe { alloc.free(lbl); } }

        n.* = Node {
            alloc: alloc,
            kind: NodeKind.Static,
            prefix: p_dup,
            static_chars: std.ArrayList(u8).empty,
            static_nodes: std.ArrayList(*Node).empty,
            parametric_children: std.ArrayList(*Node).empty,
            display_label: lbl,
        };
        return n;
    }

    pub static fn initParametric(alloc: std.mem.Allocator, label: []const u8, spec: SegmentSpec): !*Node {
        let n = try unsafe { alloc.create(Node) };
        errdefer { unsafe { alloc.destroy(n); } }
        const p_dup = try unsafe { alloc.dupe(u8, ":") };
        errdefer { unsafe { alloc.free(p_dup); } }
        const lbl = try unsafe { alloc.dupe(u8, label) };
        errdefer { unsafe { alloc.free(lbl); } }

        n.* = Node {
            alloc: alloc,
            kind: NodeKind.Parametric,
            prefix: p_dup,
            static_chars: std.ArrayList(u8).empty,
            static_nodes: std.ArrayList(*Node).empty,
            parametric_children: std.ArrayList(*Node).empty,
            segment_spec: spec,
            display_label: lbl,
        };
        return n;
    }

    pub static fn initWildcard(alloc: std.mem.Allocator): !*Node {
        let n = try unsafe { alloc.create(Node) };
        errdefer { unsafe { alloc.destroy(n); } }
        const p_dup = try unsafe { alloc.dupe(u8, "*") };
        errdefer { unsafe { alloc.free(p_dup); } }
        const lbl = try unsafe { alloc.dupe(u8, "*") };
        errdefer { unsafe { alloc.free(lbl); } }

        n.* = Node {
            alloc: alloc,
            kind: NodeKind.Wildcard,
            prefix: p_dup,
            static_chars: std.ArrayList(u8).empty,
            static_nodes: std.ArrayList(*Node).empty,
            parametric_children: std.ArrayList(*Node).empty,
            display_label: lbl,
        };
        return n;
    }

    pub fn deinit(*_) {
        for (c of _.static_nodes.items) c.deinit();
        _.static_chars.deinit(_.alloc);
        _.static_nodes.deinit(_.alloc);

        for (p of _.parametric_children.items) p.deinit();
        _.parametric_children.deinit(_.alloc);

        if (w := _.wildcard_child) w.deinit();

        if (hs := _.handler_storage) {
            hs.deinit();
            unsafe { _.alloc.destroy(hs); }
        }
        if (_.segment_spec != null) {
            _.segment_spec.?.deinit(_.alloc);
        }
        unsafe { _.alloc.free(_.prefix); }
        unsafe { _.alloc.free(_.display_label); }
        const alloc = _.alloc;
        unsafe { alloc.destroy(_); }
    }

    pub fn addRoute(*_, constrainer: *const Constrainer, handler: *RouteHandler): !void {
        if (_.handler_storage == null) {
            let hs = try unsafe { _.alloc.create(HandlerStorage) };
            hs.* = HandlerStorage.init(_.alloc);
            _.handler_storage = hs;
        }
        _.is_leaf = true;
        try _.handler_storage.?.addHandler(constrainer, handler);
    }

    pub fn setStaticChild(*_, first_char: u8, child: *Node): !void {
        for (i of 0.._.static_chars.items.len) {
            if (_.static_chars.items[i] == first_char) {
                _.static_nodes.items[i] = child;
                return;
            }
        }
        try _.static_chars.append(_.alloc, first_char);
        try _.static_nodes.append(_.alloc, child);
    }

    pub fn getStaticChildByChar(c: u8): (*Node)? {
        for (i of 0.._.static_chars.items.len) {
            if (_.static_chars.items[i] == c) return _.static_nodes.items[i];
        }
        return null;
    }

    /// Hot-path prefix match against static children at `path[path_idx..]`.
    pub fn findStaticMatchingChild(path: []const u8, path_idx: usize): (*Node)? {
        if (path_idx >= path.len) return null;
        const c = path[path_idx];
        for (i of 0.._.static_chars.items.len) {
            if (_.static_chars.items[i] == c) {
                const child = _.static_nodes.items[i];
                if (path_idx + child.prefix.len <= path.len &&
                    std.mem.eql(u8, path[path_idx .. path_idx + child.prefix.len], child.prefix)) {
                    return child;
                }
                return null;
            }
        }
        return null;
    }

    /// Splits a static node at `split_len`, moving all existing children/handlers to the lower child.
    pub fn split(*_, split_len: usize): !*Node {
        const lower_prefix = _.prefix[split_len..];
        let lower = try Node.initStatic(_.alloc, lower_prefix);
        errdefer lower.deinit();

        lower.is_leaf = _.is_leaf;
        lower.handler_storage = _.handler_storage;
        lower.static_chars = _.static_chars;
        lower.static_nodes = _.static_nodes;
        lower.parametric_children = _.parametric_children;
        lower.wildcard_child = _.wildcard_child;

        _.is_leaf = false;
        _.handler_storage = null;
        _.static_chars = std.ArrayList(u8).empty;
        _.static_nodes = std.ArrayList(*Node).empty;
        _.parametric_children = std.ArrayList(*Node).empty;
        _.wildcard_child = null;

        const new_prefix = try unsafe { _.alloc.dupe(u8, _.prefix[0..split_len]) };
        unsafe { _.alloc.free(_.prefix); }
        _.prefix = new_prefix;
        unsafe { _.alloc.free(_.display_label); }
        _.display_label = try unsafe { _.alloc.dupe(u8, new_prefix) };

        try _.setStaticChild(lower.prefix[0], lower);
        return lower;
    }

    pub fn findParametricChild(signature: []const u8): (*Node)? {
        for (existing of _.parametric_children.items) {
            if (es := existing.segment_spec) {
                if (std.mem.eql(u8, es.signature, signature)) return existing;
            }
        }
        return null;
    }

    /// Inserts a new parametric child keeping regex/suffixed parametric nodes prioritized
    /// before plain `:param` nodes.
    pub fn addParametricChild(*_, label: []const u8, spec: SegmentSpec): !*Node {
        const is_more_specific = spec.is_regex || spec.static_suffix != null || spec.param_count > 1;
        let child = try Node.initParametric(_.alloc, label, spec);
        if (is_more_specific) {
            // Insert before plain unconstrained parametric nodes
            let insert_at: usize = _.parametric_children.items.len;
            for (i of 0.._.parametric_children.items.len) {
                const cur = _.parametric_children.items[i];
                if (cs := cur.segment_spec) {
                    if (!cs.is_regex && cs.static_suffix == null && cs.param_count == 1) {
                        insert_at = i;
                        break;
                    }
                }
            }
            try _.parametric_children.insert(_.alloc, insert_at, child);
            return _.parametric_children.items[insert_at];
        } else {
            try _.parametric_children.append(_.alloc, child);
            return _.parametric_children.items[_.parametric_children.items.len - 1];
        }
    }

    pub fn getOrCreateWildcardChild(*_): !*Node {
        if (w := _.wildcard_child) return w;
        let child = try Node.initWildcard(_.alloc);
        _.wildcard_child = child;
        return _.wildcard_child.?;
    }
}
