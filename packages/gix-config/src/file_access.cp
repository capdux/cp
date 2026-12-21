// packages/gix-config/src/file_access.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/file/access/read_only.rs`,
// `src/file/access/comfort.rs`, and read-only raw methods in `src/file/access/raw.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { Boolean, Integer, Color, Path } from "gix-config-value";
import { KeyRef, SectionKeyRef } from "./key.cp";
import {
    LookupError,
    Metadata,
    MetadataFilterFn,
    acceptAllMeta,
    SectionId,
} from "./lookup.cp";
import { EventRef } from "./parse_event.cp";
import { ImplicitValueResult, SectionRef } from "./file_section.cp";
import { BytesResult, BytesListResult } from "./file_mutable.cp";
import { FileStorage } from "./file_storage.cp";

/// Pair of an owned normalized value and the `SectionRef` containing it.
pub struct ValueWithSection {
    pub value: []u8,
    pub section: SectionRef,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.value); }
    }
}

/// Result wrapper for `rawValueWithSection*`.
pub struct ValueWithSectionResult {
    pub value: []u8 = "",
    pub section: SectionRef? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.value = "";
    }
}

/// Result wrapper for `rawValuesWithSections*`.
pub struct ValuesWithSectionsResult {
    pub items: std.ArrayList(ValueWithSection) = std.ArrayList(ValueWithSection).empty,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.items.items.len) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit(alloc);
    }
}

/// Result wrapper for `section*` lookups.
pub struct SectionRefResult {
    pub section: SectionRef? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Result wrapper for `boolean*` lookups (`Result<Option<bool>>`).
pub struct OptionalBoolResult {
    pub value: bool? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Result wrapper for `integer*` lookups (`Result<Option<i64>>`).
pub struct OptionalI64Result {
    pub value: i64? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Result wrapper for `integers*` lookups (`Result<Option<Vec<i64>>>`).
pub struct OptionalI64ListResult {
    pub found: bool = false,
    pub values: std.ArrayList(i64) = std.ArrayList(i64).empty,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.values.deinit(alloc);
    }
}

/// Result wrapper for `color*` lookups (`Result<Option<Color>>`).
pub struct OptionalColorResult {
    pub value: Color? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Owned git-config path value (with `:(optional)` prefix parsed).
pub struct OwnedConfigPath {
    pub raw_buf: []u8 = "",
    pub path: Path = Path {},

