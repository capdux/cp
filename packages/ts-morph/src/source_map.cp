// SourceMap v3 VLQ Base64 encoder/decoder and generator for TypeScript emit.
import { strEq } from "cap:ascii";
import { CodeBlockWriter } from "./code_writer.cp";
const std = @import("std");

const BASE64_CHARS: string = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

/// Single generated <-> original source mapping entry (0-based lines and columns).
pub struct MappingEntry {
    generated_line: u32 = 0,
    generated_column: u32 = 0,
    source_index: u32 = 0,
    original_line: u32 = 0,
    original_column: u32 = 0,
    name_index: u32? = null,
}

/// Decoded original source position returned by `SourceMapConsumer.originalPositionFor`.
pub struct OriginalPosition {
    source: string = "",
    line: u32 = 0,
    column: u32 = 0,
    name: string = "",
}

/// Encode a signed integer into Base64 VLQ format (SourceMap v3 specification).
pub fn encodeVlq(alloc: std.mem.Allocator, value: i32, out: *std.ArrayListUnmanaged(u8)): !void {
    let vlq: u32 = if (value < 0) (@as(u32, @intCast(-value)) << 1) | 1 else (@as(u32, @intCast(value)) << 1);
    while (true) {
        let digit: u32 = vlq & 0x1F;
        vlq >>= 5;
        if (vlq > 0) {
            digit |= 0x20;
        }
        try out.append(alloc, BASE64_CHARS[digit]);
        if (vlq == 0) break;
    }
}

/// Decode a single Base64 VLQ signed integer starting at `pos`, advancing `pos`.
pub fn decodeVlq(input: string, pos: *usize): i32? {
    let result: u32 = 0;
    let shift: u5 = 0;
    while (pos.* < input.len) {
        const ch = input[pos.*];
        pos.* += 1;
        const digit_opt = base64Value(ch);
        const digit = digit_opt orelse return null;
        const continuation = (digit & 0x20) != 0;
        const chunk: u32 = @intCast(digit & 0x1F);
        result |= (chunk << shift);
        if (!continuation) {
            const is_neg = (result & 1) != 0;
            const mag: i32 = @intCast(result >> 1);
            return if (is_neg) -mag else mag;
        }
        if (shift >= 25) return null;
        shift += 5;
    }
    return null;
}

fn base64Value(ch: u8): u8? {
    if (ch >= 'A' and ch <= 'Z') return ch - 'A';
    if (ch >= 'a' and ch <= 'z') return ch - 'a' + 26;
    if (ch >= '0' and ch <= '9') return ch - '0' + 52;
    if (ch == '+') return 62;
    if (ch == '/') return 63;
    return null;
}

/// SourceMap v3 generator producing standard `.js.map` / `.d.ts.map` JSON.
pub struct SourceMapGenerator {
    alloc: std.mem.Allocator,
    file: string = "",
    source_root: string = "",
    sources: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    names: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty,
    mappings: std.ArrayListUnmanaged(MappingEntry) = std.ArrayListUnmanaged(MappingEntry).empty,

    pub static fn init(alloc: std.mem.Allocator, file: string): SourceMapGenerator {
        return SourceMapGenerator{
            alloc: alloc,
            file: file,
        };
    }

    pub fn deinit(*_) {
        _.sources.deinit(_.alloc);
        _.names.deinit(_.alloc);
        _.mappings.deinit(_.alloc);
    }

    pub fn addSource(*_, source_path: string): u32! {
        let i: usize = 0;
        while (i < _.sources.items.len) : (i += 1) {
            if (strEq(_.sources.items[i], source_path)) return @intCast(i);
        }
        const idx: u32 = @intCast(_.sources.items.len);
        try _.sources.append(_.alloc, source_path);
        return idx;
    }

    pub fn addName(*_, name: string): u32! {
        let i: usize = 0;
        while (i < _.names.items.len) : (i += 1) {
            if (strEq(_.names.items[i], name)) return @intCast(i);
        }
        const idx: u32 = @intCast(_.names.items.len);
        try _.names.append(_.alloc, name);
        return idx;
    }

    pub fn addMapping(*_, entry: MappingEntry): !void {
        try _.mappings.append(_.alloc, entry);
    }

    /// Encode all accumulated mappings into the SourceMap v3 `mappings` VLQ string.
    pub fn encodeMappings(alloc: std.mem.Allocator): []u8! {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);

        let prev_gen_line: u32 = 0;
        let prev_gen_col: i32 = 0;
        let prev_src_idx: i32 = 0;
        let prev_orig_line: i32 = 0;
        let prev_orig_col: i32 = 0;
        let prev_name_idx: i32 = 0;
        let first_in_line = true;

