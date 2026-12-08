// metro-source-map/src/consumer.cp — MappingsConsumer, SectionsConsumer, and unified delegating Consumer
const std = @import("std");
import { strEq } from "cap:ascii";
import {
    SourceMapError,
    LookupBias,
    GREATEST_LOWER_BOUND,
    FIRST_LINE,
    FIRST_COLUMN,
    GeneratedPosition,
    OriginalPosition,
    EMPTY_POSITION,
    GeneratedOffset,
    Mapping,
    BasicSourceMap,
    IndexSourceMap,
    SourceMapKind,
    MixedSourceMap,
    subtractOffsetFromPosition,
    normalizeSourcePath,
    greatestLowerBoundSection,
} from "./types.cp";
import { COMMA, SEMICOLON, decodeVlqAt } from "./b64Builder.cp";

/// Consumer for a basic VLQ-encoded SourceMap v3 (`MappingsConsumer`).
pub struct MappingsConsumer {
    allocator: std.mem.Allocator,
    source_map: BasicSourceMap,
    decoded_mappings: std.ArrayList(Mapping),
    line_starts: std.ArrayList(usize),
    normalized_sources: std.ArrayList([]u8),
    is_decoded: bool,
    is_normalized: bool,

    pub static fn init(allocator: std.mem.Allocator, source_map: BasicSourceMap): MappingsConsumer {
        return MappingsConsumer{
            allocator: allocator,
            source_map: source_map,
            decoded_mappings: std.ArrayList(Mapping).empty,
            line_starts: std.ArrayList(usize).empty,
            normalized_sources: std.ArrayList([]u8).empty,
            is_decoded: false,
            is_normalized: false,
        };
    }

    pub fn deinit(*_) {
        _.decoded_mappings.deinit(_.allocator);
        _.line_starts.deinit(_.allocator);
        for (s of _.normalized_sources.items) {
            _.allocator.free(s);
        }
        _.normalized_sources.deinit(_.allocator);
    }

    pub fn normalizeAndCacheSources(*_): ![]const []u8 {
        if (!_.is_normalized) {
            for (src of _.source_map.sources) {
                const norm = try normalizeSourcePath(_.allocator, src, _.source_map.source_root);
                try _.normalized_sources.append(_.allocator, norm);
            }
            _.is_normalized = true;
        }
        return _.normalized_sources.items;
    }

    pub fn decodeAndCacheMappings(*_): ![]const Mapping {
        if (_.is_decoded) {
            return _.decoded_mappings.items;
        }
        const norm_sources = try _.normalizeAndCacheSources();
        const raw = _.source_map.mappings;
        const names = _.source_map.names;

        try _.line_starts.append(_.allocator, 0);
        let gen_line: i32 = FIRST_LINE;
        let gen_col: i32 = FIRST_COLUMN;
        let orig_line: i32 = FIRST_LINE;
        let orig_col: i32 = FIRST_COLUMN;
        let src_idx: i32 = 0;
        let name_idx: i32 = 0;

        let i: usize = 0;
        while (i <= raw.len) {
            const ch: u8 = if (i < raw.len) raw[i] else SEMICOLON;
            if (ch == SEMICOLON) {
                if (i < raw.len) {
                    try _.line_starts.append(_.allocator, _.decoded_mappings.items.len);
                    gen_line += 1;
                    gen_col = FIRST_COLUMN;
                }
                i += 1;
                continue;
            }
            if (ch == COMMA) {
                i += 1;
                continue;
            }

            let fields: [5]i32 = .{ 0, 0, 0, 0, 0 };
            let field_count: usize = 0;
            while (i < raw.len && raw[i] != COMMA && raw[i] != SEMICOLON) {
                const vlq_res = try decodeVlqAt(raw, i);
                i = vlq_res.next_index;
                if (field_count < 5) {
                    fields[field_count] = vlq_res.value;
                }
                field_count += 1;
            }
            if (field_count == 2 || field_count == 3) {
                return SourceMapError.InvalidMapping;
            }
            if (field_count >= 1) {
                gen_col += fields[0];
                let m_src: ([]const u8)? = null;
                let m_name: ([]const u8)? = null;
                let m_orig_line: i32? = null;
                let m_orig_col: i32? = null;
                if (field_count >= 4) {
                    src_idx += fields[1];
                    if (src_idx >= 0 && @as(usize, @intCast(src_idx)) < norm_sources.len) {
                        const su: usize = @intCast(src_idx);
                        m_src = norm_sources[su];
                    }
                    orig_line += fields[2];
                    orig_col += fields[3];
                    m_orig_line = orig_line;
                    m_orig_col = orig_col;
                    if (field_count >= 5) {
                        name_idx += fields[4];
                        if (name_idx >= 0 && @as(usize, @intCast(name_idx)) < names.len) {
                            const nu: usize = @intCast(name_idx);
                            m_name = names[nu];
                        }
                    }
                }
                try _.decoded_mappings.append(_.allocator, Mapping{
                    generated_line: gen_line,
                    generated_column: gen_col,
                    source: m_src,
                    name: m_name,
                    original_line: m_orig_line,
                    original_column: m_orig_col,
                });
            }
        }
        _.is_decoded = true;
        return _.decoded_mappings.items;
    }

