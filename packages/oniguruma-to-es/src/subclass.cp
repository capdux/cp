import { CaptureInfo, CaptureTransferEntry, TransformStrategy } from "./transform.cp";
const std = @import("std");

pub struct CaptureMapEntry {
    es_index: u32,
    user_index: u32,
    hidden: bool,
    transfer_to: u32,
}

pub struct CaptureMap {
    entries: []CaptureMapEntry,
    user_capture_count: u32,
}

pub struct NameMapEntry {
    js_name: []const u8,
    orig_name: []const u8,
    user_index: u32,
}

pub struct NameMap {
    entries: []NameMapEntry,
}

pub struct MatchSpan {
    start: usize,
    end: usize,
    matched: bool,
}

pub struct EmulatedMatch {
    full_match: []const u8,
    index: usize,
    input: []const u8,
    captures: []([]const u8)?,
    indices: []MatchSpan,
}

pub struct EmulatedRegExpOptions {
    hidden_captures: []const u32 = &.{},
    transfers: []const CaptureTransferEntry = &.{},
    strategy: TransformStrategy = TransformStrategy{},
    has_indices: bool = false,
}

pub struct EmulatedRegExp {
    source: []const u8,
    flags: []const u8,
    capture_map: CaptureMap,
    name_map: NameMap,
    strategy: TransformStrategy,
    last_index: usize = 0,
}

pub fn createCaptureMap(alloc: std.mem.Allocator, captures: []const CaptureInfo, transfers: []const CaptureTransferEntry): !CaptureMap {
    let entries: std.ArrayList(CaptureMapEntry) = .empty;
    let user_count: u32 = 0;

    for (c of captures) {
        let transfer_to: u32 = 0;
        for (t of transfers) {
            if (t.from_index == c.es_index) {
                transfer_to = t.to_index;
                break;
            }
        }
        if (!c.hidden) {
            user_count += 1;
        }
        try entries.append(alloc, CaptureMapEntry{
            es_index: c.es_index,
            user_index: if (c.hidden) 0 else user_count,
            hidden: c.hidden,
            transfer_to: transfer_to,
        });
    }

    return CaptureMap{
        entries: try entries.toOwnedSlice(alloc),
        user_capture_count: user_count,
    };
}

pub fn createNameMap(alloc: std.mem.Allocator, captures: []const CaptureInfo): !NameMap {
    let entries: std.ArrayList(NameMapEntry) = .empty;
    let user_idx: u32 = 0;

    for (c of captures) {
        if (c.hidden) continue;
        user_idx += 1;
        if (c.orig_name.len > 0) {
            try entries.append(alloc, NameMapEntry{
                js_name: c.js_name,
                orig_name: c.orig_name,
                user_index: user_idx,
            });
        }
    }

    return NameMap{
        entries: try entries.toOwnedSlice(alloc),
    };
}

/// Remaps raw ES capture array (1-indexed after full match) into user-visible captures,
/// filtering out hidden atomic/possessive helper captures and applying transfer rules.
pub fn remapRawCaptures(alloc: std.mem.Allocator, cmap: CaptureMap, raw_captures: []const ([]const u8)?): ![]([]const u8)? {
    let out = try unsafe { alloc.alloc(([]const u8)?, cmap.user_capture_count) };
    for (i of 0..out.len) {
        out[i] = null;
    }
    for (entry of cmap.entries) {
        if (entry.es_index == 0) continue;
        const raw_pos: usize = usize(entry.es_index - 1);
        if (raw_pos >= raw_captures.len) continue;
        const val = raw_captures[raw_pos];
        if (!entry.hidden && entry.user_index > 0 && entry.user_index <= cmap.user_capture_count) {
            out[usize(entry.user_index - 1)] = val;
        } else if (entry.transfer_to > 0 && entry.transfer_to <= cmap.user_capture_count) {
            if (val != null) {
                out[usize(entry.transfer_to - 1)] = val;
            }
        }
    }
    return out;
}

/// Adjusts match index and optional span indices when matching against a sliced substring at `offset`.
pub fn adjustMatchDetailsForOffset(alloc: std.mem.Allocator, m: EmulatedMatch, offset: usize, full_input: []const u8): !EmulatedMatch {
    let new_indices = try unsafe { alloc.alloc(MatchSpan, m.indices.len) };
    for (i of 0..m.indices.len) {
        const sp = m.indices[i];
        if (sp.matched) {
            new_indices[i] = MatchSpan{
                start: sp.start + offset,
                end: sp.end + offset,
                matched: true,
            };
        } else {
            new_indices[i] = sp;
        }
    }
    return EmulatedMatch{
        full_match: m.full_match,
        index: m.index + offset,
        input: full_input,
        captures: m.captures,
        indices: new_indices,
    };
}

pub fn resolveOriginalGroupName(nmap: NameMap, js_name: []const u8): ([]const u8)? {
    for (entry of nmap.entries) {
        if (std.mem.eql(u8, entry.js_name, js_name)) {
            return entry.orig_name;
        }
    }
    return null;
}

pub fn lookupNamedCaptureValue(nmap: NameMap, user_captures: []const ([]const u8)?, orig_name: []const u8): ([]const u8)? {
    for (entry of nmap.entries) {
        if (std.mem.eql(u8, entry.orig_name, orig_name)) {
            if (entry.user_index > 0 && usize(entry.user_index - 1) < user_captures.len) {
                if (val := user_captures[usize(entry.user_index - 1)]) {
                    return val;
                }
            }
        }
    }
    return null;
}

pub fn buildEmulatedRegExp(
    alloc: std.mem.Allocator,
    source: []const u8,
    flags: []const u8,
    captures: []const CaptureInfo,
    transfers: []const CaptureTransferEntry,
    strategy: TransformStrategy,
): !EmulatedRegExp {
    const cmap = try createCaptureMap(alloc, captures, transfers);
    const nmap = try createNameMap(alloc, captures);
    return EmulatedRegExp{
        source: source,
        flags: flags,
        capture_map: cmap,
        name_map: nmap,
        strategy: strategy,
        last_index: 0,
    };
}
