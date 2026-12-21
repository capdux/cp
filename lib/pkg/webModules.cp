// Origin: Pure-CP Zero-Node Browser-ESM Vendor Manager & Unified cap_modules/ Cache (cap:pkg)
// ============================================================================
// lib/pkg/webModules.cp — Zero-Node Browser-ESM Vendor Fetcher & ImportMap Manager
// Keeps browser JS as native browser ESM JS with zero Node.js/npm runtime required:
//   - Deterministic CDN URL construction (`esm.sh` with `?bundle&target=es2022`)
//   - Unified traversal-safe layout under `<root>/cap_modules/<name>/` with `cap.json` (`"type": "web"`)
//   - Pluggable fetcher callback (`syncWithFetcher`) with SHA-256 content caching
//   - Standard `<script type="importmap">` JSON emission (`emitImportMapJson`) pointing to `cap_modules/`
// ============================================================================

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { mkdirAll, readFile, writeFile } from "cap:sys";

/// Unified relative directory under a project root storing all packages (CP libs, `type:"page"`, and `type:"web"` browser ESM).
pub const WEB_MODULES_DIR: []const u8 = "cap_modules";

/// Error set for browser-ESM vendor management.
pub err WebModuleError {
    InvalidSpec,
    PathTraversal,
    FetchFailed,
    IoError,
    OutOfMemory,
}

/// Declarative browser-ESM dependency specification (e.g. `solid-js@2.0.5`, `solid-js@2.0.5/web`).
pub struct WebEsmSpec {
    name: []const u8,
    version: []const u8,
    subpath: []const u8 = "",
    cdn_base: []const u8 = "https://esm.sh",
}

/// Pluggable fetcher callback signature for deterministic offline testing or HTTP transport.
/// `ctx` is a caller-supplied opaque integer handle.
pub type WebModuleFetchFn = *const fn (
    alloc: std.mem.Allocator,
    url: []const u8,
    ctx: usize,
): ([]u8) ! WebModuleError;

/// Single vendored browser-ESM module entry tracked by `WebModuleManifest`.
pub struct WebModuleEntry {
    specifier: []u8,
    local_path: []u8,
    sha256_hex: []u8,
    size_bytes: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe {
            alloc.free(_.specifier);
            alloc.free(_.local_path);
            alloc.free(_.sha256_hex);
        }
    }
}

fn hasTraversalOrUnsafeChars(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == 0 || c == '\\' || c < 0x20 || c == 0x7f || c == '?' || c == '#' || c == ' ') {
            return true;
        }
        if (c == '.' && i + 1 < s.len && s[i + 1] == '.') {
            return true;
        }
    }
    return false;
}

fn validateSpec(spec: WebEsmSpec): void ! WebModuleError {
    if (spec.name.len == 0 || spec.version.len == 0) {
        return WebModuleError.InvalidSpec;
    }
    if (spec.name[0] == '/' || spec.version[0] == '/') {
        return WebModuleError.PathTraversal;
    }
    if (hasTraversalOrUnsafeChars(spec.name) ||
        hasTraversalOrUnsafeChars(spec.version) ||
        hasTraversalOrUnsafeChars(spec.subpath))
    {
        return WebModuleError.PathTraversal;
    }
    // Version segment must not contain path separators.
    let i: usize = 0;
    while (i < spec.version.len) : (i += 1) {
        if (spec.version[i] == '/') {
            return WebModuleError.PathTraversal;
        }
    }
    // Subpath must not be absolute.
    if (spec.subpath.len > 0 && spec.subpath[0] == '/') {
        return WebModuleError.PathTraversal;
    }
}

fn trimTrailingSlashes(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0 && s[end - 1] == '/') {
        end -= 1;
    }
    return s[0..end];
}

fn trimLeadingSlashes(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && s[start] == '/') {
        start += 1;
    }
    return s[start..];
}

fn computeSha256HexAlloc(alloc: std.mem.Allocator, data: []const u8): ([]u8) ! WebModuleError {
    let digest: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data, &digest, .{});
    const hex_chars = "0123456789abcdef";
    let out = unsafe { alloc.alloc(u8, 64) } catch return WebModuleError.OutOfMemory;
    let i: usize = 0;
    while (i < 32) : (i += 1) {
        const b = digest[i];
        out[i * 2] = hex_chars[(b >> 4) & 0x0f];
        out[i * 2 + 1] = hex_chars[b & 0x0f];
    }
    return out;
}

fn appendJsonEscaped(out: *OwnedBytes, s: []const u8): void ! WebModuleError {
    out.appendByte('"') catch return WebModuleError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '"' || c == '\\') {
            out.appendByte('\\') catch return WebModuleError.OutOfMemory;
            out.appendByte(c) catch return WebModuleError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return WebModuleError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return WebModuleError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return WebModuleError.OutOfMemory;
        } else {
            out.appendByte(c) catch return WebModuleError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return WebModuleError.OutOfMemory;
}

