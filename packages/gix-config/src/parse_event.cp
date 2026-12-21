// packages/gix-config/src/parse_event.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/parse/mod.rs`, `src/parse/event.rs`,
// `src/parse/comment.rs`, `src/parse/error.rs`, and `src/parse/section/header.rs`.

const std = @import("std");
import { strEq } from "cap:ascii";
import { LookupError } from "./lookup.cp";
import {
    isValidHeaderSectionName,
    isValidSubsection,
    writeEscapedSubsection,
} from "./value.cp";

/// Maximum supported span offset / length (`u32::MAX`).
pub const MAX_SPAN_SIZE: usize = std.math.maxInt(u32);

/// A compact 32-bit range into a shared backing byte buffer.
pub struct Span {
    pub start: u32 = 0;
    pub len: u32 = 0;

    /// Return an empty zero-length span at offset 0.
    pub static fn empty(): Span {
        return Span { start: 0, len: 0 };
    }

    /// Construct a `Span` from `(start, len)` checking 32-bit bounds.
    pub static fn range(start: usize, len: usize): Span? {
        if (start > MAX_SPAN_SIZE || len > MAX_SPAN_SIZE) {
            return null;
        }
        if (start + len > MAX_SPAN_SIZE) {
            return null;
        }
        return Span {
            start: @as(u32, @intCast(start)),
            len: @as(u32, @intCast(len)),
        };
    }

    /// Append `bytes` to `backing` and return the resulting `Span`.
    pub static fn append(alloc: std.mem.Allocator, backing: *std.ArrayList(u8), bytes: []const u8): Span? {
        const start = backing.items.len;
        const span = Span.range(start, bytes.len) ?? return null;
        backing.appendSlice(alloc, bytes) catch return null;
        return span;
    }

    /// Resolve this span against `backing` without allocating.
    pub fn asSliceIn(backing: []const u8): []const u8 {
        const s = @as(usize, _.start);
        const l = @as(usize, _.len);
        if (l == 0) return "";
        return backing[s .. s + l];
    }

    /// Convert this span into an owned copy using `backing`.
    pub fn toOwnedIn(alloc: std.mem.Allocator, backing: []const u8): ([]u8)? {
        return unsafe { alloc.dupe(u8, _.asSliceIn(backing)) } catch null;
    }

    /// Copy the bytes referenced by this span from `source` into `target` and return the new `Span`.
    pub fn copyToBackingIn(
        alloc: std.mem.Allocator,
        source: []const u8,
        target: *std.ArrayList(u8),
    ): Span? {
        return Span.append(alloc, target, _.asSliceIn(source));
    }

    /// Shift this span forward by `offset` bytes, returning false on 32-bit overflow.
    pub fn rebase(*_, offset: usize): bool {
        const next_start = @as(usize, _.start) + offset;
        if (next_start > MAX_SPAN_SIZE) return false;
        _.start = @as(u32, @intCast(next_start));
        return true;
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn eql(other: Span): bool {
        return _.start == other.start && _.len == other.len;
    }
}

/// A raw span whose semantic value may have required decoding while parsing.
///
/// The raw bytes are retained for lossless serialization. `decoded` is present only when those
/// bytes had to be transformed for semantic access (such as an escaped quoted subsection name
/// or lowercased legacy `[section.SubSection]` name).
pub struct MaybeDecoded {
    pub raw: Span = Span.empty();
    pub decoded: ([]u8)? = null;

    pub static fn fromRaw(raw: Span): MaybeDecoded {
        return MaybeDecoded { raw: raw, decoded: null };
    }

    pub static fn fromDecoded(raw: Span, decoded: []u8): MaybeDecoded {
        return MaybeDecoded { raw: raw, decoded: decoded };
    }

    pub fn rawSpan(): Span {
        return _.raw;
    }

    pub fn rawValueIn(backing: []const u8): []const u8 {
        return _.raw.asSliceIn(backing);
    }

    pub fn valueIn(backing: []const u8): []const u8 {
        if (d := _.decoded) {
            return d;
        }
        return _.raw.asSliceIn(backing);
    }

    pub fn rebase(*_, offset: usize): bool {
        return _.raw.rebase(offset);
    }

    pub fn clone(alloc: std.mem.Allocator): MaybeDecoded? {
        if (d := _.decoded) {
            const dup = unsafe { alloc.dupe(u8, d) } catch return null;
            return MaybeDecoded { raw: _.raw, decoded: dup };
        }
        return MaybeDecoded { raw: _.raw, decoded: null };
    }

