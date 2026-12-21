// packages/gix-config/src/file_storage.cp
// Core backing storage, section lookup indexing, serialization (`write_to`), semantic equality (`eql`),
// and file appending (`append` / `append_or_insert`) for `File`.
// 1:1 port of crates.io/gix-config@0.63.0 `src/types.rs` (`File`), `src/file/util.rs`,
// `src/file/write.rs`, `src/file/impls.rs`, and `append_or_insert` from `src/file/access/mutate.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { strEq, eqIgnoreCase, startsWith } from "cap:ascii";
import { LookupError, Metadata, SectionId } from "./lookup.cp";
import { normalize } from "./value.cp";
import { Span, EventKind, ParseEvent, EventRef } from "./parse_event.cp";
import {
    FileSectionData,
    SectionRef,
    SubsectionBucket,
    SectionLookup,
    endsWithNewline,
    extractNewline,
    platformNewline,
    findLookupIndex,
    getOrCreateLookup,
    insertIdInOrder,
} from "./file_section.cp";
import { LookupMut, SectionMut } from "./file_mutable.cp";

/// Filter callback for `File.writeToFilter()`.
pub type SectionFilterFn = *const fn (*const SectionRef) bool;

/// Default filter accepting all sections.
pub fn acceptAllSections(sec: *const SectionRef): bool {
    * = sec;
    return true;
}

/// Frontmatter events attached after a specific section when another `File` is appended.
pub struct PostMatterEntry {
    pub section_id: SectionId,
    pub events: std.ArrayList(ParseEvent) = std.ArrayList(ParseEvent).empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.events.items.len) {
            _.events.items[i].deinit(alloc);
        }
        _.events.deinit(alloc);
    }
}

/// Slot in `FileStorage.sections`, indexed directly by `SectionId.id` for O(1) lookup.
pub struct SectionSlot {
    pub alive: bool = false,
    pub data: FileSectionData = FileSectionData {},
}

const EMPTY_SECTION_IDS: [0]SectionId = [];

/// Result of looking up section IDs by `(section_name, subsection_name)`.
pub struct SectionIdsResult {
    pub ids: []const SectionId = &EMPTY_SECTION_IDS,
    pub err: LookupError = LookupError.none(),

    pub fn isOk(): bool {
        return _.err.isOk();
    }
}

/// Core internal state of a `gix-config` `File`.
pub struct FileStorage {
    pub alloc: std.mem.Allocator,
    /// Append-only backing buffer for parsed and generated event payload spans.
    pub backing: std.ArrayList(u8) = std.ArrayList(u8).empty,
    /// Events occurring before the first section.
    pub frontmatter_events: std.ArrayList(ParseEvent) = std.ArrayList(ParseEvent).empty,
    /// Frontmatter events placed after a specific section when files are appended/included.
    pub frontmatter_post_section: std.ArrayList(PostMatterEntry) = std.ArrayList(PostMatterEntry).empty,
    /// Case-insensitive section name -> section IDs (split into without-subsection / by-subsection).
    pub section_lookup_tree: std.ArrayList(SectionLookup) = std.ArrayList(SectionLookup).empty,
    /// Section table indexed directly by `SectionId.id`.
    pub sections: std.ArrayList(SectionSlot) = std.ArrayList(SectionSlot).empty,
    /// Monotonically increasing counter for assigning unique `SectionId`s.
    pub next_section_id: usize = 0,
    /// Output ordering of live `SectionId`s.
    pub section_order: std.ArrayList(SectionId) = std.ArrayList(SectionId).empty,
    /// Default metadata attached to newly created sections.
    pub meta: Metadata = Metadata.api(),

    /// Create an empty `FileStorage` with the given `meta`.
    pub static fn new(alloc: std.mem.Allocator, meta: Metadata): FileStorage {
        const cloned_meta = meta.clone(alloc) ?? Metadata.api();
        return FileStorage {
            alloc: alloc,
            meta: cloned_meta,
        };
    }

    /// Create an empty `FileStorage` with `Metadata.api()`.
    pub static fn defaultStorage(alloc: std.mem.Allocator): FileStorage {
        return FileStorage.new(alloc, Metadata.api());
    }

