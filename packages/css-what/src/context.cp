// Source: crates.io/selectors (https://github.com/servo/stylo)
// Selector matching context, quirks mode, visited-link handling, invalidation flags,
// and relative-selector caches and bloom filter maps.

import { CaseSensitivity } from "./attr.cp";
import { BloomFilter } from "./bloom.cp";
import { NthIndexCache, OpaqueElement } from "./nth_index_cache.cp";
import {
    RelativeSelectorMatchHint,
} from "./parser_types.cp";
import {
    RelativeSelector,
    Selector,
    SelectorKey,
    collect_selector_hashes,
} from "./selector_ast.cp";

/// Feature flag for relative-selector bloom filter acceleration.
const FEATURE_RELATIVE_FILTER: bool = true;

/// Maximum entries in the fixed-capacity `RelativeSelectorCache`.
pub const RELATIVE_CACHE_CAPACITY: usize = 128;

/// Maximum bloom filter entries in `RelativeSelectorFilterMap`.
pub const RELATIVE_FILTER_CAPACITY: usize = 16;

/// What kind of selector matching mode should be used.
///
/// Mirrors `selectors::context::MatchingMode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MatchingMode {
    /// Do not ignore any pseudo-element selectors.
    Normal,
    /// Ignore stateless pseudo-element selectors in the rightmost sequence
    /// of simple selectors (e.g., matching `::before` on the originating element).
    ForStatelessPseudoElement,
}

/// The mode to use when matching unvisited and visited links (`:link` / `:visited`).
///
/// Mirrors `selectors::context::VisitedHandlingMode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum VisitedHandlingMode {
    /// All links are matched as unvisited.
    AllLinksUnvisited,
    /// All links match both `:link` and `:visited` (conservative invalidation mode).
    AllLinksVisitedAndUnvisited,
    /// The relevant link (element or nearest ancestor link) matches as visited;
    /// all other links match as unvisited.
    RelevantLinkVisited,

    /// Return true if `:visited` may match under this mode.
    pub fn matches_visited(): bool {
        return _ == .RelevantLinkVisited || _ == .AllLinksVisitedAndUnvisited;
    }

    /// Return true if `:link` (unvisited) may match under this mode.
    pub fn matches_unvisited(): bool {
        return _ == .AllLinksUnvisited || _ == .AllLinksVisitedAndUnvisited;
    }
}

/// Whether to match rules inside `@starting-style`.
///
/// Mirrors `selectors::context::IncludeStartingStyle`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum IncludeStartingStyle {
    /// Exclude `@starting-style` rules.
    No,
    /// Include `@starting-style` rules.
    Yes,
}

/// Whether selector invalidation flags need to be recorded on matched elements.
///
/// Mirrors `selectors::context::NeedsSelectorFlags`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NeedsSelectorFlags {
    /// Do not record selector invalidation flags.
    No,
    /// Record selector invalidation flags via `Element.apply_selector_flags`.
    Yes,
}

/// Whether selector matching is being run for DOM mutation invalidation.
///
/// Mirrors `selectors::context::MatchingForInvalidation`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MatchingForInvalidation {
    /// Normal style resolution.
    No,
    /// Matching for invalidation.
    Yes,
    /// Matching for before/after invalidation comparison.
    YesForComparison,

    /// Return true if matching for invalidation (`Yes` or `YesForComparison`).
    pub fn is_for_invalidation(): bool {
        return _ == .Yes || _ == .YesForComparison;
    }
}

/// Document quirks mode (WHATWG Quirks Mode specification).
///
/// Mirrors `selectors::context::QuirksMode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum QuirksMode {
    /// Full quirks mode (class and ID matching is ASCII case-insensitive).
    Quirks,
    /// Limited quirks mode (class and ID matching is case-sensitive).
    LimitedQuirks,
    /// Standards / no-quirks mode (class and ID matching is case-sensitive).
    NoQuirks,

    /// Return the `CaseSensitivity` used for `.class` and `#id` selectors in this mode.
    pub fn classes_and_ids_case_sensitivity(): CaseSensitivity {
        if (_ == .Quirks) {
            return .AsciiCaseInsensitive;
        }
        return .CaseSensitive;
    }
}

