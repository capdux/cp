// Attribute search, macro expansion, metadata collection, and outcome engine.
// 1:1 port of `src/search/mod.rs`, `src/search/attributes.rs`, `src/search/outcome.rs`, `src/search/refmap.rs`.
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import {
    Pattern,
    PatternMode,
    Case,
    WildmatchMode,
    stripBaseHandleRecomputeBasenamePos,
    pathParent,
    pathStripPrefix,
    rfindByte,
} from "gix-glob";
import {
    AttrError,
    Name,
    NameRef,
    State,
    StateRef,
    Assignment,
    AssignmentRef,
} from "./types.cp";
import { Lines, Kind } from "./parse.cp";

/// Sentinel ID representing an unassigned attribute slot.
pub const UNASSIGNED_ATTR_ID: usize = std.math.maxInt(usize);

/// Uniquely identifies an attribute or macro within a `MetadataCollection`.
pub struct AttributeId {
    pub id: usize = UNASSIGNED_ATTR_ID,

    pub static fn new(id: usize): AttributeId {
        return AttributeId{ .id = id };
    }

    pub static fn default(): AttributeId {
        return AttributeId{ .id = UNASSIGNED_ATTR_ID };
    }

    pub fn eql(other: AttributeId): bool {
        return _.id == other.id;
    }
}

/// An attribute assignment paired with its globally assigned `AttributeId`.
pub struct TrackedAssignment {
    pub id: AttributeId,
    pub inner: Assignment,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.inner.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): !TrackedAssignment {
        return TrackedAssignment{
            .id = _.id,
            .inner = _.inner.clone(alloc)?,
        };
    }
}

/// Value stored in a pattern mapping: either a macro definition or a list of assignments.
pub union(enum) SearchValue {
    macro_assignments: struct {
        id: AttributeId,
        assignments: std.ArrayList(TrackedAssignment),
    },
    assignments: std.ArrayList(TrackedAssignment),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .macro_assignments => |*m| {
                for (*a of m.assignments.items) a.deinit(alloc);
                m.assignments.deinit(alloc);
            },
            .assignments => |*list| {
                for (*a of list.items) a.deinit(alloc);
                list.deinit(alloc);
            },
        }
    }
}

/// A single parsed `.gitattributes` rule mapping a glob pattern (or macro name) to assignments.
pub struct PatternMapping {
    pub pattern: Pattern,
    pub is_macro: bool,
    pub macro_name: ([]u8)? = null,
    pub value: SearchValue,
    pub sequence_number: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.pattern.deinit();
        if (mn := _.macro_name) unsafe { alloc.free(mn); }
        _.value.deinit(alloc);
    }
}

