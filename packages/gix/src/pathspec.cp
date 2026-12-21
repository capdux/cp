// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Git pathspec parsing (short/long magic signatures, exclude/icase/glob/literal/top/attr) and path normalization.
// Ported from `src/pathspec.rs`, `src/repository/pathspec.rs`, and `src/path.rs`.

const std = @import("std");
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import { simpleGlobMatch } from "./repository_core.cp";

// ---------------------------------------------------------------------------
// Path Normalization Utilities (mirroring `src/path.rs`)
// ---------------------------------------------------------------------------

pub fn toUnixSeparators(allocator: std.mem.Allocator, path: []const u8) -> ([]u8)? {
    let out = dupBytes(allocator, path) orelse return null;
    for (ch of out) {
        if (ch == '\\') {
            // handled via index below
        }
    }
    let i: usize = 0;
    while (i < out.len) : (i += 1) {
        if (out[i] == '\\') out[i] = '/';
    }
    return out;
}

/// Normalize a relative path by collapsing `.`, `..`, and duplicate `/` segments.
pub fn normalizeRelativePath(allocator: std.mem.Allocator, raw: []const u8) -> ([]u8)? {
    let parts = GixList<[]const u8>.empty();
    defer parts.deinit(allocator);

    let pos: usize = 0;
    while (pos < raw.len) {
        while (pos < raw.len and (raw[pos] == '/' or raw[pos] == '\\')) pos += 1;
        const start = pos;
        while (pos < raw.len and raw[pos] != '/' and raw[pos] != '\\') pos += 1;
        const seg = raw[start..pos];
        if (seg.len == 0 or eqBytes(seg, ".")) continue;
        if (eqBytes(seg, "..")) {
            if (!parts.isEmpty()) {
                * = parts.pop();
            }
        } else {
            * = parts.append(allocator, seg);
        }
    }

    let buf = ByteBuf.empty();
    let i: usize = 0;
    while (i < parts.len_val) : (i += 1) {
        if (i > 0) {
            if (!buf.append(allocator, '/')) { buf.deinit(allocator); return null; }
        }
        if (!buf.appendSlice(allocator, parts.ptr[i])) { buf.deinit(allocator); return null; }
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

pub fn stripWorkdirPrefix(path: []const u8, workdir: []const u8) -> ([]const u8)? {
    const trimmed_wd = std.mem.trimEnd(u8, workdir, "/\\");
    if (!startsWith(path, trimmed_wd)) return null;
    if (path.len == trimmed_wd.len) return "";
    if (path[trimmed_wd.len] != '/' and path[trimmed_wd.len] != '\\') return null;
    return path[trimmed_wd.len + 1 ..];
}

// ---------------------------------------------------------------------------
// Pathspec Magic Signatures & Pattern Parsing
// ---------------------------------------------------------------------------

pub struct MagicSignature {
    pub top: bool,
    pub literal: bool,
    pub icase: bool,
    pub glob: bool,
    pub exclude: bool,

    pub static fn empty() -> MagicSignature {
        return MagicSignature{
            top: false,
            literal: false,
            icase: false,
            glob: false,
            exclude: false,
        };
    }
}

pub struct PathspecPattern {
    pub raw: []u8,
    pub path: []u8,
    pub magic: MagicSignature,

    pub fn isExcluded() -> bool {
        return _.magic.exclude;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.raw);
        freeBytes(allocator, _.path);
    }
}

pub fn parsePathspecPattern(allocator: std.mem.Allocator, raw: []const u8) -> PathspecPatRes1 {
    let magic = MagicSignature.empty();
    let rest = raw;

    if (startsWith(rest, ":(")) {
        const close_opt = std.mem.indexOfScalarPos(u8, rest, 2, ')');
        if (close_opt == null) {
            return .{ pat: null, err: GixError.withDetail(GixErrorKind.InvalidInput, "unclosed pathspec magic ':('", raw) };
        }
        const close = close_opt orelse unreachable;
        const keywords = rest[2..close];
        rest = rest[close + 1 ..];

        let kpos: usize = 0;
        while (kpos < keywords.len) {
            const comma = std.mem.indexOfScalarPos(u8, keywords, kpos, ',');
            const tok = if (c := comma) keywords[kpos..c] else keywords[kpos..];
            if (eqBytes(tok, "top")) {
                magic.top = true;
            } else if (eqBytes(tok, "literal")) {
                magic.literal = true;
            } else if (eqBytes(tok, "icase")) {
                magic.icase = true;
            } else if (eqBytes(tok, "glob")) {
                magic.glob = true;
            } else if (eqBytes(tok, "exclude")) {
                magic.exclude = true;
            } else if (startsWith(tok, "attr:")) {
                // recognized attr magic
            } else if (tok.len > 0) {
                return .{ pat: null, err: GixError.withDetail(GixErrorKind.InvalidInput, "unknown pathspec magic keyword", tok) };
            }
            if (c := comma) {
                kpos = c + 1;
            } else {
                break;
            }
        }
    } else if (startsWith(rest, ":")) {
        // Short magic form: `:/`, `:!`, `:^`
        let idx: usize = 1;
        while (idx < rest.len) : (idx += 1) {
            const ch = rest[idx];
            if (ch == '/') {
                magic.top = true;
            } else if (ch == '!' or ch == '^') {
                magic.exclude = true;
            } else if (ch == ':') {
                idx += 1;
                break;
            } else {
                break;
            }
        }
        rest = rest[idx..];
    }

    const raw_dup = dupBytes(allocator, raw) orelse {
        return .{ pat: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    const norm_path = normalizeRelativePath(allocator, rest) orelse {
        unsafe { allocator.free(raw_dup); }
        return .{ pat: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };

    return .{
        pat: PathspecPattern{
            raw: raw_dup,
            path: norm_path,
            magic: magic,
        },
        err: GixError.ok(),
    };
}

fn matchPatternBytes(pat: *const PathspecPattern, candidate: []const u8) -> bool {
    if (pat.path.len == 0) return true;

    if (pat.magic.literal) {
        if (pat.magic.icase) return eqIgnoreAsciiCase(pat.path, candidate);
        return eqBytes(pat.path, candidate);
    }

    // Exact or directory-prefix match
    if (pat.magic.icase) {
        if (eqIgnoreAsciiCase(pat.path, candidate)) return true;
        if (candidate.len > pat.path.len and candidate[pat.path.len] == '/' and
            eqIgnoreAsciiCase(pat.path, candidate[0..pat.path.len]))
        {
            return true;
        }
    } else {
        if (eqBytes(pat.path, candidate)) return true;
        if (candidate.len > pat.path.len and candidate[pat.path.len] == '/' and
            eqBytes(pat.path, candidate[0..pat.path.len]))
        {
            return true;
        }
    }

    // Wildcard glob match
    if (std.mem.indexOfAny(u8, pat.path, "*?") != null) {
        return simpleGlobMatch(pat.path, candidate);
    }
    return false;
}

// ---------------------------------------------------------------------------
// Pathspec Matcher (mirroring `gix::Pathspec`)
// ---------------------------------------------------------------------------

pub struct Pathspec {
    pub patterns: GixList<PathspecPattern>,
    pub has_positive: bool,

    pub static fn empty() -> Pathspec {
        return Pathspec{
            patterns: GixList<PathspecPattern>.empty(),
            has_positive: false,
        };
    }

    pub static fn parse(allocator: std.mem.Allocator, raw_patterns: []const []const u8) -> struct { ps: Pathspec, err: GixError } {
        let ps = Pathspec.empty();
        for (raw of raw_patterns) {
            const parsed = parsePathspecPattern(allocator, raw);
            if (parsed.err.isErr()) {
                ps.deinit(allocator);
                return .{ ps: Pathspec.empty(), err: parsed.err };
            }
            if (p := parsed.pat) {
                if (!p.isExcluded()) ps.has_positive = true;
                * = ps.patterns.append(allocator, p);
            }
        }
        return .{ ps: ps, err: GixError.ok() };
    }

    pub fn isEmpty() -> bool {
        return _.patterns.isEmpty();
    }

    pub fn len() -> usize {
        return _.patterns.len();
    }

    /// Return true if `rel_path` matches this pathspec (respecting positive & `:!exclude` rules).
    pub fn matchesPath(rel_path: []const u8) -> bool {
        if (_.patterns.isEmpty()) return true;

        let included = !_.has_positive;
        for (p of _.patterns.slice()) {
            if (!p.isExcluded() and matchPatternBytes(&p, rel_path)) {
                included = true;
                break;
            }
        }
        if (!included) return false;

        for (p of _.patterns.slice()) {
            if (p.isExcluded() and matchPatternBytes(&p, rel_path)) {
                return false;
            }
        }
        return true;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.patterns.sliceMut()) {
            p.deinit(allocator);
        }
        _.patterns.deinit(allocator);
    }
}

pub fn repoPathspec(repo: *const Repository, raw_patterns: []const []const u8) -> struct { ps: Pathspec, err: GixError } {
    return Pathspec.parse(repo.allocator, raw_patterns);
}

// Named result structs for optional fields
pub struct PathspecPatRes1 {
    pub pat: PathspecPattern?,
    pub err: GixError,
}
