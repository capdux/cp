// packages/gix-config/src/file_mutate.cp
// 1:1 port of crates.io/gix-config@0.63.0 `src/file/access/mutate.rs`
// and mutating raw methods in `src/file/access/raw.rs`.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { KeyRef, SectionKeyRef } from "./key.cp";
import {
    LookupError,
    Metadata,
    MetadataFilterFn,
    acceptAllMeta,
    SectionId,
    Index,
    Size,
} from "./lookup.cp";
import { ValueName } from "./value.cp";
import { HeaderData, EventKind } from "./parse_event.cp";
import {
    FileSectionData,
    Section,
    removeSectionIdFromLookup,
    setSectionHeader,
} from "./file_section.cp";
import {
    OptionalBytesResult,
    SectionMut,
    ValueMut,
    EntryData,
    SectionOffsets,
    SectionSlotRef,
    MultiValueMut,
} from "./file_mutable.cp";
import { FileStorage } from "./file_storage.cp";

/// Result wrapper for operations returning a `SectionMut`.
pub struct SectionMutResult {
    pub section: SectionMut? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_) {
        if (_.section != null) {
            _.section.?.deinit();
            _.section = null;
        }
    }
}

/// Result wrapper for operations returning a `ValueMut`.
pub struct ValueMutResult {
    pub value: ValueMut? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_) {
        if (_.value != null) {
            _.value.?.deinit();
            _.value = null;
        }
    }
}

/// Result wrapper for operations returning a `MultiValueMut`.
pub struct MultiValueMutResult {
    pub multi: MultiValueMut? = null,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }

    pub fn deinit(*_) {
        if (_.multi != null) {
            _.multi.?.deinit();
            _.multi = null;
        }
    }
}

// ==================== Section Mutation ====================

/// Return the last mutable section matching `(name, subsection_name)` that passes `filter`.
pub fn sectionMutFilter(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
    filter: *const fn (*const Metadata) bool,
): SectionMutResult {
    const ids_res = fs.sectionIdsByNameAndSubname(name, subsection_name);
    if (!ids_res.isOk()) return SectionMutResult { err: ids_res.err };

    let matched_id: SectionId? = null;
    let idx = ids_res.ids.len;
    while (idx > 0) {
        idx -= 1;
        const sid = ids_res.ids[idx];
        const sec = fs.getSectionConst(sid) ?? continue;
        if (filter(&sec.meta)) {
            matched_id = sid;
            break;
        }
    }
    const sid = matched_id ?? return SectionMutResult { section: null };
    const nl = fs.detectNewlineStyle();
    const sm = fs.sectionMutFromId(sid, nl) ?? return SectionMutResult { err: LookupError.outOfMemory() };
    return SectionMutResult { section: sm };
}

pub fn sectionMut(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
): SectionMutResult {
    const res = sectionMutFilter(fs, name, subsection_name, acceptAllMeta);
    if (!res.isOk()) return res;
    if (res.section == null) return SectionMutResult { err: LookupError.sectionMissing() };
    return res;
}

pub fn sectionMutByKey(fs: *FileStorage, key_str: []const u8): SectionMutResult {
    const sk = SectionKeyRef.parse(key_str) ?? return SectionMutResult {
        err: LookupError.keyMissing(),
    };
    return sectionMut(fs, sk.section_name, sk.subsection_name);
}

pub fn sectionMutFilterByKey(
    fs: *FileStorage,
    key_str: []const u8,
    filter: *const fn (*const Metadata) bool,
): SectionMutResult {
    const sk = SectionKeyRef.parse(key_str) ?? return SectionMutResult {
        err: LookupError.keyMissing(),
    };
    return sectionMutFilter(fs, sk.section_name, sk.subsection_name, filter);
}

pub fn sectionMutById(fs: *FileStorage, id: SectionId): SectionMut? {
    const nl = fs.detectNewlineStyle();
    return fs.sectionMutFromId(id, nl);
}

