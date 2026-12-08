// Git `objects/info/alternates` parser, ANSI-C unquoting, relative path resolution, and cycle detection (crates.io/gix-odb@0.88.0)
const std = @import("std");
import { exists as fsExists, isDirectory as fsIsDirectory, readFileSync as fsReadFileSync } from "cap:fs";
import { OdbList, OdbError, OdbErrorKind, dupBytes, freeBytes } from "./types.cp";

/// Maximum depth of alternate chains permitted before treating as pathological.
pub const MAX_ALTERNATE_DEPTH: usize = 256;

/// An alternate object directory cycle detected during `resolveAlternates` (mirrors `gix_odb::alternate::Cycle`).
pub struct AlternateCycle {
    pub paths: OdbList<[]u8>,

    pub static fn empty(): AlternateCycle { return AlternateCycle{ paths: OdbList<[]u8>.new() }; }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.paths.len) { freeBytes(_.paths.ptr[i]); i += 1; }
        _.paths.deinit();
    }

    pub fn len(): usize { return _.paths.len; }
    pub fn isEmpty(): bool { return _.paths.len == 0; }

    /// Format as `"Alternates form a cycle -> <p0> -> <p1> ..."`.
    pub fn formatDisplay(out: *OdbList<u8>) {
        out.pushSlice("Alternates form a cycle");
        let i: usize = 0;
        while (i < _.paths.len) {
            out.pushSlice(" -> ");
            out.pushSlice(_.paths.ptr[i]);
            i += 1;
        }
    }
}

/// Result of attempting to unquote a Git ANSI-C quoted path entry.
pub struct UnquoteResult {
    pub ok: bool,
    pub bytes: OdbList<u8>,
    pub consumed: usize,

    pub static fn failure(): UnquoteResult { return UnquoteResult{ ok: false, bytes: OdbList<u8>.new(), consumed: 0 }; }
    pub fn deinit(*_) { _.bytes.deinit(); }
}

/// Undo Git ANSI-C quoting starting at `input[0] == '"'`.
/// Supports `\a`, `\b`, `\f`, `\n`, `\r`, `\t`, `\v`, `\\`, `\"`, 3-digit octal `\NNN`, and literal newlines.
pub fn unquoteAnsiC(input: []const u8): UnquoteResult {
    if (input.len < 2 || input[0] != '"') return UnquoteResult.failure();
    let out = OdbList<u8>.withCapacity(input.len);
    let i: usize = 1;
    while (i < input.len) {
        const ch = input[i];
        if (ch == '"') {
            return UnquoteResult{ ok: true, bytes: out, consumed: i + 1 };
        }
        if (ch == '\\') {
            i += 1;
            if (i >= input.len) { out.deinit(); return UnquoteResult.failure(); }
            const esc = input[i];
            if (esc == 'a') { out.push(0x07); i += 1; }
            else if (esc == 'b') { out.push(0x08); i += 1; }
            else if (esc == 'f') { out.push(0x0c); i += 1; }
            else if (esc == 'n') { out.push('\n'); i += 1; }
            else if (esc == 'r') { out.push('\r'); i += 1; }
            else if (esc == 't') { out.push('\t'); i += 1; }
            else if (esc == 'v') { out.push(0x0b); i += 1; }
            else if (esc == '\\') { out.push('\\'); i += 1; }
            else if (esc == '"') { out.push('"'); i += 1; }
            else if (esc >= '0' && esc <= '3') {
                if (i + 2 >= input.len) { out.deinit(); return UnquoteResult.failure(); }
                const d1 = input[i + 1];
                const d2 = input[i + 2];
                if (d1 < '0' || d1 > '7' || d2 < '0' || d2 > '7') { out.deinit(); return UnquoteResult.failure(); }
                const val: u32 = (@as(u32, esc - '0') << 6) | (@as(u32, d1 - '0') << 3) | @as(u32, d2 - '0');
                if (val > 255) { out.deinit(); return UnquoteResult.failure(); }
                out.push(@as(u8, @truncate(val)));
                i += 3;
            } else {
                out.deinit();
                return UnquoteResult.failure();
            }
        } else {
            out.push(ch);
            i += 1;
        }
    }
    out.deinit();
    return UnquoteResult.failure();
}

