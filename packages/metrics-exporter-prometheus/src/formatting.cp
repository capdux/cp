// packages/metrics-exporter-prometheus/src/formatting.cp
// Prometheus text exposition format 0.0.4 rendering and name/label/description sanitization.
const std = @import("std");
import { Unit, LabelSet } from "./common.cp";

/// Valid first character of a Prometheus metric name: `[a-zA-Z_:]`.
pub fn validMetricNameStartChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or c == '_' or c == ':';
}

/// Valid subsequent character of a Prometheus metric name: `[a-zA-Z0-9_:]`.
pub fn validMetricNameChar(c: u8): bool {
    return validMetricNameStartChar(c) or (c >= '0' and c <= '9');
}

/// Valid first character of a Prometheus label key: `[a-zA-Z_]`.
pub fn validLabelKeyStartChar(c: u8): bool {
    return (c >= 'a' and c <= 'z') or (c >= 'A' and c <= 'Z') or c == '_';
}

/// Valid subsequent character of a Prometheus label key: `[a-zA-Z0-9_]`.
pub fn validLabelKeyChar(c: u8): bool {
    return validLabelKeyStartChar(c) or (c >= '0' and c <= '9');
}

/// Sanitize a metric name to conform to Prometheus `[a-zA-Z_:][a-zA-Z0-9_:]*`.
pub fn sanitizeMetricName(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, name.len) }?;
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        const ok = if (i == 0) validMetricNameStartChar(c) else validMetricNameChar(c);
        out[i] = if (ok) c else '_';
        i += 1;
    }
    return out;
}

/// Sanitize a label key to conform to Prometheus `[a-zA-Z_][a-zA-Z0-9_]*`.
pub fn sanitizeLabelKey(alloc: std.mem.Allocator, key: []const u8): ![]u8 {
    let out = unsafe { alloc.alloc(u8, key.len) }?;
    let i: usize = 0;
    while (i < key.len) {
        const c = key[i];
        const ok = if (i == 0) validLabelKeyStartChar(c) else validLabelKeyChar(c);
        out[i] = if (ok) c else '_';
        i += 1;
    }
    return out;
}