/// Builds a pinned browser-ESM CDN URL (defaulting to `https://esm.sh`):
/// e.g. `https://esm.sh/solid-js@2.0.5?bundle&target=es2022`
/// or   `https://esm.sh/solid-js@2.0.5/web?bundle&target=es2022`.
pub fn buildEsmCdnUrl(alloc: std.mem.Allocator, spec: WebEsmSpec): ([]u8) ! WebModuleError {
    validateSpec(spec)?;
    const base = trimTrailingSlashes(spec.cdn_base);
    if (base.len == 0) {
        return WebModuleError.InvalidSpec;
    }

    let out = OwnedBytes.init(alloc);
    defer out.deinit();

    out.appendSlice(base) catch return WebModuleError.OutOfMemory;
    out.appendByte('/') catch return WebModuleError.OutOfMemory;
    out.appendSlice(spec.name) catch return WebModuleError.OutOfMemory;
    out.appendByte('@') catch return WebModuleError.OutOfMemory;
    out.appendSlice(spec.version) catch return WebModuleError.OutOfMemory;

    const clean_sub = trimTrailingSlashes(trimLeadingSlashes(spec.subpath));
    if (clean_sub.len > 0) {
        out.appendByte('/') catch return WebModuleError.OutOfMemory;
        out.appendSlice(clean_sub) catch return WebModuleError.OutOfMemory;
    }

    out.appendSlice("?bundle&target=es2022") catch return WebModuleError.OutOfMemory;
    return out.toOwnedSlice() catch return WebModuleError.OutOfMemory;
}

/// Builds a safe sanitized local module path under `<root>/cap_modules/<name>/index.mjs`
/// (or `<root>/cap_modules/<name>/<subpath>.mjs` for subpaths), rejecting `..` path traversal,
/// backslashes, null bytes, and absolute subpaths.
pub fn localWebModulePath(
    alloc: std.mem.Allocator,
    root_dir: []const u8,
    spec: WebEsmSpec,
): ([]u8) ! WebModuleError {
    validateSpec(spec)?;
    if (hasTraversalOrUnsafeChars(root_dir)) {
        return WebModuleError.PathTraversal;
    }

    let out = OwnedBytes.init(alloc);
    defer out.deinit();

    const clean_root = trimTrailingSlashes(root_dir);
    if (clean_root.len > 0) {
        out.appendSlice(clean_root) catch return WebModuleError.OutOfMemory;
        out.appendByte('/') catch return WebModuleError.OutOfMemory;
    }
    out.appendSlice(WEB_MODULES_DIR) catch return WebModuleError.OutOfMemory;
    out.appendByte('/') catch return WebModuleError.OutOfMemory;
    out.appendSlice(spec.name) catch return WebModuleError.OutOfMemory;

    const clean_sub = trimTrailingSlashes(trimLeadingSlashes(spec.subpath));
    if (clean_sub.len > 0) {
        out.appendByte('/') catch return WebModuleError.OutOfMemory;
        out.appendSlice(clean_sub) catch return WebModuleError.OutOfMemory;
        out.appendSlice(".mjs") catch return WebModuleError.OutOfMemory;
    } else {
        out.appendSlice("/index.mjs") catch return WebModuleError.OutOfMemory;
    }

    return out.toOwnedSlice() catch return WebModuleError.OutOfMemory;
}

/// Builds the `<root>/cap_modules/<name>/cap.json` path for a browser-ESM (`"type": "web"`) package.
pub fn localWebModuleManifestPath(
    alloc: std.mem.Allocator,
    root_dir: []const u8,
    spec: WebEsmSpec,
): ([]u8) ! WebModuleError {
    validateSpec(spec)?;
    if (hasTraversalOrUnsafeChars(root_dir)) {
        return WebModuleError.PathTraversal;
    }

    let out = OwnedBytes.init(alloc);
    defer out.deinit();

    const clean_root = trimTrailingSlashes(root_dir);
    if (clean_root.len > 0) {
        out.appendSlice(clean_root) catch return WebModuleError.OutOfMemory;
        out.appendByte('/') catch return WebModuleError.OutOfMemory;
    }
    out.appendSlice(WEB_MODULES_DIR) catch return WebModuleError.OutOfMemory;
    out.appendByte('/') catch return WebModuleError.OutOfMemory;
    out.appendSlice(spec.name) catch return WebModuleError.OutOfMemory;
    out.appendSlice("/cap.json") catch return WebModuleError.OutOfMemory;
    return out.toOwnedSlice() catch return WebModuleError.OutOfMemory;
}