/// Returns true if `path` needs ANSI-C quoting when written to an `objects/info/alternates` file.
pub fn needsAlternateQuoting(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '#' || path[0] == '"') return true;
    let i: usize = 0;
    while (i < path.len) {
        const b = path[i];
        if (b < 0x20 || b == 0x7f || b == '"' || b == '\\') return true;
        i += 1;
    }
    return false;
}

/// Format a path using Git ANSI-C quoting if needed (or verbatim if plain).
pub fn quoteAnsiC(path: []const u8): OdbList<u8> {
    let out = OdbList<u8>.withCapacity(path.len + 4);
    if (!needsAlternateQuoting(path)) {
        out.pushSlice(path);
        return out;
    }
    out.push('"');
    let i: usize = 0;
    while (i < path.len) {
        const b = path[i];
        if (b == '\\') { out.pushSlice("\\\\"); }
        else if (b == '"') { out.pushSlice("\\\""); }
        else if (b == '\n') { out.pushSlice("\\n"); }
        else if (b == '\r') { out.pushSlice("\\r"); }
        else if (b == '\t') { out.pushSlice("\\t"); }
        else if (b == 0x07) { out.pushSlice("\\a"); }
        else if (b == 0x08) { out.pushSlice("\\b"); }
        else if (b == 0x0b) { out.pushSlice("\\v"); }
        else if (b == 0x0c) { out.pushSlice("\\f"); }
        else if (b < 0x20 || b == 0x7f) {
            out.push('\\');
            out.push('0' + ((b >> 6) & 7));
            out.push('0' + ((b >> 3) & 7));
            out.push('0' + (b & 7));
        } else {
            out.push(b);
        }
        i += 1;
    }
    out.push('"');
    return out;
}

/// Result of parsing raw `objects/info/alternates` file contents.
pub struct ParseAlternatesResult {
    pub ok: bool,
    pub paths: OdbList<[]u8>,
    pub err: OdbError,

    pub static fn success(paths: OdbList<[]u8>): ParseAlternatesResult {
        return ParseAlternatesResult{ ok: true, paths: paths, err: OdbError.ok() };
    }
    pub static fn failure(err: OdbError): ParseAlternatesResult {
        return ParseAlternatesResult{ ok: false, paths: OdbList<[]u8>.new(), err: err };
    }
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.paths.len) { freeBytes(_.paths.ptr[i]); i += 1; }
        _.paths.deinit();
    }
}

/// Parse the raw contents of an `objects/info/alternates` file from `input` into paths
/// (mirrors `gix_odb::alternate::parse`).
pub fn parseAlternates(input: []const u8): ParseAlternatesResult {
    let out = OdbList<[]u8>.new();
    let rest = input;

    while (rest.len > 0) {
        if (rest[0] == '#') {
            if (pos := std.mem.indexOfScalar(u8, rest, '\n')) {
                rest = rest[(pos + 1)..rest.len];
            } else {
                break;
            }
            continue;
        }

        let has_entry = false;
        let entry_owned: []u8 = dupBytes("");
        let consumed: usize = 0;

        if (rest[0] == '"') {
            let uq = unquoteAnsiC(rest);
            if (uq.ok) {
                consumed = uq.consumed;
                if (uq.bytes.len > 0) {
                    entry_owned = dupBytes(uq.bytes.asSlice());
                    has_entry = true;
                }
                uq.deinit();
            } else {
                uq.deinit();
                if (pos := std.mem.indexOfScalar(u8, rest, '\n')) { consumed = pos; } else { consumed = rest.len; }
                if (consumed > 0) { entry_owned = dupBytes(rest[0..consumed]); has_entry = true; }
            }
        } else {
            if (pos := std.mem.indexOfScalar(u8, rest, '\n')) { consumed = pos; } else { consumed = rest.len; }
            if (consumed > 0) { entry_owned = dupBytes(rest[0..consumed]); has_entry = true; }
        }

        const step: usize = if (consumed < rest.len) consumed + 1 else consumed;
        rest = rest[step..rest.len];

        if (has_entry) {
            if (std.mem.indexOfScalar(u8, entry_owned, 0) != null) {
                freeBytes(entry_owned);
                let k: usize = 0;
                while (k < out.len) { freeBytes(out.ptr[k]); k += 1; }
                out.deinit();
                return ParseAlternatesResult.failure(
                    OdbError.fail(OdbErrorKind.AlternateParse, "Could not obtain an alternate object directory: interior NUL byte"),
                );
            }
            out.push(entry_owned);
        }
    }

    return ParseAlternatesResult.success(out);
}

