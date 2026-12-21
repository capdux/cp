// OpenMetrics / Prometheus Text Exposition Parser & Protobuf Wire Reader.
// Enables full round-trip verification and inspection of text & protobuf scrape payloads.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { WIRE_BYTES, WIRE_FIXED64, WIRE_VARINT } from "./protobuf_encoder.cp";
import { LabelSet, MetricType, PrometheusError } from "./types.cp";

// ============================================================================
// Protobuf Wire Reader (zero-dependency decoder for encoded MetricSet / MetricFamily)
// ============================================================================

/// A decoded protobuf field tag `(field_number, wire_type)`.
pub struct ProtoTag {
    pub field_number: u32,
    pub wire_type: u32,
}

/// Lightweight Protobuf wire reader matching `ProtoWriter`.
pub struct ProtoReader {
    data: []const u8,
    pos: usize,

    pub static fn init(data: []const u8): ProtoReader {
        return ProtoReader { data: data, pos: 0 };
    }

    pub fn atEnd(): bool {
        return _.pos >= _.data.len;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.data.len) {
            return 0;
        }
        return _.data.len - _.pos;
    }

    /// Read a base-128 unsigned varint (`u64`).
    pub fn readVarint(*_): u64 ! PrometheusError {
        let result: u64 = 0;
        let shift: u6 = 0;
        let count: usize = 0;
        while (_.pos < _.data.len && count < 10) {
            const b = _.data[_.pos];
            _.pos += 1;
            result |= @as(u64, b & 0x7F) << shift;
            if ((b & 0x80) == 0) {
                return result;
            }
            if (shift >= 63) {
                return PrometheusError.EncodeError;
            }
            shift += 7;
            count += 1;
        }
        return PrometheusError.EncodeError;
    }

    /// Read a ZigZag-encoded `sint64`.
    pub fn readSint64(*_): i64 ! PrometheusError {
        const u = try _.readVarint();
        const shifted: i64 = @bitCast(u >> 1);
        const mask: i64 = -@as(i64, @intCast(u & 1));
        return shifted ^ mask;
    }

    /// Read a ZigZag-encoded `sint32`.
    pub fn readSint32(*_): i32 ! PrometheusError {
        const u: u32 = @intCast((try _.readVarint()) & 0xFFFFFFFF);
        const shifted: i32 = @bitCast(u >> 1);
        const mask: i32 = -@as(i32, @intCast(u & 1));
        return shifted ^ mask;
    }

    /// Read a protobuf field tag `(field_number, wire_type)`.
    pub fn readTag(*_): (ProtoTag?) ! PrometheusError {
        if (_.atEnd()) {
            return null;
        }
        const raw = try _.readVarint();
        const wire_type: u32 = @intCast(raw & 0x07);
        const field_num: u32 = @intCast(raw >> 3);
        if (field_num == 0) {
            return PrometheusError.EncodeError;
        }
        return ProtoTag {
            field_number: field_num,
            wire_type: wire_type,
        };
    }

    /// Read an IEEE-754 little-endian `f64` (`fixed64`).
    pub fn readDouble(*_): f64 ! PrometheusError {
        if (_.remaining() < 8) {
            return PrometheusError.EncodeError;
        }
        let bits: u64 = 0;
        for (i of 0..8) {
            bits |= @as(u64, _.data[_.pos + i]) << @as(u6, @intCast(i * 8));
        }
        _.pos += 8;
        return @bitCast(bits);
    }

    /// Read a length-delimited byte slice (`WIRE_BYTES`).
    pub fn readBytes(*_): ([]const u8) ! PrometheusError {
        const len_u64 = try _.readVarint();
        const len: usize = @intCast(len_u64);
        if (len > _.remaining()) {
            return PrometheusError.EncodeError;
        }
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }

    /// Skip the value for a field with `wire_type`.
    pub fn skipField(*_, wire_type: u32): void ! PrometheusError {
        if (wire_type == WIRE_VARINT) {
            * = try _.readVarint();
        } else if (wire_type == WIRE_FIXED64) {
            if (_.remaining() < 8) return PrometheusError.EncodeError;
            _.pos += 8;
        } else if (wire_type == WIRE_BYTES) {
            * = try _.readBytes();
        } else if (wire_type == 5) {
            // 32-bit fixed
            if (_.remaining() < 4) return PrometheusError.EncodeError;
            _.pos += 4;
        } else {
            return PrometheusError.EncodeError;
        }
    }
}

