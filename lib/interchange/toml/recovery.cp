// Source: crates.io/toml (https://github.com/toml-rs/toml)
// Fault-tolerant partial TOML document recovery, Levenshtein key suggestions, and automated syntax repair helpers.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { TomlSpan } from "./spanned.cp";
import { Source } from "./source.cp";
import { ParseError, VecErrorSink } from "./error.cp";
import { Token, TokenKind, Lexer } from "./lexer.cp";
import { TomlEvent, EventKind, VecEventReceiver, Parser } from "./parser.cp";
import { BufferStringBuilder, decodeKey } from "./decoder_string.cp";
import { decodeScalar, DecodedScalar, ScalarKind } from "./decoder_scalar.cp";

/// Compile-time feature gate for fault-tolerant TOML recovery and fuzzy key suggestions.
const FEATURE_TOML_RECOVERY: bool = true;

/// A single recovered `key = value` entry extracted even when neighboring lines contain syntax errors.
pub struct RecoveredEntry {
    /// Owned decoded key string.
    pub key: []u8 = "",
    /// Byte span of the key.
    pub key_span: TomlSpan = TomlSpan{},
    /// Raw slice of the value (if present).
    pub raw_value: []const u8 = "",
    /// Byte span of the value.
    pub value_span: TomlSpan = TomlSpan{},
    /// Classified scalar kind (if value was a scalar).
    pub scalar_kind: ScalarKind? = null,
    /// `true` if this entry was parsed cleanly without errors.
    pub is_clean: bool = true,
}

/// A recovered `[table]` or `[[array]]` section with all valid entries extracted inside it.
pub struct RecoveredSection {
    /// Owned header path (empty string `""` for root section).
    pub header: []u8 = "",
    /// `true` if this section was declared via `[[array.of.tables]]`.
    pub is_array_table: bool = false,
    /// Byte span of the header.
    pub header_span: TomlSpan = TomlSpan{},
    /// Recovered entries inside this section.
    pub entries: ManagedVec<RecoveredEntry> = ManagedVec<RecoveredEntry>.init(std.heap.page_allocator),

    /// Releases owned header and entry keys.
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.header.len > 0) {
            unsafe {
                allocator.free(_.header);
            }
        }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.len > 0) {
                unsafe {
                    allocator.free(_.entries.items[i].key);
                }
            }
            i += 1;
        }
        _.entries.deinit();
    }
}

/// Fault-tolerant partial document built by `parseRecoveredDocument` even on malformed TOML input.
pub struct RecoveredDocument {
    /// Allocator owning all recovered sections and errors.
    pub allocator: std.mem.Allocator,
    /// Recovered sections in source order (index 0 is always root `""`).
    pub sections: ManagedVec<RecoveredSection> = ManagedVec<RecoveredSection>.init(std.heap.page_allocator),
    /// All syntax/decode errors collected during recovery.
    pub errors: ManagedVec<ParseError> = ManagedVec<ParseError>.init(std.heap.page_allocator),

    /// Creates a new `RecoveredDocument`.
    pub static fn init(allocator: std.mem.Allocator): !RecoveredDocument {
        let secs = ManagedVec<RecoveredSection>.init(allocator);
        errdefer secs.deinit();
        secs.push(RecoveredSection{
            header: "",
            is_array_table: false,
            header_span: TomlSpan{},
            entries: ManagedVec<RecoveredEntry>.init(allocator),
        }) catch return error.OutOfMemory;
        return RecoveredDocument{
            allocator: allocator,
            sections: secs,
            errors: ManagedVec<ParseError>.init(allocator),
        };
    }

    /// Releases all recovered sections and errors.
    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.sections.items.len) {
            _.sections.items[i].deinit(_.allocator);
            i += 1;
        }
        _.sections.deinit();
        _.errors.deinit();
    }

    /// Returns total number of recovered entries across all sections.
    pub fn totalEntries(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.sections.items.len) {
            total += _.sections.items[i].entries.items.len;
            i += 1;
        }
        return total;
    }

    /// Returns `true` if zero parse errors were encountered.
    pub fn isErrorFree(): bool {
        return _.errors.items.len == 0;
    }
}