/// Flags set on DOM elements during selector matching to record which DOM
/// mutations require restyling.
///
/// Mirrors `selectors::matching::ElementSelectorFlags`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ElementSelectorFlags {
    /// Raw 32-bit flag mask.
    bits: u32,

    /// When a child is added/removed from this element, the first/last children may need restyling.
    pub const HAS_EDGE_CHILD_SELECTOR: u32 = 1 << 0;
    /// Element is matched against an `:empty` selector.
    pub const HAS_EMPTY_SELECTOR: u32 = 1 << 1;
    /// Element has a sibling selector (`+` or `~`) matched against its children.
    pub const HAS_SLOW_SELECTOR: u32 = 1 << 2;
    /// Element has a `:nth-*` or later-sibling selector that depends on sibling order.
    pub const HAS_SLOW_SELECTOR_LATER_SIBLINGS: u32 = 1 << 3;
    /// Element has a `:nth-child(... of S)` selector matched against its children.
    pub const HAS_SLOW_SELECTOR_NTH_OF: u32 = 1 << 4;
    /// Element has a `:nth-*` selector matched against its children.
    pub const HAS_SLOW_SELECTOR_NTH: u32 = 1 << 5;
    /// Element was matched against a `:has()` selector whose relative combinator is descendant/child.
    pub const ANCHORS_RELATIVE_SELECTOR: u32 = 1 << 6;
    /// Element was matched against a `:has()` selector whose relative combinator is sibling.
    pub const ANCHORS_RELATIVE_SELECTOR_NON_SUBJECT: u32 = 1 << 7;
    /// Element is an ancestor of a `:has()` anchor's matching subtree.
    pub const RELATIVE_SELECTOR_SEARCH_DIRECTION_ANCESTOR: u32 = 1 << 8;
    /// Element is a sibling of a `:has()` anchor.
    pub const RELATIVE_SELECTOR_SEARCH_DIRECTION_SIBLING: u32 = 1 << 9;
    /// Combined mask for parent-applicable flags.
    pub const FOR_PARENT: u32 = (1 << 0) | (1 << 2) | (1 << 3) | (1 << 4) | (1 << 5);
    /// Combined mask for self-applicable flags.
    pub const FOR_SELF: u32 = (1 << 1) | (1 << 6) | (1 << 7) | (1 << 8) | (1 << 9);

    /// Construct empty `ElementSelectorFlags`.
    pub static fn empty(): ElementSelectorFlags {
        return ElementSelectorFlags{ bits: 0 };
    }

    /// Construct from raw bits.
    pub static fn from_bits(bits: u32): ElementSelectorFlags {
        return ElementSelectorFlags{ bits: bits };
    }

    /// Return true if no flags are set.
    pub fn is_empty(): bool {
        return _.bits == 0;
    }

    /// Return true if any bit in `mask` is set.
    pub fn intersects_bits(mask: u32): bool {
        return (_.bits & mask) != 0;
    }

    /// Insert raw flag bits.
    pub fn insert_bits(*_, mask: u32) {
        _.bits = _.bits | mask;
    }

    /// Return the union `self | other`.
    pub fn union_with(other: ElementSelectorFlags): ElementSelectorFlags {
        return ElementSelectorFlags{ bits: _.bits | other.bits };
    }

    /// Filter to flags meant for the parent element.
    pub fn for_parent(): ElementSelectorFlags {
        return ElementSelectorFlags{ bits: _.bits & ElementSelectorFlags.FOR_PARENT };
    }

    /// Filter to flags meant for the element itself.
    pub fn for_self(): ElementSelectorFlags {
        return ElementSelectorFlags{ bits: _.bits & ElementSelectorFlags.FOR_SELF };
    }
}

/// Cached match result for a `(OpaqueElement, RelativeSelector)` pair.
///
/// Mirrors `selectors::relative_selector::cache::RelativeSelectorCachedMatch`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RelativeSelectorCachedMatch {
    /// This relative selector matched this anchor element.
    Matched,
    /// This relative selector did not match this anchor element.
    NotMatched,

    /// Return true if the cached result is `Matched`.
    pub fn matched(): bool {
        return _ == .Matched;
    }
}

