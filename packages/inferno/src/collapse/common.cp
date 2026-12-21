// packages/inferno/src/collapse/common.cp
// Common collapse infrastructure: Occurrences map, LineReader, Rust symbol demangling fixups,
// and shared string/parsing utilities mirroring `inferno::collapse::common`.

const std = @import("std");
import { isSpace, isAlpha, isDigit, isHexDigit } from "cap:ascii";

pub const CAPACITY_HASHMAP: usize = 512;
pub const CAPACITY_READER: usize = 128 * 1024;
pub const DEFAULT_NSTACKS_PER_JOB: usize = 100;
pub const DEFAULT_NTHREADS: usize = 1;
pub const RUST_HASH_LENGTH: usize = 17;

pub err CollapseError {
    InvalidData,
    InvalidUtf8,
    IoError,
    OutOfMemory,
    UnsupportedFormat,
}

/// Borrowed-or-owned string slice (equivalent to Rust's `Cow<'s, str>`).
pub struct CowStr {
    pub slice: []const u8,
    pub owned: bool,

    pub static fn borrowed(s: []const u8): CowStr {
        return CowStr { slice: s, owned: false };
    }

    pub static fn fromOwned(s: []u8): CowStr {
        return CowStr { slice: s, owned: true };
    }

    pub fn deinit(alloc: std.mem.Allocator) {
        if (_.owned) {
            unsafe { alloc.free(_.slice); }
        }
    }
}

/// Zero-copy line reader over an in-memory byte slice, analogous to `io::BufRead`.
pub struct LineReader {
    pub data: []const u8,
    pub pos: usize,

    pub static fn init(data: []const u8): LineReader {
        return LineReader { data: data, pos: 0 };
    }

    /// Returns the next line including its trailing `\n` (if present), or `null` at EOF.
    pub fn readLineWithNewline(*_): ([]const u8)? {
        if (_.pos >= _.data.len) return null;
        const start = _.pos;
        let i = start;
        while (i < _.data.len) : (i += 1) {
            if (_.data[i] == '\n') {
                _.pos = i + 1;
                return _.data[start .. i + 1];
            }
        }
        _.pos = _.data.len;
        return _.data[start.._.data.len];
    }

    /// Returns the next line with trailing `\r\n` or `\n` stripped, or `null` at EOF.
    pub fn readLine(*_): ([]const u8)? {
        if (_.pos >= _.data.len) return null;
        const start = _.pos;
        let i = start;
        while (i < _.data.len) : (i += 1) {
            if (_.data[i] == '\n') {
                _.pos = i + 1;
                return stripLineEnding(_.data[start .. i + 1]);
            }
        }
        _.pos = _.data.len;
        return stripLineEnding(_.data[start.._.data.len]);
    }

    /// Peeks at the next line without advancing the cursor.
    pub fn peekLine(): ([]const u8)? {
        if (_.pos >= _.data.len) return null;
        const start = _.pos;
        let i = start;
        while (i < _.data.len) : (i += 1) {
            if (_.data[i] == '\n') {
                return stripLineEnding(_.data[start .. i + 1]);
            }
        }
        return stripLineEnding(_.data[start.._.data.len]);
    }

    /// Returns all remaining unread bytes.
    pub fn remaining(): []const u8 {
        if (_.pos >= _.data.len) return "";
        return _.data[_.pos.._.data.len];
    }

    pub fn isEof(): bool {
        return _.pos >= _.data.len;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Entry used when sorting and emitting folded stack occurrences.
pub struct OccurrenceEntry {
    pub key: []const u8,
    pub count: u64,
}

fn compareOccurrenceEntries(_ctx: void, a: OccurrenceEntry, b: OccurrenceEntry): bool {
    const order = std.mem.order(u8, a.key, b.key);
    if (order == .lt) return true;
    if (order == .gt) return false;
    return a.count < b.count;
}

/// Map of folded stack strings to sample counts, mirroring `inferno::collapse::common::Occurrences`.
pub struct Occurrences {
    pub alloc: std.mem.Allocator,
    pub map: std.StringHashMapUnmanaged(u64),
    pub nthreads: usize,

    pub static fn init(alloc: std.mem.Allocator, nthreads: usize): Occurrences {
        const threads: usize = if (nthreads == 0) 1 else nthreads;
        return Occurrences {
            alloc: alloc,
            map: .empty,
            nthreads: threads,
        };
    }

    pub fn deinit(*_) {
        let it = _.map.keyIterator();
        while (key_ptr := it.next()) {
            unsafe { _.alloc.free(key_ptr.*); }
        }
        _.map.deinit(_.alloc);
    }

    /// Inserts a key-count pair, returning the previous count if present.
    pub fn insert(*_, key: []const u8, count: u64): (u64?)! {
        if (val_ptr := _.map.getPtr(key)) {
            const old = val_ptr.*;
            val_ptr.* = count;
            return old;
        }
        const owned_key = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(owned_key); } }
        try _.map.put(_.alloc, owned_key, count);
        return null;
    }

