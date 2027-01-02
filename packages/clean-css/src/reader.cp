// clean-css/src/reader.cp — Source reading, @import extraction, URL rebasing & source-map tracking
import { isSpace, isAlpha, isDigit, strEq, eqIgnoreCase, startsWith, endsWith, trim, findByte } from "cap:ascii";
import {
    TokenKind,
    CssToken,
    deinitTokenList,
    startsWithIgnoreCase,
    endsWithIgnoreCase,
    isDataUriResource,
    isRemoteResource,
    isHttpResource,
    isHttpsResource,
    isImportRule,
    hasProtocol,
    containsByte,
    stripQuotes,
    indexOfSlice,
} from "./utils.cp";
import { CleanCssContext, InlinePolicy } from "./options.cp";
import { tokenize } from "./tokenizer.cp";
const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

// ---------------------------------------------------------------------------
// Rebase configuration (mirrors lib/reader/rewrite-url.js & rebase.js)
// ---------------------------------------------------------------------------
pub struct RebaseConfig {
    pub from_base: string = "",
    pub to_base: string = "",
    pub absolute: bool = false,
}

// ---------------------------------------------------------------------------
// Extract @import URL and media query (mirrors extract-import-url-and-media.js)
// ---------------------------------------------------------------------------
pub struct ImportSpec {
    pub uri: string = "",
    pub media_query: string = "",
}

pub fn extractImportUrlAndMedia(at_rule: string): ImportSpec {
    let trimmed = trim(at_rule);
    if (!startsWithIgnoreCase(trimmed, "@import")) {
        return ImportSpec{};
    }
    let rest = trim(trimmed[7..]);
    if (rest.len == 0) {
        return ImportSpec{};
    }

    // Form 1: @import url(...) media...
    if (startsWithIgnoreCase(rest, "url(")) {
        let i: usize = 4;
        let in_single = false;
        let in_double = false;
        let escaped = false;
        while (i < rest.len) {
            let ch = rest[i];
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (in_single) {
                if (ch == '\'') in_single = false;
            } else if (in_double) {
                if (ch == '"') in_double = false;
            } else if (ch == '\'') {
                in_single = true;
            } else if (ch == '"') {
                in_double = true;
            } else if (ch == ')') {
                let inner = stripQuotes(trim(rest[4..i]));
                let media = trim(rest[(i + 1)..]);
                return ImportSpec{ uri: inner, media_query: media };
            }
            i += 1;
        }
        return ImportSpec{ uri: stripQuotes(trim(rest[4..])), media_query: "" };
    }

    // Form 2: @import "path" media... or @import 'path' media...
    if (rest[0] == '"' || rest[0] == '\'') {
        let quote = rest[0];
        let i: usize = 1;
        let escaped = false;
        while (i < rest.len) {
            let ch = rest[i];
            if (escaped) {
                escaped = false;
            } else if (ch == '\\') {
                escaped = true;
            } else if (ch == quote) {
                let inner = rest[1..i];
                let media = trim(rest[(i + 1)..]);
                return ImportSpec{ uri: inner, media_query: media };
            }
            i += 1;
        }
        return ImportSpec{ uri: rest[1..], media_query: "" };
    }

    // Form 3: unquoted token
    let sp: usize = 0;
    while (sp < rest.len && !isSpace(rest[sp])) {
        sp += 1;
    }
    return ImportSpec{
        uri: rest[0..sp],
        media_query: trim(rest[sp..]),
    };
}

// Mirrors lib/reader/restore-import.js
pub fn restoreImport(allocator: std.mem.Allocator, uri: string, media_query: string): string! {
    if (media_query.len > 0) {
        return std.fmt.allocPrint(allocator, "@import {s} {s}", .{ uri, media_query });
    }
    return std.fmt.allocPrint(allocator, "@import {s}", .{uri});
}

// ---------------------------------------------------------------------------
// Path normalization & relative path computation
// ---------------------------------------------------------------------------
pub fn normalizePath(allocator: std.mem.Allocator, raw_path: string): string! {
    let out = OwnedBytes.init(allocator);

    let i: usize = 0;
    while (i < raw_path.len) {
        let ch = raw_path[i];
        if (ch == '\\') {
            out.appendByte('/')?;
        } else {
            out.appendByte(ch)?;
        }
        i += 1;
    }
    return out.toOwnedSlice();
}

pub fn isAbsolutePath(uri: string): bool {
    if (uri.len == 0) return false;
    if (uri[0] == '/') return true;
    if (uri.len >= 3 && isAlpha(uri[0]) && uri[1] == ':' && (uri[2] == '/' || uri[2] == '\\')) {
        return true;
    }
    return false;
}