    pub static fn fromOwned(buf: []u8): OwnedConfigPath {
        return OwnedConfigPath {
            raw_buf: buf,
            path: Path.fromBytes(buf),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.raw_buf.len > 0) unsafe { alloc.free(_.raw_buf); }
        _.raw_buf = "";
        _.path = Path {};
    }
}

// ==================== Raw Value Lookups ====================

/// Return the last explicit normalized value and its containing section matching `(section_name, subsection_name, value_name)`
/// whose section passes `filter`.
pub fn rawValueWithSectionFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): ValueWithSectionResult {
    const ids_res = fs.sectionIdsByNameAndSubname(section_name, subsection_name);
    if (!ids_res.isOk()) {
        return ValueWithSectionResult { err: ids_res.err };
    }

    let idx = ids_res.ids.len;
    while (idx > 0) {
        idx -= 1;
        const sid = ids_res.ids[idx];
        const sec = fs.getSectionConst(sid) ?? continue;
        if (!filter(&sec.meta)) continue;

        const imp = sec.body.valueImplicitIn(fs.alloc, fs.backing.items, value_name);
        if (imp.found) {
            if (val := imp.value) {
                return ValueWithSectionResult {
                    value: val,
                    section: SectionRef.fromData(sec, fs.backing.items),
                };
            }
        }
    }

    return ValueWithSectionResult { err: LookupError.keyMissing() };
}

pub fn rawValueWithSectionBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): ValueWithSectionResult {
    return rawValueWithSectionFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn rawValueWithSectionFilter(
    fs: *FileStorage,
    key_str: []const u8,
    filter: MetadataFilterFn,
): ValueWithSectionResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return ValueWithSectionResult {
        err: LookupError.invalidKey("invalid configuration key"),
    };
    return rawValueWithSectionFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn rawValueWithSection(fs: *FileStorage, key_str: []const u8): ValueWithSectionResult {
    return rawValueWithSectionFilter(fs, key_str, acceptAllMeta);
}

pub fn rawValueFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): BytesResult {
    const res = rawValueWithSectionFilterBy(fs, section_name, subsection_name, value_name, filter);
    if (!res.isOk()) return BytesResult { err: res.err };
    return BytesResult { value: res.value };
}

pub fn rawValueBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): BytesResult {
    return rawValueFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn rawValueFilter(
    fs: *FileStorage,
    key_str: []const u8,
    filter: MetadataFilterFn,
): BytesResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return BytesResult {
        err: LookupError.invalidKey("invalid configuration key"),
    };
    return rawValueFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn rawValue(fs: *FileStorage, key_str: []const u8): BytesResult {
    return rawValueFilter(fs, key_str, acceptAllMeta);
}

/// Return all matching normalized values and their containing sections in order of occurrence.
pub fn rawValuesWithSectionsFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): ValuesWithSectionsResult {
    const ids_res = fs.sectionIdsByNameAndSubname(section_name, subsection_name);
    if (!ids_res.isOk()) {
        return ValuesWithSectionsResult { err: ids_res.err };
    }

    let out = ManagedVec<ValueWithSection>.init(fs.alloc);
    for (i of 0..ids_res.ids.len) {
        const sid = ids_res.ids[i];
        const sec = fs.getSectionConst(sid) ?? continue;
        if (!filter(&sec.meta)) continue;

        const sref = SectionRef.fromData(sec, fs.backing.items);
        let vals_opt = sec.body.valuesIn(fs.alloc, fs.backing.items, value_name);
        if (vals_opt == null) {
            for (k of 0..out.items.len) out.items[k].deinit(fs.alloc);
            out.deinit();
            return ValuesWithSectionsResult { err: LookupError.outOfMemory() };
        }
        let vals = vals_opt.?;
        defer vals.deinit(fs.alloc);

        for (j of 0..vals.items.len) {
            out.push(ValueWithSection {
                value: vals.items[j],
                section: sref,
            }) catch {
                for (m of j .. vals.items.len) unsafe { fs.alloc.free(vals.items[m]); }
                for (k of 0..out.items.len) out.items[k].deinit(fs.alloc);
                out.deinit();
                return ValuesWithSectionsResult { err: LookupError.outOfMemory() };
            };
        }
    }

    if (out.items.len == 0) {
        out.deinit();
        return ValuesWithSectionsResult { err: LookupError.keyMissing() };
    }
    return ValuesWithSectionsResult { items: out };
}

pub fn rawValuesWithSectionsBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): ValuesWithSectionsResult {
    return rawValuesWithSectionsFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn rawValuesWithSectionsFilter(
    fs: *FileStorage,
    key_str: []const u8,
    filter: MetadataFilterFn,
): ValuesWithSectionsResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return ValuesWithSectionsResult {
        err: LookupError.invalidKey("invalid configuration key"),
    };
    return rawValuesWithSectionsFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn rawValuesWithSections(fs: *FileStorage, key_str: []const u8): ValuesWithSectionsResult {
    return rawValuesWithSectionsFilter(fs, key_str, acceptAllMeta);
}

pub fn rawValuesFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): BytesListResult {
    let res = rawValuesWithSectionsFilterBy(fs, section_name, subsection_name, value_name, filter);
    if (!res.isOk()) return BytesListResult { err: res.err };
    let out = ManagedVec<[]u8>.init(fs.alloc);
    for (i of 0..res.items.items.len) {
        out.push(res.items.items[i].value) catch {
            for (m of i .. res.items.items.len) unsafe { fs.alloc.free(res.items.items[m].value); }
            res.items.deinit(fs.alloc);
            for (k of 0..out.items.len) unsafe { fs.alloc.free(out.items[k]); }
            out.deinit();
            return BytesListResult { err: LookupError.outOfMemory() };
        };
    }
    res.items.deinit(fs.alloc);
    return BytesListResult { values: out };
}