    /// Inserts a key-count pair or adds `count` to an existing entry.
    pub fn insertOrAdd(*_, key: []const u8, count: u64)! {
        if (val_ptr := _.map.getPtr(key)) {
            val_ptr.* += count;
            return;
        }
        const owned_key = try unsafe { _.alloc.dupe(u8, key) };
        errdefer { unsafe { _.alloc.free(owned_key); } }
        try _.map.put(_.alloc, owned_key, count);
    }

    pub fn get(key: []const u8): u64? {
        return _.map.get(key);
    }

    pub fn len(): usize {
        return _.map.count();
    }

    pub fn isConcurrent(): bool {
        return _.nthreads > 1;
    }

    /// Writes all entries sorted lexicographically in `"<stack> <count>\n"` format and clears the map.
    pub fn writeAndClear(*_, out: *std.ArrayListUnmanaged(u8))! {
        let entries: std.ArrayListUnmanaged(OccurrenceEntry) = .empty;
        defer entries.deinit(_.alloc);
        try entries.ensureTotalCapacity(_.alloc, _.map.count());

        let it = _.map.iterator();
        while (entry := it.next()) {
            entries.appendAssumeCapacity(OccurrenceEntry {
                key: entry.key_ptr.*,
                count: entry.value_ptr.*,
            });
        }

        std.mem.sort(OccurrenceEntry, entries.items, {}, compareOccurrenceEntries);

        let num_buf: [32]u8 = undefined;
        for (entry of entries.items) {
            try out.appendSlice(_.alloc, entry.key);
            try out.append(_.alloc, ' ');
            const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{entry.count}) catch unreachable;
            try out.appendSlice(_.alloc, num_str);
            try out.append(_.alloc, '\n');
        }

        for (entry of entries.items) {
            unsafe { _.alloc.free(entry.key); }
        }
        _.map.clearRetainingCapacity();
    }
}

/// Strip trailing `\n` and optional preceding `\r`.
pub fn stripLineEnding(line: []const u8): []const u8 {
    let end = line.len;
    if (end > 0 && line[end - 1] == '\n') {
        end -= 1;
    }
    if (end > 0 && line[end - 1] == '\r') {
        end -= 1;
    }
    return line[0..end];
}

/// Trim leading and trailing ASCII whitespace.
pub fn trimAscii(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n\x0b\x0c");
}

/// Trim leading ASCII whitespace.
pub fn trimAsciiStart(s: []const u8): []const u8 {
    return std.mem.trimStart(u8, s, " \t\r\n\x0b\x0c");
}

/// Trim trailing ASCII whitespace.
pub fn trimAsciiEnd(s: []const u8): []const u8 {
    return std.mem.trimEnd(u8, s, " \t\r\n\x0b\x0c");
}

/// Check if a byte slice is empty or contains only ASCII whitespace.
pub fn isBlank(s: []const u8): bool {
    for (b of s) {
        if (!isSpace(b)) return false;
    }
    return true;
}

/// Strip `prefix` if present, otherwise return `null`.
pub fn stripPrefix(s: []const u8, prefix: []const u8): ([]const u8)? {
    if (std.mem.startsWith(u8, s, prefix)) {
        return s[prefix.len..];
    }
    return null;
}

/// Strip `suffix` if present, otherwise return `null`.
pub fn stripSuffix(s: []const u8, suffix: []const u8): ([]const u8)? {
    if (std.mem.endsWith(u8, s, suffix)) {
        return s[0 .. s.len - suffix.len];
    }
    return null;
}

/// Split `s` on the first occurrence of `sep`, returning left and right slices.
pub struct SplitPair {
    pub left: []const u8,
    pub right: []const u8,
}

pub fn splitOnce(s: []const u8, sep: []const u8): SplitPair? {
    const idx = std.mem.indexOf(u8, s, sep) ?? return null;
    return SplitPair {
        left: s[0..idx],
        right: s[idx + sep.len ..],
    };
}

