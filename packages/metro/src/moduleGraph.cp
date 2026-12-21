// packages/metro/src/moduleGraph.cp — ModuleGraph/worker implementation
// Ports:
//   - src/ModuleGraph/worker/collectDependencies.js
//   - src/ModuleGraph/worker/generateImportNames.js
//   - src/ModuleGraph/worker/importLocationsPlugin.js
//   - src/ModuleGraph/worker/JsFileWrapping.js
//   - src/ModuleGraph/worker/traverseFile.js
//   - src/ModuleGraph/worker/visitDependencyUses.js
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import { appendJsonString } from "../../metro-source-map/src/index.cp";
import {
    MetroError,
    AsyncDepType,
    RequireContextMode,
    RequireContextParams,
    SourceLocation,
    parseRequireContextMode,
} from "./types.cp";

// ---------------------------------------------------------------------------
// generateImportNames.js — Picks non-colliding $$_IMPORT_DEFAULT / $$_IMPORT_ALL names
// ---------------------------------------------------------------------------

pub struct ImportNames {
    pub import_default: []const u8 = "$$_IMPORT_DEFAULT",
    pub import_all: []const u8 = "$$_IMPORT_ALL",
}

pub fn generateImportNames(allocator: std.mem.Allocator, source: []const u8): !ImportNames {
    let suffix: usize = 0;
    let default_name: []u8 = try unsafe { allocator.dupe(u8, "$$_IMPORT_DEFAULT") };
    let all_name: []u8 = try unsafe { allocator.dupe(u8, "$$_IMPORT_ALL") };

    while (std.mem.indexOf(u8, source, default_name) != null ||
        std.mem.indexOf(u8, source, all_name) != null)
    {
        unsafe { allocator.free(default_name); }
        unsafe { allocator.free(all_name); }
        suffix += 1;
        default_name = try std.fmt.allocPrint(allocator, "$$_IMPORT_DEFAULT_{d}", .{suffix});
        all_name = try std.fmt.allocPrint(allocator, "$$_IMPORT_ALL_{d}", .{suffix});
    }

    return ImportNames{
        import_default: default_name,
        import_all: all_name,
    };
}

// ---------------------------------------------------------------------------
// importLocationsPlugin.js — Tracks static ESM import/export source locations
// ---------------------------------------------------------------------------

pub struct ImportLocationRecord {
    pub specifier: []const u8 = "",
    pub line: u32 = 1,
    pub column: u32 = 0,
    pub is_export_from: bool = false,
}

pub fn collectImportLocations(
    allocator: std.mem.Allocator,
    source: []const u8,
): !std.ArrayListUnmanaged(ImportLocationRecord) {
    let out = std.ArrayListUnmanaged(ImportLocationRecord).empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    let line: u32 = 1;
    let line_start: usize = 0;

    while (i < source.len) {
        const c = source[i];
        if (c == '\n') {
            line += 1;
            line_start = i + 1;
            i += 1;
            continue;
        }
        if (c == '/' && i + 1 < source.len && source[i + 1] == '/') {
            while (i < source.len && source[i] != '\n') { i += 1; }
            continue;
        }
        if (c == '/' && i + 1 < source.len && source[i + 1] == '*') {
            i += 2;
            while (i + 1 < source.len && !(source[i] == '*' && source[i + 1] == '/')) {
                if (source[i] == '\n') { line += 1; line_start = i + 1; }
                i += 1;
            }
            if (i + 1 < source.len) { i += 2; }
            continue;
        }
        if (c == '"' || c == '\'' || c == '`') {
            const next = skipJsString(source, i, &line, &line_start);
            i = next;
            continue;
        }

        if (isWordAt(source, i, "import") || isWordAt(source, i, "export")) {
            const is_export = source[i] == 'e';
            const kw_line = line;
            const kw_col: u32 = @intCast(i - line_start);
            let j = i + 6;
            while (j < source.len && isWs(source[j])) {
                if (source[j] == '\n') { line += 1; line_start = j + 1; }
                j += 1;
            }
            // Side-effect import: `import "mod"`
            if (!is_export && j < source.len && (source[j] == '"' || source[j] == '\'')) {
                if (lit := readJsStringLiteral(source, j)) {
                    try out.append(allocator, ImportLocationRecord{
                        specifier: lit.value,
                        line: kw_line,
                        column: kw_col,
                        is_export_from: false,
                    });
                    i = lit.end_pos;
                    continue;
                }
            }
            // Scan until `;` or `\n` for `from "..."`
            let k = j;
            while (k < source.len && source[k] != ';' && source[k] != '\n') {
                if (isWordAt(source, k, "from")) {
                    let s = k + 4;
                    while (s < source.len && (source[s] == ' ' || source[s] == '\t')) { s += 1; }
                    if (s < source.len && (source[s] == '"' || source[s] == '\'')) {
                        if (lit := readJsStringLiteral(source, s)) {
                            try out.append(allocator, ImportLocationRecord{
                                specifier: lit.value,
                                line: kw_line,
                                column: kw_col,
                                is_export_from: is_export,
                            });
                            k = lit.end_pos;
                            break;
                        }
                    }
                }
                k += 1;
            }
            i = k;
            continue;
        }
        i += 1;
    }

    return out;
}