/// Returns true if `p` starts with `/`.
fn isAbsPath(p: []const u8): bool {
    return p.len > 0 && p[0] == '/';
}

/// Lexically normalize a POSIX path (collapsing `//`, `.`, and `..` segments).
fn normalizePathAlloc(input: []const u8): []u8 {
    if (input.len == 0) return dupBytes(".");
    const is_abs = isAbsPath(input);
    let segs = OdbList<[]const u8>.new();
    let i: usize = 0;
    while (i < input.len) {
        while (i < input.len && input[i] == '/') { i += 1; }
        const start = i;
        while (i < input.len && input[i] != '/') { i += 1; }
        if (i == start) break;
        const seg = input[start..i];
        if (std.mem.eql(u8, seg, ".")) {
            continue;
        } else if (std.mem.eql(u8, seg, "..")) {
            if (segs.len > 0 && !std.mem.eql(u8, segs.ptr[segs.len - 1], "..")) {
                * = segs.pop();
            } else if (!is_abs) {
                segs.push(seg);
            }
        } else {
            segs.push(seg);
        }
    }
    let out = OdbList<u8>.withCapacity(input.len + 2);
    if (is_abs) out.push('/');
    let k: usize = 0;
    while (k < segs.len) {
        if (k > 0) out.push('/');
        out.pushSlice(segs.ptr[k]);
        k += 1;
    }
    segs.deinit();
    if (out.len == 0) out.push('.');
    const res = dupBytes(out.asSlice());
    out.deinit();
    return res;
}

/// Join `base` and `rel` into a freshly allocated normalized path slice.
pub fn joinAlternatePath(base: []const u8, rel: []const u8): []u8 {
    if (isAbsPath(rel)) {
        return normalizePathAlloc(rel);
    }
    let buf = OdbList<u8>.withCapacity(base.len + rel.len + 2);
    buf.pushSlice(base);
    if (base.len > 0 && base[base.len - 1] != '/') buf.push('/');
    buf.pushSlice(rel);
    const res = normalizePathAlloc(buf.asSlice());
    buf.deinit();
    return res;
}

/// Canonicalize `dir` against `current_dir` using lexical POSIX normalization.
pub fn canonicalizeAlternatePath(dir: []const u8, current_dir: []const u8): []u8 {
    if (isAbsPath(dir)) return normalizePathAlloc(dir);
    return joinAlternatePath(current_dir, dir);
}

/// Build the `<dir>/info/alternates` path.
pub fn alternatesFilePath(objects_dir: []const u8): []u8 {
    let buf = OdbList<u8>.withCapacity(objects_dir.len + 18);
    buf.pushSlice(objects_dir);
    if (objects_dir.len > 0 && objects_dir[objects_dir.len - 1] != '/') buf.push('/');
    buf.pushSlice("info/alternates");
    const out = dupBytes(buf.asSlice());
    buf.deinit();
    return out;
}

struct PendingAltDir {
    pub parent_idx: usize?,
    pub dir: []u8,
}

struct SeenAltDir {
    pub canonical: []u8,
    pub parent_idx: usize?,
}

fn freeResolveWorklists(dirs: *OdbList<PendingAltDir>, out: *OdbList<[]u8>, seen: *OdbList<SeenAltDir>, free_out: bool) {
    while (rem := dirs.pop()) { freeBytes(rem.dir); }
    dirs.deinit();
    if (free_out) {
        let oi: usize = 0;
        while (oi < out.len) { freeBytes(out.ptr[oi]); oi += 1; }
        out.deinit();
    }
    let ci: usize = 0;
    while (ci < seen.len) { freeBytes(seen.ptr[ci].canonical); ci += 1; }
    seen.deinit();
}

fn isAncestorInChain(seen: []const SeenAltDir, start_idx: usize, target_idx: usize): bool {
    let cur: usize? = start_idx;
    let steps: usize = 0;
    while (idx := cur) {
        if (idx == target_idx) return true;
        steps += 1;
        if (steps > seen.len) return false;
        cur = seen[idx].parent_idx;
    }
    return false;
}

