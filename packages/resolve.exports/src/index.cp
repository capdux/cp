// Source: npm/resolve.exports@2.0.4 (https://github.com/lukeed/resolve.exports, MIT) | Upstream LOC: 100 -> CP LOC: 559 (559.0%)
//
// 1:1 port of `resolve.exports@2.0.4` (`resolve`, `exports`, `imports`, `legacy`):
// - Resolves Node.js `package.json` `"exports"` and `"imports"` fields with conditional branching.
// - Supports exact entries, trailing-slash prefixes (`"./utils/"`), and wildcard `*` patterns (`"./*.js"`).
// - Preserves JSON key order for condition priority and deduplicates array fallback targets.
// - Implements `legacy()` resolution across `module`/`main`/`browser` fields (including browser remaps & `false`).

const std = @import("std");

/// Error set returned by `resolve`, `exports`, and `imports`.
pub error ResolveError {
    MissingSpecifier,
    NoKnownConditions,
    InvalidPackageJson,
    OutOfMemory,
}

/// Resolution options matching upstream `resolve.exports` `Options`.
pub struct ResolveOptions {
    /// When true, adds `"browser"` condition; otherwise `"node"` is enabled (unless `unsafe`).
    pub browser: bool = false,
    /// Custom conditions to match (order does not matter; package.json key order determines priority).
    pub conditions: []const []const u8 = &.{},
    /// When true, adds `"require"` condition; otherwise `"import"` is enabled (unless `unsafe`).
    pub require: bool = false,
    /// When true, disables automatic `"import"`/`"require"` and `"node"`/`"browser"` conditions.
    /// Only `"default"` and `conditions` are active.
    pub unsafe: bool = false,
}

/// Browser option mode for `legacy()`.
pub enum LegacyBrowserMode {
    Disabled,
    Enabled,
    Subpath,
}

/// Options for `legacy()` field resolution.
pub struct LegacyOptions {
    /// Whether to consult the `"browser"` field (or look up a specific subpath inside a browser map).
    pub browser_mode: LegacyBrowserMode = LegacyBrowserMode.Disabled,
    /// Subpath to look up when `browser_mode == LegacyBrowserMode.Subpath`.
    pub browser_subpath: []const u8 = "",
    /// Ordered list of legacy fields to check (defaults to `["module", "main"]`).
    pub fields: []const []const u8 = &.{},
}

/// Result of `legacy()` resolution.
pub enum LegacyKind {
    NotFound,
    Path,
    FalseDisabled,
    BrowserObject,
}

/// Owned result from `legacy()`.
pub struct LegacyResult {
    pub kind: LegacyKind = LegacyKind.NotFound,
    /// Normalized path (e.g. `"./dist/module.mjs"`) when `kind == LegacyKind.Path`.
    pub path: []u8 = &.{},
    pub alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        if (_.path.len > 0) {
            _.alloc.free(_.path);
            _.path = _.path[0..0];
        }
    }
}

/// Owned list of resolved target paths from `resolve`, `exports`, or `imports`.
pub struct ResolveResult {
    pub items: [][]u8,
    pub alloc: std.mem.Allocator,

    pub fn deinit(*_) {
        for (item of _.items) {
            _.alloc.free(item);
        }
        _.alloc.free(_.items);
        _.items = _.items[0..0];
    }

    pub fn len(): usize {
        return _.items.len;
    }

    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.items.len) return null;
        return _.items[idx];
    }
}

/// Formats the exact upstream error message for a `ResolveError`.
pub fn formatResolveError(
    alloc: std.mem.Allocator,
    is_condition_err: bool,
    pkg_name: []const u8,
    specifier: []const u8,
): ([]u8)! {
    if (is_condition_err) {
        return std.fmt.allocPrint(
            alloc,
            "No known conditions for \"{s}\" specifier in \"{s}\" package",
            .{ specifier, pkg_name },
        );
    }
    return std.fmt.allocPrint(
        alloc,
        "Missing \"{s}\" specifier in \"{s}\" package",
        .{ specifier, pkg_name },
    );
}

/// Normalizes an entry specifier relative to `pkg_name` (mirrors upstream `toName(name, entry, isLegacy)`).
pub fn toName(
    alloc: std.mem.Allocator,
    pkg_name: []const u8,
    entry: []const u8,
    is_legacy: bool,
): ([]u8)! {
    if (std.mem.eql(u8, pkg_name, entry) or std.mem.eql(u8, entry, ".")) {
        return alloc.dupe(u8, ".");
    }

    let matched_pkg_prefix = false;
    let stripped: []const u8 = entry;
    if (pkg_name.len > 0 and entry.len > pkg_name.len and
        std.mem.startsWith(u8, entry, pkg_name) and entry[pkg_name.len] == '/')
    {
        matched_pkg_prefix = true;
        stripped = entry[pkg_name.len + 1 ..];
    }

    if (stripped.len > 0 and stripped[0] == '#') {
        return alloc.dupe(u8, stripped);
    }

    if (matched_pkg_prefix or !is_legacy) {
        if (std.mem.startsWith(u8, stripped, "./")) {
            return alloc.dupe(u8, stripped);
        }
        return std.fmt.allocPrint(alloc, "./{s}", .{stripped});
    }
    return alloc.dupe(u8, stripped);
}

