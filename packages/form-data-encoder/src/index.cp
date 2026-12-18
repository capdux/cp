// Source: npm/form-data-encoder@4.1.0 (https://github.com/octet-stream/form-data-encoder, MIT) | Upstream LOC: 347 -> CP LOC: 391 (112.7%)
const std = @import("std");
pub const MAX_CHUNK_SIZE: usize = 65536;
pub const BOUNDARY_ALPHABET: []const u8 = "abcdefghijklmnopqrstuvwxyz0123456789";
pub const CRLF: []const u8 = "\r\n";
pub const DASHES: []const u8 = "--";
pub const DEFAULT_FILE_CONTENT_TYPE: []const u8 = "application/octet-stream";
pub error FormDataEncoderError {
    InvalidBoundary,
    OutOfMemory,
}
pub fn createBoundary(seed: u64) -> [16]u8 {
    let state: u64 = if (seed == 0) 0x9E3779B97F4A7C15 else seed;
    let out: [16]u8 = [0; 16];
    let i: usize = 0;
    while (i < 16) {
        state = state +% 0x9E3779B97F4A7C15;
        let z: u64 = state;
        z = (z ^ (z >> 30)) *% 0xBF58476D1CE4E5B9;
        z = (z ^ (z >> 27)) *% 0x94D049BB133111EB;
        z = z ^ (z >> 31);
        const idx: usize = @intCast(z % BOUNDARY_ALPHABET.len);
        out[i] = BOUNDARY_ALPHABET[idx];
        i += 1;
    }
    return out;
}
pub fn createDefaultBoundary(allocator: std.mem.Allocator, seed: u64) -> ![]u8 {
    const suffix = createBoundary(seed);
    return try std.fmt.allocPrint(allocator, "form-data-encoder-{s}", .{suffix});
}
pub fn escapeName(allocator: std.mem.Allocator, name: []const u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c == '\r') {
            try out.appendSlice(allocator, "%0D");
        } else if (c == '\n') {
            try out.appendSlice(allocator, "%0A");
        } else if (c == '"') {
            try out.appendSlice(allocator, "%22");
        } else { try out.append(allocator, c); }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}
pub fn normalizeValue(allocator: std.mem.Allocator, value: []const u8) -> ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < value.len) {
        const c = value[i];
        if (c == '\r') {
            if (i + 1 < value.len && value[i + 1] == '\n') {
                try out.appendSlice(allocator, "\r\n");
                i += 2;
                continue;
            }
            try out.appendSlice(allocator, "\r\n");
            i += 1;
            continue;
        }
        if (c == '\n') {
            try out.appendSlice(allocator, "\r\n");
            i += 1;
            continue;
        }
        try out.append(allocator, c);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}