/// Cache entry for `RelativeSelectorCache`.
@[Copy, Clone, PartialEq, Eq, Debug]
struct RelativeCacheEntry {
    /// Whether this slot is occupied.
    occupied: bool,
    /// Anchor element identity.
    element: OpaqueElement,
    /// Relative selector key.
    selector: SelectorKey,
    /// Cached match outcome.
    result: RelativeSelectorCachedMatch,
}

/// Cache to speed up repeated `:has(...)` relative selector evaluations on the
/// same anchor element.
///
/// Mirrors `selectors::relative_selector::cache::RelativeSelectorCache`.
@[Clone]
pub struct RelativeSelectorCache {
    /// Open-addressed cache table.
    entries: [128]RelativeCacheEntry,
    /// Active entry count.
    len: usize,

    /// Construct a new empty `RelativeSelectorCache`.
    pub static fn new(): RelativeSelectorCache {
        return RelativeSelectorCache{
            entries: [RelativeCacheEntry{
                occupied: false,
                element: OpaqueElement.new(0),
                selector: SelectorKey.from_usize(0),
                result: .NotMatched,
            }; 128],
            len: 0,
        };
    }

    static fn hash_pair(element: OpaqueElement, selector: SelectorKey): usize {
        const h: u64 = element.hash_u64() ^ ((selector.key as u64) *% 0x517cc1b727220a95);
        return (h as usize) & (RELATIVE_CACHE_CAPACITY - 1);
    }

    /// Insert a cached match outcome for `(anchor, selector)`.
    pub fn add(
        *_,
        anchor: OpaqueElement,
        selector: *const RelativeSelector,
        matched: RelativeSelectorCachedMatch,
    ) {
        if (_.len >= (RELATIVE_CACHE_CAPACITY * 3) / 4) {
            _.clear();
        }
        const skey = SelectorKey.new(&selector.selector);
        let slot = RelativeSelectorCache.hash_pair(anchor, skey);
        let probes: usize = 0;
        while (probes < RELATIVE_CACHE_CAPACITY) {
            if (!_.entries[slot].occupied) {
                _.entries[slot] = RelativeCacheEntry{
                    occupied: true,
                    element: anchor,
                    selector: skey,
                    result: matched,
                };
                _.len += 1;
                return;
            }
            if (_.entries[slot].element.id == anchor.id && _.entries[slot].selector.key == skey.key) {
                _.entries[slot].result = matched;
                return;
            }
            slot = (slot + 1) & (RELATIVE_CACHE_CAPACITY - 1);
            probes += 1;
        }
    }

    /// Look up a cached match outcome for `(element, selector)`.
    pub fn lookup(
        element: OpaqueElement,
        selector: *const RelativeSelector,
    ): RelativeSelectorCachedMatch? {
        if (_.len == 0) return null;
        const skey = SelectorKey.new(&selector.selector);
        let slot = RelativeSelectorCache.hash_pair(element, skey);
        let probes: usize = 0;
        while (probes < RELATIVE_CACHE_CAPACITY) {
            const entry = _.entries[slot];
            if (!entry.occupied) return null;
            if (entry.element.id == element.id && entry.selector.key == skey.key) {
                return entry.result;
            }
            slot = (slot + 1) & (RELATIVE_CACHE_CAPACITY - 1);
            probes += 1;
        }
        return null;
    }

    /// Clear all cached relative selector entries.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < RELATIVE_CACHE_CAPACITY) {
            _.entries[i].occupied = false;
            i += 1;
        }
        _.len = 0;
    }
}

/// Traversal granularity for `RelativeSelectorFilterMap`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RelativeTraversalKind {
    /// Direct children only.
    Children,
    /// Full descendant subtree.
    Descendants,
}

/// State of a slot in `RelativeSelectorFilterMap`.
@[Copy, Clone, PartialEq, Eq, Debug]
enum RelativeFilterState {
    /// Unused slot.
    Empty,
    /// Looked up once; filter will be materialized on the second lookup.
    LookupOnce,
    /// Bloom filter has been materialized for this `(element, traversal_kind)`.
    HasFilter,
}

