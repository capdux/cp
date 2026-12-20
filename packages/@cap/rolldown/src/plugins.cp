// Source: @cap/rolldown pure-CP plugin pipeline, alias resolver, asset queries, manualChunks & CSS extractor
// License: MIT

const std = @import("std");

pub err PluginPipelineError {
    OutOfMemory,
}

// ---------------------------------------------------------------------------
// 1. Alias resolution (@openclaw/* -> /abs/path/src/*)
// ---------------------------------------------------------------------------

pub struct AliasEntry {
    find: []const u8,
    replacement: []const u8,
}

/// Resolve a module specifier against an ordered list of alias entries.
/// Supports wildcard suffix (`@openclaw/*` -> `/abs/src/*`), exact match, and directory prefix match.
/// Returns `null` if no alias matches; otherwise caller owns the returned slice.
pub fn resolveAliasPath(
    alloc: std.mem.Allocator,
    specifier: []const u8,
    aliases: []const AliasEntry,
): (([]u8)?)! {
    for (entry in aliases) {
        if (entry.find.len == 0) {
            continue;
        }
        // Wildcard suffix: "@openclaw/*" -> "/abs/path/src/*"
        if (entry.find[entry.find.len - 1] == '*') {
            const prefix = entry.find[0..entry.find.len - 1];
            if (std.mem.startsWith(u8, specifier, prefix)) {
                const rest = specifier[prefix.len..];
                const rep_base = if (entry.replacement.len > 0 && entry.replacement[entry.replacement.len - 1] == '*')
                    entry.replacement[0..entry.replacement.len - 1]
                else
                    entry.replacement;
                return std.fmt.allocPrint(alloc, "{s}{s}", .{ rep_base, rest }) catch return PluginPipelineError.OutOfMemory;
            }
            continue;
        }
        // Exact match
        if (std.mem.eql(u8, specifier, entry.find)) {
            return alloc.dupe(u8, entry.replacement) catch return PluginPipelineError.OutOfMemory;
        }
        // Directory prefix match: "@openclaw" matches "@openclaw/foo.js"
        if (std.mem.startsWith(u8, specifier, entry.find) &&
            specifier.len > entry.find.len &&
            specifier[entry.find.len] == '/')
        {
            const rest = specifier[entry.find.len..];
            return std.fmt.allocPrint(alloc, "{s}{s}", .{ entry.replacement, rest }) catch return PluginPipelineError.OutOfMemory;
        }
    }
    return null;
}

// ---------------------------------------------------------------------------
// 2. Asset query parsing & module transformation (?raw, ?url, ?inline)
// ---------------------------------------------------------------------------

pub enum AssetQueryKind {
    None,
    Raw,
    Url,
    Inline,
}

pub struct ParsedAssetQuery {
    base_path: []const u8,
    kind: AssetQueryKind,
}

/// Parse Vite/Rolldown-style asset query suffixes (`?raw`, `?url`, `?inline`).
pub fn parseAssetQuery(specifier: []const u8): ParsedAssetQuery {
    const q_pos = std.mem.indexOfScalar(u8, specifier, '?');
    if (idx := q_pos) {
        const base_path = specifier[0..idx];
        const query = specifier[idx + 1..];
        let it = std.mem.splitScalar(u8, query, '&');
        while (part := it.next()) {
            if (std.mem.eql(u8, part, "raw")) {
                return ParsedAssetQuery{ base_path: base_path, kind: AssetQueryKind.Raw };
            }
            if (std.mem.eql(u8, part, "url")) {
                return ParsedAssetQuery{ base_path: base_path, kind: AssetQueryKind.Url };
            }
            if (std.mem.eql(u8, part, "inline")) {
                return ParsedAssetQuery{ base_path: base_path, kind: AssetQueryKind.Inline };
            }
        }
        return ParsedAssetQuery{ base_path: base_path, kind: AssetQueryKind.None };
    }
    return ParsedAssetQuery{ base_path: specifier, kind: AssetQueryKind.None };
}

pub fn guessAssetMimeType(path: []const u8): []const u8 {
    if (std.mem.endsWith(u8, path, ".svg")) return "image/svg+xml";
    if (std.mem.endsWith(u8, path, ".png")) return "image/png";
    if (std.mem.endsWith(u8, path, ".jpg") || std.mem.endsWith(u8, path, ".jpeg")) return "image/jpeg";
    if (std.mem.endsWith(u8, path, ".webp")) return "image/webp";
    if (std.mem.endsWith(u8, path, ".gif")) return "image/gif";
    if (std.mem.endsWith(u8, path, ".ico")) return "image/x-icon";
    if (std.mem.endsWith(u8, path, ".css")) return "text/css";
    if (std.mem.endsWith(u8, path, ".js") || std.mem.endsWith(u8, path, ".mjs")) return "text/javascript";
    if (std.mem.endsWith(u8, path, ".json")) return "application/json";
    if (std.mem.endsWith(u8, path, ".wasm")) return "application/wasm";
    if (std.mem.endsWith(u8, path, ".woff2")) return "font/woff2";
    if (std.mem.endsWith(u8, path, ".woff")) return "font/woff";
    if (std.mem.endsWith(u8, path, ".txt") || std.mem.endsWith(u8, path, ".md")) return "text/plain";
    return "application/octet-stream";
}