// ---------------------------------------------------------------------------
// JsFileWrapping.js — Wraps modules, polyfills, and JSON files for Metro runtime
// ---------------------------------------------------------------------------

pub const WRAP_GLOBAL_PARAM: []const u8 = "global";
pub const WRAP_REQUIRE_PARAM: []const u8 = "require";
pub const WRAP_IMPORT_DEFAULT_PARAM: []const u8 = "_$$_IMPORT_DEFAULT";
pub const WRAP_IMPORT_ALL_PARAM: []const u8 = "_$$_IMPORT_ALL";
pub const WRAP_MODULE_PARAM: []const u8 = "module";
pub const WRAP_EXPORTS_PARAM: []const u8 = "exports";
pub const WRAP_DEP_MAP_PARAM: []const u8 = "dependencyMap";

pub struct WrapModuleOptions {
    pub import_default_name: []const u8 = WRAP_IMPORT_DEFAULT_PARAM,
    pub import_all_name: []const u8 = WRAP_IMPORT_ALL_PARAM,
    pub dependency_map_name: []const u8 = WRAP_DEP_MAP_PARAM,
    pub global_prefix: []const u8 = "",
    pub skip_wrapper: bool = false,
}

pub struct WrappedModuleResult {
    pub code: []u8 = &.{},
    pub require_param: []const u8 = WRAP_REQUIRE_PARAM,
    pub import_default_param: []const u8 = WRAP_IMPORT_DEFAULT_PARAM,
    pub import_all_param: []const u8 = WRAP_IMPORT_ALL_PARAM,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.code.len > 0) {
            unsafe { allocator.free(_.code); }
            _.code = &.{};
        }
    }
}

pub fn wrapJsModule(
    allocator: std.mem.Allocator,
    body_code: []const u8,
    options: WrapModuleOptions,
): !WrappedModuleResult {
    if (options.skip_wrapper) {
        return WrappedModuleResult{
            code: try unsafe { allocator.dupe(u8, body_code) },
            require_param: WRAP_REQUIRE_PARAM,
            import_default_param: options.import_default_name,
            import_all_param: options.import_all_name,
        };
    }

    const wrapped = try std.fmt.allocPrint(
        allocator,
        "{s}__d(function ({s}, {s}, {s}, {s}, {s}, {s}, {s}) {{\n{s}\n}});",
        .{
            options.global_prefix,
            WRAP_GLOBAL_PARAM,
            WRAP_REQUIRE_PARAM,
            options.import_default_name,
            options.import_all_name,
            WRAP_MODULE_PARAM,
            WRAP_EXPORTS_PARAM,
            options.dependency_map_name,
            body_code,
        },
    );
    return WrappedModuleResult{
        code: wrapped,
        require_param: WRAP_REQUIRE_PARAM,
        import_default_param: options.import_default_name,
        import_all_param: options.import_all_name,
    };
}

pub fn wrapJsPolyfill(allocator: std.mem.Allocator, body_code: []const u8): ![]u8 {
    return try std.fmt.allocPrint(
        allocator,
        "(function (global) {{\n{s}\n}})('undefined' !== typeof globalThis ? globalThis : 'undefined' !== typeof global ? global : 'undefined' !== typeof window ? window : this);",
        .{body_code},
    );
}

pub fn wrapJsonModule(
    allocator: std.mem.Allocator,
    json_source: []const u8,
    global_prefix: []const u8,
): ![]u8 {
    const trimmed = std.mem.trim(u8, json_source, " \t\r\n");
    return try std.fmt.allocPrint(
        allocator,
        "{s}__d(function(global, require, _importDefault, _importAll, module, exports, dependencyMap) {{\nmodule.exports = {s};\n}});",
        .{ global_prefix, trimmed },
    );
}