    pub fn copyToBackingIn(
        alloc: std.mem.Allocator,
        source: []const u8,
        target: *std.ArrayList(u8),
    ): MaybeDecoded? {
        const new_raw = _.raw.copyToBackingIn(alloc, source, target) ?? return null;
        if (d := _.decoded) {
            const dup = unsafe { alloc.dupe(u8, d) } catch return null;
            return MaybeDecoded { raw: new_raw, decoded: dup };
        }
        return MaybeDecoded { raw: new_raw, decoded: null };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (d := _.decoded) {
            unsafe { alloc.free(d); }
        }
        _.decoded = null;
    }
}

/// A parsed comment containing the comment marker (`;` or `#`) and comment text span.
pub struct Comment {
    pub tag: u8 = '#';
    pub text: Span = Span.empty();

    pub static fn init(tag: u8, text: Span): Comment {
        return Comment { tag: tag, text: text };
    }

    pub fn copyToBackingIn(
        alloc: std.mem.Allocator,
        source: []const u8,
        target: *std.ArrayList(u8),
    ): Comment? {
        const new_text = _.text.copyToBackingIn(alloc, source, target) ?? return null;
        return Comment { tag: _.tag, text: new_text };
    }

    pub fn writeToIn(alloc: std.mem.Allocator, backing: []const u8, out: *std.ArrayList(u8)): bool {
        out.append(alloc, _.tag) catch return false;
        out.appendSlice(alloc, _.text.asSliceIn(backing)) catch return false;
        return true;
    }
}

/// A parsed section header stored with spans into a backing buffer.
pub struct HeaderData {
    /// The section name span (e.g. `remote`).
    pub name: Span = Span.empty();
    /// Separator between section and subsection: either `.` (legacy) or whitespace (quoted).
    pub separator: Span? = null;
    /// Optional subsection name, retaining raw bytes and decoded/lowercased lookup form.
    pub subsection_name: MaybeDecoded? = null;

    /// Create a validated `HeaderData` by appending bytes to `backing`.
    pub static fn newIn(
        alloc: std.mem.Allocator,
        name: []const u8,
        subsection: ([]const u8)?,
        backing: *std.ArrayList(u8),
    ): HeaderDataResult {
        if (!isValidHeaderSectionName(name)) {
            return HeaderDataResult { err: LookupError.invalidSectionName() };
        }
        const name_span = Span.append(alloc, backing, name) ?? return HeaderDataResult {
            err: LookupError.spanOverflow(),
        };

        if (sub := subsection) {
            if (!isValidSubsection(sub)) {
                return HeaderDataResult { err: LookupError.invalidSubsectionName() };
            }
            let raw_buf = std.ArrayList(u8).empty;
            defer raw_buf.deinit(alloc);
            if (!writeEscapedSubsection(alloc, sub, &raw_buf)) {
                return HeaderDataResult { err: LookupError.outOfMemory() };
            }
            const raw_span = Span.append(alloc, backing, raw_buf.items) ?? return HeaderDataResult {
                err: LookupError.spanOverflow(),
            };
            const sep_span = Span.append(alloc, backing, " ") ?? return HeaderDataResult {
                err: LookupError.spanOverflow(),
            };
            let maybe_dec: MaybeDecoded = MaybeDecoded.fromRaw(raw_span);
            if (!strEq(raw_buf.items, sub)) {
                const sub_owned = unsafe { alloc.dupe(u8, sub) } catch {
                    return HeaderDataResult { err: LookupError.outOfMemory() };
                };
                maybe_dec = MaybeDecoded.fromDecoded(raw_span, sub_owned);
            }
            return HeaderDataResult {
                value: HeaderData {
                    name: name_span,
                    separator: sep_span,
                    subsection_name: maybe_dec,
                },
            };
        }

        return HeaderDataResult {
            value: HeaderData {
                name: name_span,
                separator: null,
                subsection_name: null,
            },
        };
    }

    /// Return true if this is a legacy header like `[section.subsection]`.
    pub fn isLegacy(backing: []const u8): bool {
        if (sep := _.separator) {
            return strEq(sep.asSliceIn(backing), ".");
        }
        return false;
    }

    /// Return the subsection name used for lookups (lowercased for legacy headers, decoded for quoted).
    pub fn subsectionName(backing: []const u8): ([]const u8)? {
        if (sub := _.subsection_name) {
            return sub.valueIn(backing);
        }
        return null;
    }