/// Builds the active condition set from `opts` (mirrors upstream `conditions` builder).
fn buildConditionSet(
    alloc: std.mem.Allocator,
    opts: ResolveOptions,
): std.StringHashMap(void)! {
    let set = std.StringHashMap(void).init(alloc);
    errdefer set.deinit();

    try set.put("default", {});
    for (c of opts.conditions) {
        try set.put(c, {});
    }
    if (!opts.unsafe) {
        try set.put(if (opts.require) "require" else "import", {});
        try set.put(if (opts.browser) "browser" else "node", {});
    }
    return set;
}

/// Appends `val` to `out` if not already present (preserves insertion order, like JS `Set`).
fn appendUnique(alloc: std.mem.Allocator, out: *std.ArrayList([]u8), val: []const u8): void! {
    for (existing of out.items) {
        if (std.mem.eql(u8, existing, val)) return;
    }
    try out.append(alloc, try alloc.dupe(u8, val));
}

/// Recursively evaluates a conditional target value (string, array, or object) against `conditions`.
/// Mirrors upstream `loop(mapping, conditions, out)`.
fn loopTarget(
    alloc: std.mem.Allocator,
    val: std.json.Value,
    conditions: *const std.StringHashMap(void),
    out: *std.ArrayList([]u8),
): bool! {
    if (val == .null) return false;
    if (val == .string) {
        try appendUnique(alloc, out, val.string);
        return true;
    }
    if (val == .array) {
        const before = out.items.len;
        for (elem of val.array.items) {
            * = try loopTarget(alloc, elem, conditions, out);
        }
        return out.items.len > before;
    }
    if (val == .object) {
        let it = val.object.iterator();
        while (entry := it.next()) {
            const cond_key = entry.key_ptr.*;
            if (conditions.contains(cond_key)) {
                return loopTarget(alloc, entry.value_ptr.*, conditions, out);
            }
        }
    }
    return false;
}

/// Substitutes wildcard `*` (all occurrences) or appends to trailing `/` on resolved targets.
/// Mirrors upstream `inject(targets, sub)`.
fn injectSubpath(alloc: std.mem.Allocator, items: [][]u8, sub: []const u8): void! {
    for (i of 0..items.len) {
        const cur = items[i];
        if (std.mem.indexOfScalar(u8, cur, '*') != null) {
            let buf: std.ArrayList(u8) = .empty;
            errdefer buf.deinit(alloc);
            for (ch of cur) {
                if (ch == '*') {
                    try buf.appendSlice(alloc, sub);
                } else {
                    try buf.append(alloc, ch);
                }
            }
            const replaced = try buf.toOwnedSlice(alloc);
            alloc.free(cur);
            items[i] = replaced;
        } else if (cur.len > 0 and cur[cur.len - 1] == '/') {
            const joined = try std.fmt.allocPrint(alloc, "{s}{s}", .{ cur, sub });
            alloc.free(cur);
            items[i] = joined;
        }
    }
}

/// Core walker over an exports or imports object map (mirrors upstream `walk(name, mapping, entry, opts)`).
fn walkMap(
    alloc: std.mem.Allocator,
    pkg_name: []const u8,
    mapping: std.json.ObjectMap,
    entry: []const u8,
    opts: ResolveOptions,
): ResolveResult! {
    const key = try toName(alloc, pkg_name, entry, false);
    defer alloc.free(key);

    let conditions = try buildConditionSet(alloc, opts);
    defer conditions.deinit();

    let target: std.json.Value? = mapping.get(key);
    let matched_sub: ([]const u8)? = null;

    if (target == null) {
        let best_key: ([]const u8)? = null;
        let it = mapping.iterator();
        while (kv := it.next()) {
            const k = kv.key_ptr.*;
            if (bk := best_key) {
                if (k.len < bk.len) continue;
            }
            if (k.len > 0 and k[k.len - 1] == '/' and std.mem.startsWith(u8, key, k)) {
                matched_sub = key[k.len..];
                best_key = k;
            } else if (k.len > 1) {
                if (star := std.mem.indexOfScalarPos(u8, k, 1, '*')) {
                    const prefix = k[0..star];
                    const suffix = k[star + 1 ..];
                    if (key.len > prefix.len + suffix.len and
                        std.mem.startsWith(u8, key, prefix) and
                        std.mem.endsWith(u8, key, suffix))
                    {
                        matched_sub = key[prefix.len .. key.len - suffix.len];
                        best_key = k;
                    }
                }
            }
        }
        if (bk := best_key) {
            target = mapping.get(bk);
        }
    }

    const found_target = target ?? return ResolveError.MissingSpecifier;
    if (found_target == .null) {
        return ResolveError.MissingSpecifier;
    }

    let out: std.ArrayList([]u8) = .empty;
    errdefer {
        for (item of out.items) alloc.free(item);
        out.deinit(alloc);
    }

    const ok = try loopTarget(alloc, found_target, &conditions, &out);
    if (!ok or out.items.len == 0) {
        return ResolveError.NoKnownConditions;
    }

    const owned = try out.toOwnedSlice(alloc);
    if (sub := matched_sub) {
        if (sub.len > 0) {
            try injectSubpath(alloc, owned, sub);
        }
    }

    return ResolveResult{
        .items = owned,
        .alloc = alloc,
    };
}

