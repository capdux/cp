// Source map v3 encoding, decoding, and piece-to-sourcemap rendering (npm/muggle-string@1.0.6)

const std = @import("std");
import { MuggleError, Source, RangePiece, Piece, PieceSink, PieceProducer, isRange } from "./piece.cp";

const BASE64_DIGITS: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
const COMMA: u8 = 44;
const SEMICOLON: u8 = 59;
const MAX_FIELD: i64 = 0x3fffffff;
const CHAR_SPACE: u8 = 0;
const CHAR_WORD: u8 = 1;
const CHAR_OTHER: u8 = 2;

/// A decoded v3 mapping segment (1, 4, or 5 fields).
pub struct DecodedSegment {
    len: u8,
    fields: [5]u32,

    pub static fn unmapped(col: u32): DecodedSegment {
        return DecodedSegment{ len: 1, fields: [col, 0, 0, 0, 0] };
    }
    pub static fn mapped(col: u32, src: u32, line: u32, src_col: u32): DecodedSegment {
        return DecodedSegment{ len: 4, fields: [col, src, line, src_col, 0] };
    }
    pub static fn mappedNamed(col: u32, src: u32, line: u32, src_col: u32, name: u32): DecodedSegment {
        return DecodedSegment{ len: 5, fields: [col, src, line, src_col, name] };
    }
    pub fn slice(): []const u32 {
        return _.fields[0.._.len];
    }
}

pub struct DecodedLine {
    segments: []DecodedSegment,
}

pub struct DecodedSourceMap {
    version: u8 = 3,
    sources: [][]const u8,
    sourcesContent: [][]const u8,
    names: [][]const u8,
    mappings: []DecodedLine,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.sources); }
        unsafe { alloc.free(_.sourcesContent); }
        unsafe { alloc.free(_.names); }
        for (line of _.mappings) unsafe { alloc.free(line.segments); }
        unsafe { alloc.free(_.mappings); }
    }
}

pub struct EncodedSourceMap {
    version: u8 = 3,
    sources: [][]const u8,
    sourcesContent: [][]const u8,
    names: [][]const u8,
    mappings: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.sources); }
        unsafe { alloc.free(_.sourcesContent); }
        unsafe { alloc.free(_.names); }
        unsafe { alloc.free(_.mappings); }
    }
}

pub struct RenderMapResult {
    text: []u8,
    map: EncodedSourceMap,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
        _.map.deinit(alloc);
    }
}

pub struct RenderDecodedMapResult {
    text: []u8,
    map: DecodedSourceMap,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.text); }
        _.map.deinit(alloc);
    }
}

pub const SourceNameFn = *const fn (*const Source) []const u8;

fn defaultSourceName(src: *const Source): []const u8 {
    return src.name;
}

fn buildBase64Values(): [128]u8 {
    let table: [128]u8 = undefined;
    for (i of 0..128) table[i] = 64;
    for (digit of 0..64) table[BASE64_DIGITS[digit]] = @intCast(digit);
    return table;
}

const BASE64_VALUES: [128]u8 = buildBase64Values();

fn buildAsciiClasses(): [128]u8 {
    let table: [128]u8 = undefined;
    for (code of 0..128) {
        if (code == 32 or (code >= 9 and code <= 13)) {
            table[code] = CHAR_SPACE;
        } else if ((code >= 48 and code <= 57) or (code >= 65 and code <= 90) or (code >= 97 and code <= 122)) {
            table[code] = CHAR_WORD;
        } else {
            table[code] = CHAR_OTHER;
        }
    }
    return table;
}

const ASCII_CLASSES: [128]u8 = buildAsciiClasses();