/// Create a new section with `meta` attached, append a trailing newline, and return its `SectionMut`.
pub fn newSectionWithMeta(
    fs: *FileStorage,
    name: []const u8,
    subsection: ([]const u8)?,
    meta: Metadata,
): SectionMutResult {
    const sec_res = FileSectionData.new(fs.alloc, name, subsection, meta, &fs.backing);
    if (!sec_res.isOk()) return SectionMutResult { err: sec_res.err };

    const sid = fs.pushSectionInternal(sec_res.value) ?? return SectionMutResult {
        err: LookupError.outOfMemory(),
    };
    const nl = fs.detectNewlineStyle();
    let sm = fs.sectionMutFromId(sid, nl) ?? return SectionMutResult {
        err: LookupError.outOfMemory(),
    };
    const nl_err = sm.pushNewline();
    if (nl_err.isErr()) {
        sm.deinit();
        return SectionMutResult { err: nl_err };
    }
    return SectionMutResult { section: sm };
}

/// Create a new section inheriting the file's default metadata.
pub fn newSection(
    fs: *FileStorage,
    name: []const u8,
    subsection: ([]const u8)?,
): SectionMutResult {
    return newSectionWithMeta(fs, name, subsection, fs.meta);
}

/// Return the last mutable section matching `(name, subsection_name)` that passes `filter`, or create a new one.
pub fn sectionMutOrCreateNewFilter(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
    filter: *const fn (*const Metadata) bool,
): SectionMutResult {
    const ids_res = fs.sectionIdsByNameAndSubname(name, subsection_name);
    if (ids_res.isOk()) {
        let idx = ids_res.ids.len;
        while (idx > 0) {
            idx -= 1;
            const sid = ids_res.ids[idx];
            const sec = fs.getSectionConst(sid) ?? continue;
            if (filter(&sec.meta)) {
                const nl = fs.detectNewlineStyle();
                const sm = fs.sectionMutFromId(sid, nl) ?? return SectionMutResult {
                    err: LookupError.outOfMemory(),
                };
                return SectionMutResult { section: sm };
            }
        }
    }
    return newSection(fs, name, subsection_name);
}

pub fn sectionMutOrCreateNew(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
): SectionMutResult {
    return sectionMutOrCreateNewFilter(fs, name, subsection_name, acceptAllMeta);
}

/// Remove the section identified by `id` and return it as a self-contained owned `Section`, or `null`.
pub fn removeSectionById(fs: *FileStorage, id: SectionId): Section? {
    if (id.id >= fs.sections.items.len || !fs.sections.items[id.id].alive) return null;

    const sec_ptr = &fs.sections.items[id.id].data;
    const owned = Section.fromData(fs.alloc, sec_ptr, fs.backing.items) ?? return null;

    const sec_name = sec_ptr.header.name.asSliceIn(fs.backing.items);
    const sub_name = sec_ptr.header.subsectionName(fs.backing.items);
    removeSectionIdFromLookup(fs.alloc, &fs.section_lookup_tree, sec_name, sub_name, id);

    if (pos := fs.sectionOrderPosition(id)) {
        * = fs.section_order.orderedRemove(pos);
    }

    fs.sections.items[id.id].data.deinit(fs.alloc);
    fs.sections.items[id.id].alive = false;
    return owned;
}

/// Remove the last section matching `(name, subsection_name)` that passes `filter`, returning it if found.
pub fn removeSectionFilter(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
    filter: *const fn (*const Metadata) bool,
): Section? {
    const ids_res = fs.sectionIdsByNameAndSubname(name, subsection_name);
    if (!ids_res.isOk()) return null;

    let idx = ids_res.ids.len;
    while (idx > 0) {
        idx -= 1;
        const sid = ids_res.ids[idx];
        const sec = fs.getSectionConst(sid) ?? continue;
        if (filter(&sec.meta)) {
            return removeSectionById(fs, sid);
        }
    }
    return null;
}

pub fn removeSection(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
): Section? {
    return removeSectionFilter(fs, name, subsection_name, acceptAllMeta);
}

/// Append a previously removed or newly constructed owned `Section` into `fs`.
pub fn pushSection(fs: *FileStorage, sec_in: *Section): SectionMutResult {
    const data = sec_in.intoData(fs.alloc, &fs.backing) ?? return SectionMutResult {
        err: LookupError.spanOverflow(),
    };
    const sid = fs.pushSectionInternal(data) ?? return SectionMutResult {
        err: LookupError.outOfMemory(),
    };
    const nl = fs.detectNewlineStyle();
    const sm = fs.sectionMutFromId(sid, nl) ?? return SectionMutResult {
        err: LookupError.outOfMemory(),
    };
    return SectionMutResult { section: sm };
}

