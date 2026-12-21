// packages/gix-config/src/file_section.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/file/section/mod.rs`, `src/file/section/body.rs`,
// `src/file/write.rs` helpers, and `src/file/util.rs` lookup tree helpers.

const std = @import("std");
import { OwnedBytes } from "cap:col";

const builtin = @import("builtin");
import { strEq, eqIgnoreCase, isSpace } from "cap:ascii";
import { LookupError, Metadata, SectionId } from "./lookup.cp";
import { normalize, toAsciiLowerOwned } from "./value.cp";
import { Span, HeaderData, EventKind, ParseEvent } from "./parse_event.cp";

/// Half-open `[start, end)` range into a section's event list.
pub struct EventRange {
    pub start: usize = 0,
    pub end: usize = 0,

    pub static fn init(start: usize, end: usize): EventRange {
        return EventRange { start: start, end: end };
    }

    pub fn len(): usize {
        return if (_.end >= _.start) _.end - _.start else 0;
    }

    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }
}

/// Pair of key range and optional explicit value range returned by `BodyData.keyAndValueRangeByIn()`.
pub struct KeyAndValueRange {
    pub key_range: EventRange,
    pub value_range: EventRange? = null,
}

/// Result of looking up a value including implicit boolean keys (without `=`).
/// - `found == false`: key does not exist.
/// - `found == true, value == null`: key exists as an implicit boolean (`[core]\nbare`).
/// - `found == true, value == Some(bytes)`: key exists with an explicit normalized value.
pub struct ImplicitValueResult {
    pub found: bool = false,
    pub value: ([]u8)? = null,

    pub static fn missing(): ImplicitValueResult {
        return ImplicitValueResult { found: false, value: null };
    }

    pub static fn implicit(): ImplicitValueResult {
        return ImplicitValueResult { found: true, value: null };
    }

    pub static fn explicit(val: []u8): ImplicitValueResult {
        return ImplicitValueResult { found: true, value: val };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (v := _.value) {
            unsafe { alloc.free(v); }
        }
        _.value = null;
        _.found = false;
    }
}

/// Owned `(key, value)` pair yielded by `BodyRefIter` and `SectionMut.pop()`.
pub struct KeyValuePair {
    pub key: []u8,
    pub value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
}