pub fn rawValuesBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): BytesListResult {
    return rawValuesFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn rawValuesFilter(
    fs: *FileStorage,
    key_str: []const u8,
    filter: MetadataFilterFn,
): BytesListResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return BytesListResult {
        err: LookupError.invalidKey("invalid configuration key"),
    };
    return rawValuesFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn rawValues(fs: *FileStorage, key_str: []const u8): BytesListResult {
    return rawValuesFilter(fs, key_str, acceptAllMeta);
}

// ==================== Comfort Accessors ====================

pub fn stringFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): ([]u8)? {
    const res = rawValueFilterBy(fs, section_name, subsection_name, value_name, filter);
    if (!res.isOk()) return null;
    return res.value;
}

pub fn stringBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): ([]u8)? {
    return stringFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn stringFilter(fs: *FileStorage, key_str: []const u8, filter: MetadataFilterFn): ([]u8)? {
    const key = KeyRef.parseUnvalidated(key_str) ?? return null;
    return stringFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn stringVal(fs: *FileStorage, key_str: []const u8): ([]u8)? {
    return stringFilter(fs, key_str, acceptAllMeta);
}

/// Like `stringFilterBy`, but distinguishes implicit keys without `=` (`found = true, value = null`).
pub fn stringImplicitFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): ImplicitValueResult {
    const ids_res = fs.sectionIdsByNameAndSubname(section_name, subsection_name);
    if (!ids_res.isOk()) return ImplicitValueResult.missing();

    let idx = ids_res.ids.len;
    while (idx > 0) {
        idx -= 1;
        const sid = ids_res.ids[idx];
        const sec = fs.getSectionConst(sid) ?? continue;
        if (!filter(&sec.meta)) continue;
        const imp = sec.body.valueImplicitIn(fs.alloc, fs.backing.items, value_name);
        if (imp.found) return imp;
    }
    return ImplicitValueResult.missing();
}

pub fn stringImplicitBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): ImplicitValueResult {
    return stringImplicitFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn stringImplicitFilter(
    fs: *FileStorage,
    key_str: []const u8,
    filter: MetadataFilterFn,
): ImplicitValueResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return ImplicitValueResult.missing();
    return stringImplicitFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn stringImplicit(fs: *FileStorage, key_str: []const u8): ImplicitValueResult {
    return stringImplicitFilter(fs, key_str, acceptAllMeta);
}

pub fn stringsFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): std.ArrayList([]u8)? {
    const res = rawValuesFilterBy(fs, section_name, subsection_name, value_name, filter);
    if (!res.isOk()) return null;
    return res.values;
}

pub fn stringsBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): std.ArrayList([]u8)? {
    return stringsFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn stringsFilter(fs: *FileStorage, key_str: []const u8, filter: MetadataFilterFn): std.ArrayList([]u8)? {
    const key = KeyRef.parseUnvalidated(key_str) ?? return null;
    return stringsFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn stringsVal(fs: *FileStorage, key_str: []const u8): std.ArrayList([]u8)? {
    return stringsFilter(fs, key_str, acceptAllMeta);
}

/// Look up a boolean value; implicit keys without `=` resolve to `true`.
pub fn booleanFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): OptionalBoolResult {
    let imp = stringImplicitFilterBy(fs, section_name, subsection_name, value_name, filter);
    defer imp.deinit(fs.alloc);
    if (!imp.found) return OptionalBoolResult { value: null };
    if (val := imp.value) {
        const parsed = Boolean.tryFromBytes(val);
        if (!parsed.isOk()) {
            return OptionalBoolResult { err: LookupError.failedConversion(parsed.err.message) };
        }
        return OptionalBoolResult { value: parsed.value.toBool() };
    }
    return OptionalBoolResult { value: true };
}

pub fn booleanBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): OptionalBoolResult {
    return booleanFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn booleanFilter(fs: *FileStorage, key_str: []const u8, filter: MetadataFilterFn): OptionalBoolResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return OptionalBoolResult { value: null };
    return booleanFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn booleanVal(fs: *FileStorage, key_str: []const u8): OptionalBoolResult {
    return booleanFilter(fs, key_str, acceptAllMeta);
}

/// Look up an `i64` integer value (supporting `k`/`m`/`g` suffixes via `gix-config-value`).
pub fn integerFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): OptionalI64Result {
    let raw = rawValueFilterBy(fs, section_name, subsection_name, value_name, filter);
    if (!raw.isOk()) return OptionalI64Result { value: null };
    defer raw.deinit(fs.alloc);

    const parsed = Integer.fromBytesI64(raw.value);
    if (!parsed.isOk()) {
        return OptionalI64Result { err: LookupError.failedConversion(parsed.err.message) };
    }
    return OptionalI64Result { value: parsed.value };
}