/// Escape a label value (`\` -> `\\`, `"` -> `\"`, `\n` -> `\n`).
pub fn sanitizeLabelValue(alloc: std.mem.Allocator, val: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of val) {
        if (c == '\\') {
            out.appendSlice(alloc, "\\\\")?;
        } else if (c == '"') {
            out.appendSlice(alloc, "\\\"")?;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n")?;
        } else {
            out.append(alloc, c)?;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Escape a `# HELP` description (`\` -> `\\`, `\n` -> `\n`).
pub fn sanitizeDescription(alloc: std.mem.Allocator, desc: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    for (c of desc) {
        if (c == '\\') {
            out.appendSlice(alloc, "\\\\")?;
        } else if (c == '\n') {
            out.appendSlice(alloc, "\\n")?;
        } else {
            out.append(alloc, c)?;
        }
    }
    return out.toOwnedSlice(alloc);
}

const KNOWN_SUFFIXES: [4][]const u8 = .{ "_sum", "_count", "_bucket", "_total" };

/// Append a metric name with optional unit (inserted before known suffixes) and optional suffix.
pub fn appendMetricName(
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    name: []const u8,
    unit: Unit?,
    suffix: ([]const u8)?,
): !void {
    const start_len = buf.items.len;
    buf.appendSlice(alloc, name)?;

    if (u := unit) {
        if (unit_str := u.prometheusSuffix()) {
            let handled = false;
            for (ks of KNOWN_SUFFIXES) {
                const cur = buf.items[start_len..];
                if (std.mem.endsWith(u8, cur, ks)) {
                    const base_len = cur.len - ks.len;
                    if (!std.mem.endsWith(u8, cur[0..base_len], unit_str)) {
                        const tail = unsafe { alloc.dupe(u8, ks) }?;
                        defer { unsafe { alloc.free(tail); } }
                        buf.shrinkRetainingCapacity(start_len + base_len);
                        buf.append(alloc, '_')?;
                        buf.appendSlice(alloc, unit_str)?;
                        buf.appendSlice(alloc, tail)?;
                    }
                    handled = true;
                    break;
                }
            }
            if (!handled) {
                const cur = buf.items[start_len..];
                if (!std.mem.endsWith(u8, cur, unit_str)) {
                    buf.append(alloc, '_')?;
                    buf.appendSlice(alloc, unit_str)?;
                }
            }
        }
    }

    if (sfx := suffix) {
        const cur = buf.items[start_len..];
        if (!std.mem.endsWith(u8, cur, sfx)) {
            buf.append(alloc, '_')?;
            buf.appendSlice(alloc, sfx)?;
        }
    }
}

/// Write a `# HELP <name> <desc>\n` line into `buf`.
pub fn writeHelpLine(
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    name: []const u8,
    unit: Unit?,
    suffix: ([]const u8)?,
    desc: []const u8,
): !void {
    buf.appendSlice(alloc, "# HELP ")?;
    appendMetricName(alloc, buf, name, unit, suffix)?;
    buf.append(alloc, ' ')?;
    const clean = sanitizeDescription(alloc, desc)?;
    defer { unsafe { alloc.free(clean); } }
    buf.appendSlice(alloc, clean)?;
    buf.append(alloc, '\n')?;
}

/// Write a `# TYPE <name> <metric_type>\n` line into `buf`.
pub fn writeTypeLine(
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    name: []const u8,
    unit: Unit?,
    suffix: ([]const u8)?,
    metric_type: []const u8,
): !void {
    buf.appendSlice(alloc, "# TYPE ")?;
    appendMetricName(alloc, buf, name, unit, suffix)?;
    buf.append(alloc, ' ')?;
    buf.appendSlice(alloc, metric_type)?;
    buf.append(alloc, '\n')?;
}

/// Format an `f64` value according to Prometheus text exposition rules (`+Inf`, `-Inf`, `NaN`).
pub fn formatPrometheusFloat(alloc: std.mem.Allocator, val: f64): ![]u8 {
    if (std.math.isNan(val)) return unsafe { alloc.dupe(u8, "NaN") };
    if (std.math.isPositiveInf(val)) return unsafe { alloc.dupe(u8, "+Inf") };
    if (std.math.isNegativeInf(val)) return unsafe { alloc.dupe(u8, "-Inf") };
    return std.fmt.allocPrint(alloc, "{d}", .{val});
}

fn appendLabelBlock(
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    labels: *const LabelSet,
    extra_key: ([]const u8)?,
    extra_val: ([]const u8)?,
): !void {
    const has_extra = (extra_key != null and extra_val != null);
    if (labels.isEmpty() and !has_extra) return;

    buf.append(alloc, '{')?;
    let first = true;
    for (l of labels.labels.items) {
        if (!first) buf.append(alloc, ',')?;
        first = false;
        const sk = sanitizeLabelKey(alloc, l.key)?;
        defer { unsafe { alloc.free(sk); } }
        const sv = sanitizeLabelValue(alloc, l.value)?;
        defer { unsafe { alloc.free(sv); } }
        buf.appendSlice(alloc, sk)?;
        buf.appendSlice(alloc, "=\"")?;
        buf.appendSlice(alloc, sv)?;
        buf.append(alloc, '"')?;
    }
    if (has_extra) {
        if (!first) buf.append(alloc, ',')?;
        buf.appendSlice(alloc, extra_key.?)?;
        buf.appendSlice(alloc, "=\"")?;
        buf.appendSlice(alloc, extra_val.?)?;
        buf.append(alloc, '"')?;
    }
    buf.append(alloc, '}')?;
}

/// Write a Prometheus metric sample line with a `u64` value.
pub fn writeMetricLineU64(
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    name: []const u8,
    suffix: ([]const u8)?,
    labels: *const LabelSet,
    extra_key: ([]const u8)?,
    extra_val: ([]const u8)?,
    value: u64,
    unit: Unit?,
): !void {
    appendMetricName(alloc, buf, name, unit, suffix)?;
    appendLabelBlock(alloc, buf, labels, extra_key, extra_val)?;
    const vstr = std.fmt.allocPrint(alloc, " {d}\n", .{value})?;
    defer { unsafe { alloc.free(vstr); } }
    buf.appendSlice(alloc, vstr)?;
}

/// Write a Prometheus metric sample line with an `f64` value.
pub fn writeMetricLineF64(
    alloc: std.mem.Allocator,
    buf: *std.ArrayList(u8),
    name: []const u8,
    suffix: ([]const u8)?,
    labels: *const LabelSet,
    extra_key: ([]const u8)?,
    extra_val: ([]const u8)?,
    value: f64,
    unit: Unit?,
): !void {
    appendMetricName(alloc, buf, name, unit, suffix)?;
    appendLabelBlock(alloc, buf, labels, extra_key, extra_val)?;
    const fstr = formatPrometheusFloat(alloc, value)?;
    defer { unsafe { alloc.free(fstr); } }
    buf.append(alloc, ' ')?;
    buf.appendSlice(alloc, fstr)?;
    buf.append(alloc, '\n')?;
}
