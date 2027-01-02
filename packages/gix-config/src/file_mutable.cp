// packages/gix-config/src/file_mutable.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/file/mutable/{mod,section,value,multi_value}.rs`.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { isSpace, eqIgnoreCase } from "cap:ascii";
import { Trust } from "gix-sec";
import { LookupError, Metadata, SectionId, Index, Size, OwnedList } from "./lookup.cp";
import { normalize, escapeValue, isValidValueName, ValueName } from "./value.cp";
import { Span, Comment, HeaderData, EventKind, ParseEvent } from "./parse_event.cp";
import {
    EventRange,
    ImplicitValueResult,
    KeyValuePair,
    BodyData,
    HeaderRef,
    BodyRef,
    FileSectionData,
    SectionRef,
    SectionLookup,
    setSectionHeader,
} from "./file_section.cp";

/// Detected whitespace formatting style around keys and `=` separators inside a section.
pub struct Whitespace {
    pub pre_key: ([]u8)? = null,
    pub pre_sep: ([]u8)? = null,
    pub post_sep: ([]u8)? = null,

    pub static fn defaultWs(alloc: std.mem.Allocator): Whitespace? {
        const pk = unsafe { alloc.dupe(u8, "\t") } catch return null;
        errdefer { unsafe { alloc.free(pk); } }
        const ps = unsafe { alloc.dupe(u8, " ") } catch return null;
        errdefer { unsafe { alloc.free(ps); } }
        const post = unsafe { alloc.dupe(u8, " ") } catch return null;
        return Whitespace {
            pre_key: pk,
            pre_sep: ps,
            post_sep: post,
        };
    }

    /// Infer whitespace style from the first key/value pair in `body`, falling back to defaults.
    pub static fn fromBody(alloc: std.mem.Allocator, body: *const BodyData, backing: []const u8): Whitespace? {
        const events = body.events.items;
        let key_pos_opt: usize? = null;
        let i: usize = 0;
        while (i < events.len) : (i += 1) {
            if (events[i].kind == EventKind.SectionValueName) {
                key_pos_opt = i;
                break;
            }
        }
        const key_pos = key_pos_opt ?? return Whitespace.defaultWs(alloc);

        let pre_key: ([]u8)? = null;
        if (key_pos > 0 && events[key_pos - 1].kind == EventKind.Whitespace) {
            pre_key = unsafe { alloc.dupe(u8, events[key_pos - 1].span.asSliceIn(backing)) } catch return null;
        }
        errdefer if (pk := pre_key) unsafe { alloc.free(pk); }

        let pre_sep: ([]u8)? = null;
        let post_sep: ([]u8)? = null;
        let j: usize = key_pos + 1;
        while (j < events.len) : (j += 1) {
            if (events[j].kind == EventKind.KeyValueSeparator) {
                if (j > key_pos && events[j - 1].kind == EventKind.Whitespace) {
                    pre_sep = unsafe { alloc.dupe(u8, events[j - 1].span.asSliceIn(backing)) } catch return null;
                }
                if (j + 1 < events.len && events[j + 1].kind == EventKind.Whitespace) {
                    post_sep = unsafe { alloc.dupe(u8, events[j + 1].span.asSliceIn(backing)) } catch {
                        if (ps := pre_sep) unsafe { alloc.free(ps); }
                        return null;
                    };
                }
                break;
            }
        }

        return Whitespace {
            pre_key: pre_key,
            pre_sep: pre_sep,
            post_sep: post_sep,
        };
    }

    /// Build `[pre_sep?, KeyValueSeparator, post_sep?]` events by appending spans to `backing`.
    pub fn keyValueSeparators(
        alloc: std.mem.Allocator,
        backing: *OwnedBytes,
    ): ManagedVec<ParseEvent>? {
        let out = ManagedVec<ParseEvent>.init(alloc);

        if (ws := _.pre_sep) {
            const s = Span.append(alloc, backing, ws) ?? return null;
            out.push(ParseEvent.makeWhitespace(s)) catch return null;
        }
        out.push(ParseEvent.makeKeyValueSeparator()) catch return null;
        if (ws := _.post_sep) {
            const s = Span.append(alloc, backing, ws) ?? return null;
            out.push(ParseEvent.makeWhitespace(s)) catch return null;
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (pk := _.pre_key) unsafe { alloc.free(pk); }
        if (ps := _.pre_sep) unsafe { alloc.free(ps); }
        if (post := _.post_sep) unsafe { alloc.free(post); }
        _.pre_key = null;
        _.pre_sep = null;
        _.post_sep = null;
    }
}

/// Borrowed reference to a `File`'s lookup tree and section order for keeping renames in sync.
pub struct LookupMut {
    pub tree: *ManagedVec<SectionLookup>,
    pub order: []const SectionId,
}

/// Result wrapper for operations returning an optional previous value (`Option<BString>`).
pub struct OptionalBytesResult {
    pub value: ([]u8)? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.value) unsafe { alloc.free(v); }
        _.value = null;
    }
}