/// A list of attribute pattern mappings loaded from a single `.gitattributes` file or buffer.
pub struct PatternList {
    pub patterns: std.ArrayList(PatternMapping) = .empty,
    pub source: ([]u8)? = null,
    pub base: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*p of _.patterns.items) p.deinit(alloc);
        _.patterns.deinit(alloc);
        if (s := _.source) unsafe { alloc.free(s); }
        if (b := _.base) unsafe { alloc.free(b); }
    }

    /// Compute the base prefix for `source` relative to `root`, matching `gix-glob`.
    pub static fn computeBase(alloc: std.mem.Allocator, source: []const u8, root: ([]const u8)?): !([]u8)? {
        const r = root orelse return null;
        const parent = pathParent(source) orelse return null;
        const rel = pathStripPrefix(parent, r) orelse return null;
        if (rel.len == 0) return null;
        let out = unsafe { alloc.alloc(u8, rel.len + 1) }?;
        @memcpy(out[0..rel.len], rel);
        out[rel.len] = '/';
        return out;
    }

    /// Parse all attribute rules and macros from `bytes`.
    pub static fn fromBytes(
        alloc: std.mem.Allocator,
        bytes: []const u8,
        source: ([]const u8)?,
        root: ([]const u8)?,
        allow_macros: bool,
    ): !PatternList {
        let list = PatternList{};
        errdefer list.deinit(alloc);

        if (s := source) {
            list.source = unsafe { alloc.dupe(u8, s) }?;
            list.base = PatternList.computeBase(alloc, s, root)?;
        }

        let lines: Lines = Lines.new(bytes);
        while (true) {
            const next_res = lines.next(alloc) catch continue;
            const pl_val = next_res orelse break;
            let pl = pl_val;
            defer pl.deinit(alloc);

            let tracked = ManagedVec<TrackedAssignment>.init(alloc);
            let attrs_ok = true;
            while (true) {
                const a_res = pl.attrs.next() catch {
                    attrs_ok = false;
                    break;
                };
                const a_ref = a_res orelse break;
                const owned = a_ref.toOwned(alloc)?;
                tracked.push(TrackedAssignment{
                    .id = AttributeId.default(),
                    .inner = owned,
                })?;
            }
            if (!attrs_ok) {
                for (*t of tracked.items) t.deinit(alloc);
                tracked.deinit();
                continue;
            }

            switch (pl.kind) {
                .macro => |macro_name| {
                    if (!allow_macros) {
                        for (*t of tracked.items) t.deinit(alloc);
                        tracked.deinit();
                        continue;
                    }
                    const mn = unsafe { alloc.dupe(u8, macro_name.asStr()) }?;
                    const dummy_pat_opt = Pattern.fromBytesOwned(alloc, macro_name.asStr())?;
                    const dummy_pat = dummy_pat_opt orelse Pattern{
                        .text = "",
                        .mode = PatternMode.empty(),
                        .first_wildcard_pos = null,
                        .owned_alloc = null,
                    };
                    list.patterns.append(alloc, PatternMapping{
                        .pattern = dummy_pat,
                        .is_macro = true,
                        .macro_name = mn,
                        .value = .{ .macro_assignments = .{
                            .id = AttributeId.default(),
                            .assignments = tracked,
                        } },
                        .sequence_number = pl.line_no,
                    })?;
                },
                .pattern => |pat| {
                    if (pat.isNegative()) {
                        for (*t of tracked.items) t.deinit(alloc);
                        tracked.deinit();
                        continue;
                    }
                    const owned_pat = pat.clone(alloc)?;
                    list.patterns.append(alloc, PatternMapping{
                        .pattern = owned_pat,
                        .is_macro = false,
                        .macro_name = null,
                        .value = .{ .assignments = tracked },
                        .sequence_number = pl.line_no,
                    })?;
                },
            }
        }
        return list;
    }
}

/// Metadata associated with an attribute or macro name in `MetadataCollection`.
pub struct Metadata {
    pub id: AttributeId,
    /// Non-empty when this entry belongs to a macro resolving to these assignments.
    pub macro_attributes: std.ArrayList(TrackedAssignment) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*a of _.macro_attributes.items) a.deinit(alloc);
        _.macro_attributes.deinit(alloc);
    }
}

/// Collects global `AttributeId` assignments and macro definitions across all `PatternList`s.
pub struct MetadataCollection {
    name_to_meta: std.StringHashMap(Metadata),
    owned_keys: std.ArrayList([]u8) = .empty,

