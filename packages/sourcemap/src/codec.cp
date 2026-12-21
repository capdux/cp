// SourceMap v3 JSON + VLQ decoder, encoder, data URL codec, and reference detector.
// Reuses `cap:json` (JSON.parse, JsonValue, quoteJsonString) and `cap:base64` (encodeAlloc, decodeAlloc).
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { JSON, JsonValue, quoteJsonString } from "cap:json";
import { encodeAlloc, decodeAlloc } from "cap:base64";
import { DebugId, NO_ID, SourceMapError } from "./errors.cp";
import {
    DecodedMap,
    HermesFunctionMap,
    HermesScopeOffset,
    RawToken,
    SourceMap,
    SourceMapHermes,
    SourceMapIndex,
    SourceMapSection,
} from "./types.cp";
import {
    encodeUnsignedVlqList,
    encodeVlq,
    parseUnsignedVlqList,
    parseVlqSegmentInto,
} from "./vlq.cp";
import { resolveRelativeUrl, stripJunkHeader } from "./utils.cp";

/// Decodes any SourceMap v3 JSON byte slice into a `DecodedMap` (`.regular`, `.index`, or `.hermes`).
/// Automatically strips optional XSSI `)]}'` headers and UTF-8 BOM.
pub fn decodeSlice(allocator: std.mem.Allocator, raw_slice: []const u8): DecodedMap! {
    const content = stripJunkHeader(raw_slice);
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();

    const root = JSON.parse(arena.allocator(), content) catch return error.BadJson;
    if (!root.isObject()) return error.BadJson;

    // Indexed sourcemap if `sections` array is present
    if (sections_val := root.get("sections")) {
        if (sections_val.isArray()) {
            const idx = try decodeIndexFromJson(allocator, root);
            return DecodedMap { .index = idx };
        }
    }

    // Hermes sourcemap if `x_facebook_sources` array is present
    if (fb_val := root.get("x_facebook_sources")) {
        if (fb_val.isArray()) {
            let sm = try decodeRegularFromJson(allocator, root);
            errdefer sm.deinit(allocator);
            const hermes = try decodeHermesFromJson(allocator, sm, fb_val);
            return DecodedMap { .hermes = hermes };
        }
    }

    const sm = try decodeRegularFromJson(allocator, root);
    return DecodedMap { .regular = sm };
}

/// Decodes a regular v3 `SourceMap` directly from JSON bytes (rejects indexed maps).
pub fn decodeRegularSlice(allocator: std.mem.Allocator, raw_slice: []const u8): SourceMap! {
    let decoded = try decodeSlice(allocator, raw_slice);
    switch (decoded) {
        .regular => |sm| return sm,
        .hermes => |*h| {
            const sm = h.sm;
            for (i of 0..h.function_maps.items.len) {
                if (h.function_maps.items[i] != null) h.function_maps.items[i].?.deinit(allocator);
            }
            h.function_maps.deinit(allocator);
            return sm;
        },
        .index => |*idx| {
            idx.deinit(allocator);
            return error.IncompatibleSourceMap;
        },
    }
}

/// Decodes an indexed `SourceMapIndex` directly from JSON bytes.
pub fn decodeIndexSlice(allocator: std.mem.Allocator, raw_slice: []const u8): SourceMapIndex! {
    let decoded = try decodeSlice(allocator, raw_slice);
    switch (decoded) {
        .index => |idx| return idx,
        else => {
            decoded.deinit(allocator);
            return error.IncompatibleSourceMap;
        },
    }
}