/// Split `s` on the last occurrence of `sep`.
pub fn rsplitOnce(s: []const u8, sep: []const u8): SplitPair? {
    const idx = std.mem.lastIndexOf(u8, s, sep) ?? return null;
    return SplitPair {
        left: s[0..idx],
        right: s[idx + sep.len ..],
    };
}

/// Split `s` on the first occurrence of byte `ch`.
pub fn splitOnceByte(s: []const u8, ch: u8): SplitPair? {
    const idx = std.mem.indexOfScalar(u8, s, ch) ?? return null;
    return SplitPair {
        left: s[0..idx],
        right: s[idx + 1 ..],
    };
}

/// Split `s` on the last occurrence of byte `ch`.
pub fn rsplitOnceByte(s: []const u8, ch: u8): SplitPair? {
    const idx = std.mem.lastIndexOfScalar(u8, s, ch) ?? return null;
    return SplitPair {
        left: s[0..idx],
        right: s[idx + 1 ..],
    };
}

/// Parse an unsigned 64-bit decimal integer, returning `null` on failure.
pub fn parseU64(s: []const u8): u64? {
    return std.fmt.parseInt(u64, s, 10) catch null;
}

/// Parse a signed 64-bit decimal integer, returning `null` on failure.
pub fn parseI64(s: []const u8): i64? {
    return std.fmt.parseInt(i64, s, 10) catch null;
}

/// Parse an unsigned size integer, returning `null` on failure.
pub fn parseUsize(s: []const u8): usize? {
    return std.fmt.parseInt(usize, s, 10) catch null;
}

/// Parse an IEEE-754 `f64` floating-point number, returning `null` on failure.
pub fn parseF64(s: []const u8): f64? {
    return std.fmt.parseFloat(f64, s) catch null;
}

/// Check whether `s` is a 17-character Rust symbol hash (`h` followed by 16 ASCII hex digits).
pub fn isRustHash(s: []const u8): bool {
    if (s.len != RUST_HASH_LENGTH) return false;
    if (s[0] != 'h') return false;
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        if (!isHexDigit(s[i])) return false;
    }
    return true;
}

/// Check whether a byte is an ASCII alphanumeric character.
pub fn isAsciiAlphanumeric(b: u8): bool {
    return isAlpha(b) || isDigit(b);
}

/// Demangles partially demangled Rust symbols that were demangled incorrectly by profilers
/// like `sample` and `DTrace`.
///
/// Example:
/// `_$LT$grep_searcher..searcher..glue..ReadByLine$LT$$u27$s$C$$u20$M$GT$$GT$::run::h30ecedc997ad7e32`
/// becomes `<grep_searcher::searcher::glue::ReadByLine<'s, M>>::run`.
pub fn fixPartiallyDemangledRustSymbol(alloc: std.mem.Allocator, symbol: []const u8): CowStr! {
    if (symbol.len < RUST_HASH_LENGTH || !isRustHash(symbol[symbol.len - RUST_HASH_LENGTH ..])) {
        return CowStr.borrowed(symbol);
    }

    let rest = symbol[0 .. symbol.len - RUST_HASH_LENGTH];

    if (std.mem.endsWith(u8, rest, "::")) {
        rest = rest[0 .. rest.len - 2];
    }

    if (std.mem.startsWith(u8, rest, "_$")) {
        rest = rest[1..];
    }

    let demangled: std.ArrayListUnmanaged(u8) = .empty;
    errdefer demangled.deinit(alloc);

    while (rest.len > 0) {
        if (rest[0] == '.') {
            if (rest.len >= 2 && rest[1] == '.') {
                try demangled.appendSlice(alloc, "::");
                rest = rest[2..];
            } else {
                try demangled.append(alloc, '.');
                rest = rest[1..];
            }
        } else if (rest[0] == '$') {
            if (next := stripPrefix(rest, "$SP$")) {
                try demangled.append(alloc, '@');
                rest = next;
            } else if (next := stripPrefix(rest, "$BP$")) {
                try demangled.append(alloc, '*');
                rest = next;
            } else if (next := stripPrefix(rest, "$RF$")) {
                try demangled.append(alloc, '&');
                rest = next;
            } else if (next := stripPrefix(rest, "$LT$")) {
                try demangled.append(alloc, '<');
                rest = next;
            } else if (next := stripPrefix(rest, "$GT$")) {
                try demangled.append(alloc, '>');
                rest = next;
            } else if (next := stripPrefix(rest, "$LP$")) {
                try demangled.append(alloc, '(');
                rest = next;
            } else if (next := stripPrefix(rest, "$RP$")) {
                try demangled.append(alloc, ')');
                rest = next;
            } else if (next := stripPrefix(rest, "$C$")) {
                try demangled.append(alloc, ',');
                rest = next;
            } else if (next := stripPrefix(rest, "$u7e$")) {
                try demangled.append(alloc, '~');
                rest = next;
            } else if (next := stripPrefix(rest, "$u20$")) {
                try demangled.append(alloc, ' ');
                rest = next;
            } else if (next := stripPrefix(rest, "$u27$")) {
                try demangled.append(alloc, '\'');
                rest = next;
            } else if (next := stripPrefix(rest, "$u3d$")) {
                try demangled.append(alloc, '=');
                rest = next;
            } else if (next := stripPrefix(rest, "$u5b$")) {
                try demangled.append(alloc, '[');
                rest = next;
            } else if (next := stripPrefix(rest, "$u5d$")) {
                try demangled.append(alloc, ']');
                rest = next;
            } else if (next := stripPrefix(rest, "$u7b$")) {
                try demangled.append(alloc, '{');
                rest = next;
            } else if (next := stripPrefix(rest, "$u7d$")) {
                try demangled.append(alloc, '}');
                rest = next;
            } else if (next := stripPrefix(rest, "$u3b$")) {
                try demangled.append(alloc, ';');
                rest = next;
            } else if (next := stripPrefix(rest, "$u2b$")) {
                try demangled.append(alloc, '+');
                rest = next;
            } else if (next := stripPrefix(rest, "$u21$")) {
                try demangled.append(alloc, '!');
                rest = next;
            } else if (next := stripPrefix(rest, "$u22$")) {
                try demangled.append(alloc, '"');
                rest = next;
            } else {
                try demangled.appendSlice(alloc, rest);
                break;
            }
        } else {
            let idx: usize = 0;
            while (idx < rest.len) : (idx += 1) {
                if (rest[idx] == '$' || rest[idx] == '.') break;
            }
            try demangled.appendSlice(alloc, rest[0..idx]);
            rest = rest[idx..];
        }
    }

    const owned = try demangled.toOwnedSlice(alloc);
    return CowStr.fromOwned(owned);
}

