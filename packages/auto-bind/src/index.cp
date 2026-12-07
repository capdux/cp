// Source: npm/auto-bind@5.0.1 (git+https://github.com/sindresorhus/auto-bind.git, MIT) | Upstream LOC: 69 -> CP LOC: 75 (108.7%)
const std = @import("std");

pub const PatternKind = enum { exact, prefix, suffix, contains };

pub struct Pattern {
    kind: PatternKind = .exact,
    value: []const u8,
    pub static fn exact(v: []const u8): Pattern { return Pattern { kind: .exact, value: v }; }
    pub static fn prefix(v: []const u8): Pattern { return Pattern { kind: .prefix, value: v }; }
    pub static fn suffix(v: []const u8): Pattern { return Pattern { kind: .suffix, value: v }; }
    pub static fn contains(v: []const u8): Pattern { return Pattern { kind: .contains, value: v }; }
    pub fn matches(key: []const u8): bool {
        return switch (_.kind) {
            .exact => std.mem.eql(u8, key, _.value),
            .prefix => std.mem.startsWith(u8, key, _.value),
            .suffix => std.mem.endsWith(u8, key, _.value),
            .contains => std.mem.indexOf(u8, key, _.value) != null,
        };
    }
}

pub struct Options {
    include: ([]const Pattern)? = null,
    exclude: ([]const Pattern)? = null,
}

pub struct PropertyDesc {
    name: []const u8,
    is_function: bool = true,
}

pub const excluded_react_methods: [15][]const u8 = [
    "componentWillMount", "UNSAFE_componentWillMount", "render",
    "getSnapshotBeforeUpdate", "componentDidMount", "componentWillReceiveProps",
    "UNSAFE_componentWillReceiveProps", "shouldComponentUpdate", "componentWillUpdate",
    "UNSAFE_componentWillUpdate", "componentDidUpdate", "componentWillUnmount",
    "componentDidCatch", "setState", "forceUpdate",
];

fn matchesAny(patterns: []const Pattern, key: []const u8): bool {
    for (p of patterns) {
        if (p.matches(key)) return true;
    }
    return false;
}

pub fn shouldBind(key: []const u8, opts: Options): bool {
    if (std.mem.eql(u8, key, "constructor")) return false;
    if (inc := opts.include) return matchesAny(inc, key);
    if (exc := opts.exclude) return !matchesAny(exc, key);
    return true;
}

pub fn autoBind(alloc: std.mem.Allocator, props: []const PropertyDesc, opts: Options): ![][]const u8 {
    let bound: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer bound.deinit(alloc);
    for (prop of props) {
        if (!prop.is_function || !shouldBind(prop.name, opts)) continue;
        let dup = false;
        for (existing of bound.items) {
            if (std.mem.eql(u8, existing, prop.name)) { dup = true; break; }
        }
        if (!dup) try bound.append(alloc, prop.name);
    }
    return try bound.toOwnedSlice(alloc);
}

pub fn autoBindReact(alloc: std.mem.Allocator, props: []const PropertyDesc, opts: Options): ![][]const u8 {
    let exc: std.ArrayListUnmanaged(Pattern) = .empty;
    defer exc.deinit(alloc);
    if (user_exc := opts.exclude) try exc.appendSlice(alloc, user_exc);
    for (m of excluded_react_methods) try exc.append(alloc, Pattern.exact(m));
    return autoBind(alloc, props, Options { include: opts.include, exclude: exc.items });
}