/// Count how many varint-delimited `MetricFamily` frames exist in a Prometheus protobuf buffer.
pub fn countPrometheusProtoFrames(data: []const u8): usize ! PrometheusError {
    let r = ProtoReader.init(data);
    let count: usize = 0;
    while (!r.atEnd()) {
        const frame = try r.readBytes();
        if (frame.len == 0) {
            return PrometheusError.EncodeError;
        }
        count += 1;
    }
    return count;
}

/// Extract all `MetricFamily` names from an OpenMetrics `MetricSet` protobuf buffer.
pub fn extractOpenMetricsProtoFamilyNames(
    alloc: std.mem.Allocator,
    data: []const u8,
): std.ArrayList([]const u8) ! PrometheusError {
    let names: std.ArrayList([]const u8) = .empty;
    errdefer names.deinit(alloc);

    let r = ProtoReader.init(data);
    while (tag := try r.readTag()) {
        if (tag.field_number == 1 && tag.wire_type == WIRE_BYTES) {
            const fam_bytes = try r.readBytes();
            let fr = ProtoReader.init(fam_bytes);
            while (ftag := try fr.readTag()) {
                if (ftag.field_number == 1 && ftag.wire_type == WIRE_BYTES) {
                    const name = try fr.readBytes();
                    names.append(alloc, name) catch return PrometheusError.OutOfMemory;
                } else {
                    try fr.skipField(ftag.wire_type);
                }
            }
        } else {
            try r.skipField(tag.wire_type);
        }
    }
    return names;
}

// ============================================================================
// OpenMetrics / Prometheus Text Exposition Parser
// ============================================================================

/// A single parsed metric sample line from text exposition format.
pub struct ParsedSample {
    pub name: []u8,
    pub labels: LabelSet,
    pub value: f64,
    pub timestamp: f64?,
    pub has_exemplar: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.labels.deinit(alloc);
    }
}

/// A parsed metric family header + its sample lines.
pub struct ParsedFamily {
    pub name: []u8,
    pub help: []u8,
    pub unit: ([]u8)?,
    pub metric_type: MetricType,
    pub samples: std.ArrayList(ParsedSample),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.help); }
        if (u := _.unit) {
            unsafe { alloc.free(u); }
        }
        for (i of 0.._.samples.items.len) {
            _.samples.items[i].deinit(alloc);
        }
        _.samples.deinit(alloc);
    }
}

/// Parsed OpenMetrics / Prometheus exposition document.
pub struct ParsedDocument {
    pub families: std.ArrayList(ParsedFamily),
    pub saw_eof: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.families.items.len) {
            _.families.items[i].deinit(alloc);
        }
        _.families.deinit(alloc);
    }

    pub fn findFamily(*_, name: []const u8): (*const ParsedFamily)? {
        for (i of 0.._.families.items.len) {
            if (std.mem.eql(u8, _.families.items[i].name, name)) {
                return &_.families.items[i];
            }
        }
        return null;
    }

    pub fn totalSamples(): usize {
        let total: usize = 0;
        for (i of 0.._.families.items.len) {
            total += _.families.items[i].samples.items.len;
        }
        return total;
    }
}