    /// Return the original subsection spelling (preserving case for legacy headers, decoded for quoted).
    pub fn subsectionNameOriginal(backing: []const u8): ([]const u8)? {
        if (sub := _.subsection_name) {
            if (_.isLegacy(backing)) {
                return sub.rawValueIn(backing);
            }
            return sub.valueIn(backing);
        }
        return null;
    }

    pub fn rebase(*_, offset: usize): bool {
        if (!_.name.rebase(offset)) return false;
        if (_.separator != null) {
            if (!_.separator.?.rebase(offset)) return false;
        }
        if (_.subsection_name != null) {
            if (!_.subsection_name.?.rebase(offset)) return false;
        }
        return true;
    }

    pub fn clone(alloc: std.mem.Allocator): HeaderData? {
        let sub_clone: MaybeDecoded? = null;
        if (sub := _.subsection_name) {
            sub_clone = sub.clone(alloc) ?? return null;
        }
        return HeaderData {
            name: _.name,
            separator: _.separator,
            subsection_name: sub_clone,
        };
    }

    pub fn copyToBackingIn(
        alloc: std.mem.Allocator,
        source: []const u8,
        target: *std.ArrayList(u8),
    ): HeaderData? {
        const new_name = _.name.copyToBackingIn(alloc, source, target) ?? return null;
        let new_sep: Span? = null;
        if (sep := _.separator) {
            new_sep = sep.copyToBackingIn(alloc, source, target) ?? return null;
        }
        let new_sub: MaybeDecoded? = null;
        if (sub := _.subsection_name) {
            new_sub = sub.copyToBackingIn(alloc, source, target) ?? return null;
        }
        return HeaderData {
            name: new_name,
            separator: new_sep,
            subsection_name: new_sub,
        };
    }

    pub fn writeToIn(alloc: std.mem.Allocator, backing: []const u8, out: *std.ArrayList(u8)): bool {
        out.append(alloc, '[') catch return false;
        out.appendSlice(alloc, _.name.asSliceIn(backing)) catch return false;
        if (sep := _.separator) {
            if (sub := _.subsection_name) {
                const sep_slice = sep.asSliceIn(backing);
                out.appendSlice(alloc, sep_slice) catch return false;
                if (strEq(sep_slice, ".")) {
                    out.appendSlice(alloc, sub.rawSpan().asSliceIn(backing)) catch return false;
                } else {
                    out.append(alloc, '"') catch return false;
                    out.appendSlice(alloc, sub.rawSpan().asSliceIn(backing)) catch return false;
                    out.append(alloc, '"') catch return false;
                }
            }
        }
        out.append(alloc, ']') catch return false;
        return true;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.subsection_name != null) {
            _.subsection_name.?.deinit(alloc);
            _.subsection_name = null;
        }
    }
}

pub struct HeaderDataResult {
    pub value: HeaderData = HeaderData {},
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Discriminant for syntactic `Event` / `EventRef` variants.
pub enum EventKind: u8 {
    Comment = 0,
    SectionHeader = 1,
    SectionValueName = 2,
    Value = 3,
    Newline = 4,
    ValueNotDone = 5,
    ValueDone = 6,
    Whitespace = 7,
    KeyValueSeparator = 8,
}

/// Syntactic event occurring in a parsed git-config file, backed by spans into a buffer.
pub struct ParseEvent {
    pub kind: EventKind = EventKind.KeyValueSeparator,
    pub span: Span = Span.empty(),
    pub comment: Comment = Comment {},
    pub header: HeaderData = HeaderData {},

    pub static fn makeComment(c: Comment): ParseEvent {
        return ParseEvent { kind: EventKind.Comment, comment: c };
    }

    pub static fn makeSectionHeader(h: HeaderData): ParseEvent {
        return ParseEvent { kind: EventKind.SectionHeader, header: h };
    }

    pub static fn makeSectionValueName(s: Span): ParseEvent {
        return ParseEvent { kind: EventKind.SectionValueName, span: s };
    }

    pub static fn makeValue(s: Span): ParseEvent {
        return ParseEvent { kind: EventKind.Value, span: s };
    }

    pub static fn makeNewline(s: Span): ParseEvent {
        return ParseEvent { kind: EventKind.Newline, span: s };
    }

    pub static fn makeValueNotDone(s: Span): ParseEvent {
        return ParseEvent { kind: EventKind.ValueNotDone, span: s };
    }