/// Decodes an inline `data:application/json;...;base64,<payload>` SourceMap URL using `cap:base64`.
pub fn decodeDataUrl(allocator: std.mem.Allocator, url: []const u8): DecodedMap! {
    if (!std.mem.startsWith(u8, url, "data:")) return error.InvalidDataUrl;
    const comma = std.mem.indexOfScalar(u8, url, ',') orelse return error.InvalidDataUrl;
    const header = url[5..comma];
    const payload = url[comma + 1..];

    const is_json = std.mem.startsWith(u8, header, "application/json");
    if (!is_json) return error.InvalidDataUrl;

    if (std.mem.indexOf(u8, header, ";base64") != null) {
        // Strip whitespace/percent-encoded spaces if any, then decode via cap:base64
        const decoded_bytes = decodeAlloc(allocator, payload, .Standard) catch return error.InvalidDataUrl;
        defer { unsafe { allocator.free(decoded_bytes); } }
        return decodeSlice(allocator, decoded_bytes);
    }

    // Plain percent-encoded or raw JSON payload
    const unescaped = try percentDecodeUrl(allocator, payload);
    defer { unsafe { allocator.free(unescaped); } }
    return decodeSlice(allocator, unescaped);
}

fn percentDecodeUrl(allocator: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' and i + 2 < input.len) {
            const hi = hexNibble(input[i + 1]);
            const lo = hexNibble(input[i + 2]);
            if (hi != null and lo != null) {
                try out.appendByte((hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.appendByte(input[i]);
        i += 1;
    }
    return out.toOwnedSlice();
}

fn hexNibble(b: u8): u8? {
    if (b >= '0' and b <= '9') return b - '0';
    if (b >= 'a' and b <= 'f') return b - 'a' + 10;
    if (b >= 'A' and b <= 'F') return b - 'A' + 10;
    return null;
}

/// Encodes a `SourceMap` to a compact SourceMap v3 JSON byte slice (reusing `cap:json` escaping).
pub fn encodeSourceMap(allocator: std.mem.Allocator, sm: *const SourceMap): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"version\":3");

    if (f := sm.file) {
        try out.appendSlice(allocator, ",\"file\":");
        try appendJsonQuoted(allocator, &out, f);
    }
    if (sr := sm.source_root) {
        try out.appendSlice(allocator, ",\"sourceRoot\":");
        try appendJsonQuoted(allocator, &out, sr);
    }
    if (did := sm.debug_id) {
        try out.appendSlice(allocator, ",\"debugId\":");
        let mut_did = did;
        try appendJsonQuoted(allocator, &out, mut_did.slice());
    }

    // sources
    try out.appendSlice(allocator, ",\"sources\":[");
    for (i of 0..sm.sources.items.len) {
        if (i > 0) try out.append(allocator, ',');
        try appendJsonQuoted(allocator, &out, sm.sources.items[i]);
    }
    try out.append(allocator, ']');

    // sourcesContent (emit if any non-null entry exists)
    let has_any_content = false;
    for (i of 0..sm.source_contents.items.len) {
        if (sm.source_contents.items[i] != null) {
            has_any_content = true;
            break;
        }
    }
    if (has_any_content) {
        try out.appendSlice(allocator, ",\"sourcesContent\":[");
        for (i of 0..sm.sources.items.len) {
            if (i > 0) try out.append(allocator, ',');
            if (i < sm.source_contents.items.len and sm.source_contents.items[i] != null) {
                try appendJsonQuoted(allocator, &out, sm.source_contents.items[i].?);
            } else {
                try out.appendSlice(allocator, "null");
            }
        }
        try out.append(allocator, ']');
    }

    // names
    try out.appendSlice(allocator, ",\"names\":[");
    for (i of 0..sm.names.items.len) {
        if (i > 0) try out.append(allocator, ',');
        try appendJsonQuoted(allocator, &out, sm.names.items[i]);
    }
    try out.append(allocator, ']');

    // ignoreList (only emit if non-empty)
    if (sm.ignore_list.items.len > 0) {
        try out.appendSlice(allocator, ",\"ignoreList\":[");
        for (i of 0..sm.ignore_list.items.len) {
            if (i > 0) try out.append(allocator, ',');
            let nbuf: [16]u8 = undefined;
            const ns = std.fmt.bufPrint(&nbuf, "{d}", .{ sm.ignore_list.items[i] }) catch unreachable;
            try out.appendSlice(allocator, ns);
        }
        try out.append(allocator, ']');
    }

    // mappings (VLQ encoded)
    const mappings = try serializeMappings(allocator, sm.tokens.items);
    defer { unsafe { allocator.free(mappings); } }
    try out.appendSlice(allocator, ",\"mappings\":");
    try appendJsonQuoted(allocator, &out, mappings);

    // rangeMappings (emit only if any token has is_range == true)
    let has_range = false;
    for (i of 0..sm.tokens.items.len) {
        if (sm.tokens.items[i].is_range) {
            has_range = true;
            break;
        }
    }
    if (has_range) {
        const rm = try serializeRangeMappings(allocator, sm.tokens.items);
        defer { unsafe { allocator.free(rm); } }
        try out.appendSlice(allocator, ",\"rangeMappings\":");
        try appendJsonQuoted(allocator, &out, rm);
    }

    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Encodes a `SourceMap` directly into a `data:application/json;charset=utf-8;base64,...` data URL
/// using `cap:base64`.
pub fn encodeDataUrl(allocator: std.mem.Allocator, sm: *const SourceMap): ([]u8)! {
    const json_bytes = try encodeSourceMap(allocator, sm);
    defer { unsafe { allocator.free(json_bytes); } }
    const b64 = encodeAlloc(allocator, json_bytes, .Standard) catch return error.InvalidBase64;
    defer { unsafe { allocator.free(b64); } }
    return std.fmt.allocPrint(allocator, "data:application/json;charset=utf-8;base64,{s}", .{ b64 });
}

/// Encodes a `SourceMapIndex` into SourceMap v3 indexed JSON bytes.
pub fn encodeSourceMapIndex(allocator: std.mem.Allocator, idx: *const SourceMapIndex): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "{\"version\":3");
    if (f := idx.file) {
        try out.appendSlice(allocator, ",\"file\":");
        try appendJsonQuoted(allocator, &out, f);
    }
    if (did := idx.debug_id) {
        try out.appendSlice(allocator, ",\"debugId\":");
        let mut_did = did;
        try appendJsonQuoted(allocator, &out, mut_did.slice());
    }
    try out.appendSlice(allocator, ",\"sections\":[");
    for (i of 0..idx.sections.items.len) {
        if (i > 0) try out.append(allocator, ',');
        const sec = &idx.sections.items[i];
        let obuf: [64]u8 = undefined;
        const off = std.fmt.bufPrint(&obuf, "{{\"offset\":{{\"line\":{d},\"column\":{d}}}", .{ sec.offset_line, sec.offset_col }) catch unreachable;
        try out.appendSlice(allocator, off);
        if (u := sec.url) {
            try out.appendSlice(allocator, ",\"url\":");
            try appendJsonQuoted(allocator, &out, u);
        }
        if (sm := sec.getSourceMap()) {
            const sub = try encodeSourceMap(allocator, sm);
            defer { unsafe { allocator.free(sub); } }
            try out.appendSlice(allocator, ",\"map\":");
            try out.appendSlice(allocator, sub);
        }
        try out.append(allocator, '}');
    }
    try out.appendSlice(allocator, "]}");
    return out.toOwnedSlice(allocator);
}