/// Check if `haystack` contains substring `needle`.
pub fn containsSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    const limit = haystack.len - needle.len + 1;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        if (strEq(haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

/// Check if `slice` consists exclusively of ASCII whitespace.
pub fn isAllAsciiWhitespace(slice: []const u8): bool {
    for (i of 0..slice.len) {
        if (!isSpace(slice[i])) return false;
    }
    return true;
}

/// Return true if event stream `events` ends with newline `nl` (ignoring trailing whitespace events).
pub fn endsWithNewline(
    events: []const ParseEvent,
    backing: []const u8,
    nl: []const u8,
    default_val: bool,
): bool {
    if (events.len == 0) return default_val;
    let i = events.len;
    while (i > 0) {
        i -= 1;
        const text = events[i].toBstrLossyIn(backing);
        if (!isAllAsciiWhitespace(text)) break;
        if (containsSubstr(text, nl)) return true;
    }
    return false;
}

/// Extract a canonical single newline sequence (`"\r\n"` or `"\n"`) from `ev` if it is a `Newline` event.
pub fn extractNewline(ev: *const ParseEvent, backing: []const u8): ([]const u8)? {
    if (ev.kind != EventKind.Newline) return null;
    const nl = ev.span.asSliceIn(backing);
    for (i of 0..nl.len) {
        if (nl[i] == '\r') return "\r\n";
    }
    return "\n";
}

/// Return the default newline sequence for the current target platform.
pub fn platformNewline(): []const u8 {
    if (builtin.os.tag == .windows) return "\r\n";
    return "\n";
}

/// The span-backed body stored inside a section.
pub struct BodyData {
    pub events: std.ArrayList(ParseEvent) = std.ArrayList(ParseEvent).empty,

    pub static fn empty(): BodyData {
        return BodyData { events: std.ArrayList(ParseEvent).empty };
    }

    /// Detect the first newline style in this section body, or `null` if none.
    pub fn detectNewlineStyleIn(backing: []const u8): ([]const u8)? {
        for (i of 0.._.events.items.len) {
            if (nl := extractNewline(&_.events.items[i], backing)) {
                return nl;
            }
        }
        return null;
    }

    /// Return the key range and optional explicit value range for the last occurrence of `value_name`.
    pub fn keyAndValueRangeByIn(backing: []const u8, value_name: []const u8): KeyAndValueRange? {
        let value_start: usize = 0;
        let value_end: usize = 0;
        let key_start_opt: usize? = null;

        let idx = _.events.items.len;
        while (idx > 0) {
            idx -= 1;
            const ev = &_.events.items[idx];
            switch (ev.kind) {
                .SectionValueName => {
                    if (eqIgnoreCase(ev.span.asSliceIn(backing), value_name)) {
                        key_start_opt = idx;
                        break;
                    }
                    value_start = 0;
                    value_end = 0;
                },
                .Value => {
                    value_start = idx;
                    value_end = idx;
                },
                .ValueNotDone, .ValueDone => {
                    if (value_end == 0) {
                        value_end = idx;
                    } else {
                        value_start = idx;
                    }
                },
                else => {},
            }
        }

        const key_start = key_start_opt ?? return null;
        const v_range = EventRange.init(value_start, value_end + 1);
        const k_range = EventRange.init(key_start, v_range.end);

        let has_separator = false;
        let j: usize = key_start + 1;
        while (j < _.events.items.len) : (j += 1) {
            const k = _.events.items[j].kind;
            if (k == EventKind.KeyValueSeparator) {
                has_separator = true;
                break;
            }
            if (k != EventKind.Whitespace) break;
        }

        return KeyAndValueRange {
            key_range: k_range,
            value_range: if (has_separator) v_range else null,
        };
    }

    /// Retrieve the last matching value for `value_name`, distinguishing implicit vs explicit values.
    pub fn valueImplicitIn(alloc: std.mem.Allocator, backing: []const u8, value_name: []const u8): ImplicitValueResult {
        const ranges = _.keyAndValueRangeByIn(backing, value_name) ?? return ImplicitValueResult.missing();
        const v_range = ranges.value_range ?? return ImplicitValueResult.implicit();

        let concat = OwnedBytes.init(alloc);

        let i: usize = v_range.start;
        while (i < v_range.end) : (i += 1) {
            const ev = &_.events.items[i];
            switch (ev.kind) {
                .Value => {
                    const norm = normalize(alloc, ev.span.asSliceIn(backing)) ?? return ImplicitValueResult.missing();
                    return ImplicitValueResult.explicit(norm);
                },
                .ValueNotDone => {
                    concat.appendSlice(ev.span.asSliceIn(backing)) catch return ImplicitValueResult.missing();
                },
                .ValueDone => {
                    concat.appendSlice(ev.span.asSliceIn(backing)) catch return ImplicitValueResult.missing();
                    const norm = normalize(alloc, concat.items) ?? return ImplicitValueResult.missing();
                    return ImplicitValueResult.explicit(norm);
                },
                else => {},
            }
        }
        return ImplicitValueResult.missing();
    }

    /// Retrieve all matching normalized values for `value_name` in order of occurrence.
    pub fn valuesIn(alloc: std.mem.Allocator, backing: []const u8, value_name: []const u8): std.ArrayList([]u8)? {
        let values = std.ArrayList([]u8).empty;
        errdefer {
            for (k of 0..values.items.len) unsafe { alloc.free(values.items[k]); }
            values.deinit(alloc);
        }

        let expect_value = false;
        let concat = std.ArrayList(u8).empty;
        defer concat.deinit(alloc);

        for (i of 0.._.events.items.len) {
            const ev = &_.events.items[i];
            switch (ev.kind) {
                .SectionValueName => {
                    if (eqIgnoreCase(ev.span.asSliceIn(backing), value_name)) {
                        expect_value = true;
                        concat.clearRetainingCapacity();
                    }
                },
                .Value => {
                    if (expect_value) {
                        expect_value = false;
                        const norm = normalize(alloc, ev.span.asSliceIn(backing)) ?? return null;
                        values.append(alloc, norm) catch {
                            unsafe { alloc.free(norm); }
                            return null;
                        };
                    }
                },
                .ValueNotDone => {
                    if (expect_value) {
                        concat.appendSlice(alloc, ev.span.asSliceIn(backing)) catch return null;
                    }
                },
                .ValueDone => {
                    if (expect_value) {
                        expect_value = false;
                        concat.appendSlice(alloc, ev.span.asSliceIn(backing)) catch return null;
                        const norm = normalize(alloc, concat.items) ?? return null;
                        concat.clearRetainingCapacity();
                        values.append(alloc, norm) catch {
                            unsafe { alloc.free(norm); }
                            return null;
                        };
                    }
                },
                else => {},
            }
        }

        return values;
    }

    /// Return true if this section contains at least one entry with `value_name`.
    pub fn containsValueNameIn(backing: []const u8, value_name: []const u8): bool {
        for (i of 0.._.events.items.len) {
            const ev = &_.events.items[i];
            if (ev.kind == EventKind.SectionValueName) {
                if (eqIgnoreCase(ev.span.asSliceIn(backing), value_name)) return true;
            }
        }
        return false;
    }

    /// Return the number of key/value entries in this section.
    pub fn numValues(): usize {
        let count: usize = 0;
        for (i of 0.._.events.items.len) {
            if (_.events.items[i].kind == EventKind.SectionValueName) {
                count += 1;
            }
        }
        return count;
    }

    /// Return true if this section body has no events at all.
    pub fn isVoid(): bool {
        return _.events.items.len == 0;
    }

    /// Collect all value names in order of occurrence.
    pub fn valueNamesIn(alloc: std.mem.Allocator, backing: []const u8): std.ArrayList([]u8)? {
        let names = std.ArrayList([]u8).empty;
        errdefer {
            for (k of 0..names.items.len) unsafe { alloc.free(names.items[k]); }
            names.deinit(alloc);
        }
        for (i of 0.._.events.items.len) {
            const ev = &_.events.items[i];
            if (ev.kind == EventKind.SectionValueName) {
                const dup = unsafe { alloc.dupe(u8, ev.span.asSliceIn(backing)) } catch return null;
                names.append(alloc, dup) catch {
                    unsafe { alloc.free(dup); }
                    return null;
                };
            }
        }
        return names;
    }

    /// Copy all body events from `source` into `target` backing buffer.
    pub fn copyToBackingIn(
        alloc: std.mem.Allocator,
        source: []const u8,
        target: *std.ArrayList(u8),
    ): BodyData? {
        let out = std.ArrayList(ParseEvent).empty;
        errdefer {
            for (k of 0..out.items.len) out.items[k].deinit(alloc);
            out.deinit(alloc);
        }
        for (i of 0.._.events.items.len) {
            const ev = _.events.items[i].copyToBackingIn(alloc, source, target) ?? return null;
            out.append(alloc, ev) catch return null;
        }
        return BodyData { events: out };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.events.items.len) {
            _.events.items[i].deinit(alloc);
        }
        _.events.deinit(alloc);
    }
}

/// A borrowed view of a section header whose bytes are owned by a `File` or `Section`.
pub struct HeaderRef {
    pub header: *const HeaderData,
    pub backing: []const u8,

    /// Return true if this is a legacy header like `[legacy.subsection]`.
    pub fn isLegacy(): bool {
        return _.header.isLegacy(_.backing);
    }

    /// Return the lookup subsection name (lowercased for legacy headers, decoded for quoted).
    pub fn subsectionName(): ([]const u8)? {
        return _.header.subsectionName(_.backing);
    }

    /// Return the original subsection spelling.
    pub fn subsectionNameOriginal(): ([]const u8)? {
        return _.header.subsectionNameOriginal(_.backing);
    }

    /// Return the section name (e.g. `remote` in `[remote "origin"]`).
    pub fn name(): []const u8 {
        return _.header.name.asSliceIn(_.backing);
    }

    /// Serialize this header into an owned byte string.
    pub fn toBstring(alloc: std.mem.Allocator): ([]u8)? {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        if (!_.header.writeToIn(alloc, _.backing, &buf)) return null;
        return buf.toOwnedSlice(alloc) catch null;
    }
}

/// Iterator over a `BodyRef`, yielding normalized `(key, value)` pairs.
pub struct BodyRefIter {
    pub events: []const ParseEvent,
    pub backing: []const u8,
    pub index: usize = 0,

    pub fn next(*_, alloc: std.mem.Allocator): KeyValuePair? {
        let key_opt: ([]const u8)? = null;
        let partial = OwnedBytes.init(alloc);

        while (_.index < _.events.len) {
            const ev = &_.events[_.index];
            _.index += 1;
            switch (ev.kind) {
                .SectionValueName => {
                    key_opt = ev.span.asSliceIn(_.backing);
                    partial.clearRetainingCapacity();
                },
                .Value => {
                    if (k := key_opt) {
                        const key_owned = unsafe { alloc.dupe(u8, k) } catch return null;
                        const val_opt = normalize(alloc, ev.span.asSliceIn(_.backing));
                        if (val_opt == null) {
                            unsafe { alloc.free(key_owned); }
                            return null;
                        }
                        return KeyValuePair { key: key_owned, value: val_opt.? };
                    }
                },
                .ValueNotDone => {
                    partial.appendSlice(ev.span.asSliceIn(_.backing)) catch return null;
                },
                .ValueDone => {
                    partial.appendSlice(ev.span.asSliceIn(_.backing)) catch return null;
                    if (k := key_opt) {
                        const key_owned = unsafe { alloc.dupe(u8, k) } catch return null;
                        const val_opt = normalize(alloc, partial.items);
                        if (val_opt == null) {
                            unsafe { alloc.free(key_owned); }
                            return null;
                        }
                        return KeyValuePair { key: key_owned, value: val_opt.? };
                    }
                },
                else => {},
            }
        }
        return null;
    }
}

/// A borrowed view of a section body whose bytes are owned by a `File` or `Section`.
pub struct BodyRef {
    pub body: *const BodyData,
    pub backing: []const u8,

    /// Retrieve the last explicit value for `value_name`, or `null` if absent or implicit.
    pub fn value(alloc: std.mem.Allocator, value_name: []const u8): ([]u8)? {
        const res = _.body.valueImplicitIn(alloc, _.backing, value_name);
        if (!res.found) return null;
        return res.value;
    }

    /// Retrieve the last value for `value_name`, distinguishing implicit vs explicit.
    pub fn valueImplicit(alloc: std.mem.Allocator, value_name: []const u8): ImplicitValueResult {
        return _.body.valueImplicitIn(alloc, _.backing, value_name);
    }

    /// Retrieve all values for `value_name` in order of occurrence.
    pub fn values(alloc: std.mem.Allocator, value_name: []const u8): std.ArrayList([]u8)? {
        return _.body.valuesIn(alloc, _.backing, value_name);
    }

    /// Collect all value names in order of occurrence.
    pub fn valueNames(alloc: std.mem.Allocator): std.ArrayList([]u8)? {
        return _.body.valueNamesIn(alloc, _.backing);
    }

    /// Return true if this section contains `value_name`.
    pub fn containsValueName(value_name: []const u8): bool {
        return _.body.containsValueNameIn(_.backing, value_name);
    }

    /// Return the number of key/value entries in this section.
    pub fn numValues(): usize {
        return _.body.numValues();
    }

    /// Return true if the body has no events.
    pub fn isVoid(): bool {
        return _.body.isVoid();
    }

    /// Create an iterator over `(key, value)` pairs in this body.
    pub fn iter(): BodyRefIter {
        return BodyRefIter {
            events: _.body.events.items,
            backing: _.backing,
            index: 0,
        };
    }
}

/// Internal section representation stored inside `FileStorage` and `Section`.
pub struct FileSectionData {
    pub header: HeaderData = HeaderData {},
    pub body: BodyData = BodyData.empty(),
    pub meta: Metadata = Metadata.api(),
    pub id: SectionId = SectionId.invalid(),

    pub static fn new(
        alloc: std.mem.Allocator,
        name: []const u8,
        subsection: ([]const u8)?,
        meta: Metadata,
        backing: *std.ArrayList(u8),
    ): FileSectionDataResult {
        const hdr_res = HeaderData.newIn(alloc, name, subsection, backing);
        if (!hdr_res.isOk()) {
            return FileSectionDataResult { err: hdr_res.err };
        }
        const meta_cloned = meta.clone(alloc) ?? return FileSectionDataResult {
            err: LookupError.outOfMemory(),
        };
        return FileSectionDataResult {
            value: FileSectionData {
                header: hdr_res.value,
                body: BodyData.empty(),
                meta: meta_cloned,
                id: SectionId.invalid(),
            },
        };
    }

    pub fn copyToBackingIn(
        alloc: std.mem.Allocator,
        source: []const u8,
        target: *std.ArrayList(u8),
    ): FileSectionData? {
        let new_header = _.header.copyToBackingIn(alloc, source, target) ?? return null;
        errdefer new_header.deinit(alloc);
        let new_body = _.body.copyToBackingIn(alloc, source, target) ?? return null;
        errdefer new_body.deinit(alloc);
        const new_meta = _.meta.clone(alloc) ?? return null;
        return FileSectionData {
            header: new_header,
            body: new_body,
            meta: new_meta,
            id: _.id,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.header.deinit(alloc);
        _.body.deinit(alloc);
        _.meta.deinit(alloc);
    }
}

pub struct FileSectionDataResult {
    pub value: FileSectionData = FileSectionData {},
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// A borrowed read-only view of a section in a `File` or `Section`.
pub struct SectionRef {
    pub data: *const FileSectionData,
    pub backing: []const u8,

    pub static fn fromData(data: *const FileSectionData, backing: []const u8): SectionRef {
        return SectionRef { data: data, backing: backing };
    }

    pub fn header(): HeaderRef {
        const d = _.data;
        return HeaderRef { header: &d.header, backing: _.backing };
    }

    pub fn id(): SectionId {
        return _.data.id;
    }

    pub fn body(): BodyRef {
        const d = _.data;
        return BodyRef { body: &d.body, backing: _.backing };
    }

    pub fn meta(): *const Metadata {
        const d = _.data;
        return &d.meta;
    }

    pub fn value(alloc: std.mem.Allocator, value_name: []const u8): ([]u8)? {
        return _.body().value(alloc, value_name);
    }

    pub fn valueImplicit(alloc: std.mem.Allocator, value_name: []const u8): ImplicitValueResult {
        return _.body().valueImplicit(alloc, value_name);
    }

    pub fn values(alloc: std.mem.Allocator, value_name: []const u8): std.ArrayList([]u8)? {
        return _.body().values(alloc, value_name);
    }

    pub fn valueNames(alloc: std.mem.Allocator): std.ArrayList([]u8)? {
        return _.body().valueNames(alloc);
    }

    pub fn containsValueName(value_name: []const u8): bool {
        return _.body().containsValueName(value_name);
    }

    pub fn numValues(): usize {
        return _.data.body.numValues();
    }

    pub fn isVoid(): bool {
        return _.data.body.isVoid();
    }

    /// Copy this view into a self-contained owned `Section`.
    pub fn toOwned(alloc: std.mem.Allocator): Section? {
        return Section.fromData(alloc, _.data, _.backing);
    }

    /// Serialize this section into `out` using detected or platform newline style.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): bool {
        const nl = _.data.body.detectNewlineStyleIn(_.backing) ?? platformNewline();
        return _.writeToWithNewline(alloc, out, nl);
    }

    /// Serialize this section into `out` using explicit newline sequence `nl`.
    pub fn writeToWithNewline(alloc: std.mem.Allocator, out: *std.ArrayList(u8), nl: []const u8): bool {
        if (!_.data.header.writeToIn(alloc, _.backing, out)) return false;
        const events = _.data.body.events.items;
        if (events.len == 0) return true;

        // Ensure there is a newline between header and first key if none exists before first key.
        let has_nl_before_key = false;
        for (i of 0..events.len) {
            if (events[i].kind == EventKind.SectionValueName) break;
            if (containsSubstr(events[i].toBstrLossyIn(_.backing), nl)) {
                has_nl_before_key = true;
                break;
            }
        }
        if (!has_nl_before_key) {
            out.appendSlice(alloc, nl) catch return false;
        }

        let saw_newline_after_value = true;
        let in_key_value_pair = false;
        let idx: usize = 0;
        while (idx < events.len) : (idx += 1) {
            const ev = &events[idx];
            switch (ev.kind) {
                .SectionValueName => {
                    if (!saw_newline_after_value) {
                        out.appendSlice(alloc, nl) catch return false;
                    }
                    saw_newline_after_value = false;
                    in_key_value_pair = true;
                },
                .Newline => {
                    if (!in_key_value_pair) {
                        saw_newline_after_value = true;
                    }
                },
                .Value, .ValueDone => {
                    in_key_value_pair = false;
                },
                else => {},
            }
            if (!ev.writeToIn(alloc, _.backing, out)) return false;
            if (ev.kind == EventKind.ValueNotDone) {
                const next_is_nl = (idx + 1 < events.len) && events[idx + 1].kind == EventKind.Newline;
                if (!next_is_nl) {
                    out.appendSlice(alloc, nl) catch return false;
                }
            }
        }
        return true;
    }

    /// Serialize this section into an owned byte string.
    pub fn toBstring(alloc: std.mem.Allocator): ([]u8)? {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        if (!_.writeTo(alloc, &buf)) return null;
        return buf.toOwnedSlice(alloc) catch null;
    }
}

/// A fully owned, self-contained configuration section.
pub struct Section {
    pub backing: std.ArrayList(u8) = std.ArrayList(u8).empty,
    pub data: FileSectionData = FileSectionData {},

    /// Create an owned section with an empty body.
    pub static fn new(
        alloc: std.mem.Allocator,
        name: []const u8,
        subsection: ([]const u8)?,
        meta: Metadata,
    ): SectionResult {
        let backing = std.ArrayList(u8).empty;
        const data_res = FileSectionData.new(alloc, name, subsection, meta, &backing);
        if (!data_res.isOk()) {
            backing.deinit(alloc);
            return SectionResult { err: data_res.err };
        }
        return SectionResult {
            value: Section { backing: backing, data: data_res.value },
        };
    }

    /// Copy `data` backed by `source` into a self-contained owned `Section`.
    pub static fn fromData(
        alloc: std.mem.Allocator,
        data: *const FileSectionData,
        source: []const u8,
    ): Section? {
        let backing = std.ArrayList(u8).empty;
        errdefer backing.deinit(alloc);
        const copied = data.copyToBackingIn(alloc, source, &backing) ?? return null;
        return Section { backing: backing, data: copied };
    }

    /// Return a read-only view of this section.
    pub fn toRef(*_): SectionRef {
        return SectionRef.fromData(&_.data, _.backing.items);
    }

    /// Copy this section's data into `target` backing buffer for insertion into a `File`.
    pub fn intoData(*_, alloc: std.mem.Allocator, target: *std.ArrayList(u8)): FileSectionData? {
        const res = _.data.copyToBackingIn(alloc, _.backing.items, target);
        _.deinit(alloc);
        return res;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.data.deinit(alloc);
        _.backing.deinit(alloc);
    }
}

pub struct SectionResult {
    pub value: Section = Section {},
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Bucket of section IDs sharing the same case-sensitive subsection name.
pub struct SubsectionBucket {
    pub name: []u8,
    pub ids: std.ArrayList(SectionId) = std.ArrayList(SectionId).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        _.ids.deinit(alloc);
    }
}

/// Lookup entry for a case-insensitive section name, storing IDs without subsection and per subsection.
pub struct SectionLookup {
    pub name_lower: []u8,
    pub without_subsection: std.ArrayList(SectionId) = std.ArrayList(SectionId).empty,
    pub by_subsection: std.ArrayList(SubsectionBucket) = std.ArrayList(SubsectionBucket).empty,

    pub fn findSubsection(*_, sub_name: []const u8): (*SubsectionBucket)? {
        for (i of 0.._.by_subsection.items.len) {
            if (strEq(_.by_subsection.items[i].name, sub_name)) {
                return &_.by_subsection.items[i];
            }
        }
        return null;
    }

    pub fn findSubsectionConst(*_, sub_name: []const u8): (*const SubsectionBucket)? {
        for (i of 0.._.by_subsection.items.len) {
            if (strEq(_.by_subsection.items[i].name, sub_name)) {
                return &_.by_subsection.items[i];
            }
        }
        return null;
    }

    pub fn isEmpty(): bool {
        return _.without_subsection.items.len == 0 && _.by_subsection.items.len == 0;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name_lower); }
        _.without_subsection.deinit(alloc);
        for (i of 0.._.by_subsection.items.len) {
            _.by_subsection.items[i].deinit(alloc);
        }
        _.by_subsection.deinit(alloc);
    }
}