fn unicodeClassOf(content: []const u8, offset: usize): u8 {
    const seq_len = std.unicode.utf8ByteSequenceLength(content[offset]) catch return CHAR_OTHER;
    if (offset + seq_len > content.len) return CHAR_OTHER;
    const cp = std.unicode.utf8Decode(content[offset .. offset + seq_len]) catch return CHAR_OTHER;
    if (cp == 0x00A0 or cp == 0x1680 or (cp >= 0x2000 and cp <= 0x200A) or
        cp == 0x2028 or cp == 0x2029 or cp == 0x202F or cp == 0x205F or cp == 0x3000 or cp == 0xFEFF)
        return CHAR_SPACE;
    if ((cp >= 0x00C0 and cp <= 0x02AF) or (cp >= 0x0300 and cp <= 0x036F) or
        (cp >= 0x0370 and cp <= 0x052F) or (cp >= 0x0600 and cp <= 0x06FF) or
        (cp >= 0x3040 and cp <= 0x30FF) or (cp >= 0x3400 and cp <= 0x9FFF) or
        (cp >= 0xAC00 and cp <= 0xD7AF) or (cp >= 0xF900 and cp <= 0xFAFF))
        return CHAR_WORD;
    return CHAR_OTHER;
}

fn checkField(value: i64): !u32 {
    if (value < 0 or value > MAX_FIELD) return MuggleError.FieldOutOfRange;
    return @intCast(value);
}

fn appendVlq(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: i64): !void {
    let rest: u64 = if (value < 0) (@as(u64, @intCast(-value)) << 1) | 1 else @as(u64, @intCast(value)) << 1;
    while (true) {
        let digit: u8 = @intCast(rest & 31);
        rest >>= 5;
        if (rest != 0) digit |= 32;
        try out.append(alloc, BASE64_DIGITS[digit]);
        if (rest == 0) break;
    }
}

struct ByteWriter {
    alloc: std.mem.Allocator,
    buf: std.ArrayList(u8) = .empty,
    line_has_segment: bool = false,
    last_column: i64 = 0,
    last_source: i64 = 0,
    last_line: i64 = 0,
    last_source_column: i64 = 0,
    last_name: i64 = 0,

    static fn init(alloc: std.mem.Allocator): ByteWriter {
        return ByteWriter{ alloc: alloc };
    }

    fn deinit(*_) {
        _.buf.deinit(_.alloc);
    }

    fn unmapped(*_, column: i64): !void {
        if (_.line_has_segment) try _.buf.append(_.alloc, COMMA);
        try appendVlq(&_.buf, _.alloc, column - _.last_column);
        _.last_column = column;
        _.line_has_segment = true;
    }

    fn mapped(*_, column: i64, source: i64, line: i64, source_column: i64, name: i64): !void {
        if (_.line_has_segment) try _.buf.append(_.alloc, COMMA);
        try appendVlq(&_.buf, _.alloc, column - _.last_column);
        try appendVlq(&_.buf, _.alloc, source - _.last_source);
        try appendVlq(&_.buf, _.alloc, line - _.last_line);
        try appendVlq(&_.buf, _.alloc, source_column - _.last_source_column);
        if (name != -1) {
            try appendVlq(&_.buf, _.alloc, name - _.last_name);
            _.last_name = name;
        }
        _.last_column = column;
        _.line_has_segment = true;
        _.last_source = source;
        _.last_line = line;
        _.last_source_column = source_column;
    }

    fn newLine(*_): !void {
        try _.buf.append(_.alloc, SEMICOLON);
        _.last_column = 0;
        _.line_has_segment = false;
    }

    fn finish(*_): ![]u8 {
        return try _.buf.toOwnedSlice(_.alloc);
    }
}

struct ArrayWriter {
    alloc: std.mem.Allocator,
    lines: std.ArrayList(std.ArrayList(DecodedSegment)) = .empty,

    static fn init(alloc: std.mem.Allocator): !ArrayWriter {
        let w = ArrayWriter{ alloc: alloc };
        try w.lines.append(alloc, .empty);
        return w;
    }

    fn deinit(*_) {
        for (i of 0.._.lines.items.len) _.lines.items[i].deinit(_.alloc);
        _.lines.deinit(_.alloc);
    }

    fn unmapped(*_, column: i64): !void {
        try _.lines.items[_.lines.items.len - 1].append(_.alloc, DecodedSegment.unmapped(@intCast(column)));
    }