pub fn isSvgMarker(uri: string): bool {
    return uri.len > 0 && uri[0] == '#';
}

pub fn isInternalUri(uri: string): bool {
    // e.g. "about:blank", "chrome:..." (word:word without ://)
    let i: usize = 0;
    while (i < uri.len && (isAlpha(uri[i]) || isDigit(uri[i]) || uri[i] == '_')) {
        i += 1;
    }
    if (i > 0 && i + 1 < uri.len && uri[i] == ':' && uri[i + 1] != '/') {
        return true;
    }
    return false;
}

pub fn joinPosixPath(allocator: std.mem.Allocator, base: string, rel: string): string! {
    if (base.len == 0) return unsafe { allocator.dupe(u8, rel) };
    if (rel.len == 0) return unsafe { allocator.dupe(u8, base) };
    if (isAbsolutePath(rel)) return unsafe { allocator.dupe(u8, rel) };

    let combined = OwnedBytes.init(allocator);
    combined.appendSlice(base)?;
    if (base[base.len - 1] != '/') {
        combined.appendByte('/')?;
    }
    combined.appendSlice(rel)?;
    return cleanPosixPath(allocator, combined.items);
}

pub fn cleanPosixPath(allocator: std.mem.Allocator, path: string): string! {
    let is_abs = path.len > 0 && path[0] == '/';
    let parts = ManagedVec<string>.init(allocator);

    let i: usize = 0;
    while (i < path.len) {
        while (i < path.len && path[i] == '/') i += 1;
        if (i >= path.len) break;
        let start = i;
        while (i < path.len && path[i] != '/') i += 1;
        let seg = path[start..i];
        if (strEq(seg, ".")) {
            continue;
        } else if (strEq(seg, "..")) {
            if (parts.items.len > 0 && !strEq(parts.items[parts.items.len - 1], "..")) {
                * = parts.pop();
            } else if (!is_abs) {
                parts.push(seg)?;
            }
        } else {
            parts.push(seg)?;
        }
    }

    let out = OwnedBytes.init(allocator);
    if (is_abs) out.appendByte('/')?;
    let k: usize = 0;
    while (k < parts.items.len) {
        if (k > 0) out.appendByte('/')?;
        out.appendSlice(parts.items[k])?;
        k += 1;
    }
    if (out.items.len == 0) {
        out.appendByte('.')?;
    }
    return out.toOwnedSlice();
}

pub fn relativePosixPath(allocator: std.mem.Allocator, from_dir: string, to_path: string): string! {
    let clean_from = cleanPosixPath(allocator, from_dir)?;
    defer { unsafe { allocator.free(clean_from); } }
    let clean_to = cleanPosixPath(allocator, to_path)?;
    defer { unsafe { allocator.free(clean_to); } }

    let from_parts = ManagedVec<string>.init(allocator);
    let to_parts = ManagedVec<string>.init(allocator);

    splitPathSegments(allocator, clean_from, *from_parts)?;
    splitPathSegments(allocator, clean_to, *to_parts)?;

    let common: usize = 0;
    while (common < from_parts.items.len && common < to_parts.items.len) {
        if (!strEq(from_parts.items[common], to_parts.items[common])) break;
        common += 1;
    }

    let out = OwnedBytes.init(allocator);
    let up = from_parts.items.len - common;
    let u: usize = 0;
    while (u < up) {
        if (out.items.len > 0) out.appendByte('/')?;
        out.appendSlice("..")?;
        u += 1;
    }
    let d = common;
    while (d < to_parts.items.len) {
        if (out.items.len > 0) out.appendByte('/')?;
        out.appendSlice(to_parts.items[d])?;
        d += 1;
    }
    if (out.items.len == 0) {
        out.appendByte('.')?;
    }
    return out.toOwnedSlice();
}

fn splitPathSegments(allocator: std.mem.Allocator, p: string, out: *ManagedVec<string>)! {
    * = allocator;
    let i: usize = 0;
    while (i < p.len) {
        while (i < p.len && p[i] == '/') i += 1;
        if (i >= p.len) break;
        let start = i;
        while (i < p.len && p[i] != '/') i += 1;
        let seg = p[start..i];
        if (!strEq(seg, ".")) {
            out.push(seg)?;
        }
    }
}