/// Find the index of `section_name` (case-insensitive) in `lookup_tree`.
pub fn findLookupIndex(lookup_tree: []const SectionLookup, section_name: []const u8): usize? {
    let i: usize = 0;
    while (i < lookup_tree.len) : (i += 1) {
        if (eqIgnoreCase(lookup_tree[i].name_lower, section_name)) return i;
    }
    return null;
}

/// Find or create a `SectionLookup` entry for `section_name` in `lookup_tree`.
pub fn getOrCreateLookup(
    alloc: std.mem.Allocator,
    lookup_tree: *std.ArrayList(SectionLookup),
    section_name: []const u8,
): (*SectionLookup)? {
    if (idx := findLookupIndex(lookup_tree.items, section_name)) {
        return &lookup_tree.items[idx];
    }
    const lower = toAsciiLowerOwned(alloc, section_name) ?? return null;
    lookup_tree.append(alloc, SectionLookup {
        name_lower: lower,
        without_subsection: std.ArrayList(SectionId).empty,
        by_subsection: std.ArrayList(SubsectionBucket).empty,
    }) catch {
        unsafe { alloc.free(lower); }
        return null;
    };
    return &lookup_tree.items[lookup_tree.items.len - 1];
}

/// Check if `slice` contains `target`.
fn containsSectionId(slice: []const SectionId, target: SectionId): bool {
    for (i of 0..slice.len) {
        if (slice[i].id == target.id) return true;
    }
    return false;
}