// ---------------------------------------------------------------------------
// collectDependencies.js — Scans JS/TS modules for require/import/import()/require.context/resolveWeak
// and rewrites dependency references to dependencyMap[index]
// ---------------------------------------------------------------------------

pub struct CollectDependenciesOptions {
    pub async_require_module_path: []const u8 = "metro-runtime/src/modules/asyncRequire",
    pub dependency_map_name: []const u8 = "_dependencyMap",
    pub allow_optional_dependencies: bool = false,
    pub unstable_allow_require_context: bool = false,
    pub keep_require_names: bool = true,
    pub inlineable_calls: []const []const u8 = &.{},
    pub dynamic_requires_reject: bool = false,
}

pub struct CollectedDependency {
    pub name: []const u8 = "",
    pub key: []const u8 = "",
    pub index: usize = 0,
    pub async_type: AsyncDepType = AsyncDepType.None,
    pub is_esm_import: bool = false,
    pub is_optional: bool = false,
    pub context_params: RequireContextParams? = null,
    pub locs: std.ArrayListUnmanaged(SourceLocation) = std.ArrayListUnmanaged(SourceLocation).empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.locs.deinit(allocator);
    }
}

pub struct CollectDependenciesResult {
    pub code: []u8 = &.{},
    pub dependencies: std.ArrayListUnmanaged(CollectedDependency) = std.ArrayListUnmanaged(CollectedDependency).empty,
    pub dependency_map_name: []const u8 = "_dependencyMap",

    pub static fn init(dep_map_name: []const u8): CollectDependenciesResult {
        return CollectDependenciesResult{
            code: &.{},
            dependencies: std.ArrayListUnmanaged(CollectedDependency).empty,
            dependency_map_name: dep_map_name,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.code.len > 0) {
            unsafe { allocator.free(_.code); }
            _.code = &.{};
        }
        let i: usize = 0;
        while (i < _.dependencies.items.len) : (i += 1) {
            _.dependencies.items[i].deinit(allocator);
        }
        _.dependencies.deinit(allocator);
    }
}

struct StringLiteralSpan {
    value: []const u8,
    end_pos: usize,
}

fn isIdentStart(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || c == '$';
}

fn isIdentChar(c: u8): bool {
    return isIdentStart(c) || (c >= '0' && c <= '9');
}