fn appendJsonQuoted(allocator: std.mem.Allocator, out: *std.ArrayList(u8), s: []const u8)! {
    let tmp = try unsafe { allocator.alloc(u8, s.len * 6 + 2) };
    defer { unsafe { allocator.free(tmp); } }
    const quoted = quoteJsonString(s, tmp) orelse return error.OutOfMemory;
    try out.appendSlice(allocator, quoted);
}

/// Serializes `RawToken`s into a SourceMap v3 VLQ `mappings` string.
pub fn serializeMappings(allocator: std.mem.Allocator, tokens: []const RawToken): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let last_dst_line: u32 = 0;
    let last_dst_col: i64 = 0;
    let last_src_id: i64 = 0;
    let last_src_line: i64 = 0;
    let last_src_col: i64 = 0;
    let last_name_id: i64 = 0;
    let first_on_line = true;

    for (i of 0..tokens.len) {
        const tok = tokens[i];
        if (tok.dst_line > last_dst_line) {
            while (last_dst_line < tok.dst_line) {
                try out.append(allocator, ';');
                last_dst_line += 1;
            }
            last_dst_col = 0;
            first_on_line = true;
        }
        if (!first_on_line) {
            try out.append(allocator, ',');
        }
        first_on_line = false;

        const dcol: i64 = @intCast(tok.dst_col);
        try encodeVlq(allocator, &out, dcol - last_dst_col);
        last_dst_col = dcol;

        if (tok.src_id != NO_ID) {
            const sid: i64 = @intCast(tok.src_id);
            const sline: i64 = @intCast(tok.src_line);
            const scol: i64 = @intCast(tok.src_col);
            try encodeVlq(allocator, &out, sid - last_src_id);
            try encodeVlq(allocator, &out, sline - last_src_line);
            try encodeVlq(allocator, &out, scol - last_src_col);
            last_src_id = sid;
            last_src_line = sline;
            last_src_col = scol;

            if (tok.name_id != NO_ID) {
                const nid: i64 = @intCast(tok.name_id);
                try encodeVlq(allocator, &out, nid - last_name_id);
                last_name_id = nid;
            }
        }
    }
    return out.toOwnedSlice(allocator);
}

