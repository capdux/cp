// Source: npm/rou3@1.0.0 (https://github.com/h3js/rou3, MIT) | Upstream LOC: 2240 -> CP LOC: 3945 (176.1%)

const std = @import("std");

// ============================================================================
// Constants & Public Types
// ============================================================================

/// Prefix used internally for unnamed capture group keys in compiled regexes.
pub const UNNAMED_GROUP_PREFIX: []const u8 = "__rou3_unnamed_";

/// Prefix used internally for escaped capture group keys (e.g. hyphenated names).
pub const ESCAPED_GROUP_PREFIX: []const u8 = "__rou3_esc_";

/// Characters escapable with a leading backslash inside a route pattern.
const ESCAPABLE: []const u8 = ":(){}\\";

/// Sentinel byte used temporarily to mark escaped characters during pattern parsing.
const ESCAPE_SENTINEL: u8 = 0x1F;

/// Sentinel byte used temporarily to mark inline star groups (`(.*)`).
const STAR_SENTINEL: u8 = 0x1E;

/// Error set raised by `rou3` route parsing, validation, and compilation functions.
pub const Rou3Error = error{
    InvalidSyntax,
    DuplicateParamName,
    MultipleCatchAll,
    UnclosedGroup,
    UnbalancedBraces,
    MisplacedModifier,
    InvalidDotSegment,
    InvalidConstraint,
    InvalidRegExp,
    OutOfMemory,
};

/// Relationship between the match-sets of two route patterns, returned by `compareRoutes`.
pub enum RouteComparison {
    disjoint,
    equal,
    superset,
    subset,
    partial,
}

/// Classification of a single route segment in the radix tree.
pub enum SegmentKind {
    static_seg,
    param_seg,
    wildcard_seg,
}

/// Options accepted by `findRoute` and `findAllRoutes`.
pub struct FindOptions {
    /// Set to `false` to skip extracting route parameters (faster when only `data` is needed).
    pub params: bool = true,
    /// Set to `true` to resolve `.` and `..` segments in `path` before matching.
    pub normalize: bool = false,
}

/// Key-value pair representing a single captured route parameter.
pub struct ParamEntry {
    pub key: []u8,
    pub value: []u8,
}

/// Collection of captured route parameters with ordered lookup and cleanup.
pub struct RouteParams {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(ParamEntry),

    /// Create an empty `RouteParams` container.
    pub static fn init(allocator: std.mem.Allocator) -> RouteParams {
        return RouteParams{
            .allocator = allocator,
            .entries = .{},
        };
    }

    /// Release all owned keys, values, and internal storage.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.allocator.free(_.entries.items[i].key);
            _.allocator.free(_.entries.items[i].value);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    /// Look up a parameter value by `name`, or return `null` if not present.
    pub fn get(name: []const u8) -> ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, name)) {
                return _.entries.items[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Number of captured parameters.
    pub fn count() -> usize {
        return _.entries.items.len;
    }

    /// Slice of all captured parameter entries.
    pub fn items() -> []const ParamEntry {
        return _.entries.items;
    }

    /// Insert or update a parameter value; when `join_slash` is `true` and the key
    /// already exists, appends `"/" + value` (mirrors upstream `setParam`).
    pub fn set(*_, key: []const u8, value: []const u8, join_slash: bool) -> !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                if (join_slash) {
                    const old = _.entries.items[i].value;
                    let joined = try _.allocator.alloc(u8, old.len + 1 + value.len);
                    @memcpy(joined[0..old.len], old);
                    joined[old.len] = '/';
                    @memcpy(joined[old.len + 1 ..], value);
                    _.allocator.free(old);
                    _.entries.items[i].value = joined;
                } else {
                    const next_val = try _.allocator.dupe(u8, value);
                    _.allocator.free(_.entries.items[i].value);
                    _.entries.items[i].value = next_val;
                }
                return;
            }
            i += 1;
        }
        const k = try _.allocator.dupe(u8, key);
        errdefer _.allocator.free(k);
        const v = try _.allocator.dupe(u8, value);
        errdefer _.allocator.free(v);
        try _.entries.append(_.allocator, ParamEntry{
            .key = k,
            .value = v,
        });
    }
}

/// Result returned by `findRoute`, `findAllRoutes`, and `findOverlappingRoutes`.
pub struct MatchedRoute {
    /// Route payload registered via `addRoute` (typically a handler name, ID, or serialized tag).
    pub data: []const u8,
    /// Optional captured route parameters (`null` for static routes or when `opts.params == false`).
    pub params: RouteParams?,

    /// Free any owned parameter map attached to this match.
    pub fn deinit(*_) {
        if (_.params != null) {
            let p = _.params.?;
            p.deinit();
            _.params = null;
        }
    }
}

/// Free a slice of `MatchedRoute` values returned by `findAllRoutes` or `findOverlappingRoutes`.
pub fn freeMatchedRoutes(allocator: std.mem.Allocator, list: []MatchedRoute) {
    let i: usize = 0;
    while (i < list.len) {
        list[i].deinit();
        i += 1;
    }
    allocator.free(list);
}

// ============================================================================
// Segment Pattern / Inline Constraint Matcher
// ============================================================================

/// Kind of token inside a dynamic segment pattern (e.g. `prefix-:id(\d+)-suffix`).
pub enum SegTokenKind {
    literal,
    param_any,
    param_digits,
    param_word,
    param_alpha,
    param_hex,
    param_charset,
    param_choices,
    star_any,
}

/// Compiled token inside a single dynamic segment matcher.
pub struct SegToken {
    pub kind: SegTokenKind,
    /// Capture name (or numbered key `"0"`, `"1"`, ...), empty for literals.
    pub name: []u8,
    /// Literal text, charset specification, or pipe-separated choices (`"jpg|png|webp"`).
    pub pattern: []u8,
    /// Whether this capture is optional inside the segment.
    pub optional: bool = false,
}

/// Compiled segment-level pattern matcher replacing JS `RegExp` for dynamic segments
/// such as `v:version`, `:id(\d+)`, `:name([a-z0-9-]+)`, `file.:ext(jpg|png)`, or `*.json`.
pub struct SegmentMatcher {
    pub source: []u8,
    pub tokens: std.ArrayListUnmanaged(SegToken),
    /// Specificity rank computed from literal length and constraint tightness.
    pub rank: f64,
    /// True if this matcher imposes no more constraint than a plain `:name` / `*`.
    pub is_plain: bool,
    /// Optional in-place optional param name (e.g. `*-:x?` -> `"x"`).
    pub in_place: ([]u8)?,

    pub static fn initEmpty(allocator: std.mem.Allocator) -> !SegmentMatcher {
        const src = try allocator.dupe(u8, "");
        return SegmentMatcher{
            .source = src,
            .tokens = .{},
            .rank = 0.0,
            .is_plain = true,
            .in_place = null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.source);
        let i: usize = 0;
        while (i < _.tokens.items.len) {
            allocator.free(_.tokens.items[i].name);
            allocator.free(_.tokens.items[i].pattern);
            i += 1;
        }
        _.tokens.deinit(allocator);
        if (_.in_place != null) {
            allocator.free(_.in_place.?);
            _.in_place = null;
        }
    }

    /// Test whether `segment` matches this compiled segment pattern.
    pub fn testSegment(segment: []const u8) -> bool {
        return matchTokens(_.tokens.items, 0, segment, 0, null, false);
    }

    /// Match `segment` and populate captured group values into `params`.
    pub fn extractParams(segment: []const u8, params: *RouteParams, join_slash: bool) -> bool {
        return matchTokens(_.tokens.items, 0, segment, 0, params, join_slash);
    }
}

/// Check if byte `c` belongs to a simple character class specification like `a-z0-9_-`.
fn charMatchesCharset(c: u8, spec: []const u8) -> bool {
    if (spec.len == 0) {
        return true;
    }
    let negated = false;
    let i: usize = 0;
    if (spec[0] == '^') {
        negated = true;
        i = 1;
    }
    let hit = false;
    while (i < spec.len) {
        if (spec[i] == '\\' && i + 1 < spec.len) {
            const esc = spec[i + 1];
            if (esc == 'd') {
                if (c >= '0' && c <= '9') {
                    hit = true;
                }
            } else if (esc == 'w') {
                if (isWordChar(c)) {
                    hit = true;
                }
            } else if (esc == 's') {
                if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
                    hit = true;
                }
            } else if (c == esc) {
                hit = true;
            }
            i += 2;
            continue;
        }
        if (i + 2 < spec.len && spec[i + 1] == '-') {
            if (c >= spec[i] && c <= spec[i + 2]) {
                hit = true;
            }
            i += 3;
            continue;
        }
        if (c == spec[i]) {
            hit = true;
        }
        i += 1;
    }
    if (negated) {
        return !hit;
    }
    return hit;
}