    /// Release all heap memory owned by this `FileStorage` (idempotent).
    pub fn deinit(*_) {
        _.backing.deinit(_.alloc);
        _.backing = std.ArrayList(u8).empty;
        for (i of 0.._.frontmatter_events.items.len) {
            _.frontmatter_events.items[i].deinit(_.alloc);
        }
        _.frontmatter_events.deinit(_.alloc);
        _.frontmatter_events = std.ArrayList(ParseEvent).empty;
        for (i of 0.._.frontmatter_post_section.items.len) {
            _.frontmatter_post_section.items[i].deinit(_.alloc);
        }
        _.frontmatter_post_section.deinit(_.alloc);
        _.frontmatter_post_section = std.ArrayList(PostMatterEntry).empty;
        for (i of 0.._.section_lookup_tree.items.len) {
            _.section_lookup_tree.items[i].deinit(_.alloc);
        }
        _.section_lookup_tree.deinit(_.alloc);
        _.section_lookup_tree = std.ArrayList(SectionLookup).empty;
        for (i of 0.._.sections.items.len) {
            if (_.sections.items[i].alive) {
                _.sections.items[i].data.deinit(_.alloc);
            }
        }
        _.sections.deinit(_.alloc);
        _.sections = std.ArrayList(SectionSlot).empty;
        _.section_order.deinit(_.alloc);
        _.section_order = std.ArrayList(SectionId).empty;
        _.meta.deinit(_.alloc);
        _.meta = Metadata.api();
    }

    /// Allocate the next unique `SectionId`.
    pub fn allocateSectionId(*_): SectionId {
        const id = SectionId.init(_.next_section_id);
        _.next_section_id += 1;
        return id;
    }

    /// Retrieve an immutable pointer to live section `id`, or `null`.
    pub fn getSectionConst(*_, id: SectionId): (*const FileSectionData)? {
        if (id.id >= _.sections.items.len) return null;
        if (!_.sections.items[id.id].alive) return null;
        return &_.sections.items[id.id].data;
    }

    /// Retrieve a mutable pointer to live section `id`, or `null`.
    pub fn getSectionMut(*_, id: SectionId): (*FileSectionData)? {
        if (id.id >= _.sections.items.len) return null;
        if (!_.sections.items[id.id].alive) return null;
        return &_.sections.items[id.id].data;
    }

    /// Return the position of `id` in `section_order`, or `null`.
    pub fn sectionOrderPosition(id: SectionId): usize? {
        let i: usize = 0;
        while (i < _.section_order.items.len) : (i += 1) {
            if (_.section_order.items[i].id == id.id) return i;
        }
        return null;
    }

    /// Append `section` to the end of this storage and update lookup structures.
    pub fn pushSectionInternal(*_, section_in: FileSectionData): SectionId? {
        const new_id = _.allocateSectionId();
        const sec = FileSectionData {
            header: section_in.header,
            body: section_in.body,
            meta: section_in.meta,
            id: new_id,
        };

        const sec_name = sec.header.name.asSliceIn(_.backing.items);
        const sub_name = sec.header.subsectionName(_.backing.items);

        // Ensure slot exists at `new_id.id`
        while (_.sections.items.len <= new_id.id) {
            _.sections.append(_.alloc, SectionSlot { alive: false }) catch return null;
        }
        _.sections.items[new_id.id] = SectionSlot { alive: true, data: sec };

        let lookup = getOrCreateLookup(_.alloc, &_.section_lookup_tree, sec_name) ?? return null;
        if (sub := sub_name) {
            if (bucket := lookup.findSubsection(sub)) {
                bucket.ids.push(new_id) catch return null;
            } else {
                const sub_owned = unsafe { _.alloc.dupe(u8, sub) } catch return null;
                let ids = ManagedVec<SectionId>.init(_.alloc);
                ids.push(new_id) catch {
                    unsafe { _.alloc.free(sub_owned); }
                    ids.deinit();
                    return null;
                };
                lookup.by_subsection.append(_.alloc, SubsectionBucket { name: sub_owned, ids: ids }) catch {
                    unsafe { _.alloc.free(sub_owned); }
                    ids.deinit();
                    return null;
                };
            }
        } else {
            lookup.without_subsection.append(_.alloc, new_id) catch return null;
        }

        _.section_order.append(_.alloc, new_id) catch return null;
        return new_id;
    }

