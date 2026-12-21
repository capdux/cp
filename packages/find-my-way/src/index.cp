// Source: npm/find-my-way@9.10.2 (https://github.com/delvedor/find-my-way, MIT) | Upstream LOC: 2934 -> CP LOC: 2791 (95.1%)
const std = @import("std");

import { ManagedVec, OwnedBytes } from "cap:col";

export {
    HTTP_METHODS,
    COMMON_METHODS,
    isValidHttpMethod,
    httpMethodIndex,
    canonicalHttpMethod,
    isCommonHttpMethod,
    isSafeMethod,
    isIdempotentMethod,
} from "./http_methods.cp";

export {
    UrlError,
    SanitizedUrl,
    decodeComponentCharCode,
    extractPathFromUrl,
    findQueryDelimiter,
    safeDecodeURI,
    safeDecodeParam,
    trimTrailingSlash,
    collapseDuplicateSlashes,
    normalizeLookupPath,
} from "./url_sanitizer.cp";

export {
    HTTP_METHOD_STRATEGY_NAME,
    StrategyError,
    StrategyKind,
    HostStorage,
    SemVerStore,
    GenericConstraintStore,
    ConstraintStrategy,
    ValidateConstraintFn,
    matchHostPattern,
    defaultHostStrategy,
    defaultVersionStrategy,
    defaultHttpMethodStrategy,
} from "./strategies.cp";

export {
    ConstraintPair,
    Constrainer,
    findConstraintValue,
    constraintsEqual,
} from "./constrainer.cp";

export {
    MAX_CONSTRAINED_HANDLERS,
    StorageError,
    RouteHandlerFn,
    ParamValue,
    OwnedConstraint,
    RouteHandler,
    HandlerStorage,
} from "./handler_storage.cp";

export {
    NodeKind,
    PatternKind,
    ParamConstraint,
    SegmentSpec,
    Node,
} from "./node.cp";

export {
    PrettyPrintOptions,
    prettyPrintTree,
    prettyPrintFlat,
} from "./pretty_print.cp";

export {
    CompilerStats,
    CompiledMethodTable,
    CompiledRouter,
} from "./compiler.cp";

import { HTTP_METHODS, isValidHttpMethod } from "./http_methods.cp";
import { safeDecodeURI, safeDecodeParam, normalizeLookupPath, collapseDuplicateSlashes, lowercasePath } from "./url_sanitizer.cp";
import { ConstraintStrategy } from "./strategies.cp";
import { ConstraintPair, Constrainer } from "./constrainer.cp";
import { RouteHandler, RouteHandlerFn, StorageError } from "./handler_storage.cp";
import { Node, NodeKind, SegmentSpec } from "./node.cp";
import { PrettyPrintOptions, prettyPrintTree, prettyPrintFlat } from "./pretty_print.cp";
import { CompilerStats, CompiledRouter } from "./compiler.cp";

pub const RouterError = error {
    InvalidMethod,
    InvalidPath,
    MissingLeadingSlash,
    InvalidParamSyntax,
    WildcardNotAtEnd,
    DuplicateRoute,
    BadUrl,
};

pub struct RouterOptions {
    pub ignore_trailing_slash: bool = false,
    pub ignore_duplicate_slashes: bool = false,
    pub case_sensitive: bool = true,
    pub max_param_length: usize = 100,
    pub use_semicolon_delimiter: bool = false,
    pub allow_unsafe_regex: bool = false,
    pub default_handler_id: usize? = null,
}

pub struct RouteOptions {
    pub constraints: []const ConstraintPair = [],
    pub store: (*anyopaque)? = null,
    pub meta_label: ([]const u8)? = null,
}

pub struct ParamEntry {
    pub key: []u8,
    pub value: []u8,
}

