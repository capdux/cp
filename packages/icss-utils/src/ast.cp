// AST and map data structures for icss-utils (PostCSS-compatible representation).
const std = @import("std");

/// Mode for extracting or creating ICSS rules.
pub enum IcssMode {
    Auto,
    Rule,
    AtRule,
}

/// Discriminator for PostCSS-style AST nodes.
pub enum CssNodeKind {
    Rule,
    AtRule,
    Decl,
}

/// Whitespace formatting metadata matching PostCSS `node.raws`.
pub struct CssRaws {
    pub before: ([]const u8)? = null,
    pub after: ([]const u8)? = null,
}

/// Key-value string entry used in `icssExports`, import alias maps, and `replacements`.
pub struct KeyValue {
    pub key: []const u8,
    pub value: []const u8,
}

/// Ordered string-to-string map with insertion/update/lookup semantics matching JS plain objects.
pub struct StringMap {
    pub entries: std.ArrayList(KeyValue) = .empty,

    /// Create an empty `StringMap`.
    pub static fn init(): StringMap {
        return StringMap{};
    }

    /// Look up the value associated with `key`, or `null` if absent.
    pub fn get(key: []const u8): ([]const u8)? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.key, key)) {
                return entry.value;
            }
        }
        return null;
    }

    /// Insert or overwrite `key` with `value` (duplicating both strings into `allocator`).
    pub fn put(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                const new_val = try allocator.dupe(u8, value);
                allocator.free(_.entries.items[i].value);
                _.entries.items[i].value = new_val;
                return;
            }
            i += 1;
        }
        const k_dup = try allocator.dupe(u8, key);
        errdefer allocator.free(k_dup);
        const v_dup = try allocator.dupe(u8, value);
        try _.entries.append(allocator, KeyValue{ .key = k_dup, .value = v_dup });
    }

    /// Return the number of entries in this map.
    pub fn count(): usize {
        return _.entries.items.len;
    }

    /// Free all owned keys, values, and backing storage.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (entry of _.entries.items) {
            allocator.free(entry.key);
            allocator.free(entry.value);
        }
        _.entries.deinit(allocator);
    }
}

/// Mapping from an imported stylesheet path to its local-to-remote alias `StringMap`.
pub struct ImportGroup {
    pub path: []const u8,
    pub aliases: StringMap,
}

/// Collection of ICSS imports keyed by unquoted stylesheet path.
pub struct ImportsMap {
    pub groups: std.ArrayList(ImportGroup) = .empty,

    /// Create an empty `ImportsMap`.
    pub static fn init(): ImportsMap {
        return ImportsMap{};
    }

    /// Find an import group by path.
    pub fn get(*_, path: []const u8): (*const StringMap)? {
        let i: usize = 0;
        while (i < _.groups.items.len) {
            if (std.mem.eql(u8, _.groups.items[i].path, path)) {
                return &_.groups.items[i].aliases;
            }
            i += 1;
        }
        return null;
    }

    /// Get or create an import group for `path`.
    pub fn getOrCreate(*_, allocator: std.mem.Allocator, path: []const u8): !*StringMap {
        let i: usize = 0;
        while (i < _.groups.items.len) {
            if (std.mem.eql(u8, _.groups.items[i].path, path)) {
                return &_.groups.items[i].aliases;
            }
            i += 1;
        }
        const p_dup = try allocator.dupe(u8, path);
        errdefer allocator.free(p_dup);
        try _.groups.append(allocator, ImportGroup{
            .path = p_dup,
            .aliases = StringMap.init(),
        });
        return &_.groups.items[_.groups.items.len - 1].aliases;
    }

    /// Return the number of distinct imported paths.
    pub fn count(): usize {
        return _.groups.items.len;
    }

    /// Free all owned paths, alias maps, and backing storage.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.groups.items.len) {
            allocator.free(_.groups.items[i].path);
            _.groups.items[i].aliases.deinit(allocator);
            i += 1;
        }
        _.groups.deinit(allocator);
    }
}

/// PostCSS-compatible AST node representing a `rule`, `atrule`, or `decl`.
pub struct CssNode {
    pub kind: CssNodeKind,
    pub selector: ([]const u8)? = null,
    pub name: ([]const u8)? = null,
    pub params: ([]const u8)? = null,
    pub prop: ([]const u8)? = null,
    pub value: ([]const u8)? = null,
    pub raws: CssRaws = CssRaws{},
    pub nodes: std.ArrayList(CssNode) = .empty,
    pub removed: bool = false,
    owned_selector: bool = false,
    owned_name: bool = false,
    owned_params: bool = false,
    owned_prop: bool = false,
    owned_value: bool = false,