    pub static fn init(alloc: std.mem.Allocator): MetadataCollection {
        return MetadataCollection{
            .name_to_meta = std.StringHashMap(Metadata).init(alloc),
            .owned_keys = .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let it = _.name_to_meta.valueIterator();
        while (m := it.next()) {
            m.deinit(alloc);
        }
        _.name_to_meta.deinit();
        for (k of _.owned_keys.items) unsafe { alloc.free(k); }
        _.owned_keys.deinit(alloc);
    }

    /// Number of registered attribute and macro names.
    pub fn len(): usize {
        return _.name_to_meta.count();
    }

    /// Look up metadata for an attribute or macro by name.
    pub fn get(name: []const u8): Metadata? {
        return _.name_to_meta.get(name);
    }

    /// Assign IDs to all macros and attributes in `list`.
    pub fn updateFromList(*_, alloc: std.mem.Allocator, list: *PatternList): !void {
        for (*pm of list.patterns.items) {
            switch (pm.value) {
                .macro_assignments => |*m| {
                    const mname = pm.macro_name orelse pm.pattern.text;
                    m.id = _.idForMacro(alloc, mname, &m.assignments)?;
                },
                .assignments => |*attrs| {
                    _.assignOrderToAttributes(alloc, attrs)?;
                },
            }
        }
    }

    /// Register or update a macro and its expansion assignments.
    pub fn idForMacro(*_, alloc: std.mem.Allocator, name: []const u8, attrs: *std.ArrayList(TrackedAssignment)): !AttributeId {
        let order: AttributeId = undefined;
        if (existing := _.name_to_meta.getPtr(name)) {
            order = existing.id;
        } else {
            order = AttributeId.new(_.name_to_meta.count());
            const k = unsafe { alloc.dupe(u8, name) }?;
            errdefer { unsafe { alloc.free(k); } }
            _.owned_keys.append(alloc, k)?;
            _.name_to_meta.put(k, Metadata{ .id = order })?;
        }

        _.assignOrderToAttributes(alloc, attrs)?;

        let meta_ptr = _.name_to_meta.getPtr(name).?;
        for (*old of meta_ptr.macro_attributes.items) old.deinit(alloc);
        meta_ptr.macro_attributes.clearRetainingCapacity();
        for (a of attrs.items) {
            meta_ptr.macro_attributes.append(alloc, a.clone(alloc)?)?;
        }
        return order;
    }

    /// Obtain or allocate an `AttributeId` for a regular attribute name.
    pub fn idForAttribute(*_, alloc: std.mem.Allocator, name: []const u8): !AttributeId {
        if (existing := _.name_to_meta.get(name)) {
            return existing.id;
        }
        const order = AttributeId.new(_.name_to_meta.count());
        const k = unsafe { alloc.dupe(u8, name) }?;
        errdefer { unsafe { alloc.free(k); } }
        _.owned_keys.append(alloc, k)?;
        _.name_to_meta.put(k, Metadata{ .id = order })?;
        return order;
    }

    /// Assign `AttributeId`s to a list of `TrackedAssignment`s.
    pub fn assignOrderToAttributes(*_, alloc: std.mem.Allocator, attributes: *std.ArrayList(TrackedAssignment)): !void {
        for (*ta of attributes.items) {
            ta.id = _.idForAttribute(alloc, ta.inner.name.asStr())?;
        }
    }
}

/// Payload for `MatchKind.attribute`.
pub struct AttributeMatchKind {
    pub macro_id: AttributeId?,
}

/// Payload for `MatchKind.macro`.
pub struct MacroMatchKind {
    pub parent_macro_id: AttributeId?,
}

/// Kind of attribute match (plain attribute or macro, with optional expanding parent macro ID).
pub union(enum) MatchKind {
    attribute: AttributeMatchKind,
    macro: MacroMatchKind,

    /// Return the ID of the macro that expanded into this match, if any.
    pub fn sourceId(): AttributeId? {
        return switch (_) {
            .attribute => |a| a.macro_id,
            .macro => |m| m.parent_macro_id,
        };
    }
}

/// Source file and line number where a matching rule was defined.
pub struct MatchLocation {
    pub source: ([]const u8)? = null,
    pub sequence_number: usize = 0,
}

/// A resolved attribute match returned by `Outcome`.
pub struct Match {
    pub pattern_text: []const u8,
    pub assignment: AssignmentRef,
    pub kind: MatchKind,
    pub location: MatchLocation,
}

struct StoredMatch {
    pattern_text: []u8,
    assignment: Assignment,
    kind: MatchKind,
    source: ([]u8)?,
    sequence_number: usize,

    fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.pattern_text); }
        _.assignment.deinit(alloc);
        if (s := _.source) unsafe { alloc.free(s); }
    }

    fn clone(alloc: std.mem.Allocator): !StoredMatch {
        const pt = unsafe { alloc.dupe(u8, _.pattern_text) }?;
        errdefer { unsafe { alloc.free(pt); } }
        let asgn = _.assignment.clone(alloc)?;
        errdefer asgn.deinit(alloc);
        const src = if (s := _.source) unsafe { alloc.dupe(u8, s) }? else null;
        return StoredMatch{
            .pattern_text = pt,
            .assignment = asgn,
            .kind = _.kind,
            .source = src,
            .sequence_number = _.sequence_number,
        };
    }

    fn toOuter(): Match {
        return Match{
            .pattern_text = _.pattern_text,
            .assignment = _.assignment.asRef(),
            .kind = _.kind,
            .location = MatchLocation{
                .source = _.source,
                .sequence_number = _.sequence_number,
            },
        };
    }
}

struct Slot {
    matched: StoredMatch? = null,
    macro_attributes: std.ArrayList(TrackedAssignment) = .empty,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.matched != null) {
            _.matched.?.deinit(alloc);
            _.matched = null;
        }
        for (*a of _.macro_attributes.items) a.deinit(alloc);
        _.macro_attributes.deinit(alloc);
    }
}

struct StackItem {
    id: AttributeId,
    assignment: Assignment,
    parent_order: AttributeId?,
}

struct SelectedEntry {
    name: []u8,
    id: AttributeId?,
}

/// Reusable result buffer for attribute searches, supporting macro expansion and selection filtering.
pub struct Outcome {
    matches_by_id: std.ArrayList(Slot) = .empty,
    attrs_stack: std.ArrayList(StackItem) = .empty,
    selected: std.ArrayList(SelectedEntry) = .empty,
    remaining_count: usize? = null,

    pub static fn init(): Outcome {
        return Outcome{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*slot of _.matches_by_id.items) slot.deinit(alloc);
        _.matches_by_id.deinit(alloc);
        for (*it of _.attrs_stack.items) it.assignment.deinit(alloc);
        _.attrs_stack.deinit(alloc);
        for (sel of _.selected.items) unsafe { alloc.free(sel.name); }
        _.selected.deinit(alloc);
    }

    /// Initialize for all attributes known in `collection` and reset match state.
    pub fn initialize(*_, alloc: std.mem.Allocator, collection: *const MetadataCollection): !void {
        const global_num_attrs = collection.len();
        if (_.matches_by_id.items.len != global_num_attrs) {
            while (_.matches_by_id.items.len < global_num_attrs) {
                _.matches_by_id.append(alloc, Slot{})?;
            }
            let it = collection.name_to_meta.valueIterator();
            while (m := it.next()) {
                if (m.macro_attributes.items.len > 0) {
                    let slot = &_.matches_by_id.items[m.id.id];
                    for (*old of slot.macro_attributes.items) old.deinit(alloc);
                    slot.macro_attributes.clearRetainingCapacity();
                    for (a of m.macro_attributes.items) {
                        slot.macro_attributes.append(alloc, a.clone(alloc)?)?;
                    }
                }
            }
            for (*sel of _.selected.items) {
                if (sel.id == null) {
                    if (m := collection.get(sel.name)) {
                        sel.id = m.id;
                    }
                }
            }
        }
        _.reset(alloc);
    }

    /// Initialize limiting the search to a specific list of `attribute_names`.
    pub fn initializeWithSelection(
        *_,
        alloc: std.mem.Allocator,
        collection: *const MetadataCollection,
        attribute_names: []const []const u8,
    ): !void {
        for (sel of _.selected.items) unsafe { alloc.free(sel.name); }
        _.selected.clearRetainingCapacity();
        for (name of attribute_names) {
            const dup = unsafe { alloc.dupe(u8, name) }?;
            const id_opt = if (m := collection.get(name)) m.id else null;
            _.selected.append(alloc, SelectedEntry{ .name = dup, .id = id_opt })?;
        }
        _.initialize(alloc, collection)?;
        _.resetRemaining();
    }