fn isWs(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isWordAt(src: []const u8, pos: usize, word: []const u8): bool {
    if (pos + word.len > src.len) { return false; }
    if (!std.mem.eql(u8, src[pos .. pos + word.len], word)) { return false; }
    if (pos > 0 && (isIdentChar(src[pos - 1]) || src[pos - 1] == '.')) { return false; }
    if (pos + word.len < src.len && isIdentChar(src[pos + word.len])) { return false; }
    return true;
}

fn skipJsString(src: []const u8, start: usize, line: *u32, line_start: *usize): usize {
    const quote = src[start];
    let i = start + 1;
    while (i < src.len) : (i += 1) {
        if (src[i] == '\\' && i + 1 < src.len) {
            if (src[i + 1] == '\n') { line.* += 1; line_start.* = i + 2; }
            i += 1;
            continue;
        }
        if (src[i] == '\n') {
            line.* += 1;
            line_start.* = i + 1;
        }
        if (src[i] == quote) {
            return i + 1;
        }
    }
    return src.len;
}

fn readJsStringLiteral(src: []const u8, start: usize): StringLiteralSpan? {
    if (start >= src.len) { return null; }
    const quote = src[start];
    if (quote != '"' && quote != '\'') { return null; }
    let i = start + 1;
    while (i < src.len) : (i += 1) {
        if (src[i] == '\\' && i + 1 < src.len) {
            i += 1;
            continue;
        }
        if (src[i] == quote) {
            return StringLiteralSpan{
                value: src[start + 1 .. i],
                end_pos: i + 1,
            };
        }
    }
    return null;
}

fn findOrInsertDependency(
    allocator: std.mem.Allocator,
    deps: *std.ArrayListUnmanaged(CollectedDependency),
    name: []const u8,
    async_type: AsyncDepType,
    is_esm: bool,
    is_optional: bool,
    ctx_params: RequireContextParams?,
    loc: SourceLocation,
): !usize {
    let idx: usize = 0;
    for (d of deps.items) {
        if (strEq(d.name, name) && d.async_type == async_type && (d.context_params == null) == (ctx_params == null)) {
            try deps.items[idx].locs.append(allocator, loc);
            if (is_esm) { deps.items[idx].is_esm_import = true; }
            return idx;
        }
        idx += 1;
    }
    const new_idx = deps.items.len;
    let dep = CollectedDependency{
        name: try unsafe { allocator.dupe(u8, name) },
        key: try unsafe { allocator.dupe(u8, name) },
        index: new_idx,
        async_type: async_type,
        is_esm_import: is_esm,
        is_optional: is_optional,
        context_params: ctx_params,
        locs: std.ArrayListUnmanaged(SourceLocation).empty,
    };
    try dep.locs.append(allocator, loc);
    try deps.append(allocator, dep);
    return new_idx;
}

/// Collect all dependencies from JS/TS source and rewrite `require("x")` -> `require(_dependencyMap[i], "x")`.
/// Port of `src/ModuleGraph/worker/collectDependencies.js`.
pub fn collectDependencies(
    allocator: std.mem.Allocator,
    source: []const u8,
    options: CollectDependenciesOptions,
): !CollectDependenciesResult {
    let result = CollectDependenciesResult.init(options.dependency_map_name);
    errdefer result.deinit(allocator);

    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    let line: u32 = 1;
    let line_start: usize = 0;
    let has_async_import = false;

    while (i < source.len) {
        const c = source[i];
        if (c == '\n') {
            try out.appendByte(c);
            line += 1;
            line_start = i + 1;
            i += 1;
            continue;
        }

        // Preserve line comments
        if (c == '/' && i + 1 < source.len && source[i + 1] == '/') {
            const start = i;
            while (i < source.len && source[i] != '\n') { i += 1; }
            try out.appendSlice(source[start..i]);
            continue;
        }

        // Preserve block comments
        if (c == '/' && i + 1 < source.len && source[i + 1] == '*') {
            const start = i;
            i += 2;
            while (i + 1 < source.len && !(source[i] == '*' && source[i + 1] == '/')) {
                if (source[i] == '\n') { line += 1; line_start = i + 1; }
                i += 1;
            }
            if (i + 1 < source.len) { i += 2; }
            try out.appendSlice(source[start..i]);
            continue;
        }

        // Preserve string literals
        if (c == '"' || c == '\'' || c == '`') {
            const start = i;
            i = skipJsString(source, i, &line, &line_start);
            try out.appendSlice(source[start..i]);
            continue;
        }

        // Handle `require(...)`, `require.resolveWeak(...)`, `require.context(...)`
        if (isWordAt(source, i, "require")) {
            const call_col: u32 = @intCast(i - line_start);
            let j = i + 7;
            while (j < source.len && (source[j] == ' ' || source[j] == '\t')) { j += 1; }

            // require.resolveWeak("...")
            if (j < source.len && source[j] == '.') {
                if (std.mem.startsWith(u8, source[j..], ".resolveWeak")) {
                    let k = j + ".resolveWeak".len;
                    while (k < source.len && isWs(source[k])) { k += 1; }
                    if (k < source.len && source[k] == '(') {
                        k += 1;
                        while (k < source.len && isWs(source[k])) { k += 1; }
                        if (lit := readJsStringLiteral(source, k)) {
                            let close = lit.end_pos;
                            while (close < source.len && isWs(source[close])) { close += 1; }
                            if (close < source.len && source[close] == ')') {
                                const dep_idx = try findOrInsertDependency(
                                    allocator,
                                    &result.dependencies,
                                    lit.value,
                                    AsyncDepType.Weak,
                                    false,
                                    false,
                                    null,
                                    SourceLocation{ start_line: line, start_column: call_col, end_line: line, end_column: call_col },
                                );
                                const repl = try std.fmt.allocPrint(allocator, "{s}[{d}]", .{ options.dependency_map_name, dep_idx });
                                defer { unsafe { allocator.free(repl); } }
                                try out.appendSlice(repl);
                                i = close + 1;
                                continue;
                            }
                        }
                    }
                } else if (options.unstable_allow_require_context && std.mem.startsWith(u8, source[j..], ".context")) {
                    let k = j + ".context".len;
                    while (k < source.len && isWs(source[k])) { k += 1; }
                    if (k < source.len && source[k] == '(') {
                        k += 1;
                        while (k < source.len && isWs(source[k])) { k += 1; }
                        if (lit := readJsStringLiteral(source, k)) {
                            // Find closing `)` of require.context(dir, recursive?, regex?, mode?)
                            let close = lit.end_pos;
                            while (close < source.len && source[close] != ')') { close += 1; }
                            if (close < source.len) {
                                const extra_args = source[lit.end_pos..close];
                                let ctx_params = RequireContextParams{};
                                if (std.mem.indexOf(u8, extra_args, "false") != null) {
                                    ctx_params.recursive = false;
                                }
                                if (std.mem.indexOf(u8, extra_args, "eager") != null) {
                                    ctx_params.mode = RequireContextMode.Eager;
                                } else if (std.mem.indexOf(u8, extra_args, "lazy-once") != null) {
                                    ctx_params.mode = RequireContextMode.LazyOnce;
                                } else if (std.mem.indexOf(u8, extra_args, "lazy") != null) {
                                    ctx_params.mode = RequireContextMode.Lazy;
                                }
                                const dep_idx = try findOrInsertDependency(
                                    allocator,
                                    &result.dependencies,
                                    lit.value,
                                    AsyncDepType.None,
                                    false,
                                    false,
                                    ctx_params,
                                    SourceLocation{ start_line: line, start_column: call_col, end_line: line, end_column: call_col },
                                );
                                const repl = try std.fmt.allocPrint(allocator, "require({s}[{d}])", .{ options.dependency_map_name, dep_idx });
                                defer { unsafe { allocator.free(repl); } }
                                try out.appendSlice(repl);
                                i = close + 1;
                                continue;
                            }
                        }
                    }
                }
            }

            // Standard `require("specifier")`
            if (j < source.len && source[j] == '(') {
                let k = j + 1;
                while (k < source.len && isWs(source[k])) { k += 1; }
                if (lit := readJsStringLiteral(source, k)) {
                    let close = lit.end_pos;
                    while (close < source.len && isWs(source[close])) { close += 1; }
                    if (close < source.len && source[close] == ')') {
                        const dep_idx = try findOrInsertDependency(
                            allocator,
                            &result.dependencies,
                            lit.value,
                            AsyncDepType.None,
                            false,
                            options.allow_optional_dependencies,
                            null,
                            SourceLocation{ start_line: line, start_column: call_col, end_line: line, end_column: call_col },
                        );
                        if (options.keep_require_names) {
                            const repl = try std.fmt.allocPrint(
                                allocator,
                                "require({s}[{d}], \"{s}\")",
                                .{ options.dependency_map_name, dep_idx, lit.value },
                            );
                            defer { unsafe { allocator.free(repl); } }
                            try out.appendSlice(repl);
                        } else {
                            const repl = try std.fmt.allocPrint(
                                allocator,
                                "require({s}[{d}])",
                                .{ options.dependency_map_name, dep_idx },
                            );
                            defer { unsafe { allocator.free(repl); } }
                            try out.appendSlice(repl);
                        }
                        i = close + 1;
                        continue;
                    }
                } else if (options.dynamic_requires_reject) {
                    return MetroError.InvalidRequireCall;
                }
            }
        }

        // Handle dynamic `import("specifier")`
        if (isWordAt(source, i, "import")) {
            const call_col: u32 = @intCast(i - line_start);
            let j = i + 6;
            while (j < source.len && (source[j] == ' ' || source[j] == '\t')) { j += 1; }
            if (j < source.len && source[j] == '(') {
                let k = j + 1;
                while (k < source.len && isWs(source[k])) { k += 1; }
                if (lit := readJsStringLiteral(source, k)) {
                    let close = lit.end_pos;
                    while (close < source.len && isWs(source[close])) { close += 1; }
                    if (close < source.len && source[close] == ')') {
                        has_async_import = true;
                        const dep_idx = try findOrInsertDependency(
                            allocator,
                            &result.dependencies,
                            lit.value,
                            AsyncDepType.Async,
                            true,
                            false,
                            null,
                            SourceLocation{ start_line: line, start_column: call_col, end_line: line, end_column: call_col },
                        );
                        const repl = try std.fmt.allocPrint(
                            allocator,
                            "require({s}[{d}])({s}[{d}])",
                            .{ options.dependency_map_name, dep_idx, options.dependency_map_name, dep_idx },
                        );
                        defer { unsafe { allocator.free(repl); } }
                        try out.appendSlice(repl);
                        i = close + 1;
                        continue;
                    }
                }
            }
        }

        try out.appendByte(c);
        i += 1;
    }

    // Also record static ESM import/export-from dependencies
    let esm_locs = try collectImportLocations(allocator, source);
    defer esm_locs.deinit(allocator);
    for (rec of esm_locs.items) {
        * = try findOrInsertDependency(
            allocator,
            &result.dependencies,
            rec.specifier,
            AsyncDepType.None,
            true,
            false,
            null,
            SourceLocation{ start_line: rec.line, start_column: rec.column, end_line: rec.line, end_column: rec.column },
        );
    }

    // If dynamic import() was used, add asyncRequireModulePath dependency
    if (has_async_import && options.async_require_module_path.len > 0) {
        * = try findOrInsertDependency(
            allocator,
            &result.dependencies,
            options.async_require_module_path,
            AsyncDepType.None,
            false,
            false,
            null,
            SourceLocation{},
        );
    }

    result.code = try out.toOwnedSlice(allocator);
    return result;
}

// ---------------------------------------------------------------------------
// visitDependencyUses.js & traverseFile.js — Analyzes how imported bindings are used
// ---------------------------------------------------------------------------

pub struct DependencyUsageInfo {
    pub local_binding: []const u8 = "",
    pub specifier: []const u8 = "",
    pub property_accesses: std.ArrayListUnmanaged([]const u8) = std.ArrayListUnmanaged([]const u8).empty,
    pub escapes_scope: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.property_accesses.deinit(allocator);
    }
}