fn writeWebPackageCapJson(alloc: std.mem.Allocator, root_dir: []const u8, spec: WebEsmSpec): void ! WebModuleError {
    const manifest_path = localWebModuleManifestPath(alloc, root_dir, spec)?;
    defer { unsafe { alloc.free(manifest_path); } }

    let out = OwnedBytes.init(alloc);
    defer out.deinit();
    out.appendSlice("{\"name\":") catch return WebModuleError.OutOfMemory;
    appendJsonEscaped(&out, spec.name)?;
    out.appendSlice(",\"ver\":") catch return WebModuleError.OutOfMemory;
    appendJsonEscaped(&out, spec.version)?;
    out.appendSlice(",\"type\":\"web\",\"main\":\"index.mjs\"}\n") catch return WebModuleError.OutOfMemory;

    writeFileContents(manifest_path, out.asSlice())?;
}

fn buildSpecSpecifier(alloc: std.mem.Allocator, spec: WebEsmSpec): ([]u8) ! WebModuleError {
    const clean_sub = trimTrailingSlashes(trimLeadingSlashes(spec.subpath));
    if (clean_sub.len == 0) {
        return unsafe { alloc.dupe(u8, spec.name) } catch return WebModuleError.OutOfMemory;
    }
    let out = OwnedBytes.init(alloc);
    defer out.deinit();
    out.appendSlice(spec.name) catch return WebModuleError.OutOfMemory;
    out.appendByte('/') catch return WebModuleError.OutOfMemory;
    out.appendSlice(clean_sub) catch return WebModuleError.OutOfMemory;
    return out.toOwnedSlice() catch return WebModuleError.OutOfMemory;
}

fn extractRelativeWebModuleSubpath(local_path: []const u8): []const u8 {
    const marker = "cap_modules/";
    if (idx := std.mem.indexOf(u8, local_path, marker)) {
        return local_path[(idx + marker.len)..];
    }
    if (slash := std.mem.lastIndexOfScalar(u8, local_path, '/')) {
        return local_path[(slash + 1)..];
    }
    return local_path;
}

fn ensureParentDirExists(file_path: []const u8): void ! WebModuleError {
    if (parent := std.fs.path.dirname(file_path)) {
        if (parent.len == 0) {
            return;
        }
        mkdirAll(parent, 0o755) catch return WebModuleError.IoError;
    }
}

fn readFileIfPresent(alloc: std.mem.Allocator, file_path: []const u8): (([]u8)?) ! WebModuleError {
    const data = readFile(alloc, file_path) catch |e| {
        if (e == error.ENOENT || e == error.FileNotFound) {
            return null;
        }
        return WebModuleError.IoError;
    };
    return data;
}

fn writeFileContents(file_path: []const u8, data: []const u8): void ! WebModuleError {
    ensureParentDirExists(file_path)?;
    writeFile(file_path, data, 0o644) catch return WebModuleError.IoError;
}

/// Manages vendored browser-ESM modules in `.cap/web_modules`, SHA-256 cache verification,
/// and standard `<script type="importmap">` JSON generation.
pub struct WebModuleManifest {
    entries: ManagedVec<WebModuleEntry>? = null,

    pub static fn init(): WebModuleManifest {
        return WebModuleManifest{
            entries: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.entries != null) {
            let i: usize = 0;
            while (i < _.entries.?.items.len) : (i += 1) {
                _.entries.?.items[i].deinit(alloc);
            }
            _.entries.?.deinit();
            _.entries = null;
        }
    }

    /// Returns the number of tracked module entries.
    pub fn count(): usize {
        if (list := _.entries) {
            return list.items.len;
        }
        return 0;
    }

    /// Looks up a tracked entry by its bare import specifier (e.g. `"solid-js"`).
    pub fn findBySpecifier(*_, specifier: []const u8): ((*const WebModuleEntry)?) {
        if (_.entries != null) {
            let i: usize = 0;
            while (i < _.entries.?.items.len) : (i += 1) {
                if (std.mem.eql(u8, _.entries.?.items[i].specifier, specifier)) {
                    return &_.entries.?.items[i];
                }
            }
        }
        return null;
    }