/// Entry in `RelativeSelectorFilterMap`.
@[Clone]
struct RelativeFilterEntry {
    /// Slot state.
    state: RelativeFilterState,
    /// Element whose children/descendants are hashed into `filter`.
    element: OpaqueElement,
    /// Traversal scope (`Children` vs `Descendants`).
    kind: RelativeTraversalKind,
    /// Materialized bloom filter when `state == .HasFilter`.
    filter: BloomFilter,
}

/// Map of bloom filters for fast-rejecting `:has(...)` relative selectors.
///
/// Mirrors `selectors::relative_selector::filter::RelativeSelectorFilterMap`.
@cfg(FEATURE_RELATIVE_FILTER)
@[Clone]
pub struct RelativeSelectorFilterMap {
    /// Fixed pool of bloom filter entries.
    entries: [16]RelativeFilterEntry,
    /// Number of active entries.
    len: usize,

    /// Construct a new empty `RelativeSelectorFilterMap`.
    pub static fn new(): RelativeSelectorFilterMap {
        return RelativeSelectorFilterMap{
            entries: [RelativeFilterEntry{
                state: .Empty,
                element: OpaqueElement.new(0),
                kind: .Children,
                filter: BloomFilter.new(),
            }; 16],
            len: 0,
        };
    }

    /// Test whether `filter` can definitely reject `selector`.
    pub static fn fast_reject_with_filter(
        selector: *const RelativeSelector,
        quirks_mode: QuirksMode,
        filter: *const BloomFilter,
    ): bool {
        let hashes: [4]u32 = [0; 4];
        const count = collect_selector_hashes(
            &selector.selector,
            quirks_mode == .Quirks,
            hashes[0..4],
        );
        let i: usize = 0;
        while (i < count) {
            if (!filter.might_contain_hash(hashes[i])) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Look up an existing materialized filter for `(element, kind)`, if any.
    pub fn find_filter_index(element: OpaqueElement, kind: RelativeTraversalKind): usize? {
        let i: usize = 0;
        while (i < _.len) {
            if (_.entries[i].state == .HasFilter
                && _.entries[i].element.id == element.id
                && _.entries[i].kind == kind)
            {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Record a lookup for `(element, kind)` and return `true` if the caller should
    /// now materialize the bloom filter into the returned slot index.
    pub fn record_lookup(*_, element: OpaqueElement, kind: RelativeTraversalKind): usize? {
        let i: usize = 0;
        while (i < _.len) {
            if (_.entries[i].element.id == element.id && _.entries[i].kind == kind) {
                if (_.entries[i].state == .LookupOnce) {
                    _.entries[i].filter.clear();
                    return i;
                }
                return null;
            }
            i += 1;
        }
        if (_.len < RELATIVE_FILTER_CAPACITY) {
            const idx = _.len;
            _.entries[idx].state = .LookupOnce;
            _.entries[idx].element = element;
            _.entries[idx].kind = kind;
            _.len += 1;
        }
        return null;
    }

    /// Mark slot `idx` as having a fully populated bloom filter.
    pub fn mark_populated(*_, idx: usize) {
        if (idx < _.len) {
            _.entries[idx].state = .HasFilter;
        }
    }

    /// Clear all cached relative selector bloom filters.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.len) {
            _.entries[i].state = .Empty;
            _.entries[i].filter.clear();
            i += 1;
        }
        _.len = 0;
    }
}

/// Bundle of caches that speed up expensive selector matches (`:nth-*`, `:has()`).
///
/// Mirrors `selectors::context::SelectorCaches`.
@[Clone]
pub struct SelectorCaches {
    /// Cache for `:nth-child`, `:nth-last-child`, `:nth-of-type`, `:nth-last-of-type`.
    nth_index: NthIndexCache,
    /// Cache for `:has(...)` relative selector evaluations.
    relative_selector: RelativeSelectorCache,
    /// Bloom filter map for fast-rejecting `:has(...)` subtree traversals.
    relative_selector_filter_map: RelativeSelectorFilterMap,

    /// Construct a new empty `SelectorCaches`.
    pub static fn new(): SelectorCaches {
        return SelectorCaches{
            nth_index: NthIndexCache.new(),
            relative_selector: RelativeSelectorCache.new(),
            relative_selector_filter_map: RelativeSelectorFilterMap.new(),
        };
    }

    /// Clear all caches.
    pub fn clear(*_) {
        _.nth_index.clear();
        _.relative_selector.clear();
        _.relative_selector_filter_map.clear();
    }
}

/// State associated with selector matching across multiple selectors for an element.
///
/// Mirrors `selectors::context::MatchingContext`.
pub struct MatchingContext {
    /// Matching mode (`Normal` vs `ForStatelessPseudoElement`).
    matching_mode: MatchingMode,
    /// Optional ancestor Bloom filter for O(1) fast-rejection.
    bloom_filter: (*const BloomFilter)?,
    /// Optional `:scope` element identity (`null` means `:scope` matches `:root`).
    scope_element: OpaqueElement?,
    /// Optional current shadow host when matching `:host` / `:host()` rules.
    current_host: OpaqueElement?,
    /// Controls `:link` / `:visited` matching behavior.
    visited_handling: VisitedHandlingMode,
    /// Controls whether `@starting-style` rules are matched.
    include_starting_style: IncludeStartingStyle,
    /// Output flag set if any `@starting-style` rule was encountered.
    has_starting_style: bool,
    /// Whether the currently matched element is acting as a featureless element.
    featureless: bool,
    /// Current nesting depth (`:is`, `:where`, `:not`, `:has`, `:nth-child(.. of ..)`).
    nesting_level: usize,
    /// Whether matching is currently inside an odd number of `:not()` negations.
    in_negation: bool,
    /// Current anchor element when evaluating a `:has(...)` relative selector.
    current_relative_selector_anchor: OpaqueElement?,
    /// Document quirks mode.
    quirks_mode: QuirksMode,
    /// Whether selector invalidation flags should be recorded on elements.
    needs_selector_flags: NeedsSelectorFlags,
    /// Whether matching is running for DOM invalidation.
    matching_for_invalidation: MatchingForInvalidation,
    /// Mutable reference to shared selector caches.
    selector_caches: *SelectorCaches,
    /// Precomputed case sensitivity for class and ID selectors.
    classes_and_ids_case_sensitivity: CaseSensitivity,

    /// Construct a new `MatchingContext` with default unvisited link handling.
    pub static fn new(
        matching_mode: MatchingMode,
        bloom_filter: (*const BloomFilter)?,
        selector_caches: *SelectorCaches,
        quirks_mode: QuirksMode,
        needs_selector_flags: NeedsSelectorFlags,
        matching_for_invalidation: MatchingForInvalidation,
    ): MatchingContext {
        return MatchingContext.new_for_visited(
            matching_mode,
            bloom_filter,
            selector_caches,
            .AllLinksUnvisited,
            .No,
            quirks_mode,
            needs_selector_flags,
            matching_for_invalidation,
        );
    }

    /// Construct a new `MatchingContext` with explicit `VisitedHandlingMode` and `IncludeStartingStyle`.
    pub static fn new_for_visited(
        matching_mode: MatchingMode,
        bloom_filter: (*const BloomFilter)?,
        selector_caches: *SelectorCaches,
        visited_handling: VisitedHandlingMode,
        include_starting_style: IncludeStartingStyle,
        quirks_mode: QuirksMode,
        needs_selector_flags: NeedsSelectorFlags,
        matching_for_invalidation: MatchingForInvalidation,
    ): MatchingContext {
        return MatchingContext{
            matching_mode: matching_mode,
            bloom_filter: bloom_filter,
            scope_element: null,
            current_host: null,
            visited_handling: visited_handling,
            include_starting_style: include_starting_style,
            has_starting_style: false,
            featureless: false,
            nesting_level: 0,
            in_negation: false,
            current_relative_selector_anchor: null,
            quirks_mode: quirks_mode,
            needs_selector_flags: needs_selector_flags,
            matching_for_invalidation: matching_for_invalidation,
            selector_caches: selector_caches,
            classes_and_ids_case_sensitivity: quirks_mode.classes_and_ids_case_sensitivity(),
        };
    }

    /// Return whether we are currently inside a nested selector.
    pub fn is_nested(): bool {
        return _.nesting_level != 0;
    }

    /// Return whether we are currently inside a `:not(..)` selector.
    pub fn in_negation_context(): bool {
        return _.in_negation;
    }

    /// Return the document quirks mode.
    pub fn get_quirks_mode(): QuirksMode {
        return _.quirks_mode;
    }

    /// Return the current matching mode.
    pub fn get_matching_mode(): MatchingMode {
        return _.matching_mode;
    }

    /// Return whether selector invalidation flags need to be recorded.
    pub fn needs_flags(): bool {
        return _.needs_selector_flags == .Yes;
    }

    /// Return whether we are matching for invalidation.
    pub fn is_matching_for_invalidation(): bool {
        return _.matching_for_invalidation.is_for_invalidation();
    }

    /// Return `null` if not matching for invalidation, `false` for `Yes`, `true` for `YesForComparison`.
    pub fn matching_for_invalidation_comparison(): bool? {
        if (_.matching_for_invalidation == .No) return null;
        if (_.matching_for_invalidation == .Yes) return false;
        return true;
    }

    /// Return the case sensitivity for `.class` and `#id` matching.
    pub fn get_classes_and_ids_case_sensitivity(): CaseSensitivity {
        return _.classes_and_ids_case_sensitivity;
    }

    /// Return the active `VisitedHandlingMode`.
    pub fn get_visited_handling(): VisitedHandlingMode {
        return _.visited_handling;
    }

    /// Return whether the currently matched element is featureless.
    pub fn is_featureless(): bool {
        return _.featureless;
    }

    /// Return the current shadow host identity, if any.
    pub fn shadow_host(): OpaqueElement? {
        return _.current_host;
    }

    /// Return the current `:has(...)` relative selector anchor identity, if any.
    pub fn relative_selector_anchor(): OpaqueElement? {
        return _.current_relative_selector_anchor;
    }

    /// Enter one level of selector nesting.
    pub fn enter_nest(*_) {
        _.nesting_level += 1;
    }

    /// Exit one level of selector nesting.
    pub fn exit_nest(*_) {
        if (_.nesting_level > 0) {
            _.nesting_level -= 1;
        }
    }

    /// Toggle negation state and enter nesting; returns previous `in_negation`.
    pub fn enter_negation(*_): bool {
        const prev = _.in_negation;
        _.in_negation = !_.in_negation;
        _.nesting_level += 1;
        return prev;
    }

    /// Restore negation state and exit nesting.
    pub fn exit_negation(*_, prev: bool) {
        _.in_negation = prev;
        if (_.nesting_level > 0) {
            _.nesting_level -= 1;
        }
    }

    /// Set `featureless` flag and return the previous value.
    pub fn swap_featureless(*_, val: bool): bool {
        const prev = _.featureless;
        _.featureless = val;
        return prev;
    }

    /// Set `visited_handling` and return the previous value.
    pub fn swap_visited_handling(*_, mode: VisitedHandlingMode): VisitedHandlingMode {
        const prev = _.visited_handling;
        _.visited_handling = mode;
        return prev;
    }

    /// Set `current_host` and return the previous value.
    pub fn swap_shadow_host(*_, host: OpaqueElement?): OpaqueElement? {
        const prev = _.current_host;
        _.current_host = host;
        return prev;
    }

    /// Set `scope_element` and return the previous value.
    pub fn swap_scope_element(*_, scope: OpaqueElement?): OpaqueElement? {
        const prev = _.scope_element;
        _.scope_element = scope;
        return prev;
    }

    /// Set `current_relative_selector_anchor` and enter nesting; returns previous anchor.
    pub fn enter_relative_selector(*_, anchor: OpaqueElement): OpaqueElement? {
        const prev = _.current_relative_selector_anchor;
        _.current_relative_selector_anchor = anchor;
        _.nesting_level += 1;
        return prev;
    }

    /// Restore `current_relative_selector_anchor` and exit nesting.
    pub fn exit_relative_selector(*_, prev: OpaqueElement?) {
        _.current_relative_selector_anchor = prev;
        if (_.nesting_level > 0) {
            _.nesting_level -= 1;
        }
    }
}