fn getPkgName(pkg: std.json.ObjectMap): []const u8 {
    if (v := pkg.get("name")) {
        if (v == .string) return v.string;
    }
    return "";
}

/// Resolves `"exports"` from a parsed `package.json` `std.json.Value`.
/// Returns `null` if the package has no `"exports"` field.
pub fn exportsValue(
    alloc: std.mem.Allocator,
    pkg_val: std.json.Value,
    entry: ([]const u8)?,
    opts: ResolveOptions,
): (ResolveResult?)! {
    if (pkg_val != .object) return ResolveError.InvalidPackageJson;
    const pkg = pkg_val.object;
    const exp_val = pkg.get("exports") ?? return null;
    if (exp_val == .null) return null;

    const pkg_name = getPkgName(pkg);
    const target_entry = entry ?? ".";

    // Determine whether `exports` is shorthand (string, array, or condition object without `.` keys)
    let is_shorthand = true;
    if (exp_val == .object) {
        let it = exp_val.object.iterator();
        if (first := it.next()) {
            const first_key = first.key_ptr.*;
            if (first_key.len > 0 and first_key[0] == '.') {
                is_shorthand = false;
            }
        }
    }

    if (is_shorthand) {
        let wrapped = std.json.ObjectMap.init(alloc);
        defer wrapped.deinit();
        try wrapped.put(".", exp_val);
        return try walkMap(alloc, pkg_name, wrapped, target_entry, opts);
    }

    return try walkMap(alloc, pkg_name, exp_val.object, target_entry, opts);
}

/// Resolves `"imports"` from a parsed `package.json` `std.json.Value`.
/// Returns `null` if the package has no `"imports"` field.
pub fn importsValue(
    alloc: std.mem.Allocator,
    pkg_val: std.json.Value,
    entry: []const u8,
    opts: ResolveOptions,
): (ResolveResult?)! {
    if (pkg_val != .object) return ResolveError.InvalidPackageJson;
    const pkg = pkg_val.object;
    const imp_val = pkg.get("imports") ?? return null;
    if (imp_val != .object) return null;

    const pkg_name = getPkgName(pkg);
    return try walkMap(alloc, pkg_name, imp_val.object, entry, opts);
}

/// Unified `resolve(pkg, entry?, options?)` dispatching `#...` to `imports` and others to `exports`.
pub fn resolveValue(
    alloc: std.mem.Allocator,
    pkg_val: std.json.Value,
    entry: ([]const u8)?,
    opts: ResolveOptions,
): (ResolveResult?)! {
    if (pkg_val != .object) return ResolveError.InvalidPackageJson;
    const pkg_name = getPkgName(pkg_val.object);
    const norm = try toName(alloc, pkg_name, entry ?? ".", false);
    defer alloc.free(norm);

    if (norm.len > 0 and norm[0] == '#') {
        return importsValue(alloc, pkg_val, norm, opts);
    }
    return exportsValue(alloc, pkg_val, norm, opts);
}

/// Strips leading `./` or `/` and prepends `./` (mirrors upstream `"./" + t.replace(/^\.?\//, "")`).
fn normalizeLegacyPath(alloc: std.mem.Allocator, raw: []const u8): ([]u8)! {
    let s = raw;
    if (std.mem.startsWith(u8, s, "./")) {
        s = s[2..];
    } else if (std.mem.startsWith(u8, s, "/")) {
        s = s[1..];
    }
    return std.fmt.allocPrint(alloc, "./{s}", .{s});
}