    /// Insert `section` immediately after `before` in `section_order`, preserving lookup order.
    pub fn insertSectionAfter(*_, section_in: FileSectionData, before: SectionId): SectionId? {
        const before_order = _.sectionOrderPosition(before) ?? return _.pushSectionInternal(section_in);
        const new_id = _.allocateSectionId();
        const sec = FileSectionData {
            header: section_in.header,
            body: section_in.body,
            meta: section_in.meta,
            id: new_id,
        };

        const sec_name = sec.header.name.asSliceIn(_.backing.items);
        const sub_name = sec.header.subsectionName(_.backing.items);

        while (_.sections.items.len <= new_id.id) {
            _.sections.append(_.alloc, SectionSlot { alive: false }) catch return null;
        }
        _.sections.items[new_id.id] = SectionSlot { alive: true, data: sec };

        _.section_order.insert(_.alloc, before_order + 1, new_id) catch return null;

        const order = before_order + 1;
        const earlier = _.section_order.items[0..order];
        let lookup = getOrCreateLookup(_.alloc, &_.section_lookup_tree, sec_name) ?? return null;
        if (sub := sub_name) {
            if (bucket := lookup.findSubsection(sub)) {
                if (!insertIdInOrder(_.alloc, &bucket.ids, earlier, new_id)) return null;
            } else {
                const sub_owned = unsafe { _.alloc.dupe(u8, sub) } catch return null;
                let ids = ManagedVec<SectionId>.init(_.alloc);
                ids.push(new_id) catch {
                    unsafe { _.alloc.free(sub_owned); }
                    ids.deinit();
                    return null;
                };
                lookup.by_subsection.append(_.alloc, SubsectionBucket { name: sub_owned, ids: ids }) catch {
                    unsafe { _.alloc.free(sub_owned); }
                    ids.deinit();
                    return null;
                };
            }
        } else {
            if (!insertIdInOrder(_.alloc, &lookup.without_subsection, earlier, new_id)) return null;
        }

        return new_id;
    }

    /// Look up all `SectionId`s matching `(section_name, subsection_name)` in file order.
    pub fn sectionIdsByNameAndSubname(
        *_,
        section_name: []const u8,
        subsection_name: ([]const u8)?,
    ): SectionIdsResult {
        const idx = findLookupIndex(_.section_lookup_tree.items, section_name) ?? return SectionIdsResult {
            err: LookupError.sectionMissing(),
        };
        let lookup = &_.section_lookup_tree.items[idx];
        if (sub := subsection_name) {
            const bucket = lookup.findSubsectionConst(sub) ?? return SectionIdsResult {
                err: LookupError.subsectionMissing(),
            };
            return SectionIdsResult { ids: bucket.ids.items };
        }
        if (lookup.without_subsection.items.len == 0) {
            return SectionIdsResult { err: LookupError.subsectionMissing() };
        }
        return SectionIdsResult { ids: lookup.without_subsection.items };
    }

    /// Collect all `SectionId`s matching `section_name` (ignoring subsections) in file order.
    pub fn sectionIdsByName(alloc: std.mem.Allocator, section_name: []const u8): std.ArrayList(SectionId)? {
        const idx = findLookupIndex(_.section_lookup_tree.items, section_name) ?? return null;
        const lookup = &_.section_lookup_tree.items[idx];

        let matched = std.ArrayList(SectionId).empty;
        defer matched.deinit(alloc);
        matched.appendSlice(alloc, lookup.without_subsection.items) catch return null;
        for (i of 0..lookup.by_subsection.items.len) {
            matched.appendSlice(alloc, lookup.by_subsection.items[i].ids.items) catch return null;
        }

        let ordered = std.ArrayList(SectionId).empty;
        errdefer ordered.deinit(alloc);
        for (i of 0.._.section_order.items.len) {
            const cid = _.section_order.items[i];
            for (j of 0..matched.items.len) {
                if (matched.items[j].id == cid.id) {
                    ordered.append(alloc, cid) catch return null;
                    break;
                }
            }
        }
        return ordered;
    }