pub struct FindResult {
    pub alloc: std.mem.Allocator,
    pub handler_id: usize,
    pub handler_fn: RouteHandlerFn?,
    pub store: (*anyopaque)?,
    pub route_path: []const u8,
    pub method: []const u8,
    pub querystring: []u8,
    pub params: std.ArrayList(ParamEntry),

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.querystring); }
        for (p of _.params.items) {
            unsafe { _.alloc.free(p.key); }
            unsafe { _.alloc.free(p.value); }
        }
        _.params.deinit(_.alloc);
    }

    pub fn getParam(key: []const u8): ([]const u8)? {
        for (p of _.params.items) {
            if (std.mem.eql(u8, p.key, key)) return p.value;
        }
        return null;
    }

    pub fn paramCount(): usize {
        return _.params.items.len;
    }
}

struct ParsedParamSegment {
    param_names: std.ArrayList([]u8),
    spec: SegmentSpec,
    label: []u8,
    consumed_len: usize,

    fn deinit(*_, alloc: std.mem.Allocator) {
        for (pn of _.param_names.items) unsafe { alloc.free(pn); }
        _.param_names.deinit(alloc);
        _.spec.deinit(alloc);
        unsafe { alloc.free(_.label); }
    }
}

fn commonPrefixLen(a: []const u8, b: []const u8): usize {
    const limit = @min(a.len, b.len);
    let i: usize = 0;
    while (i < limit && a[i] == b[i]) i += 1;
    return i;
}

fn isParamNameChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9') || c == '_';
}

/// Parses a single parametric / multi-parametric / regex-constrained segment starting at `:`
/// up to the next `/` or end of path. Examples:
///   `:id`
///   `:id(\d+)`
///   `:file.png`
///   `:lat-:lng`
///   `:from(\d+)-:to(\d+).json`
fn parseParametricSegment(alloc: std.mem.Allocator, seg: []const u8): !ParsedParamSegment {
    let names = ManagedVec<[]u8>.init(alloc);
    errdefer {
        for (n of names.items) unsafe { alloc.free(n); }
        names.deinit();
    }
    let patterns = ManagedVec<[]u8>.init(alloc);
    defer {
        for (p of patterns.items) unsafe { alloc.free(p); }
        patterns.deinit();
    }
    let seps = ManagedVec<[]u8>.init(alloc);
    defer {
        for (s of seps.items) unsafe { alloc.free(s); }
        seps.deinit();
    }

    let pos: usize = 0;
    let trailing_suffix: []const u8 = "";

    while (pos < seg.len) {
        if (seg[pos] != ':') return RouterError.InvalidParamSyntax;
        pos += 1;
        const name_start = pos;
        while (pos < seg.len && isParamNameChar(seg[pos])) pos += 1;
        if (pos == name_start) return RouterError.InvalidParamSyntax;
        try names.push(try unsafe { alloc.dupe(u8, seg[name_start..pos]) });

        // Optional inline regex constraint `(...)`
        let rx: []const u8 = "";
        if (pos < seg.len && seg[pos] == '(') {
            pos += 1;
            const rx_start = pos;
            let depth: usize = 1;
            while (pos < seg.len && depth > 0) {
                if (seg[pos] == '\\' && pos + 1 < seg.len) {
                    pos += 2;
                    continue;
                }
                if (seg[pos] == '(') depth += 1;
                if (seg[pos] == ')') depth -= 1;
                if (depth > 0) pos += 1;
            }
            if (depth != 0) return RouterError.InvalidParamSyntax;
            rx = seg[rx_start..pos];
            pos += 1; // skip closing ')'
        }
        try patterns.push(try unsafe { alloc.dupe(u8, rx) });

        if (pos >= seg.len) break;

        // Literal text until next `:` or end of segment
        const lit_start = pos;
        while (pos < seg.len && seg[pos] != ':') pos += 1;
        const lit = seg[lit_start..pos];
        if (pos < seg.len) {
            // There is another parameter after this literal separator
            if (lit.len == 0) return RouterError.InvalidParamSyntax;
            try seps.push(try unsafe { alloc.dupe(u8, lit) });
        } else {
            trailing_suffix = lit;
        }
    }

    let pat_slices = try unsafe { alloc.alloc([]const u8, patterns.items.len) };
    defer { unsafe { alloc.free(pat_slices); } }
    for (i of 0..patterns.items.len) pat_slices[i] = patterns.items[i];

    let sep_slices = try unsafe { alloc.alloc([]const u8, seps.items.len) };
    defer { unsafe { alloc.free(sep_slices); } }
    for (i of 0..seps.items.len) sep_slices[i] = seps.items[i];

    const suf_opt: ([]const u8)? = if (trailing_suffix.len > 0) trailing_suffix else null;
    let spec: SegmentSpec = undefined;
    if (names.items.len == 1) {
        const rx_opt: ([]const u8)? = if (pat_slices[0].len > 0) pat_slices[0] else null;
        spec = try SegmentSpec.initSimple(alloc, suf_opt, rx_opt);
    } else {
        spec = try SegmentSpec.initMulti(alloc, sep_slices, suf_opt, pat_slices);
    }
    errdefer spec.deinit(alloc);

    const label = try unsafe { alloc.dupe(u8, seg) };
    return ParsedParamSegment {
        param_names: names,
        spec: spec,
        label: label,
        consumed_len: seg.len,
    };
}