/// Result of resolving an `objects_directory`'s transitive `info/alternates` chain.
pub struct ResolveAlternatesResult {
    pub ok: bool,
    pub paths: OdbList<[]u8>,
    pub cycle: AlternateCycle,
    pub err: OdbError,

    pub static fn success(paths: OdbList<[]u8>): ResolveAlternatesResult {
        return ResolveAlternatesResult{ ok: true, paths: paths, cycle: AlternateCycle.empty(), err: OdbError.ok() };
    }
    pub static fn cycleErr(cycle: AlternateCycle): ResolveAlternatesResult {
        return ResolveAlternatesResult{ ok: false, paths: OdbList<[]u8>.new(), cycle: cycle, err: OdbError.fail(OdbErrorKind.AlternateCycle, "Alternates form a cycle") };
    }
    pub static fn failure(err: OdbError): ResolveAlternatesResult {
        return ResolveAlternatesResult{ ok: false, paths: OdbList<[]u8>.new(), cycle: AlternateCycle.empty(), err: err };
    }
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.paths.len) { freeBytes(_.paths.ptr[i]); i += 1; }
        _.paths.deinit();
        _.cycle.deinit();
    }
}

/// Resolve alternate object directories listed in `<objects_directory>/info/alternates`
/// recursively with cycle detection (mirrors `gix_odb::alternate::resolve`).
pub fn resolveAlternates(objects_directory: []const u8, current_dir: []const u8): ResolveAlternatesResult {
    let dirs = OdbList<PendingAltDir>.new();
    let out = OdbList<[]u8>.new();
    let seen = OdbList<SeenAltDir>.new();

    dirs.push(PendingAltDir{ parent_idx: null, dir: dupBytes(objects_directory) });

    while (frame := dirs.pop()) {
        const canonical = canonicalizeAlternatePath(frame.dir, current_dir);

        let found_seen: usize? = null;
        let si: usize = 0;
        while (si < seen.len) {
            if (std.mem.eql(u8, seen.ptr[si].canonical, canonical)) { found_seen = si; break; }
            si += 1;
        }

        if (seen_idx := found_seen) {
            freeBytes(canonical);
            freeBytes(frame.dir);
            if (pidx := frame.parent_idx) {
                if (isAncestorInChain(seen.asSlice(), pidx, seen_idx)) {
                    let cycle = AlternateCycle.empty();
                    let cur: usize? = pidx;
                    while (cidx := cur) {
                        cycle.paths.push(dupBytes(seen.ptr[cidx].canonical));
                        if (cidx == seen_idx) break;
                        cur = seen.ptr[cidx].parent_idx;
                    }
                    cycle.paths.reverse();
                    freeResolveWorklists(&dirs, &out, &seen, true);
                    return ResolveAlternatesResult.cycleErr(cycle);
                }
            }
            continue;
        }

        const idx = seen.len;
        seen.push(SeenAltDir{ canonical: canonical, parent_idx: frame.parent_idx });

        const alt_path = alternatesFilePath(frame.dir);
        let has_file = false;
        let file_bytes: []u8 = dupBytes("");
        if (fsExists(alt_path) && !fsIsDirectory(alt_path)) {
            const content = fsReadFileSync(alt_path);
            freeBytes(file_bytes);
            file_bytes = dupBytes(content);
            has_file = true;
        }
        freeBytes(alt_path);

        if (has_file) {
            let parsed = parseAlternates(file_bytes);
            freeBytes(file_bytes);
            if (!parsed.ok) {
                const err = parsed.err;
                parsed.deinit();
                freeBytes(frame.dir);
                freeResolveWorklists(&dirs, &out, &seen, true);
                return ResolveAlternatesResult.failure(err);
            }
            let pi: usize = parsed.paths.len;
            while (pi > 0) {
                pi -= 1;
                dirs.push(PendingAltDir{
                    parent_idx: idx,
                    dir: joinAlternatePath(objects_directory, parsed.paths.ptr[pi]),
                });
            }
            parsed.deinit();
        } else {
            freeBytes(file_bytes);
        }

        if (frame.parent_idx != null) {
            out.push(frame.dir);
        } else {
            freeBytes(frame.dir);
        }
    }

    freeResolveWorklists(&dirs, &out, &seen, false);
    return ResolveAlternatesResult.success(out);
}