/// Result wrapper for operations returning an owned byte slice (`BString`).
pub struct BytesResult {
    pub value: []u8 = "",
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.value = "";
    }
}

/// Result wrapper for operations returning a list of owned byte slices (`Vec<BString>`).
pub struct BytesListResult {
    pub values: OwnedList<[]u8> = OwnedList<[]u8>.init(std.heap.page_allocator),
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.values.items.len) {
            unsafe { alloc.free(_.values.items[i]); }
        }
        _.values.deinit(alloc);
    }
}

/// A mutable handle to a configuration section inside a `File` or owned `Section`.
pub struct SectionMut {
    pub alloc: std.mem.Allocator,
    pub section: *FileSectionData,
    pub backing: *OwnedBytes,
    pub lookup: LookupMut? = null,
    pub implicit_newline: bool = true,
    pub whitespace: Whitespace = Whitespace {},
    pub newline: []const u8 = "\n",

    pub static fn new(
        alloc: std.mem.Allocator,
        section: *FileSectionData,
        backing: *OwnedBytes,
        lookup: LookupMut?,
        newline: []const u8,
    ): SectionMut? {
        const ws = Whitespace.fromBody(alloc, &section.body, backing.items) ?? return null;
        return SectionMut {
            alloc: alloc,
            section: section,
            backing: backing,
            lookup: lookup,
            implicit_newline: true,
            whitespace: ws,
            newline: newline,
        };
    }

    pub fn deinit(*_) {
        _.whitespace.deinit(_.alloc);
    }

    /// Rename this section to `name` and optional `subsection_name`.
    pub fn rename(*_, name: []const u8, subsection_name: ([]const u8)?): LookupError {
        const hdr_res = HeaderData.newIn(_.alloc, name, subsection_name, _.backing);
        if (!hdr_res.isOk()) return hdr_res.err;
        if (lkp := _.lookup) {
            if (!setSectionHeader(_.alloc, _.section, _.backing.items, lkp.tree, lkp.order, hdr_res.value)) {
                return LookupError.outOfMemory();
            }
        } else {
            _.section.header.deinit(_.alloc);
            _.section.header = hdr_res.value;
        }
        return LookupError.none();
    }

    /// Add an entry to the end of this section. If `val` is `null`, writes an implicit boolean key without `=`.
    pub fn push(*_, value_name: []const u8, val: ([]const u8)?): LookupError {
        if (!isValidValueName(value_name)) return LookupError.invalidValueName();
        return _.pushWithCommentInner(value_name, val, null);
    }

    /// Add an entry with a trailing `# comment` (or next-line comment for implicit boolean values).
    pub fn pushWithComment(*_, value_name: []const u8, val: ([]const u8)?, comment: []const u8): LookupError {
        if (!isValidValueName(value_name)) return LookupError.invalidValueName();
        return _.pushWithCommentInner(value_name, val, comment);
    }