    fn mapped(*_, column: i64, source: i64, line: i64, source_column: i64, name: i64): !void {
        const seg = if (name == -1)
            DecodedSegment.mapped(@intCast(column), @intCast(source), @intCast(line), @intCast(source_column))
        else
            DecodedSegment.mappedNamed(@intCast(column), @intCast(source), @intCast(line), @intCast(source_column), @intCast(name));
        try _.lines.items[_.lines.items.len - 1].append(_.alloc, seg);
    }

    fn newLine(*_): !void {
        try _.lines.append(_.alloc, .empty);
    }

    fn finish(*_): ![]DecodedLine {
        let out = try unsafe { _.alloc.alloc(DecodedLine, _.lines.items.len) };
        let built: usize = 0;
        errdefer {
            for (j of 0..built) unsafe { _.alloc.free(out[j].segments); }
            unsafe { _.alloc.free(out); }
        }
        for (i of 0.._.lines.items.len) {
            out[i] = DecodedLine{ segments: try _.lines.items[i].toOwnedSlice(_.alloc) };
            built += 1;
        }
        _.lines.deinit(_.alloc);
        _.lines = .empty;
        return out;
    }
}

/// Encode decoded v3 mappings into a VLQ string.
pub fn encodeMappings(alloc: std.mem.Allocator, mappings: []const DecodedLine): ![]u8 {
    let writer = ByteWriter.init(alloc);
    errdefer writer.deinit();

    for (line_idx of 0..mappings.len) {
        if (line_idx > 0) try writer.newLine();
        for (seg of mappings[line_idx].segments) {
            if (seg.len == 1) {
                const c = try checkField(@intCast(seg.fields[0]));
                try writer.unmapped(@intCast(c));
            } else if (seg.len == 4 or seg.len == 5) {
                const c = try checkField(@intCast(seg.fields[0]));
                const s = try checkField(@intCast(seg.fields[1]));
                const l = try checkField(@intCast(seg.fields[2]));
                const sc = try checkField(@intCast(seg.fields[3]));
                const n: i64 = if (seg.len == 5) @intCast(try checkField(@intCast(seg.fields[4]))) else -1;
                try writer.mapped(@intCast(c), @intCast(s), @intCast(l), @intCast(sc), n);
            } else {
                return MuggleError.InvalidSegmentFieldCount;
            }
        }
    }
    return try writer.finish();
}

/// Decode a v3 VLQ mappings string into decoded lines of segments.
pub fn decodeMappings(alloc: std.mem.Allocator, mappings: []const u8): ![]DecodedLine {
    let lines: std.ArrayList(DecodedLine) = .empty;
    errdefer {
        for (l of lines.items) unsafe { alloc.free(l.segments); }
        lines.deinit(alloc);
    }

    let index: usize = 0;
    let source: i64 = 0;
    let source_line: i64 = 0;
    let source_column: i64 = 0;
    let name: i64 = 0;

    while (true) {
        let segs: std.ArrayList(DecodedSegment) = .empty;
        errdefer segs.deinit(alloc);

        let column: i64 = 0;
        while (index < mappings.len and mappings[index] != SEMICOLON) {
            if (mappings[index] == COMMA) return MuggleError.EmptySegment;
            let deltas: [5]i64 = [0, 0, 0, 0, 0];
            let count: usize = 0;
            while (true) {
                if (count == 5) return MuggleError.InvalidSegmentFieldCount;
                let rest: u64 = 0;
                let shift: u6 = 0;
                while (true) {
                    if (index >= mappings.len) return MuggleError.InvalidVlq;
                    const ch = mappings[index];
                    index += 1;
                    const digit: u8 = if (ch < 128) BASE64_VALUES[ch] else 64;
                    if (digit == 64) return MuggleError.InvalidVlq;
                    if (shift >= 60) return MuggleError.FieldOutOfRange;
                    rest += @as(u64, digit & 31) << shift;
                    shift += 5;
                    if ((digit & 32) == 0) break;
                }
                deltas[count] = if ((rest & 1) != 0) -@as(i64, @intCast(rest >> 1)) else @as(i64, @intCast(rest >> 1));
                count += 1;
                if (index >= mappings.len or mappings[index] == COMMA or mappings[index] == SEMICOLON) break;
            }
            if (count == 2 or count == 3) return MuggleError.InvalidSegmentFieldCount;
            const col_val = try checkField(column + deltas[0]);
            column = @intCast(col_val);
            if (count == 1) {
                try segs.append(alloc, DecodedSegment.unmapped(col_val));
            } else {
                const src_val = try checkField(source + deltas[1]);
                const sl_val = try checkField(source_line + deltas[2]);
                const sc_val = try checkField(source_column + deltas[3]);
                source = @intCast(src_val);
                source_line = @intCast(sl_val);
                source_column = @intCast(sc_val);
                if (count == 4) {
                    try segs.append(alloc, DecodedSegment.mapped(col_val, src_val, sl_val, sc_val));
                } else {
                    const nm_val = try checkField(name + deltas[4]);
                    name = @intCast(nm_val);
                    try segs.append(alloc, DecodedSegment.mappedNamed(col_val, src_val, sl_val, sc_val, nm_val));
                }
            }
            if (index < mappings.len and mappings[index] == COMMA) {
                index += 1;
                if (index == mappings.len or mappings[index] == SEMICOLON) return MuggleError.EmptySegment;
            }
        }
        const owned_segs = try segs.toOwnedSlice(alloc);
        try lines.append(alloc, DecodedLine{ segments: owned_segs });
        if (index == mappings.len) return try lines.toOwnedSlice(alloc);
        index += 1;
    }
}