/// Resolves legacy `package.json` fields (`module`, `main`, `browser`) matching upstream `legacy(pkg, opts)`.
pub fn legacyValue(
    alloc: std.mem.Allocator,
    pkg_val: std.json.Value,
    opts: LegacyOptions,
): LegacyResult! {
    if (pkg_val != .object) return ResolveError.InvalidPackageJson;
    const pkg = pkg_val.object;
    const pkg_name = getPkgName(pkg);

    let field_list: std.ArrayList([]const u8) = .empty;
    defer field_list.deinit(alloc);

    const has_browser_opt = opts.browser_mode != LegacyBrowserMode.Disabled;
    let has_browser_field = false;
    if (opts.fields.len > 0) {
        for (f of opts.fields) {
            if (std.mem.eql(u8, f, "browser")) has_browser_field = true;
        }
    }
    if (has_browser_opt and !has_browser_field) {
        try field_list.append(alloc, "browser");
    }
    if (opts.fields.len > 0) {
        for (f of opts.fields) {
            try field_list.append(alloc, f);
        }
    } else {
        try field_list.append(alloc, "module");
        try field_list.append(alloc, "main");
    }

    let browser_key: ([]u8)? = null;
    defer {
        if (bk := browser_key) alloc.free(bk);
    }
    if (opts.browser_mode == LegacyBrowserMode.Subpath) {
        browser_key = try toName(alloc, pkg_name, opts.browser_subpath, true);
    }

    for (field of field_list.items) {
        const val = pkg.get(field) ?? continue;
        if (val == .string) {
            return LegacyResult{
                .kind = LegacyKind.Path,
                .path = try normalizeLegacyPath(alloc, val.string),
                .alloc = alloc,
            };
        }
        if (val == .object and std.mem.eql(u8, field, "browser")) {
            if (bk := browser_key) {
                if (mapped := val.object.get(bk)) {
                    if (mapped == .bool and !mapped.bool) {
                        return LegacyResult{
                            .kind = LegacyKind.FalseDisabled,
                            .alloc = alloc,
                        };
                    }
                    if (mapped == .string) {
                        return LegacyResult{
                            .kind = LegacyKind.Path,
                            .path = try normalizeLegacyPath(alloc, mapped.string),
                            .alloc = alloc,
                        };
                    }
                }
                return LegacyResult{
                    .kind = LegacyKind.Path,
                    .path = try alloc.dupe(u8, bk),
                    .alloc = alloc,
                };
            }
            return LegacyResult{
                .kind = LegacyKind.BrowserObject,
                .alloc = alloc,
            };
        }
    }

    return LegacyResult{
        .kind = LegacyKind.NotFound,
        .alloc = alloc,
    };
}

/// Parses `pkg_json` text and resolves `"exports"`.
pub fn exports(
    alloc: std.mem.Allocator,
    pkg_json: []const u8,
    entry: ([]const u8)?,
    opts: ResolveOptions,
): (ResolveResult?)! {
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, pkg_json, .{}) catch {
        return ResolveError.InvalidPackageJson;
    };
    defer parsed.deinit();
    return exportsValue(alloc, parsed.value, entry, opts);
}

/// Parses `pkg_json` text and resolves `"imports"`.
pub fn imports(
    alloc: std.mem.Allocator,
    pkg_json: []const u8,
    entry: []const u8,
    opts: ResolveOptions,
): (ResolveResult?)! {
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, pkg_json, .{}) catch {
        return ResolveError.InvalidPackageJson;
    };
    defer parsed.deinit();
    return importsValue(alloc, parsed.value, entry, opts);
}

/// Parses `pkg_json` text and resolves `"imports"` (for `#...`) or `"exports"`.
pub fn resolve(
    alloc: std.mem.Allocator,
    pkg_json: []const u8,
    entry: ([]const u8)?,
    opts: ResolveOptions,
): (ResolveResult?)! {
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, pkg_json, .{}) catch {
        return ResolveError.InvalidPackageJson;
    };
    defer parsed.deinit();
    return resolveValue(alloc, parsed.value, entry, opts);
}

/// Parses `pkg_json` text and resolves legacy fields (`module`, `main`, `browser`).
pub fn legacy(
    alloc: std.mem.Allocator,
    pkg_json: []const u8,
    opts: LegacyOptions,
): LegacyResult! {
    let parsed = std.json.parseFromSlice(std.json.Value, alloc, pkg_json, .{}) catch {
        return ResolveError.InvalidPackageJson;
    };
    defer parsed.deinit();
    return legacyValue(alloc, parsed.value, opts);
}

export {
    ResolveError,
    ResolveOptions,
    LegacyBrowserMode,
    LegacyOptions,
    LegacyKind,
    LegacyResult,
    ResolveResult,
    formatResolveError,
    toName,
    exportsValue,
    importsValue,
    resolveValue,
    legacyValue,
    exports,
    imports,
    resolve,
    legacy,
};