/// Validate a slice against a single non-literal `SegToken` constraint.
fn sliceMatchesToken(tok: SegToken, slice: []const u8) -> bool {
    if (tok.kind == SegTokenKind.star_any) {
        return true;
    }
    if (slice.len == 0) {
        return tok.optional;
    }
    if (tok.kind == SegTokenKind.param_any) {
        return true;
    }
    if (tok.kind == SegTokenKind.param_digits) {
        let i: usize = 0;
        while (i < slice.len) {
            if (slice[i] < '0' || slice[i] > '9') {
                return false;
            }
            i += 1;
        }
        return true;
    }
    if (tok.kind == SegTokenKind.param_word) {
        let i: usize = 0;
        while (i < slice.len) {
            if (!isWordChar(slice[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
    if (tok.kind == SegTokenKind.param_alpha) {
        let i: usize = 0;
        while (i < slice.len) {
            if (!isAlphaChar(slice[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
    if (tok.kind == SegTokenKind.param_hex) {
        let i: usize = 0;
        while (i < slice.len) {
            if (!isHexChar(slice[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
    if (tok.kind == SegTokenKind.param_charset) {
        let i: usize = 0;
        while (i < slice.len) {
            if (!charMatchesCharset(slice[i], tok.pattern)) {
                return false;
            }
            i += 1;
        }
        return true;
    }
    if (tok.kind == SegTokenKind.param_choices) {
        let start: usize = 0;
        let i: usize = 0;
        while (i <= tok.pattern.len) {
            if (i == tok.pattern.len || tok.pattern[i] == '|') {
                const alt = tok.pattern[start..i];
                if (std.mem.eql(u8, slice, alt)) {
                    return true;
                }
                start = i + 1;
            }
            i += 1;
        }
        return false;
    }
    return true;
}

/// Recursive backtracking matcher for compiled `SegToken` sequences over a single path segment.
fn matchTokens(
    tokens: []const SegToken,
    tok_idx: usize,
    seg: []const u8,
    seg_pos: usize,
    params: *RouteParams?,
    join_slash: bool,
) -> bool {
    if (tok_idx == tokens.len) {
        return seg_pos == seg.len;
    }
    const tok = tokens[tok_idx];
    if (tok.kind == SegTokenKind.literal) {
        if (seg_pos + tok.pattern.len > seg.len) {
            return false;
        }
        if (!std.mem.eql(u8, seg[seg_pos .. seg_pos + tok.pattern.len], tok.pattern)) {
            return false;
        }
        return matchTokens(tokens, tok_idx + 1, seg, seg_pos + tok.pattern.len, params, join_slash);
    }

    // Last token in segment consumes the entire remainder
    if (tok_idx + 1 == tokens.len) {
        const rest = seg[seg_pos..seg.len];
        if (!sliceMatchesToken(tok, rest)) {
            return false;
        }
        if (params != null && tok.name.len > 0) {
            params.?.set(tok.name, rest, join_slash) catch return false;
        }
        return true;
    }

    // Dynamic token followed by more tokens: try split points (shortest non-empty first,
    // or greedy for star_any to mirror rou3's linear matching semantics).
    const min_len: usize = if (tok.kind == SegTokenKind.star_any || tok.optional) 0 else 1;
    let try_len: usize = min_len;
    while (seg_pos + try_len <= seg.len) {
        const candidate = seg[seg_pos .. seg_pos + try_len];
        if (sliceMatchesToken(tok, candidate)) {
            if (matchTokens(tokens, tok_idx + 1, seg, seg_pos + try_len, params, join_slash)) {
                if (params != null && tok.name.len > 0) {
                    params.?.set(tok.name, candidate, join_slash) catch return false;
                }
                return true;
            }
        }
        try_len += 1;
    }
    return false;
}

// ============================================================================
// Radix Tree Data Structures
// ============================================================================

/// One parameter mapping entry stored on a `MethodData` record.
/// Mirrors upstream `ParamsIndexMap` tuple:
/// `[index, name, optional, emptyOrPlain, inPlace, join]`.
pub struct ParamMapEntry {
    /// Segment index (`>= 0` for single-segment param; `-(i + 1)` for catch-all at `i`).
    pub index: i64,
    /// Parameter name (e.g. `"id"`, `"0"`, `"path"`), or empty if extracted via `segment_matcher`.
    pub name: []u8,
    /// Compiled segment matcher when the segment has a regex constraint or inline literal.
    pub matcher: SegmentMatcher?,
    /// True if this parameter may match zero segments (e.g. bare `**`).
    pub optional: bool = false,
    /// For catch-all: whether empty capture `""` is allowed; for regex segment: whether `is_plain`.
    pub empty_or_plain: bool = false,
    /// Optional in-place optional param name.
    pub in_place: ([]u8)? = null,
    /// True if this capture appends to an earlier wildcard capture with `"/"`.
    pub join_slash: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.name);
        if (_.matcher != null) {
            let m = _.matcher.?;
            m.deinit(allocator);
            _.matcher = null;
        }
        if (_.in_place != null) {
            allocator.free(_.in_place.?);
            _.in_place = null;
        }
    }
}

/// Metadata for suffix segments following a `**` wildcard (e.g. `/**:path/_payload.json`).
pub struct SuffixInfo {
    /// Route segment index of the `**` wildcard.
    pub wildcard_index: usize,
    /// Number of segments following the `**` wildcard.
    pub length: usize,
}

/// Single registered route entry attached to a tree node under a specific HTTP method.
/// Mirrors `MethodData<T>` in upstream `rou3@1.0.0`.
pub struct MethodData {
    /// Route payload (copied and owned by the router).
    pub data: []u8,
    /// Parameter extraction map (empty for purely static routes).
    pub params_map: std.ArrayListUnmanaged(ParamMapEntry),
    /// Registration identity shared by every variant produced by one `addRoute` call.
    pub route: []u8,
    /// Set on routes that have segments after `**`.
    pub suffix: SuffixInfo? = null,
    /// Shared token ID across all variants of one optional/expanded `addRoute` call (`0` = none).
    pub variant_token: u64 = 0,
    /// Specificity tie-breaker between same-node siblings (higher is more specific).
    pub rank: f64 = 0.0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.data);
        allocator.free(_.route);
        let i: usize = 0;
        while (i < _.params_map.items.len) {
            _.params_map.items[i].deinit(allocator);
            i += 1;
        }
        _.params_map.deinit(allocator);
    }

    /// True if any entry in `params_map` carries a compiled `SegmentMatcher`.
    pub fn hasRegexParam() -> bool {
        let i: usize = 0;
        while (i < _.params_map.items.len) {
            if (_.params_map.items[i].matcher != null) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Look up the compiled `SegmentMatcher` for segment index `seg_idx`, if any.
    pub fn matcherForIndex(seg_idx: usize) -> *const SegmentMatcher? {
        const target: i64 = @intCast(seg_idx);
        let i: usize = 0;
        while (i < _.params_map.items.len) {
            if (_.params_map.items[i].index == target && _.params_map.items[i].matcher != null) {
                return &_.params_map.items[i].matcher.?;
            }
            i += 1;
        }
        return null;
    }
}

/// Bucket mapping an uppercase HTTP method (or `""` for all methods) to its `MethodData` list.
pub struct MethodBucket {
    pub method: []u8,
    pub entries: std.ArrayListUnmanaged(MethodData),
}

/// Child edge mapping a static segment literal to its child `Node`.
pub struct StaticChild {
    pub key: []u8,
    pub node: *Node,
}

/// Radix-tree node mirroring `Node<T>` in upstream `rou3@1.0.0`.
pub struct Node {
    pub key: []u8,
    pub static_children: std.ArrayListUnmanaged(StaticChild),
    pub param: *Node? = null,
    pub wildcard: *Node? = null,
    /// On a wildcard node: reverse trie of segments that follow `**`.
    pub suffix: *Node? = null,
    /// Set on every node along the path to a wildcard with a `suffix` trie.
    pub has_suffix: bool = false,
    /// True if any route under this param node has a regex/inline segment constraint.
    pub has_regex_param: bool = false,
    pub methods: std.ArrayListUnmanaged(MethodBucket),

    pub static fn create(allocator: std.mem.Allocator, key: []const u8) -> !*Node {
        let node = try allocator.create(Node);
        errdefer allocator.destroy(node);
        const key_copy = try allocator.dupe(u8, key);
        node.* = Node{
            .key = key_copy,
            .static_children = .{},
            .param = null,
            .wildcard = null,
            .suffix = null,
            .has_suffix = false,
            .has_regex_param = false,
            .methods = .{},
        };
        return node;
    }

    pub fn destroyRecursive(*_, allocator: std.mem.Allocator) {
        allocator.free(_.key);
        let i: usize = 0;
        while (i < _.static_children.items.len) {
            allocator.free(_.static_children.items[i].key);
            _.static_children.items[i].node.destroyRecursive(allocator);
            i += 1;
        }
        _.static_children.deinit(allocator);

        if (_.param != null) {
            _.param.?.destroyRecursive(allocator);
            _.param = null;
        }
        if (_.wildcard != null) {
            _.wildcard.?.destroyRecursive(allocator);
            _.wildcard = null;
        }
        if (_.suffix != null) {
            _.suffix.?.destroyRecursive(allocator);
            _.suffix = null;
        }

        let m: usize = 0;
        while (m < _.methods.items.len) {
            allocator.free(_.methods.items[m].method);
            let e: usize = 0;
            while (e < _.methods.items[m].entries.items.len) {
                _.methods.items[m].entries.items[e].deinit(allocator);
                e += 1;
            }
            _.methods.items[m].entries.deinit(allocator);
            m += 1;
        }
        _.methods.deinit(allocator);
        allocator.destroy();
    }

    pub fn getStaticChild(seg: []const u8) -> *Node? {
        let i: usize = 0;
        while (i < _.static_children.items.len) {
            if (std.mem.eql(u8, _.static_children.items[i].key, seg)) {
                return _.static_children.items[i].node;
            }
            i += 1;
        }
        return null;
    }

    pub fn getOrCreateStaticChild(*_, allocator: std.mem.Allocator, seg: []const u8) -> !*Node {
        const existing = _.getStaticChild(seg);
        if (existing != null) {
            return existing.?;
        }
        const child = try Node.create(allocator, seg);
        errdefer child.destroyRecursive(allocator);
        const k = try allocator.dupe(u8, seg);
        errdefer allocator.free(k);
        try _.static_children.append(allocator, StaticChild{
            .key = k,
            .node = child,
        });
        return child;
    }

    pub fn removeStaticChild(*_, allocator: std.mem.Allocator, seg: []const u8) {
        let i: usize = 0;
        while (i < _.static_children.items.len) {
            if (std.mem.eql(u8, _.static_children.items[i].key, seg)) {
                allocator.free(_.static_children.items[i].key);
                _.static_children.items[i].node.destroyRecursive(allocator);
                * = _.static_children.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }

    pub fn getMethodEntries(method: []const u8) -> ([]const MethodData)? {
        let i: usize = 0;
        while (i < _.methods.items.len) {
            if (std.mem.eql(u8, _.methods.items[i].method, method)) {
                return _.methods.items[i].entries.items;
            }
            i += 1;
        }
        return null;
    }

    pub fn getMethodBucketMut(*_, method: []const u8) -> *MethodBucket? {
        let i: usize = 0;
        while (i < _.methods.items.len) {
            if (std.mem.eql(u8, _.methods.items[i].method, method)) {
                return &_.methods.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn appendMethodEntry(*_, allocator: std.mem.Allocator, method: []const u8, entry: MethodData) -> !void {
        const bucket = _.getMethodBucketMut(method);
        if (bucket != null) {
            try bucket.?.entries.append(allocator, entry);
            return;
        }
        const m_copy = try allocator.dupe(u8, method);
        errdefer allocator.free(m_copy);
        let list: std.ArrayListUnmanaged(MethodData) = .{};
        errdefer list.deinit(allocator);
        try list.append(allocator, entry);
        try _.methods.append(allocator, MethodBucket{
            .method = m_copy,
            .entries = list,
        });
    }

    pub fn isEmpty() -> bool {
        return _.methods.items.len == 0 &&
            _.static_children.items.len == 0 &&
            _.param == null &&
            _.wildcard == null &&
            _.suffix == null;
    }
}

/// Fast-path static route map entry mapping exact normalized path -> `*Node`.
pub struct StaticMapEntry {
    pub path: []u8,
    pub node: *Node,
}

/// Main `rou3` router context holding the radix tree root and O(1) static route map.
/// Mirrors `RouterContext<T>` in upstream `rou3@1.0.0`.
pub struct RouterContext {
    pub allocator: std.mem.Allocator,
    pub root: *Node,
    pub static_map: std.ArrayListUnmanaged(StaticMapEntry),
    next_variant_token: u64,

    /// Create a new empty `RouterContext`.
    pub static fn init(allocator: std.mem.Allocator) -> !RouterContext {
        const root = try Node.create(allocator, "");
        return RouterContext{
            .allocator = allocator,
            .root = root,
            .static_map = .{},
            .next_variant_token = 1,
        };
    }

    /// Free the entire radix tree and static route map.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.static_map.items.len) {
            _.allocator.free(_.static_map.items[i].path);
            i += 1;
        }
        _.static_map.deinit(_.allocator);
        _.root.destroyRecursive(_.allocator);
    }

    pub fn allocVariantToken(*_) -> u64 {
        const tok = _.next_variant_token;
        _.next_variant_token += 1;
        return tok;
    }

    pub fn getStaticNode(path: []const u8) -> *Node? {
        let i: usize = 0;
        while (i < _.static_map.items.len) {
            if (std.mem.eql(u8, _.static_map.items[i].path, path)) {
                return _.static_map.items[i].node;
            }
            i += 1;
        }
        return null;
    }

    pub fn setStaticNode(*_, path: []const u8, node: *Node) -> !void {
        let i: usize = 0;
        while (i < _.static_map.items.len) {
            if (std.mem.eql(u8, _.static_map.items[i].path, path)) {
                _.static_map.items[i].node = node;
                return;
            }
            i += 1;
        }
        const p = try _.allocator.dupe(u8, path);
        errdefer _.allocator.free(p);
        try _.static_map.append(_.allocator, StaticMapEntry{
            .path = p,
            .node = node,
        });
    }

    pub fn removeStaticNode(*_, path: []const u8) {
        let i: usize = 0;
        while (i < _.static_map.items.len) {
            if (std.mem.eql(u8, _.static_map.items[i].path, path)) {
                _.allocator.free(_.static_map.items[i].path);
                * = _.static_map.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }
}

/// Create a new `rou3` router context. Mirrors `createRouter<T>()` in npm `rou3@1.0.0`.
pub fn createRouter(allocator: std.mem.Allocator) -> !RouterContext {
    return RouterContext.init(allocator);
}

// ============================================================================
// Character & String Utility Helpers
// ============================================================================

fn isAlphaChar(c: u8) -> bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isDigitChar(c: u8) -> bool {
    return c >= '0' && c <= '9';
}

fn isWordChar(c: u8) -> bool {
    return isAlphaChar(c) || isDigitChar(c) || c == '_';
}

fn isHexChar(c: u8) -> bool {
    return isDigitChar(c) || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

fn toUpperAscii(allocator: std.mem.Allocator, s: []const u8) -> ![]u8 {
    let out = try allocator.alloc(u8, s.len);
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        out[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
        i += 1;
    }
    return out;
}

/// Convert a parameter name into a valid regex capture group name.
/// Mirrors `toGroupName(name)` in upstream `rou3@1.0.0`.
pub fn toGroupName(allocator: std.mem.Allocator, name: []const u8) -> ![]u8 {
    let is_simple = name.len > 0 && (isAlphaChar(name[0]) || name[0] == '_');
    if (is_simple) {
        if (std.mem.startsWith(u8, name, "__rou3_")) {
            is_simple = false;
        } else if (name.len >= 2 && name[0] == '_' && isDigitChar(name[1])) {
            is_simple = false;
        }
    }
    if (is_simple) {
        let i: usize = 1;
        while (i < name.len) {
            if (!isWordChar(name[i])) {
                is_simple = false;
                break;
            }
            i += 1;
        }
    }
    if (is_simple) {
        return try allocator.dupe(u8, name);
    }
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, ESCAPED_GROUP_PREFIX);
    let i: usize = 0;
    while (i < name.len) {
        if (name[i] == '_') {
            try out.appendSlice(allocator, "__");
        } else if (name[i] == '-') {
            try out.appendSlice(allocator, "_h");
        } else {
            try out.append(allocator, name[i]);
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Decode an internal regex capture group key back to the user-facing param name.
/// Mirrors `fromGroupName(key)` in upstream `rou3@1.0.0`.
pub fn fromGroupName(allocator: std.mem.Allocator, key: []const u8) -> ![]u8 {
    if (key.len == 0 || key[0] != '_') {
        return try allocator.dupe(u8, key);
    }
    if (std.mem.startsWith(u8, key, ESCAPED_GROUP_PREFIX)) {
        const rest = key[ESCAPED_GROUP_PREFIX.len..];
        let out: std.ArrayListUnmanaged(u8) = .{};
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < rest.len) {
            if (rest[i] == '_' && i + 1 < rest.len) {
                if (rest[i + 1] == '_') {
                    try out.append(allocator, '_');
                    i += 2;
                    continue;
                }
                if (rest[i + 1] == 'h') {
                    try out.append(allocator, '-');
                    i += 2;
                    continue;
                }
            }
            try out.append(allocator, rest[i]);
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
    if (std.mem.startsWith(u8, key, UNNAMED_GROUP_PREFIX)) {
        return try allocator.dupe(u8, key[UNNAMED_GROUP_PREFIX.len..]);
    }
    return try allocator.dupe(u8, key);
}

/// Format an unnamed capture index into `"0"`, `"1"`, ...
fn formatUnnamedIndex(allocator: std.mem.Allocator, index: usize) -> ![]u8 {
    return try std.fmt.allocPrint(allocator, "{d}", .{index});
}

/// Check if a byte requires percent-encoding in a static literal route segment.
fn needsLiteralEncode(c: u8) -> bool {
    if (c <= 0x20 || c >= 0x7F) {
        return true;
    }
    return c == '"' || c == '#' || c == '<' || c == '>' || c == '?' || c == '^' || c == '`' || c == '{' || c == '}';
}

/// Percent-encode literal route text to match `new URL().pathname` encoding.
/// Mirrors `encodeLiteral(text)` in upstream `rou3@1.0.0`.
pub fn encodeLiteral(allocator: std.mem.Allocator, text: []const u8) -> ![]u8 {
    let needs = false;
    let k: usize = 0;
    while (k < text.len) {
        if (needsLiteralEncode(text[k])) {
            needs = true;
            break;
        }
        k += 1;
    }
    if (!needs) {
        return try allocator.dupe(u8, text);
    }
    const hex = "0123456789ABCDEF";
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < text.len) {
        const c = text[i];
        if (needsLiteralEncode(c)) {
            try out.append(allocator, '%');
            try out.append(allocator, hex[(c >> 4) & 0x0F]);
            try out.append(allocator, hex[c & 0x0F]);
        } else {
            try out.append(allocator, c);
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Ensure a route pattern starts with `/` (or `{`).
/// Mirrors `absolutePattern(path)` in upstream `rou3@1.0.0`.
pub fn absolutePattern(allocator: std.mem.Allocator, path: []const u8) -> ![]u8 {
    if (path.len > 0 && (path[0] == '/' || path[0] == '{')) {
        return try allocator.dupe(u8, path);
    }
    let out = try allocator.alloc(u8, path.len + 1);
    out[0] = '/';
    @memcpy(out[1..], path);
    return out;
}

/// Resolve `.` and `..` segments in a lookup path, matching `new URL().pathname`.
/// Mirrors `normalizePath(path)` in upstream `rou3@1.0.0`.
pub fn normalizePath(allocator: std.mem.Allocator, path: []const u8) -> ![]u8 {
    if (std.mem.indexOf(u8, path, "/.") == null) {
        return try allocator.dupe(u8, path);
    }
    let parts: std.ArrayListUnmanaged([]const u8) = .{};
    defer parts.deinit(allocator);

    let start: usize = 0;
    let last_seg: []const u8 = "";
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len || path[i] == '/') {
            const seg = path[start..i];
            last_seg = seg;
            if (std.mem.eql(u8, seg, ".")) {
                // skip
            } else if (std.mem.eql(u8, seg, "..")) {
                if (parts.items.len > 1) {
                    * = parts.pop();
                }
            } else {
                try parts.append(allocator, seg);
            }
            start = i + 1;
        }
        i += 1;
    }
    if (std.mem.eql(u8, last_seg, ".") || std.mem.eql(u8, last_seg, "..")) {
        try parts.append(allocator, "");
    }
    if (parts.items.len == 0 || (parts.items.len == 1 && parts.items[0].len == 0)) {
        return try allocator.dupe(u8, "/");
    }
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let p: usize = 0;
    while (p < parts.items.len) {
        if (p > 0) {
            try out.append(allocator, '/');
        }
        try out.appendSlice(allocator, parts.items[p]);
        p += 1;
    }
    if (out.items.len == 0) {
        try out.append(allocator, '/');
    }
    return try out.toOwnedSlice(allocator);
}

/// Split a leading-slash path `"/a/b/c"` into segments `["a", "b", "c"]`.
/// Mirrors `splitPath(path)` in upstream `rou3@1.0.0`.
pub fn splitPath(allocator: std.mem.Allocator, path: []const u8) -> ![][]const u8 {
    let segs: std.ArrayListUnmanaged([]const u8) = .{};
    errdefer segs.deinit(allocator);
    if (path.len == 0) {
        return try segs.toOwnedSlice(allocator);
    }
    const start_offset: usize = if (path[0] == '/') 1 else 0;
    if (start_offset == path.len) {
        return try segs.toOwnedSlice(allocator);
    }
    let start: usize = start_offset;
    let i: usize = start_offset;
    while (i <= path.len) {
        if (i == path.len || path[i] == '/') {
            try segs.append(allocator, path[start..i]);
            start = i + 1;
        }
        i += 1;
    }
    return try segs.toOwnedSlice(allocator);
}

/// Split a route pattern into owned segments, trimming a single trailing slash.
fn splitRouteOwned(allocator: std.mem.Allocator, path: []const u8) -> ![][]u8 {
    let trimmed = path;
    if (trimmed.len > 0 && trimmed[trimmed.len - 1] == '/') {
        trimmed = trimmed[0 .. trimmed.len - 1];
    }
    const raw = try splitPath(allocator, trimmed);
    defer allocator.free(raw);
    let out = try allocator.alloc([]u8, raw.len);
    let built: usize = 0;
    errdefer {
        let k: usize = 0;
        while (k < built) {
            allocator.free(out[k]);
            k += 1;
        }
        allocator.free(out);
    }
    while (built < raw.len) {
        out[built] = try allocator.dupe(u8, raw[built]);
        built += 1;
    }
    return out;
}

fn freeStringSlice(allocator: std.mem.Allocator, list: [][]u8) {
    let i: usize = 0;
    while (i < list.len) {
        allocator.free(list[i]);
        i += 1;
    }
    allocator.free(list);
}

/// Encode backslash-escaped pattern characters (`\:`, `\(`, `\)`, `\{`, `\}`, `\\`)
/// into sentinel pairs so later parsers ignore them.
fn encodeEscapes(allocator: std.mem.Allocator, path: []const u8) -> ![]u8 {
    if (std.mem.indexOfScalar(u8, path, '\\') == null) {
        return try allocator.dupe(u8, path);
    }
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < path.len) {
        if (path[i] == '\\' && i + 1 < path.len) {
            const idx_opt = std.mem.indexOfScalar(u8, ESCAPABLE, path[i + 1]);
            if (idx_opt != null) {
                try out.append(allocator, ESCAPE_SENTINEL);
                try out.append(allocator, @intCast('0' + idx_opt.?));
                i += 2;
                continue;
            }
        }
        try out.append(allocator, path[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Decode sentinel escape pairs back into literal characters (with optional `prefix`).
fn decodeEscapes(allocator: std.mem.Allocator, segment: []const u8, prefix: []const u8) -> ![]u8 {
    if (std.mem.indexOfScalar(u8, segment, ESCAPE_SENTINEL) == null) {
        return try allocator.dupe(u8, segment);
    }
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < segment.len) {
        if (segment[i] == ESCAPE_SENTINEL && i + 1 < segment.len && segment[i + 1] >= '0' && segment[i + 1] <= '5') {
            const idx: usize = @intCast(segment[i + 1] - '0');
            try out.appendSlice(allocator, prefix);
            try out.append(allocator, ESCAPABLE[idx]);
            i += 2;
            continue;
        }
        try out.append(allocator, segment[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Validate route syntax constraints: rejects raw tab/LF/CR, unbalanced `()` or `{}`,
/// and anchors/look-arounds inside regex constraints.
/// Mirrors `checkConstraints(route)` in upstream `rou3@1.0.0`.
pub fn checkConstraints(route: []const u8) -> !void {
    let paren_depth: i64 = 0;
    let brace_depth: i64 = 0;
    let in_bracket = false;
    let i: usize = 0;
    while (i < route.len) {
        const c = route[i];
        if (c == '\t' || c == '\n' || c == '\r') {
            return Rou3Error.InvalidSyntax;
        }
        if (c == '\\') {
            if (i + 1 >= route.len || route[i + 1] == '/') {
                return Rou3Error.InvalidSyntax;
            }
            if (paren_depth > 0 && route[i + 1] >= '1' && route[i + 1] <= '9') {
                return Rou3Error.InvalidConstraint;
            }
            i += 2;
            continue;
        }
        if (paren_depth > 0) {
            if (c == '[') {
                in_bracket = true;
            } else if (c == ']' && in_bracket) {
                in_bracket = false;
            } else if (!in_bracket) {
                if (c == '^' || c == '$') {
                    return Rou3Error.InvalidConstraint;
                }
                if (c == '(' && i + 1 < route.len && route[i + 1] == '?') {
                    if (i + 2 < route.len && (route[i + 2] == '=' || route[i + 2] == '!' || route[i + 2] == '<')) {
                        return Rou3Error.InvalidConstraint;
                    }
                }
            }
        }
        if (c == '(' && !in_bracket) {
            paren_depth += 1;
        } else if (c == ')' && !in_bracket) {
            if (paren_depth == 0) {
                return Rou3Error.UnclosedGroup;
            }
            paren_depth -= 1;
        } else if (c == '/' && paren_depth > 0) {
            return Rou3Error.UnclosedGroup;
        } else if (c == '{' && paren_depth == 0) {
            if (brace_depth > 0) {
                return Rou3Error.UnbalancedBraces;
            }
            brace_depth += 1;
        } else if (c == '}' && paren_depth == 0) {
            if (brace_depth == 0) {
                return Rou3Error.UnbalancedBraces;
            }
            brace_depth -= 1;
        }
        i += 1;
    }
    if (paren_depth != 0) {
        return Rou3Error.UnclosedGroup;
    }
    if (brace_depth != 0) {
        return Rou3Error.UnbalancedBraces;
    }
}

fn isDotSeg(seg: []const u8) -> u8 {
    if (std.mem.eql(u8, seg, ".") || std.ascii.eqlIgnoreCase(seg, "%2e")) {
        return 1;
    }
    if (std.mem.eql(u8, seg, "..") ||
        std.ascii.eqlIgnoreCase(seg, "%2e.") ||
        std.ascii.eqlIgnoreCase(seg, ".%2e") ||
        std.ascii.eqlIgnoreCase(seg, "%2e%2e"))
    {
        return 2;
    }
    return 0;
}

fn isPlainTextSegment(seg: []const u8) -> bool {
    if (std.mem.eql(u8, seg, "*") || std.mem.startsWith(u8, seg, "**")) {
        return false;
    }
    let i: usize = 0;
    while (i < seg.len) {
        const c = seg[i];
        if (c == '\\') {
            i += 2;
            continue;
        }
        if (c == ':' || c == '(' || c == '*' || c == '{' || c == '}' || c == '?') {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Resolve `.` and `..` segments in a route pattern at registration time,
/// rejecting dot segments adjacent to params, catch-alls, or groups.
/// Mirrors `dotSegments(path)` in upstream `rou3@1.0.0`.
pub fn dotSegments(allocator: std.mem.Allocator, path: []const u8) -> ![]u8 {
    let raw: std.ArrayListUnmanaged([]const u8) = .{};
    defer raw.deinit(allocator);
    let has_dot = false;

    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len || path[i] == '/') {
            const seg = path[start..i];
            if (isDotSeg(seg) != 0) {
                has_dot = true;
            }
            try raw.append(allocator, seg);
            start = i + 1;
        }
        i += 1;
    }
    if (!has_dot) {
        return try allocator.dupe(u8, path);
    }

    let out_segs: std.ArrayListUnmanaged([]const u8) = .{};
    defer out_segs.deinit(allocator);
    try out_segs.append(allocator, raw.items[0]);

    let prev_was_dot = false;
    let idx: usize = 1;
    while (idx < raw.items.len) {
        const seg = raw.items[idx];
        const dot_kind = isDotSeg(seg);
        if (dot_kind != 0) {
            if (dot_kind == 2 && (out_segs.items.len > 1 || out_segs.items[0].len > 0)) {
                const popped = out_segs.pop().?;
                if (!isPlainTextSegment(popped)) {
                    return Rou3Error.InvalidDotSegment;
                }
            }
            prev_was_dot = true;
            idx += 1;
            continue;
        }
        if (prev_was_dot && seg.len > 0 && (seg[0] == ':' || seg[0] == '*' || seg[0] == '(')) {
            return Rou3Error.InvalidDotSegment;
        }
        try out_segs.append(allocator, seg);
        prev_was_dot = false;
        idx += 1;
    }
    if (prev_was_dot) {
        try out_segs.append(allocator, "");
    }

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let k: usize = 0;
    while (k < out_segs.items.len) {
        if (k > 0) {
            try out.append(allocator, '/');
        }
        try out.appendSlice(allocator, out_segs.items[k]);
        k += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Classify a segment as static, dynamic param, or catch-all wildcard.
/// Mirrors `segmentKey(segment)` in upstream `rou3@1.0.0`.
pub fn classifySegment(segment: []const u8) -> SegmentKind {
    if (std.mem.eql(u8, segment, "*") || std.mem.startsWith(u8, segment, "**")) {
        return SegmentKind.wildcard_seg;
    }
    if (std.mem.indexOfScalar(u8, segment, ':') != null ||
        std.mem.indexOfScalar(u8, segment, '(') != null ||
        std.mem.indexOfScalar(u8, segment, '*') != null)
    {
        return SegmentKind.param_seg;
    }
    return SegmentKind.static_seg;
}

/// Check if a segment is a plain `:name` parameter with no constraint or prefix/suffix.
fn isPlainParamSegment(segment: []const u8) -> bool {
    if (segment.len < 2 || segment[0] != ':') {
        return false;
    }
    if (!isAlphaChar(segment[1]) && segment[1] != '_') {
        return false;
    }
    let i: usize = 2;
    while (i < segment.len) {
        if (!isWordChar(segment[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Check whether a parameter name is valid (`[A-Za-z_]\w*`).
fn isValidParamName(name: []const u8) -> bool {
    if (name.len == 0) {
        return false;
    }
    if (!isAlphaChar(name[0]) && name[0] != '_') {
        return false;
    }
    let i: usize = 1;
    while (i < name.len) {
        if (!isWordChar(name[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Compile a dynamic segment (e.g. `v:ver`, `:id(\d+)`, `:slug([a-z-]+)`, `*.json`)
/// into a `SegmentMatcher` with specificity ranking.
/// Mirrors `getParamRegexp(...)` in upstream `rou3@1.0.0`.
fn compileSegmentMatcher(
    allocator: std.mem.Allocator,
    segment: []const u8,
    unnamed_start: usize,
    next_unnamed_out: *usize,
) -> !SegmentMatcher {
    let tokens: std.ArrayListUnmanaged(SegToken) = .{};
    errdefer {
        let k: usize = 0;
        while (k < tokens.items.len) {
            allocator.free(tokens.items[k].name);
            allocator.free(tokens.items[k].pattern);
            k += 1;
        }
        tokens.deinit(allocator);
    }

    let unnamed_idx = unnamed_start;
    let literal_chars: usize = 0;
    let constraint_score: usize = 0;
    let is_plain = true;
    let lit_buf: std.ArrayListUnmanaged(u8) = .{};
    defer lit_buf.deinit(allocator);

    let i: usize = 0;
    while (i < segment.len) {
        const c = segment[i];
        if (c == ESCAPE_SENTINEL && i + 1 < segment.len && segment[i + 1] >= '0' && segment[i + 1] <= '5') {
            const esc_idx: usize = @intCast(segment[i + 1] - '0');
            try lit_buf.append(allocator, ESCAPABLE[esc_idx]);
            literal_chars += 1;
            is_plain = false;
            i += 2;
            continue;
        }
        if (c == '\\' && i + 1 < segment.len) {
            try lit_buf.append(allocator, segment[i + 1]);
            literal_chars += 1;
            is_plain = false;
            i += 2;
            continue;
        }
        if (c == '*') {
            if (lit_buf.items.len > 0) {
                try tokens.append(allocator, SegToken{
                    .kind = SegTokenKind.literal,
                    .name = try allocator.dupe(u8, ""),
                    .pattern = try lit_buf.toOwnedSlice(allocator),
                });
            }
            const nm = try formatUnnamedIndex(allocator, unnamed_idx);
            unnamed_idx += 1;
            try tokens.append(allocator, SegToken{
                .kind = SegTokenKind.star_any,
                .name = nm,
                .pattern = try allocator.dupe(u8, ""),
            });
            i += 1;
            continue;
        }
        if (c == ':') {
            if (lit_buf.items.len > 0) {
                try tokens.append(allocator, SegToken{
                    .kind = SegTokenKind.literal,
                    .name = try allocator.dupe(u8, ""),
                    .pattern = try lit_buf.toOwnedSlice(allocator),
                });
            }
            let j: usize = i + 1;
            while (j < segment.len && isWordChar(segment[j])) {
                j += 1;
            }
            const pname = segment[i + 1 .. j];
            if (!isValidParamName(pname)) {
                return Rou3Error.InvalidSyntax;
            }
            let kind = SegTokenKind.param_any;
            let pat: []const u8 = "";
            if (j < segment.len && segment[j] == '(') {
                const close_opt = findClosingParen(segment, j);
                if (close_opt == null) {
                    return Rou3Error.UnclosedGroup;
                }
                const close = close_opt.?;
                const inner = segment[j + 1 .. close];
                const classified = classifyConstraintBody(inner);
                kind = classified.kind;
                pat = classified.pat;
                is_plain = false;
                constraint_score += 4;
                j = close + 1;
            }
            let is_opt = false;
            if (j < segment.len && segment[j] == '?') {
                is_opt = true;
                j += 1;
            }
            try tokens.append(allocator, SegToken{
                .kind = kind,
                .name = try allocator.dupe(u8, pname),
                .pattern = try allocator.dupe(u8, pat),
                .optional = is_opt,
            });
            i = j;
            continue;
        }
        if (c == '(') {
            if (lit_buf.items.len > 0) {
                try tokens.append(allocator, SegToken{
                    .kind = SegTokenKind.literal,
                    .name = try allocator.dupe(u8, ""),
                    .pattern = try lit_buf.toOwnedSlice(allocator),
                });
            }
            const close_opt = findClosingParen(segment, i);
            if (close_opt == null) {
                return Rou3Error.UnclosedGroup;
            }
            const close = close_opt.?;
            const inner = segment[i + 1 .. close];
            const classified = classifyConstraintBody(inner);
            const nm = try formatUnnamedIndex(allocator, unnamed_idx);
            unnamed_idx += 1;
            is_plain = false;
            constraint_score += 4;
            try tokens.append(allocator, SegToken{
                .kind = classified.kind,
                .name = nm,
                .pattern = try allocator.dupe(u8, classified.pat),
            });
            i = close + 1;
            continue;
        }
        try lit_buf.append(allocator, c);
        literal_chars += 1;
        is_plain = false;
        i += 1;
    }

    if (lit_buf.items.len > 0) {
        try tokens.append(allocator, SegToken{
            .kind = SegTokenKind.literal,
            .name = try allocator.dupe(u8, ""),
            .pattern = try lit_buf.toOwnedSlice(allocator),
        });
    }

    next_unnamed_out.* = unnamed_idx;
    const raw_rank: f64 = @floatFromInt(literal_chars * 16 + constraint_score);
    return SegmentMatcher{
        .source = try allocator.dupe(u8, segment),
        .tokens = tokens,
        .rank = raw_rank / 4294967296.0,
        .is_plain = is_plain,
        .in_place = null,
    };
}

struct ClassifiedConstraint {
    pub kind: SegTokenKind,
    pub pat: []const u8,
}

fn classifyConstraintBody(inner: []const u8) -> ClassifiedConstraint {
    if (std.mem.eql(u8, inner, "\\d+") || std.mem.eql(u8, inner, "[0-9]+")) {
        return ClassifiedConstraint{ .kind = SegTokenKind.param_digits, .pat = inner };
    }
    if (std.mem.eql(u8, inner, "\\w+")) {
        return ClassifiedConstraint{ .kind = SegTokenKind.param_word, .pat = inner };
    }
    if (std.mem.eql(u8, inner, "[a-zA-Z]+")) {
        return ClassifiedConstraint{ .kind = SegTokenKind.param_alpha, .pat = inner };
    }
    if (std.mem.eql(u8, inner, "[0-9a-fA-F]+") || std.mem.eql(u8, inner, "[a-f0-9]+")) {
        return ClassifiedConstraint{ .kind = SegTokenKind.param_hex, .pat = inner };
    }
    if (inner.len >= 3 && inner[0] == '[' && (inner[inner.len - 1] == '+' || inner[inner.len - 1] == '*')) {
        if (inner[inner.len - 2] == ']') {
            return ClassifiedConstraint{
                .kind = SegTokenKind.param_charset,
                .pat = inner[1 .. inner.len - 2],
            };
        }
    }
    if (inner.len >= 2 && inner[0] == '[' && inner[inner.len - 1] == ']') {
        return ClassifiedConstraint{
            .kind = SegTokenKind.param_charset,
            .pat = inner[1 .. inner.len - 1],
        };
    }
    if (std.mem.indexOfScalar(u8, inner, '|') != null) {
        return ClassifiedConstraint{ .kind = SegTokenKind.param_choices, .pat = inner };
    }
    if (std.mem.eql(u8, inner, ".*") || std.mem.eql(u8, inner, ".+") || std.mem.eql(u8, inner, "[^/]+")) {
        return ClassifiedConstraint{ .kind = SegTokenKind.param_any, .pat = inner };
    }
    // Exact literal choice fallback (e.g. `:id(42)`)
    return ClassifiedConstraint{ .kind = SegTokenKind.param_choices, .pat = inner };
}

fn findClosingParen(s: []const u8, open_idx: usize) -> usize? {
    let depth: usize = 0;
    let i: usize = open_idx;
    while (i < s.len) {
        if (s[i] == '\\') {
            i += 2;
            continue;
        }
        if (s[i] == '(') {
            depth += 1;
        } else if (s[i] == ')') {
            depth -= 1;
            if (depth == 0) {
                return i;
            }
        }
        i += 1;
    }
    return null;
}

// ============================================================================
// Pattern Expansion: Groups `{...}?`, Modifiers `:x?` / `:x+` / `:x*`, `(.*)`
// ============================================================================

/// Expand the first `{...}` or `{...}?` group in `path`.
/// Returns `null` if no `{...}` group is present, or 1..2 expanded patterns.
fn expandFirstGroup(allocator: std.mem.Allocator, path: []const u8) -> !([][]u8)? {
    let open_idx: usize? = null;
    let i: usize = 0;
    while (i < path.len) {
        if (path[i] == '\\') {
            i += 2;
            continue;
        }
        if (path[i] == '{') {
            open_idx = i;
            break;
        }
        i += 1;
    }
    if (open_idx == null) {
        return null;
    }
    const open = open_idx.?;
    let close_idx: usize? = null;
    let j: usize = open + 1;
    while (j < path.len) {
        if (path[j] == '\\') {
            j += 2;
            continue;
        }
        if (path[j] == '}') {
            close_idx = j;
            break;
        }
        j += 1;
    }
    if (close_idx == null) {
        return Rou3Error.UnbalancedBraces;
    }
    const close = close_idx.?;
    const pre = path[0..open];
    const body = path[open + 1 .. close];
    const is_opt = (close + 1 < path.len) && (path[close + 1] == '?');
    if (close + 1 < path.len && (path[close + 1] == '+' || path[close + 1] == '*')) {
        return Rou3Error.MisplacedModifier;
    }
    const post = if (is_opt) path[close + 2 ..] else path[close + 1 ..];

    let results: std.ArrayListUnmanaged([]u8) = .{};
    errdefer {
        let k: usize = 0;
        while (k < results.items.len) {
            allocator.free(results.items[k]);
            k += 1;
        }
        results.deinit(allocator);
    }

    // Variant 1: with group body included
    const with_body = try std.fmt.allocPrint(allocator, "{s}{s}{s}", .{ pre, body, post });
    try results.append(allocator, with_body);

    // Variant 2: without group body (when `{...}?`)
    if (is_opt) {
        const without_raw = try std.fmt.allocPrint(allocator, "{s}{s}", .{ pre, post });
        defer allocator.free(without_raw);
        const without_abs = try absolutePattern(allocator, without_raw);
        try results.append(allocator, without_abs);
    }

    return try results.toOwnedSlice(allocator);
}

/// Rewrite `(.*)` / `:name(.*)` into `*` / `**:name` catch-all syntax.
fn rewriteStarGroups(allocator: std.mem.Allocator, path: []const u8) -> ![]u8 {
    if (std.mem.indexOf(u8, path, "(.*)") == null) {
        return try allocator.dupe(u8, path);
    }
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < path.len) {
        if (path[i] == '\\' && i + 1 < path.len) {
            try out.appendSlice(allocator, path[i .. i + 2]);
            i += 2;
            continue;
        }
        if (path[i] == ':') {
            let j = i + 1;
            while (j < path.len && isWordChar(path[j])) {
                j += 1;
            }
            if (j + 4 <= path.len && std.mem.eql(u8, path[j .. j + 4], "(.*)")) {
                try out.appendSlice(allocator, "**:");
                try out.appendSlice(allocator, path[i + 1 .. j]);
                i = j + 4;
                continue;
            }
        }
        if (i + 4 <= path.len && std.mem.eql(u8, path[i .. i + 4], "(.*)")) {
            try out.append(allocator, '*');
            i += 4;
            continue;
        }
        try out.append(allocator, path[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Expand whole-segment modifiers `:name?`, `:name+`, `:name*` into equivalent route variants.
/// Returns `null` if no modifier expansion is needed.
fn expandSegmentModifiers(allocator: std.mem.Allocator, segments: []const []u8) -> !([][]u8)? {
    let i: usize = 0;
    while (i < segments.len) {
        const seg = segments[i];
        if (seg.len >= 3 && seg[0] == ':') {
            const last = seg[seg.len - 1];
            if (last == '?' || last == '+' || last == '*') {
                const base = seg[0 .. seg.len - 1];
                const param_name = base[1..];
                if (!isValidParamName(param_name)) {
                    // May be `:name(regex)?`
                    if (last != '?') {
                        return Rou3Error.MisplacedModifier;
                    }
                }
                let variants: std.ArrayListUnmanaged([]u8) = .{};
                errdefer {
                    let k: usize = 0;
                    while (k < variants.items.len) {
                        allocator.free(variants.items[k]);
                        k += 1;
                    }
                    variants.deinit(allocator);
                }

                if (last == '?') {
                    // Variant 1: without this optional segment
                    try variants.append(allocator, try joinSegmentsExcept(allocator, segments, i));
                    // Variant 2: with this segment (without trailing `?`)
                    try variants.append(allocator, try joinSegmentsReplace(allocator, segments, i, base));
                } else if (last == '+') {
                    // One or more -> `**:name`
                    const wc = try std.fmt.allocPrint(allocator, "**:{s}", .{param_name});
                    defer allocator.free(wc);
                    try variants.append(allocator, try joinSegmentsReplace(allocator, segments, i, wc));
                } else {
                    // Zero or more (`*`) -> variant without segment + variant with `**:name`
                    try variants.append(allocator, try joinSegmentsExcept(allocator, segments, i));
                    const wc = try std.fmt.allocPrint(allocator, "**:{s}", .{param_name});
                    defer allocator.free(wc);
                    try variants.append(allocator, try joinSegmentsReplace(allocator, segments, i, wc));
                }
                return try variants.toOwnedSlice(allocator);
            }
        }
        i += 1;
    }
    return null;
}

fn joinSegmentsExcept(allocator: std.mem.Allocator, segments: []const []u8, skip_idx: usize) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < segments.len) {
        if (i != skip_idx) {
            try out.append(allocator, '/');
            try out.appendSlice(allocator, segments[i]);
        }
        i += 1;
    }
    if (out.items.len == 0) {
        try out.append(allocator, '/');
    }
    return try out.toOwnedSlice(allocator);
}

fn joinSegmentsReplace(allocator: std.mem.Allocator, segments: []const []u8, rep_idx: usize, replacement: []const u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < segments.len) {
        try out.append(allocator, '/');
        if (i == rep_idx) {
            try out.appendSlice(allocator, replacement);
        } else {
            try out.appendSlice(allocator, segments[i]);
        }
        i += 1;
    }
    if (out.items.len == 0) {
        try out.append(allocator, '/');
    }
    return try out.toOwnedSlice(allocator);
}

fn joinSegmentsAll(allocator: std.mem.Allocator, segments: []const []u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < segments.len) {
        try out.append(allocator, '/');
        try out.appendSlice(allocator, segments[i]);
        i += 1;
    }
    if (out.items.len == 0) {
        try out.append(allocator, '/');
    }
    return try out.toOwnedSlice(allocator);
}

// ============================================================================
// Core Router Operations: addRoute, findRoute, findAllRoutes, removeRoute
// ============================================================================

/// Add a route to `ctx`. `method` is uppercased (or `""` to match every HTTP method).
/// Mirrors `addRoute<T>(ctx, method, path, data)` in npm `rou3@1.0.0`.
pub fn addRoute(ctx: *RouterContext, method: []const u8, path: []const u8, data: []const u8) -> !void {
    const upper_method = try toUpperAscii(ctx.allocator, method);
    defer ctx.allocator.free(upper_method);

    const abs = try absolutePattern(ctx.allocator, path);
    defer ctx.allocator.free(abs);

    try checkConstraints(abs);

    const resolved = try dotSegments(ctx.allocator, abs);
    defer ctx.allocator.free(resolved);

    const rewritten = try rewriteStarGroups(ctx.allocator, resolved);
    defer ctx.allocator.free(rewritten);

    let variant_tok: u64 = 0;
    try addExpanded(ctx, upper_method, rewritten, data, resolved, &variant_tok);
}

fn addExpanded(
    ctx: *RouterContext,
    method: []const u8,
    path: []const u8,
    data: []const u8,
    route_id: []const u8,
    variant_tok: *u64,
) -> !void {
    const group_exp = try expandFirstGroup(ctx.allocator, path);
    if (group_exp != null) {
        const list = group_exp.?;
        defer freeStringSlice(ctx.allocator, list);
        if (list.len > 1 && variant_tok.* == 0) {
            variant_tok.* = ctx.allocVariantToken();
        }
        let i: usize = 0;
        while (i < list.len) {
            try addExpanded(ctx, method, list[i], data, route_id, variant_tok);
            i += 1;
        }
        return;
    }

    const escaped = try encodeEscapes(ctx.allocator, path);
    defer ctx.allocator.free(escaped);

    const segments = try splitRouteOwned(ctx.allocator, escaped);
    defer freeStringSlice(ctx.allocator, segments);

    const mod_exp = try expandSegmentModifiers(ctx.allocator, segments);
    if (mod_exp != null) {
        const list = mod_exp.?;
        defer freeStringSlice(ctx.allocator, list);
        if (list.len > 1 && variant_tok.* == 0) {
            variant_tok.* = ctx.allocVariantToken();
        }
        let i: usize = 0;
        while (i < list.len) {
            try addExpanded(ctx, method, list[i], data, route_id, variant_tok);
            i += 1;
        }
        return;
    }

    try insertSegments(ctx, method, segments, data, route_id, variant_tok.*);
}

fn insertSegments(
    ctx: *RouterContext,
    method: []const u8,
    segments: []const []u8,
    data: []const u8,
    route_id: []const u8,
    variant_tok: u64,
) -> !void {
    let node: *Node = ctx.root;
    let unnamed_idx: usize = 0;
    let params_map: std.ArrayListUnmanaged(ParamMapEntry) = .{};
    errdefer {
        let k: usize = 0;
        while (k < params_map.items.len) {
            params_map.items[k].deinit(ctx.allocator);
            k += 1;
        }
        params_map.deinit(ctx.allocator);
    }

    let seen_names: std.ArrayListUnmanaged([]const u8) = .{};
    defer seen_names.deinit(ctx.allocator);

    let trail: std.ArrayListUnmanaged(*Node) = .{};
    defer trail.deinit(ctx.allocator);

    let suffix_edges: std.ArrayListUnmanaged([]u8) = .{};
    defer {
        let k: usize = 0;
        while (k < suffix_edges.items.len) {
            ctx.allocator.free(suffix_edges.items[k]);
            k += 1;
        }
        suffix_edges.deinit(ctx.allocator);
    }
    let suffix_is_param: std.ArrayListUnmanaged(bool) = .{};
    defer suffix_is_param.deinit(ctx.allocator);

    let in_suffix = false;
    let wildcard_index: usize = 0;
    let total_rank: f64 = 0.0;

    let i: usize = 0;
    while (i < segments.len) {
        const seg = segments[i];
        const kind = classifySegment(seg);

        if (kind == SegmentKind.wildcard_seg) {
            if (in_suffix) {
                return Rou3Error.MultipleCatchAll;
            }
            try trail.append(ctx.allocator, node);
            if (node.wildcard == null) {
                node.wildcard = try Node.create(ctx.allocator, "**");
            }
            node = node.wildcard.?;

            const is_single_star = std.mem.eql(u8, seg, "*");
            const is_bare_double = std.mem.eql(u8, seg, "**");
            let pname: []u8 = undefined;
            if (is_bare_double) {
                if (hasName(seen_names.items, "_")) {
                    return Rou3Error.DuplicateParamName;
                }
                try seen_names.append(ctx.allocator, "_");
                pname = try formatUnnamedIndex(ctx.allocator, unnamed_idx);
                unnamed_idx += 1;
            } else if (is_single_star) {
                pname = try formatUnnamedIndex(ctx.allocator, unnamed_idx);
                unnamed_idx += 1;
            } else if (std.mem.startsWith(u8, seg, "**:")) {
                const raw_name = seg[3..];
                if (!isValidParamName(raw_name)) {
                    return Rou3Error.InvalidSyntax;
                }
                if (hasName(seen_names.items, raw_name)) {
                    return Rou3Error.DuplicateParamName;
                }
                try seen_names.append(ctx.allocator, raw_name);
                pname = try ctx.allocator.dupe(u8, raw_name);
            } else {
                return Rou3Error.InvalidSyntax;
            }

            try params_map.append(ctx.allocator, ParamMapEntry{
                .index = -(@as(i64, @intCast(i)) + 1),
                .name = pname,
                .matcher = null,
                .optional = is_bare_double,
                .empty_or_plain = is_single_star,
                .in_place = null,
                .join_slash = false,
            });

            if (i + 1 == segments.len) {
                break;
            }
            in_suffix = true;
            wildcard_index = i;
            i += 1;
            continue;
        }

        if (kind == SegmentKind.param_seg) {
            if (in_suffix) {
                try suffix_edges.append(ctx.allocator, try ctx.allocator.dupe(u8, "*"));
                try suffix_is_param.append(ctx.allocator, true);
            } else {
                try trail.append(ctx.allocator, node);
                if (node.param == null) {
                    node.param = try Node.create(ctx.allocator, "*");
                }
                node = node.param.?;
            }

            if (isPlainParamSegment(seg)) {
                const raw_name = seg[1..];
                if (hasName(seen_names.items, raw_name)) {
                    return Rou3Error.DuplicateParamName;
                }
                try seen_names.append(ctx.allocator, raw_name);
                try params_map.append(ctx.allocator, ParamMapEntry{
                    .index = @intCast(i),
                    .name = try ctx.allocator.dupe(u8, raw_name),
                    .matcher = null,
                    .optional = false,
                    .empty_or_plain = true,
                    .in_place = null,
                    .join_slash = false,
                });
            } else {
                let next_u = unnamed_idx;
                let matcher = try compileSegmentMatcher(ctx.allocator, seg, unnamed_idx, &next_u);
                unnamed_idx = next_u;
                total_rank += matcher.rank;
                if (!in_suffix) {
                    node.has_regex_param = true;
                }
                const plain_flag = matcher.is_plain;
                try params_map.append(ctx.allocator, ParamMapEntry{
                    .index = @intCast(i),
                    .name = try ctx.allocator.dupe(u8, ""),
                    .matcher = matcher,
                    .optional = false,
                    .empty_or_plain = plain_flag,
                    .in_place = null,
                    .join_slash = false,
                });
            }
            i += 1;
            continue;
        }

        // Static segment
        if (std.mem.indexOfScalar(u8, seg, '?') != null) {
            return Rou3Error.MisplacedModifier;
        }
        const unescaped = try decodeEscapes(ctx.allocator, seg, "");
        defer ctx.allocator.free(unescaped);
        const lit = try encodeLiteral(ctx.allocator, unescaped);
        defer ctx.allocator.free(lit);

        if (in_suffix) {
            try suffix_edges.append(ctx.allocator, try ctx.allocator.dupe(u8, lit));
            try suffix_is_param.append(ctx.allocator, false);
            i += 1;
            continue;
        }
        try trail.append(ctx.allocator, node);
        node = try node.getOrCreateStaticChild(ctx.allocator, lit);
        i += 1;
    }

    let suffix_info: SuffixInfo? = null;
    if (in_suffix && suffix_edges.items.len > 0) {
        let t: usize = 0;
        while (t < trail.items.len) {
            trail.items[t].has_suffix = true;
            t += 1;
        }
        if (node.suffix == null) {
            node.suffix = try Node.create(ctx.allocator, "");
        }
        node = node.suffix.?;
        let j: usize = suffix_edges.items.len;
        while (j > 0) {
            j -= 1;
            if (suffix_is_param.items[j]) {
                if (node.param == null) {
                    node.param = try Node.create(ctx.allocator, "*");
                }
                node = node.param.?;
            } else {
                node = try node.getOrCreateStaticChild(ctx.allocator, suffix_edges.items[j]);
            }
        }
        suffix_info = SuffixInfo{
            .wildcard_index = wildcard_index,
            .length = suffix_edges.items.len,
        };
    }

    const has_params = params_map.items.len > 0;
    const data_copy = try ctx.allocator.dupe(u8, data);
    errdefer ctx.allocator.free(data_copy);
    const route_copy = try ctx.allocator.dupe(u8, route_id);
    errdefer ctx.allocator.free(route_copy);

    try node.appendMethodEntry(ctx.allocator, method, MethodData{
        .data = data_copy,
        .params_map = params_map,
        .route = route_copy,
        .suffix = suffix_info,
        .variant_token = variant_tok,
        .rank = total_rank,
    });

    if (!has_params) {
        const static_key = if (segments.len > 0)
            try buildEncodedStaticKey(ctx.allocator, segments)
        else
            try ctx.allocator.dupe(u8, "");
        defer ctx.allocator.free(static_key);
        try ctx.setStaticNode(static_key, node);
    }
}

fn buildEncodedStaticKey(allocator: std.mem.Allocator, segments: []const []u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < segments.len) {
        try out.append(allocator, '/');
        const unesc = try decodeEscapes(allocator, segments[i], "");
        defer allocator.free(unesc);
        const lit = try encodeLiteral(allocator, unesc);
        defer allocator.free(lit);
        try out.appendSlice(allocator, lit);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

fn hasName(names: []const []const u8, candidate: []const u8) -> bool {
    let i: usize = 0;
    while (i < names.len) {
        if (std.mem.eql(u8, names[i], candidate)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Check if a wildcard route entry can match zero segments (bare `**` or trailing `*`).
fn entryMatchesZero(entry: *const MethodData) -> bool {
    if (entry.params_map.items.len == 0) {
        return false;
    }
    const last = entry.params_map.items[entry.params_map.items.len - 1];
    return last.optional || (last.empty_or_plain && !last.join_slash);
}

/// Build `RouteParams` from matched `segments` and `entry.params_map`.
/// Mirrors `getMatchParams(segments, paramsMap, suffix, slash)` in upstream `rou3@1.0.0`.
fn buildMatchParams(
    allocator: std.mem.Allocator,
    segments: []const []const u8,
    entry: *const MethodData,
    trailing_slash: bool,
) -> !RouteParams {
    let params = RouteParams.init(allocator);
    errdefer params.deinit();

    const end: usize = if (entry.suffix != null)
        segments.len - entry.suffix.?.length
    else
        segments.len;

    let i: usize = 0;
    while (i < entry.params_map.items.len) {
        const pm = &entry.params_map.items[i];
        if (pm.index < 0) {
            const start: usize = @intCast(-(pm.index + 1));
            if (start >= end && (pm.optional || !trailing_slash)) {
                i += 1;
                continue;
            }
            const joined = try joinConstSegments(allocator, segments[start..end]);
            defer allocator.free(joined);
            try params.set(pm.name, joined, pm.join_slash);
            if (pm.optional && !pm.join_slash) {
                try params.set("_", joined, false);
            }
        } else {
            const raw_idx: usize = @intCast(pm.index);
            const seg_idx: usize = if (entry.suffix != null && raw_idx > entry.suffix.?.wildcard_index)
                raw_idx - entry.suffix.?.wildcard_index - 1 + end
            else
                raw_idx;
            if (seg_idx < segments.len) {
                const seg = segments[seg_idx];
                if (pm.matcher != null) {
                    * = pm.matcher.?.extractParams(seg, &params, pm.join_slash);
                } else {
                    try params.set(pm.name, seg, pm.join_slash);
                }
            }
        }
        i += 1;
    }
    return params;
}

fn joinConstSegments(allocator: std.mem.Allocator, segs: []const []const u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < segs.len) {
        if (i > 0) {
            try out.append(allocator, '/');
        }
        try out.appendSlice(allocator, segs[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

/// Test whether a `MethodData` entry's segment regexes all match `segments`.
fn entryMatchesRegexes(entry: *const MethodData, segments: []const []const u8) -> bool {
    const end: usize = if (entry.suffix != null)
        segments.len - entry.suffix.?.length
    else
        segments.len;
    let i: usize = 0;
    while (i < entry.params_map.items.len) {
        const pm = &entry.params_map.items[i];
        if (pm.matcher != null && pm.index >= 0) {
            const raw_idx: usize = @intCast(pm.index);
            const seg_idx: usize = if (entry.suffix != null && raw_idx > entry.suffix.?.wildcard_index)
                raw_idx - entry.suffix.?.wildcard_index - 1 + end
            else
                raw_idx;
            if (seg_idx >= segments.len || !pm.matcher.?.testSegment(segments[seg_idx])) {
                return false;
            }
        }
        i += 1;
    }
    return true;
}

/// Compute specificity weight of a `MethodData` entry at a node.
fn computeEntryWeight(entry: *const MethodData, segments: []const []const u8, optional_only: bool) -> f64 {
    if (optional_only && !entryMatchesZero(entry)) {
        return -1.0;
    }
    if (!entryMatchesRegexes(entry, segments)) {
        return -1.0;
    }
    let weight: f64 = entry.rank;
    if (entry.params_map.items.len > 0) {
        const last = entry.params_map.items[entry.params_map.items.len - 1];
        if (!last.optional) {
            if (last.index < 0 && last.empty_or_plain) {
                weight += 1.0;
            } else {
                weight += 2.0;
            }
        }
    }
    let i: usize = 0;
    while (i < entry.params_map.items.len) {
        if (entry.params_map.items[i].matcher != null) {
            weight += 2.0;
        }
        i += 1;
    }
    return weight;
}

/// Select the highest-weight matching `MethodData` at `node` for `method`.
fn selectMatcher(
    node: *const Node,
    method: []const u8,
    segments: []const []const u8,
    optional_only: bool,
) -> *const MethodData? {
    const own_opt = node.getMethodEntries(method);
    const any_opt = if (method.len > 0) node.getMethodEntries("") else null;
    if (own_opt == null && any_opt == null) {
        return null;
    }

    let best: *const MethodData? = null;
    let best_weight: f64 = -1.0;

    if (own_opt != null) {
        const list = own_opt.?;
        let i: usize = 0;
        while (i < list.len) {
            const w = computeEntryWeight(&list[i], segments, optional_only);
            if (w > best_weight) {
                best_weight = w;
                best = &list[i];
            }
            i += 1;
        }
    }
    if (any_opt != null) {
        const list = any_opt.?;
        let i: usize = 0;
        while (i < list.len) {
            const w = computeEntryWeight(&list[i], segments, optional_only);
            if (w > best_weight) {
                best_weight = w;
                best = &list[i];
            }
            i += 1;
        }
    }
    return best;
}

/// Traverse the radix tree from `node` to find the single most specific matching route.
fn lookupTree(
    node: *const Node,
    method: []const u8,
    segments: []const []const u8,
    index: usize,
) -> *const MethodData? {
    if (index == segments.len) {
        if (node.methods.items.len > 0) {
            const hit = selectMatcher(node, method, segments, false);
            if (hit != null) {
                return hit;
            }
        }
        if (node.wildcard != null && node.wildcard.?.methods.items.len > 0) {
            return selectMatcher(node.wildcard.?, method, segments, true);
        }
        return null;
    }

    const seg = segments[index];
    const static_child = node.getStaticChild(seg);
    if (static_child != null) {
        const hit = lookupTree(static_child.?, method, segments, index + 1);
        if (hit != null) {
            return hit;
        }
    }
    if (node.param != null) {
        const hit = lookupTree(node.param.?, method, segments, index + 1);
        if (hit != null) {
            return hit;
        }
    }
    if (node.wildcard != null && node.wildcard.?.methods.items.len > 0) {
        return selectMatcher(node.wildcard.?, method, segments, false);
    }
    return null;
}

/// Collect matching suffix-trie entries from `node` walking backward from `pos` to `start`.
fn collectSuffixMatches(
    allocator: std.mem.Allocator,
    node: *const Node,
    method: []const u8,
    segments: []const []const u8,
    start: usize,
    pos: i64,
    out: *std.ArrayListUnmanaged(*const MethodData),
) -> !void {
    const any_opt = if (method.len > 0) node.getMethodEntries("") else null;
    const own_opt = node.getMethodEntries(method);
    const end_pos: usize = @intCast(pos + 1);

    if (any_opt != null) {
        const list = any_opt.?;
        let i: usize = 0;
        while (i < list.len) {
            if (suffixEntryMatches(&list[i], segments, start, end_pos)) {
                try out.append(allocator, &list[i]);
            }
            i += 1;
        }
    }
    if (own_opt != null) {
        const list = own_opt.?;
        let i: usize = 0;
        while (i < list.len) {
            if (suffixEntryMatches(&list[i], segments, start, end_pos)) {
                try out.append(allocator, &list[i]);
            }
            i += 1;
        }
    }

    if (pos >= @as(i64, @intCast(start))) {
        const upos: usize = @intCast(pos);
        if (node.param != null) {
            try collectSuffixMatches(allocator, node.param.?, method, segments, start, pos - 1, out);
        }
        const static_child = node.getStaticChild(segments[upos]);
        if (static_child != null) {
            try collectSuffixMatches(allocator, static_child.?, method, segments, start, pos - 1, out);
        }
    }
}

fn suffixEntryMatches(entry: *const MethodData, segments: []const []const u8, start: usize, end_pos: usize) -> bool {
    let i: usize = 0;
    while (i < entry.params_map.items.len) {
        const pm = &entry.params_map.items[i];
        if (pm.index < 0 && !pm.optional) {
            if (end_pos <= start) {
                return false;
            }
        }
        i += 1;
    }
    return entryMatchesRegexes(entry, segments);
}

/// Recursively collect all matching `MethodData` pointers in least-to-most specific order.
fn collectAllMatches(
    allocator: std.mem.Allocator,
    node: *const Node,
    method: []const u8,
    segments: []const []const u8,
    index: usize,
    out: *std.ArrayListUnmanaged(*const MethodData),
) -> !void {
    if (node.wildcard != null) {
        const wc = node.wildcard.?;
        try appendNodeMethodMatches(allocator, wc, method, segments, index == segments.len, out);
        if (wc.suffix != null && segments.len > 0) {
            try collectSuffixMatches(
                allocator,
                wc.suffix.?,
                method,
                segments,
                index,
                @as(i64, @intCast(segments.len)) - 1,
                out,
            );
        }
    }

    if (node.param != null && index < segments.len) {
        const before_len = out.items.len;
        try collectAllMatches(allocator, node.param.?, method, segments, index + 1, out);
        if (node.param.?.has_regex_param) {
            let r: usize = out.items.len;
            while (r > before_len) {
                r -= 1;
                const m_opt = out.items[r].matcherForIndex(index);
                if (m_opt != null && !m_opt.?.testSegment(segments[index])) {
                    * = out.orderedRemove(r);
                }
            }
        }
    }

    if (index < segments.len) {
        const static_child = node.getStaticChild(segments[index]);
        if (static_child != null) {
            try collectAllMatches(allocator, static_child.?, method, segments, index + 1, out);
        }
    }

    if (index == segments.len && node.methods.items.len > 0) {
        try appendNodeMethodMatches(allocator, node, method, segments, false, out);
    }
}

fn appendNodeMethodMatches(
    allocator: std.mem.Allocator,
    node: *const Node,
    method: []const u8,
    segments: []const []const u8,
    optional_only: bool,
    out: *std.ArrayListUnmanaged(*const MethodData),
) -> !void {
    const any_opt = if (method.len > 0) node.getMethodEntries("") else null;
    const own_opt = node.getMethodEntries(method);

    if (any_opt != null) {
        const list = any_opt.?;
        let i: usize = 0;
        while (i < list.len) {
            if (computeEntryWeight(&list[i], segments, optional_only) >= 0.0) {
                try out.append(allocator, &list[i]);
            }
            i += 1;
        }
    }
    if (own_opt != null) {
        const list = own_opt.?;
        let i: usize = 0;
        while (i < list.len) {
            if (computeEntryWeight(&list[i], segments, optional_only) >= 0.0) {
                try out.append(allocator, &list[i]);
            }
            i += 1;
        }
    }
}

/// Find the most specific route matching `(method, path)`.
/// Mirrors `findRoute<T>(ctx, method, path, opts)` in npm `rou3@1.0.0`.
pub fn findRoute(
    ctx: *const RouterContext,
    method: []const u8,
    path: []const u8,
    opts: FindOptions,
) -> !MatchedRoute? {
    let norm_buf: ([]u8)? = null;
    defer {
        if (norm_buf != null) {
            ctx.allocator.free(norm_buf.?);
        }
    }
    let work_path = path;
    if (opts.normalize) {
        norm_buf = try normalizePath(ctx.allocator, path);
        work_path = norm_buf.?;
    }

    const trailing_slash = work_path.len > 0 && work_path[work_path.len - 1] == '/';
    if (trailing_slash) {
        work_path = work_path[0 .. work_path.len - 1];
    }

    // Fast path: static map O(1) lookup
    const static_node = ctx.getStaticNode(work_path);
    if (static_node != null && static_node.?.methods.items.len > 0) {
        const own_opt = static_node.?.getMethodEntries(method);
        if (own_opt != null && own_opt.?.len > 0) {
            return MatchedRoute{
                .data = own_opt.?[0].data,
                .params = null,
            };
        }
        if (method.len > 0) {
            const any_opt = static_node.?.getMethodEntries("");
            if (any_opt != null && any_opt.?.len > 0) {
                return MatchedRoute{
                    .data = any_opt.?[0].data,
                    .params = null,
                };
            }
        }
    }

    const segments = try splitPath(ctx.allocator, work_path);
    defer ctx.allocator.free(segments);

    let hit: *const MethodData? = null;
    if (ctx.root.has_suffix) {
        let all: std.ArrayListUnmanaged(*const MethodData) = .{};
        defer all.deinit(ctx.allocator);
        try collectAllMatches(ctx.allocator, ctx.root, method, segments, 0, &all);
        if (all.items.len > 0) {
            hit = all.items[all.items.len - 1];
        }
    } else {
        hit = lookupTree(ctx.root, method, segments, 0);
    }

    if (hit == null) {
        return null;
    }
    const entry = hit.?;
    if (!opts.params || entry.params_map.items.len == 0) {
        return MatchedRoute{
            .data = entry.data,
            .params = null,
        };
    }
    const params = try buildMatchParams(ctx.allocator, segments, entry, trailing_slash);
    return MatchedRoute{
        .data = entry.data,
        .params = params,
    };
}

/// Find every route matching `(method, path)`, ordered from least to most specific.
/// Deduplicates variants originating from the same optional `addRoute` call.
/// Mirrors `findAllRoutes<T>(ctx, method, path, opts)` in npm `rou3@1.0.0`.
pub fn findAllRoutes(
    ctx: *const RouterContext,
    method: []const u8,
    path: []const u8,
    opts: FindOptions,
) -> ![]MatchedRoute {
    let norm_buf: ([]u8)? = null;
    defer {
        if (norm_buf != null) {
            ctx.allocator.free(norm_buf.?);
        }
    }
    let work_path = path;
    if (opts.normalize) {
        norm_buf = try normalizePath(ctx.allocator, path);
        work_path = norm_buf.?;
    }

    const trailing_slash = work_path.len > 0 && work_path[work_path.len - 1] == '/';
    if (trailing_slash) {
        work_path = work_path[0 .. work_path.len - 1];
    }

    const segments = try splitPath(ctx.allocator, work_path);
    defer ctx.allocator.free(segments);

    let raw_matches: std.ArrayListUnmanaged(*const MethodData) = .{};
    defer raw_matches.deinit(ctx.allocator);
    try collectAllMatches(ctx.allocator, ctx.root, method, segments, 0, &raw_matches);

    // Deduplicate variants (keeping the most specific variant per token)
    let seen_tokens: std.ArrayListUnmanaged(u64) = .{};
    defer seen_tokens.deinit(ctx.allocator);
    let idx: usize = raw_matches.items.len;
    while (idx > 0) {
        idx -= 1;
        const tok = raw_matches.items[idx].variant_token;
        if (tok != 0) {
            if (containsU64(seen_tokens.items, tok)) {
                * = raw_matches.orderedRemove(idx);
            } else {
                try seen_tokens.append(ctx.allocator, tok);
            }
        }
    }

    let results: std.ArrayListUnmanaged(MatchedRoute) = .{};
    errdefer {
        let k: usize = 0;
        while (k < results.items.len) {
            results.items[k].deinit();
            k += 1;
        }
        results.deinit(ctx.allocator);
    }

    let i: usize = 0;
    while (i < raw_matches.items.len) {
        const entry = raw_matches.items[i];
        if (opts.params && entry.params_map.items.len > 0) {
            const p = try buildMatchParams(ctx.allocator, segments, entry, trailing_slash);
            try results.append(ctx.allocator, MatchedRoute{
                .data = entry.data,
                .params = p,
            });
        } else {
            try results.append(ctx.allocator, MatchedRoute{
                .data = entry.data,
                .params = null,
            });
        }
        i += 1;
    }

    return try results.toOwnedSlice(ctx.allocator);
}

fn containsU64(haystack: []const u64, needle: u64) -> bool {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Remove the route previously added by `addRoute(ctx, method, path)`.
/// Removes every variant of an optional pattern and prunes empty tree nodes.
/// Mirrors `removeRoute<T>(ctx, method, path)` in npm `rou3@1.0.0`.
pub fn removeRoute(ctx: *RouterContext, method: []const u8, path: []const u8) -> !void {
    const upper_method = try toUpperAscii(ctx.allocator, method);
    defer ctx.allocator.free(upper_method);

    const abs = try absolutePattern(ctx.allocator, path);
    defer ctx.allocator.free(abs);

    const resolved = try dotSegments(ctx.allocator, abs);
    defer ctx.allocator.free(resolved);

    const rewritten = try rewriteStarGroups(ctx.allocator, resolved);
    defer ctx.allocator.free(rewritten);

    try removeExpanded(ctx, upper_method, rewritten, resolved);
}

fn removeExpanded(
    ctx: *RouterContext,
    method: []const u8,
    path: []const u8,
    route_id: []const u8,
) -> !void {
    const group_exp = try expandFirstGroup(ctx.allocator, path);
    if (group_exp != null) {
        const list = group_exp.?;
        defer freeStringSlice(ctx.allocator, list);
        let i: usize = 0;
        while (i < list.len) {
            try removeExpanded(ctx, method, list[i], route_id);
            i += 1;
        }
        return;
    }

    if (path.len == 0 || path[0] != '/') {
        return;
    }

    const escaped = try encodeEscapes(ctx.allocator, path);
    defer ctx.allocator.free(escaped);

    const segments = try splitRouteOwned(ctx.allocator, escaped);
    defer freeStringSlice(ctx.allocator, segments);

    const mod_exp = try expandSegmentModifiers(ctx.allocator, segments);
    if (mod_exp != null) {
        const list = mod_exp.?;
        defer freeStringSlice(ctx.allocator, list);
        let i: usize = 0;
        while (i < list.len) {
            try removeExpanded(ctx, method, list[i], route_id);
            i += 1;
        }
        return;
    }

    try removeAtNode(ctx, ctx.root, method, segments, 0, route_id, "", true);
}

fn removeAtNode(
    ctx: *RouterContext,
    node: *Node,
    method: []const u8,
    segments: []const []u8,
    index: usize,
    route_id: []const u8,
    static_key: []const u8,
    is_static: bool,
) -> !void {
    if (index == segments.len) {
        let b_idx: usize = 0;
        while (b_idx < node.methods.items.len) {
            if (std.mem.eql(u8, node.methods.items[b_idx].method, method)) {
                let entries = &node.methods.items[b_idx].entries;
                let e: usize = entries.items.len;
                while (e > 0) {
                    e -= 1;
                    if (std.mem.eql(u8, entries.items[e].route, route_id)) {
                        entries.items[e].deinit(ctx.allocator);
                        * = entries.orderedRemove(e);
                    }
                }
                if (entries.items.len == 0) {
                    ctx.allocator.free(node.methods.items[b_idx].method);
                    entries.deinit(ctx.allocator);
                    * = node.methods.orderedRemove(b_idx);
                    if (node.methods.items.len == 0 && is_static) {
                        ctx.removeStaticNode(static_key);
                    }
                }
                return;
            }
            b_idx += 1;
        }
        return;
    }

    const seg = segments[index];
    const kind = classifySegment(seg);

    if (kind == SegmentKind.wildcard_seg) {
        if (node.wildcard != null) {
            const wc = node.wildcard.?;
            if (index + 1 == segments.len) {
                try removeAtNode(ctx, wc, method, segments, index + 1, route_id, static_key, false);
            } else if (wc.suffix != null) {
                try removeAtSuffix(ctx, wc.suffix.?, method, segments, segments.len - 1, index, route_id);
                if (wc.suffix.?.isEmpty()) {
                    wc.suffix.?.destroyRecursive(ctx.allocator);
                    wc.suffix = null;
                }
            }
            if (wc.isEmpty()) {
                wc.destroyRecursive(ctx.allocator);
                node.wildcard = null;
            }
        }
        return;
    }

    if (kind == SegmentKind.param_seg) {
        if (node.param != null) {
            const pnode = node.param.?;
            try removeAtNode(ctx, pnode, method, segments, index + 1, route_id, static_key, false);
            if (pnode.isEmpty()) {
                pnode.destroyRecursive(ctx.allocator);
                node.param = null;
            }
        }
        return;
    }

    const unesc = try decodeEscapes(ctx.allocator, seg, "");
    defer ctx.allocator.free(unesc);
    const lit = try encodeLiteral(ctx.allocator, unesc);
    defer ctx.allocator.free(lit);

    const child = node.getStaticChild(lit);
    if (child != null) {
        const next_key = try std.fmt.allocPrint(ctx.allocator, "{s}/{s}", .{ static_key, lit });
        defer ctx.allocator.free(next_key);
        try removeAtNode(ctx, child.?, method, segments, index + 1, route_id, next_key, is_static);
        if (child.?.isEmpty()) {
            node.removeStaticChild(ctx.allocator, lit);
        }
    }
}

fn removeAtSuffix(
    ctx: *RouterContext,
    node: *Node,
    method: []const u8,
    segments: []const []u8,
    index: usize,
    stop: usize,
    route_id: []const u8,
) -> !void {
    if (index == stop) {
        try removeAtNode(ctx, node, method, segments, segments.len, route_id, "", false);
        return;
    }
    const seg = segments[index];
    const kind = classifySegment(seg);
    if (kind == SegmentKind.param_seg) {
        if (node.param != null) {
            const pnode = node.param.?;
            try removeAtSuffix(ctx, pnode, method, segments, index - 1, stop, route_id);
            if (pnode.isEmpty()) {
                pnode.destroyRecursive(ctx.allocator);
                node.param = null;
            }
        }
        return;
    }
    if (kind == SegmentKind.static_seg) {
        const unesc = try decodeEscapes(ctx.allocator, seg, "");
        defer ctx.allocator.free(unesc);
        const lit = try encodeLiteral(ctx.allocator, unesc);
        defer ctx.allocator.free(lit);
        const child = node.getStaticChild(lit);
        if (child != null) {
            try removeAtSuffix(ctx, child.?, method, segments, index - 1, stop, route_id);
            if (child.?.isEmpty()) {
                node.removeStaticChild(ctx.allocator, lit);
            }
        }
    }
}

// ============================================================================
// Route Node Keys & Shape Analysis (routesOverlap / compareRoutes / findOverlappingRoutes)
// ============================================================================

/// Kind of matcher at a single position in a compiled `RouteShape`.
pub enum ShapeAtomKind {
    static_lit,
    any_non_empty,
    any_segment,
    constrained,
}

/// One segment matcher inside a `RouteShape`.
pub struct ShapeAtom {
    pub kind: ShapeAtomKind,
    /// Literal text (for `static_lit`) or normalized constraint source (for `constrained`).
    pub text: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.text);
    }

    pub fn clone(allocator: std.mem.Allocator) -> !ShapeAtom {
        return ShapeAtom{
            .kind = _.kind,
            .text = try allocator.dupe(u8, _.text),
        };
    }
}

/// Canonical shape of a single expanded route variant:
/// `prefix` segments + optional `wildcard` (min 0 or 1 segments) + `suffix` segments.
pub struct RouteShape {
    pub prefix: std.ArrayListUnmanaged(ShapeAtom),
    pub has_wildcard: bool = false,
    /// Minimum number of segments matched by the wildcard (`0` for `**`/`*`, `1` for `**:name`).
    pub wildcard_min: usize = 0,
    /// Whether the wildcard allows empty segments (`**` / `*` = true, `**:name` = false).
    pub wildcard_allows_empty: bool = true,
    pub suffix: std.ArrayListUnmanaged(ShapeAtom),

    pub static fn init() -> RouteShape {
        return RouteShape{
            .prefix = .{},
            .has_wildcard = false,
            .wildcard_min = 0,
            .wildcard_allows_empty = true,
            .suffix = .{},
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.prefix.items.len) {
            _.prefix.items[i].deinit(allocator);
            i += 1;
        }
        _.prefix.deinit(allocator);
        let j: usize = 0;
        while (j < _.suffix.items.len) {
            _.suffix.items[j].deinit(allocator);
            j += 1;
        }
        _.suffix.deinit(allocator);
    }

    /// Minimum number of path segments this shape can match.
    pub fn minLength() -> usize {
        if (!_.has_wildcard) {
            return _.prefix.items.len;
        }
        return _.prefix.items.len + _.wildcard_min + _.suffix.items.len;
    }

    /// Maximum number of path segments this shape can match (`null` = unbounded).
    pub fn maxLength() -> usize? {
        if (!_.has_wildcard) {
            return _.prefix.items.len;
        }
        return null;
    }

    /// Return the `ShapeAtom` matching position `pos` in a path of total length `total_len`.
    pub fn atomAt(total_len: usize, pos: usize) -> ShapeAtom? {
        if (!_.has_wildcard) {
            if (pos < _.prefix.items.len) {
                return _.prefix.items[pos];
            }
            return null;
        }
        if (pos < _.prefix.items.len) {
            return _.prefix.items[pos];
        }
        if (total_len >= _.suffix.items.len && pos >= total_len - _.suffix.items.len) {
            const s_idx = pos - (total_len - _.suffix.items.len);
            return _.suffix.items[s_idx];
        }
        // Inside wildcard span
        const empty_text: std.ArrayListUnmanaged(u8) = .{};
        return ShapeAtom{
            .kind = if (_.wildcard_allows_empty) ShapeAtomKind.any_segment else ShapeAtomKind.any_non_empty,
            .text = empty_text.items,
        };
    }
}

fn freeRouteShapes(allocator: std.mem.Allocator, shapes: []RouteShape) {
    let i: usize = 0;
    while (i < shapes.len) {
        shapes[i].deinit(allocator);
        i += 1;
    }
    allocator.free(shapes);
}

/// Convert a route pattern into its list of canonical `RouteShape`s by building
/// a temporary single-route router and traversing its tree.
/// Mirrors `routeToShapes(pattern)` in upstream `rou3@1.0.0`.
fn routeToShapes(allocator: std.mem.Allocator, pattern: []const u8) -> ![]RouteShape {
    let tmp = try createRouter(allocator);
    defer tmp.deinit();
    try addRoute(&tmp, "", pattern, "1");

    let shapes: std.ArrayListUnmanaged(RouteShape) = .{};
    errdefer {
        let k: usize = 0;
        while (k < shapes.items.len) {
            shapes.items[k].deinit(allocator);
            k += 1;
        }
        shapes.deinit(allocator);
    }

    let edges: std.ArrayListUnmanaged(ShapeAtom) = .{};
    defer {
        let k: usize = 0;
        while (k < edges.items.len) {
            edges.items[k].deinit(allocator);
            k += 1;
        }
        edges.deinit(allocator);
    }

    try collectShapesFromNode(allocator, tmp.root, &edges, &shapes);
    return try shapes.toOwnedSlice(allocator);
}

fn collectShapesFromNode(
    allocator: std.mem.Allocator,
    node: *const Node,
    edges: *std.ArrayListUnmanaged(ShapeAtom),
    out: *std.ArrayListUnmanaged(RouteShape),
) -> !void {
    const entries_opt = node.getMethodEntries("");
    if (entries_opt != null) {
        const list = entries_opt.?;
        let i: usize = 0;
        while (i < list.len) {
            try out.append(allocator, try computeShapeForEntry(allocator, edges.items, &list[i], false, null));
            i += 1;
        }
    }

    let s: usize = 0;
    while (s < node.static_children.items.len) {
        const child = node.static_children.items[s];
        try edges.append(allocator, ShapeAtom{
            .kind = ShapeAtomKind.static_lit,
            .text = try allocator.dupe(u8, child.key),
        });
        try collectShapesFromNode(allocator, child.node, edges, out);
        let popped = edges.pop().?;
        popped.deinit(allocator);
        s += 1;
    }

    if (node.param != null) {
        try edges.append(allocator, ShapeAtom{
            .kind = ShapeAtomKind.any_non_empty,
            .text = try allocator.dupe(u8, ""),
        });
        try collectShapesFromNode(allocator, node.param.?, edges, out);
        let popped = edges.pop().?;
        popped.deinit(allocator);
    }

    if (node.wildcard != null) {
        const wc = node.wildcard.?;
        const wc_entries = wc.getMethodEntries("");
        if (wc_entries != null) {
            const list = wc_entries.?;
            let i: usize = 0;
            while (i < list.len) {
                try out.append(allocator, try computeShapeForEntry(allocator, edges.items, &list[i], true, null));
                i += 1;
            }
        }
        if (wc.suffix != null) {
            let suf_edges: std.ArrayListUnmanaged(ShapeAtom) = .{};
            defer {
                let k: usize = 0;
                while (k < suf_edges.items.len) {
                    suf_edges.items[k].deinit(allocator);
                    k += 1;
                }
                suf_edges.deinit(allocator);
            }
            try collectSuffixShapes(allocator, wc.suffix.?, edges.items, &suf_edges, out);
        }
    }
}

fn collectSuffixShapes(
    allocator: std.mem.Allocator,
    node: *const Node,
    prefix_edges: []const ShapeAtom,
    suf_edges: *std.ArrayListUnmanaged(ShapeAtom),
    out: *std.ArrayListUnmanaged(RouteShape),
) -> !void {
    const entries_opt = node.getMethodEntries("");
    if (entries_opt != null) {
        const list = entries_opt.?;
        let i: usize = 0;
        while (i < list.len) {
            try out.append(allocator, try computeShapeForEntry(allocator, prefix_edges, &list[i], true, suf_edges.items));
            i += 1;
        }
    }

    let s: usize = 0;
    while (s < node.static_children.items.len) {
        const child = node.static_children.items[s];
        try suf_edges.append(allocator, ShapeAtom{
            .kind = ShapeAtomKind.static_lit,
            .text = try allocator.dupe(u8, child.key),
        });
        try collectSuffixShapes(allocator, child.node, prefix_edges, suf_edges, out);
        let popped = suf_edges.pop().?;
        popped.deinit(allocator);
        s += 1;
    }

    if (node.param != null) {
        try suf_edges.append(allocator, ShapeAtom{
            .kind = ShapeAtomKind.any_non_empty,
            .text = try allocator.dupe(u8, ""),
        });
        try collectSuffixShapes(allocator, node.param.?, prefix_edges, suf_edges, out);
        let popped = suf_edges.pop().?;
        popped.deinit(allocator);
    }
}

fn computeShapeForEntry(
    allocator: std.mem.Allocator,
    prefix_edges: []const ShapeAtom,
    entry: *const MethodData,
    has_wc: bool,
    rev_suffix_edges: ([]const ShapeAtom)?,
) -> !RouteShape {
    let shape = RouteShape.init();
    errdefer shape.deinit(allocator);

    let i: usize = 0;
    while (i < prefix_edges.len) {
        let atom = try prefix_edges[i].clone(allocator);
        const m_opt = entry.matcherForIndex(i);
        if (m_opt != null && !m_opt.?.is_plain) {
            allocator.free(atom.text);
            atom.kind = ShapeAtomKind.constrained;
            atom.text = try allocator.dupe(u8, m_opt.?.source);
        }
        try shape.prefix.append(allocator, atom);
        i += 1;
    }

    if (has_wc) {
        shape.has_wildcard = true;
        let is_opt = false;
        let allows_empty = true;
        let p: usize = 0;
        while (p < entry.params_map.items.len) {
            if (entry.params_map.items[p].index < 0) {
                is_opt = entry.params_map.items[p].optional || entry.params_map.items[p].empty_or_plain;
                allows_empty = entry.params_map.items[p].optional || entry.params_map.items[p].empty_or_plain;
                break;
            }
            p += 1;
        }
        shape.wildcard_min = if (is_opt) 0 else 1;
        shape.wildcard_allows_empty = allows_empty;
    }

    if (rev_suffix_edges != null) {
        const rev = rev_suffix_edges.?;
        let j: usize = rev.len;
        while (j > 0) {
            j -= 1;
            try shape.suffix.append(allocator, try rev[j].clone(allocator));
        }
    }

    return shape;
}

/// Check if two segment atoms can match at least one common segment string.
fn atomsCanOverlap(a: ShapeAtom, b: ShapeAtom) -> bool {
    if (a.kind == ShapeAtomKind.static_lit && b.kind == ShapeAtomKind.static_lit) {
        return std.mem.eql(u8, a.text, b.text);
    }
    if (a.kind == ShapeAtomKind.static_lit && b.kind == ShapeAtomKind.any_non_empty) {
        return a.text.len > 0;
    }
    if (b.kind == ShapeAtomKind.static_lit && a.kind == ShapeAtomKind.any_non_empty) {
        return b.text.len > 0;
    }
    // Any constrained/wildcard pair conservatively overlaps (exact for false)
    return true;
}

/// Check if segment atom `sup` subsumes (matches every segment matched by) `sub`.
fn atomSubsumes(sup: ShapeAtom, sub: ShapeAtom) -> bool {
    if (sup.kind == ShapeAtomKind.any_segment) {
        return true;
    }
    if (sup.kind == ShapeAtomKind.any_non_empty) {
        if (sub.kind == ShapeAtomKind.any_segment) {
            return false;
        }
        if (sub.kind == ShapeAtomKind.static_lit) {
            return sub.text.len > 0;
        }
        return true;
    }
    if (sup.kind == ShapeAtomKind.static_lit && sub.kind == ShapeAtomKind.static_lit) {
        return std.mem.eql(u8, sup.text, sub.text);
    }
    if (sup.kind == ShapeAtomKind.constrained && sub.kind == ShapeAtomKind.constrained) {
        return std.mem.eql(u8, sup.text, sub.text);
    }
    return false;
}

/// Check if two `RouteShape`s share at least one matching path.
fn shapesOverlap(a: *const RouteShape, b: *const RouteShape) -> bool {
    const min_len = @max(a.minLength(), b.minLength());
    const max_a = a.maxLength();
    const max_b = b.maxLength();

    let max_len: usize = 0;
    if (max_a != null && max_b != null) {
        max_len = @min(max_a.?, max_b.?);
    } else if (max_a != null) {
        max_len = max_a.?;
    } else if (max_b != null) {
        max_len = max_b.?;
    } else {
        // Both unbounded: checking up to sum of fixed parts + 2 suffices
        max_len = min_len + a.prefix.items.len + a.suffix.items.len + b.prefix.items.len + b.suffix.items.len + 2;
    }

    if (min_len > max_len) {
        return false;
    }

    let n: usize = min_len;
    while (n <= max_len) {
        let all_ok = true;
        let i: usize = 0;
        while (i < n) {
            const aa = a.atomAt(n, i);
            const bb = b.atomAt(n, i);
            if (aa == null || bb == null || !atomsCanOverlap(aa.?, bb.?)) {
                all_ok = false;
                break;
            }
            i += 1;
        }
        if (all_ok) {
            return true;
        }
        n += 1;
    }
    return false;
}

/// Check if shape `sup` subsumes shape `sub` (matches every path `sub` matches).
fn shapeSubsumes(sup: *const RouteShape, sub: *const RouteShape) -> bool {
    const sub_min = sub.minLength();
    const sup_min = sup.minLength();
    if (sup_min > sub_min) {
        return false;
    }
    const sub_max = sub.maxLength();
    const sup_max = sup.maxLength();
    if (sup_max != null) {
        if (sub_max == null || sub_max.? > sup_max.?) {
            return false;
        }
    }

    const check_max: usize = if (sub_max != null)
        sub_max.?
    else
        sub_min + sup.prefix.items.len + sup.suffix.items.len + sub.prefix.items.len + sub.suffix.items.len + 2;

    let n: usize = sub_min;
    while (n <= check_max) {
        let i: usize = 0;
        while (i < n) {
            const sa = sup.atomAt(n, i);
            const sb = sub.atomAt(n, i);
            if (sa == null || sb == null || !atomSubsumes(sa.?, sb.?)) {
                return false;
            }
            i += 1;
        }
        n += 1;
    }
    return true;
}

fn anyShapeOverlap(a_list: []const RouteShape, b_list: []const RouteShape) -> bool {
    let i: usize = 0;
    while (i < a_list.len) {
        let j: usize = 0;
        while (j < b_list.len) {
            if (shapesOverlap(&a_list[i], &b_list[j])) {
                return true;
            }
            j += 1;
        }
        i += 1;
    }
    return false;
}

fn shapeListCovers(sup_list: []const RouteShape, sub_list: []const RouteShape) -> bool {
    let j: usize = 0;
    while (j < sub_list.len) {
        let covered = false;
        let i: usize = 0;
        while (i < sup_list.len) {
            if (shapeSubsumes(&sup_list[i], &sub_list[j])) {
                covered = true;
                break;
            }
            i += 1;
        }
        if (!covered) {
            return false;
        }
        j += 1;
    }
    return true;
}

/// Return `true` if at least one path matches both `pattern_a` and `pattern_b`.
/// Mirrors `routesOverlap(patternA, patternB)` in npm `rou3@1.0.0`.
pub fn routesOverlap(allocator: std.mem.Allocator, pattern_a: []const u8, pattern_b: []const u8) -> !bool {
    const a = try routeToShapes(allocator, pattern_a);
    defer freeRouteShapes(allocator, a);
    const b = try routeToShapes(allocator, pattern_b);
    defer freeRouteShapes(allocator, b);
    return anyShapeOverlap(a, b);
}

/// Compare the sets of paths matched by `pattern_a` and `pattern_b`.
/// Returns `"disjoint"`, `"equal"`, `"superset"`, `"subset"`, or `"partial"`.
/// Mirrors `compareRoutes(patternA, patternB)` in npm `rou3@1.0.0`.
pub fn compareRoutes(allocator: std.mem.Allocator, pattern_a: []const u8, pattern_b: []const u8) -> !RouteComparison {
    const a = try routeToShapes(allocator, pattern_a);
    defer freeRouteShapes(allocator, a);
    const b = try routeToShapes(allocator, pattern_b);
    defer freeRouteShapes(allocator, b);

    if (!anyShapeOverlap(a, b)) {
        return RouteComparison.disjoint;
    }
    const a_covers_b = shapeListCovers(a, b);
    const b_covers_a = shapeListCovers(b, a);
    if (a_covers_b && b_covers_a) {
        return RouteComparison.equal;
    }
    if (a_covers_b) {
        return RouteComparison.superset;
    }
    if (b_covers_a) {
        return RouteComparison.subset;
    }
    return RouteComparison.partial;
}

/// Find every registered route in `ctx` whose match-set overlaps with `pattern`.
/// Mirrors `findOverlappingRoutes<T>(ctx, method, pattern)` in npm `rou3@1.0.0`.
pub fn findOverlappingRoutes(
    ctx: *const RouterContext,
    method: []const u8,
    pattern: []const u8,
) -> ![]MatchedRoute {
    const upper_method = try toUpperAscii(ctx.allocator, method);
    defer ctx.allocator.free(upper_method);

    const query_shapes = try routeToShapes(ctx.allocator, pattern);
    defer freeRouteShapes(ctx.allocator, query_shapes);

    let out: std.ArrayListUnmanaged(MatchedRoute) = .{};
    errdefer out.deinit(ctx.allocator);

    let seen_tokens: std.ArrayListUnmanaged(u64) = .{};
    defer seen_tokens.deinit(ctx.allocator);

    let edges: std.ArrayListUnmanaged(ShapeAtom) = .{};
    defer {
        let k: usize = 0;
        while (k < edges.items.len) {
            edges.items[k].deinit(ctx.allocator);
            k += 1;
        }
        edges.deinit(ctx.allocator);
    }

    try collectOverlappingNode(ctx.allocator, ctx.root, upper_method, query_shapes, &edges, &seen_tokens, &out);
    return try out.toOwnedSlice(ctx.allocator);
}

fn collectOverlappingNode(
    allocator: std.mem.Allocator,
    node: *const Node,
    method: []const u8,
    query_shapes: []const RouteShape,
    edges: *std.ArrayListUnmanaged(ShapeAtom),
    seen_tokens: *std.ArrayListUnmanaged(u64),
    out: *std.ArrayListUnmanaged(MatchedRoute),
) -> !void {
    if (node.wildcard != null) {
        const wc = node.wildcard.?;
        try collectOverlappingEntries(allocator, wc, method, query_shapes, edges.items, true, null, seen_tokens, out);
        if (wc.suffix != null) {
            let suf_edges: std.ArrayListUnmanaged(ShapeAtom) = .{};
            defer {
                let k: usize = 0;
                while (k < suf_edges.items.len) {
                    suf_edges.items[k].deinit(allocator);
                    k += 1;
                }
                suf_edges.deinit(allocator);
            }
            try collectOverlappingSuffix(allocator, wc.suffix.?, method, query_shapes, edges.items, &suf_edges, seen_tokens, out);
        }
    }

    if (node.param != null) {
        try edges.append(allocator, ShapeAtom{
            .kind = ShapeAtomKind.any_non_empty,
            .text = try allocator.dupe(u8, ""),
        });
        try collectOverlappingNode(allocator, node.param.?, method, query_shapes, edges, seen_tokens, out);
        let popped = edges.pop().?;
        popped.deinit(allocator);
    }

    let s: usize = 0;
    while (s < node.static_children.items.len) {
        const child = node.static_children.items[s];
        try edges.append(allocator, ShapeAtom{
            .kind = ShapeAtomKind.static_lit,
            .text = try allocator.dupe(u8, child.key),
        });
        try collectOverlappingNode(allocator, child.node, method, query_shapes, edges, seen_tokens, out);
        let popped = edges.pop().?;
        popped.deinit(allocator);
        s += 1;
    }

    try collectOverlappingEntries(allocator, node, method, query_shapes, edges.items, false, null, seen_tokens, out);
}

fn collectOverlappingSuffix(
    allocator: std.mem.Allocator,
    node: *const Node,
    method: []const u8,
    query_shapes: []const RouteShape,
    prefix_edges: []const ShapeAtom,
    suf_edges: *std.ArrayListUnmanaged(ShapeAtom),
    seen_tokens: *std.ArrayListUnmanaged(u64),
    out: *std.ArrayListUnmanaged(MatchedRoute),
) -> !void {
    try collectOverlappingEntries(allocator, node, method, query_shapes, prefix_edges, true, suf_edges.items, seen_tokens, out);

    if (node.param != null) {
        try suf_edges.append(allocator, ShapeAtom{
            .kind = ShapeAtomKind.any_non_empty,
            .text = try allocator.dupe(u8, ""),
        });
        try collectOverlappingSuffix(allocator, node.param.?, method, query_shapes, prefix_edges, suf_edges, seen_tokens, out);
        let popped = suf_edges.pop().?;
        popped.deinit(allocator);
    }

    let s: usize = 0;
    while (s < node.static_children.items.len) {
        const child = node.static_children.items[s];
        try suf_edges.append(allocator, ShapeAtom{
            .kind = ShapeAtomKind.static_lit,
            .text = try allocator.dupe(u8, child.key),
        });
        try collectOverlappingSuffix(allocator, child.node, method, query_shapes, prefix_edges, suf_edges, seen_tokens, out);
        let popped = suf_edges.pop().?;
        popped.deinit(allocator);
        s += 1;
    }
}

fn collectOverlappingEntries(
    allocator: std.mem.Allocator,
    node: *const Node,
    method: []const u8,
    query_shapes: []const RouteShape,
    prefix_edges: []const ShapeAtom,
    has_wc: bool,
    rev_suffix_edges: ([]const ShapeAtom)?,
    seen_tokens: *std.ArrayListUnmanaged(u64),
    out: *std.ArrayListUnmanaged(MatchedRoute),
) -> !void {
    const any_opt = if (method.len > 0) node.getMethodEntries("") else null;
    const own_opt = node.getMethodEntries(method);

    if (any_opt != null) {
        try checkBucketOverlaps(allocator, any_opt.?, query_shapes, prefix_edges, has_wc, rev_suffix_edges, seen_tokens, out);
    }
    if (own_opt != null) {
        try checkBucketOverlaps(allocator, own_opt.?, query_shapes, prefix_edges, has_wc, rev_suffix_edges, seen_tokens, out);
    }
}

fn checkBucketOverlaps(
    allocator: std.mem.Allocator,
    list: []const MethodData,
    query_shapes: []const RouteShape,
    prefix_edges: []const ShapeAtom,
    has_wc: bool,
    rev_suffix_edges: ([]const ShapeAtom)?,
    seen_tokens: *std.ArrayListUnmanaged(u64),
    out: *std.ArrayListUnmanaged(MatchedRoute),
) -> !void {
    let i: usize = 0;
    while (i < list.len) {
        const entry = &list[i];
        if (entry.variant_token != 0 && containsU64(seen_tokens.items, entry.variant_token)) {
            i += 1;
            continue;
        }
        let shape = try computeShapeForEntry(allocator, prefix_edges, entry, has_wc, rev_suffix_edges);
        defer shape.deinit(allocator);

        let single: [1]RouteShape = .{shape};
        if (anyShapeOverlap(single[0..], query_shapes)) {
            if (entry.variant_token != 0) {
                try seen_tokens.append(allocator, entry.variant_token);
            }
            try out.append(allocator, MatchedRoute{
                .data = entry.data,
                .params = null,
            });
        }
        i += 1;
    }
}

/// Return the canonical route-tree node keys that `pattern` lands on.
///
/// Examples:
/// - `routeNodeKeys("/users/:id")` -> `["/users/:_0"]`
/// - `routeNodeKeys("/users/:name")` -> `["/users/:_0"]`
/// - `routeNodeKeys("/admin/*")` -> `["/admin/**"]`
/// - `routeNodeKeys("/**:path/_payload.json")` -> `["/**/_payload.json"]`
/// - `routeNodeKeys("/a/:x?")` -> `["/a", "/a/:_0"]`
///
/// Mirrors `routeNodeKeys(pattern)` in npm `rou3@1.0.0`.
pub fn routeNodeKeys(allocator: std.mem.Allocator, pattern: []const u8) -> ![][]u8 {
    let tmp = try createRouter(allocator);
    defer tmp.deinit();
    try addRoute(&tmp, "", pattern, "1");

    let keys: std.ArrayListUnmanaged([]u8) = .{};
    errdefer {
        let k: usize = 0;
        while (k < keys.items.len) {
            allocator.free(keys.items[k]);
            k += 1;
        }
        keys.deinit(allocator);
    }

    try collectNodeKeys(allocator, tmp.root, "", 0, &keys);
    return try keys.toOwnedSlice(allocator);
}

fn pushUniqueKey(allocator: std.mem.Allocator, keys: *std.ArrayListUnmanaged([]u8), key: []const u8) -> !void {
    const val = if (key.len == 0) "/" else key;
    let i: usize = 0;
    while (i < keys.items.len) {
        if (std.mem.eql(u8, keys.items[i], val)) {
            return;
        }
        i += 1;
    }
    try keys.append(allocator, try allocator.dupe(u8, val));
}

fn collectNodeKeys(
    allocator: std.mem.Allocator,
    node: *const Node,
    prefix: []const u8,
    param_count: usize,
    keys: *std.ArrayListUnmanaged([]u8),
) -> !void {
    if (node.methods.items.len > 0) {
        try pushUniqueKey(allocator, keys, prefix);
    }

    let s: usize = 0;
    while (s < node.static_children.items.len) {
        const child = node.static_children.items[s];
        const next_pre = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ prefix, child.key });
        defer allocator.free(next_pre);
        try collectNodeKeys(allocator, child.node, next_pre, param_count, keys);
        s += 1;
    }

    if (node.param != null) {
        const pname = try std.fmt.allocPrint(allocator, "{s}/:_{d}", .{ prefix, param_count });
        defer allocator.free(pname);
        try collectNodeKeys(allocator, node.param.?, pname, param_count + 1, keys);
    }

    if (node.wildcard != null) {
        const wc = node.wildcard.?;
        const wc_pre = try std.fmt.allocPrint(allocator, "{s}/**", .{prefix});
        defer allocator.free(wc_pre);
        if (wc.methods.items.len > 0) {
            try pushUniqueKey(allocator, keys, wc_pre);
        }
        if (wc.suffix != null) {
            try collectSuffixKeys(allocator, wc.suffix.?, wc_pre, "", param_count, keys);
        }
    }
}

fn collectSuffixKeys(
    allocator: std.mem.Allocator,
    node: *const Node,
    wc_prefix: []const u8,
    suffix_acc: []const u8,
    param_count: usize,
    keys: *std.ArrayListUnmanaged([]u8),
) -> !void {
    if (node.methods.items.len > 0) {
        const full = try std.fmt.allocPrint(allocator, "{s}{s}", .{ wc_prefix, suffix_acc });
        defer allocator.free(full);
        try pushUniqueKey(allocator, keys, full);
    }

    let s: usize = 0;
    while (s < node.static_children.items.len) {
        const child = node.static_children.items[s];
        const next_suf = try std.fmt.allocPrint(allocator, "/{s}{s}", .{ child.key, suffix_acc });
        defer allocator.free(next_suf);
        try collectSuffixKeys(allocator, child.node, wc_prefix, next_suf, param_count, keys);
        s += 1;
    }

    if (node.param != null) {
        const next_suf = try std.fmt.allocPrint(allocator, "/:_{d}{s}", .{ param_count, suffix_acc });
        defer allocator.free(next_suf);
        try collectSuffixKeys(allocator, node.param.?, wc_prefix, next_suf, param_count + 1, keys);
    }
}

/// Free a string slice returned by `routeNodeKeys`.
pub fn freeRouteNodeKeys(allocator: std.mem.Allocator, keys: [][]u8) {
    freeStringSlice(allocator, keys);
}

// ============================================================================
// RegExp Conversion: routeToRegExp & regExpToRoute
// ============================================================================

fn appendEscapedRegexLiteral(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), lit: []const u8) -> !void {
    let i: usize = 0;
    while (i < lit.len) {
        const c = lit[i];
        if (c == '.' || c == '+' || c == '*' || c == '?' || c == '^' || c == '$' ||
            c == '(' || c == ')' || c == '[' || c == ']' || c == '{' || c == '}' ||
            c == '|' || c == '\\' || c == '/')
        {
            try out.append(allocator, '\\');
        }
        try out.append(allocator, c);
        i += 1;
    }
}

/// Convert a route pattern into an anchored PCRE/JS-compatible regular expression source
/// with named capture groups (e.g. `"/users/:id(\\d+)"` -> `"^\\/users\\/(?<id>\\d+)\\/?$"`).
/// Mirrors `routeToRegExp(route)` in npm `rou3@1.0.0`.
pub fn routeToRegExp(allocator: std.mem.Allocator, route: []const u8) -> ![]u8 {
    const abs = try absolutePattern(allocator, route);
    defer allocator.free(abs);
    try checkConstraints(abs);

    const resolved = try dotSegments(allocator, abs);
    defer allocator.free(resolved);

    const rewritten = try rewriteStarGroups(allocator, resolved);
    defer allocator.free(rewritten);

    const escaped = try encodeEscapes(allocator, rewritten);
    defer allocator.free(escaped);

    const segments = try splitRouteOwned(allocator, escaped);
    defer freeStringSlice(allocator, segments);

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);
    try out.append(allocator, '^');

    if (segments.len == 0) {
        try out.appendSlice(allocator, "\\/?$");
        return try out.toOwnedSlice(allocator);
    }

    let unnamed_idx: usize = 0;
    let i: usize = 0;
    while (i < segments.len) {
        const seg = segments[i];
        const kind = classifySegment(seg);

        if (kind == SegmentKind.wildcard_seg) {
            if (std.mem.eql(u8, seg, "**")) {
                const gname = try std.fmt.allocPrint(allocator, "_{d}", .{unnamed_idx});
                defer allocator.free(gname);
                unnamed_idx += 1;
                try out.appendSlice(allocator, "(?:\\/(?<");
                try out.appendSlice(allocator, gname);
                try out.appendSlice(allocator, ">(?:[\\s\\S]*[^/])?\\/*?))??");
            } else if (std.mem.eql(u8, seg, "*")) {
                const gname = try std.fmt.allocPrint(allocator, "_{d}", .{unnamed_idx});
                defer allocator.free(gname);
                unnamed_idx += 1;
                try out.appendSlice(allocator, "\\/(?<");
                try out.appendSlice(allocator, gname);
                try out.appendSlice(allocator, ">(?:[\\s\\S]*[^/])?\\/*?)");
            } else if (std.mem.startsWith(u8, seg, "**:")) {
                const raw_name = seg[3..];
                const gname = try toGroupName(allocator, raw_name);
                defer allocator.free(gname);
                try out.appendSlice(allocator, "\\/(?<");
                try out.appendSlice(allocator, gname);
                try out.appendSlice(allocator, ">[^/]+(?:\\/[^/]+)*)");
            }
            i += 1;
            continue;
        }

        if (kind == SegmentKind.param_seg) {
            // Handle optional whole-segment `:name?`
            if (seg.len >= 3 && seg[0] == ':' && seg[seg.len - 1] == '?') {
                const raw_name = seg[1 .. seg.len - 1];
                if (isValidParamName(raw_name)) {
                    const gname = try toGroupName(allocator, raw_name);
                    defer allocator.free(gname);
                    try out.appendSlice(allocator, "(?:\\/(?<");
                    try out.appendSlice(allocator, gname);
                    try out.appendSlice(allocator, ">[^/]+))?");
                    i += 1;
                    continue;
                }
            }

            try out.appendSlice(allocator, "\\/");
            if (isPlainParamSegment(seg)) {
                const gname = try toGroupName(allocator, seg[1..]);
                defer allocator.free(gname);
                try out.appendSlice(allocator, "(?<");
                try out.appendSlice(allocator, gname);
                try out.appendSlice(allocator, ">[^/]+)");
            } else {
                try emitComplexSegmentRegex(allocator, &out, seg, &unnamed_idx);
            }
            i += 1;
            continue;
        }

        // Static segment
        try out.appendSlice(allocator, "\\/");
        const unesc = try decodeEscapes(allocator, seg, "");
        defer allocator.free(unesc);
        const lit = try encodeLiteral(allocator, unesc);
        defer allocator.free(lit);
        try appendEscapedRegexLiteral(allocator, &out, lit);
        i += 1;
    }

    try out.appendSlice(allocator, "\\/?$");
    return try out.toOwnedSlice(allocator);
}

fn emitComplexSegmentRegex(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    seg: []const u8,
    unnamed_idx: *usize,
) -> !void {
    let i: usize = 0;
    while (i < seg.len) {
        const c = seg[i];
        if (c == ':') {
            let j: usize = i + 1;
            while (j < seg.len && isWordChar(seg[j])) {
                j += 1;
            }
            const raw_name = seg[i + 1 .. j];
            const gname = try toGroupName(allocator, raw_name);
            defer allocator.free(gname);
            let body: []const u8 = "[^/]+";
            if (j < seg.len && seg[j] == '(') {
                const close_opt = findClosingParen(seg, j);
                if (close_opt == null) {
                    return Rou3Error.UnclosedGroup;
                }
                body = seg[j + 1 .. close_opt.?];
                j = close_opt.? + 1;
            }
            let is_opt = false;
            if (j < seg.len && seg[j] == '?') {
                is_opt = true;
                j += 1;
            }
            if (is_opt) {
                try out.appendSlice(allocator, "(?:(?<");
                try out.appendSlice(allocator, gname);
                try out.append(allocator, '>');
                try out.appendSlice(allocator, body);
                try out.appendSlice(allocator, "))?");
            } else {
                try out.appendSlice(allocator, "(?<");
                try out.appendSlice(allocator, gname);
                try out.append(allocator, '>');
                try out.appendSlice(allocator, body);
                try out.append(allocator, ')');
            }
            i = j;
            continue;
        }
        if (c == '(') {
            const close_opt = findClosingParen(seg, i);
            if (close_opt == null) {
                return Rou3Error.UnclosedGroup;
            }
            const body = seg[i + 1 .. close_opt.?];
            const gname = try std.fmt.allocPrint(allocator, "_{d}", .{unnamed_idx.*});
            defer allocator.free(gname);
            unnamed_idx.* += 1;
            try out.appendSlice(allocator, "(?<");
            try out.appendSlice(allocator, gname);
            try out.append(allocator, '>');
            try out.appendSlice(allocator, body);
            try out.append(allocator, ')');
            i = close_opt.? + 1;
            continue;
        }
        if (c == '*') {
            const gname = try std.fmt.allocPrint(allocator, "_{d}", .{unnamed_idx.*});
            defer allocator.free(gname);
            unnamed_idx.* += 1;
            try out.appendSlice(allocator, "(?<");
            try out.appendSlice(allocator, gname);
            try out.appendSlice(allocator, ">[^/]*)");
            i += 1;
            continue;
        }
        try appendEscapedRegexLiteral(allocator, out, seg[i .. i + 1]);
        i += 1;
    }
}

/// Convert an anchored regular expression source produced by `routeToRegExp` back into
/// a `rou3` route pattern.
///
/// Examples:
/// - `"^\\/users\\/(?<id>\\d+)\\/?$"` -> `"/users/:id(\\d+)"`
/// - `"^\\/path\\/(?<param>[^/]+)\\/?$"` -> `"/path/:param"`
/// - `"^\\/path(?:\\/(?<_0>(?:[\\s\\S]*[^/])?\\/*?))??\\/?$"` -> `"/path/**"`
/// - `"^\\/path\\/(?<_0>(?:[\\s\\S]*[^/])?\\/*?)\\/?$"` -> `"/path/*"`
///
/// Mirrors `regExpToRoute(regexp)` in npm `rou3@1.0.0`.
pub fn regExpToRoute(allocator: std.mem.Allocator, regexp_src: []const u8) -> ![]u8 {
    if (regexp_src.len < 2 || regexp_src[0] != '^' || regexp_src[regexp_src.len - 1] != '$') {
        return Rou3Error.InvalidRegExp;
    }
    let body = regexp_src[1 .. regexp_src.len - 1];
    // Strip trailing `\/?`
    if (std.mem.endsWith(u8, body, "\\/?")) {
        body = body[0 .. body.len - 3];
    } else if (std.mem.endsWith(u8, body, "/?")) {
        body = body[0 .. body.len - 2];
    }

    if (body.len == 0) {
        return try allocator.dupe(u8, "/");
    }

    let out: std.ArrayListUnmanaged(u8) = .{};
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < body.len) {
        // Check for optional catch-all `(?:/(?<_N>(?:[\s\S]*[^/])?\/*?))??`
        if (std.mem.startsWith(u8, body[i..], "(?:\\/(?<")) {
            const close_opt = findClosingParen(body, i);
            if (close_opt != null) {
                const close = close_opt.?;
                const inner = body[i + 5 .. close];
                const is_double_q = (close + 2 < body.len) && body[close + 1] == '?' && body[close + 2] == '?';
                const is_single_q = !is_double_q && (close + 1 < body.len) && body[close + 1] == '?';

                if (std.mem.startsWith(u8, inner, "(?<")) {
                    const gt_opt = std.mem.indexOfScalar(u8, inner, '>');
                    if (gt_opt != null && inner[inner.len - 1] == ')') {
                        const gname = inner[3..gt_opt.?];
                        const gbody = inner[gt_opt.? + 1 .. inner.len - 1];
                        if (is_double_q && std.mem.eql(u8, gbody, "(?:[\\s\\S]*[^/])?\\/*?")) {
                            try out.appendSlice(allocator, "/**");
                            i = close + 3;
                            continue;
                        }
                        if (is_single_q && std.mem.eql(u8, gbody, "[^/]+")) {
                            const decoded = try fromGroupName(allocator, gname);
                            defer allocator.free(decoded);
                            try out.appendSlice(allocator, "/:");
                            try out.appendSlice(allocator, decoded);
                            try out.append(allocator, '?');
                            i = close + 2;
                            continue;
                        }
                    }
                }
            }
        }

        // Escaped slash `\/`
        if (i + 1 < body.len && body[i] == '\\' && body[i + 1] == '/') {
            try out.append(allocator, '/');
            i += 2;
            continue;
        }

        // Named capture group `(?<name>body)`
        if (std.mem.startsWith(u8, body[i..], "(?<")) {
            const close_opt = findClosingParen(body, i);
            if (close_opt == null) {
                return Rou3Error.InvalidRegExp;
            }
            const close = close_opt.?;
            const gt_opt = std.mem.indexOfScalarPos(u8, body, i + 3, '>');
            if (gt_opt == null || gt_opt.? >= close) {
                return Rou3Error.InvalidRegExp;
            }
            const gname = body[i + 3 .. gt_opt.?];
            const gbody = body[gt_opt.? + 1 .. close];

            const is_unnamed = gname.len >= 2 && gname[0] == '_' && isDigitChar(gname[1]);
            if (std.mem.eql(u8, gbody, "(?:[\\s\\S]*[^/])?\\/*?")) {
                if (is_unnamed) {
                    try out.append(allocator, '*');
                } else {
                    const decoded = try fromGroupName(allocator, gname);
                    defer allocator.free(decoded);
                    try out.append(allocator, ':');
                    try out.appendSlice(allocator, decoded);
                    try out.appendSlice(allocator, "(.*)");
                }
            } else if (std.mem.eql(u8, gbody, "[^/]+(?:\\/[^/]+)*")) {
                const decoded = try fromGroupName(allocator, gname);
                defer allocator.free(decoded);
                try out.appendSlice(allocator, "**:");
                try out.appendSlice(allocator, decoded);
            } else if (std.mem.eql(u8, gbody, "[^/]+") || std.mem.eql(u8, gbody, "[^/]+?")) {
                const decoded = try fromGroupName(allocator, gname);
                defer allocator.free(decoded);
                try out.append(allocator, ':');
                try out.appendSlice(allocator, decoded);
            } else if (std.mem.eql(u8, gbody, "[^/]*") && is_unnamed) {
                try out.append(allocator, '*');
            } else {
                if (is_unnamed) {
                    try out.append(allocator, '(');
                    try out.appendSlice(allocator, gbody);
                    try out.append(allocator, ')');
                } else {
                    const decoded = try fromGroupName(allocator, gname);
                    defer allocator.free(decoded);
                    try out.append(allocator, ':');
                    try out.appendSlice(allocator, decoded);
                    try out.append(allocator, '(');
                    try out.appendSlice(allocator, gbody);
                    try out.append(allocator, ')');
                }
            }
            i = close + 1;
            continue;
        }

        // Escaped literal character
        if (body[i] == '\\' && i + 1 < body.len) {
            try out.append(allocator, body[i + 1]);
            i += 2;
            continue;
        }

        try out.append(allocator, body[i]);
        i += 1;
    }

    if (out.items.len == 0) {
        try out.append(allocator, '/');
    }
    return try out.toOwnedSlice(allocator);
}