/// Parse an OpenMetrics 1.0 or Prometheus 0.0.4 text exposition payload into a `ParsedDocument`.
pub fn parseTextExposition(
    alloc: std.mem.Allocator,
    text: []const u8,
): ParsedDocument ! PrometheusError {
    let doc = ParsedDocument {
        families: .empty,
        saw_eof: false,
    };
    errdefer doc.deinit(alloc);

    let lines = std.mem.splitScalar(u8, text, '\n');
    while (raw_line := lines.next()) {
        const line = std.mem.trim(u8, raw_line, " \t\r");
        if (line.len == 0) {
            continue;
        }
        if (std.mem.eql(u8, line, "# EOF")) {
            doc.saw_eof = true;
            break;
        }
        if (std.mem.startsWith(u8, line, "# HELP ")) {
            const rest = line[7..];
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                const name = rest[0..sp];
                const help = rest[sp + 1 ..];
                const fam = try getOrCreateParsedFamily(alloc, &doc.families, name);
                unsafe { alloc.free(fam.*.help); }
                fam.*.help = unsafe { alloc.dupe(u8, help) } catch return PrometheusError.OutOfMemory;
            }
            continue;
        }
        if (std.mem.startsWith(u8, line, "# TYPE ")) {
            const rest = line[7..];
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                const name = rest[0..sp];
                const tstr = std.mem.trim(u8, rest[sp + 1 ..], " \t");
                const fam = try getOrCreateParsedFamily(alloc, &doc.families, name);
                fam.*.metric_type = parseMetricTypeStr(tstr);
            }
            continue;
        }
        if (std.mem.startsWith(u8, line, "# UNIT ")) {
            const rest = line[7..];
            if (sp := std.mem.indexOfScalar(u8, rest, ' ')) {
                const name = rest[0..sp];
                const ustr = std.mem.trim(u8, rest[sp + 1 ..], " \t");
                const fam = try getOrCreateParsedFamily(alloc, &doc.families, name);
                if (old_u := fam.*.unit) {
                    unsafe { alloc.free(old_u); }
                }
                fam.*.unit = unsafe { alloc.dupe(u8, ustr) } catch return PrometheusError.OutOfMemory;
            }
            continue;
        }
        if (line[0] == '#') {
            continue;
        }

        // Sample line: `<name>[{labels}] <value>[ <timestamp>][ # {exemplar} ...]`
        const sample = try parseSampleLine(alloc, line);
        if (doc.families.items.len > 0) {
            doc.families.items[doc.families.items.len - 1].samples.append(alloc, sample) catch {
                let owned = sample;
                owned.deinit(alloc);
                return PrometheusError.OutOfMemory;
            };
        } else {
            const fam = try getOrCreateParsedFamily(alloc, &doc.families, sample.name);
            fam.*.samples.append(alloc, sample) catch {
                let owned = sample;
                owned.deinit(alloc);
                return PrometheusError.OutOfMemory;
            };
        }
    }

    return doc;
}

fn getOrCreateParsedFamily(
    alloc: std.mem.Allocator,
    list: *std.ArrayList(ParsedFamily),
    name: []const u8,
): (*ParsedFamily) ! PrometheusError {
    for (i of 0..list.*.items.len) {
        if (std.mem.eql(u8, list.*.items[i].name, name)) {
            return &list.*.items[i];
        }
    }
    const name_dup = unsafe { alloc.dupe(u8, name) } catch return PrometheusError.OutOfMemory;
    errdefer { unsafe { alloc.free(name_dup); } }
    const help_dup = unsafe { alloc.dupe(u8, "") } catch return PrometheusError.OutOfMemory;
    errdefer { unsafe { alloc.free(help_dup); } }
    list.*.append(alloc, ParsedFamily {
        name: name_dup,
        help: help_dup,
        unit: null,
        metric_type: .Unknown,
        samples: .empty,
    }) catch return PrometheusError.OutOfMemory;
    return &list.*.items[list.*.items.len - 1];
}

fn parseMetricTypeStr(s: []const u8): MetricType {
    if (std.mem.eql(u8, s, "counter")) return .Counter;
    if (std.mem.eql(u8, s, "gauge")) return .Gauge;
    if (std.mem.eql(u8, s, "histogram")) return .Histogram;
    if (std.mem.eql(u8, s, "info")) return .Info;
    if (std.mem.eql(u8, s, "stateset")) return .StateSet;
    if (std.mem.eql(u8, s, "summary")) return .Summary;
    return .Unknown;
}

