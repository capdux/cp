// Source: npm/d3-fetch@3.0.2 (https://github.com/d3/d3-fetch, ISC) | Upstream LOC: 82 -> CP LOC: 92 (112.2%)
const std = @import("std");

import { ManagedVec } from "cap:col";

pub struct FetchResponse {
    pub ok: bool,
    pub status: u16,
    pub statusText: []const u8,
    pub body: []const u8,
    pub contentType: []const u8 = "application/octet-stream",
}

pub struct BlobData { pub bytes: []const u8, pub mimeType: []const u8 }
pub struct ParsedDocument { pub mimeType: []const u8, pub source: []const u8 }

pub struct DsvTable {
    pub columns: [][]const u8,
    pub rows: [][][]const u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.columns); }
        for (r of _.rows) unsafe { allocator.free(r); }
        unsafe { allocator.free(_.rows); }
    }
}

pub fn responseBlob(response: *const FetchResponse): !BlobData {
    if (!response.ok) return error.HttpResponseNotOk;
    return BlobData { bytes: response.body, mimeType: response.contentType };
}

pub fn responseArrayBuffer(response: *const FetchResponse): ![]const u8 {
    if (!response.ok) return error.HttpResponseNotOk;
    return response.body;
}

pub fn responseText(response: *const FetchResponse): ![]const u8 {
    if (!response.ok) return error.HttpResponseNotOk;
    return response.body;
}

pub fn responseJson(allocator: std.mem.Allocator, response: *const FetchResponse): !std.json.Parsed(std.json.Value)? {
    if (!response.ok) return error.HttpResponseNotOk;
    if (response.status == 204 || response.status == 205) return null;
    return try std.json.parseFromSlice(std.json.Value, allocator, response.body, .{});
}

pub fn parseDsv(allocator: std.mem.Allocator, delimiter: u8, input: []const u8): !DsvTable {
    let lines = ManagedVec<[]const u8>.init(allocator);
    let lit = std.mem.splitScalar(u8, input, '\n');
    while (raw := lit.next()) {
        const line = std.mem.trimEnd(u8, raw, "\r");
        if (line.len > 0) try lines.push(line);
    }
    if (lines.items.len == 0) {
        return DsvTable {
            columns: try unsafe { allocator.alloc([]const u8, 0) },
            rows: try unsafe { allocator.alloc([][]const u8, 0) },
        };
    }
    const cols = try splitLine(allocator, delimiter, lines.items[0]);
    let rows = try unsafe { allocator.alloc([][]const u8, lines.items.len - 1) };
    for (i of 1..lines.items.len) {
        const u = @as(usize, @intCast(i));
        rows[u - 1] = try splitLine(allocator, delimiter, lines.items[u]);
    }
    return DsvTable { columns: cols, rows: rows };
}

fn splitLine(allocator: std.mem.Allocator, delimiter: u8, line: []const u8): ![][]const u8 {
    let fields = std.ArrayList([]const u8).empty;
    errdefer fields.deinit(allocator);
    let it = std.mem.splitScalar(u8, line, delimiter);
    while (f := it.next()) try fields.append(allocator, f);
    return try fields.toOwnedSlice(allocator);
}

pub fn responseCsv(allocator: std.mem.Allocator, response: *const FetchResponse): !DsvTable {
    return try parseDsv(allocator, ',', try responseText(response));
}
pub fn responseTsv(allocator: std.mem.Allocator, response: *const FetchResponse): !DsvTable {
    return try parseDsv(allocator, '\t', try responseText(response));
}
pub fn responseXml(response: *const FetchResponse): !ParsedDocument {
    return ParsedDocument { mimeType: "application/xml", source: try responseText(response) };
}
pub fn responseHtml(response: *const FetchResponse): !ParsedDocument {
    return ParsedDocument { mimeType: "text/html", source: try responseText(response) };
}
pub fn responseSvg(response: *const FetchResponse): !ParsedDocument {
    return ParsedDocument { mimeType: "image/svg+xml", source: try responseText(response) };
}