    /// Clear previous search results while retaining allocated slot capacity and macro tables.
    pub fn reset(*_, alloc: std.mem.Allocator) {
        for (*slot of _.matches_by_id.items) {
            if (slot.matched != null) {
                slot.matched.?.deinit(alloc);
                slot.matched = null;
            }
        }
        for (*it of _.attrs_stack.items) it.assignment.deinit(alloc);
        _.attrs_stack.clearRetainingCapacity();
        _.resetRemaining();
    }

    fn resetRemaining(*_) {
        if (_.selected.items.len == 0) {
            _.remaining_count = _.matches_by_id.items.len;
        } else {
            let count: usize = 0;
            for (sel of _.selected.items) {
                if (sel.id != null) count += 1;
            }
            _.remaining_count = count;
        }
    }

    /// Returns `true` when all targeted attributes have been resolved.
    pub fn isDone(): bool {
        return _.remaining() == 0;
    }

    /// Return the count of attributes still unresolved.
    pub fn remaining(): usize {
        return _.remaining_count orelse 0;
    }

    /// Obtain a match by its `AttributeId`, if present.
    pub fn matchById(id: AttributeId): Match? {
        if (id.id >= _.matches_by_id.items.len) return null;
        if (m := _.matches_by_id.items[id.id].matched) {
            return m.toOuter();
        }
        return null;
    }

    /// Collect all matched attributes in declaration order.
    pub fn collectMatches(alloc: std.mem.Allocator): !std.ArrayList(Match) {
        let out: std.ArrayList(Match) = .empty;
        errdefer out.deinit(alloc);
        for (slot of _.matches_by_id.items) {
            if (m := slot.matched) {
                out.append(alloc, m.toOuter())?;
            }
        }
        return out;
    }

    /// Collect matches corresponding to `initializeWithSelection()` in original selection order,
    /// yielding `StateRef.unspecified` for any unselected or unmatched attributes.
    pub fn collectSelected(alloc: std.mem.Allocator): !std.ArrayList(Match) {
        let out: std.ArrayList(Match) = .empty;
        errdefer out.deinit(alloc);
        for (sel of _.selected.items) {
            let found: Match? = null;
            if (aid := sel.id) {
                if (aid.id < _.matches_by_id.items.len) {
                    if (m := _.matches_by_id.items[aid.id].matched) {
                        found = m.toOuter();
                    }
                }
            }
            if (m := found) {
                out.append(alloc, m)?;
            } else {
                const nr = NameRef.tryFrom(sel.name) catch NameRef.fromValidatedUnchecked("invalid");
                out.append(alloc, Match{
                    .pattern_text = "",
                    .assignment = AssignmentRef.new(nr, .unspecified),
                    .kind = .{ .attribute = .{ .macro_id = null } },
                    .location = MatchLocation{ .source = null, .sequence_number = 0 },
                })?;
            }
        }
        return out;
    }

    /// Copy search results from this `Outcome` into `dest`.
    pub fn copyInto(alloc: std.mem.Allocator, collection: *const MetadataCollection, dest: *Outcome): !void {
        dest.initialize(alloc, collection)?;
        let i: usize = 0;
        while (i < _.matches_by_id.items.len && i < dest.matches_by_id.items.len) : (i += 1) {
            if (m := _.matches_by_id.items[i].matched) {
                dest.matches_by_id.items[i].matched = m.clone(alloc)?;
            }
        }
        dest.remaining_count = _.remaining_count;
    }

    /// Returns `true` if at least one attribute in `attrs` has not yet been assigned.
    pub fn hasUnspecifiedAttributes(attrs: []const TrackedAssignment): bool {
        for (a of attrs) {
            if (a.id.id < _.matches_by_id.items.len && _.matches_by_id.items[a.id.id].matched == null) {
                return true;
            }
        }
        return false;
    }