/// Fastify radix-tree HTTP router (`find-my-way`).
pub struct Router {
    pub alloc: std.mem.Allocator,
    pub opts: RouterOptions,
    pub trees: std.StringHashMap(*Node),
    pub routes: std.ArrayList(*RouteHandler),
    pub constrainer: Constrainer,
    pub compiled: CompiledRouter,

    pub static fn init(alloc: std.mem.Allocator, opts: RouterOptions): !Router {
        return Router {
            alloc: alloc,
            opts: opts,
            trees: std.StringHashMap(*Node).init(alloc),
            routes: std.ArrayList(*RouteHandler).empty,
            constrainer: try Constrainer.init(alloc),
            compiled: CompiledRouter.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.compiled.deinit();
        let it = _.trees.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            entry.value_ptr.*.deinit();
        }
        _.trees.deinit();
        _.routes.deinit(_.alloc);
        _.constrainer.deinit();
    }

    pub fn reset(*_) {
        _.compiled.clear();
        let it = _.trees.iterator();
        while (entry := it.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            entry.value_ptr.*.deinit();
        }
        _.trees.clearRetainingCapacity();
        _.routes.clearRetainingCapacity();
        _.constrainer.resetUsage();
    }

    pub fn routeCount(): usize {
        return _.routes.items.len;
    }

    pub fn addConstraintStrategy(*_, strategy: ConstraintStrategy): !void {
        try _.constrainer.addStrategy(strategy);
    }

    pub fn hasConstraintStrategy(name: []const u8): bool {
        return _.constrainer.hasStrategy(name);
    }

    fn getOrCreateRoot(*_, method: []const u8): !*Node {
        if (existing := _.trees.get(method)) return existing;
        const m_dup = try unsafe { _.alloc.dupe(u8, method) };
        errdefer { unsafe { _.alloc.free(m_dup); } }
        let root = try Node.initStatic(_.alloc, "/");
        errdefer root.deinit();
        try _.trees.put(m_dup, root);
        return root;
    }

    /// Registers a route for `method` and `path`. Supports static paths, `:param`,
    /// optional trailing `/:param?`, regex `:param(\d+)`, multi-param `:a-:b`,
    /// static suffix `:file.png`, wildcard `*`, and constraints (`host`, `version`, custom).
    pub fn on(
        *_,
        method: []const u8,
        path: []const u8,
        handler_id: usize,
        handler_fn: RouteHandlerFn?,
        route_opts: RouteOptions,
    ): !void {
        if (!isValidHttpMethod(method)) return RouterError.InvalidMethod;
        if (path.len == 0) return RouterError.InvalidPath;
        if (path[0] != '/' && path[0] != '*') return RouterError.MissingLeadingSlash;

        try _.constrainer.validateConstraints(route_opts.constraints);
        _.compiled.valid = false;

        // Handle optional trailing parameter `/users/:id?` -> register `/users` + `/users/:id`
        if (path.len >= 3 && path[path.len - 1] == '?') {
            if (last_slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
                if (last_slash + 1 < path.len && path[last_slash + 1] == ':') {
                    const base_path = if (last_slash == 0) "/" else path[0..last_slash];
                    const full_path = path[0 .. path.len - 1];
                    try _.registerNormalized(method, base_path, handler_id, handler_fn, route_opts);
                    try _.registerNormalized(method, full_path, handler_id, handler_fn, route_opts);
                    return;
                }
            }
        }

        try _.registerNormalized(method, path, handler_id, handler_fn, route_opts);
    }