    pub fn originalPositionFor(*_, pos: GeneratedPosition): !OriginalPosition {
        if (pos.line == null || pos.column == null) {
            return EMPTY_POSITION;
        }
        if (b := pos.bias) {
            if (b != GREATEST_LOWER_BOUND) {
                return SourceMapError.UnimplementedLookupBias;
            }
        }
        const mappings = try _.decodeAndCacheMappings();
        const line0 = pos.line.? - 1;
        if (line0 < 0 || @as(usize, @intCast(line0)) >= _.line_starts.items.len) {
            return EMPTY_POSITION;
        }
        const lidx: usize = @intCast(line0);
        let low = _.line_starts.items[lidx];
        let high = if (lidx + 1 < _.line_starts.items.len) _.line_starts.items[lidx + 1] else mappings.len;
        const line_start = low;
        const target_col = pos.column.?;

        while (low < high) {
            const mid = (low + high) / 2;
            if (mappings[mid].generated_column <= target_col) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
        if (low > line_start) {
            const m = mappings[low - 1];
            return OriginalPosition{
                source: m.source,
                name: m.name,
                line: m.original_line,
                column: m.original_column,
            };
        }
        return EMPTY_POSITION;
    }

    pub fn generatedMappings(*_): ![]const Mapping {
        return try _.decodeAndCacheMappings();
    }

    pub fn sourceContentFor(*_, source: []const u8): !([]const u8)? {
        const sc = _.source_map.sources_content ?? return null;
        const norm_sources = try _.normalizeAndCacheSources();
        const needle = try normalizeSourcePath(_.allocator, source, _.source_map.source_root);
        defer _.allocator.free(needle);
        let i: usize = 0;
        while (i < norm_sources.len) {
            if (strEq(norm_sources[i], needle)) {
                if (i < sc.len) { return sc[i]; }
                return null;
            }
            i += 1;
        }
        return null;
    }
}

/// Consumer for an indexed (sectioned) SourceMap v3 (`SectionsConsumer`).
pub struct SectionsConsumer {
    allocator: std.mem.Allocator,
    source_map: IndexSourceMap,
    offsets: std.ArrayList(GeneratedOffset),
    consumers: std.ArrayList(MappingsConsumer),
    flattened: std.ArrayList(Mapping),
    is_flattened: bool,

    pub static fn init(allocator: std.mem.Allocator, source_map: IndexSourceMap): !SectionsConsumer {
        let offsets = std.ArrayList(GeneratedOffset).empty;
        errdefer offsets.deinit(allocator);
        let consumers = std.ArrayList(MappingsConsumer).empty;
        errdefer {
            let k: usize = 0;
            while (k < consumers.items.len) {
                consumers.items[k].deinit();
                k += 1;
            }
            consumers.deinit(allocator);
        }
        for (sec of source_map.sections) {
            try offsets.append(allocator, sec.offset);
            try consumers.append(allocator, MappingsConsumer.init(allocator, sec.map));
        }
        return SectionsConsumer{
            allocator: allocator,
            source_map: source_map,
            offsets: offsets,
            consumers: consumers,
            flattened: std.ArrayList(Mapping).empty,
            is_flattened: false,
        };
    }