    fn pushWithCommentInner(
        *_,
        value_name: []const u8,
        val: ([]const u8)?,
        comment: ([]const u8)?,
    ): LookupError {
        let events = ManagedVec<ParseEvent>.init(_.alloc);

        if (ws := _.whitespace.pre_key) {
            const s = Span.append(_.alloc, _.backing, ws) ?? return LookupError.spanOverflow();
            events.push(ParseEvent.makeWhitespace(s)) catch return LookupError.outOfMemory();
        }

        const key_span = Span.append(_.alloc, _.backing, value_name) ?? return LookupError.spanOverflow();
        events.push(ParseEvent.makeSectionValueName(key_span)) catch return LookupError.outOfMemory();

        if (v := val) {
            let seps = _.whitespace.keyValueSeparators(_.alloc, _.backing) ?? return LookupError.outOfMemory();
            events.appendSlice(seps.items) catch return LookupError.outOfMemory();

            const escaped = escapeValue(_.alloc, v) ?? return LookupError.outOfMemory();
            defer { unsafe { _.alloc.free(escaped); } }
            const v_span = Span.append(_.alloc, _.backing, escaped) ?? return LookupError.spanOverflow();
            events.push(ParseEvent.makeValue(v_span)) catch return LookupError.outOfMemory();
        } else {
            const empty_span = Span.append(_.alloc, _.backing, "") ?? return LookupError.spanOverflow();
            events.push(ParseEvent.makeValue(empty_span)) catch return LookupError.outOfMemory();
        }

        if (cm := comment) {
            if (val == null) {
                const nl_span = Span.append(_.alloc, _.backing, _.newline) ?? return LookupError.spanOverflow();
                events.push(ParseEvent.makeNewline(nl_span)) catch return LookupError.outOfMemory();
            }
            const sp_span = Span.append(_.alloc, _.backing, " ") ?? return LookupError.spanOverflow();
            events.push(ParseEvent.makeWhitespace(sp_span)) catch return LookupError.outOfMemory();

            let c_buf = OwnedBytes.init(_.alloc);
            if (cm.len > 0 && !isSpace(cm[0])) {
                c_buf.appendByte(' ') catch return LookupError.outOfMemory();
            }
            for (i of 0..cm.len) {
                const ch: u8 = if (cm[i] == '\n') ' ' else cm[i];
                c_buf.appendByte(ch) catch return LookupError.outOfMemory();
            }
            const c_span = Span.append(_.alloc, _.backing, c_buf.items) ?? return LookupError.spanOverflow();
            events.push(ParseEvent.makeComment(Comment.init('#', c_span))) catch return LookupError.outOfMemory();
        }

        if (_.implicit_newline) {
            const nl_span = Span.append(_.alloc, _.backing, _.newline) ?? return LookupError.spanOverflow();
            events.push(ParseEvent.makeNewline(nl_span)) catch return LookupError.outOfMemory();
        }

        _.section.body.events.appendSlice(events.items) catch return LookupError.outOfMemory();
        return LookupError.none();
    }

    /// Remove and return the last key/value pair in this section (including preceding whitespace).
    pub fn pop(*_): KeyValuePair? {
        let chunks = ManagedVec<[]u8>.init(_.alloc);
        defer {
            for (k of 0..chunks.items.len) unsafe { _.alloc.free(chunks.items[k]); }
            chunks.deinit();
        }

        while (_.section.body.events.items.len > 0) {
            const last_idx = _.section.body.events.items.len - 1;
            const ev = _.section.body.events.items[last_idx];
            _.section.body.events.truncate(last_idx);

            switch (ev.kind) {
                .SectionValueName => {
                    // Pop leading whitespace if present
                    if (_.section.body.events.items.len > 0 && _.section.body.events.items[_.section.body.events.items.len - 1].kind == EventKind.Whitespace) {
                        _.section.body.events.truncate(_.section.body.events.items.len - 1);
                    }
                    const key_owned = unsafe { _.alloc.dupe(u8, ev.span.asSliceIn(_.backing.items)) } catch return null;
                    if (chunks.items.len == 1) {
                        const norm_opt = normalize(_.alloc, chunks.items[0]);
                        if (norm_opt == null) {
                            unsafe { _.alloc.free(key_owned); }
                            return null;
                        }
                        return KeyValuePair { key: key_owned, value: norm_opt.? };
                    }
                    let combined = OwnedBytes.init(_.alloc);
                    let idx = chunks.items.len;
                    while (idx > 0) {
                        idx -= 1;
                        combined.appendSlice(chunks.items[idx]) catch {
                            unsafe { _.alloc.free(key_owned); }
                            return null;
                        };
                    }
                    const norm_opt = normalize(_.alloc, combined.items);
                    if (norm_opt == null) {
                        unsafe { _.alloc.free(key_owned); }
                        return null;
                    }
                    return KeyValuePair { key: key_owned, value: norm_opt.? };
                },
                .Value, .ValueNotDone, .ValueDone => {
                    const dup = unsafe { _.alloc.dupe(u8, ev.span.asSliceIn(_.backing.items)) } catch return null;
                    chunks.push(dup) catch {
                        unsafe { _.alloc.free(dup); }
                        return null;
                    };
                },
                else => {},
            }
        }
        return null;
    }

    /// Set the last matching key/value pair if it exists, or append a new entry.
    /// Returns the previous value if an existing entry was replaced, or `null` if added.
    pub fn set(*_, value_name: []const u8, val: []const u8): OptionalBytesResult {
        if (!isValidValueName(value_name)) {
            return OptionalBytesResult { err: LookupError.invalidValueName() };
        }
        return _.setInner(value_name, val);
    }