        for (m of _.mappings.items) {
            while (prev_gen_line < m.generated_line) {
                try out.append(alloc, ';');
                prev_gen_line += 1;
                prev_gen_col = 0;
                first_in_line = true;
            }
            if (!first_in_line) {
                try out.append(alloc, ',');
            }
            first_in_line = false;

            const gen_col: i32 = @intCast(m.generated_column);
            const src_idx: i32 = @intCast(m.source_index);
            const orig_line: i32 = @intCast(m.original_line);
            const orig_col: i32 = @intCast(m.original_column);

            try encodeVlq(alloc, gen_col - prev_gen_col, &out);
            try encodeVlq(alloc, src_idx - prev_src_idx, &out);
            try encodeVlq(alloc, orig_line - prev_orig_line, &out);
            try encodeVlq(alloc, orig_col - prev_orig_col, &out);

            prev_gen_col = gen_col;
            prev_src_idx = src_idx;
            prev_orig_line = orig_line;
            prev_orig_col = orig_col;

            if (ni := m.name_index) {
                const name_i: i32 = @intCast(ni);
                try encodeVlq(alloc, name_i - prev_name_idx, &out);
                prev_name_idx = name_i;
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Serialize the full SourceMap v3 JSON document.
    pub fn toJson(alloc: std.mem.Allocator): []u8! {
        const vlq_str = try _.encodeMappings(alloc);
        defer { unsafe { alloc.free(vlq_str); } }

        let w = CodeBlockWriter.initDefault(alloc);
        defer w.deinit();

        try w.write("{\"version\":3,\"file\":");
        try w.quote(_.file);
        try w.write(",\"sourceRoot\":");
        try w.quote(_.source_root);
        try w.write(",\"sources\":[");
        let i: usize = 0;
        while (i < _.sources.items.len) : (i += 1) {
            if (i > 0) try w.write(",");
            try w.quote(_.sources.items[i]);
        }
        try w.write("],\"names\":[");
        i = 0;
        while (i < _.names.items.len) : (i += 1) {
            if (i > 0) try w.write(",");
            try w.quote(_.names.items[i]);
        }
        try w.write("],\"mappings\":");
        try w.quote(vlq_str);
        try w.write("}");
        return try w.toOwnedSlice();
    }

    /// Look up the original source position corresponding to `(gen_line, gen_col)`.
    pub fn originalPositionFor(gen_line: u32, gen_col: u32): OriginalPosition? {
        let best: MappingEntry? = null;
        for (m of _.mappings.items) {
            if (m.generated_line == gen_line and m.generated_column <= gen_col) {
                if (b := best) {
                    if (m.generated_column >= b.generated_column) best = m;
                } else {
                    best = m;
                }
            }
        }
        const matched = best orelse return null;
        const src = if (matched.source_index < _.sources.items.len) _.sources.items[matched.source_index] else "";
        const name = if (ni := matched.name_index) (if (ni < _.names.items.len) _.names.items[ni] else "") else "";
        return OriginalPosition{
            source: src,
            line: matched.original_line,
            column: matched.original_column,
            name: name,
        };
    }
}

/// Decode a SourceMap v3 `mappings` VLQ string back into a slice of `MappingEntry`.
pub fn decodeMappings(alloc: std.mem.Allocator, mappings_str: string): ![]MappingEntry {
    let out = std.ArrayListUnmanaged(MappingEntry).empty;
    errdefer out.deinit(alloc);

    let gen_line: u32 = 0;
    let gen_col: i32 = 0;
    let src_idx: i32 = 0;
    let orig_line: i32 = 0;
    let orig_col: i32 = 0;
    let name_idx: i32 = 0;

    let pos: usize = 0;
    while (pos < mappings_str.len) {
        const ch = mappings_str[pos];
        if (ch == ';') {
            gen_line += 1;
            gen_col = 0;
            pos += 1;
            continue;
        }
        if (ch == ',') {
            pos += 1;
            continue;
        }

        const d_gen_col = decodeVlq(mappings_str, &pos) orelse break;
        gen_col += d_gen_col;

        if (pos >= mappings_str.len or mappings_str[pos] == ',' or mappings_str[pos] == ';') {
            continue;
        }

        const d_src = decodeVlq(mappings_str, &pos) orelse break;
        const d_orig_line = decodeVlq(mappings_str, &pos) orelse break;
        const d_orig_col = decodeVlq(mappings_str, &pos) orelse break;
        src_idx += d_src;
        orig_line += d_orig_line;
        orig_col += d_orig_col;

        let opt_name: u32? = null;
        if (pos < mappings_str.len and mappings_str[pos] != ',' and mappings_str[pos] != ';') {
            if (d_name := decodeVlq(mappings_str, &pos)) {
                name_idx += d_name;
                if (name_idx >= 0) opt_name = @intCast(name_idx);
            }
        }

        try out.append(alloc, MappingEntry{
            generated_line: gen_line,
            generated_column: if (gen_col >= 0) @intCast(gen_col) else 0,
            source_index: if (src_idx >= 0) @intCast(src_idx) else 0,
            original_line: if (orig_line >= 0) @intCast(orig_line) else 0,
            original_column: if (orig_col >= 0) @intCast(orig_col) else 0,
            name_index: opt_name,
        });
    }
    return try out.toOwnedSlice(alloc);
}