    fn registerNormalized(
        *_,
        method: []const u8,
        raw_path: []const u8,
        handler_id: usize,
        handler_fn: RouteHandlerFn?,
        route_opts: RouteOptions,
    ): !void {
        let work_owned: ([]u8)? = null;
        defer if (w := work_owned) unsafe { _.alloc.free(w); }
        let path: []const u8 = raw_path;

        if (_.opts.ignore_duplicate_slashes && std.mem.indexOf(u8, path, "//") != null) {
            work_owned = try collapseDuplicateSlashes(_.alloc, path);
            path = work_owned.?;
        }
        if (_.opts.ignore_trailing_slash && path.len > 1 && path[path.len - 1] == '/') {
            path = path[0 .. path.len - 1];
        }
        if (!_.opts.case_sensitive) {
            const lower = try lowercaseStaticPortions(_.alloc, path);
            if (w := work_owned) unsafe { _.alloc.free(w); }
            work_owned = lower;
            path = lower;
        }

        try _.insertRoute(method, path, handler_id, handler_fn, route_opts);
    }

    fn insertRoute(
        *_,
        method: []const u8,
        path: []const u8,
        handler_id: usize,
        handler_fn: RouteHandlerFn?,
        route_opts: RouteOptions,
    ): !void {
        let cur = try _.getOrCreateRoot(method);
        let param_names = ManagedVec<[]u8>.init(_.alloc);
        defer {
            for (pn of param_names.items) unsafe { _.alloc.free(pn); }
            param_names.deinit();
        }

        // Root node always holds prefix "/"
        let pos: usize = if (path.len > 0 && path[0] == '/') 1 else 0;

        while (pos < path.len) {
            const c = path[pos];
            if (c == '*') {
                if (pos + 1 != path.len) return RouterError.WildcardNotAtEnd;
                cur = try cur.getOrCreateWildcardChild();
                try param_names.push(try unsafe { _.alloc.dupe(u8, "*") });
                pos += 1;
                break;
            }
            if (c == ':') {
                const seg_end = std.mem.indexOfScalarPos(u8, path, pos, '/') ?? path.len;
                const seg = path[pos..seg_end];
                let parsed = try parseParametricSegment(_.alloc, seg);
                errdefer parsed.deinit(_.alloc);

                for (pn of parsed.param_names.items) {
                    try param_names.push(try unsafe { _.alloc.dupe(u8, pn) });
                }
                if (existing := cur.findParametricChild(parsed.spec.signature)) {
                    parsed.deinit(_.alloc);
                    cur = existing;
                } else {
                    const spec = parsed.spec;
                    const label = parsed.label;
                    for (pn of parsed.param_names.items) unsafe { _.alloc.free(pn); }
                    parsed.param_names.deinit();
                    defer { unsafe { _.alloc.free(label); } }
                    cur = try cur.addParametricChild(label, spec);
                }
                pos = seg_end;
                continue;
            }

            // Static chunk up to next `:` or `*`
            let static_end = pos;
            while (static_end < path.len && path[static_end] != ':' && path[static_end] != '*') {
                static_end += 1;
            }
            const chunk = path[pos..static_end];
            cur = try insertStaticChunk(_.alloc, cur, chunk);
            pos = static_end;
        }

        if (hs := cur.handler_storage) {
            if (hs.hasExactHandler(route_opts.constraints)) {
                return RouterError.DuplicateRoute;
            }
        }

        let name_slices = try unsafe { _.alloc.alloc([]const u8, param_names.items.len) };
        defer { unsafe { _.alloc.free(name_slices); } }
        for (i of 0..param_names.items.len) name_slices[i] = param_names.items[i];

        const handler = try RouteHandler.init(
            _.alloc,
            handler_id,
            handler_fn,
            route_opts.store,
            method,
            path,
            name_slices,
            route_opts.constraints,
            route_opts.meta_label,
        );
        errdefer handler.deinit(_.alloc);

        try _.constrainer.noteUsage(route_opts.constraints);
        try cur.addRoute(&_.constrainer, handler);
        try _.routes.append(_.alloc, handler);
    }