    pub fn setInner(*_, value_name: []const u8, val: []const u8): OptionalBytesResult {
        const ranges_opt = _.section.body.keyAndValueRangeByIn(_.backing.items, value_name);
        if (ranges_opt == null) {
            const err = _.pushWithCommentInner(value_name, val, null);
            return OptionalBytesResult { value: null, err: err };
        }
        const ranges = ranges_opt.?;
        const v_range = ranges.value_range ?? EventRange.init(ranges.key_range.end - 1, ranges.key_range.end);
        const range_start = v_range.start;

        const escaped = escapeValue(_.alloc, val) ?? return OptionalBytesResult {
            err: LookupError.outOfMemory(),
        };
        defer { unsafe { _.alloc.free(escaped); } }
        const v_span = Span.append(_.alloc, _.backing, escaped) ?? return OptionalBytesResult {
            err: LookupError.spanOverflow(),
        };

        const prev = _.removeInternal(v_range, false) ?? return OptionalBytesResult {
            err: LookupError.outOfMemory(),
        };
        _.section.body.events.insert(range_start, ParseEvent.makeValue(v_span)) catch {
            unsafe { _.alloc.free(prev); }
            return OptionalBytesResult { err: LookupError.outOfMemory() };
        };
        return OptionalBytesResult { value: prev };
    }

    /// Set the trust level in the metadata of this section.
    pub fn setTrust(*_, trust: Trust) {
        _.section.meta.trust = trust;
    }

    /// Remove the latest value by `value_name` and return its raw value if it existed.
    pub fn remove(*_, value_name: []const u8): ([]u8)? {
        const ranges = _.section.body.keyAndValueRangeByIn(_.backing.items, value_name) ?? return null;
        return _.removeInternal(ranges.key_range, true);
    }

    /// Append a newline event to this section body.
    pub fn pushNewline(*_): LookupError {
        const nl_span = Span.append(_.alloc, _.backing, _.newline) ?? return LookupError.spanOverflow();
        _.section.body.events.push(ParseEvent.makeNewline(nl_span)) catch return LookupError.outOfMemory();
        return LookupError.none();
    }

    /// Return the newline sequence used by this mutable section.
    pub fn newlineStr(): []const u8 {
        return _.newline;
    }

    /// Enable or disable automatically appending newlines after `push()` / `set()`.
    pub fn setImplicitNewline(*_, on: bool) {
        _.implicit_newline = on;
    }

    /// Set the leading whitespace inserted before newly created key/value pairs.
    pub fn setLeadingWhitespace(*_, ws: ([]const u8)?): LookupError {
        if (w := ws) {
            for (i of 0..w.len) {
                if (!isSpace(w[i])) {
                    return LookupError.invalidKey("input whitespace must only contain whitespace characters");
                }
            }
            const dup = unsafe { _.alloc.dupe(u8, w) } catch return LookupError.outOfMemory();
            if (old := _.whitespace.pre_key) unsafe { _.alloc.free(old); }
            _.whitespace.pre_key = dup;
        } else {
            if (old := _.whitespace.pre_key) unsafe { _.alloc.free(old); }
            _.whitespace.pre_key = null;
        }
        return LookupError.none();
    }

    pub fn leadingWhitespace(): ([]const u8)? {
        if (pk := _.whitespace.pre_key) return pk;
        return null;
    }

    pub fn toSectionRef(): SectionRef {
        return SectionRef.fromData(_.section, _.backing.items);
    }

    pub fn header(): HeaderRef {
        const s = _.section;
        return HeaderRef { header: &s.header, backing: _.backing.items };
    }

    pub fn id(): SectionId {
        return _.section.id;
    }

    pub fn body(): BodyRef {
        const s = _.section;
        return BodyRef { body: &s.body, backing: _.backing.items };
    }

    pub fn toBstring(): ([]u8)? {
        return _.toSectionRef().toBstring(_.alloc);
    }

    pub fn meta(): *const Metadata {
        const s = _.section;
        return &s.meta;
    }

    pub fn value(value_name: []const u8): ([]u8)? {
        return _.toSectionRef().value(_.alloc, value_name);
    }

    pub fn valueImplicit(value_name: []const u8): ImplicitValueResult {
        return _.toSectionRef().valueImplicit(_.alloc, value_name);
    }

    pub fn values(value_name: []const u8): OwnedList<[]u8>? {
        return _.toSectionRef().values(_.alloc, value_name);
    }

    pub fn containsValueName(value_name: []const u8): bool {
        return _.toSectionRef().containsValueName(value_name);
    }

