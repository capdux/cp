// packages/httpmock/src/api_output.cp
// Rich assertion failure formatting, mismatch descriptions, and token diff rendering.
// Mirrors crates.io/httpmock@0.9.0 src/api/output.rs.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isSpace } from "cap:ascii";
import { titleCase } from "./common_util.cp";
import {
    ClosestMatch,
    Mismatch,
    SingleValueComparison,
    KeyValueComparison,
    KeyValueComparisonKeyValuePair,
    FunctionComparison,
    MatchingStrategy,
    DiffResult,
    DiffKind,
} from "./common_model.cp";

const INDENT: []const u8 = "    ";
const SEPARATOR: []const u8 = "------------------------------------------------------------\n";

/// Format a complete human-readable assertion failure message mirroring `api/output.rs::fail_with`.
pub fn formatAssertionFailure(
    alloc: std.mem.Allocator,
    actual_hits: usize,
    expected_hits: usize,
    closest_match: (*const ClosestMatch)?,
): []u8! {
    let out = OwnedBytes.init(alloc);

    const header = try std.fmt.allocPrint(
        alloc,
        "{d} of {d} expected {s} matched the mock specification.\n",
        .{ actual_hits, expected_hits, if (expected_hits == 1) "request" else "requests" },
    );
    defer { unsafe { alloc.free(header); } }
    try out.appendSlice(header);

    if (closest_match == null) {
        try out.appendSlice("The mock server did not receive any unmatched requests.\n");
        return try out.toOwnedSlice();
    }
    const cm = closest_match.?;

    const sub = try std.fmt.allocPrint(
        alloc,
        "Here is a comparison with the most similar unmatched request (request number {d}):\n\n",
        .{cm.request_index + 1},
    );
    defer { unsafe { alloc.free(sub); } }
    try out.appendSlice(sub);

    for (i of 0..cm.mismatches.items.len) {
        const section = try createMismatchOutput(alloc, @as(usize, @intCast(i)) + 1, &cm.mismatches.items[i]);
        defer { unsafe { alloc.free(section); } }
        try out.appendSlice(section);
        try out.appendByte('\n');
    }

    return try out.toOwnedSlice();
}

/// Format a single numbered mismatch section mirroring `create_mismatch_output`.
pub fn createMismatchOutput(
    alloc: std.mem.Allocator,
    idx: usize,
    mismatch: *const Mismatch,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    try writeHeader(alloc, &out, idx, mismatch);

    if (cmp := mismatch.comparison) {
        try handleSingleValueComparison(alloc, &out, mismatch, &cmp);
    } else if (kvc := mismatch.key_value_comparison) {
        try handleKeyValueComparison(alloc, &out, mismatch, &kvc);
    } else if (fc := mismatch.function_comparison) {
        try handleFunctionComparison(alloc, &out, mismatch, &fc);
    }

    if (d := mismatch.diff) {
        try out.appendSlice(alloc, "\nDiff:\n");
        const diff_txt = try createDiffResultOutput(alloc, &d);
        defer { unsafe { alloc.free(diff_txt); } }
        try out.appendSlice(alloc, diff_txt);
    }

    try writeFooter(alloc, &out, mismatch);
    return try out.toOwnedSlice(alloc);
}

fn writeHeader(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    idx: usize,
    mismatch: *const Mismatch,
): void! {
    const tc = try titleCase(alloc, mismatch.entity);
    defer { unsafe { alloc.free(tc); } }
    try out.appendSlice(alloc, SEPARATOR);
    const line = try std.fmt.allocPrint(alloc, "{d} : {s} Mismatch\n", .{ idx, tc });
    defer { unsafe { alloc.free(line); } }
    try out.appendSlice(alloc, line);
    try out.appendSlice(alloc, SEPARATOR);
}

fn handleSingleValueComparison(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    mismatch: *const Mismatch,
    cmp: *const SingleValueComparison,
): void! {
    const exp_q = try quoteIfWhitespace(alloc, cmp.expected);
    defer { unsafe { alloc.free(exp_q); } }
    const act_q = try quoteIfWhitespace(alloc, cmp.actual);
    defer { unsafe { alloc.free(act_q); } }

    const block = try std.fmt.allocPrint(
        alloc,
        "Expected:\n{s}{s}  [{s}]  {s}\n\nReceived:\n{s}{s}\n",
        .{ INDENT, mismatch.entity, cmp.operator, exp_q, INDENT, act_q },
    );
    defer { unsafe { alloc.free(block); } }
    try out.appendSlice(alloc, block);
}