    pub static fn makeValueDone(s: Span): ParseEvent {
        return ParseEvent { kind: EventKind.ValueDone, span: s };
    }

    pub static fn makeWhitespace(s: Span): ParseEvent {
        return ParseEvent { kind: EventKind.Whitespace, span: s };
    }

    pub static fn makeKeyValueSeparator(): ParseEvent {
        return ParseEvent { kind: EventKind.KeyValueSeparator };
    }

    /// Shift all backing-buffer spans in this event forward by `offset` bytes.
    pub fn rebase(*_, offset: usize): bool {
        return switch (_.kind) {
            .Comment => _.comment.text.rebase(offset),
            .SectionHeader => _.header.rebase(offset),
            .SectionValueName, .Value, .Newline, .ValueNotDone, .ValueDone, .Whitespace => _.span.rebase(offset),
            .KeyValueSeparator => true,
        };
    }

    /// Deep-clone this event (cloning any decoded subsection buffer in `SectionHeader`).
    pub fn clone(alloc: std.mem.Allocator): ParseEvent? {
        if (_.kind == EventKind.SectionHeader) {
            const h = _.header.clone(alloc) ?? return null;
            return ParseEvent.makeSectionHeader(h);
        }
        return _;
    }

    /// Copy the event's bytes from `source` into `target` and return a re-spanned `ParseEvent`.
    pub fn copyToBackingIn(
        alloc: std.mem.Allocator,
        source: []const u8,
        target: *std.ArrayList(u8),
    ): ParseEvent? {
        return switch (_.kind) {
            .Comment => blk: {
                const c = _.comment.copyToBackingIn(alloc, source, target) ?? return null;
                break :blk ParseEvent.makeComment(c);
            },
            .SectionHeader => blk: {
                const h = _.header.copyToBackingIn(alloc, source, target) ?? return null;
                break :blk ParseEvent.makeSectionHeader(h);
            },
            .SectionValueName => blk: {
                const s = _.span.copyToBackingIn(alloc, source, target) ?? return null;
                break :blk ParseEvent.makeSectionValueName(s);
            },
            .Value => blk: {
                const s = _.span.copyToBackingIn(alloc, source, target) ?? return null;
                break :blk ParseEvent.makeValue(s);
            },
            .Newline => blk: {
                const s = _.span.copyToBackingIn(alloc, source, target) ?? return null;
                break :blk ParseEvent.makeNewline(s);
            },
            .ValueNotDone => blk: {
                const s = _.span.copyToBackingIn(alloc, source, target) ?? return null;
                break :blk ParseEvent.makeValueNotDone(s);
            },
            .ValueDone => blk: {
                const s = _.span.copyToBackingIn(alloc, source, target) ?? return null;
                break :blk ParseEvent.makeValueDone(s);
            },
            .Whitespace => blk: {
                const s = _.span.copyToBackingIn(alloc, source, target) ?? return null;
                break :blk ParseEvent.makeWhitespace(s);
            },
            .KeyValueSeparator => ParseEvent.makeKeyValueSeparator(),
        };
    }

    /// Resolve this event against `backing` into a borrowed `EventRef` without allocating.
    pub fn asRefIn(backing: []const u8): EventRef {
        return switch (_.kind) {
            .Comment => EventRef {
                kind: EventKind.Comment,
                comment_tag: _.comment.tag,
                bytes: _.comment.text.asSliceIn(backing),
            },
            .SectionHeader => blk: {
                let sep_ref: ([]const u8)? = null;
                if (sep := _.header.separator) {
                    sep_ref = sep.asSliceIn(backing);
                }
                break :blk EventRef {
                    kind: EventKind.SectionHeader,
                    bytes: _.header.name.asSliceIn(backing),
                    header_separator: sep_ref,
                    header_subsection: _.header.subsectionNameOriginal(backing),
                };
            },
            .SectionValueName => EventRef {
                kind: EventKind.SectionValueName,
                bytes: _.span.asSliceIn(backing),
            },
            .Value => EventRef {
                kind: EventKind.Value,
                bytes: _.span.asSliceIn(backing),
            },
            .Newline => EventRef {
                kind: EventKind.Newline,
                bytes: _.span.asSliceIn(backing),
            },
            .ValueNotDone => EventRef {
                kind: EventKind.ValueNotDone,
                bytes: _.span.asSliceIn(backing),
            },
            .ValueDone => EventRef {
                kind: EventKind.ValueDone,
                bytes: _.span.asSliceIn(backing),
            },
            .Whitespace => EventRef {
                kind: EventKind.Whitespace,
                bytes: _.span.asSliceIn(backing),
            },
            .KeyValueSeparator => EventRef {
                kind: EventKind.KeyValueSeparator,
                bytes: "=",
            },
        };
    }