fn serializeRangeMappings(allocator: std.mem.Allocator, tokens: []const RawToken): ([]u8)! {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let cur_line: u32 = 0;
    let seg_on_line: u32 = 0;
    let last_marked: u32 = 0;
    let vals = ManagedVec<u32>.init(allocator);

    for (i of 0..tokens.len) {
        const tok = tokens[i];
        if (tok.dst_line > cur_line) {
            if (vals.items.len > 0) {
                try encodeUnsignedVlqList(allocator, &out, vals.items);
                vals.clearRetainingCapacity();
            }
            while (cur_line < tok.dst_line) {
                try out.append(allocator, ';');
                cur_line += 1;
            }
            seg_on_line = 0;
            last_marked = 0;
        }
        if (tok.is_range) {
            try vals.push(seg_on_line - last_marked);
            last_marked = seg_on_line;
        }
        seg_on_line += 1;
    }
    if (vals.items.len > 0) {
        try encodeUnsignedVlqList(allocator, &out, vals.items);
    }
    return out.toOwnedSlice(allocator);
}

fn decodeRegularFromJson(allocator: std.mem.Allocator, root: JsonValue): SourceMap! {
    if (ver := root.get("version")) {
        if (n := ver.asNumber()) {
            if (n != 3.0) return error.IncompatibleSourceMap;
        }
    }

    let sm = SourceMap.init();
    errdefer sm.deinit(allocator);

    if (f := root.get("file")) {
        if (s := f.asString()) try sm.setFile(allocator, s);
    }
    if (sr := root.get("sourceRoot")) {
        if (s := sr.asString()) try sm.setSourceRoot(allocator, s);
    }
    if (did := root.get("debugId")) {
        if (s := did.asString()) sm.setDebugId(DebugId.parse(s));
    } else if (did2 := root.get("debug_id")) {
        if (s := did2.asString()) sm.setDebugId(DebugId.parse(s));
    }

    if (srcs := root.get("sources")) {
        if (arr := srcs.asArray()) {
            for (i of 0..arr.len) {
                const s = arr[i].asString() orelse "<unknown>";
                try sm.sources.append(allocator, try unsafe { allocator.dupe(u8, s) });
                try sm.source_contents.append(allocator, null);
                try sm.source_views.append(allocator, null);
            }
        }
    }

    if (sc := root.get("sourcesContent")) {
        if (arr := sc.asArray()) {
            for (i of 0..arr.len) {
                if (s := arr[i].asString()) {
                    try sm.setSourceContents(allocator, @intCast(i), s);
                }
            }
        }
    }

    if (nms := root.get("names")) {
        if (arr := nms.asArray()) {
            for (i of 0..arr.len) {
                if (s := arr[i].asString()) {
                    try sm.names.append(allocator, try unsafe { allocator.dupe(u8, s) });
                }
            }
        }
    }

    // ignoreList or x_google_ignoreList
    const ig_val = root.get("ignoreList") orelse root.get("x_google_ignoreList");
    if (ig := ig_val) {
        if (arr := ig.asArray()) {
            for (i of 0..arr.len) {
                if (n := arr[i].asNumber()) {
                    if (n >= 0.0) {
                        try sm.addToIgnoreList(allocator, @intFromFloat(n));
                    }
                }
            }
        }
    }

    const mappings_str = if (m := root.get("mappings")) (m.asString() orelse "") else "";
    const range_str: ([]const u8)? = if (rm := root.get("rangeMappings")) rm.asString() else null;
    try decodeMappingsInto(allocator, mappings_str, range_str, &sm);
    try sm.rebuildIndex(allocator);
    return sm;
}