struct KnownSource {
    index: usize,
    line_starts: []usize,
    line: usize,
}

struct MapRenderState {
    alloc: std.mem.Allocator,
    source_name_fn: SourceNameFn,
    sources: std.AutoHashMapUnmanaged(usize, KnownSource) = .{},
    last_source_key: usize = 0,
    last_known: (*KnownSource)? = null,
    source_names: std.ArrayList([]const u8) = .empty,
    sources_content: std.ArrayList([]const u8) = .empty,
    names: std.ArrayList([]const u8) = .empty,
    name_indexes: std.StringHashMapUnmanaged(usize) = .{},
    text: std.ArrayList(u8) = .empty,
    column: usize = 0,
    line_has_segment: bool = false,
    line_ends_mapped: bool = false,
    ends_without_source: bool = false,
    piece_name: ([]const u8)? = null,
    byte_writer: (*ByteWriter)? = null,
    array_writer: (*ArrayWriter)? = null,

    fn deinit(*_) {
        let it = _.sources.valueIterator();
        while (v := it.next()) unsafe { _.alloc.free(v.line_starts); }
        _.sources.deinit(_.alloc);
        _.source_names.deinit(_.alloc);
        _.sources_content.deinit(_.alloc);
        _.names.deinit(_.alloc);
        _.name_indexes.deinit(_.alloc);
        _.text.deinit(_.alloc);
    }

    fn writeUnmapped(*_, col: i64): !void {
        if (bw := _.byte_writer) { try bw.unmapped(col); }
        else if (aw := _.array_writer) { try aw.unmapped(col); }
    }

    fn writeMapped(*_, col: i64, src: i64, line: i64, src_col: i64, name: i64): !void {
        if (bw := _.byte_writer) { try bw.mapped(col, src, line, src_col, name); }
        else if (aw := _.array_writer) { try aw.mapped(col, src, line, src_col, name); }
    }

    fn writeNewLine(*_): !void {
        if (bw := _.byte_writer) { try bw.newLine(); }
        else if (aw := _.array_writer) { try aw.newLine(); }
    }

    fn segment(*_): !void {
        try _.writeUnmapped(@intCast(_.column));
        _.line_has_segment = true;
    }

    fn mapTo(*_, source: usize, line: usize, source_column: usize, named: bool): !void {
        let name_idx: i64 = -1;
        if (named) {
            if (pn := _.piece_name) {
                if (existing := _.name_indexes.get(pn)) {
                    name_idx = @intCast(existing);
                } else {
                    const next_idx = _.names.items.len;
                    try _.name_indexes.put(_.alloc, pn, next_idx);
                    try _.names.append(_.alloc, pn);
                    name_idx = @intCast(next_idx);
                }
                _.piece_name = null;
            }
        }
        try _.writeMapped(@intCast(_.column), @intCast(source), @intCast(line), @intCast(source_column), name_idx);
        _.line_has_segment = true;
        _.line_ends_mapped = true;
        _.ends_without_source = false;
    }

