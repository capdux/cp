// Git commit message parsing: title, body, summary, and RFC822 trailers (crates.io/gix-object@0.67.0)
const std = @import("std");
import { ObjList } from "./list.cp";

/// A single Git commit trailer (`Token: Value`), e.g. `Signed-off-by: Alice <a@b.c>`
/// (mirrors `gix_object::commit::message::body::TrailerRef`).
pub struct TrailerRef {
    pub token: []const u8,
    pub value: []const u8,

    pub static fn new(token: []const u8, value: []const u8): TrailerRef {
        return TrailerRef{ token: token, value: value };
    }

    pub fn eql(other: TrailerRef): bool {
        return std.mem.eql(u8, _.token, other.token) && std.mem.eql(u8, _.value, other.value);
    }

    /// Case-insensitive comparison of the trailer token name (e.g. `signed-off-by`).
    pub fn tokenMatchesIgnoreCase(expected: []const u8): bool {
        if (_.token.len != expected.len) return false;
        let i: usize = 0;
        while (i < _.token.len) {
            if (toAsciiLower(_.token[i]) != toAsciiLower(expected[i])) return false;
            i += 1;
        }
        return true;
    }
}

fn toAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isTrailerTokenChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-';
}

fn isWhitespaceByte(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r';
}

fn trimRightCr(line: []const u8): []const u8 {
    if (line.len > 0 && line[line.len - 1] == '\r') {
        return line[0 .. line.len - 1];
    }
    return line;
}

fn trimSpaces(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isWhitespaceByte(s[start])) start += 1;
    let end: usize = s.len;
    while (end > start && isWhitespaceByte(s[end - 1])) end -= 1;
    return s[start..end];
}

/// Check if a line has the syntactic form `<token>: <value>` (valid Git trailer line).
pub fn parseTrailerLine(line: []const u8): TrailerRef? {
    const clean = trimRightCr(line);
    const colon = std.mem.indexOfScalar(u8, clean, ':') ?? return null;
    if (colon == 0) return null;
    const token = clean[0..colon];
    let i: usize = 0;
    while (i < token.len) {
        if (!isTrailerTokenChar(token[i])) return null;
        i += 1;
    }
    const rest = clean[colon + 1 .. clean.len];
    if (rest.len == 0 || !isWhitespaceByte(rest[0])) return null;
    return TrailerRef.new(token, trimSpaces(rest));
}

/// Iterator over Git trailers in the trailing paragraph of a commit message body
/// (mirrors `gix_object::commit::message::body::Trailers`).
pub struct TrailerIter {
    pub block: []const u8,
    pub pos: usize,

    pub static fn fromTrailerBlock(block: []const u8): TrailerIter {
        return TrailerIter{ block: block, pos: 0 };
    }

    pub fn next(*_): TrailerRef? {
        while (_.pos < _.block.len) {
            const start = _.pos;
            const nl = std.mem.indexOfScalarPos(u8, _.block, start, '\n') ?? _.block.len;
            const first_line = trimRightCr(_.block[start..nl]);
            _.pos = if (nl < _.block.len) nl + 1 else _.block.len;

            if (first_line.len == 0) continue;

            // Check if this line is a valid trailer
            const colon = std.mem.indexOfScalar(u8, first_line, ':') ?? continue;
            if (colon == 0) continue;
            const token = first_line[0..colon];
            let valid = true;
            let k: usize = 0;
            while (k < token.len) {
                if (!isTrailerTokenChar(token[k])) {
                    valid = false;
                    break;
                }
                k += 1;
            }
            if (!valid) continue;

            // Advance through any RFC822 folded continuation lines starting with space/tab
            let val_end = nl;
            while (_.pos < _.block.len) {
                const c = _.block[_.pos];
                if (c == ' ' || c == '\t') {
                    const next_nl = std.mem.indexOfScalarPos(u8, _.block, _.pos, '\n') ?? _.block.len;
                    val_end = next_nl;
                    _.pos = if (next_nl < _.block.len) next_nl + 1 else _.block.len;
                } else {
                    break;
                }
            }

            const raw_val = _.block[start + colon + 1 .. val_end];
            return TrailerRef.new(token, trimSpaces(raw_val));
        }
        return null;
    }
}