/// Parses `input` in fault-tolerant recovery mode, preserving all valid sections and entries alongside errors.
@cfg(FEATURE_TOML_RECOVERY)
pub fn parseRecoveredDocument(allocator: std.mem.Allocator, input: []const u8): !RecoveredDocument {
    let doc = try RecoveredDocument.init(allocator);
    errdefer doc.deinit();

    let source = Source.new(input);
    let events = VecEventReceiver.init(allocator);
    defer events.deinit();
    let errors = VecErrorSink.init(allocator);
    defer errors.deinit();

    try Parser.parseDocument(allocator, source, &events, &errors);
    let err_items = errors.items();
    let ei: usize = 0;
    while (ei < err_items.len) {
        doc.errors.push(err_items[ei]) catch return error.OutOfMemory;
        ei += 1;
    }

    let sb = BufferStringBuilder.init(allocator);
    defer sb.deinit();
    let dec_errs = VecErrorSink.init(allocator);
    defer dec_errs.deinit();

    let evs = events.items();
    let i: usize = 0;
    let inline_depth: usize = 0;

    while (i < evs.len) {
        let ev = evs[i];
        if (ev.kind == .InlineTableOpen or ev.kind == .ArrayOpen) {
            inline_depth += 1;
            i += 1;
            continue;
        }
        if (ev.kind == .InlineTableClose or ev.kind == .ArrayClose) {
            if (inline_depth > 0) {
                inline_depth -= 1;
            }
            i += 1;
            continue;
        }
        if (inline_depth > 0) {
            i += 1;
            continue;
        }

        if (ev.kind == .StdTableOpen or ev.kind == .ArrayTableOpen) {
            let is_aot = ev.kind == .ArrayTableOpen;
            let start_pos = ev.span.start;
            let end_pos = ev.span.end;
            let hbuf = OwnedBytes.init(allocator);
            errdefer hbuf.deinit();
            i += 1;
            while (i < evs.len) {
                let cur = evs[i];
                if (cur.kind == .StdTableClose or cur.kind == .ArrayTableClose) {
                    end_pos = cur.span.end;
                    i += 1;
                    break;
                }
                if (cur.kind == .SimpleKey) {
                    if (hbuf.items.len > 0) {
                        hbuf.appendByte('.') catch return error.OutOfMemory;
                    }
                    if (raw := source.getEncoded(cur.span, cur.encoding)) {
                        dec_errs.clear();
                        decodeKey(raw, cur.span.start, &sb, &dec_errs);
                        hbuf.appendSlice(sb.asStr()) catch return error.OutOfMemory;
                    }
                }
                i += 1;
            }
            let owned_hdr = hbuf.toOwnedSlice() catch return error.OutOfMemory;
            doc.sections.push(RecoveredSection{
                header: owned_hdr,
                is_array_table: is_aot,
                header_span: TomlSpan.new(start_pos, end_pos),
                entries: ManagedVec<RecoveredEntry>.init(allocator),
            }) catch return error.OutOfMemory;
            continue;
        }

        if (ev.kind == .SimpleKey) {
            let kstart = ev.span.start;
            let kend = ev.span.end;
            let kbuf = OwnedBytes.init(allocator);
            errdefer kbuf.deinit();
            while (i < evs.len) {
                let cur = evs[i];
                if (cur.kind == .SimpleKey) {
                    if (kbuf.items.len > 0) {
                        kbuf.appendByte('.') catch return error.OutOfMemory;
                    }
                    if (raw := source.getEncoded(cur.span, cur.encoding)) {
                        dec_errs.clear();
                        decodeKey(raw, cur.span.start, &sb, &dec_errs);
                        kbuf.appendSlice(sb.asStr()) catch return error.OutOfMemory;
                    }
                    kend = cur.span.end;
                    i += 1;
                    continue;
                }
                if (cur.kind == .KeySep or cur.kind == .Whitespace) {
                    i += 1;
                    continue;
                }
                break;
            }
            let saw_eq = false;
            if (i < evs.len and evs[i].kind == .KeyValSep) {
                saw_eq = true;
                i += 1;
            }
            while (i < evs.len and evs[i].kind == .Whitespace) {
                i += 1;
            }
            let raw_val: []const u8 = "";
            let val_span = TomlSpan{};
            let skind: ScalarKind? = null;
            if (saw_eq and i < evs.len and evs[i].kind == .Scalar) {
                let sev = evs[i];
                val_span = sev.span.toTomlSpan();
                if (raw := source.getEncoded(sev.span, sev.encoding)) {
                    raw_val = raw.asStr();
                    dec_errs.clear();
                    let decoded = decodeScalar(raw, sev.span.start, &sb, &dec_errs);
                    skind = decoded.kind;
                }
                i += 1;
            }
            let owned_k = kbuf.toOwnedSlice() catch return error.OutOfMemory;
            let cur_sec = &doc.sections.items[doc.sections.items.len - 1];
            cur_sec.entries.push(RecoveredEntry{
                key: owned_k,
                key_span: TomlSpan.new(kstart, kend),
                raw_value: raw_val,
                value_span: val_span,
                scalar_kind: skind,
                is_clean: saw_eq and dec_errs.isEmpty(),
            }) catch return error.OutOfMemory;
            continue;
        }
        i += 1;
    }
    return doc;
}