    /// Return the event's principal byte payload resolved against `backing` (lossy for headers/comments/continuations).
    pub fn toBstrLossyIn(backing: []const u8): []const u8 {
        return switch (_.kind) {
            .ValueNotDone, .Whitespace, .Newline, .Value, .ValueDone, .SectionValueName => _.span.asSliceIn(backing),
            .KeyValueSeparator => "=",
            .SectionHeader => _.header.name.asSliceIn(backing),
            .Comment => _.comment.text.asSliceIn(backing),
        };
    }

    /// Serialize this event losslessly into `out`.
    pub fn writeToIn(alloc: std.mem.Allocator, backing: []const u8, out: *std.ArrayList(u8)): bool {
        switch (_.kind) {
            .ValueNotDone => {
                out.appendSlice(alloc, _.span.asSliceIn(backing)) catch return false;
                out.append(alloc, '\\') catch return false;
                return true;
            },
            .Whitespace, .Newline, .Value, .ValueDone, .SectionValueName => {
                out.appendSlice(alloc, _.span.asSliceIn(backing)) catch return false;
                return true;
            },
            .KeyValueSeparator => {
                out.append(alloc, '=') catch return false;
                return true;
            },
            .SectionHeader => {
                return _.header.writeToIn(alloc, backing, out);
            },
            .Comment => {
                return _.comment.writeToIn(alloc, backing, out);
            },
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.kind == EventKind.SectionHeader) {
            _.header.deinit(alloc);
        }
    }
}

/// A borrowed view of a syntactic event resolved against a backing buffer.
pub struct EventRef {
    pub kind: EventKind = EventKind.KeyValueSeparator,
    pub bytes: []const u8 = "",
    pub comment_tag: u8 = '#',
    pub header_separator: ([]const u8)? = null;
    pub header_subsection: ([]const u8)? = null;

    /// Turn ourselves into the principal byte payload (lossy).
    pub fn toBstrLossy(): []const u8 {
        if (_.kind == EventKind.KeyValueSeparator) return "=";
        return _.bytes;
    }

    /// Stream ourselves into `out`, reproducing this event.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): bool {
        switch (_.kind) {
            .ValueNotDone => {
                out.appendSlice(alloc, _.bytes) catch return false;
                out.append(alloc, '\\') catch return false;
                return true;
            },
            .Whitespace, .Newline, .Value, .ValueDone, .SectionValueName => {
                out.appendSlice(alloc, _.bytes) catch return false;
                return true;
            },
            .KeyValueSeparator => {
                out.append(alloc, '=') catch return false;
                return true;
            },
            .SectionHeader => {
                out.append(alloc, '[') catch return false;
                out.appendSlice(alloc, _.bytes) catch return false;
                if (sep := _.header_separator) {
                    if (sub := _.header_subsection) {
                        out.appendSlice(alloc, sep) catch return false;
                        if (strEq(sep, ".")) {
                            out.appendSlice(alloc, sub) catch return false;
                        } else {
                            out.append(alloc, '"') catch return false;
                            if (!writeEscapedSubsection(alloc, sub, out)) return false;
                            out.append(alloc, '"') catch return false;
                        }
                    }
                }
                out.append(alloc, ']') catch return false;
                return true;
            },
            .Comment => {
                out.append(alloc, _.comment_tag) catch return false;
                out.appendSlice(alloc, _.bytes) catch return false;
                return true;
            },
        }
    }

    /// Convert this `EventRef` into an owned serialized byte string.
    pub fn toOwnedString(alloc: std.mem.Allocator): ([]u8)? {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        if (!_.writeTo(alloc, &buf)) return null;
        return buf.toOwnedSlice(alloc) catch null;
    }

    pub fn eql(other: EventRef): bool {
        if (_.kind != other.kind) return false;
        if (!strEq(_.bytes, other.bytes)) return false;
        if (_.kind == EventKind.Comment) {
            return _.comment_tag == other.comment_tag;
        }
        if (_.kind == EventKind.SectionHeader) {
            const sep_eq = if (a := _.header_separator) (if (b := other.header_separator) strEq(a, b) else false) else (other.header_separator == null);
            if (!sep_eq) return false;
            const sub_eq = if (a := _.header_subsection) (if (b := other.header_subsection) strEq(a, b) else false) else (other.header_subsection == null);
            return sub_eq;
        }
        return true;
    }
}