/// Rename all sections matching `(name, subsection_name)` that pass `filter`.
pub fn renameSectionFilter(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
    new_name: []const u8,
    new_subsection_name: ([]const u8)?,
    filter: *const fn (*const Metadata) bool,
): LookupError {
    const ids_res = fs.sectionIdsByNameAndSubname(name, subsection_name);
    if (!ids_res.isOk()) return ids_res.err;

    let matched = std.ArrayList(SectionId).empty;
    defer matched.deinit(fs.alloc);
    for (i of 0..ids_res.ids.len) {
        const sid = ids_res.ids[i];
        const sec = fs.getSectionConst(sid) ?? continue;
        if (filter(&sec.meta)) {
            matched.append(fs.alloc, sid) catch return LookupError.outOfMemory();
        }
    }
    if (matched.items.len == 0) {
        return LookupError.keyMissing();
    }

    const template_res = HeaderData.newIn(fs.alloc, new_name, new_subsection_name, &fs.backing);
    if (!template_res.isOk()) return template_res.err;
    let template_hdr = template_res.value;
    defer template_hdr.deinit(fs.alloc);

    for (i of 0..matched.items.len) {
        const sid = matched.items[i];
        const sec = fs.getSectionMut(sid) ?? continue;
        const hdr_clone = template_hdr.clone(fs.alloc) ?? return LookupError.outOfMemory();
        if (!setSectionHeader(fs.alloc, sec, fs.backing.items, &fs.section_lookup_tree, fs.section_order.items, hdr_clone)) {
            return LookupError.outOfMemory();
        }
    }
    return LookupError.none();
}

pub fn renameSection(
    fs: *FileStorage,
    name: []const u8,
    subsection_name: ([]const u8)?,
    new_name: []const u8,
    new_subsection_name: ([]const u8)?,
): LookupError {
    return renameSectionFilter(fs, name, subsection_name, new_name, new_subsection_name, acceptAllMeta);
}

// ==================== Raw Value Mutation ====================

/// Return a `ValueMut` for the last occurrence of `(section_name, subsection_name, value_name)` passing `filter`.
pub fn rawValueMutFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: *const fn (*const Metadata) bool,
): ValueMutResult {
    const ids_res = fs.sectionIdsByNameAndSubname(section_name, subsection_name);
    if (!ids_res.isOk()) return ValueMutResult { err: ids_res.err };

    const key_res = ValueName.tryFromOwned(fs.alloc, value_name);
    if (!key_res.isOk()) return ValueMutResult { err: key_res.err };
    let key = key_res.value;

    let idx = ids_res.ids.len;
    while (idx > 0) {
        idx -= 1;
        const sid = ids_res.ids[idx];
        const sec = fs.getSectionConst(sid) ?? continue;
        if (!filter(&sec.meta)) continue;

        let match_index: usize = 0;
        let match_size: usize = 0;
        let found_key = false;
        const events = sec.body.events.items;
        let i: usize = 0;
        while (i < events.len) : (i += 1) {
            const ev = &events[i];
            switch (ev.kind) {
                .SectionValueName => {
                    if (eqIgnoreCase(ev.span.asSliceIn(fs.backing.items), key.asStr())) {
                        found_key = true;
                        match_index = i;
                        match_size = 1;
                    }
                },
                .Newline, .Whitespace, .ValueNotDone, .KeyValueSeparator => {
                    if (found_key) match_size += 1;
                },
                .ValueDone, .Value => {
                    if (found_key) {
                        found_key = false;
                        match_size += 1;
                    }
                },
                else => {},
            }
        }

        if (match_size == 0) continue;

        const nl = fs.detectNewlineStyle();
        const sm_opt = fs.sectionMutFromId(sid, nl);
        if (sm_opt == null) {
            key.deinit(fs.alloc);
            return ValueMutResult { err: LookupError.outOfMemory() };
        }
        return ValueMutResult {
            value: ValueMut {
                section: sm_opt.?,
                key: key,
                index: Index.init(match_index),
                size: Size.init(match_size),
            },
        };
    }

    key.deinit(fs.alloc);
    return ValueMutResult { err: LookupError.keyMissing() };
}