fn decodeMappingsInto(
    allocator: std.mem.Allocator,
    mappings: []const u8,
    range_mappings: ([]const u8)?,
    sm: *SourceMap,
)! {
    let dst_line: u32 = 0;
    let dst_col: i64 = 0;
    let src_id: i64 = 0;
    let src_line: i64 = 0;
    let src_col: i64 = 0;
    let name_id: i64 = 0;

    let nums = std.ArrayList(i64).empty;
    defer nums.deinit(allocator);

    let line_it = std.mem.splitScalar(u8, mappings, ';');
    let range_line_it = std.mem.splitScalar(u8, range_mappings orelse "", ';');

    while (line_str := line_it.next()) {
        dst_col = 0;
        let range_indices: []u32 = @as([]u32, &.{});
        let has_range_alloc = false;
        if (range_mappings != null) {
            if (rl := range_line_it.next()) {
                if (rl.len > 0) {
                    range_indices = parseUnsignedVlqList(allocator, rl) catch return error.InvalidRangeMappingIndex;
                    has_range_alloc = true;
                }
            }
        }
        defer if (has_range_alloc) unsafe { allocator.free(range_indices); }

        // Convert delta-encoded range indices to absolute segment indices
        let range_cursor: usize = 0;
        let next_range_seg: u32 = if (range_indices.len > 0) range_indices[0] else NO_ID;

        if (line_str.len > 0) {
            let seg_idx: u32 = 0;
            let seg_it = std.mem.splitScalar(u8, line_str, ',');
            while (seg := seg_it.next()) {
                if (seg.len == 0) continue;
                const count = try parseVlqSegmentInto(allocator, seg, &nums);
                if (count != 1 and count != 4 and count != 5) {
                    return error.BadSegmentSize;
                }

                dst_col += nums.items[0];
                if (dst_col < 0) return error.VlqOverflow;

                let tok_src_id: u32 = NO_ID;
                let tok_src_line: u32 = 0;
                let tok_src_col: u32 = 0;
                let tok_name_id: u32 = NO_ID;

                if (count >= 4) {
                    src_id += nums.items[1];
                    src_line += nums.items[2];
                    src_col += nums.items[3];
                    if (src_id < 0 or @as(usize, @intCast(src_id)) >= sm.sources.items.len) {
                        return error.BadSourceReference;
                    }
                    if (src_line < 0 or src_col < 0) return error.VlqOverflow;
                    tok_src_id = @intCast(src_id);
                    tok_src_line = @intCast(src_line);
                    tok_src_col = @intCast(src_col);
                }
                if (count == 5) {
                    name_id += nums.items[4];
                    if (name_id < 0 or @as(usize, @intCast(name_id)) >= sm.names.items.len) {
                        return error.BadNameReference;
                    }
                    tok_name_id = @intCast(name_id);
                }

                let is_range = false;
                if (range_cursor < range_indices.len and seg_idx == next_range_seg) {
                    is_range = true;
                    range_cursor += 1;
                    if (range_cursor < range_indices.len) {
                        next_range_seg += range_indices[range_cursor];
                    }
                }

                try sm.tokens.append(allocator, RawToken {
                    .dst_line = dst_line,
                    .dst_col = @intCast(dst_col),
                    .src_line = tok_src_line,
                    .src_col = tok_src_col,
                    .src_id = tok_src_id,
                    .name_id = tok_name_id,
                    .is_range = is_range,
                });
                seg_idx += 1;
            }
        }
        dst_line += 1;
    }
}

