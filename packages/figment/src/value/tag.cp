// Provenance Tag and ordered TagMap for tracking which Provider & Profile
// produced each configuration Value.
// Mirrors `figment::value::Tag`.

const std = @import("std");
import { Profile, ProfileTag } from "../profile.cp";
import { CaseOrder } from "../uncased.cp";

let g_tag_counter: u64 = 1;

const PROFILE_TAG_SHIFT: u6 = 62;
const PROFILE_TAG_MASK: u64 = (@as(u64, 0b11)) << PROFILE_TAG_SHIFT;
const METADATA_ID_MASK: u64 = ~PROFILE_TAG_MASK;

/// An opaque, unique 64-bit tag identifying a value's `Metadata` and `Profile`.
///
/// Layout:
/// - Bits 62..63: 2-bit `ProfileTag` (`Default = 0b00`, `Global = 0b01`, `Custom = 0b11`)
/// - Bits 0..61:  62-bit unique monotonically increasing metadata ID (`0` = `Tag.Default`)
pub struct Tag {
    raw: u64 = 0,

    /// The default `Tag` (`0`). Never has associated metadata; associated with `Profile.Default`.
    static fn Default(): Tag {
        return Tag{ raw: 0 };
    }

    /// Constructs a `Tag` from a metadata ID and `ProfileTag`.
    static fn fromParts(metadata_id: u64, ptag: ProfileTag): Tag {
        const bits: u64 = (metadata_id & METADATA_ID_MASK) | ((u64(ptag.toBits()) << PROFILE_TAG_SHIFT) & PROFILE_TAG_MASK);
        return Tag{ raw: bits };
    }

    /// Constructs a `Tag` from its raw 64-bit integer representation.
    static fn fromRaw(raw: u64): Tag {
        return Tag{ raw: raw };
    }

    /// Generates a new `Tag` with a globally unique monotonically increasing metadata ID.
    static fn next(): Tag {
        const id: u64 = @atomicRmw(u64, &g_tag_counter, .Add, 1, .acq_rel);
        if (id > METADATA_ID_MASK) {
            @panic("figment: out of unique tag IDs");
        }
        return Tag.fromParts(id, .Default);
    }

    /// Returns the raw 64-bit integer value.
    fn toRaw(): u64 {
        return _.raw;
    }

    /// Extracts the 62-bit metadata ID.
    fn metadataId(): u64 {
        return _.raw & METADATA_ID_MASK;
    }

    /// Extracts the 2-bit `ProfileTag`.
    fn profileTag(): ProfileTag {
        const bits: u8 = ((_.raw & PROFILE_TAG_MASK) >> PROFILE_TAG_SHIFT) as u8;
        return ProfileTag.fromBits(bits);
    }

    /// Returns a new `Tag` with the same metadata ID but tagged for `prof`.
    fn forProfile(prof: Profile): Tag {
        return Tag.fromParts(_.metadataId(), prof.profileTag());
    }

    /// Returns `true` if `self` is `Tag.Default()`.
    fn isDefault(): bool {
        return _.raw == 0;
    }

    /// Returns the `Profile` if it is `Profile.Default` or `Profile.Global`,
    /// or `null` if it is a custom profile.
    fn profile(): Profile? {
        return _.profileTag().toProfile();
    }

    /// Equality compares by `metadataId` (matching upstream `PartialEq for Tag`).
    fn eq(other: Tag): bool {
        return _.metadataId() == other.metadataId();
    }

    /// Strict bit-exact equality including profile bits.
    fn eqExact(other: Tag): bool {
        return _.raw == other.raw;
    }

    /// Ordering compares by `metadataId` (matching upstream `Ord for Tag`).
    fn cmp(other: Tag): CaseOrder {
        const a = _.metadataId();
        const b = other.metadataId();
        if (a < b) return .Less;
        if (a > b) return .Greater;
        return .Equal;
    }

    /// Hash uses `metadataId` (matching upstream `Hash for Tag`).
    fn hash(): u64 {
        return _.metadataId();
    }

    /// Formats the tag for debugging (e.g. `"Tag::Default"` or `"Tag(Global, 5)"`).
    fn formatAlloc(alloc: std.mem.Allocator): ([]u8)! {
        if (_.isDefault()) {
            return unsafe { alloc.dupe(u8, "Tag::Default") };
        }
        return std.fmt.allocPrint(alloc, "Tag({s}, {d})", .{ _.profileTag().name(), _.metadataId() });
    }
}

/// Entry stored in a `TagMap<V>`.
pub struct TagMapEntry<V> {
    tag: Tag = Tag.Default(),
    value: V = undefined,
}

/// An ordered map from `Tag` (keyed by `metadataId`) to `V`, preserving
/// monotonically increasing metadata ID order just like Rust's `BTreeMap<Tag, V>`.
pub struct TagMap<V> {
    entries: std.ArrayList(TagMapEntry<V>) = .empty,

    static fn init(): TagMap<V> {
        return TagMap<V>{ entries: .empty };
    }

    fn len(): usize {
        return _.entries.items.len;
    }

    fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    fn items(): []const TagMapEntry<V> {
        return _.entries.items;
    }

    /// Binary search by `metadataId` to find existing index or insertion point.
    fn findIndex(tag: Tag): usize? {
        const target = tag.metadataId();
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.entries.items[mid].tag.metadataId();
            if (cur == target) return mid;
            if (cur < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Returns the insertion index keeping `entries` sorted by `metadataId`.
    fn lowerBound(tag: Tag): usize {
        const target = tag.metadataId();
        let lo: usize = 0;
        let hi: usize = _.entries.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.entries.items[mid].tag.metadataId() < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }

    /// Inserts or replaces the value for `tag`, keeping sorted order by `metadataId`.
    fn insert(*_, alloc: std.mem.Allocator, tag: Tag, value: V): V?! {
        if (idx := _.findIndex(tag)) {
            const prev = _.entries.items[idx].value;
            _.entries.items[idx].tag = tag;
            _.entries.items[idx].value = value;
            return prev;
        }
        const pos = _.lowerBound(tag);
        _.entries.insert(alloc, pos, TagMapEntry<V>{ tag: tag, value: value })?;
        return null;
    }

    /// Looks up the value associated with `tag`.
    fn get(tag: Tag): V? {
        if (idx := _.findIndex(tag)) {
            return _.entries.items[idx].value;
        }
        return null;
    }

    /// Looks up a mutable pointer to the value associated with `tag`.
    fn getPtr(*_, tag: Tag): *V!? {
        if (idx := _.findIndex(tag)) {
            return &_.entries.items[idx].value;
        }
        return null;
    }

    /// Returns `true` if `tag` exists in the map.
    fn contains(tag: Tag): bool {
        return _.findIndex(tag) != null;
    }

    /// Removes and returns the value for `tag`, if present.
    fn remove(*_, tag: Tag): V? {
        if (idx := _.findIndex(tag)) {
            const removed = _.entries.orderedRemove(idx);
            return removed.value;
        }
        return null;
    }

    /// Clears all entries without freeing individual values.
    fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    /// Frees the backing array list.
    fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }
}