// ---------------------------------------------------------------------------
// URL rewriting & rebasing (mirrors lib/reader/rewrite-url.js & rebase.js)
// ---------------------------------------------------------------------------
pub fn quoteForUrl(unquoted: string): string {
    if (containsByte(unquoted, '\'')) return "\"";
    if (containsByte(unquoted, '"')) return "'";
    let i: usize = 0;
    while (i < unquoted.len) {
        let ch = unquoted[i];
        if (isSpace(ch) || ch == '(' || ch == ')') {
            return "'";
        }
        i += 1;
    }
    return "";
}

pub fn rebaseUri(allocator: std.mem.Allocator, uri: string, cfg: RebaseConfig): string! {
    if (isAbsolutePath(uri) && !isRemoteResource(cfg.to_base)) {
        return unsafe { allocator.dupe(u8, uri) };
    }
    if (isRemoteResource(uri) || isSvgMarker(uri) || isInternalUri(uri) || isDataUriResource(uri)) {
        return unsafe { allocator.dupe(u8, uri) };
    }
    if (cfg.to_base.len == 0 && cfg.from_base.len == 0) {
        return unsafe { allocator.dupe(u8, uri) };
    }
    let joined = joinPosixPath(allocator, cfg.from_base, uri)?;
    defer { unsafe { allocator.free(joined); } }
    if (cfg.absolute) {
        if (cfg.to_base.len > 0 && startsWith(joined, cfg.to_base)) {
            return unsafe { allocator.dupe(u8, joined[cfg.to_base.len..]) };
        }
        return unsafe { allocator.dupe(u8, joined) };
    }
    if (cfg.to_base.len > 0) {
        return relativePosixPath(allocator, cfg.to_base, joined);
    }
    return unsafe { allocator.dupe(u8, joined) };
}

pub fn rewriteUrl(
    allocator: std.mem.Allocator,
    original_url: string,
    cfg: RebaseConfig,
    path_only: bool,
): string! {
    let inner = trim(original_url);
    if (startsWithIgnoreCase(inner, "url(")) {
        inner = inner[4..];
    }
    if (inner.len > 0 && inner[inner.len - 1] == ')') {
        inner = inner[0..(inner.len - 1)];
    }
    let stripped = trim(inner);
    let has_explicit_quote = stripped.len >= 2 && (stripped[0] == '\'' || stripped[0] == '"');
    let unquoted = trim(stripQuotes(stripped));
    let quote: string = if (has_explicit_quote) stripped[0..1] else quoteForUrl(unquoted);

    let rebased = rebaseUri(allocator, unquoted, cfg)?;
    defer { unsafe { allocator.free(rebased); } }

    if (path_only) {
        return unsafe { allocator.dupe(u8, rebased) };
    }
    return std.fmt.allocPrint(allocator, "url({s}{s}{s})", .{ quote, rebased, quote });
}

pub fn isUrlValue(value: string): bool {
    let t = trim(value);
    return startsWithIgnoreCase(t, "url(") && t.len >= 5 && t[t.len - 1] == ')';
}

pub fn rebaseTokens(
    allocator: std.mem.Allocator,
    tokens: *ManagedVec<CssToken>,
    rebase_all: bool,
    cfg: RebaseConfig,
)! {
    let i: usize = 0;
    while (i < tokens.items.len) {
        let tok = *tokens.items[i];
        switch (tok.kind) {
            .AtRule => {
                if (isImportRule(tok.value)) {
                    let spec = extractImportUrlAndMedia(tok.value);
                    if (spec.uri.len > 0) {
                        let wrapped = std.fmt.allocPrint(allocator, "url({s})", .{spec.uri})?;
                        defer { unsafe { allocator.free(wrapped); } }
                        let new_url = rewriteUrl(allocator, wrapped, cfg, false)?;
                        defer { unsafe { allocator.free(new_url); } }
                        let restored = restoreImport(allocator, new_url, spec.media_query)?;
                        defer { unsafe { allocator.free(restored); } }
                        tok.setValue(allocator, restored)?;
                    }
                }
            }
            .AtRuleBlock, .Rule => {
                if (rebase_all) {
                    rebasePropertyList(allocator, *tok.body, cfg)?;
                }
            }
            .NestedBlock => {
                if (rebase_all) {
                    rebaseTokens(allocator, *tok.body, true, cfg)?;
                }
            }
            .Comment => {
                if (rebase_all && startsWith(tok.value, "/*# sourceMappingURL=")) {
                    let prefix_len: usize = 21;
                    if (tok.value.len > prefix_len + 3 && endsWith(tok.value, " */")) {
                        let map_url = trim(tok.value[prefix_len..(tok.value.len - 3)]);
                        if (!isDataUriResource(map_url)) {
                            let new_map = rewriteUrl(allocator, map_url, cfg, true)?;
                            defer { unsafe { allocator.free(new_map); } }
                            let full = std.fmt.allocPrint(allocator, "/*# sourceMappingURL={s} */", .{new_map})?;
                            defer { unsafe { allocator.free(full); } }
                            tok.setValue(allocator, full)?;
                        }
                    }
                }
            }
            else => {}
        }
        i += 1;
    }
}

