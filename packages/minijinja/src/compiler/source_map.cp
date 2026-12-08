// Bytecode-to-source mapping and token stream debug utilities for MiniJinja.
// Enables mapping VM instruction pointers back to template source lines/columns,
// finding instructions for a source line, and formatting token streams for diagnostics.

const std = @import("std");
import { Span } from "../error.cp";
import { Token, TokenKind, TokenStream } from "./tokens.cp";
import { Instructions, InstructionKind } from "./instructions.cp";

/// A single bytecode IP range mapped to a template source `Span`.
pub struct SourceMapEntry {
    start_ip: u32 = 0,
    end_ip: u32 = 0,
    span: Span = Span.zero(),
}

/// Compact source map mapping bytecode instruction pointers to source spans.
pub struct SourceMap {
    template_name: []u8,
    entries: std.ArrayListUnmanaged(SourceMapEntry) = .empty,

    /// Builds a compressed `SourceMap` from compiled `Instructions` by merging
    /// consecutive instructions sharing the same source `Span`.
    pub static fn build(alloc: std.mem.Allocator, instrs: *const Instructions): SourceMap! {
        let sm = SourceMap{
            template_name: alloc.dupe(u8, instrs.name)?,
            entries: .empty,
        };
        errdefer sm.deinit(alloc);

        let i: usize = 0;
        while (i < instrs.code.items.len) : (i += 1) {
            const sp = instrs.code.items[i].span;
            if (sp.isZero()) continue;
            const ip: u32 = u32(i);
            if (sm.entries.items.len > 0) {
                const last_idx = sm.entries.items.len - 1;
                if (sm.entries.items[last_idx].span.eql(sp) && sm.entries.items[last_idx].end_ip == ip) {
                    sm.entries.items[last_idx].end_ip = ip + 1;
                    continue;
                }
            }
            sm.entries.append(alloc, SourceMapEntry{
                start_ip: ip,
                end_ip: ip + 1,
                span: sp,
            })?;
        }
        return sm;
    }

    /// Looks up the source `Span` corresponding to bytecode instruction pointer `ip`.
    pub fn lookupSpan(ip: u32): Span? {
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ent = _.entries.items[mid];
            if (ip < ent.start_ip) {
                hi = mid;
            } else if (ip >= ent.end_ip) {
                lo = mid + 1;
            } else {
                return ent.span;
            }
        }
        return null;
    }

    /// Finds the first bytecode IP mapped to 1-based `line_num`, or `null`.
    pub fn findFirstIpForLine(line_num: u32): u32? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const sp = _.entries.items[i].span;
            if (line_num >= sp.start_line && line_num <= sp.end_line) {
                return _.entries.items[i].start_ip;
            }
        }
        return null;
    }

    pub fn entryCount(): usize {
        return _.entries.items.len;
    }

    /// Formats the source map as a readable table for debugging.
    pub fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        const hdr = std.fmt.allocPrint(alloc, "SourceMap({s}, entries={d})\n", .{ _.template_name, _.entries.items.len })?;
        defer alloc.free(hdr);
        out.appendSlice(alloc, hdr)?;

        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const e = _.entries.items[i];
            const line = std.fmt.allocPrint(
                alloc,
                "  ip[{d}..{d}] -> {d}:{d}-{d}:{d}\n",
                .{ e.start_ip, e.end_ip, e.span.start_line, e.span.start_col, e.span.end_line, e.span.end_col },
            )?;
            defer alloc.free(line);
            out.appendSlice(alloc, line)?;
        }
        return out.toOwnedSlice(alloc);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.template_name);
        _.entries.deinit(alloc);
    }
}

/// Formats a `TokenStream` into a human-readable multi-line dump for lexer debugging.
pub fn formatTokenStreamAlloc(alloc: std.mem.Allocator, stream: *const TokenStream): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    const toks = stream.items();
    let i: usize = 0;
    while (i < toks.len) : (i += 1) {
        const t = toks[i];
        const prefix = std.fmt.allocPrint(
            alloc,
            "[{d: >3}] {d}:{d} {s}",
            .{ i, t.span.start_line, t.span.start_col, TokenKind.description(t.kind) },
        )?;
        defer alloc.free(prefix);
        out.appendSlice(alloc, prefix)?;

        switch (t.kind) {
            .TemplateData, .Ident, .Str => {
                out.appendSlice(alloc, "(\"")?;
                out.appendSlice(alloc, t.text)?;
                out.appendSlice(alloc, "\")")?;
            },
            .Int => {
                const s = std.fmt.allocPrint(alloc, "({d})", .{t.int_val})?;
                defer alloc.free(s);
                out.appendSlice(alloc, s)?;
            },
            .Float => {
                const s = std.fmt.allocPrint(alloc, "({d})", .{t.float_val})?;
                defer alloc.free(s);
                out.appendSlice(alloc, s)?;
            },
            else => {},
        }
        out.append(alloc, '\n')?;
    }
    return out.toOwnedSlice(alloc);
}
