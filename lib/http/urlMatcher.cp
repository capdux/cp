// Source: Absorbed from _ref/playwright/packages/playwright-core/src/utils/isomorphic/urlMatch.ts & _ref/playwright/packages/playwright-core/src/server/fetch.ts | Synced: 2026-12-01
// ============================================================================
// lib/http/urlMatcher.cp — SIMD Glob URL Matcher & RFC 7578 Multipart FormData
// 16-lane SIMD wildcard scanning + glob URL route matching (`*`, `**`, `**/*`, `?`)
// and RFC 7578 binary-safe multipart/form-data encoder with deterministic ownership.
// ============================================================================

const std = @import("std");

type UrlVec16 = @Vector(16, u8);

pub err MultipartFormError {
    BufferTooSmall,
    OutOfMemory,
}

pub struct UrlMatcher {
    /// 16-lane SIMD scan to check if a glob pattern contains `*` or `?` wildcards.
    pub static fn hasWildcardsSimd(pattern: []const u8): bool {
        let i: usize = 0;
        const v_star: UrlVec16 = @splat('*');
        const v_qmark: UrlVec16 = @splat('?');
        while (i + 16 <= pattern.len) : (i += 16) {
            const chunk: UrlVec16 = pattern[i..][0..16].*;
            const mask = (chunk == v_star) | (chunk == v_qmark);
            if (@reduce(.Or, mask)) return true;
        }
        while (i < pattern.len) : (i += 1) {
            if (pattern[i] == '*' || pattern[i] == '?') return true;
        }
        return false;
    }

    /// Glob matcher supporting `*`, `**`, `**/*` and `?` wildcards against URLs
    /// (with 16-lane SIMD literal fast-path when no wildcards are present).
    pub static fn matches(pattern: []const u8, url: []const u8): bool {
        if (pattern.len == 0 || std.mem.eql(u8, pattern, "*") || std.mem.eql(u8, pattern, "**") || std.mem.eql(u8, pattern, "**/*")) {
            return true;
        }
        if (!UrlMatcher.hasWildcardsSimd(pattern)) {
            return std.mem.eql(u8, pattern, url);
        }
        return UrlMatcher.globMatch(pattern, url);
    }

    /// Iterative backtracking glob matcher supporting `*` (multi-char) and `?` (single-char).
    pub static fn globMatch(pat: []const u8, text: []const u8): bool {
        let pi: usize = 0;
        let ti: usize = 0;
        let star_p: usize = 0;
        let has_star = false;
        let star_t: usize = 0;

        while (ti < text.len) {
            if (pi < pat.len && (pat[pi] == text[ti] || pat[pi] == '?')) {
                pi += 1;
                ti += 1;
            } else if (pi < pat.len && pat[pi] == '*') {
                while (pi < pat.len && pat[pi] == '*') {
                    pi += 1;
                }
                if (pi == pat.len) return true;
                has_star = true;
                star_p = pi;
                star_t = ti;
            } else if (has_star) {
                star_t += 1;
                ti = star_t;
                pi = star_p;
            } else {
                return false;
            }
        }

        while (pi < pat.len && pat[pi] == '*') {
            pi += 1;
        }
        return pi == pat.len;
    }
}

pub struct MultipartField {
    pub name: []const u8 = "",
    pub value: []const u8 = "",
    pub filename: []const u8 = "",
    pub content_type: []const u8 = "",
}

pub struct MultipartFormData {
    allocator: std.mem.Allocator = undefined,
    deinitialized: bool = false,
    pub boundary: []const u8 = "----PlaywrightCPFormBoundary7MA4YWxkTrZu0gW",
    pub fields: std.ArrayList(MultipartField) = .empty,
    owned_strings: std.ArrayList([]u8) = .empty,

    pub static fn init(alloc: std.mem.Allocator): MultipartFormData {
        return MultipartFormData{
            allocator: alloc,
            deinitialized: false,
            boundary: "----PlaywrightCPFormBoundary7MA4YWxkTrZu0gW",
            fields: .empty,
            owned_strings: .empty,
        };
    }

    pub static fn initWithBoundary(alloc: std.mem.Allocator, seed: u64): MultipartFormData!MultipartFormError {
        let form = MultipartFormData.init(alloc);
        errdefer form.deinit();
        let b_buf: [64]u8 = undefined;
        const b = std.fmt.bufPrint(&b_buf, "----PlaywrightCPBoundary{x:0>16}", .{seed}) catch return MultipartFormError.BufferTooSmall;
        form.boundary = form.intern(b)?;
        return form;
    }