    pub fn numValues(): usize {
        return _.section.body.numValues();
    }

    pub fn isVoid(): bool {
        return _.section.body.isVoid();
    }

    // --- Internal index-based helpers used by ValueMut ---

    pub fn getInRange(key: []const u8, start: Index, end: Index): BytesResult {
        let expect_value = false;
        let concat = OwnedBytes.init(_.alloc);

        const events = _.section.body.events.items;
        const hi = if (end.value <= events.len) end.value else events.len;
        for (i of start.value .. hi) {
            const ev = &events[i];
            switch (ev.kind) {
                .SectionValueName => {
                    if (eqIgnoreCase(ev.span.asSliceIn(_.backing.items), key)) {
                        expect_value = true;
                        concat.clearRetainingCapacity();
                    }
                },
                .Value => {
                    if (expect_value) {
                        const norm = normalize(_.alloc, ev.span.asSliceIn(_.backing.items)) ?? return BytesResult {
                            err: LookupError.outOfMemory(),
                        };
                        return BytesResult { value: norm };
                    }
                },
                .ValueNotDone => {
                    if (expect_value) {
                        concat.appendSlice(ev.span.asSliceIn(_.backing.items)) catch return BytesResult {
                            err: LookupError.outOfMemory(),
                        };
                    }
                },
                .ValueDone => {
                    if (expect_value) {
                        concat.appendSlice(ev.span.asSliceIn(_.backing.items)) catch return BytesResult {
                            err: LookupError.outOfMemory(),
                        };
                        const norm = normalize(_.alloc, concat.items) ?? return BytesResult {
                            err: LookupError.outOfMemory(),
                        };
                        return BytesResult { value: norm };
                    }
                },
                else => {},
            }
        }
        return BytesResult { err: LookupError.keyMissing() };
    }

    pub fn deleteRange(*_, start: Index, end: Index) {
        if (start.value >= end.value || start.value >= _.section.body.events.items.len) return;
        const hi = if (end.value <= _.section.body.events.items.len) end.value else _.section.body.events.items.len;
        const count = hi - start.value;
        for (k of 0..count) {
            * = k;
            if (rm := _.section.body.events.orderedRemove(start.value)) {
                let removed = rm;
                removed.deinit(_.alloc);
            }
        }
    }

    pub fn deleteReplacedValue(*_, start: Index, end: Index) {
        if (start.value >= end.value || start.value >= _.section.body.events.items.len) return;
        const hi = if (end.value <= _.section.body.events.items.len) end.value else _.section.body.events.items.len;

        let preserved_nl: ParseEvent? = null;
        if (hi > 0 && _.section.body.events.items[hi - 1].kind == EventKind.ValueDone &&
            _.section.body.events.items[hi - 1].span.asSliceIn(_.backing.items).len == 0)
        {
            let next_is_comment = false;
            for (k of hi .. _.section.body.events.items.len) {
                if (_.section.body.events.items[k].kind == EventKind.Whitespace) continue;
                next_is_comment = _.section.body.events.items[k].kind == EventKind.Comment;
                break;
            }
            if (next_is_comment) {
                let r = hi;
                while (r > start.value) {
                    r -= 1;
                    if (_.section.body.events.items[r].kind == EventKind.Newline) {
                        preserved_nl = _.section.body.events.items[r];
                        break;
                    }
                }
            }
        }

        _.deleteRange(start, Index.init(hi));
        if (nl_ev := preserved_nl) {
            _.section.body.events.insert(start.value, nl_ev) catch {};
        }
    }

    pub fn setInternal(*_, index: Index, key: []const u8, val: []const u8): Size? {
        let count: usize = 0;
        const escaped = escapeValue(_.alloc, val) ?? return null;
        defer { unsafe { _.alloc.free(escaped); } }
        const v_span = Span.append(_.alloc, _.backing, escaped) ?? return null;
        let sep_events = _.whitespace.keyValueSeparators(_.alloc, _.backing) ?? return null;
        const k_span = Span.append(_.alloc, _.backing, key) ?? return null;

        _.section.body.events.insert(index.value, ParseEvent.makeValue(v_span)) catch return null;
        count += 1;

        let j = sep_events.items.len;
        while (j > 0) {
            j -= 1;
            _.section.body.events.insert(index.value, sep_events.items[j]) catch return null;
            count += 1;
        }

        _.section.body.events.insert(index.value, ParseEvent.makeSectionValueName(k_span)) catch return null;
        count += 1;
        return Size.init(count);
    }