fn decodeIndexFromJson(allocator: std.mem.Allocator, root: JsonValue): SourceMapIndex! {
    let idx = SourceMapIndex.init();
    errdefer idx.deinit(allocator);

    if (f := root.get("file")) {
        if (s := f.asString()) idx.file = try unsafe { allocator.dupe(u8, s) };
    }
    if (did := root.get("debugId")) {
        if (s := did.asString()) idx.debug_id = DebugId.parse(s);
    }

    if (offsets := root.get("x_facebook_offsets")) {
        if (arr := offsets.asArray()) {
            for (i of 0..arr.len) {
                if (n := arr[i].asNumber()) {
                    try idx.x_facebook_offsets.append(allocator, @intFromFloat(n));
                } else {
                    try idx.x_facebook_offsets.append(allocator, null);
                }
            }
        }
    }

    if (secs := root.get("sections")) {
        if (arr := secs.asArray()) {
            for (i of 0..arr.len) {
                const sec_obj = arr[i];
                let off_line: u32 = 0;
                let off_col: u32 = 0;
                if (off := sec_obj.get("offset")) {
                    if (lv := off.get("line")) {
                        if (ln := lv.asNumber()) off_line = @intFromFloat(ln);
                    }
                    if (cv := off.get("column")) {
                        if (cn := cv.asNumber()) off_col = @intFromFloat(cn);
                    }
                }
                let url_owned: ([]u8)? = null;
                if (u := sec_obj.get("url")) {
                    if (us := u.asString()) url_owned = try unsafe { allocator.dupe(u8, us) };
                }
                errdefer if (u := url_owned) unsafe { allocator.free(u); }

                let sub_map: SourceMap? = null;
                if (m := sec_obj.get("map")) {
                    if (m.isObject()) {
                        sub_map = try decodeRegularFromJson(allocator, m);
                    }
                }
                try idx.sections.append(allocator, SourceMapSection.new(off_line, off_col, url_owned, sub_map));
            }
        }
    }
    return idx;
}