pub fn integerBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): OptionalI64Result {
    return integerFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn integerFilter(fs: *FileStorage, key_str: []const u8, filter: MetadataFilterFn): OptionalI64Result {
    const key = KeyRef.parseUnvalidated(key_str) ?? return OptionalI64Result { value: null };
    return integerFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn integerVal(fs: *FileStorage, key_str: []const u8): OptionalI64Result {
    return integerFilter(fs, key_str, acceptAllMeta);
}

/// Look up all `i64` integer values for a multivar key.
pub fn integersFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): OptionalI64ListResult {
    let raw = rawValuesFilterBy(fs, section_name, subsection_name, value_name, filter);
    if (!raw.isOk()) return OptionalI64ListResult { found: false };
    defer raw.deinit(fs.alloc);

    let out = ManagedVec<i64>.init(fs.alloc);
    for (i of 0..raw.values.items.len) {
        const parsed = Integer.fromBytesI64(raw.values.items[i]);
        if (!parsed.isOk()) {
            out.deinit();
            return OptionalI64ListResult { err: LookupError.failedConversion(parsed.err.message) };
        }
        out.push(parsed.value) catch {
            out.deinit();
            return OptionalI64ListResult { err: LookupError.outOfMemory() };
        };
    }
    return OptionalI64ListResult { found: true, values: out };
}

pub fn integersBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): OptionalI64ListResult {
    return integersFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn integersFilter(fs: *FileStorage, key_str: []const u8, filter: MetadataFilterFn): OptionalI64ListResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return OptionalI64ListResult { found: false };
    return integersFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn integersVal(fs: *FileStorage, key_str: []const u8): OptionalI64ListResult {
    return integersFilter(fs, key_str, acceptAllMeta);
}

/// Look up a `gix-config-value` `Path` wrapped with its owned backing buffer.
pub fn pathFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): OwnedConfigPath? {
    const raw = rawValueFilterBy(fs, section_name, subsection_name, value_name, filter);
    if (!raw.isOk()) return null;
    return OwnedConfigPath.fromOwned(raw.value);
}