    fn removeInternal(*_, range: EventRange, fix_whitespace: bool): ([]u8)? {
        if (fix_whitespace && range.end < _.section.body.events.items.len && _.section.body.events.items[range.end].kind == EventKind.Newline) {
            if (rm := _.section.body.events.orderedRemove(range.end)) {
                let nl_ev = rm;
                nl_ev.deinit(_.alloc);
            }
        }

        let acc = OwnedBytes.init(_.alloc);
        const count = range.len();
        for (k of 0..count) {
            * = k;
            if (range.start >= _.section.body.events.items.len) break;
            const rm_opt = _.section.body.events.orderedRemove(range.start);
            if (rm_opt == null) break;
            let ev = rm_opt.?;
            if (ev.kind == EventKind.Value || ev.kind == EventKind.ValueNotDone || ev.kind == EventKind.ValueDone) {
                acc.appendSlice(ev.span.asSliceIn(_.backing.items)) catch {
                    ev.deinit(_.alloc);
                    return null;
                };
            }
            ev.deinit(_.alloc);
        }

        if (fix_whitespace && range.start > 0 && range.start - 1 < _.section.body.events.items.len &&
            _.section.body.events.items[range.start - 1].kind == EventKind.Whitespace)
        {
            if (rm := _.section.body.events.orderedRemove(range.start - 1)) {
                let ws_ev = rm;
                ws_ev.deinit(_.alloc);
            }
        }

        return acc.toOwnedSlice() catch null;
    }
}

/// An intermediate mutable handle to a single value obtained from a `File`.
pub struct ValueMut {
    pub section: SectionMut,
    pub key: ValueName,
    pub index: Index,
    pub size: Size,

    /// Compute and return the current normalized value.
    pub fn get(): BytesResult {
        return _.section.getInRange(_.key.asStr(), _.index, _.index.add(_.size));
    }

    /// Replace the value with `input` (escaping/quoting as needed).
    pub fn set(*_, input: []const u8): LookupError {
        const new_size = _.section.setInternal(_.index, _.key.asStr(), input) ?? return LookupError.outOfMemory();
        if (_.size.value > 0) {
            _.section.deleteReplacedValue(_.index.add(new_size), _.index.add(new_size).add(_.size));
        }
        _.size = new_size;
        return LookupError.none();
    }

    /// Convenience alias for `set()`.
    pub fn setString(*_, input: []const u8): LookupError {
        return _.set(input);
    }

    /// Remove the value. Idempotent if called multiple times.
    pub fn delete(*_) {
        if (_.size.value > 0) {
            _.section.deleteRange(_.index, _.index.add(_.size));
            _.size = Size.init(0);
        }
    }

    /// Return a read-only view of the section containing this value.
    pub fn sectionRef(): SectionRef {
        return _.section.toSectionRef();
    }

    pub fn deinit(*_) {
        _.key.deinit(_.section.alloc);
        _.section.deinit();
    }
}

/// Internal index entry for `MultiValueMut`.
pub struct EntryData {
    pub section_id: SectionId,
    pub offset_index: usize,
}

/// Per-section offset table for `MultiValueMut`.
pub struct SectionOffsets {
    pub section_id: SectionId,
    pub sizes: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.sizes.deinit();
    }
}

/// Storage slot reference used by `MultiValueMut` to mutate sections across a `File`.
pub struct SectionSlotRef {
    pub id: SectionId,
    pub data: *FileSectionData,
}

/// Mutable handle to all occurrences of a multivar key across matching sections in a `File`.
pub struct MultiValueMut {
    pub alloc: std.mem.Allocator,
    pub section_refs: ManagedVec<SectionSlotRef> = ManagedVec<SectionSlotRef>.init(std.heap.page_allocator),
    pub backing: *OwnedBytes,
    pub key: ValueName,
    pub entries: ManagedVec<EntryData> = ManagedVec<EntryData>.init(std.heap.page_allocator),
    pub offsets: ManagedVec<SectionOffsets> = ManagedVec<SectionOffsets>.init(std.heap.page_allocator),

    fn findSection(id: SectionId): (*FileSectionData)? {
        for (i of 0.._.section_refs.items.len) {
            if (_.section_refs.items[i].id.id == id.id) {
                return _.section_refs.items[i].data;
            }
        }
        return null;
    }

    fn findOffsetsConst(*_, id: SectionId): (*const SectionOffsets)? {
        for (i of 0.._.offsets.items.len) {
            if (_.offsets.items[i].section_id.id == id.id) {
                return &_.offsets.items[i];
            }
        }
        return null;
    }

