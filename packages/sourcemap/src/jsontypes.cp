// SourceMap v3 JSON schema descriptors, fast metadata inspection, and structural validation.
// Reuses `cap:json` (JSON.parse, JsonValue).
const std = @import("std");
import { JSON, JsonValue } from "cap:json";
import { DebugId, SourceMapError } from "./errors.cp";
import { stripJunkHeader } from "./utils.cp";

/// Raw section offset coordinates in an indexed SourceMap JSON object.
pub struct RawSectionOffset {
    pub line: u32,
    pub column: u32,
}

/// Kind of SourceMap detected from JSON metadata without full VLQ decoding.
pub enum SourceMapKind {
    regular,
    indexed,
    hermes,
    unknown,
}

/// Lightweight summary of a SourceMap JSON document extracted in a single pass.
pub struct SourceMapSummary {
    pub kind: SourceMapKind,
    pub version: u32?,
    pub file: ([]u8)?,
    pub source_root: ([]u8)?,
    pub debug_id: DebugId?,
    pub source_count: usize,
    pub name_count: usize,
    pub section_count: usize,
    pub mappings_len: usize,
    pub has_sources_content: bool,
    pub has_ignore_list: bool,
    pub has_range_mappings: bool,
    pub has_facebook_offsets: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (f := _.file) unsafe { allocator.free(f); }
        if (sr := _.source_root) unsafe { allocator.free(sr); }
    }

    pub fn isValidV3(): bool {
        if (v := _.version) {
            if (v != 3) return false;
        }
        return switch (_.kind) {
            .regular, .hermes => _.mappings_len > 0 or _.source_count > 0,
            .indexed => _.section_count > 0,
            .unknown => false,
        };
    }
}

/// Fast structural validation result for SourceMap v3 JSON.
pub struct ValidationReport {
    pub is_valid: bool,
    pub version_ok: bool,
    pub has_mappings_or_sections: bool,
    pub sources_content_length_matches: bool,
    pub ignore_list_in_bounds: bool,
    pub section_offsets_ordered: bool,

    pub static fn valid(): ValidationReport {
        return ValidationReport {
            .is_valid = true,
            .version_ok = true,
            .has_mappings_or_sections = true,
            .sources_content_length_matches = true,
            .ignore_list_in_bounds = true,
            .section_offsets_ordered = true,
        };
    }
}

/// Inspects a SourceMap JSON byte slice and returns a `SourceMapSummary` without decoding VLQ tokens.
pub fn inspectSourceMapJson(allocator: std.mem.Allocator, raw_slice: []const u8): SourceMapSummary! {
    const content = stripJunkHeader(raw_slice);
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();

    const root = JSON.parse(arena.allocator(), content) catch return error.BadJson;
    if (!root.isObject()) return error.BadJson;

    let summary = SourceMapSummary {
        .kind = .unknown,
        .version = null,
        .file = null,
        .source_root = null,
        .debug_id = null,
        .source_count = 0,
        .name_count = 0,
        .section_count = 0,
        .mappings_len = 0,
        .has_sources_content = false,
        .has_ignore_list = false,
        .has_range_mappings = false,
        .has_facebook_offsets = false,
    };
    errdefer summary.deinit(allocator);

    if (v := root.get("version")) {
        if (n := v.asNumber()) {
            if (n >= 0.0) summary.version = @intFromFloat(n);
        }
    }
    if (f := root.get("file")) {
        if (s := f.asString()) summary.file = try unsafe { allocator.dupe(u8, s) };
    }
    if (sr := root.get("sourceRoot")) {
        if (s := sr.asString()) summary.source_root = try unsafe { allocator.dupe(u8, s) };
    }
    if (did := root.get("debugId")) {
        if (s := did.asString()) summary.debug_id = DebugId.parse(s);
    } else if (did2 := root.get("debug_id")) {
        if (s := did2.asString()) summary.debug_id = DebugId.parse(s);
    }

    if (secs := root.get("sections")) {
        if (arr := secs.asArray()) {
            summary.kind = .indexed;
            summary.section_count = arr.len;
        }
    }
    if (fb := root.get("x_facebook_sources")) {
        if (fb.isArray()) {
            summary.kind = .hermes;
        }
    }
    if (fbo := root.get("x_facebook_offsets")) {
        if (fbo.isArray()) {
            summary.has_facebook_offsets = true;
        }
    }

    if (srcs := root.get("sources")) {
        if (arr := srcs.asArray()) {
            summary.source_count = arr.len;
        }
    }
    if (nms := root.get("names")) {
        if (arr := nms.asArray()) {
            summary.name_count = arr.len;
        }
    }
    if (sc := root.get("sourcesContent")) {
        if (arr := sc.asArray()) {
            for (i of 0..arr.len) {
                if (!arr[i].isNull()) {
                    summary.has_sources_content = true;
                    break;
                }
            }
        }
    }
    if (root.get("ignoreList") != null or root.get("x_google_ignoreList") != null) {
        summary.has_ignore_list = true;
    }
    if (rm := root.get("rangeMappings")) {
        if (rm.isString()) summary.has_range_mappings = true;
    }
    if (m := root.get("mappings")) {
        if (ms := m.asString()) {
            summary.mappings_len = ms.len;
            if (summary.kind == .unknown) {
                summary.kind = .regular;
            }
        }
    }
    return summary;
}

