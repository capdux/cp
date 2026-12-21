// GitHub issue report URL generator for color-eyre panics and error reports.
// Mirrors crates.io/color-eyre/src/section/github.rs.

const std = @import("std");
import { hexCharUpper } from "cap:ascii";
import { Style } from "./writers.cp";

/// Key-value metadata pair included in generated GitHub issue templates.
pub struct IssueMetadataEntry {
    key: []u8,
    value: []u8,

    pub static fn init(alloc: std.mem.Allocator, key: []const u8, value: []const u8): !IssueMetadataEntry {
        const k_copy = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k_copy); } }
        const v_copy = try unsafe { alloc.dupe(u8, value) };
        return IssueMetadataEntry {
            key: k_copy,
            value: v_copy,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): !IssueMetadataEntry {
        return try IssueMetadataEntry.init(alloc, _.key, _.value);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) {
            unsafe { alloc.free(_.key); }
            _.key = &.{};
        }
        if (_.value.len > 0) {
            unsafe { alloc.free(_.value); }
            _.value = &.{};
        }
    }
}

/// Configuration for generating pre-filled GitHub issue URLs on panics/errors.
pub struct GithubIssueConfig {
    issue_url: []u8,
    metadata: std.ArrayListUnmanaged(IssueMetadataEntry),

    pub static fn init(alloc: std.mem.Allocator, base_url: []const u8): !GithubIssueConfig {
        const url_copy = try unsafe { alloc.dupe(u8, base_url) };
        return GithubIssueConfig {
            issue_url: url_copy,
            metadata: std.ArrayListUnmanaged(IssueMetadataEntry).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.issue_url.len > 0) {
            unsafe { alloc.free(_.issue_url); }
            _.issue_url = &.{};
        }
        for (*m of _.metadata.items) {
            m.deinit(alloc);
        }
        _.metadata.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !GithubIssueConfig {
        let out = try GithubIssueConfig.init(alloc, _.issue_url);
        errdefer out.deinit(alloc);
        for (m of _.metadata.items) {
            const c = try m.clone(alloc);
            try out.metadata.append(alloc, c);
        }
        return out;
    }

    pub fn addMetadata(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        const entry = try IssueMetadataEntry.init(alloc, key, value);
        try _.metadata.append(alloc, entry);
    }

    pub fn metadataCount(): usize {
        return _.metadata.items.len;
    }

    pub fn baseUrl(): []const u8 {
        return _.issue_url;
    }

    /// Build the full percent-encoded GitHub issue creation URL with pre-filled body.
    pub fn buildIssueUrl(
        alloc: std.mem.Allocator,
        error_summary: []const u8,
        backtrace_text: []const u8,
    ): ![]u8 {
        let body = std.ArrayListUnmanaged(u8).empty;
        defer body.deinit(alloc);

        try body.appendSlice(alloc, "**Error / Panic**\n```\n");
        try body.appendSlice(alloc, error_summary);
        try body.appendSlice(alloc, "\n```\n\n");

        if (_.metadata.items.len > 0) {
            try body.appendSlice(alloc, "**Metadata**\n");
            for (m of _.metadata.items) {
                try body.appendSlice(alloc, "- ");
                try body.appendSlice(alloc, m.key);
                try body.appendSlice(alloc, ": ");
                try body.appendSlice(alloc, m.value);
                try body.append(alloc, '\n');
            }
            try body.append(alloc, '\n');
        }

        if (backtrace_text.len > 0) {
            try body.appendSlice(alloc, "**Backtrace**\n```\n");
            try body.appendSlice(alloc, backtrace_text);
            try body.appendSlice(alloc, "\n```\n");
        }

        let url = std.ArrayListUnmanaged(u8).empty;
        errdefer url.deinit(alloc);
        try url.appendSlice(alloc, _.issue_url);
        if (std.mem.indexOf(u8, _.issue_url, "?") != null) {
            try url.appendSlice(alloc, "&body=");
        } else {
            try url.appendSlice(alloc, "?body=");
        }
        try writePercentEncoded(alloc, &url, body.items);
        return try url.toOwnedSlice(alloc);
    }

    /// Format the user-facing GitHub issue footer section for a report.
    pub fn writeIssueSection(
        alloc: std.mem.Allocator,
        out: *std.ArrayListUnmanaged(u8),
        error_summary: []const u8,
        backtrace_text: []const u8,
        url_style: Style,
        use_color: bool,
    ): !void {
        const full_url = try _.buildIssueUrl(alloc, error_summary, backtrace_text);
        defer { unsafe { alloc.free(full_url); } }

        try out.appendSlice(alloc, "\nIf you believe this is a bug, please open an issue at:\n   ");
        try url_style.writeStyled(alloc, out, full_url, use_color);
        try out.append(alloc, '\n');
    }
}

/// RFC 3986 percent-encoding for URL query parameters.
pub fn writePercentEncoded(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), input: []const u8): !void {
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (isUnreservedUrlByte(b)) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, hexCharUpper(b >> 4));
            try out.append(alloc, hexCharUpper(b & 0x0f));
        }
        i += 1;
    }
}

/// Allocate a percent-encoded copy of `input`.
pub fn percentEncodeAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try writePercentEncoded(alloc, &out, input);
    return try out.toOwnedSlice(alloc);
}

fn isUnreservedUrlByte(b: u8): bool {
    return (b >= 'A' and b <= 'Z') or
        (b >= 'a' and b <= 'z') or
        (b >= '0' and b <= '9') or
        b == '-' or b == '_' or b == '.' or b == '~';
}