/// Analyze simple `const X = require("mod")` bindings and collect member accesses `X.prop`.
pub fn visitDependencyUses(
    allocator: std.mem.Allocator,
    source: []const u8,
): !std.ArrayListUnmanaged(DependencyUsageInfo) {
    let usages = std.ArrayListUnmanaged(DependencyUsageInfo).empty;
    errdefer usages.deinit(allocator);

    let line_it = std.mem.splitScalar(u8, source, '\n');
    while (raw_line := line_it.next()) {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        let rest: ([]const u8)? = null;
        if (std.mem.startsWith(u8, line, "const ")) {
            rest = line["const ".len..];
        } else if (std.mem.startsWith(u8, line, "var ")) {
            rest = line["var ".len..];
        } else if (std.mem.startsWith(u8, line, "let ")) {
            rest = line["let ".len..];
        }
        if (r := rest) {
            if (eq := std.mem.indexOfScalar(u8, r, '=')) {
                const lhs = std.mem.trim(u8, r[0..eq], " \t");
                const rhs = std.mem.trim(u8, r[eq + 1 ..], " \t;");
                if (lhs.len > 0 && isIdentStart(lhs[0]) && std.mem.startsWith(u8, rhs, "require(")) {
                    if (lit := readJsStringLiteral(rhs, "require(".len)) {
                        let info = DependencyUsageInfo{
                            local_binding: try unsafe { allocator.dupe(u8, lhs) },
                            specifier: try unsafe { allocator.dupe(u8, lit.value) },
                            property_accesses: std.ArrayListUnmanaged([]const u8).empty,
                            escapes_scope: false,
                        };
                        // Find `<lhs>.<prop>` occurrences across source
                        const needle = try std.fmt.allocPrint(allocator, "{s}.", .{lhs});
                        defer { unsafe { allocator.free(needle); } }
                        let pos: usize = 0;
                        while (pos < source.len) {
                            const hit = std.mem.indexOfPos(u8, source, pos, needle) ?? break;
                            if (hit == 0 || !isIdentChar(source[hit - 1])) {
                                const p_start = hit + needle.len;
                                let p_end = p_start;
                                while (p_end < source.len && isIdentChar(source[p_end])) { p_end += 1; }
                                if (p_end > p_start) {
                                    const prop = source[p_start..p_end];
                                    let dup = false;
                                    for (existing of info.property_accesses.items) {
                                        if (strEq(existing, prop)) { dup = true; break; }
                                    }
                                    if (!dup) {
                                        try info.property_accesses.append(allocator, try unsafe { allocator.dupe(u8, prop) });
                                    }
                                }
                            }
                            pos = hit + needle.len;
                        }
                        try usages.append(allocator, info);
                    }
                }
            }
        }
    }

    return usages;
}