/// Insert `section_id` into `ids` maintaining relative order defined by `earlier_sections`.
pub fn insertIdInOrder(
    alloc: std.mem.Allocator,
    ids: *std.ArrayList(SectionId),
    earlier_sections: []const SectionId,
    section_id: SectionId,
): bool {
    let pos: usize = 0;
    while (pos < ids.items.len && containsSectionId(earlier_sections, ids.items[pos])) {
        pos += 1;
    }
    ids.insert(alloc, pos, section_id) catch return false;
    return true;
}

/// Remove `section_id` from `ids` if present.
pub fn removeIdFromList(ids: *std.ArrayList(SectionId), section_id: SectionId) {
    let i: usize = 0;
    while (i < ids.items.len) : (i += 1) {
        if (ids.items[i].id == section_id.id) {
            * = ids.orderedRemove(i);
            return;
        }
    }
}

/// Remove `section_id` from `lookup_tree` under `(section_name, subsection_name)`.
pub fn removeSectionIdFromLookup(
    alloc: std.mem.Allocator,
    lookup_tree: *std.ArrayList(SectionLookup),
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    section_id: SectionId,
) {
    const idx = findLookupIndex(lookup_tree.items, section_name) ?? return;
    let entry = &lookup_tree.items[idx];
    if (sub := subsection_name) {
        let j: usize = 0;
        while (j < entry.by_subsection.items.len) : (j += 1) {
            if (strEq(entry.by_subsection.items[j].name, sub)) {
                removeIdFromList(&entry.by_subsection.items[j].ids, section_id);
                if (entry.by_subsection.items[j].ids.items.len == 0) {
                    let removed = entry.by_subsection.orderedRemove(j);
                    removed.deinit(alloc);
                }
                break;
            }
        }
    } else {
        removeIdFromList(&entry.without_subsection, section_id);
    }

    if (entry.isEmpty()) {
        let removed_entry = lookup_tree.orderedRemove(idx);
        removed_entry.deinit(alloc);
    }
}

