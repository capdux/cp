// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Git worktree/odb filter pipeline: EOL normalization (CRLF/LF/autocrlf), $Id$ ident filter, clean/smudge drivers, encoding.
// Ported from `src/filter.rs` and `src/repository/filter.rs`.

const std = @import("std");
import { ObjectId, Kind as HashKind } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    Repository,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
} from "./types.cp";
import {
    AutoCrlf,
    Eol,
} from "./config_tree.cp";
import {
    Snapshot,
} from "./config_snapshot.cp";
import {
    AttributesStack,
    repoAttributes,
} from "./repository_core.cp";
import { computeObjectIdForBytes } from "./object_core.cp";

// ---------------------------------------------------------------------------
// EOL & Text Classification
// ---------------------------------------------------------------------------

pub enum EolMode {
    None,
    Lf,
    CrLf,
}

pub enum TextMode {
    Unspecified,
    Text,
    Binary,
    Auto,
}

pub struct TextStats {
    pub total_bytes: usize,
    pub nul_bytes: usize,
    pub cr_count: usize,
    pub lf_count: usize,
    pub crlf_count: usize,
    pub lone_cr_count: usize,
    pub lone_lf_count: usize,
    pub printable_count: usize,
    pub non_printable_count: usize,

    pub fn isBinary() -> bool {
        if (_.nul_bytes > 0) return true;
        if (_.total_bytes == 0) return false;
        // Git heuristic: > 1% non-printable control chars (excluding \t, \n, \r, \x0c, \x1b)
        return (_.non_printable_count * 100) > _.total_bytes;
    }

    pub fn hasMixedLineEndings() -> bool {
        return _.crlf_count > 0 and _.lone_lf_count > 0;
    }
}

pub fn analyzeTextStats(data: []const u8) -> TextStats {
    const sample_len = if (data.len < 8000) data.len else 8000;
    let stats = TextStats{
        total_bytes: sample_len,
        nul_bytes: 0,
        cr_count: 0,
        lf_count: 0,
        crlf_count: 0,
        lone_cr_count: 0,
        lone_lf_count: 0,
        printable_count: 0,
        non_printable_count: 0,
    };
    let i: usize = 0;
    while (i < sample_len) : (i += 1) {
        const b = data[i];
        if (b == 0) {
            stats.nul_bytes += 1;
            stats.non_printable_count += 1;
        } else if (b == '\r') {
            stats.cr_count += 1;
            if (i + 1 < sample_len and data[i + 1] == '\n') {
                stats.crlf_count += 1;
            } else {
                stats.lone_cr_count += 1;
            }
            stats.printable_count += 1;
        } else if (b == '\n') {
            stats.lf_count += 1;
            if (i == 0 or data[i - 1] != '\r') {
                stats.lone_lf_count += 1;
            }
            stats.printable_count += 1;
        } else if (b == '\t' or b == 0x0c or b == 0x1b or b >= 0x20) {
            stats.printable_count += 1;
        } else {
            stats.non_printable_count += 1;
        }
    }
    return stats;
}

/// Convert all `\r\n` sequences to `\n` (worktree -> git ODB normalization).
pub fn convertCrLfToLf(allocator: std.mem.Allocator, input: []const u8) -> ([]u8)? {
    let buf = ByteBuf.empty();
    if (!buf.reserve(allocator, input.len)) return null;
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r' and i + 1 < input.len and input[i + 1] == '\n') {
            * = buf.append(allocator, '\n');
            i += 2;
        } else {
            * = buf.append(allocator, input[i]);
            i += 1;
        }
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