    fn newLine(*_): !void {
        try _.writeNewLine();
        _.column = 0;
        _.line_has_segment = false;
        _.line_ends_mapped = false;
        _.ends_without_source = false;
    }

    fn advance(*_, code: []const u8): !void {
        let line_start: usize = 0;
        for (i of 0..code.len) {
            if (code[i] == '\n') {
                try _.newLine();
                line_start = i + 1;
            }
        }
        _.column += code.len - line_start;
    }

    fn getOrAddSource(*_, src: *const Source): !*KnownSource {
        const key: usize = unsafe { @intFromPtr(src) };
        if (key == _.last_source_key) {
            if (lk := _.last_known) return lk;
        }
        const gop = try _.sources.getOrPut(_.alloc, key);
        if (!gop.found_existing) {
            let starts: std.ArrayList(usize) = .empty;
            errdefer starts.deinit(_.alloc);
            try starts.append(_.alloc, 0);
            for (i of 0..src.content.len) {
                if (src.content[i] == '\n') try starts.append(_.alloc, i + 1);
            }
            const idx = _.source_names.items.len;
            const owned_starts = try starts.toOwnedSlice(_.alloc);
            errdefer { unsafe { _.alloc.free(owned_starts); } }
            try _.source_names.append(_.alloc, _.source_name_fn(src));
            try _.sources_content.append(_.alloc, src.content);
            gop.value_ptr.* = KnownSource{ index: idx, line_starts: owned_starts, line: 0 };
        }
        _.last_source_key = key;
        _.last_known = gop.value_ptr;
        return gop.value_ptr;
    }

    fn unmappedText(*_, code: []const u8): !void {
        let line_start: usize = 0;
        while (true) {
            let line_end: usize? = null;
            for (i of line_start..code.len) {
                if (code[i] == '\n') { line_end = i; break; }
            }
            const end_pos = line_end ?? code.len;
            if (end_pos > line_start and (_.line_ends_mapped or !_.line_has_segment)) {
                try _.segment();
                _.line_ends_mapped = false;
                _.ends_without_source = true;
            }
            _.column += end_pos - line_start;
            if (le := line_end) {
                try _.newLine();
                line_start = le + 1;
            } else {
                break;
            }
        }
        try _.text.appendSlice(_.alloc, code);
    }

    fn onPiece(*_, piece: Piece): !void {
        switch (piece) {
            .text => |t| { try _.unmappedText(t); return; },
            .range => |r| {
                const content = r.source.content;
                if (!isRange(r.start, r.end, content.len)) return MuggleError.OutOfRange;
                const known = try _.getOrAddSource(r.source);
                const src_index = known.index;
                const line_starts = known.line_starts;
                _.piece_name = if (r.text == null) null else r.name;

                let line: usize = known.line;
                let high: usize = line_starts.len - 1;
                if (line_starts[line] > r.start) {
                    high = line - 1;
                    line = 0;
                } else if (line == high or line_starts[line + 1] > r.start) {
                    high = line;
                } else {
                    line += 1;
                    if (line == high or line_starts[line + 1] > r.start) high = line;
                }
                while (line < high) {
                    const mid: usize = (line + high + 1) >> 1;
                    if (line_starts[mid] <= r.start) line = mid else high = mid - 1;
                }
                known.line = line;
                let source_column: usize = r.start - line_starts[line];

                if (r.text == null) {
                    let previous: i8 = -1;
                    let offset: usize = r.start;
                    while (offset < r.end) {
                        const ch = content[offset];
                        if (ch == 10) {
                            try _.newLine();
                            line += 1;
                            source_column = 0;
                            previous = -1;
                            offset += 1;
                            continue;
                        }
                        const seq_len: usize = if (ch < 128) 1 else (std.unicode.utf8ByteSequenceLength(ch) catch 1);
                        const step: usize = if (offset + seq_len <= r.end) seq_len else 1;
                        const kind: i8 = @intCast(if (ch < 128) ASCII_CLASSES[ch] else unicodeClassOf(content, offset));
                        if (kind != previous or kind == @as(i8, CHAR_OTHER)) {
                            try _.mapTo(src_index, line, source_column, true);
                        }
                        previous = kind;
                        _.column += step;
                        source_column += step;
                        offset += step;
                    }
                    known.line = line;
                    try _.text.appendSlice(_.alloc, content[r.start..r.end]);
                } else if (gen := r.text) {
                    if (gen.len > 0) {
                        let line_start: usize = 0;
                        let scan: usize = 0;
                        while (scan < gen.len) {
                            if (gen[scan] == '\n' and scan + 1 < gen.len) {
                                try _.mapTo(src_index, line, source_column, scan > line_start);
                                try _.newLine();
                                line_start = scan + 1;
                            }
                            scan += 1;
                        }
                        try _.mapTo(src_index, line, source_column, gen[line_start] != '\n');
                        try _.advance(gen[line_start..]);
                        try _.text.appendSlice(_.alloc, gen);
                    }
                }
                _.piece_name = null;
            },
        }
    }