fn fnv1a32(data: []const u8): u32 {
    let h: u32 = 2166136261;
    for (b in data) {
        h = (h ^ @as(u32, b)) *% 16777619;
    }
    return h;
}

fn appendJsonEscaped(out: *std.ArrayList(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    out.append(alloc, '"') catch return PluginPipelineError.OutOfMemory;
    for (b in s) {
        switch (b) {
            '"' => out.appendSlice(alloc, "\\\"") catch return PluginPipelineError.OutOfMemory,
            '\\' => out.appendSlice(alloc, "\\\\") catch return PluginPipelineError.OutOfMemory,
            '\n' => out.appendSlice(alloc, "\\n") catch return PluginPipelineError.OutOfMemory,
            '\r' => out.appendSlice(alloc, "\\r") catch return PluginPipelineError.OutOfMemory,
            '\t' => out.appendSlice(alloc, "\\t") catch return PluginPipelineError.OutOfMemory,
            else => {
                if (b < 0x20) {
                    const hex = std.fmt.allocPrint(alloc, "\\u{x:0>4}", .{b}) catch return PluginPipelineError.OutOfMemory;
                    defer alloc.free(hex);
                    out.appendSlice(alloc, hex) catch return PluginPipelineError.OutOfMemory;
                } else {
                    out.append(alloc, b) catch return PluginPipelineError.OutOfMemory;
                }
            },
        }
    }
    out.append(alloc, '"') catch return PluginPipelineError.OutOfMemory;
}

/// Transform raw asset bytes into an ES module according to `AssetQueryKind`:
/// - `Raw`:    `export default "<escaped-string>";\n`
/// - `Inline`: `export default "data:<mime>;base64,<encoded>";\n`
/// - `Url`:    `export default "/assets/<stem>-<hash8><ext>";\n`
/// - `None`:   returns a copy of `content` unchanged.
/// Caller owns the returned slice.
pub fn transformAssetModule(
    alloc: std.mem.Allocator,
    kind: AssetQueryKind,
    path: []const u8,
    content: []const u8,
): ([]u8)! {
    switch (kind) {
        .None => {
            return alloc.dupe(u8, content) catch return PluginPipelineError.OutOfMemory;
        },
        .Raw => {
            let out: std.ArrayList(u8) = .empty;
            errdefer out.deinit(alloc);
            out.appendSlice(alloc, "export default ") catch return PluginPipelineError.OutOfMemory;
            appendJsonEscaped(&out, alloc, content)?;
            out.appendSlice(alloc, ";\n") catch return PluginPipelineError.OutOfMemory;
            return out.toOwnedSlice(alloc) catch return PluginPipelineError.OutOfMemory;
        },
        .Inline => {
            const mime = guessAssetMimeType(path);
            const enc_len = std.base64.standard.Encoder.calcSize(content.len);
            const b64_buf = alloc.alloc(u8, enc_len) catch return PluginPipelineError.OutOfMemory;
            defer alloc.free(b64_buf);
            const encoded = std.base64.standard.Encoder.encode(b64_buf, content);
            return std.fmt.allocPrint(
                alloc,
                "export default \"data:{s};base64,{s}\";\n",
                .{ mime, encoded },
            ) catch return PluginPipelineError.OutOfMemory;
        },
        .Url => {
            const hash = fnv1a32(content);
            // Extract basename
            let base = path;
            if (slash := std.mem.lastIndexOfScalar(u8, base, '/')) {
                base = base[slash + 1..];
            }
            if (bslash := std.mem.lastIndexOfScalar(u8, base, '\\')) {
                base = base[bslash + 1..];
            }
            let stem = base;
            let ext: []const u8 = "";
            if (dot := std.mem.lastIndexOfScalar(u8, base, '.')) {
                if (dot > 0) {
                    stem = base[0..dot];
                    ext = base[dot..];
                }
            }
            return std.fmt.allocPrint(
                alloc,
                "export default \"/assets/{s}-{x:0>8}{s}\";\n",
                .{ stem, hash, ext },
            ) catch return PluginPipelineError.OutOfMemory;
        },
    }
}

// ---------------------------------------------------------------------------
// 3. Manual chunk code-splitting rules (manualChunks)
// ---------------------------------------------------------------------------

pub struct ManualChunkRule {
    chunk_name: []const u8,
    pattern: []const u8,
}

fn matchPattern(text: []const u8, pattern: []const u8): bool {
    if (pattern.len == 0) return false;
    // Wildcard prefix/suffix: "*foo*" or "prefix*" or "*suffix"
    const starts_star = pattern[0] == '*';
    const ends_star = pattern[pattern.len - 1] == '*';
    if (starts_star && ends_star) {
        if (pattern.len <= 2) return true;
        return std.mem.indexOf(u8, text, pattern[1..pattern.len - 1]) != null;
    }
    if (ends_star) {
        const prefix = pattern[0..pattern.len - 1];
        return std.mem.startsWith(u8, text, prefix) || std.mem.indexOf(u8, text, prefix) != null;
    }
    if (starts_star) {
        const suffix = pattern[1..];
        return std.mem.endsWith(u8, text, suffix);
    }
    // Default: substring match (covers "node_modules/lit", "@openclaw/ui", etc.)
    return std.mem.indexOf(u8, text, pattern) != null;
}

/// Assign a module ID to a named manual chunk using an ordered rule table.
/// Returns the first matching `chunk_name`, or `null` if no rule matches.
pub fn assignManualChunk(module_id: []const u8, rules: []const ManualChunkRule): ([]const u8)? {
    for (rule in rules) {
        if (matchPattern(module_id, rule.pattern)) {
            return rule.chunk_name;
        }
    }
    return null;
}

// ---------------------------------------------------------------------------
// 4. CSS extraction collector
// ---------------------------------------------------------------------------

pub struct CssModuleEntry {
    module_id: []u8,
    css: []u8,
}

pub struct CssExtractCollector {
    alloc: std.mem.Allocator,
    entries: std.ArrayList(CssModuleEntry),

    pub static fn init(alloc: std.mem.Allocator): CssExtractCollector {
        return CssExtractCollector{
            alloc: alloc,
            entries: .empty,
        };
    }

    pub fn deinit(*_) {
        for (entry in _.entries.items) {
            _.alloc.free(entry.module_id);
            _.alloc.free(entry.css);
        }
        _.entries.deinit(_.alloc);
    }

    /// Record or update CSS extracted from a module ID while preserving insertion order.
    pub fn addCss(*_, module_id: []const u8, css: []const u8): void! {
        for (i in 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].module_id, module_id)) {
                const new_css = _.alloc.dupe(u8, css) catch return PluginPipelineError.OutOfMemory;
                _.alloc.free(_.entries.items[i].css);
                _.entries.items[i].css = new_css;
                return;
            }
        }
        const id_copy = _.alloc.dupe(u8, module_id) catch return PluginPipelineError.OutOfMemory;
        errdefer _.alloc.free(id_copy);
        const css_copy = _.alloc.dupe(u8, css) catch return PluginPipelineError.OutOfMemory;
        errdefer _.alloc.free(css_copy);
        _.entries.append(_.alloc, CssModuleEntry{
            module_id: id_copy,
            css: css_copy,
        }) catch return PluginPipelineError.OutOfMemory;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    /// Emit all collected CSS modules concatenated into a single bundle stylesheet.
    /// Caller owns the returned slice (`alloc.free(out)`).
    pub fn emitBundleCss(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);
        for (i in 0.._.entries.items.len) {
            const entry = _.entries.items[i];
            if (i > 0) {
                out.append(alloc, '\n') catch return PluginPipelineError.OutOfMemory;
            }
            out.appendSlice(alloc, "/* ") catch return PluginPipelineError.OutOfMemory;
            out.appendSlice(alloc, entry.module_id) catch return PluginPipelineError.OutOfMemory;
            out.appendSlice(alloc, " */\n") catch return PluginPipelineError.OutOfMemory;
            out.appendSlice(alloc, entry.css) catch return PluginPipelineError.OutOfMemory;
            if (entry.css.len > 0 && entry.css[entry.css.len - 1] != '\n') {
                out.append(alloc, '\n') catch return PluginPipelineError.OutOfMemory;
            }
        }
        return out.toOwnedSlice(alloc) catch return PluginPipelineError.OutOfMemory;
    }
}