/// Insert `section_id` into `lookup_tree` preserving `section_order`.
pub fn insertSectionIdIntoLookup(
    alloc: std.mem.Allocator,
    lookup_tree: *std.ArrayList(SectionLookup),
    section_order: []const SectionId,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    section_id: SectionId,
): bool {
    let order_pos: usize = section_order.len;
    let i: usize = 0;
    while (i < section_order.len) : (i += 1) {
        if (section_order[i].id == section_id.id) {
            order_pos = i;
            break;
        }
    }
    const earlier = section_order[0..order_pos];
    let lookup = getOrCreateLookup(alloc, lookup_tree, section_name) ?? return false;
    if (sub := subsection_name) {
        if (bucket := lookup.findSubsection(sub)) {
            return insertIdInOrder(alloc, &bucket.ids, earlier, section_id);
        }
        const sub_owned = unsafe { alloc.dupe(u8, sub) } catch return false;
        let ids = std.ArrayList(SectionId).empty;
        ids.append(alloc, section_id) catch {
            unsafe { alloc.free(sub_owned); }
            ids.deinit(alloc);
            return false;
        };
        lookup.by_subsection.append(alloc, SubsectionBucket { name: sub_owned, ids: ids }) catch {
            unsafe { alloc.free(sub_owned); }
            ids.deinit(alloc);
            return false;
        };
        return true;
    }
    return insertIdInOrder(alloc, &lookup.without_subsection, earlier, section_id);
}

/// Update `section_data.header` to `new_header` and keep `lookup_tree` synchronized.
pub fn setSectionHeader(
    alloc: std.mem.Allocator,
    section_data: *FileSectionData,
    backing: []const u8,
    lookup_tree: *std.ArrayList(SectionLookup),
    section_order: []const SectionId,
    new_header: HeaderData,
): bool {
    const old_name = section_data.header.name.asSliceIn(backing);
    const old_sub = section_data.header.subsectionName(backing);
    const new_name = new_header.name.asSliceIn(backing);
    const new_sub = new_header.subsectionName(backing);

    const names_same = eqIgnoreCase(old_name, new_name);
    const subs_same = if (a := old_sub) (if (b := new_sub) strEq(a, b) else false) else (new_sub == null);

    if (!names_same || !subs_same) {
        removeSectionIdFromLookup(alloc, lookup_tree, old_name, old_sub, section_data.id);
        if (!insertSectionIdIntoLookup(alloc, lookup_tree, section_order, new_name, new_sub, section_data.id)) {
            return false;
        }
    }
    section_data.header.deinit(alloc);
    section_data.header = new_header;
    return true;
}