/// Filter callback signature for filtering parsed events.
pub type EventFilterFn = *const fn (EventRef) bool;

/// A parsed section containing its header and body events.
pub struct ParsedSectionData {
    pub header: HeaderData = HeaderData {},
    pub events: std.ArrayList(ParseEvent) = std.ArrayList(ParseEvent).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.header.deinit(alloc);
        for (i of 0.._.events.items.len) {
            _.events.items[i].deinit(alloc);
        }
        _.events.deinit(alloc);
    }
}

/// Parser node where a syntax error occurred.
pub enum ParseNode: u8 {
    SectionHeader = 0,
    Name = 1,
    Value = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .SectionHeader => "section header",
            .Name => "name",
            .Value => "value",
        };
    }
}

/// Classification of `ParseError`.
pub enum ParseErrorKind: u8 {
    None = 0,
    Parse = 1,
    InputTooLarge = 2,
    OutOfMemory = 3,
}

/// A parser error reporting the one-indexed line number, parser node, and remaining unparsed bytes.
pub struct ParseError {
    pub kind: ParseErrorKind = ParseErrorKind.None,
    /// Zero-based newline count (use `lineNumber()` for 1-indexed line number).
    pub raw_line: usize = 0,
    pub last_attempted_parser: ParseNode = ParseNode.SectionHeader,
    pub remaining: ([]u8)? = null,
    pub actual_size: usize = 0,

    pub static fn none(): ParseError {
        return ParseError { kind: ParseErrorKind.None };
    }

    pub static fn parse(
        alloc: std.mem.Allocator,
        zero_based_line: usize,
        node: ParseNode,
        remaining_slice: []const u8,
    ): ParseError {
        const owned = unsafe { alloc.dupe(u8, remaining_slice) } catch null;
        return ParseError {
            kind: ParseErrorKind.Parse,
            raw_line: zero_based_line,
            last_attempted_parser: node,
            remaining: owned,
        };
    }

    pub static fn inputTooLarge(actual: usize): ParseError {
        return ParseError {
            kind: ParseErrorKind.InputTooLarge,
            actual_size: actual,
        };
    }

    pub static fn outOfMemory(): ParseError {
        return ParseError { kind: ParseErrorKind.OutOfMemory };
    }

    pub fn isOk(): bool {
        return _.kind == ParseErrorKind.None;
    }

    pub fn isErr(): bool {
        return _.kind != ParseErrorKind.None;
    }

    /// Return the 1-indexed line number where the error occurred.
    pub fn lineNumber(): usize {
        if (_.kind == ParseErrorKind.Parse) {
            return _.raw_line + 1;
        }
        return 1;
    }

    /// Return the remaining unparsed bytes at the point of failure.
    pub fn remainingData(): []const u8 {
        if (r := _.remaining) return r;
        return "";
    }

    /// Format a human-readable error message matching upstream `gix-config` Display output.
    pub fn formatMessage(alloc: std.mem.Allocator): ([]u8)? {
        if (_.kind == ParseErrorKind.InputTooLarge) {
            return std.fmt.allocPrint(
                alloc,
                "Configuration input is {d} bytes large, but at most {d} bytes are supported",
                .{ _.actual_size, MAX_SPAN_SIZE },
            ) catch null;
        }
        if (_.kind == ParseErrorKind.OutOfMemory) {
            return unsafe { alloc.dupe(u8, "Out of memory while parsing git-config") } catch null;
        }
        if (_.kind == ParseErrorKind.None) {
            return unsafe { alloc.dupe(u8, "") } catch null;
        }
        const rem = _.remainingData();
        if (rem.len > 10) {
            return std.fmt.allocPrint(
                alloc,
                "Got an unexpected token on line {d} while trying to parse a {s}: '{s}' ... ({d} characters omitted)",
                .{ _.lineNumber(), _.last_attempted_parser.asStr(), rem[0..10], rem.len - 10 },
            ) catch null;
        }
        return std.fmt.allocPrint(
            alloc,
            "Got an unexpected token on line {d} while trying to parse a {s}: '{s}'",
            .{ _.lineNumber(), _.last_attempted_parser.asStr(), rem },
        ) catch null;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (r := _.remaining) {
            unsafe { alloc.free(r); }
        }
        _.remaining = null;
    }
}