    fn sink(*_): PieceSink {
        return PieceSink{ ctx: unsafe { @ptrCast(_) }, emitFn: emitThunk };
    }

    static fn emitThunk(ctx: *anyopaque, piece: Piece): !void {
        const state: *MapRenderState = unsafe { @ptrCast(@alignCast(ctx)) };
        try state.onPiece(piece);
    }
}

/// Render pieces from `producer` into generated text and an encoded v3 source map.
pub fn renderWithSourceMap(alloc: std.mem.Allocator, producer: PieceProducer, source_name_fn: SourceNameFn?): !RenderMapResult {
    let bw = ByteWriter.init(alloc);
    errdefer bw.deinit();
    let state = MapRenderState{ alloc: alloc, source_name_fn: source_name_fn ?? defaultSourceName, byte_writer: &bw };
    defer state.deinit();

    try producer.render(state.sink());
    if (state.ends_without_source) try state.newLine();

    const text = try state.text.toOwnedSlice(alloc);
    errdefer { unsafe { alloc.free(text); } }
    const sources = try state.source_names.toOwnedSlice(alloc);
    errdefer { unsafe { alloc.free(sources); } }
    const sources_content = try state.sources_content.toOwnedSlice(alloc);
    errdefer { unsafe { alloc.free(sources_content); } }
    const names = try state.names.toOwnedSlice(alloc);
    errdefer { unsafe { alloc.free(names); } }
    const mappings = try bw.finish();

    return RenderMapResult{
        text: text,
        map: EncodedSourceMap{ version: 3, sources: sources, sourcesContent: sources_content, names: names, mappings: mappings },
    };
}

/// Render pieces from `producer` into generated text and a decoded v3 source map.
pub fn renderWithDecodedSourceMap(alloc: std.mem.Allocator, producer: PieceProducer, source_name_fn: SourceNameFn?): !RenderDecodedMapResult {
    let aw = try ArrayWriter.init(alloc);
    errdefer aw.deinit();
    let state = MapRenderState{ alloc: alloc, source_name_fn: source_name_fn ?? defaultSourceName, array_writer: &aw };
    defer state.deinit();

    try producer.render(state.sink());
    if (state.ends_without_source) try state.newLine();

    const text = try state.text.toOwnedSlice(alloc);
    errdefer { unsafe { alloc.free(text); } }
    const sources = try state.source_names.toOwnedSlice(alloc);
    errdefer { unsafe { alloc.free(sources); } }
    const sources_content = try state.sources_content.toOwnedSlice(alloc);
    errdefer { unsafe { alloc.free(sources_content); } }
    const names = try state.names.toOwnedSlice(alloc);
    errdefer { unsafe { alloc.free(names); } }
    const mappings = try aw.finish();

    return RenderDecodedMapResult{
        text: text,
        map: DecodedSourceMap{ version: 3, sources: sources, sourcesContent: sources_content, names: names, mappings: mappings },
    };
}