pub fn rawValueMutBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): ValueMutResult {
    return rawValueMutFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn rawValueMutFilter(
    fs: *FileStorage,
    key_str: []const u8,
    filter: *const fn (*const Metadata) bool,
): ValueMutResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return ValueMutResult {
        err: LookupError.invalidKey("invalid configuration key"),
    };
    return rawValueMutFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn rawValueMut(fs: *FileStorage, key_str: []const u8): ValueMutResult {
    return rawValueMutFilter(fs, key_str, acceptAllMeta);
}

/// Return a `MultiValueMut` for all occurrences of `(section_name, subsection_name, value_name)` passing `filter`.
pub fn rawValuesMutFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    filter: *const fn (*const Metadata) bool,
): MultiValueMutResult {
    const ids_res = fs.sectionIdsByNameAndSubname(section_name, subsection_name);
    if (!ids_res.isOk()) return MultiValueMutResult { err: ids_res.err };

    const key_res = ValueName.tryFromOwned(fs.alloc, value_name);
    if (!key_res.isOk()) return MultiValueMutResult { err: key_res.err };
    let key = key_res.value;

    let section_refs = std.ArrayList(SectionSlotRef).empty;
    let entries = std.ArrayList(EntryData).empty;
    let offsets = std.ArrayList(SectionOffsets).empty;

    for (k of 0..ids_res.ids.len) {
        const sid = ids_res.ids[k];
        const sec_ptr = fs.getSectionMut(sid) ?? continue;
        if (!filter(&sec_ptr.meta)) continue;

        section_refs.append(fs.alloc, SectionSlotRef { id: sid, data: sec_ptr }) catch {
            key.deinit(fs.alloc);
            section_refs.deinit(fs.alloc);
            entries.deinit(fs.alloc);
            for (m of 0..offsets.items.len) offsets.items[m].deinit(fs.alloc);
            offsets.deinit(fs.alloc);
            return MultiValueMutResult { err: LookupError.outOfMemory() };
        };

        let last_boundary: usize = 0;
        let expect_value = false;
        let offset_list = std.ArrayList(usize).empty;
        let offset_index: usize = 0;
        const events = sec_ptr.body.events.items;

        let i: usize = 0;
        while (i < events.len) : (i += 1) {
            const ev = &events[i];
            switch (ev.kind) {
                .SectionValueName => {
                    if (eqIgnoreCase(ev.span.asSliceIn(fs.backing.items), key.asStr())) {
                        expect_value = true;
                        offset_list.append(fs.alloc, i - last_boundary) catch {
                            offset_list.deinit(fs.alloc);
                            key.deinit(fs.alloc);
                            section_refs.deinit(fs.alloc);
                            entries.deinit(fs.alloc);
                            for (m of 0..offsets.items.len) offsets.items[m].deinit(fs.alloc);
                            offsets.deinit(fs.alloc);
                            return MultiValueMutResult { err: LookupError.outOfMemory() };
                        };
                        offset_index += 1;
                        last_boundary = i;
                    }
                },
                .Value, .ValueDone => {
                    if (expect_value) {
                        expect_value = false;
                        entries.append(fs.alloc, EntryData {
                            section_id: sid,
                            offset_index: offset_index,
                        }) catch {
                            offset_list.deinit(fs.alloc);
                            key.deinit(fs.alloc);
                            section_refs.deinit(fs.alloc);
                            entries.deinit(fs.alloc);
                            for (m of 0..offsets.items.len) offsets.items[m].deinit(fs.alloc);
                            offsets.deinit(fs.alloc);
                            return MultiValueMutResult { err: LookupError.outOfMemory() };
                        };
                        offset_list.append(fs.alloc, i - last_boundary + 1) catch {
                            offset_list.deinit(fs.alloc);
                            key.deinit(fs.alloc);
                            section_refs.deinit(fs.alloc);
                            entries.deinit(fs.alloc);
                            for (m of 0..offsets.items.len) offsets.items[m].deinit(fs.alloc);
                            offsets.deinit(fs.alloc);
                            return MultiValueMutResult { err: LookupError.outOfMemory() };
                        };
                        offset_index += 1;
                        last_boundary = i + 1;
                    }
                },
                else => {},
            }
        }

        offsets.append(fs.alloc, SectionOffsets {
            section_id: sid,
            sizes: offset_list,
        }) catch {
            offset_list.deinit(fs.alloc);
            key.deinit(fs.alloc);
            section_refs.deinit(fs.alloc);
            entries.deinit(fs.alloc);
            for (m of 0..offsets.items.len) offsets.items[m].deinit(fs.alloc);
            offsets.deinit(fs.alloc);
            return MultiValueMutResult { err: LookupError.outOfMemory() };
        };
    }

    if (entries.items.len == 0) {
        key.deinit(fs.alloc);
        section_refs.deinit(fs.alloc);
        entries.deinit(fs.alloc);
        for (m of 0..offsets.items.len) offsets.items[m].deinit(fs.alloc);
        offsets.deinit(fs.alloc);
        return MultiValueMutResult { err: LookupError.keyMissing() };
    }

    return MultiValueMutResult {
        multi: MultiValueMut {
            alloc: fs.alloc,
            section_refs: section_refs,
            backing: &fs.backing,
            key: key,
            entries: entries,
            offsets: offsets,
        },
    };
}