/// Locate the start byte offset of the trailer paragraph in `body`, or `null` if none exists.
pub fn findTrailerBlockStart(body: []const u8): usize? {
    // Strip trailing blank lines
    let end = body.len;
    while (end > 0 && (body[end - 1] == '\n' || body[end - 1] == '\r' || body[end - 1] == ' ' || body[end - 1] == '\t')) {
        end -= 1;
    }
    if (end == 0) return null;

    // Find the start of the last paragraph (after last blank line "\n\n")
    let para_start: usize = 0;
    let scan: usize = end;
    while (scan > 1) {
        scan -= 1;
        if (body[scan] == '\n' && body[scan - 1] == '\n') {
            para_start = scan + 1;
            break;
        }
    }

    const para = body[para_start..end];
    // Verify that the paragraph contains at least one valid trailer and only trailer/continuation lines
    let has_trailer = false;
    let p: usize = 0;
    while (p < para.len) {
        const nl = std.mem.indexOfScalarPos(u8, para, p, '\n') ?? para.len;
        const line = trimRightCr(para[p..nl]);
        p = if (nl < para.len) nl + 1 else para.len;
        if (line.len == 0) continue;
        if (has_trailer && (line[0] == ' ' || line[0] == '\t')) {
            continue;
        }
        if (parseTrailerLine(line) != null) {
            has_trailer = true;
        } else {
            return null;
        }
    }
    if (has_trailer) return para_start;
    return null;
}

/// Borrowed view of the body portion of a Git commit message (mirrors `gix_object::commit::message::BodyRef`).
pub struct BodyRef {
    pub raw: []const u8,

    pub static fn fromBytes(raw: []const u8): BodyRef {
        return BodyRef{ raw: raw };
    }

    pub fn asBytes(): []const u8 {
        return _.raw;
    }

    /// Return the body text excluding the trailing trailer block (and separating blank lines).
    pub fn withoutTrailer(): []const u8 {
        if (tstart := findTrailerBlockStart(_.raw)) {
            let end = tstart;
            while (end > 0 && (_.raw[end - 1] == '\n' || _.raw[end - 1] == '\r')) {
                end -= 1;
            }
            return _.raw[0..end];
        }
        return _.raw;
    }

    /// Return an iterator over trailers in the final paragraph of this body.
    pub fn trailers(): TrailerIter {
        if (tstart := findTrailerBlockStart(_.raw)) {
            return TrailerIter.fromTrailerBlock(_.raw[tstart.._.raw.len]);
        }
        return TrailerIter.fromTrailerBlock("");
    }
}

/// Parsed title + optional body of a Git commit message (mirrors `gix_object::commit::MessageRef`).
pub struct CommitMessageRef {
    pub title: []const u8,
    pub body: ([]const u8)?,

    /// Split a raw commit message into `(title, body)` following Git's subject/body convention:
    /// the title is all text up to the first blank line (`\n\n`), and the body is everything after.
    pub static fn fromBytes(raw: []const u8): CommitMessageRef {
        // Trim leading newlines
        let start: usize = 0;
        while (start < raw.len && (raw[start] == '\n' || raw[start] == '\r')) {
            start += 1;
        }
        const trimmed = raw[start..raw.len];
        // Find first blank line (\n\n or \r\n\r\n)
        let i: usize = 0;
        while (i < trimmed.len) {
            if (trimmed[i] == '\n') {
                if (i + 1 < trimmed.len && trimmed[i + 1] == '\n') {
                    const title = trimRightCr(trimmed[0..i]);
                    let bstart = i + 2;
                    while (bstart < trimmed.len && (trimmed[bstart] == '\n' || trimmed[bstart] == '\r')) {
                        bstart += 1;
                    }
                    const b: ([]const u8)? = if (bstart < trimmed.len) trimmed[bstart..trimmed.len] else null;
                    return CommitMessageRef{ title: title, body: b };
                }
                if (i + 2 < trimmed.len && trimmed[i + 1] == '\r' && trimmed[i + 2] == '\n') {
                    const title = trimRightCr(trimmed[0..i]);
                    let bstart = i + 3;
                    while (bstart < trimmed.len && (trimmed[bstart] == '\n' || trimmed[bstart] == '\r')) {
                        bstart += 1;
                    }
                    const b: ([]const u8)? = if (bstart < trimmed.len) trimmed[bstart..trimmed.len] else null;
                    return CommitMessageRef{ title: title, body: b };
                }
            }
            i += 1;
        }
        // Single-paragraph message (no blank line)
        let end = trimmed.len;
        while (end > 0 && (trimmed[end - 1] == '\n' || trimmed[end - 1] == '\r')) {
            end -= 1;
        }
        return CommitMessageRef{ title: trimmed[0..end], body: null };
    }

    /// Return a `BodyRef` if a body is present.
    pub fn bodyRef(): BodyRef? {
        if (b := _.body) return BodyRef.fromBytes(b);
        return null;
    }

    /// Iterate over trailers in the body (if any).
    pub fn trailers(): TrailerIter {
        if (b := _.body) {
            return BodyRef.fromBytes(b).trailers();
        }
        return TrailerIter.fromTrailerBlock("");
    }

    /// Produce a single-line summary by collapsing newlines in `title` into spaces.
    pub fn summary(out: *ObjList<u8>) {
        out.clear();
        let i: usize = 0;
        while (i < _.title.len) {
            const c = _.title[i];
            if (c == '\r') {
                i += 1;
                continue;
            }
            if (c == '\n') {
                out.push(' ');
            } else {
                out.push(c);
            }
            i += 1;
        }
    }
}
