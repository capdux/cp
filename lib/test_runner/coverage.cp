// Source: Absorbed from _ref/puppeteer/packages/puppeteer-core/src/cdp/Coverage.ts & _ref/playwright/packages/playwright-core/src/server/chromium/crCoverage.ts | Synced: 2026-12-01
// ============================================================================
// lib/test_runner/coverage.cp — Universal Disjoint-Range Coverage Engine & LCOV
// Zero external dependencies; decoupled from browser/CDP runtimes.
// ============================================================================

const std = @import("std");

pub struct CoverageRange {
    pub start_offset: usize = 0,
    pub end_offset: usize = 0,
    pub count: u32 = 0,
}

pub struct ByteRange {
    pub start: usize = 0,
    pub end: usize = 0,
}

pub struct CoverageSummary {
    pub total_bytes: usize = 0,
    pub covered_bytes: usize = 0,
    pub total_lines: usize = 0,
    pub covered_lines: usize = 0,
    pub byte_pct: f64 = 0.0,
    pub line_pct: f64 = 0.0,
}

pub struct ScriptCoverageEntry {
    pub url: []const u8 = "",
    pub source_text: []const u8 = "",
    pub ranges: []const ByteRange = &.{},
}

struct RangePoint {
    offset: usize = 0,
    kind: u8 = 0, // 0 = start, 1 = end
    length: usize = 0,
    count: u32 = 0,
}

fn rangePointLessThan(_: void, a: RangePoint, b: RangePoint): bool {
    if (a.offset != b.offset) return a.offset < b.offset;
    if (a.kind != b.kind) return a.kind > b.kind; // end (1) before start (0)
    if (a.kind == 0) return a.length > b.length; // longer outer start first
    return a.length < b.length; // shorter inner end first
}

fn isLineCovered(
    line_start: usize,
    line_end: usize,
    source_len: usize,
    covered_ranges: []const ByteRange,
): bool {
    for (r of covered_ranges) {
        if (r.end <= r.start) continue;
        const rs = if (r.start <= source_len) r.start else source_len;
        const re = if (r.end <= source_len) r.end else source_len;
        if (re <= rs) continue;

        if (line_end > line_start) {
            if (rs < line_end && re > line_start) return true;
        } else {
            // Empty line: covered if line_start falls inside [rs, re)
            if (rs <= line_start && line_start < re) return true;
        }
    }
    return false;
}

pub struct CoverageEngine {
    /// Scanline algorithm matching Puppeteer/Playwright's convertToDisjointRanges.
    /// Handles nested V8 function/block ranges, zero-count hole carving, and adjacent merging.
    pub static fn convertToDisjointRanges(
        alloc: std.mem.Allocator,
        nested_ranges: []const CoverageRange,
    ): ([]ByteRange)! {
        if (nested_ranges.len == 0) {
            return alloc.alloc(ByteRange, 0);
        }

        let points: std.ArrayList(RangePoint) = .empty;
        defer points.deinit(alloc);

        for (r of nested_ranges) {
            if (r.end_offset <= r.start_offset) continue;
            const len = r.end_offset - r.start_offset;
            points.append(alloc, RangePoint{
                offset: r.start_offset,
                kind: 0,
                length: len,
                count: r.count,
            })?;
            points.append(alloc, RangePoint{
                offset: r.end_offset,
                kind: 1,
                length: len,
                count: r.count,
            })?;
        }

        if (points.items.len == 0) {
            return alloc.alloc(ByteRange, 0);
        }

        std.mem.sort(RangePoint, points.items, {}, rangePointLessThan);

        let hit_stack: std.ArrayList(u32) = .empty;
        defer hit_stack.deinit(alloc);

        let out: std.ArrayList(ByteRange) = .empty;
        errdefer out.deinit(alloc);

        let last_offset: usize = 0;

        for (pt of points.items) {
            if (hit_stack.items.len > 0 && last_offset < pt.offset && hit_stack.items[hit_stack.items.len - 1] > 0) {
                if (out.items.len > 0 && out.items[out.items.len - 1].end == last_offset) {
                    out.items[out.items.len - 1].end = pt.offset;
                } else {
                    out.append(alloc, ByteRange{
                        start: last_offset,
                        end: pt.offset,
                    })?;
                }
            }

            last_offset = pt.offset;
            if (pt.kind == 0) {
                hit_stack.append(alloc, pt.count)?;
            } else {
                if (hit_stack.items.len > 0) {
                    hit_stack.items.len -= 1;
                }
            }
        }

        return out.toOwnedSlice(alloc);
    }