    fn findOffsetsMut(*_, id: SectionId): (*SectionOffsets)? {
        for (i of 0.._.offsets.items.len) {
            if (_.offsets.items[i].section_id.id == id.id) {
                return &_.offsets.items[i];
            }
        }
        return null;
    }

    fn indexAndSize(*_, id: SectionId, offset_index: usize): EventRange {
        const ofs_table = _.findOffsetsConst(id) ?? return EventRange.init(0, 0);
        let total: usize = 0;
        let cur: usize = 0;
        const limit = if (offset_index + 1 <= ofs_table.sizes.items.len) offset_index + 1 else ofs_table.sizes.items.len;
        for (i of 0..limit) {
            total += cur;
            cur = ofs_table.sizes.items[i];
        }
        return EventRange.init(total, total + cur);
    }

    /// Return all current normalized values in this multivar.
    pub fn get(*_): BytesListResult {
        let out = OwnedList<[]u8>.init(_.alloc);
        let expect_value = false;
        let concat = OwnedBytes.init(_.alloc);

        for (e_idx of 0.._.entries.items.len) {
            const entry = _.entries.items[e_idx];
            const range = _.indexAndSize(entry.section_id, entry.offset_index);
            const sec = _.findSection(entry.section_id) ?? continue;
            const events = sec.body.events.items;
            const hi = if (range.end <= events.len) range.end else events.len;

            for (i of range.start .. hi) {
                const ev = &events[i];
                switch (ev.kind) {
                    .SectionValueName => {
                        if (eqIgnoreCase(ev.span.asSliceIn(_.backing.items), _.key.asStr())) {
                            expect_value = true;
                            concat.clearRetainingCapacity();
                        }
                    },
                    .Value => {
                        if (expect_value) {
                            expect_value = false;
                            const norm_opt = normalize(_.alloc, ev.span.asSliceIn(_.backing.items));
                            if (norm_opt == null) {
                                for (k of 0..out.items.len) unsafe { _.alloc.free(out.items[k]); }
                                out.deinit(_.alloc);
                                return BytesListResult { err: LookupError.outOfMemory() };
                            }
                            const norm = norm_opt.?;
                            if (!out.push(norm)) {
                                unsafe { _.alloc.free(norm); }
                                for (k of 0..out.items.len) unsafe { _.alloc.free(out.items[k]); }
                                out.deinit(_.alloc);
                                return BytesListResult { err: LookupError.outOfMemory() };
                            }
                        }
                    },
                    .ValueNotDone => {
                        if (expect_value) {
                            concat.appendSlice(ev.span.asSliceIn(_.backing.items)) catch {
                                for (k of 0..out.items.len) unsafe { _.alloc.free(out.items[k]); }
                                out.deinit(_.alloc);
                                return BytesListResult { err: LookupError.outOfMemory() };
                            };
                        }
                    },
                    .ValueDone => {
                        if (expect_value) {
                            expect_value = false;
                            concat.appendSlice(ev.span.asSliceIn(_.backing.items)) catch {
                                for (k of 0..out.items.len) unsafe { _.alloc.free(out.items[k]); }
                                out.deinit(_.alloc);
                                return BytesListResult { err: LookupError.outOfMemory() };
                            };
                            const norm_opt = normalize(_.alloc, concat.items);
                            if (norm_opt == null) {
                                for (k of 0..out.items.len) unsafe { _.alloc.free(out.items[k]); }
                                out.deinit(_.alloc);
                                return BytesListResult { err: LookupError.outOfMemory() };
                            }
                            const norm = norm_opt.?;
                            concat.clearRetainingCapacity();
                            if (!out.push(norm)) {
                                unsafe { _.alloc.free(norm); }
                                for (k of 0..out.items.len) unsafe { _.alloc.free(out.items[k]); }
                                out.deinit(_.alloc);
                                return BytesListResult { err: LookupError.outOfMemory() };
                            }
                        }
                    },
                    else => {},
                }
            }
        }

        if (out.items.len == 0) {
            out.deinit(_.alloc);
            return BytesListResult { err: LookupError.keyMissing() };
        }
        return BytesListResult { values: out };
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    fn setValueInner(*_, section_id: SectionId, offset_index: usize, value: []const u8): LookupError {
        const range = _.indexAndSize(section_id, offset_index);
        const sec = _.findSection(section_id) ?? return LookupError.sectionMissing();
        let ws = Whitespace.fromBody(_.alloc, &sec.body, _.backing.items) ?? return LookupError.outOfMemory();
        defer ws.deinit(_.alloc);

        const escaped = escapeValue(_.alloc, value) ?? return LookupError.outOfMemory();
        defer { unsafe { _.alloc.free(escaped); } }
        const v_span = Span.append(_.alloc, _.backing, escaped) ?? return LookupError.spanOverflow();
        let sep_events = ws.keyValueSeparators(_.alloc, _.backing) ?? return LookupError.outOfMemory();
        const k_span = Span.append(_.alloc, _.backing, _.key.asStr()) ?? return LookupError.spanOverflow();

        const count = range.len();
        for (k of 0..count) {
            * = k;
            if (range.start >= sec.body.events.items.len) break;
            if (rm := sec.body.events.orderedRemove(range.start)) {
                let removed = rm;
                removed.deinit(_.alloc);
            }
        }

        if (ofs := _.findOffsetsMut(section_id)) {
            if (offset_index < ofs.sizes.items.len) {
                ofs.sizes.items[offset_index] = 2 + sep_events.items.len;
            }
        }

        sec.body.events.insert(range.start, ParseEvent.makeValue(v_span)) catch return LookupError.outOfMemory();
        let j = sep_events.items.len;
        while (j > 0) {
            j -= 1;
            sec.body.events.insert(range.start, sep_events.items[j]) catch return LookupError.outOfMemory();
        }
        sec.body.events.insert(range.start, ParseEvent.makeSectionValueName(k_span)) catch return LookupError.outOfMemory();
        return LookupError.none();
    }

    /// Replace the value at `index`.
    pub fn setAt(*_, index: usize, value: []const u8): LookupError {
        if (index >= _.entries.items.len) return LookupError.keyMissing();
        const entry = _.entries.items[index];
        return _.setValueInner(entry.section_id, entry.offset_index, value);
    }

    pub fn setStringAt(*_, index: usize, value: []const u8): LookupError {
        return _.setAt(index, value);
    }

    /// Replace up to `min(self.len(), values.len)` existing entries with `values` (zip semantics).
    pub fn setValues(*_, values: []const []const u8): LookupError {
        const count = if (_.entries.items.len < values.len) _.entries.items.len else values.len;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const err = _.setAt(i, values[i]);
            if (err.isErr()) return err;
        }
        return LookupError.none();
    }