    pub fn deinit(*_) {
        if (_.deinitialized) return;
        _.deinitialized = true;
        _.fields.deinit(_.allocator);
        _.fields = .empty;
        for (s of _.owned_strings.items) {
            _.allocator.free(s);
        }
        _.owned_strings.deinit(_.allocator);
        _.owned_strings = .empty;
    }

    ~init() {
        _.deinit();
    }

    fn intern(*_, s: []const u8): ([]const u8)!MultipartFormError {
        if (s.len == 0) return "";
        const duped = _.allocator.dupe(u8, s) catch return MultipartFormError.OutOfMemory;
        _.owned_strings.append(_.allocator, duped) catch {
            _.allocator.free(duped);
            return MultipartFormError.OutOfMemory;
        };
        return duped;
    }

    pub fn addField(*_, name: []const u8, value: []const u8): void!MultipartFormError {
        const n = _.intern(name)?;
        const v = _.intern(value)?;
        _.fields.append(_.allocator, MultipartField{
            name: n,
            value: v,
            filename: "",
            content_type: "",
        }) catch return MultipartFormError.OutOfMemory;
    }

    pub fn addFile(
        *_,
        name: []const u8,
        filename: []const u8,
        content_type: []const u8,
        data: []const u8,
    ): void!MultipartFormError {
        const n = _.intern(name)?;
        const fn_s = _.intern(filename)?;
        const ct = _.intern(if (content_type.len > 0) content_type else "application/octet-stream")?;
        const d = _.intern(data)?;
        _.fields.append(_.allocator, MultipartField{
            name: n,
            value: d,
            filename: fn_s,
            content_type: ct,
        }) catch return MultipartFormError.OutOfMemory;
    }

    pub fn contentTypeHeader(out_buf: []u8): ([]const u8)!MultipartFormError {
        return std.fmt.bufPrint(out_buf, "multipart/form-data; boundary={s}", .{_.boundary}) catch return MultipartFormError.BufferTooSmall;
    }

    /// Encode all text and file fields into RFC 7578 multipart/form-data bytes.
    pub fn encode(alloc: std.mem.Allocator): ([]u8)!MultipartFormError {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        for (f of _.fields.items) {
            out.appendSlice(alloc, "--") catch return MultipartFormError.OutOfMemory;
            out.appendSlice(alloc, _.boundary) catch return MultipartFormError.OutOfMemory;
            out.appendSlice(alloc, "\r\nContent-Disposition: form-data; name=\"") catch return MultipartFormError.OutOfMemory;
            out.appendSlice(alloc, f.name) catch return MultipartFormError.OutOfMemory;
            out.append(alloc, '"') catch return MultipartFormError.OutOfMemory;
            if (f.filename.len > 0) {
                out.appendSlice(alloc, "; filename=\"") catch return MultipartFormError.OutOfMemory;
                out.appendSlice(alloc, f.filename) catch return MultipartFormError.OutOfMemory;
                out.append(alloc, '"') catch return MultipartFormError.OutOfMemory;
            }
            out.appendSlice(alloc, "\r\n") catch return MultipartFormError.OutOfMemory;
            if (f.content_type.len > 0) {
                out.appendSlice(alloc, "Content-Type: ") catch return MultipartFormError.OutOfMemory;
                out.appendSlice(alloc, f.content_type) catch return MultipartFormError.OutOfMemory;
                out.appendSlice(alloc, "\r\n") catch return MultipartFormError.OutOfMemory;
            }
            out.appendSlice(alloc, "\r\n") catch return MultipartFormError.OutOfMemory;
            out.appendSlice(alloc, f.value) catch return MultipartFormError.OutOfMemory;
            out.appendSlice(alloc, "\r\n") catch return MultipartFormError.OutOfMemory;
        }

        out.appendSlice(alloc, "--") catch return MultipartFormError.OutOfMemory;
        out.appendSlice(alloc, _.boundary) catch return MultipartFormError.OutOfMemory;
        out.appendSlice(alloc, "--\r\n") catch return MultipartFormError.OutOfMemory;
        return out.toOwnedSlice(alloc) catch return MultipartFormError.OutOfMemory;
    }
}