fn rebasePropertyList(
    allocator: std.mem.Allocator,
    props: *ManagedVec<CssToken>,
    cfg: RebaseConfig,
)! {
    let i: usize = 0;
    while (i < props.items.len) {
        let prop = *props.items[i];
        if (prop.kind == TokenKind.Property) {
            let j: usize = 1;
            while (j < prop.body.items.len) {
                let vtok = *prop.body.items[j];
                if (isUrlValue(vtok.value)) {
                    let rewritten = rewriteUrl(allocator, vtok.value, cfg, false)?;
                    defer { unsafe { allocator.free(rewritten); } }
                    vtok.setValue(allocator, rewritten)?;
                }
                j += 1;
            }
        }
        i += 1;
    }
}

// ---------------------------------------------------------------------------
// Resource allowance check (mirrors lib/reader/is-allowed-resource.js)
// ---------------------------------------------------------------------------
pub fn isAllowedResource(uri: string, policy: InlinePolicy): bool {
    let remote = isRemoteResource(uri);
    switch (policy) {
        .None => { return false; }
        .All => { return true; }
        .Local => { return !remote; }
        .Remote => { return remote; }
    }
}

// ---------------------------------------------------------------------------
// Input Source Map Tracker (mirrors lib/reader/input-source-map-tracker.js)
// ---------------------------------------------------------------------------
pub struct SourceMapEntry {
    pub source_name: string = "",
    pub raw_map: string = "",
}

pub struct InputSourceMapTracker {
    pub entries: ManagedVec<SourceMapEntry> = ManagedVec<SourceMapEntry>.init(std.heap.page_allocator),

    pub static fn init(): InputSourceMapTracker {
        return InputSourceMapTracker{
            entries: ManagedVec<SourceMapEntry>.init(std.heap.page_allocator),
        };
    }

    pub fn track(*_, allocator: std.mem.Allocator, source_name: string, raw_map: string)! {
        let s_dup = unsafe { allocator.dupe(u8, source_name) }?;
        errdefer { unsafe { allocator.free(s_dup); } }
        let m_dup = unsafe { allocator.dupe(u8, raw_map) }?;
        if (_.entries.buf.len == 0) _.entries.alloc = allocator;
        _.entries.push(SourceMapEntry{ source_name: s_dup, raw_map: m_dup })?;
    }

    pub fn isTracking(source_name: string): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (strEq(_.entries.items[i].source_name, source_name)) return true;
            i += 1;
        }
        return false;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            unsafe { allocator.free(_.entries.items[i].source_name); }
            unsafe { allocator.free(_.entries.items[i].raw_map); }
            i += 1;
        }
        _.entries.deinit();
    }
}

// ---------------------------------------------------------------------------
// Read sources entry points (mirrors lib/reader/read-sources.js)
// ---------------------------------------------------------------------------
pub fn readSources(
    allocator: std.mem.Allocator,
    input: string,
    context: *CleanCssContext,
): ManagedVec<CssToken>! {
    context.original_size += input.len;
    let tokens = tokenize(allocator, input, context)?;
    errdefer deinitTokenList(allocator, *tokens);

    if (context.options.rebase) {
        let cfg = RebaseConfig{
            from_base: "",
            to_base: context.options.rebase_to,
            absolute: false,
        };
        rebaseTokens(allocator, *tokens, true, cfg)?;
    }

    return tokens;
}

pub fn readSourcesMultiple(
    allocator: std.mem.Allocator,
    inputs: []const string,
    context: *CleanCssContext,
): ManagedVec<CssToken>! {
    let all = ManagedVec<CssToken>.init(allocator);
    errdefer deinitTokenList(allocator, *all);

    let i: usize = 0;
    while (i < inputs.len) {
        let sub = readSources(allocator, inputs[i], context)?;
        let j: usize = 0;
        while (j < sub.items.len) {
            all.push(sub.items[j])?;
            j += 1;
        }
        sub.deinit();
        i += 1;
    }

    return all;
}