fn decodeHermesFromJson(allocator: std.mem.Allocator, sm: SourceMap, fb_sources: JsonValue): SourceMapHermes! {
    let hermes = SourceMapHermes.init(sm);
    errdefer hermes.deinit(allocator);

    const arr = fb_sources.asArray() orelse return hermes;
    let nums = std.ArrayList(i64).empty;
    defer nums.deinit(allocator);

    for (i of 0..arr.len) {
        const entry = arr[i];
        if (entry.isNull() or !entry.isArray()) {
            try hermes.function_maps.append(allocator, null);
            continue;
        }
        const inner = entry.asArray() orelse {
            try hermes.function_maps.append(allocator, null);
            continue;
        };
        if (inner.len == 0 or !inner[0].isObject()) {
            try hermes.function_maps.append(allocator, null);
            continue;
        }
        const scope_obj = inner[0];
        let fmap = HermesFunctionMap.init();
        errdefer fmap.deinit(allocator);

        if (nms := scope_obj.get("names")) {
            if (narr := nms.asArray()) {
                for (j of 0..narr.len) {
                    if (ns := narr[j].asString()) {
                        try fmap.names.append(allocator, try unsafe { allocator.dupe(u8, ns) });
                    }
                }
            }
        }
        if (mstr_val := scope_obj.get("mappings")) {
            if (mstr := mstr_val.asString()) {
                let line: i64 = 1;
                let name_idx: i64 = 0;
                let lit = std.mem.splitScalar(u8, mstr, ';');
                while (lseg := lit.next()) {
                    let col: i64 = 0;
                    if (lseg.len > 0) {
                        let sit = std.mem.splitScalar(u8, lseg, ',');
                        while (seg := sit.next()) {
                            if (seg.len == 0) continue;
                            const cnt = try parseVlqSegmentInto(allocator, seg, &nums);
                            if (cnt >= 1) col += nums.items[0];
                            if (cnt >= 2) name_idx += nums.items[1];
                            if (cnt >= 3) line += nums.items[2];
                            if (line >= 0 and col >= 0 and name_idx >= 0) {
                                try fmap.mappings.append(allocator, HermesScopeOffset {
                                    .line = @intCast(line),
                                    .column = @intCast(col),
                                    .name_index = @intCast(name_idx),
                                });
                            }
                        }
                    }
                }
            }
        }
        try hermes.function_maps.append(allocator, fmap);
    }
    return hermes;
}

/// Reference to a SourceMap discovered in a JavaScript file (`//# sourceMappingURL=...`).
pub const SourceMapRef = union(enum) {
    regular: []u8,
    legacy: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .regular => |s| unsafe { allocator.free(s) },
            .legacy => |s| unsafe { allocator.free(s) },
        }
    }

    pub fn getUrl(): []const u8 {
        return switch (_.*) {
            .regular => |s| s,
            .legacy => |s| s,
        };
    }

    pub fn isLegacy(): bool {
        return switch (_.*) {
            .legacy => true,
            .regular => false,
        };
    }

    pub fn resolve(allocator: std.mem.Allocator, minified_url: []const u8): (([]u8)?)! {
        return resolveRelativeUrl(allocator, minified_url, _.getUrl());
    }

    pub fn getEmbeddedSourceMap(allocator: std.mem.Allocator): (DecodedMap?)! {
        const u = _.getUrl();
        if (std.mem.startsWith(u8, u, "data:")) {
            return try decodeDataUrl(allocator, u);
        }
        return null;
    }
}

/// Locates a `//# sourceMappingURL=` or `//@ sourceMappingURL=` comment in JavaScript source bytes.
pub fn locateSourceMapReferenceSlice(allocator: std.mem.Allocator, slice: []const u8): (SourceMapRef?)! {
    let it = std.mem.splitScalar(u8, slice, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trimEnd(u8, raw_line, "\r");
        if (std.mem.startsWith(u8, line, "//# sourceMappingURL=")) {
            const url = std.mem.trim(u8, line[21..], " \t");
            return SourceMapRef { .regular = try unsafe { allocator.dupe(u8, url) } };
        }
        if (std.mem.startsWith(u8, line, "//@ sourceMappingURL=")) {
            const url = std.mem.trim(u8, line[21..], " \t");
            return SourceMapRef { .legacy = try unsafe { allocator.dupe(u8, url) } };
        }
    }
    return null;
}

/// Checks whether a byte slice looks like a valid SourceMap v3 JSON document.
pub fn isSourceMapSlice(allocator: std.mem.Allocator, slice: []const u8): bool {
    const content = stripJunkHeader(slice);
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const root = JSON.parse(arena.allocator(), content) catch return false;
    if (!root.isObject()) return false;
    if (root.get("sections") != null) return true;
    const has_ver_or_file = root.get("version") != null or root.get("file") != null;
    const has_meta = root.get("sources") != null or root.get("sourceRoot") != null or
        root.get("sourcesContent") != null or root.get("names") != null;
    const has_mappings = root.get("mappings") != null;
    return has_ver_or_file and has_meta and has_mappings;
}