    /// Create a declaration node (`postcss.decl({ prop, value, raws })`).
    pub static fn decl(allocator: std.mem.Allocator, prop: []const u8, value: []const u8, raws: CssRaws): !CssNode {
        const p = try allocator.dupe(u8, prop);
        errdefer allocator.free(p);
        const v = try allocator.dupe(u8, value);
        return CssNode{
            .kind = CssNodeKind.Decl,
            .prop = p,
            .value = v,
            .raws = raws,
            .owned_prop = true,
            .owned_value = true,
        };
    }

    /// Create a rule node (`postcss.rule({ selector, raws })`).
    pub static fn rule(allocator: std.mem.Allocator, selector: []const u8, raws: CssRaws): !CssNode {
        const s = try allocator.dupe(u8, selector);
        return CssNode{
            .kind = CssNodeKind.Rule,
            .selector = s,
            .raws = raws,
            .owned_selector = true,
        };
    }

    /// Create an at-rule node (`postcss.atRule({ name, params, raws })`).
    pub static fn atRule(allocator: std.mem.Allocator, name: []const u8, params: ([]const u8)?, raws: CssRaws): !CssNode {
        const n = try allocator.dupe(u8, name);
        errdefer allocator.free(n);
        let p_opt: ([]const u8)? = null;
        let own_p = false;
        if (p := params) {
            p_opt = try allocator.dupe(u8, p);
            own_p = true;
        }
        return CssNode{
            .kind = CssNodeKind.AtRule,
            .name = n,
            .params = p_opt,
            .raws = raws,
            .owned_name = true,
            .owned_params = own_p,
        };
    }

    /// Append a child node to this container node.
    pub fn append(*_, allocator: std.mem.Allocator, child: CssNode): !void {
        try _.nodes.append(allocator, child);
    }

    /// Replace `selector` with a newly allocated string.
    pub fn setSelector(*_, allocator: std.mem.Allocator, new_sel: []const u8): !void {
        const dup = try allocator.dupe(u8, new_sel);
        if (_.owned_selector) {
            if (old := _.selector) {
                allocator.free(old);
            }
        }
        _.selector = dup;
        _.owned_selector = true;
    }

    /// Replace `params` with a newly allocated string.
    pub fn setParams(*_, allocator: std.mem.Allocator, new_params: []const u8): !void {
        const dup = try allocator.dupe(u8, new_params);
        if (_.owned_params) {
            if (old := _.params) {
                allocator.free(old);
            }
        }
        _.params = dup;
        _.owned_params = true;
    }

    /// Replace `value` with a newly allocated string.
    pub fn setValue(*_, allocator: std.mem.Allocator, new_val: []const u8): !void {
        const dup = try allocator.dupe(u8, new_val);
        if (_.owned_value) {
            if (old := _.value) {
                allocator.free(old);
            }
        }
        _.value = dup;
        _.owned_value = true;
    }

    /// Mark this node as removed (matching PostCSS `node.remove()`).
    pub fn remove(*_) {
        _.removed = true;
    }

    /// Recursively free this node and all its children.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(allocator);
            i += 1;
        }
        _.nodes.deinit(allocator);
        if (_.owned_selector) {
            if (s := _.selector) {
                allocator.free(s);
            }
        }
        if (_.owned_name) {
            if (n := _.name) {
                allocator.free(n);
            }
        }
        if (_.owned_params) {
            if (p := _.params) {
                allocator.free(p);
            }
        }
        if (_.owned_prop) {
            if (pr := _.prop) {
                allocator.free(pr);
            }
        }
        if (_.owned_value) {
            if (v := _.value) {
                allocator.free(v);
            }
        }
    }
}

/// Root PostCSS container holding top-level CSS nodes.
pub struct CssRoot {
    pub nodes: std.ArrayList(CssNode) = .empty,

    /// Create an empty CSS root.
    pub static fn init(): CssRoot {
        return CssRoot{};
    }

    /// Append a top-level node.
    pub fn append(*_, allocator: std.mem.Allocator, node: CssNode): !void {
        try _.nodes.append(allocator, node);
    }

    /// Physically remove any top-level nodes marked `removed == true`.
    pub fn compactRemoved(*_, allocator: std.mem.Allocator) {
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.nodes.items.len) {
            if (_.nodes.items[read_idx].removed) {
                _.nodes.items[read_idx].deinit(allocator);
            } else {
                if (write_idx != read_idx) {
                    _.nodes.items[write_idx] = _.nodes.items[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.nodes.items.len = write_idx;
    }

    /// Free all nodes in this root.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.nodes.items.len) {
            _.nodes.items[i].deinit(allocator);
            i += 1;
        }
        _.nodes.deinit(allocator);
    }
}