fn parseSampleLine(alloc: std.mem.Allocator, line: []const u8): ParsedSample ! PrometheusError {
    // Strip trailing exemplar (` # ...`) if present
    let main_part = line;
    let has_exemplar = false;
    if (ex_pos := findExemplarStart(line)) {
        main_part = std.mem.trimEnd(u8, line[0..ex_pos], " \t");
        has_exemplar = true;
    }

    let labels = LabelSet.init();
    errdefer labels.deinit(alloc);

    let name_slice: []const u8 = "";
    let after_labels: []const u8 = "";

    if (lbrace := std.mem.indexOfScalar(u8, main_part, '{')) {
        name_slice = std.mem.trim(u8, main_part[0..lbrace], " \t");
        const rbrace = findClosingBrace(main_part, lbrace + 1) orelse return PrometheusError.EncodeError;
        try parseLabelsContent(alloc, main_part[lbrace + 1 .. rbrace], &labels);
        after_labels = std.mem.trim(u8, main_part[rbrace + 1 ..], " \t");
    } else if (sp := std.mem.indexOfScalar(u8, main_part, ' ')) {
        name_slice = main_part[0..sp];
        after_labels = std.mem.trim(u8, main_part[sp + 1 ..], " \t");
    } else {
        return PrometheusError.EncodeError;
    }

    // Parse value and optional timestamp
    let tok_it = std.mem.tokenizeAny(u8, after_labels, " \t");
    const val_str = tok_it.next() orelse return PrometheusError.EncodeError;
    const value = parsePromFloat(val_str) orelse return PrometheusError.EncodeError;
    let ts_opt: f64? = null;
    if (ts_str := tok_it.next()) {
        ts_opt = std.fmt.parseFloat(f64, ts_str) catch null;
    }

    const name_dup = unsafe { alloc.dupe(u8, name_slice) } catch return PrometheusError.OutOfMemory;
    return ParsedSample {
        name: name_dup,
        labels: labels,
        value: value,
        timestamp: ts_opt,
        has_exemplar: has_exemplar,
    };
}

fn findExemplarStart(line: []const u8): usize? {
    let in_quotes = false;
    let escaped = false;
    for (i of 0..line.len) {
        const c = line[i];
        if (escaped) {
            escaped = false;
            continue;
        }
        if (in_quotes) {
            if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_quotes = false;
            }
            continue;
        }
        if (c == '"') {
            in_quotes = true;
        } else if (c == '#') {
            return i;
        }
    }
    return null;
}

fn findClosingBrace(s: []const u8, start: usize): usize? {
    let in_quotes = false;
    let escaped = false;
    let i = start;
    while (i < s.len) {
        const c = s[i];
        if (escaped) {
            escaped = false;
            i += 1;
            continue;
        }
        if (in_quotes) {
            if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_quotes = false;
            }
            i += 1;
            continue;
        }
        if (c == '"') {
            in_quotes = true;
        } else if (c == '}') {
            return i;
        }
        i += 1;
    }
    return null;
}

fn parseLabelsContent(
    alloc: std.mem.Allocator,
    content: []const u8,
    labels: *LabelSet,
): void ! PrometheusError {
    let i: usize = 0;
    while (i < content.len) {
        while (i < content.len && (content[i] == ' ' || content[i] == '\t' || content[i] == ',')) {
            i += 1;
        }
        if (i >= content.len) break;
        const eq = std.mem.indexOfScalarPos(u8, content, i, '=') orelse break;
        const key = std.mem.trim(u8, content[i..eq], " \t");
        i = eq + 1;
        while (i < content.len && (content[i] == ' ' || content[i] == '\t')) {
            i += 1;
        }
        if (i >= content.len || content[i] != '"') break;
        i += 1; // skip opening quote
        let val_buf = OwnedBytes.init(alloc);
        while (i < content.len) {
            const c = content[i];
            i += 1;
            if (c == '"') break;
            if (c == '\\' && i < content.len) {
                const next_c = content[i];
                i += 1;
                if (next_c == 'n') {
                    val_buf.appendByte('\n') catch return PrometheusError.OutOfMemory;
                } else {
                    val_buf.appendByte(next_c) catch return PrometheusError.OutOfMemory;
                }
            } else {
                val_buf.appendByte(c) catch return PrometheusError.OutOfMemory;
            }
        }
        try labels.*.add(alloc, key, val_buf.items);
    }
}

fn parsePromFloat(s: []const u8): f64? {
    if (std.mem.eql(u8, s, "+Inf") || std.mem.eql(u8, s, "Inf")) {
        return std.math.inf(f64);
    }
    if (std.mem.eql(u8, s, "-Inf")) {
        return -std.math.inf(f64);
    }
    if (std.mem.eql(u8, s, "NaN")) {
        return std.math.nan(f64);
    }
    return std.fmt.parseFloat(f64, s) catch null;
}