    /// Zero-heap-allocation scanline variant writing merged disjoint byte ranges into caller buffer.
    pub static fn convertToDisjointRangesInto(
        starts: []const usize,
        ends: []const usize,
        counts: []const usize,
        out_ranges: []ByteRange,
    ): usize {
        const n = @min(starts.len, @min(ends.len, counts.len));
        if (n == 0 || out_ranges.len == 0) return 0;

        let points: [256]RangePoint = undefined;
        let pcount: usize = 0;
        let i: usize = 0;
        while (i < n && pcount + 2 <= points.len) : (i += 1) {
            const s = starts[i];
            const e = ends[i];
            if (e <= s) continue;
            const len = e - s;
            const cnt: u32 = if (counts[i] > 0xFFFFFFFF) 0xFFFFFFFF else (counts[i] as u32);
            points[pcount] = RangePoint{ offset: s, kind: 0, length: len, count: cnt };
            pcount += 1;
            points[pcount] = RangePoint{ offset: e, kind: 1, length: len, count: cnt };
            pcount += 1;
        }
        if (pcount == 0) return 0;

        std.mem.sort(RangePoint, points[0..pcount], {}, rangePointLessThan);

        let hit_stack: [128]u32 = undefined;
        let stack_len: usize = 0;
        let out_len: usize = 0;
        let last_offset: usize = 0;

        let pi: usize = 0;
        while (pi < pcount) : (pi += 1) {
            const pt = points[pi];
            if (stack_len > 0 && last_offset < pt.offset && hit_stack[stack_len - 1] > 0) {
                if (out_len > 0 && out_ranges[out_len - 1].end == last_offset) {
                    let updated = out_ranges[out_len - 1];
                    updated.end = pt.offset;
                    out_ranges[out_len - 1] = updated;
                } else if (out_len < out_ranges.len) {
                    out_ranges[out_len] = ByteRange{ start: last_offset, end: pt.offset };
                    out_len += 1;
                }
            }
            last_offset = pt.offset;
            if (pt.kind == 0) {
                if (stack_len < hit_stack.len) {
                    hit_stack[stack_len] = pt.count;
                    stack_len += 1;
                }
            } else {
                if (stack_len > 0) stack_len -= 1;
            }
        }
        return out_len;
    }

    /// Computes exact byte coverage and line coverage statistics for a source text.
    pub static fn summarizeBytesAndLines(
        source_text: []const u8,
        covered_ranges: []const ByteRange,
    ): CoverageSummary {
        if (source_text.len == 0) {
            return CoverageSummary{};
        }

        const total_bytes = source_text.len;
        let covered_bytes: usize = 0;
        let max_covered_end: usize = 0;

        for (r of covered_ranges) {
            if (r.end <= r.start) continue;
            const rs = if (r.start <= total_bytes) r.start else total_bytes;
            const re = if (r.end <= total_bytes) r.end else total_bytes;
            if (re <= rs) continue;

            if (rs >= max_covered_end) {
                covered_bytes += re - rs;
                max_covered_end = re;
            } else if (re > max_covered_end) {
                covered_bytes += re - max_covered_end;
                max_covered_end = re;
            }
        }

        let total_lines: usize = 0;
        let covered_lines: usize = 0;
        let line_start: usize = 0;
        let i: usize = 0;

        while (i < total_bytes) : (i += 1) {
            if (source_text[i] == '\n') {
                const line_end = if (i > line_start && source_text[i - 1] == '\r') i - 1 else i;
                total_lines += 1;
                if (isLineCovered(line_start, line_end, total_bytes, covered_ranges)) {
                    covered_lines += 1;
                }
                line_start = i + 1;
            }
        }

        if (line_start < total_bytes) {
            total_lines += 1;
            if (isLineCovered(line_start, total_bytes, total_bytes, covered_ranges)) {
                covered_lines += 1;
            }
        }

        const byte_pct: f64 = ((covered_bytes as f64) * 100.0) / (total_bytes as f64);
        const line_pct: f64 = if (total_lines > 0)
            ((covered_lines as f64) * 100.0) / (total_lines as f64)
        else
            0.0;

        return CoverageSummary{
            total_bytes: total_bytes,
            covered_bytes: covered_bytes,
            total_lines: total_lines,
            covered_lines: covered_lines,
            byte_pct: byte_pct,
            line_pct: line_pct,
        };
    }

    /// Formats coverage entries into a standard LCOV report (TN/SF/DA/LF/LH/end_of_record).
    pub static fn formatLcov(
        alloc: std.mem.Allocator,
        entries: []const ScriptCoverageEntry,
    ): ([]u8)! {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(alloc);

        let num_buf: [64]u8 = undefined;

        for (entry of entries) {
            out.appendSlice(alloc, "TN:\nSF:")?;
            out.appendSlice(alloc, entry.url)?;
            out.append(alloc, '\n')?;

            const src = entry.source_text;
            const total_bytes = src.len;
            let total_lines: usize = 0;
            let covered_lines: usize = 0;
            let line_start: usize = 0;
            let i: usize = 0;

            while (i < total_bytes) : (i += 1) {
                if (src[i] == '\n') {
                    const line_end = if (i > line_start && src[i - 1] == '\r') i - 1 else i;
                    total_lines += 1;
                    const hit: u8 = if (isLineCovered(line_start, line_end, total_bytes, entry.ranges)) 1 else 0;
                    if (hit > 0) covered_lines += 1;

                    const da_line = std.fmt.bufPrint(&num_buf, "DA:{d},{d}\n", .{ total_lines, hit }) catch unreachable;
                    out.appendSlice(alloc, da_line)?;
                    line_start = i + 1;
                }
            }

            if (line_start < total_bytes) {
                total_lines += 1;
                const hit: u8 = if (isLineCovered(line_start, total_bytes, total_bytes, entry.ranges)) 1 else 0;
                if (hit > 0) covered_lines += 1;

                const da_line = std.fmt.bufPrint(&num_buf, "DA:{d},{d}\n", .{ total_lines, hit }) catch unreachable;
                out.appendSlice(alloc, da_line)?;
            }

            const lf_line = std.fmt.bufPrint(&num_buf, "LF:{d}\n", .{total_lines}) catch unreachable;
            out.appendSlice(alloc, lf_line)?;

            const lh_line = std.fmt.bufPrint(&num_buf, "LH:{d}\n", .{covered_lines}) catch unreachable;
            out.appendSlice(alloc, lh_line)?;

            out.appendSlice(alloc, "end_of_record\n")?;
        }

        return out.toOwnedSlice(alloc);
    }
}