pub struct ChunkIterator {
    pub data: []const u8,
    pub offset: usize = 0,
    pub max_chunk_size: usize = MAX_CHUNK_SIZE,
    pub fn next(*_) -> ([]const u8)? {
        if (_.data.len == 0 && _.offset == 0) {
            _.offset = 1;
            return _.data;
        }
        if (_.offset >= _.data.len) { return null; }
        const remaining = _.data.len - _.offset;
        const size = if (remaining < _.max_chunk_size) remaining else _.max_chunk_size;
        const slice = _.data[_.offset.._.offset + size];
        _.offset += size;
        return slice;
    }
}
pub fn chunk(value: []const u8) -> ChunkIterator {
    return ChunkIterator {
        data: value,
        offset: 0,
        max_chunk_size: MAX_CHUNK_SIZE,
    };
}
pub struct FileLike {
    pub name: []const u8,
    pub content_type: []const u8 = "",
    pub data: []const u8 = "",
    pub known_size: bool = true,
    pub explicit_size: usize? = null,
    pub fn byteSize() -> usize? {
        if (!_.known_size) { return null; }
        if (_.explicit_size != null) { return _.explicit_size.?; }
        return _.data.len;
    }
    pub fn effectiveType() -> []const u8 {
        if (_.content_type.len == 0) { return DEFAULT_FILE_CONTENT_TYPE; }
        return _.content_type;
    }
}
pub enum FormValueKind: u8 {
    Text,
    File,
}
pub struct FormValue {
    pub kind: FormValueKind = FormValueKind.Text,
    pub text: []const u8 = "",
    pub file: FileLike = FileLike { name: "" },
    pub static fn fromText(s: []const u8) -> FormValue { return FormValue { kind: FormValueKind.Text, text: s }; }
    pub static fn fromFile(f: FileLike) -> FormValue { return FormValue { kind: FormValueKind.File, file: f }; }
}
pub fn isFile(value: FormValue) -> bool { return value.kind == FormValueKind.File; }
pub struct FormEntry {
    pub name: []const u8,
    pub value: FormValue,
}
pub struct FormData {
    pub items: std.ArrayListUnmanaged(FormEntry) = .empty,
    pub static fn init() -> FormData { return FormData { items: .empty }; }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.items.deinit(allocator); }
    pub fn append(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8) -> !void {
        try _.items.append(allocator, FormEntry {
            name: name,
            value: FormValue.fromText(value),
        });
    }
    pub fn appendFile(*_, allocator: std.mem.Allocator, name: []const u8, file: FileLike) -> !void {
        try _.items.append(allocator, FormEntry {
            name: name,
            value: FormValue.fromFile(file),
        });
    }
    pub fn set(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8) -> !void {
        _.deleteAll(name);
        try _.append(allocator, name, value);
    }
    pub fn setFile(*_, allocator: std.mem.Allocator, name: []const u8, file: FileLike) -> !void {
        _.deleteAll(name);
        try _.appendFile(allocator, name, file);
    }
    pub fn deleteAll(*_, name: []const u8) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i].name, name)) {
                * = _.items.orderedRemove(i);
            } else { i += 1; }
        }
    }
    pub fn entries() -> []const FormEntry { return _.items.items; }
    pub fn getAll(allocator: std.mem.Allocator, name: []const u8) -> ![]FormValue {
        let matched: std.ArrayListUnmanaged(FormValue) = .empty;
        errdefer matched.deinit(allocator);
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i].name, name)) { try matched.append(allocator, _.items.items[i].value); }
            i += 1;
        }
        return try matched.toOwnedSlice(allocator);
    }
}
pub fn isFormData(form: FormData?) -> bool { return form != null; }
fn eqlIgnoreCase(a: []const u8, b: []const u8) -> bool {
    if (a.len != b.len) { return false; }
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') { ca += 32; }
        if (cb >= 'A' && cb <= 'Z') { cb += 32; }
        if (ca != cb) { return false; }
        i += 1;
    }
    return true;
}
pub struct EncoderHeaders {
    pub content_type: []const u8,
    pub content_length: ([]const u8)? = null,
    pub fn get(name: []const u8) -> ([]const u8)? {
        if (eqlIgnoreCase(name, "Content-Type")) { return _.content_type; }
        if (eqlIgnoreCase(name, "Content-Length")) { return _.content_length; }
        return null;
    }
    pub fn has(name: []const u8) -> bool { return _.get(name) != null; }
}
pub struct EncoderOptions {
    pub boundary: ([]const u8)? = null,
    pub enableAdditionalHeaders: bool = false,
    pub seed: u64 = 0,
}
pub struct FormDataEncoder {
    pub boundary: []u8,
    pub contentType: []u8,
    pub contentLength: ([]u8)? = null,
    pub headers: EncoderHeaders,
    pub footer: []u8,
    pub options: EncoderOptions,
    pub form_entries: []FormEntry,
    pub static fn init(allocator: std.mem.Allocator, form: FormData, options: EncoderOptions) -> !FormDataEncoder {
        const boundary = if (options.boundary != null)
            try allocator.dupe(u8, options.boundary.?)
        else
            try createDefaultBoundary(allocator, options.seed);
        errdefer allocator.free(boundary);
        const content_type = try std.fmt.allocPrint(allocator, "multipart/form-data; boundary={s}", .{boundary});
        errdefer allocator.free(content_type);
        const footer = try std.fmt.allocPrint(allocator, "{s}{s}{s}{s}{s}", .{ DASHES, boundary, DASHES, CRLF, CRLF });
        errdefer allocator.free(footer);
        const src_entries = form.entries();
        const form_entries = try allocator.alloc(FormEntry, src_entries.len);
        errdefer allocator.free(form_entries);
        @memcpy(form_entries, src_entries);
        let encoder = FormDataEncoder {
            boundary: boundary,
            contentType: content_type,
            contentLength: null,
            headers: EncoderHeaders {
                content_type: content_type,
                content_length: null,
            },
            footer: footer,
            options: options,
            form_entries: form_entries,
        };
        const computed = try encoder.computeContentLength(allocator);
        if (computed != null) {
            const len_str = try std.fmt.allocPrint(allocator, "{d}", .{computed.?});
            encoder.contentLength = len_str;
            encoder.headers.content_length = len_str;
        }
        return encoder;
    }
    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.boundary);
        allocator.free(_.contentType);
        if (_.contentLength != null) {
            allocator.free(_.contentLength.?);
            _.contentLength = null;
        }
        allocator.free(_.footer);
        allocator.free(_.form_entries);
    }
    pub fn getFieldHeader(allocator: std.mem.Allocator, name: []const u8, value: FormValue, normalized_text_len: usize) -> ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        const escaped_name = try escapeName(allocator, name);
        defer allocator.free(escaped_name);
        try out.appendSlice(allocator, DASHES);
        try out.appendSlice(allocator, _.boundary);
        try out.appendSlice(allocator, CRLF);
        try out.appendSlice(allocator, "Content-Disposition: form-data; name=\"");
        try out.appendSlice(allocator, escaped_name);
        try out.append(allocator, '"');
        if (isFile(value)) {
            const escaped_filename = try escapeName(allocator, value.file.name);
            defer allocator.free(escaped_filename);
            try out.appendSlice(allocator, "; filename=\"");
            try out.appendSlice(allocator, escaped_filename);
            try out.append(allocator, '"');
            try out.appendSlice(allocator, CRLF);
            try out.appendSlice(allocator, "Content-Type: ");
            try out.appendSlice(allocator, value.file.effectiveType());
        }
        if (_.options.enableAdditionalHeaders) {
            const maybe_size: usize? = if (isFile(value)) value.file.byteSize() else normalized_text_len;
            if (maybe_size != null) {
                const size_str = try std.fmt.allocPrint(allocator, "{d}", .{maybe_size.?});
                defer allocator.free(size_str);
                try out.appendSlice(allocator, CRLF);
                try out.appendSlice(allocator, "Content-Length: ");
                try out.appendSlice(allocator, size_str);
            }
        }
        try out.appendSlice(allocator, CRLF);
        try out.appendSlice(allocator, CRLF);
        return try out.toOwnedSlice(allocator);
    }
    pub fn computeContentLength(allocator: std.mem.Allocator) -> !usize? {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.form_entries.len) {
            const entry = _.form_entries[i];
            if (isFile(entry.value)) {
                const file_size = entry.value.file.byteSize();
                if (file_size == null) { return null; }
                const header = try _.getFieldHeader(allocator, entry.name, entry.value, 0);
                defer allocator.free(header);
                total += header.len;
                total += file_size.?;
                total += CRLF.len;
            } else {
                const norm = try normalizeValue(allocator, entry.value.text);
                defer allocator.free(norm);
                const header = try _.getFieldHeader(allocator, entry.name, entry.value, norm.len);
                defer allocator.free(header);
                total += header.len;
                total += norm.len;
                total += CRLF.len;
            }
            i += 1;
        }
        return total + _.footer.len;
    }
    pub fn encodeAll(allocator: std.mem.Allocator) -> ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.form_entries.len) {
            const entry = _.form_entries[i];
            if (isFile(entry.value)) {
                const header = try _.getFieldHeader(allocator, entry.name, entry.value, 0);
                defer allocator.free(header);
                try out.appendSlice(allocator, header);
                try out.appendSlice(allocator, entry.value.file.data);
                try out.appendSlice(allocator, CRLF);
            } else {
                const norm = try normalizeValue(allocator, entry.value.text);
                defer allocator.free(norm);
                const header = try _.getFieldHeader(allocator, entry.name, entry.value, norm.len);
                defer allocator.free(header);
                try out.appendSlice(allocator, header);
                try out.appendSlice(allocator, norm);
                try out.appendSlice(allocator, CRLF);
            }
            i += 1;
        }
        try out.appendSlice(allocator, _.footer);
        return try out.toOwnedSlice(allocator);
    }
    pub fn values(allocator: std.mem.Allocator) -> ![][]u8 {
        let parts: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer freeChunks(allocator, parts.items);
        let i: usize = 0;
        while (i < _.form_entries.len) {
            const entry = _.form_entries[i];
            if (isFile(entry.value)) {
                const header = try _.getFieldHeader(allocator, entry.name, entry.value, 0);
                try parts.append(allocator, header);
                try parts.append(allocator, try allocator.dupe(u8, entry.value.file.data));
                try parts.append(allocator, try allocator.dupe(u8, CRLF));
            } else {
                const norm = try normalizeValue(allocator, entry.value.text);
                const header = try _.getFieldHeader(allocator, entry.name, entry.value, norm.len);
                try parts.append(allocator, header);
                try parts.append(allocator, norm);
                try parts.append(allocator, try allocator.dupe(u8, CRLF));
            }
            i += 1;
        }
        try parts.append(allocator, try allocator.dupe(u8, _.footer));
        return try parts.toOwnedSlice(allocator);
    }
    pub fn encode(allocator: std.mem.Allocator) -> ![][]u8 {
        const raw_parts = try _.values(allocator);
        defer freeChunks(allocator, raw_parts);
        let chunks: std.ArrayListUnmanaged([]u8) = .empty;
        errdefer freeChunks(allocator, chunks.items);
        let i: usize = 0;
        while (i < raw_parts.len) {
            let iter = chunk(raw_parts[i]);
            while (true) {
                const piece = iter.next();
                if (piece == null) { break; }
                try chunks.append(allocator, try allocator.dupe(u8, piece.?));
            }
            i += 1;
        }
        return try chunks.toOwnedSlice(allocator);
    }
}
pub fn freeChunks(allocator: std.mem.Allocator, chunks: [][]u8) {
    let i: usize = 0;
    while (i < chunks.len) {
        allocator.free(chunks[i]);
        i += 1;
    }
    allocator.free(chunks);
}