    /// Fill `attrs` into this `Outcome` and recursively expand any triggered macros.
    /// Returns `true` if all remaining attributes have now been filled.
    pub fn fillAttributes(
        *_,
        alloc: std.mem.Allocator,
        attrs: []const TrackedAssignment,
        pattern: Pattern,
        source: ([]const u8)?,
        sequence_number: usize,
    ): !bool {
        for (a of attrs) {
            if (a.id.id < _.matches_by_id.items.len && _.matches_by_id.items[a.id.id].matched == null) {
                _.attrs_stack.append(alloc, StackItem{
                    .id = a.id,
                    .assignment = a.inner.clone(alloc)?,
                    .parent_order = null,
                })?;
            }
        }

        while (_.attrs_stack.items.len > 0) {
            let item = _.attrs_stack.pop().?;
            if (item.id.id >= _.matches_by_id.items.len) {
                item.assignment.deinit(alloc);
                continue;
            }
            if (_.matches_by_id.items[item.id.id].matched != null) {
                item.assignment.deinit(alloc);
                continue;
            }

            const is_macro = _.matches_by_id.items[item.id.id].macro_attributes.items.len > 0;
            const expand_macro = is_macro && (item.assignment.state == .set);

            const pat_copy = unsafe { alloc.dupe(u8, pattern.text) }?;
            errdefer { unsafe { alloc.free(pat_copy); } }
            const src_copy = if (s := source) unsafe { alloc.dupe(u8, s) }? else null;

            _.matches_by_id.items[item.id.id].matched = StoredMatch{
                .pattern_text = pat_copy,
                .assignment = item.assignment,
                .kind = if (is_macro)
                    .{ .macro = .{ .parent_macro_id = item.parent_order } }
                else
                    .{ .attribute = .{ .macro_id = item.parent_order } },
                .source = src_copy,
                .sequence_number = sequence_number,
            };

            if (_.reduceAndCheckIfDone(item.id)) {
                return true;
            }

            if (expand_macro) {
                const macro_len = _.matches_by_id.items[item.id.id].macro_attributes.items.len;
                let k: usize = 0;
                while (k < macro_len) : (k += 1) {
                    const ma = _.matches_by_id.items[item.id.id].macro_attributes.items[k];
                    if (ma.id.id < _.matches_by_id.items.len && _.matches_by_id.items[ma.id.id].matched == null) {
                        _.attrs_stack.append(alloc, StackItem{
                            .id = ma.id,
                            .assignment = ma.inner.clone(alloc)?,
                            .parent_order = item.id,
                        })?;
                    }
                }
            }
        }
        return false;
    }

    fn reduceAndCheckIfDone(*_, attr: AttributeId): bool {
        let should_dec = false;
        if (_.selected.items.len == 0) {
            should_dec = true;
        } else {
            for (sel of _.selected.items) {
                if (sid := sel.id) {
                    if (sid.eql(attr)) {
                        should_dec = true;
                        break;
                    }
                }
            }
        }
        if (should_dec) {
            if (rem := _.remaining_count) {
                if (rem > 0) _.remaining_count = rem - 1;
            }
        }
        return _.isDone();
    }
}

/// A grouping of `.gitattributes` pattern lists searched in reverse precedence order.
pub struct Search {
    patterns: std.ArrayList(PatternList) = .empty,

    pub static fn init(): Search {
        return Search{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*pl of _.patterns.items) pl.deinit(alloc);
        _.patterns.deinit(alloc);
    }

    /// Create a `Search` preloaded with Git's built-in `[attr]binary -diff -merge -text` macro,
    /// followed by global attribute `files` (missing files are silently skipped).
    pub static fn newGlobals(
        alloc: std.mem.Allocator,
        io: std.Io,
        files: []const []const u8,
        collection: *MetadataCollection,
    ): !Search {
        let group = Search.init();
        errdefer group.deinit(alloc);

        group.addPatternsBuffer(
            alloc,
            "[attr]binary -diff -merge -text",
            "[builtin]",
            null,
            collection,
            true,
        )?;

        for (path of files) {
            * = group.addPatternsFile(alloc, io, path, null, collection, true)?;
        }
        return group;
    }