/// Computes the Levenshtein edit distance between ASCII/UTF-8 byte slices `a` and `b`
/// (used for "did you mean `...`?" key suggestions on unknown-field errors).
@cfg(FEATURE_TOML_RECOVERY)
pub fn levenshteinDistance(allocator: std.mem.Allocator, a: []const u8, b: []const u8): !usize {
    if (a.len == 0) { return b.len; }
    if (b.len == 0) { return a.len; }

    let prev = ManagedVec<usize>.init(allocator);
    defer prev.deinit();
    prev.reserve(b.len + 1) catch return error.OutOfMemory;
    let curr = ManagedVec<usize>.init(allocator);
    defer curr.deinit();
    curr.reserve(b.len + 1) catch return error.OutOfMemory;

    let j: usize = 0;
    while (j <= b.len) {
        prev.push(j) catch return error.OutOfMemory;
        curr.push(0) catch return error.OutOfMemory;
        j += 1;
    }

    let i: usize = 0;
    while (i < a.len) {
        curr.items[0] = i + 1;
        let k: usize = 0;
        while (k < b.len) {
            let cost: usize = if (a[i] == b[k]) { 0 } else { 1 };
            let del_cost = prev.items[k + 1] + 1;
            let ins_cost = curr.items[k] + 1;
            let sub_cost = prev.items[k] + cost;
            let best = del_cost;
            if (ins_cost < best) { best = ins_cost; }
            if (sub_cost < best) { best = sub_cost; }
            curr.items[k + 1] = best;
            k += 1;
        }
        let m: usize = 0;
        while (m <= b.len) {
            prev.items[m] = curr.items[m];
            m += 1;
        }
        i += 1;
    }
    return prev.items[b.len];
}

/// Finds the closest candidate key to `typo` within `max_distance` edits, or `null` if none is close enough.
@cfg(FEATURE_TOML_RECOVERY)
pub fn findClosestKey(
    allocator: std.mem.Allocator,
    typo: []const u8,
    candidates: []const []const u8,
    max_distance: usize,
): !([]const u8)? {
    let best_key: ([]const u8)? = null;
    let best_dist: usize = max_distance + 1;
    let i: usize = 0;
    while (i < candidates.len) {
        let d = try levenshteinDistance(allocator, typo, candidates[i]);
        if (d < best_dist) {
            best_dist = d;
            best_key = candidates[i];
        }
        i += 1;
    }
    return best_key;
}

/// Repairs common mechanical TOML formatting issues (UTF-8 BOM, bare CR, trailing spaces, missing final newline).
@cfg(FEATURE_TOML_RECOVERY)
pub fn repairCommonSyntaxMistakes(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let src = input;
    // Strip UTF-8 BOM if present
    if (src.len >= 3 and src[0] == 0xEF and src[1] == 0xBB and src[2] == 0xBF) {
        src = src[3..src.len];
    }
    let out = OwnedBytes.init(allocator);
    errdefer out.deinit();

    let i: usize = 0;
    while (i < src.len) {
        let line_start = i;
        while (i < src.len and src[i] != '\n' and src[i] != '\r') {
            i += 1;
        }
        // Trim trailing horizontal whitespace on this line
        let trimmed_end = i;
        while (trimmed_end > line_start and (src[trimmed_end - 1] == ' ' or src[trimmed_end - 1] == '\t')) {
            trimmed_end -= 1;
        }
        out.appendSlice(src[line_start..trimmed_end]) catch return error.OutOfMemory;
        if (i < src.len) {
            if (src[i] == '\r' and i + 1 < src.len and src[i + 1] == '\n') {
                i += 2;
            } else {
                i += 1;
            }
            out.appendByte('\n') catch return error.OutOfMemory;
        }
    }
    if (out.items.len > 0 and out.items[out.items.len - 1] != '\n') {
        out.appendByte('\n') catch return error.OutOfMemory;
    }
    return out.toOwnedSlice() catch return error.OutOfMemory;
}
