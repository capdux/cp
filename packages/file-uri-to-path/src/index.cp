// Source: npm/file-uri-to-path@2.0.0 (https://github.com/TooTallNate/file-uri-to-path, MIT) | Upstream LOC: 51 -> CP LOC: 58 (113.7%)
const std = @import("std");
pub const FileUriError = error{ InvalidFileUri, MalformedUri, OutOfMemory };

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

pub fn decodeUri(allocator: std.mem.Allocator, input: []const u8): FileUriError![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%') {
            if (i + 2 >= input.len) return FileUriError.MalformedUri;
            const d: u8 = ((hexVal(input[i + 1]) ?? return FileUriError.MalformedUri) << 4) |
                (hexVal(input[i + 2]) ?? return FileUriError.MalformedUri);
            if (std.mem.indexOfScalar(u8, ";,/?:@&=+$#", d) != null) try out.appendSlice(allocator, input[i .. i + 3])
            else try out.append(allocator, d);
            i += 3;
        } else { try out.append(allocator, input[i]); i += 1; }
    }
    return out.toOwnedSlice(allocator);
}

fn findLastOnFirstLine(s: []const u8, needle: u8): usize? {
    let found: usize? = null;
    for (i of 0..s.len) {
        if (s[i] == '\n' || s[i] == '\r') break;
        if (s[i] == needle && i > 0) found = i;
    }
    return found;
}

pub fn fileUriToPathWithSep(allocator: std.mem.Allocator, uri: []const u8, sep: u8): FileUriError![]u8 {
    if (uri.len <= 7 || !std.mem.eql(u8, uri[0..7], "file://")) return FileUriError.InvalidFileUri;
    const rest = try decodeUri(allocator, uri[7..]);
    defer allocator.free(rest);
    let host: []const u8 = "";
    let raw_path: []const u8 = rest;
    if (idx := std.mem.indexOfScalar(u8, rest, '/')) { host = rest[0..idx]; raw_path = rest[idx + 1 ..]; }
    if (std.mem.eql(u8, host, "localhost")) host = "";
    let path = try allocator.dupe(u8, raw_path);
    defer allocator.free(path);
    if (bar := findLastOnFirstLine(path, '|')) path[bar] = ':';
    if (sep == '\\') { for (j of 0..path.len) { if (path[j] == '/') path[j] = '\\'; } }
    let res: std.ArrayList(u8) = .empty;
    errdefer res.deinit(allocator);
    if (host.len > 0) { try res.append(allocator, sep); try res.append(allocator, sep); try res.appendSlice(allocator, host); }
    if (findLastOnFirstLine(path, ':') == null) try res.append(allocator, sep);
    try res.appendSlice(allocator, path);
    return res.toOwnedSlice(allocator);
}

pub fn fileUriToPath(allocator: std.mem.Allocator, uri: []const u8): FileUriError![]u8 { return fileUriToPathWithSep(allocator, uri, std.fs.path.sep); }