// ---------------------------------------------------------------------------
// 5. Rolldown plugin hooks & pipeline
// ---------------------------------------------------------------------------

pub type ResolveIdFn = *const fn(
    alloc: std.mem.Allocator,
    source: []const u8,
    importer: []const u8,
): ([]u8)?;

pub type LoadFn = *const fn(
    alloc: std.mem.Allocator,
    id: []const u8,
): ([]u8)?;

pub type TransformFn = *const fn(
    alloc: std.mem.Allocator,
    code: []const u8,
    id: []const u8,
): ([]u8)?;

pub type GenerateBundleFn = *const fn(
    alloc: std.mem.Allocator,
    chunk_name: []const u8,
    code: []const u8,
): ([]u8)?;

pub struct RolldownPlugin {
    name: []const u8,
    resolve_id_fn: ResolveIdFn? = null,
    load_fn: LoadFn? = null,
    transform_fn: TransformFn? = null,
    generate_bundle_fn: GenerateBundleFn? = null,
}

pub struct RolldownPluginPipeline {
    alloc: std.mem.Allocator,
    plugins: std.ArrayList(RolldownPlugin),
    aliases: std.ArrayList(AliasEntry),
    manual_chunks: std.ArrayList(ManualChunkRule),
    css: CssExtractCollector,