    /// Adds or updates a vendored module entry (copies all strings into owned memory).
    pub fn addEntry(
        *_,
        alloc: std.mem.Allocator,
        specifier: []const u8,
        local_path: []const u8,
        sha256_hex: []const u8,
        size_bytes: usize,
    ): void ! WebModuleError {
        if (_.entries == null) {
            _.entries = ManagedVec<WebModuleEntry>.init(alloc);
        }
        const spec_dup = unsafe { alloc.dupe(u8, specifier) } catch return WebModuleError.OutOfMemory;
        errdefer { unsafe { alloc.free(spec_dup); } }
        const path_dup = unsafe { alloc.dupe(u8, local_path) } catch return WebModuleError.OutOfMemory;
        errdefer { unsafe { alloc.free(path_dup); } }
        const hash_dup = unsafe { alloc.dupe(u8, sha256_hex) } catch return WebModuleError.OutOfMemory;
        errdefer { unsafe { alloc.free(hash_dup); } }

        // Update in-place if specifier already exists
        let i: usize = 0;
        while (i < _.entries.?.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.?.items[i].specifier, specifier)) {
                _.entries.?.items[i].deinit(alloc);
                _.entries.?.items[i] = WebModuleEntry{
                    specifier: spec_dup,
                    local_path: path_dup,
                    sha256_hex: hash_dup,
                    size_bytes: size_bytes,
                };
                return;
            }
        }

        _.entries.?.push(WebModuleEntry{
            specifier: spec_dup,
            local_path: path_dup,
            sha256_hex: hash_dup,
            size_bytes: size_bytes,
        }) catch return WebModuleError.OutOfMemory;
    }

    /// Emits standard `<script type="importmap">` JSON:
    /// `{"imports":{"solid-js":"/_web_modules/solid-js@2.0.5.mjs",...}}`.
    pub fn emitImportMapJson(
        alloc: std.mem.Allocator,
        public_prefix: []const u8,
    ): ([]u8) ! WebModuleError {
        const clean_prefix = trimTrailingSlashes(public_prefix);
        let out = OwnedBytes.init(alloc);
        defer out.deinit();

        out.appendSlice("{\"imports\":{") catch return WebModuleError.OutOfMemory;
        if (list := _.entries) {
            let i: usize = 0;
            while (i < list.items.len) : (i += 1) {
                if (i > 0) {
                    out.appendByte(',') catch return WebModuleError.OutOfMemory;
                }
                const entry = list.items[i];
                appendJsonEscaped(&out, entry.specifier)?;
                out.appendByte(':') catch return WebModuleError.OutOfMemory;

                const rel = extractRelativeWebModuleSubpath(entry.local_path);
                let mapped = OwnedBytes.init(alloc);
                defer mapped.deinit();
                if (clean_prefix.len > 0) {
                    mapped.appendSlice(clean_prefix) catch return WebModuleError.OutOfMemory;
                }
                mapped.appendByte('/') catch return WebModuleError.OutOfMemory;
                mapped.appendSlice(rel) catch return WebModuleError.OutOfMemory;

                appendJsonEscaped(&out, mapped.asSlice())?;
            }
        }
        out.appendSlice("}}") catch return WebModuleError.OutOfMemory;
        return out.toOwnedSlice() catch return WebModuleError.OutOfMemory;
    }

    /// Synchronizes all `specs` into `<root_dir>/.cap/web_modules/` using a pluggable fetcher.
    /// Existing files on disk are verified via SHA-256 and reused without invoking `fetch_fn`.
    /// Returns the number of modules newly fetched from `fetch_fn`.
    pub fn syncWithFetcher(
        *_,
        alloc: std.mem.Allocator,
        root_dir: []const u8,
        specs: []const WebEsmSpec,
        fetch_fn: WebModuleFetchFn,
        ctx: usize,
    ): usize ! WebModuleError {
        let fetched_count: usize = 0;
        let i: usize = 0;
        while (i < specs.len) : (i += 1) {
            const spec = specs[i];
            const local_path = localWebModulePath(alloc, root_dir, spec)?;
            defer { unsafe { alloc.free(local_path); } }

            const specifier = buildSpecSpecifier(alloc, spec)?;
            defer { unsafe { alloc.free(specifier); } }

            if (cached_opt := readFileIfPresent(alloc, local_path)?) {
                defer { unsafe { alloc.free(cached_opt); } }
                const cached_hash = computeSha256HexAlloc(alloc, cached_opt)?;
                defer { unsafe { alloc.free(cached_hash); } }
                _.addEntry(alloc, specifier, local_path, cached_hash, cached_opt.len)?;
                continue;
            }

            const url = buildEsmCdnUrl(alloc, spec)?;
            defer { unsafe { alloc.free(url); } }

            const body = fetch_fn(alloc, url, ctx)?;
            defer { unsafe { alloc.free(body); } }

            writeFileContents(local_path, body)?;
            writeWebPackageCapJson(alloc, root_dir, spec)?;
            const body_hash = computeSha256HexAlloc(alloc, body)?;
            defer { unsafe { alloc.free(body_hash); } }

            _.addEntry(alloc, specifier, local_path, body_hash, body.len)?;
            fetched_count += 1;
        }
        return fetched_count;
    }
}