/// Replace all occurrences of `needle` with `replacement` in `input`, appending to `out`.
pub fn appendReplaced(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    input: []const u8,
    needle: []const u8,
    replacement: []const u8,
)! {
    if (needle.len == 0) {
        try out.appendSlice(alloc, input);
        return;
    }
    let pos: usize = 0;
    while (pos < input.len) {
        if (found := std.mem.indexOfPos(u8, input, pos, needle)) {
            try out.appendSlice(alloc, input[pos..found]);
            try out.appendSlice(alloc, replacement);
            pos = found + needle.len;
        } else {
            try out.appendSlice(alloc, input[pos..]);
            break;
        }
    }
}

/// Replace all occurrences of `needle` with `replacement`, returning a newly allocated slice.
pub fn replaceAllOwned(
    alloc: std.mem.Allocator,
    input: []const u8,
    needle: []const u8,
    replacement: []const u8,
): ([]u8)! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try appendReplaced(alloc, &out, input, needle, replacement);
    return out.toOwnedSlice(alloc);
}

/// Read an entire file into memory up to `max_bytes`.
pub fn readFileBytes(alloc: std.mem.Allocator, path: []const u8, max_bytes: usize): ([]u8)! {
    let file = std.fs.cwd().openFile(path, .empty) catch return error.IoError;
    defer file.close();
    return file.readToEndAlloc(alloc, max_bytes) catch return error.IoError;
}

/// Write bytes to a file path, creating or truncating it.
pub fn writeFileBytes(path: []const u8, data: []const u8)! {
    let file = std.fs.cwd().createFile(path, .empty) catch return error.IoError;
    defer file.close();
    file.writeAll(data) catch return error.IoError;
}

/// Format a `u64` with comma thousands separators (e.g. `1234567` -> `"1,234,567"`).
pub fn formatWithCommas(buf: []u8, value: u64): []const u8 {
    let digits: [32]u8 = undefined;
    const raw = std.fmt.bufPrint(&digits, "{d}", .{value}) catch unreachable;
    if (raw.len <= 3) {
        std.mem.copyForwards(u8, buf[0..raw.len], raw);
        return buf[0..raw.len];
    }
    let out_len: usize = 0;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const rem = raw.len - i;
        if (i > 0 && rem % 3 == 0) {
            buf[out_len] = ',';
            out_len += 1;
        }
        buf[out_len] = raw[i];
        out_len += 1;
    }
    return buf[0..out_len];
}