/// Convert all lone `\n` sequences to `\r\n` (git ODB -> worktree checkout).
pub fn convertLfToCrLf(allocator: std.mem.Allocator, input: []const u8) -> ([]u8)? {
    let buf = ByteBuf.empty();
    if (!buf.reserve(allocator, input.len)) return null;
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        if (input[i] == '\n' and (i == 0 or input[i - 1] != '\r')) {
            if (!buf.append(allocator, '\r')) { buf.deinit(allocator); return null; }
        }
        if (!buf.append(allocator, input[i])) { buf.deinit(allocator); return null; }
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

// ---------------------------------------------------------------------------
// `$Id$` Ident Filter (clean & smudge)
// ---------------------------------------------------------------------------

/// Undo `$Id: <hex>$` back to `$Id$` (worktree -> git ODB).
pub fn identClean(allocator: std.mem.Allocator, input: []const u8) -> ([]u8)? {
    let buf = ByteBuf.empty();
    let i: usize = 0;
    while (i < input.len) {
        if (i + 5 <= input.len and eqBytes(input[i .. i + 5], "$Id: ")) {
            // Find closing '$' before newline
            let j = i + 5;
            let closed = false;
            while (j < input.len and input[j] != '\n' and input[j] != '\r') : (j += 1) {
                if (input[j] == '$') {
                    closed = true;
                    break;
                }
            }
            if (closed) {
                if (!buf.appendSlice(allocator, "$Id$")) { buf.deinit(allocator); return null; }
                i = j + 1;
                continue;
            }
        }
        if (!buf.append(allocator, input[i])) { buf.deinit(allocator); return null; }
        i += 1;
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

/// Expand `$Id$` into `$Id: <blob_oid_hex>$` (git ODB -> worktree).
pub fn identSmudge(allocator: std.mem.Allocator, input: []const u8, hash_kind: HashKind) -> ([]u8)? {
    const oid = computeObjectIdForBytes(hash_kind, ObjectKind.Blob, input);
    let hex_buf: [64]u8 = undefined;
    const hex = oid.toHexInto(&hex_buf);

    let buf = ByteBuf.empty();
    let i: usize = 0;
    while (i < input.len) {
        if (i + 4 <= input.len and eqBytes(input[i .. i + 4], "$Id$")) {
            if (!buf.appendSlice(allocator, "$Id: ")) { buf.deinit(allocator); return null; }
            if (!buf.appendSlice(allocator, hex)) { buf.deinit(allocator); return null; }
            if (!buf.append(allocator, '$')) { buf.deinit(allocator); return null; }
            i += 4;
            continue;
        }
        if (!buf.append(allocator, input[i])) { buf.deinit(allocator); return null; }
        i += 1;
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

// ---------------------------------------------------------------------------
// Filter Driver & Pipeline
// ---------------------------------------------------------------------------

pub struct FilterDriver {
    pub name: []u8,
    pub clean: ([]u8)?,
    pub smudge: ([]u8)?,
    pub process: ([]u8)?,
    pub required: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.name);
        if (v := _.clean) freeBytes(allocator, v);
        if (v := _.smudge) freeBytes(allocator, v);
        if (v := _.process) freeBytes(allocator, v);
    }
}

pub struct FilterOutcome {
    pub data: []u8,
    pub changed: bool,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.data);
        _.data = emptyU8Slice();
    }
}

pub struct FilterPipeline {
    pub repo: *const Repository,
    pub attrs: AttributesStack,
    pub drivers: GixList<FilterDriver>,
    pub autocrlf: AutoCrlf,
    pub core_eol: Eol,

    pub static fn fromRepo(repo: *const Repository) -> FilterPipeline {
        const snap = Snapshot.fromRepo(repo);
        const autocrlf: AutoCrlf = switch (repo.config.autocrlf) {
            1 => AutoCrlf.True,
            2 => AutoCrlf.Input,
            else => AutoCrlf.False,
        };
        const core_eol: Eol = switch (repo.config.eol) {
            1 => Eol.Lf,
            2 => Eol.CrLf,
            else => Eol.Native,
        };

        let drivers = GixList<FilterDriver>.empty();
        let names = snap.subsectionNames(repo.allocator, "filter");
        for (dname of names.slice()) {
            const ndup = dupBytes(repo.allocator, dname) orelse continue;
            let clean_dup: ([]u8)? = null;
            if (c := snap.stringBy("filter", dname, "clean")) clean_dup = dupBytes(repo.allocator, c);
            let smudge_dup: ([]u8)? = null;
            if (s := snap.stringBy("filter", dname, "smudge")) smudge_dup = dupBytes(repo.allocator, s);
            let proc_dup: ([]u8)? = null;
            if (p := snap.stringBy("filter", dname, "process")) proc_dup = dupBytes(repo.allocator, p);
            const req = snap.booleanBy("filter", dname, "required") orelse false;
            * = drivers.append(repo.allocator, FilterDriver{
                name: ndup,
                clean: clean_dup,
                smudge: smudge_dup,
                process: proc_dup,
                required: req,
            });
        }
        names.deinit(repo.allocator);

        return FilterPipeline{
            repo: repo,
            attrs: repoAttributes(repo),
            drivers: drivers,
            autocrlf: autocrlf,
            core_eol: core_eol,
        };
    }

    pub fn resolveTextMode(rel_path: []const u8) -> TextMode {
        if (bin := _.attrs.lookup(rel_path, "binary")) {
            if (eqBytes(bin, "set")) return TextMode.Binary;
        }
        if (txt := _.attrs.lookup(rel_path, "text")) {
            if (eqBytes(txt, "set")) return TextMode.Text;
            if (eqBytes(txt, "unset")) return TextMode.Binary;
            if (eqBytes(txt, "auto")) return TextMode.Auto;
        }
        return TextMode.Unspecified;
    }

    pub fn resolveEolMode(rel_path: []const u8) -> EolMode {
        if (e := _.attrs.lookup(rel_path, "eol")) {
            if (eqIgnoreAsciiCase(e, "lf")) return EolMode.Lf;
            if (eqIgnoreAsciiCase(e, "crlf")) return EolMode.CrLf;
        }
        if (_.autocrlf == AutoCrlf.True) return EolMode.CrLf;
        if (_.autocrlf == AutoCrlf.Input) return EolMode.Lf;
        return switch (_.core_eol) {
            .Lf => EolMode.Lf,
            .CrLf => EolMode.CrLf,
            .Native => EolMode.None,
        };
    }

    pub fn hasIdentAttr(rel_path: []const u8) -> bool {
        if (v := _.attrs.lookup(rel_path, "ident")) {
            return eqBytes(v, "set");
        }
        return false;
    }

    pub fn findDriver(name: []const u8) -> FilterDriver? {
        for (d of _.drivers.slice()) {
            if (eqBytes(d.name, name)) return d;
        }
        return null;
    }

    /// Convert worktree bytes into canonical Git ODB bytes (ident clean + CRLF->LF).
    pub fn convertToGit(allocator: std.mem.Allocator, rel_path: []const u8, input: []const u8) -> FilterOutcome {
        let cur = dupBytes(allocator, input) orelse {
            return FilterOutcome{ data: emptyU8Slice(), changed: false, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };
        let changed = false;

        // 1. $Id$ clean
        if (_.hasIdentAttr(rel_path)) {
            if (cleaned := identClean(allocator, cur)) {
                if (!eqBytes(cleaned, cur)) changed = true;
                unsafe { allocator.free(cur); }
                cur = cleaned;
            }
        }

        // 2. EOL normalization to LF
        const text_mode = _.resolveTextMode(rel_path);
        let should_norm = false;
        switch (text_mode) {
            .Text => should_norm = true,
            .Binary => should_norm = false,
            .Auto => {
                const stats = analyzeTextStats(cur);
                should_norm = !stats.isBinary();
            },
            .Unspecified => {
                if (_.autocrlf != AutoCrlf.False) {
                    const stats = analyzeTextStats(cur);
                    should_norm = !stats.isBinary();
                }
            },
        }
        if (should_norm) {
            if (normed := convertCrLfToLf(allocator, cur)) {
                if (!eqBytes(normed, cur)) changed = true;
                unsafe { allocator.free(cur); }
                cur = normed;
            }
        }

        return FilterOutcome{ data: cur, changed: changed, err: GixError.ok() };
    }

    /// Convert Git ODB bytes into worktree bytes (LF->CRLF + ident smudge).
    pub fn convertToWorktree(allocator: std.mem.Allocator, rel_path: []const u8, input: []const u8) -> FilterOutcome {
        let cur = dupBytes(allocator, input) orelse {
            return FilterOutcome{ data: emptyU8Slice(), changed: false, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };
        let changed = false;

        // 1. EOL checkout conversion
        const text_mode = _.resolveTextMode(rel_path);
        const eol_mode = _.resolveEolMode(rel_path);
        if (eol_mode == EolMode.CrLf and text_mode != TextMode.Binary) {
            let apply_crlf = text_mode == TextMode.Text;
            if (!apply_crlf) {
                const stats = analyzeTextStats(cur);
                apply_crlf = !stats.isBinary();
            }
            if (apply_crlf) {
                if (conv := convertLfToCrLf(allocator, cur)) {
                    if (!eqBytes(conv, cur)) changed = true;
                    unsafe { allocator.free(cur); }
                    cur = conv;
                }
            }
        }

        // 2. $Id$ smudge
        if (_.hasIdentAttr(rel_path)) {
            if (smudged := identSmudge(allocator, cur, _.repo.config.object_hash)) {
                if (!eqBytes(smudged, cur)) changed = true;
                unsafe { allocator.free(cur); }
                cur = smudged;
            }
        }

        return FilterOutcome{ data: cur, changed: changed, err: GixError.ok() };
    }

    pub fn deinit(*_) {
        const alloc = _.repo.allocator;
        _.attrs.deinit(alloc);
        for (d of _.drivers.sliceMut()) {
            d.deinit(alloc);
        }
        _.drivers.deinit(alloc);
    }
}