    pub static fn init(alloc: std.mem.Allocator): RolldownPluginPipeline {
        return RolldownPluginPipeline{
            alloc: alloc,
            plugins: .empty,
            aliases: .empty,
            manual_chunks: .empty,
            css: CssExtractCollector.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.plugins.deinit(_.alloc);
        _.aliases.deinit(_.alloc);
        _.manual_chunks.deinit(_.alloc);
        _.css.deinit();
    }

    pub fn addPlugin(*_, plugin: RolldownPlugin): void! {
        _.plugins.append(_.alloc, plugin) catch return PluginPipelineError.OutOfMemory;
    }

    pub fn addAlias(*_, find: []const u8, replacement: []const u8): void! {
        _.aliases.append(_.alloc, AliasEntry{
            find: find,
            replacement: replacement,
        }) catch return PluginPipelineError.OutOfMemory;
    }

    pub fn addManualChunk(*_, chunk_name: []const u8, pattern: []const u8): void! {
        _.manual_chunks.append(_.alloc, ManualChunkRule{
            chunk_name: chunk_name,
            pattern: pattern,
        }) catch return PluginPipelineError.OutOfMemory;
    }

    /// Execute alias resolution followed by plugin `resolveId` hooks (first non-null wins).
    /// Caller owns the returned slice (`alloc.free(out)`).
    pub fn runResolveId(alloc: std.mem.Allocator, source: []const u8, importer: []const u8): ([]u8)! {
        let candidate_owned: ([]u8)? = resolveAliasPath(alloc, source, _.aliases.items)?;
        let candidate: []const u8 = source;
        if (owned := candidate_owned) {
            candidate = owned;
        }

        for (plugin in _.plugins.items) {
            if (hook := plugin.resolve_id_fn) {
                if (resolved := hook(alloc, candidate, importer)) {
                    if (owned := candidate_owned) {
                        alloc.free(owned);
                    }
                    return resolved;
                }
            }
        }

        if (owned := candidate_owned) {
            return owned;
        }
        return alloc.dupe(u8, source) catch return PluginPipelineError.OutOfMemory;
    }

    /// Execute plugin `load` hooks in order (first non-null wins).
    /// Returns `null` if no plugin handled loading `id`.
    pub fn runLoad(alloc: std.mem.Allocator, id: []const u8): ([]u8)? {
        for (plugin in _.plugins.items) {
            if (hook := plugin.load_fn) {
                if (loaded := hook(alloc, id)) {
                    return loaded;
                }
            }
        }
        return null;
    }

    /// Execute plugin `transform` hooks sequentially, piping each transformed output into the next.
    /// Caller owns the returned slice (`alloc.free(out)`).
    pub fn runTransform(alloc: std.mem.Allocator, code: []const u8, id: []const u8): ([]u8)! {
        let current = alloc.dupe(u8, code) catch return PluginPipelineError.OutOfMemory;
        for (plugin in _.plugins.items) {
            if (hook := plugin.transform_fn) {
                if (next := hook(alloc, current, id)) {
                    alloc.free(current);
                    current = next;
                }
            }
        }
        return current;
    }

    /// Execute plugin `generateBundle` hooks sequentially on a generated chunk.
    /// Caller owns the returned slice (`alloc.free(out)`).
    pub fn runGenerateBundle(alloc: std.mem.Allocator, chunk_name: []const u8, code: []const u8): ([]u8)! {
        let current = alloc.dupe(u8, code) catch return PluginPipelineError.OutOfMemory;
        for (plugin in _.plugins.items) {
            if (hook := plugin.generate_bundle_fn) {
                if (next := hook(alloc, chunk_name, current)) {
                    alloc.free(current);
                    current = next;
                }
            }
        }
        return current;
    }

    /// Resolve the manual chunk name for `module_id` using registered rules.
    pub fn resolveChunkName(module_id: []const u8): ([]const u8)? {
        return assignManualChunk(module_id, _.manual_chunks.items);
    }
}