    /// Create a `SectionMut` for live section `id`.
    pub fn sectionMutFromId(*_, id: SectionId, newline: []const u8): SectionMut? {
        const sec = _.getSectionMut(id) ?? return null;
        const lkp = LookupMut {
            tree: &_.section_lookup_tree,
            order: _.section_order.items,
        };
        return SectionMut.new(_.alloc, sec, &_.backing, lkp, newline);
    }

    /// Detect the newline style used in this file, falling back to `platformNewline()`.
    pub fn detectNewlineStyle(*_): []const u8 {
        for (i of 0.._.frontmatter_events.items.len) {
            if (nl := extractNewline(&_.frontmatter_events.items[i], _.backing.items)) {
                return nl;
            }
        }
        for (i of 0.._.section_order.items.len) {
            const id = _.section_order.items[i];
            if (sec := _.getSectionConst(id)) {
                if (nl := sec.body.detectNewlineStyleIn(_.backing.items)) {
                    return nl;
                }
            }
        }
        return platformNewline();
    }

    /// Find post-matter events attached after `section_id`, if any.
    pub fn findPostMatterConst(section_id: SectionId): ([]const ParseEvent)? {
        for (i of 0.._.frontmatter_post_section.items.len) {
            if (_.frontmatter_post_section.items[i].section_id.id == section_id.id) {
                return _.frontmatter_post_section.items[i].events.items;
            }
        }
        return null;
    }

    fn getOrCreatePostMatter(*_, section_id: SectionId): (*std.ArrayList(ParseEvent))? {
        for (i of 0.._.frontmatter_post_section.items.len) {
            if (_.frontmatter_post_section.items[i].section_id.id == section_id.id) {
                return &_.frontmatter_post_section.items[i].events;
            }
        }
        _.frontmatter_post_section.append(_.alloc, PostMatterEntry {
            section_id: section_id,
            events: std.ArrayList(ParseEvent).empty,
        }) catch return null;
        return &_.frontmatter_post_section.items[_.frontmatter_post_section.items.len - 1].events;
    }

    fn takePostMatter(*_, section_id: SectionId): std.ArrayList(ParseEvent)? {
        let i: usize = 0;
        while (i < _.frontmatter_post_section.items.len) : (i += 1) {
            if (_.frontmatter_post_section.items[i].section_id.id == section_id.id) {
                const entry = _.frontmatter_post_section.orderedRemove(i);
                return entry.events;
            }
        }
        return null;
    }

    /// Serialize this file into `out`, writing only sections passing `filter`.
    pub fn writeToFilter(
        *_,
        alloc: std.mem.Allocator,
        out: *std.ArrayList(u8),
        filter: SectionFilterFn,
    ): bool {
        const nl = _.detectNewlineStyle();

        // Frontmatter
        for (i of 0.._.frontmatter_events.items.len) {
            if (!_.frontmatter_events.items[i].writeToIn(alloc, _.backing.items, out)) return false;
        }
        if (!endsWithNewline(_.frontmatter_events.items, _.backing.items, nl, true)) {
            let any_passing = false;
            for (i of 0.._.section_order.items.len) {
                if (sec := _.getSectionConst(_.section_order.items[i])) {
                    const sref = SectionRef.fromData(sec, _.backing.items);
                    if (filter(&sref)) {
                        any_passing = true;
                        break;
                    }
                }
            }
            if (any_passing) {
                out.appendSlice(alloc, nl) catch return false;
            }
        }

        // Sections
        let prev_ended_with_nl = true;
        for (i of 0.._.section_order.items.len) {
            const sid = _.section_order.items[i];
            if (!prev_ended_with_nl) {
                out.appendSlice(alloc, nl) catch return false;
            }
            const sec = _.getSectionConst(sid) ?? continue;
            const sref = SectionRef.fromData(sec, _.backing.items);
            if (!filter(&sref)) continue;

            if (!sref.writeToWithNewline(alloc, out, nl)) return false;
            prev_ended_with_nl = endsWithNewline(sec.body.events.items, _.backing.items, nl, false);

            if (post := _.findPostMatterConst(sid)) {
                if (!prev_ended_with_nl) {
                    out.appendSlice(alloc, nl) catch return false;
                }
                for (j of 0..post.len) {
                    if (!post[j].writeToIn(alloc, _.backing.items, out)) return false;
                }
                prev_ended_with_nl = endsWithNewline(post, _.backing.items, nl, prev_ended_with_nl);
            }
        }

        if (!prev_ended_with_nl) {
            out.appendSlice(alloc, nl) catch return false;
        }
        return true;
    }