    pub fn onMethods(
        *_,
        methods: []const []const u8,
        path: []const u8,
        handler_id: usize,
        handler_fn: RouteHandlerFn?,
        route_opts: RouteOptions,
    ): !void {
        for (m of methods) try _.on(m, path, handler_id, handler_fn, route_opts);
    }

    pub fn get(*_, path: []const u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void {
        try _.on("GET", path, handler_id, handler_fn, opts);
    }
    pub fn post(*_, path: []const u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void {
        try _.on("POST", path, handler_id, handler_fn, opts);
    }
    pub fn put(*_, path: []const u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void {
        try _.on("PUT", path, handler_id, handler_fn, opts);
    }
    pub fn delete(*_, path: []const u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void {
        try _.on("DELETE", path, handler_id, handler_fn, opts);
    }
    pub fn patch(*_, path: []const u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void {
        try _.on("PATCH", path, handler_id, handler_fn, opts);
    }
    pub fn head(*_, path: []const u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void {
        try _.on("HEAD", path, handler_id, handler_fn, opts);
    }
    pub fn options(*_, path: []const u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void {
        try _.on("OPTIONS", path, handler_id, handler_fn, opts);
    }
    pub fn all(*_, path: []const u8, handler_id: usize, handler_fn: RouteHandlerFn?, opts: RouteOptions): !void {
        for (m of HTTP_METHODS) try _.on(m, path, handler_id, handler_fn, opts);
    }

    /// Removes a registered route matching `(method, path, constraints)`.
    pub fn off(*_, method: []const u8, path: []const u8, constraints: []const ConstraintPair): !bool {
        const root = _.trees.get(method) ?? return false;
        // Remove matching pointers from _.routes BEFORE removeRouteInTree frees the RouteHandlers
        let i: usize = 0;
        while (i < _.routes.items.len) {
            const r = _.routes.items[i];
            if (std.mem.eql(u8, r.method, method) &&
                std.mem.eql(u8, r.path, path) &&
                r.matchesConstraintPairs(constraints)) {
                * = _.routes.orderedRemove(i);
            } else {
                i += 1;
            }
        }
        let removed_any = false;
        try removeRouteInTree(root, path, constraints, &_.constrainer, &removed_any);
        if (removed_any) {
            _.compiled.valid = false;
        }
        return removed_any;
    }

    /// Compiles static routes across all HTTP methods into O(1) hash tables.
    pub fn compile(*_): !CompilerStats {
        _.compiled.clear();
        let it = _.trees.iterator();
        while (entry := it.next()) {
            try _.compiled.compileMethod(entry.key_ptr.*, entry.value_ptr.*);
        }
        _.compiled.valid = true;
        return _.compiled.totalStats();
    }

    /// Looks up a route for `(method, raw_url, constraints)` and extracts decoded params.
    pub fn find(
        *_,
        method: []const u8,
        raw_url: []const u8,
        constraints: []const ConstraintPair,
    ): !FindResult? {
        const root = _.trees.get(method) ?? return null;

        let sanitized = safeDecodeURI(_.alloc, raw_url, _.opts.use_semicolon_delimiter) catch return null;
        defer sanitized.deinit(_.alloc);

        const norm_owned = try normalizeLookupPath(
            _.alloc,
            sanitized.path,
            _.opts.ignore_duplicate_slashes,
            _.opts.ignore_trailing_slash,
            _.opts.case_sensitive,
        );
        defer if (no := norm_owned) unsafe { _.alloc.free(no); }
        const lookup_path: []const u8 = norm_owned ?? sanitized.path;

        // O(1) compiled static fast-path
        if (_.compiled.valid) {
            if (static_h := _.compiled.lookupStatic(method, lookup_path, constraints)) {
                return FindResult {
                    alloc: _.alloc,
                    handler_id: static_h.id,
                    handler_fn: static_h.handler_fn,
                    store: static_h.store,
                    route_path: static_h.path,
                    method: static_h.method,
                    querystring: try unsafe { _.alloc.dupe(u8, sanitized.querystring) },
                    params: std.ArrayList(ParamEntry).empty,
                };
            }
        }

        if (lookup_path.len == 0 || lookup_path[0] != '/') return null;

        let captured = std.ArrayList([]const u8).empty;
        defer captured.deinit(_.alloc);

        const matched_opt = try _.searchNode(root, lookup_path, 1, constraints, &captured);
        const matched = matched_opt ?? return null;

        let params = ManagedVec<ParamEntry>.init(_.alloc);
        errdefer {
            for (p of params.items) { unsafe { _.alloc.free(p.key); } unsafe { _.alloc.free(p.value); } }
            params.deinit();
        }

        const pcount = @min(matched.params.items.len, captured.items.len);
        for (i of 0..pcount) {
            const k_dup = try unsafe { _.alloc.dupe(u8, matched.params.items[i]) };
            errdefer { unsafe { _.alloc.free(k_dup); } }
            const v_dup = if (sanitized.should_decode_param)
                (safeDecodeParam(_.alloc, captured.items[i]) catch return null)
            else
                try unsafe { _.alloc.dupe(u8, captured.items[i]) };
            try params.push(ParamEntry { key: k_dup, value: v_dup });
        }

        return FindResult {
            alloc: _.alloc,
            handler_id: matched.id,
            handler_fn: matched.handler_fn,
            store: matched.store,
            route_path: matched.path,
            method: matched.method,
            querystring: try unsafe { _.alloc.dupe(u8, sanitized.querystring) },
            params: params,
        };
    }

    fn searchNode(
        *_,
        node: *Node,
        path: []const u8,
        pos: usize,
        constraints: []const ConstraintPair,
        captured: *std.ArrayList([]const u8),
    ): !(*RouteHandler)? {
        // Reached end of lookup path
        if (pos == path.len) {
            if (node.is_leaf) {
                if (hs := node.handler_storage) {
                    if (h := hs.getMatchingHandler(constraints)) return h;
                }
            }
            // Wildcard matches empty tail (e.g. `/files/*` matching `/files/`)
            if (wc := node.wildcard_child) {
                if (wc.is_leaf) {
                    if (hs := wc.handler_storage) {
                        if (h := hs.getMatchingHandler(constraints)) {
                            try captured.append(_.alloc, "");
                            return h;
                        }
                    }
                }
            }
            return null;
        }

        // 1. Static child (highest priority)
        if (sc := node.findStaticMatchingChild(path, pos)) {
            const saved = captured.items.len;
            if (h := try _.searchNode(sc, path, pos + sc.prefix.len, constraints, captured)) {
                return h;
            }
            captured.shrinkRetainingCapacity(saved);
        }

        // 2. Parametric children (in specificity order)
        if (node.parametric_children.items.len > 0) {
            const next_slash = std.mem.indexOfScalarPos(u8, path, pos, '/') ?? path.len;
            const seg = path[pos..next_slash];
            if (seg.len > 0) {
                let vals_buf: [16][]const u8 = undefined;
                for (pc of node.parametric_children.items) {
                    if (spec := pc.segment_spec) {
                        if (spec.matchSegment(seg, _.opts.max_param_length, vals_buf[0..])) {
                            const saved = captured.items.len;
                            for (vi of 0..spec.param_count) {
                                try captured.append(_.alloc, vals_buf[vi]);
                            }
                            if (h := try _.searchNode(pc, path, next_slash, constraints, captured)) {
                                return h;
                            }
                            captured.shrinkRetainingCapacity(saved);
                        }
                    }
                }
            }
        }

        // 3. Wildcard child (lowest priority, consumes remainder of path)
        if (wc := node.wildcard_child) {
            if (wc.is_leaf) {
                if (hs := wc.handler_storage) {
                    if (h := hs.getMatchingHandler(constraints)) {
                        try captured.append(_.alloc, path[pos..]);
                        return h;
                    }
                }
            }
        }

        return null;
    }

    pub fn hasRoute(*_, method: []const u8, path: []const u8, constraints: []const ConstraintPair): bool {
        for (r of _.routes.items) {
            if (std.mem.eql(u8, r.method, method) &&
                std.mem.eql(u8, r.path, path) &&
                r.matchesConstraintPairs(constraints)) {
                return true;
            }
        }
        return false;
    }

    pub fn prettyPrint(alloc: std.mem.Allocator, opts: PrettyPrintOptions): ![]u8 {
        if (!opts.common_prefix) {
            return try prettyPrintFlat(alloc, _.routes.items, opts);
        }
        if (m := opts.method) {
            const root = _.trees.get(m) ?? return try unsafe { alloc.dupe(u8, "") };
            return try prettyPrintTree(alloc, root, opts);
        }
        let out = OwnedBytes.init(alloc);
        let it = _.trees.iterator();
        while (entry := it.next()) {
            const sub = try prettyPrintTree(alloc, entry.value_ptr.*, opts);
            defer { unsafe { alloc.free(sub); } }
            try out.appendSlice(sub);
        }
        return try out.toOwnedSlice();
    }
}

fn insertStaticChunk(alloc: std.mem.Allocator, parent: *Node, chunk: []const u8): !*Node {
    let cur = parent;
    let rem = chunk;
    while (rem.len > 0) {
        if (child := cur.getStaticChildByChar(rem[0])) {
            const common = commonPrefixLen(rem, child.prefix);
            if (common < child.prefix.len) {
                * = try child.split(common);
            }
            cur = child;
            rem = rem[common..];
        } else {
            let new_node = try Node.initStatic(alloc, rem);
            try cur.setStaticChild(rem[0], new_node);
            return new_node;
        }
    }
    return cur;
}

fn lowercaseStaticPortions(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, path.len) };
    let in_param = false;
    for (i of 0..path.len) {
        const c = path[i];
        if (c == ':') {
            in_param = true;
            out[i] = c;
        } else if (c == '/') {
            in_param = false;
            out[i] = c;
        } else if (in_param) {
            out[i] = c;
        } else {
            out[i] = std.ascii.toLower(c);
        }
    }
    return out;
}

fn removeRouteInTree(
    node: *Node,
    path: []const u8,
    constraints: []const ConstraintPair,
    constrainer: *const Constrainer,
    removed_any: *bool,
): !void {
    if (node.is_leaf) {
        if (hs := node.handler_storage) {
            let has_path = false;
            for (h of hs.handlers.items) {
                if (std.mem.eql(u8, h.path, path)) {
                    has_path = true;
                    break;
                }
            }
            if (has_path) {
                if (try hs.removeMatching(constrainer, constraints)) {
                    removed_any.* = true;
                    if (hs.handlers.items.len == 0) node.is_leaf = false;
                }
            }
        }
    }
    for (sc of node.static_nodes.items) try removeRouteInTree(sc, path, constraints, constrainer, removed_any);
    for (pc of node.parametric_children.items) try removeRouteInTree(pc, path, constraints, constrainer, removed_any);
    if (wc := node.wildcard_child) try removeRouteInTree(wc, path, constraints, constrainer, removed_any);
}