pub fn pathBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): OwnedConfigPath? {
    return pathFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn pathFilter(fs: *FileStorage, key_str: []const u8, filter: MetadataFilterFn): OwnedConfigPath? {
    const key = KeyRef.parseUnvalidated(key_str) ?? return null;
    return pathFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn pathVal(fs: *FileStorage, key_str: []const u8): OwnedConfigPath? {
    return pathFilter(fs, key_str, acceptAllMeta);
}

/// Look up a `gix-config-value` `Color`.
pub fn colorFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: MetadataFilterFn,
): OptionalColorResult {
    let raw = rawValueFilterBy(fs, section_name, subsection_name, value_name, filter);
    if (!raw.isOk()) return OptionalColorResult { value: null };
    defer raw.deinit(fs.alloc);

    const parsed = Color.tryFromBytes(raw.value);
    if (!parsed.isOk()) {
        return OptionalColorResult { err: LookupError.failedConversion(parsed.err.message) };
    }
    return OptionalColorResult { value: parsed.value };
}

pub fn colorBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): OptionalColorResult {
    return colorFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn colorFilter(fs: *FileStorage, key_str: []const u8, filter: MetadataFilterFn): OptionalColorResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return OptionalColorResult { value: null };
    return colorFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn colorVal(fs: *FileStorage, key_str: []const u8): OptionalColorResult {
    return colorFilter(fs, key_str, acceptAllMeta);
}

// ==================== Section & Structural Read-Only Accessors ====================

/// Return the last immutable section matching `(name, subsection_name)` that passes `filter`.
pub fn sectionFilter(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
    meta_filter: *const fn (*const Metadata) bool,
): SectionRefResult {
    const ids_res = fs.sectionIdsByNameAndSubname(name, subsection_name);
    if (!ids_res.isOk()) return SectionRefResult { err: ids_res.err };

    let idx = ids_res.ids.len;
    while (idx > 0) {
        idx -= 1;
        const sec = fs.getSectionConst(ids_res.ids[idx]) ?? continue;
        if (meta_filter(&sec.meta)) {
            return SectionRefResult { section: SectionRef.fromData(sec, fs.backing.items) };
        }
    }
    return SectionRefResult { section: null };
}

pub fn sectionLookup(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
): SectionRefResult {
    const res = sectionFilter(fs, name, subsection_name, acceptAllMeta);
    if (!res.isOk()) return res;
    if (res.section == null) return SectionRefResult { err: LookupError.sectionMissing() };
    return res;
}

pub fn sectionByKey(fs: *FileStorage, section_key: []const u8): SectionRefResult {
    const sk = SectionKeyRef.parse(section_key) ?? return SectionRefResult {
        err: LookupError.keyMissing(),
    };
    return sectionLookup(fs, sk.section_name, sk.subsection_name);
}

pub fn sectionFilterByKey(
    fs: *FileStorage,
    section_key: []const u8,
    filter: MetadataFilterFn,
): SectionRefResult {
    const sk = SectionKeyRef.parse(section_key) ?? return SectionRefResult {
        err: LookupError.keyMissing(),
    };
    return sectionFilter(fs, sk.section_name, sk.subsection_name, filter);
}

/// Collect all sections matching `name` (ignoring subsections) that pass `filter`, in file order.
pub fn sectionsByNameAndFilter(
    fs: *FileStorage,
    name: []const u8,
    meta_filter: *const fn (*const Metadata) bool,
): std.ArrayList(SectionRef)? {
    let ids = fs.sectionIdsByName(fs.alloc, name) ?? return null;
    defer ids.deinit(fs.alloc);

    let out = std.ArrayList(SectionRef).empty;
    errdefer out.deinit(fs.alloc);
    for (i of 0..ids.items.len) {
        const sec = fs.getSectionConst(ids.items[i]) ?? continue;
        if (meta_filter(&sec.meta)) {
            out.append(fs.alloc, SectionRef.fromData(sec, fs.backing.items)) catch return null;
        }
    }
    return out;
}

pub fn sectionsByName(fs: *FileStorage, name: []const u8): std.ArrayList(SectionRef)? {
    return sectionsByNameAndFilter(fs, name, acceptAllMeta);
}

/// Collect all sections in file order.
pub fn allSections(fs: *FileStorage): std.ArrayList(SectionRef)? {
    let out = std.ArrayList(SectionRef).empty;
    errdefer out.deinit(fs.alloc);
    for (i of 0..fs.section_order.items.len) {
        const sec = fs.getSectionConst(fs.section_order.items[i]) ?? continue;
        out.append(fs.alloc, SectionRef.fromData(sec, fs.backing.items)) catch return null;
    }
    return out;
}

/// Return the total number of key/value entries across all sections.
pub fn numValues(fs: *FileStorage): usize {
    let total: usize = 0;
    for (i of 0..fs.section_order.items.len) {
        const sec = fs.getSectionConst(fs.section_order.items[i]) ?? continue;
        total += sec.body.numValues();
    }
    return total;
}

/// Return true if all sections are void (no events in any section body).
pub fn isVoid(fs: *FileStorage): bool {
    for (i of 0..fs.section_order.items.len) {
        const sec = fs.getSectionConst(fs.section_order.items[i]) ?? continue;
        if (!sec.body.isVoid()) return false;
    }
    return true;
}

/// Collect all frontmatter events as `EventRef` views, or `null` if there are none.
pub fn frontmatterEvents(fs: *FileStorage): std.ArrayList(EventRef)? {
    if (fs.frontmatter_events.items.len == 0) return null;
    let out = std.ArrayList(EventRef).empty;
    errdefer out.deinit(fs.alloc);
    for (i of 0..fs.frontmatter_events.items.len) {
        out.append(fs.alloc, fs.frontmatter_events.items[i].asRefIn(fs.backing.items)) catch return null;
    }
    return out;
}