    /// Serialize this entire file into `out`.
    pub fn writeTo(*_, alloc: std.mem.Allocator, out: *std.ArrayList(u8)): bool {
        return _.writeToFilter(alloc, out, acceptAllSections);
    }

    /// Serialize this entire file into an owned byte string.
    pub fn toBstring(*_, alloc: std.mem.Allocator): ([]u8)? {
        let buf = std.ArrayList(u8).empty;
        errdefer buf.deinit(alloc);
        if (!_.writeTo(alloc, &buf)) return null;
        return buf.toOwnedSlice(alloc) catch null;
    }

    /// Shift all spans in this file forward by `offset`.
    pub fn rebaseEvents(*_, offset: usize): bool {
        for (i of 0.._.frontmatter_events.items.len) {
            if (!_.frontmatter_events.items[i].rebase(offset)) return false;
        }
        for (i of 0.._.frontmatter_post_section.items.len) {
            let evs = &_.frontmatter_post_section.items[i].events;
            for (j of 0..evs.items.len) {
                if (!evs.items[j].rebase(offset)) return false;
            }
        }
        for (i of 0.._.sections.items.len) {
            if (!_.sections.items[i].alive) continue;
            let sec = &_.sections.items[i].data;
            if (!sec.header.rebase(offset)) return false;
            for (j of 0..sec.body.events.items.len) {
                if (!sec.body.events.items[j].rebase(offset)) return false;
            }
        }
        return true;
    }