/// Validates a SourceMap v3 JSON document structurally and returns a detailed `ValidationReport`.
pub fn validateSourceMapJson(allocator: std.mem.Allocator, raw_slice: []const u8): ValidationReport {
    const content = stripJunkHeader(raw_slice);
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();

    const root = JSON.parse(arena.allocator(), content) catch {
        return ValidationReport {
            .is_valid = false,
            .version_ok = false,
            .has_mappings_or_sections = false,
            .sources_content_length_matches = false,
            .ignore_list_in_bounds = false,
            .section_offsets_ordered = false,
        };
    };
    if (!root.isObject()) {
        return ValidationReport {
            .is_valid = false,
            .version_ok = false,
            .has_mappings_or_sections = false,
            .sources_content_length_matches = false,
            .ignore_list_in_bounds = false,
            .section_offsets_ordered = false,
        };
    }

    let rep = ValidationReport.valid();

    if (v := root.get("version")) {
        if (n := v.asNumber()) {
            if (n != 3.0) rep.version_ok = false;
        } else {
            rep.version_ok = false;
        }
    } else {
        rep.version_ok = false;
    }

    const has_mappings = if (m := root.get("mappings")) m.isString() else false;
    const has_sections = if (s := root.get("sections")) s.isArray() else false;
    rep.has_mappings_or_sections = has_mappings or has_sections;

    let src_len: usize = 0;
    if (srcs := root.get("sources")) {
        if (arr := srcs.asArray()) src_len = arr.len;
    }

    if (sc := root.get("sourcesContent")) {
        if (arr := sc.asArray()) {
            if (arr.len > src_len) rep.sources_content_length_matches = false;
        }
    }

    const ig_opt = root.get("ignoreList") orelse root.get("x_google_ignoreList");
    if (ig := ig_opt) {
        if (arr := ig.asArray()) {
            for (i of 0..arr.len) {
                if (n := arr[i].asNumber()) {
                    if (n < 0.0 or @as(usize, @intFromFloat(n)) >= src_len) {
                        rep.ignore_list_in_bounds = false;
                        break;
                    }
                } else {
                    rep.ignore_list_in_bounds = false;
                    break;
                }
            }
        }
    }

    if (secs := root.get("sections")) {
        if (arr := secs.asArray()) {
            let prev_line: u32 = 0;
            let prev_col: u32 = 0;
            for (i of 0..arr.len) {
                let cur_line: u32 = 0;
                let cur_col: u32 = 0;
                if (off := arr[i].get("offset")) {
                    if (lv := off.get("line")) {
                        if (ln := lv.asNumber()) cur_line = @intFromFloat(ln);
                    }
                    if (cv := off.get("column")) {
                        if (cn := cv.asNumber()) cur_col = @intFromFloat(cn);
                    }
                }
                if (i > 0) {
                    if (cur_line < prev_line or (cur_line == prev_line and cur_col < prev_col)) {
                        rep.section_offsets_ordered = false;
                        break;
                    }
                }
                prev_line = cur_line;
                prev_col = cur_col;
            }
        }
    }

    rep.is_valid = rep.version_ok and rep.has_mappings_or_sections and
        rep.sources_content_length_matches and rep.ignore_list_in_bounds and
        rep.section_offsets_ordered;
    return rep;
}