pub fn rawValuesMutBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
): MultiValueMutResult {
    return rawValuesMutFilterBy(fs, section_name, subsection_name, value_name, acceptAllMeta);
}

pub fn rawValuesMutFilter(
    fs: *FileStorage,
    key_str: []const u8,
    filter: *const fn (*const Metadata) bool,
): MultiValueMutResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return MultiValueMutResult {
        err: LookupError.invalidKey("invalid configuration key"),
    };
    return rawValuesMutFilterBy(fs, key.section_name, key.subsection_name, key.value_name, filter);
}

pub fn rawValuesMut(fs: *FileStorage, key_str: []const u8): MultiValueMutResult {
    return rawValuesMutFilter(fs, key_str, acceptAllMeta);
}

/// Set an existing key's value (fails if section or key does not exist).
pub fn setExistingRawValueBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    new_value: []const u8,
): LookupError {
    let vm_res = rawValueMutBy(fs, section_name, subsection_name, value_name);
    if (!vm_res.isOk()) return vm_res.err;
    defer vm_res.deinit();
    return vm_res.value.?.set(new_value);
}

pub fn setExistingRawValue(fs: *FileStorage, key_str: []const u8, new_value: []const u8): LookupError {
    const key = KeyRef.parseUnvalidated(key_str) ?? return LookupError.invalidKey("invalid configuration key");
    return setExistingRawValueBy(fs, key.section_name, key.subsection_name, key.value_name, new_value);
}

/// Set a value, creating the section/key if necessary, or replacing the last existing value in sections passing `filter`.
pub fn setRawValueFilterBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    new_value: []const u8,
    filter: *const fn (*const Metadata) bool,
): OptionalBytesResult {
    let sm_res = sectionMutOrCreateNewFilter(fs, section_name, subsection_name, filter);
    if (!sm_res.isOk()) return OptionalBytesResult { err: sm_res.err };
    defer sm_res.deinit();
    return sm_res.section.?.set(value_name, new_value);
}

pub fn setRawValueBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    new_value: []const u8,
): OptionalBytesResult {
    return setRawValueFilterBy(fs, section_name, subsection_name, value_name, new_value, acceptAllMeta);
}

pub fn setRawValueFilter(
    fs: *FileStorage,
    key_str: []const u8,
    new_value: []const u8,
    filter: *const fn (*const Metadata) bool,
): OptionalBytesResult {
    const key = KeyRef.parseUnvalidated(key_str) ?? return OptionalBytesResult {
        err: LookupError.invalidKey("invalid configuration key"),
    };
    return setRawValueFilterBy(fs, key.section_name, key.subsection_name, key.value_name, new_value, filter);
}

pub fn setRawValue(fs: *FileStorage, key_str: []const u8, new_value: []const u8): OptionalBytesResult {
    return setRawValueFilter(fs, key_str, new_value, acceptAllMeta);
}

/// Replace existing multivar values with `new_values` (zip semantics).
pub fn setExistingRawMultiValueBy(
    fs: *FileStorage,
    section_name: []const u8,
    subsection_name: ([]const u8)?,
    value_name: []const u8,
    new_values: []const []const u8,
): LookupError {
    let m_res = rawValuesMutBy(fs, section_name, subsection_name, value_name);
    if (!m_res.isOk()) return m_res.err;
    defer m_res.deinit();
    return m_res.multi.?.setValues(new_values);
}

pub fn setExistingRawMultiValue(
    fs: *FileStorage,
    key_str: []const u8,
    new_values: []const []const u8,
): LookupError {
    const key = KeyRef.parseUnvalidated(key_str) ?? return LookupError.invalidKey("invalid configuration key");
    return setExistingRawMultiValueBy(fs, key.section_name, key.subsection_name, key.value_name, new_values);
}