    /// Append `other` to the end of `self` (or insert right after `insert_after`), consuming `other`.
    pub fn appendOrInsert(*_, other: *FileStorage, insert_after_in: SectionId?): LookupError {
        let insert_after = insert_after_in;
        const nl = _.detectNewlineStyle();

        let our_last_section: SectionId? = insert_after;
        if (our_last_section == null && _.next_section_id != 0) {
            our_last_section = SectionId.init(_.next_section_id - 1);
        }

        let needs_separator = false;
        if (other.frontmatter_events.items.len > 0) {
            let lhs_ends_with_nl = true;
            if (last_id := our_last_section) {
                if (post := _.findPostMatterConst(last_id)) {
                    lhs_ends_with_nl = endsWithNewline(post, _.backing.items, nl, true);
                }
            } else {
                lhs_ends_with_nl = endsWithNewline(_.frontmatter_events.items, _.backing.items, nl, true);
            }
            const rhs_starts_with_nl = startsWith(
                other.frontmatter_events.items[0].toBstrLossyIn(other.backing.items),
                nl,
            );
            needs_separator = !lhs_ends_with_nl && !rhs_starts_with_nl;
        }

        let sep_event: ParseEvent? = null;
        if (needs_separator) {
            const sep_span_opt = Span.append(_.alloc, &_.backing, nl);
            if (sep_span_opt == null) {
                other.deinit();
                return LookupError.spanOverflow();
            }
            sep_event = ParseEvent.makeNewline(sep_span_opt.?);
        }

        const base_offset = _.backing.items.len;
        if (!other.rebaseEvents(base_offset)) {
            other.deinit();
            return LookupError.spanOverflow();
        }
        _.backing.appendSlice(_.alloc, other.backing.items) catch {
            other.deinit();
            return LookupError.outOfMemory();
        };

        // Move sections from `other` into `self`
        for (i of 0..other.section_order.items.len) {
            const oid = other.section_order.items[i];
            if (oid.id >= other.sections.items.len || !other.sections.items[oid.id].alive) continue;
            const sec_data = other.sections.items[oid.id].data;
            other.sections.items[oid.id].alive = false;

            let new_id_opt: SectionId? = null;
            if (after_id := insert_after) {
                new_id_opt = _.insertSectionAfter(sec_data, after_id);
                insert_after = new_id_opt;
            } else {
                new_id_opt = _.pushSectionInternal(sec_data);
            }
            if (new_id_opt == null) {
                other.deinit();
                return LookupError.outOfMemory();
            }
            const new_id = new_id_opt.?;

            if (post := other.takePostMatter(oid)) {
                _.frontmatter_post_section.append(_.alloc, PostMatterEntry {
                    section_id: new_id,
                    events: post,
                }) catch {
                    other.deinit();
                    return LookupError.outOfMemory();
                };
            }
        }

        // Move other's frontmatter events
        if (other.frontmatter_events.items.len > 0) {
            if (last_id := our_last_section) {
                const target_opt = _.getOrCreatePostMatter(last_id);
                if (target_opt == null) {
                    other.deinit();
                    return LookupError.outOfMemory();
                }
                const target = target_opt.?;
                if (sep := sep_event) {
                    target.append(_.alloc, sep) catch {
                        other.deinit();
                        return LookupError.outOfMemory();
                    };
                }
                target.appendSlice(_.alloc, other.frontmatter_events.items) catch {
                    other.deinit();
                    return LookupError.outOfMemory();
                };
                other.frontmatter_events.clearRetainingCapacity();
            } else {
                if (sep := sep_event) {
                    _.frontmatter_events.append(_.alloc, sep) catch {
                        other.deinit();
                        return LookupError.outOfMemory();
                    };
                }
                _.frontmatter_events.appendSlice(_.alloc, other.frontmatter_events.items) catch {
                    other.deinit();
                    return LookupError.outOfMemory();
                };
                other.frontmatter_events.clearRetainingCapacity();
            }
        }

        other.deinit();
        return LookupError.none();
    }

    /// Semantic equality between two `FileStorage` instances (ignores whitespace and comments;
    /// compares section order, case-insensitive section/key names, case-sensitive subsections, and normalized values).
    pub fn eql(*_, other: *FileStorage): bool {
        if (_.section_order.items.len != other.section_order.items.len) return false;

        for (i of 0.._.section_order.items.len) {
            const lhs = _.getSectionConst(_.section_order.items[i]) ?? return false;
            const rhs = other.getSectionConst(other.section_order.items[i]) ?? return false;

            if (!eqIgnoreCase(lhs.header.name.asSliceIn(_.backing.items), rhs.header.name.asSliceIn(other.backing.items))) {
                return false;
            }
            const lhs_sub = lhs.header.subsectionName(_.backing.items);
            const rhs_sub = rhs.header.subsectionName(other.backing.items);
            const subs_match = if (a := lhs_sub) (if (b := rhs_sub) strEq(a, b) else false) else (rhs_sub == null);
            if (!subs_match) return false;

            let lhs_iter = SectionRef.fromData(lhs, _.backing.items).body().iter();
            let rhs_iter = SectionRef.fromData(rhs, other.backing.items).body().iter();

            while (true) {
                const l_opt = lhs_iter.next(_.alloc);
                const r_opt = rhs_iter.next(other.alloc);
                if (l_opt == null && r_opt == null) break;
                if (l_opt == null || r_opt == null) {
                    if (lp := l_opt) {
                        let tmp = lp;
                        tmp.deinit(_.alloc);
                    }
                    if (rp := r_opt) {
                        let tmp = rp;
                        tmp.deinit(other.alloc);
                    }
                    return false;
                }
                let lp = l_opt.?;
                let rp = r_opt.?;
                const same = eqIgnoreCase(lp.key, rp.key) && strEq(lp.value, rp.value);
                lp.deinit(_.alloc);
                rp.deinit(other.alloc);
                if (!same) return false;
            }
        }
        return true;
    }
}