    pub fn deinit(*_) {
        let k: usize = 0;
        while (k < _.consumers.items.len) {
            _.consumers.items[k].deinit();
            k += 1;
        }
        _.consumers.deinit(_.allocator);
        _.offsets.deinit(_.allocator);
        _.flattened.deinit(_.allocator);
    }

    pub fn originalPositionFor(*_, pos: GeneratedPosition): !OriginalPosition {
        if (pos.line == null || pos.column == null) {
            return EMPTY_POSITION;
        }
        const line0 = pos.line.? - 1;
        const col0 = pos.column.?;
        const idx = greatestLowerBoundSection(_.offsets.items, line0, col0) ?? return EMPTY_POSITION;
        const shifted = subtractOffsetFromPosition(pos, _.offsets.items[idx]);
        return try _.consumers.items[idx].originalPositionFor(shifted);
    }

    pub fn generatedMappings(*_): ![]const Mapping {
        if (_.is_flattened) {
            return _.flattened.items;
        }
        let s: usize = 0;
        while (s < _.consumers.items.len) {
            const off = _.offsets.items[s];
            const sub_mappings = try _.consumers.items[s].generatedMappings();
            let first = true;
            for (m of sub_mappings) {
                if (first && (m.generated_line > 1 || m.generated_column > 0)) {
                    try _.flattened.append(_.allocator, Mapping{
                        generated_line: FIRST_LINE + off.lines,
                        generated_column: FIRST_COLUMN + off.columns,
                        source: null,
                        name: null,
                        original_line: null,
                        original_column: null,
                    });
                }
                first = false;
                try _.flattened.append(_.allocator, Mapping{
                    generated_line: m.generated_line + off.lines,
                    generated_column: if (m.generated_line == FIRST_LINE) m.generated_column + off.columns else m.generated_column,
                    source: m.source,
                    name: m.name,
                    original_line: m.original_line,
                    original_column: m.original_column,
                });
            }
            s += 1;
        }
        _.is_flattened = true;
        return _.flattened.items;
    }

    pub fn sourceContentFor(*_, source: []const u8): !([]const u8)? {
        let s: usize = 0;
        while (s < _.consumers.items.len) {
            if (content := try _.consumers.items[s].sourceContentFor(source)) {
                return content;
            }
            s += 1;
        }
        return null;
    }
}

/// Unified delegating SourceMap consumer supporting both basic and indexed maps (`Consumer`).
pub struct Consumer {
    kind: SourceMapKind,
    mappings_consumer: MappingsConsumer?,
    sections_consumer: SectionsConsumer?,
    file: ([]const u8)?,

    pub static fn init(allocator: std.mem.Allocator, map: MixedSourceMap): !Consumer {
        if (map.kind == SourceMapKind.Basic) {
            const b = map.basic.?;
            return Consumer{
                kind: SourceMapKind.Basic,
                mappings_consumer: MappingsConsumer.init(allocator, b),
                sections_consumer: null,
                file: b.file,
            };
        }
        const ix = map.indexed.?;
        return Consumer{
            kind: SourceMapKind.Indexed,
            mappings_consumer: null,
            sections_consumer: try SectionsConsumer.init(allocator, ix),
            file: ix.file,
        };
    }

    pub fn deinit(*_) {
        if (_.mappings_consumer != null) {
            _.mappings_consumer.?.deinit();
        }
        if (_.sections_consumer != null) {
            _.sections_consumer.?.deinit();
        }
    }

    pub fn originalPositionFor(*_, pos: GeneratedPosition): !OriginalPosition {
        if (_.kind == SourceMapKind.Basic) {
            return try _.mappings_consumer.?.originalPositionFor(pos);
        }
        return try _.sections_consumer.?.originalPositionFor(pos);
    }

    pub fn generatedMappings(*_): ![]const Mapping {
        if (_.kind == SourceMapKind.Basic) {
            return try _.mappings_consumer.?.generatedMappings();
        }
        return try _.sections_consumer.?.generatedMappings();
    }

    pub fn sourceContentFor(*_, source: []const u8): !([]const u8)? {
        if (_.kind == SourceMapKind.Basic) {
            return try _.mappings_consumer.?.sourceContentFor(source);
        }
        return try _.sections_consumer.?.sourceContentFor(source);
    }
}

pub fn createConsumer(allocator: std.mem.Allocator, map: MixedSourceMap): !Consumer {
    return try Consumer.init(allocator, map);
}