    /// Add attribute patterns from an in-memory buffer `bytes`.
    pub fn addPatternsBuffer(
        *_,
        alloc: std.mem.Allocator,
        bytes: []const u8,
        source: ([]const u8)?,
        root: ([]const u8)?,
        collection: *MetadataCollection,
        allow_macros: bool,
    ): !void {
        let pl = PatternList.fromBytes(alloc, bytes, source, root, allow_macros)?;
        errdefer pl.deinit(alloc);
        collection.updateFromList(alloc, &pl)?;
        _.patterns.append(alloc, pl)?;
    }

    /// Add attribute patterns from `source` on disk if it exists; returns `false` if not found.
    pub fn addPatternsFile(
        *_,
        alloc: std.mem.Allocator,
        io: std.Io,
        source: []const u8,
        root: ([]const u8)?,
        collection: *MetadataCollection,
        allow_macros: bool,
    ): !bool {
        const file = std.Io.Dir.cwd().openFile(io, source, .{}) catch return false;
        defer file.close(io);

        let buf = OwnedBytes.init(alloc);
        let chunk: [4096]u8 = undefined;
        let offset: u64 = 0;
        while (true) {
            const n = file.readPositionalAll(io, &chunk, offset) catch break;
            if (n == 0) break;
            buf.appendSlice(chunk[0..n])?;
            offset += n;
            if (n < chunk.len) break;
        }
        _.addPatternsBuffer(alloc, buf.items, source, root, collection, allow_macros)?;
        return true;
    }

    /// Pop the most recently added pattern list from the stack.
    pub fn popPatternList(*_): PatternList? {
        return _.patterns.pop();
    }

    /// Return the number of pattern lists currently loaded.
    pub fn numPatternLists(): usize {
        return _.patterns.items.len;
    }

    /// Match `relative_path` against all loaded pattern lists in reverse precedence order,
    /// populating `out`. Returns `true` if at least one attribute matched.
    pub fn patternMatchingRelativePath(
        alloc: std.mem.Allocator,
        relative_path: []const u8,
        case: Case,
        is_dir: bool?,
        out: *Outcome,
    ): !bool {
        let basename_pos: usize? = null;
        if (p := rfindByte(relative_path, '/')) {
            basename_pos = p + 1;
        }
        let has_match = false;
        let i: usize = _.patterns.items.len;
        while (i > 0) {
            i -= 1;
            const matched = matchListRelativePath(
                alloc,
                &_.patterns.items[i],
                relative_path,
                basename_pos,
                case,
                is_dir,
                out,
            )?;
            if (matched) has_match = true;
            if (out.isDone()) break;
        }
        return has_match;
    }
}

fn matchListRelativePath(
    alloc: std.mem.Allocator,
    list: *const PatternList,
    relative_path: []const u8,
    basename_pos: usize?,
    case: Case,
    is_dir: bool?,
    out: *Outcome,
): !bool {
    let rel = relative_path;
    let base_pos = basename_pos;
    if (b := list.base) {
        const stripped = stripBaseHandleRecomputeBasenamePos(b, relative_path, basename_pos, case) orelse return false;
        rel = stripped.path;
        base_pos = stripped.basename_pos;
    }

    const prev_rem = out.remaining();
    let i: usize = list.patterns.items.len;
    while (i > 0) {
        i -= 1;
        const pm = &list.patterns.items[i];
        if (pm.is_macro) continue;
        switch (pm.value) {
            .macro_assignments => continue,
            .assignments => |attrs| {
                if (out.hasUnspecifiedAttributes(attrs.items) &&
                    pm.pattern.matchesRepoRelativePath(
                        rel,
                        base_pos,
                        is_dir,
                        case,
                        WildmatchMode{ .bits = WildmatchMode.NO_MATCH_SLASH_LITERAL },
                    ))
                {
                    const all_filled = out.fillAttributes(
                        alloc,
                        attrs.items,
                        pm.pattern,
                        list.source,
                        pm.sequence_number,
                    )?;
                    if (all_filled) break;
                }
            },
        }
    }
    return prev_rem != out.remaining();
}