    /// Replace every value in this multivar with `input`.
    pub fn setAll(*_, input: []const u8): LookupError {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const err = _.setAt(i, input);
            if (err.isErr()) return err;
        }
        return LookupError.none();
    }

    /// Delete the value at `index`.
    pub fn delete(*_, index: usize) {
        if (index >= _.entries.items.len) return;
        const entry = _.entries.items[index];
        const range = _.indexAndSize(entry.section_id, entry.offset_index);
        if (!range.isEmpty()) {
            if (sec := _.findSection(entry.section_id)) {
                const count = range.len();
                for (k of 0..count) {
                    * = k;
                    if (range.start >= sec.body.events.items.len) break;
                    if (rm := sec.body.events.orderedRemove(range.start)) {
                        let removed = rm;
                        removed.deinit(_.alloc);
                    }
                }
            }
            if (ofs := _.findOffsetsMut(entry.section_id)) {
                if (entry.offset_index < ofs.sizes.items.len) {
                    ofs.sizes.items[entry.offset_index] = 0;
                }
            }
        }
        * = _.entries.orderedRemove(index);
    }

    /// Delete all values in this multivar.
    pub fn deleteAll(*_) {
        for (i of 0.._.entries.items.len) {
            const entry = _.entries.items[i];
            const range = _.indexAndSize(entry.section_id, entry.offset_index);
            if (range.isEmpty()) continue;
            if (sec := _.findSection(entry.section_id)) {
                const count = range.len();
                for (k of 0..count) {
                    * = k;
                    if (range.start >= sec.body.events.items.len) break;
                    if (rm := sec.body.events.orderedRemove(range.start)) {
                        let removed = rm;
                        removed.deinit(_.alloc);
                    }
                }
            }
            if (ofs := _.findOffsetsMut(entry.section_id)) {
                if (entry.offset_index < ofs.sizes.items.len) {
                    ofs.sizes.items[entry.offset_index] = 0;
                }
            }
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn deinit(*_) {
        _.section_refs.deinit();
        _.key.deinit(_.alloc);
        _.entries.deinit();
        for (i of 0.._.offsets.items.len) {
            _.offsets.items[i].deinit(_.alloc);
        }
        _.offsets.deinit();
    }
}