fn handleKeyValueComparison(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    mismatch: *const Mismatch,
    kvc: *const KeyValueComparison,
): void! {
    try out.appendSlice(alloc, "Expected:\n");
    if (k := kvc.key) {
        const ek = try quoteIfWhitespace(alloc, k.expected);
        defer { unsafe { alloc.free(ek); } }
        const line = try std.fmt.allocPrint(alloc, "{s}key    [{s}]  {s}\n", .{ INDENT, k.operator, ek });
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(alloc, line);
    }
    if (v := kvc.value) {
        const ev = try quoteIfWhitespace(alloc, v.expected);
        defer { unsafe { alloc.free(ev); } }
        const line = try std.fmt.allocPrint(alloc, "{s}value  [{s}]  {s}\n", .{ INDENT, v.operator, ev });
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(alloc, line);
    }
    if (ec := kvc.expected_count) {
        const ac = kvc.actual_count ?? 0;
        const line = try std.fmt.allocPrint(
            alloc,
            "{s}count  [equals]  {d} {s} (received {d} {s})\n",
            .{ INDENT, ec, timesStr(ec), ac, timesStr(ac) },
        );
        defer { unsafe { alloc.free(line); } }
        try out.appendSlice(alloc, line);
    }

    try out.append(alloc, '\n');

    if (mismatch.best_match) {
        const hdr = try std.fmt.allocPrint(alloc, "Received (most similar {s}):\n", .{mismatch.entity});
        defer { unsafe { alloc.free(hdr); } }
        try out.appendSlice(alloc, hdr);

        const bk: []const u8 = if (k := kvc.key) (k.actual ?? "") else "";
        const bv: ([]const u8)? = if (v := kvc.value) v.actual else null;
        if (bval := bv) {
            const line = try std.fmt.allocPrint(alloc, "{s}{s}={s}\n", .{ INDENT, bk, bval });
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(alloc, line);
        } else {
            const line = try std.fmt.allocPrint(alloc, "{s}{s}\n", .{ INDENT, bk });
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(alloc, line);
        }
    } else {
        try printValueNotInRequest(alloc, out, mismatch.matching_strategy);
    }

    try out.append(alloc, '\n');
    try printAllRequestValues(alloc, out, mismatch.entity, kvc.all.items);
}

fn printAllRequestValues(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    entity: []const u8,
    all: []const KeyValueComparisonKeyValuePair,
): void! {
    const hdr = try std.fmt.allocPrint(alloc, "All received {s} values:\n", .{entity});
    defer { unsafe { alloc.free(hdr); } }
    try out.appendSlice(alloc, hdr);

    if (all.len == 0) {
        try out.appendSlice(alloc, INDENT);
        try out.appendSlice(alloc, "<none>\n");
        return;
    }

    for (i of 0..all.len) {
        const kv = all[i];
        if (v := kv.value) {
            const line = try std.fmt.allocPrint(alloc, "{s}{d}. {s}={s}\n", .{ INDENT, i + 1, kv.key, v });
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(alloc, line);
        } else {
            const line = try std.fmt.allocPrint(alloc, "{s}{d}. {s}\n", .{ INDENT, i + 1, kv.key });
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(alloc, line);
        }
    }
}

fn printValueNotInRequest(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    strategy: MatchingStrategy?,
): void! {
    if (st := strategy) {
        switch (st) {
            MatchingStrategy.Forbidden => {
                try out.appendSlice(alloc, "Received:\n");
                try out.appendSlice(alloc, INDENT);
                try out.appendSlice(alloc, "<forbidden value was present in request>\n");
                return;
            },
            else => {},
        }
    }
    try out.appendSlice(alloc, "Received:\n");
    try out.appendSlice(alloc, INDENT);
    try out.appendSlice(alloc, "<no matching entry present in request>\n");
}

fn handleFunctionComparison(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    mismatch: *const Mismatch,
    fc: *const FunctionComparison,
): void! {
    const line = try std.fmt.allocPrint(
        alloc,
        "Custom request matcher #{d} ({s}) returned false for the received request.\n",
        .{ fc.index + 1, mismatch.matcher_method },
    );
    defer { unsafe { alloc.free(line); } }
    try out.appendSlice(alloc, line);
}

fn writeFooter(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    mismatch: *const Mismatch,
): void! {
    const line = try std.fmt.allocPrint(
        alloc,
        "\nMatcher:  {s}\nDocs:     https://docs.rs/httpmock/latest/httpmock/struct.When.html#method.{s}\n",
        .{ mismatch.matcher_method, mismatch.matcher_method },
    );
    defer { unsafe { alloc.free(line); } }
    try out.appendSlice(alloc, line);
}

/// Render a `DiffResult` into a unified `+` / `-` / ` ` diff view.
pub fn createDiffResultOutput(alloc: std.mem.Allocator, dr: *const DiffResult): []u8! {
    let out = OwnedBytes.init(alloc);

    for (d of dr.differences.items) {
        const prefix: []const u8 = switch (d.kind) {
            DiffKind.Same => "  ",
            DiffKind.Rem => "- ",
            DiffKind.Add => "+ ",
        };
        const trimmed = removeTrailingLinebreak(d.text);
        try out.appendSlice(INDENT);
        try out.appendSlice(prefix);
        try out.appendSlice(trimmed);
        try out.appendByte('\n');
    }
    return try out.toOwnedSlice();
}

pub fn timesStr(v: usize): []const u8 {
    return if (v == 1) "time" else "times";
}

/// Wrap `s` in quotes if it is empty or has leading/trailing whitespace.
pub fn quoteIfWhitespace(alloc: std.mem.Allocator, s: []const u8): []u8! {
    if (s.len == 0) {
        return try unsafe { alloc.dupe(u8, "\"\"") };
    }
    if (isSpace(s[0]) || isSpace(s[s.len - 1])) {
        return try std.fmt.allocPrint(alloc, "\"{s}\"", .{s});
    }
    return try unsafe { alloc.dupe(u8, s) };
}

pub fn removeTrailingLinebreak(s: []const u8): []const u8 {
    let end = s.len;
    if (end > 0 && s[end - 1] == '\n') end -= 1;
    if (end > 0 && s[end - 1] == '\r') end -= 1;
    return s[0..end];
}
