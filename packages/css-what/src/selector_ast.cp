// Source: crates.io/selectors (https://github.com/servo/stylo)
// Selector, SelectorList, RelativeSelector, iterators, AncestorHashes, and CSS lexer cursor.

import { isAlpha, isDigit, isSpace } from "cap:ascii";
import { CssWriter, ToCss } from "./sink.cp";
import { ascii_to_lower, is_selector_whitespace, str_eq } from "./attr.cp";
import { BLOOM_HASH_MASK, bloom_hash_str } from "./bloom.cp";
import {
    Combinator,
    CombinatorComposition,
    Component,
    ComponentKind,
    GenericPseudoElement,
    MAX_SELECTOR_COMPONENTS,
    MAX_SELECTOR_LIST_LEN,
    RelativeSelectorMatchHint,
    SelectorFlags,
    SourceLocation,
    Specificity,
    SpecificityAndFlags,
} from "./parser_types.cp";

/// Feature flag mirroring `selectors`'s `to_shmem` optional feature.
const FEATURE_TO_SHMEM: bool = true;

///
/// Mirrors `selectors::parser::SelectorKey`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectorKey {
    /// Stable hash/identity key.
    key: usize,

    /// Construct a `SelectorKey` from a raw `usize`.
    pub static fn from_usize(key: usize): SelectorKey {
        return SelectorKey{ key: key };
    }

    /// Compute a stable key from a `Selector`'s specificity, length, and first component.
    pub static fn new(selector: *const Selector): SelectorKey {
        let h: u64 = (selector.header.specificity as u64) ^ ((selector.header.flags.bits as u64) << 32);
        h = (h *% 0x517cc1b727220a95) ^ (selector.count as u64);
        if (selector.count > 0) {
            h = (h *% 0x517cc1b727220a95) ^ (bloom_hash_str(selector.components[0].text) as u64);
        }
        return SelectorKey{ key: h as usize };
    }
}

/// A parsed CSS selector storing its components in matching order (right-to-left
/// across combinators, left-to-right within each compound selector) along with
/// precomputed `SpecificityAndFlags`.
///
/// Mirrors `selectors::parser::Selector`.
@[Clone, PartialEq, Eq, Debug]
pub struct Selector {
    /// Precomputed specificity and structural flags.
    header: SpecificityAndFlags,
    /// Inline component array stored in match order.
    components: [64]Component,
    /// Active component count (`<= MAX_SELECTOR_COMPONENTS`).
    count: usize,

    /// Construct an empty `Selector`.
    pub static fn empty(): Selector {
        return Selector{
            header: SpecificityAndFlags.zero(),
            components: [Component.explicit_universal_type(); 64],
            count: 0,
        };
    }

    /// Construct a single `:scope` selector (with class-like specificity).
    pub static fn scope(): Selector {
        let s = Selector.empty();
        s.header = SpecificityAndFlags.new(
            Specificity.single_class_like().to_u32(),
            SelectorFlags.from_bits(SelectorFlags.HAS_SCOPE),
        );
        s.components[0] = Component.scope();
        s.count = 1;
        return s;
    }

    /// Construct a single implicit `:scope` selector (zero specificity).
    pub static fn implicit_scope(): Selector {
        let s = Selector.empty();
        s.header = SpecificityAndFlags.new(
            0,
            SelectorFlags.from_bits(SelectorFlags.HAS_SCOPE),
        );
        s.components[0] = Component.implicit_scope();
        s.count = 1;
        return s;
    }

    /// Construct an invalid selector preserving `raw` for forgiving `:is()` / `:where()`.
    pub static fn new_invalid(raw: string): Selector {
        let s = Selector.empty();
        let has_parent = false;
        let i: usize = 0;
        while (i < raw.len) {
            if (raw[i] == '&') {
                has_parent = true;
                break;
            }
            i += 1;
        }
        let sel_flags = SelectorFlags.empty();
        if (has_parent) {
            sel_flags.insert_bits(SelectorFlags.HAS_PARENT);
        }
        s.header = SpecificityAndFlags.new(0, sel_flags);
        s.components[0] = Component.invalid(raw);
        s.count = 1;
        return s;
    }

    /// Return the 30-bit packed specificity of this selector.
    pub fn specificity(): u32 {
        return _.header.specificity;
    }

    /// Return the structural `SelectorFlags` of this selector.
    pub fn flags(): SelectorFlags {
        return _.header.flags;
    }

    /// Return the number of components (simple selectors + combinators).
    pub fn len(): usize {
        return _.count;
    }

    /// Return true if this selector has no components.
    pub fn is_empty(): bool {
        return _.count == 0;
    }

    /// Return a read-only slice of components in match order (right-to-left).
    pub fn as_slice(): []const Component {
        return _.components[0.._.count];
    }

    /// Whether this selector contains a pseudo-element.
    pub fn has_pseudo_element(): bool {
        return _.header.flags.intersects_bits(SelectorFlags.HAS_PSEUDO);
    }

    /// Whether this selector contains a CSS nesting `&` parent selector.
    pub fn has_parent_selector(): bool {
        return _.header.flags.intersects_bits(SelectorFlags.HAS_PARENT);
    }

    /// Whether this selector contains `:scope` or implicit `:scope`.
    pub fn has_scope_selector(): bool {
        return _.header.flags.intersects_bits(SelectorFlags.HAS_SCOPE);
    }

    /// Whether this selector contains `::slotted()`.
    pub fn is_slotted(): bool {
        return _.header.flags.intersects_bits(SelectorFlags.HAS_SLOTTED);
    }

    /// Whether this selector contains `::part()`.
    pub fn is_part(): bool {
        return _.header.flags.intersects_bits(SelectorFlags.HAS_PART);
    }

    /// Return the part-name string if this selector contains `::part(...)`.
    pub fn parts(): string? {
        if (!_.is_part()) return null;
        let i: usize = 0;
        while (i < _.count) {
            if (_.components[i].kind == .Part) {
                return _.components[i].text;
            }
            i += 1;
        }
        return null;
    }

    /// Return the rightmost `GenericPseudoElement`, if any.
    pub fn pseudo_element(): GenericPseudoElement? {
        if (!_.has_pseudo_element()) return null;
        let i: usize = 0;
        while (i < _.count) {
            if (_.components[i].kind == .Combinator) break;
            if (_.components[i].kind == .PseudoElement) {
                return _.components[i].pseudo_element;
            }
            i += 1;
        }
        return null;
    }

    /// Return true if this selector (excluding pseudo-elements) matches every element.
    pub fn is_universal(): bool {
        let i: usize = 0;
        while (i < _.count) {
            const c = _.components[i];
            const ok = c.kind == .ExplicitUniversalType
                || c.kind == .ExplicitAnyNamespace
                || c.kind == .PseudoElement
                || (c.kind == .Combinator && c.combinator == .PseudoElement);
            if (!ok) return false;
            i += 1;
        }
        return true;
    }

    /// Return the combinator at `index` in match order (0 = rightmost).
    pub fn combinator_at_match_order(index: usize): Combinator {
        if (index < _.count && _.components[index].kind == .Combinator) {
            return _.components[index].combinator;
        }
        return .Descendant;
    }

    /// Return the combinator at `index` in parse order (0 = leftmost).
    pub fn combinator_at_parse_order(index: usize): Combinator {
        if (index < _.count) {
            const rev_idx = _.count - index - 1;
            if (_.components[rev_idx].kind == .Combinator) {
                return _.components[rev_idx].combinator;
            }
        }
        return .Descendant;
    }

    /// Return true if `offset` points to the rightmost (subject) compound selector
    /// or its pseudo-element.
    pub fn is_rightmost(offset: usize): bool {
        if (offset == 0) return true;
        return _.combinator_at_match_order(offset - 1) == .PseudoElement;
    }

    /// Create a match-order `SelectorIter` starting at index 0.
    pub fn iter(): SelectorIter {
        return SelectorIter.new(_.components[0.._.count], 0, _.count);
    }

    /// Create a match-order `SelectorIter` starting at `offset`.
    pub fn iter_from(offset: usize): SelectorIter {
        let start = offset;
        if (start > _.count) start = _.count;
        return SelectorIter.new(_.components[0.._.count], start, _.count);
    }

    /// Create a match-order `SelectorIter` skipping the trailing `RelativeSelectorAnchor`
    /// and its combinator (the last 2 components in match order).
    pub fn iter_skip_relative_selector_anchor(): SelectorIter {
        let end = _.count;
        if (end >= 2) {
            end = end - 2;
        } else {
            end = 0;
        }
        return SelectorIter.new(_.components[0.._.count], 0, end);
    }

    /// Serialize this selector in canonical CSSOM order (parse order, left-to-right).
    pub fn serialize_css(dest: *CssWriter): bool {
        if (_.count == 0) return true;
        // Split match-order slice into compound ranges delimited by Combinator components.
        let starts: [64]usize = [0; 64];
        let ends: [64]usize = [0; 64];
        let combs: [64]Combinator = [.Descendant; 64];
        let has_comb: [64]bool = [false; 64];
        let num_compounds: usize = 0;

        let pos: usize = 0;
        while (pos <= _.count && num_compounds < 64) {
            const c_start = pos;
            while (pos < _.count && !_.components[pos].is_combinator()) {
                pos += 1;
            }
            starts[num_compounds] = c_start;
            ends[num_compounds] = pos;
            if (pos < _.count && _.components[pos].is_combinator()) {
                combs[num_compounds] = _.components[pos].combinator;
                has_comb[num_compounds] = true;
                pos += 1;
            } else {
                has_comb[num_compounds] = false;
            }
            num_compounds += 1;
            if (pos >= _.count && !has_comb[num_compounds - 1]) {
                break;
            }
        }

        // Emit compounds in reverse (left-to-right parse order).
        let idx: usize = num_compounds;
        while (idx > 0) {
            idx -= 1;
            const c_start = starts[idx];
            const c_end = ends[idx];
            const c_len = c_end - c_start;

            // The combinator to the RIGHT of this compound in parse order is combs[idx - 1].
            const has_right_comb = idx > 0 && has_comb[idx - 1];
            let right_comb: Combinator = .Descendant;
            if (has_right_comb) {
                right_comb = combs[idx - 1];
            }

            if (c_len > 0) {
                const first = _.components[c_start];
                if (first.kind == .RelativeSelectorAnchor || first.kind == .ImplicitScope) {
                    if (has_right_comb) {
                        if (!right_comb.to_css_relative(dest)) return false;
                    }
                    continue;
                }

                let can_elide_ns = true;
                let first_non_ns: usize = 0;
                if (first.kind == .ExplicitAnyNamespace
                    || first.kind == .ExplicitNoNamespace
                    || first.kind == .Namespace)
                {
                    can_elide_ns = false;
                    first_non_ns = 1;
                } else if (first.kind == .DefaultNamespace) {
                    can_elide_ns = true;
                    first_non_ns = 1;
                }

                let only_universal = false;
                if (first_non_ns + 1 == c_len && _.components[c_start + first_non_ns].kind == .ExplicitUniversalType) {
                    if (!(has_right_comb && (right_comb == .PseudoElement || right_comb == .SlotAssignment))) {
                        only_universal = true;
                    }
                }

                let j: usize = c_start;
                while (j < c_end) {
                    const comp = _.components[j];
                    if (!only_universal && comp.kind == .ExplicitUniversalType && can_elide_ns) {
                        j += 1;
                        continue;
                    }
                    if (!comp.serialize_css(dest)) return false;
                    j += 1;
                }
            }

            if (has_right_comb) {
                if (!right_comb.to_css_internal(dest, true)) return false;
            }
        }
        return true;
    }
}

@cfg(FEATURE_TO_SHMEM)
impl ToCss for Selector {
    fn to_css(dest: *CssWriter): bool {
        return _.serialize_css(dest);
    }
}

/// Match-order (right-to-left) compound iterator over a `Selector`'s components.
///
/// Yields simple selectors within the current compound selector until a
/// `Combinator` is encountered, at which point `next()` returns `null` and
/// `next_sequence()` returns the combinator and advances to the next compound.
///
/// Mirrors `selectors::parser::SelectorIter`.
@[Copy, Clone, Debug]
pub struct SelectorIter {
    /// Backing slice of components in match order.
    slice: []const Component,
    /// Current cursor index.
    pos: usize,
    /// Exclusive end index.
    end: usize,
    /// Combinator buffered when `next()` hit a combinator boundary.
    next_combinator: Combinator?,

    /// Construct a `SelectorIter` over `slice[start..end]`.
    pub static fn new(slice: []const Component, start: usize, end: usize): SelectorIter {
        return SelectorIter{
            slice: slice,
            pos: start,
            end: end,
            next_combinator: null,
        };
    }

    /// Yield the next simple selector in the current compound, or `null` at a
    /// combinator boundary or end of selector.
    pub fn next(*_): Component? {
        if (_.pos >= _.end) {
            return null;
        }
        const c = _.slice[_.pos];
        _.pos += 1;
        if (c.kind == .Combinator) {
            _.next_combinator = c.combinator;
            return null;
        }
        return c;
    }

    /// Consume and return the buffered combinator to advance to the next compound sequence.
    pub fn next_sequence(*_): Combinator? {
        const comb = _.next_combinator;
        _.next_combinator = null;
        return comb;
    }

    /// Return the number of remaining components (simple selectors + combinators).
    pub fn selector_length(): usize {
        if (_.pos >= _.end) return 0;
        return _.end - _.pos;
    }

    /// Check whether the remaining components in this compound match for a stateless
    /// pseudo-element.
    pub fn matches_for_stateless_pseudo_element(*_): bool {
        let first = _.next();
        if (first == null) return true;
        if (!first.?.matches_for_stateless_pseudo_element()) return false;
        while (true) {
            const next_c = _.next();
            if (next_c == null) break;
            if (!next_c.?.matches_for_stateless_pseudo_element()) return false;
        }
        return true;
    }
}

/// Iterator over all `Combinator`s in a `Selector` (excluding nested pseudo-classes).
///
/// Mirrors `selectors::parser::CombinatorIter`.
@[Copy, Clone, Debug]
pub struct CombinatorIter {
    /// Underlying `SelectorIter`.
    inner: SelectorIter,

    /// Construct a `CombinatorIter`, advancing to the first combinator.
    pub static fn new(inner: SelectorIter): CombinatorIter {
        let it = CombinatorIter{ inner: inner };
        it.consume_non_combinators();
        return it;
    }

    fn consume_non_combinators(*_) {
        while (_.inner.next() != null) {}
    }

    /// Yield the next `Combinator`, or `null` when exhausted.
    pub fn next(*_): Combinator? {
        const result = _.inner.next_sequence();
        _.consume_non_combinators();
        return result;
    }
}

/// Iterator over all simple selector components belonging to ancestor compounds
/// (compounds separated by `Child` or `Descendant` combinators).
///
/// Mirrors `selectors::parser::AncestorIter`.
@[Copy, Clone, Debug]
pub struct AncestorIter {
    /// Underlying `SelectorIter`.
    inner: SelectorIter,

    /// Construct an `AncestorIter`, skipping the subject compound.
    pub static fn new(inner: SelectorIter): AncestorIter {
        let it = AncestorIter{ inner: inner };
        it.skip_until_ancestor();
        return it;
    }

    /// Skip the current compound and any non-ancestor sibling compounds.
    pub fn skip_until_ancestor(*_) {
        while (true) {
            while (_.inner.next() != null) {}
            const comb = _.inner.next_sequence();
            if (comb == null) break;
            if (comb.? == .Child || comb.? == .Descendant) {
                break;
            }
        }
    }

    /// Yield the next ancestor `Component`, or `null` when exhausted.
    pub fn next(*_): Component? {
        const n = _.inner.next();
        if (n != null) return n;
        const comb = _.inner.next_sequence();
        if (comb != null) {
            if (comb.? != .Child && comb.? != .Descendant) {
                _.skip_until_ancestor();
            }
        }
        return _.inner.next();
    }
}

/// A comma-separated list of parsed `Selector`s.
///
/// Mirrors `selectors::parser::SelectorList`.
@[Clone, PartialEq, Eq, Debug]
pub struct SelectorList {
    /// Inline array of selectors.
    selectors: [32]Selector,
    /// Number of active selectors (`<= MAX_SELECTOR_LIST_LEN`).
    count: usize,

    /// Construct an empty `SelectorList`.
    pub static fn empty(): SelectorList {
        return SelectorList{
            selectors: [Selector.empty(); 32],
            count: 0,
        };
    }

    /// Construct a `SelectorList` containing a single selector.
    pub static fn from_one(selector: Selector): SelectorList {
        let list = SelectorList.empty();
        list.selectors[0] = selector;
        list.count = 1;
        return list;
    }

    /// Construct a `SelectorList` containing a single `:scope` selector.
    pub static fn scope(): SelectorList {
        return SelectorList.from_one(Selector.scope());
    }

    /// Construct a `SelectorList` containing a single implicit `:scope` selector.
    pub static fn implicit_scope(): SelectorList {
        return SelectorList.from_one(Selector.implicit_scope());
    }

    /// Append a selector to the list; returns false if capacity is exceeded.
    pub fn push(*_, selector: Selector): bool {
        if (_.count >= MAX_SELECTOR_LIST_LEN) {
            return false;
        }
        _.selectors[_.count] = selector;
        _.count += 1;
        return true;
    }

    /// Return the number of selectors in this list.
    pub fn len(): usize {
        return _.count;
    }

    /// Return true if the list is empty.
    pub fn is_empty(): bool {
        return _.count == 0;
    }

    /// Return a read-only slice of the selectors.
    pub fn slice(): []const Selector {
        return _.selectors[0.._.count];
    }

    /// Serialize this selector list as comma-separated CSS selectors.
    pub fn serialize_css(dest: *CssWriter): bool {
        let i: usize = 0;
        while (i < _.count) {
            if (i > 0) {
                if (!dest.write_str(", ")) return false;
            }
            if (!_.selectors[i].serialize_css(dest)) return false;
            i += 1;
        }
        return true;
    }
}

impl ToCss for SelectorList {
    fn to_css(dest: *CssWriter): bool {
        return _.serialize_css(dest);
    }
}

/// Storage for a `:has(...)` relative selector with its precomputed `RelativeSelectorMatchHint`.
///
/// Mirrors `selectors::parser::RelativeSelector`.
@[Clone, PartialEq, Eq, Debug]
pub struct RelativeSelector {
    /// Precomputed match-space constraining hint.
    match_hint: RelativeSelectorMatchHint,
    /// Underlying selector starting with `RelativeSelectorAnchor` + relative combinator.
    selector: Selector,

    /// Construct a `RelativeSelector` from a parsed relative `Selector`.
    pub static fn from_selector(selector: Selector): RelativeSelector {
        let composition = CombinatorComposition.empty();
        let comb_iter = CombinatorIter.new(selector.iter_skip_relative_selector_anchor());
        while (true) {
            const c = comb_iter.next();
            if (c == null) break;
            if (c.? == .Descendant || c.? == .Child) {
                composition.insert_bits(CombinatorComposition.DESCENDANTS);
            } else if (c.? == .NextSibling || c.? == .LaterSibling) {
                composition.insert_bits(CombinatorComposition.SIBLINGS);
            }
            if (composition.is_all()) break;
        }
        const hint = RelativeSelectorMatchHint.new(
            selector.combinator_at_parse_order(1),
            composition.intersects_bits(CombinatorComposition.DESCENDANTS),
            composition.intersects_bits(CombinatorComposition.SIBLINGS),
        );
        return RelativeSelector{
            match_hint: hint,
            selector: selector,
        };
    }
}

/// Combinator counts within a `RelativeSelector` (used for invalidation analysis).
///
/// Mirrors `selectors::parser::RelativeSelectorCombinatorCount`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RelativeSelectorCombinatorCount {
    /// Leading relative combinator (`>`, ` `, `+`, `~`).
    relative_combinator: Combinator,
    /// Number of child or descendant combinators after the leading combinator.
    child_or_descendants: usize,
    /// Number of sibling combinators after the leading combinator.
    adjacent_or_next_siblings: usize,

    /// Compute combinator counts for `relative_selector`.
    pub static fn new(relative_selector: *const RelativeSelector): RelativeSelectorCombinatorCount {
        let result = RelativeSelectorCombinatorCount{
            relative_combinator: relative_selector.selector.combinator_at_parse_order(1),
            child_or_descendants: 0,
            adjacent_or_next_siblings: 0,
        };
        let comb_iter = CombinatorIter.new(relative_selector.selector.iter_skip_relative_selector_anchor());
        while (true) {
            const c = comb_iter.next();
            if (c == null) break;
            if (c.? == .Descendant || c.? == .Child) {
                result.child_or_descendants += 1;
            } else if (c.? == .NextSibling || c.? == .LaterSibling) {
                result.adjacent_or_next_siblings += 1;
            }
        }
        return result;
    }

    /// Derive the `RelativeSelectorMatchHint` from the counted combinators.
    pub fn get_match_hint(): RelativeSelectorMatchHint {
        return RelativeSelectorMatchHint.new(
            _.relative_combinator,
            _.child_or_descendants != 0,
            _.adjacent_or_next_siblings != 0,
        );
    }
}

/// Precomputed 4-hash Bloom filter summary packed into 3 `u32` words
/// (the 4th 24-bit hash is packed into the top 8 bits of each of the first 3 words).
///
/// Mirrors `selectors::parser::AncestorHashes`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AncestorHashes {
    /// Three packed 32-bit hash words storing up to four 24-bit Bloom hashes.
    packed_hashes: [3]u32,

    /// Compute `AncestorHashes` for `selector` under `is_quirks_mode`.
    pub static fn new(selector: *const Selector, is_quirks_mode: bool): AncestorHashes {
        let hashes: [4]u32 = [0; 4];
        let len: usize = 0;
        let iter = AncestorIter.new(selector.iter());
        while (len < 4) {
            const comp = iter.next();
            if (comp == null) break;
            const h = component_bloom_hash(comp.?, is_quirks_mode);
            if (h != null) {
                hashes[len] = h.? & BLOOM_HASH_MASK;
                len += 1;
            }
        }
        if (len == 4) {
            const fourth = hashes[3];
            hashes[0] = hashes[0] | ((fourth & 0x000000ff) << 24);
            hashes[1] = hashes[1] | ((fourth & 0x0000ff00) << 16);
            hashes[2] = hashes[2] | ((fourth & 0x00ff0000) << 8);
        }
        return AncestorHashes{
            packed_hashes: [hashes[0], hashes[1], hashes[2]],
        };
    }

    /// Reassemble and return the fourth 24-bit hash packed into the top bytes.
    pub fn fourth_hash(): u32 {
        return ((_.packed_hashes[0] & 0xff000000) >> 24)
            | ((_.packed_hashes[1] & 0xff000000) >> 16)
            | ((_.packed_hashes[2] & 0xff000000) >> 8);
    }

    /// Return the `i`-th unpacked 24-bit hash (`0 <= i < 4`).
    pub fn hash_at(i: usize): u32 {
        if (i < 3) {
            return _.packed_hashes[i] & BLOOM_HASH_MASK;
        }
        if (i == 3) {
            return _.fourth_hash();
        }
        return 0;
    }
}

/// Extract a 24-bit Bloom filter hash from a single `Component`, or `null` if
/// the component cannot safely contribute to fast Bloom rejection.
pub fn component_bloom_hash(comp: Component, is_quirks_mode: bool): u32? {
    if (comp.kind == .LocalName) {
        if (!str_eq(comp.text, comp.text2)) {
            return null;
        }
        return bloom_hash_str(comp.text);
    }
    if (comp.kind == .DefaultNamespace || comp.kind == .Namespace) {
        return bloom_hash_str(comp.text);
    }
    if ((comp.kind == .ID || comp.kind == .Class) && !is_quirks_mode) {
        return bloom_hash_str(comp.text);
    }
    return null;
}

/// Collect up to 4 Bloom hashes from the rightmost compound of `selector`.
pub fn collect_selector_hashes(
    selector: *const Selector,
    is_quirks_mode: bool,
    out_hashes: []u32,
): usize {
    let len: usize = 0;
    let iter = selector.iter();
    while (len < out_hashes.len) {
        const comp = iter.next();
        if (comp == null) break;
        const h = component_bloom_hash(comp.?, is_quirks_mode);
        if (h != null) {
            out_hashes[len] = h.? & BLOOM_HASH_MASK;
            len += 1;
        }
    }
    return len;
}

/// Return the empty namespace URL string (`""`).
///
/// Mirrors `selectors::parser::namespace_empty_string`.
pub fn namespace_empty_string(): string {
    return "";
}

/// Return true if `name` is a legacy CSS2.1 single-colon pseudo-element
/// (`before`, `after`, `first-line`, `first-letter`).
///
/// Mirrors `selectors::parser::is_css2_pseudo_element`.
pub fn is_css2_pseudo_element(name: string): bool {
    return str_eq(name, "before")
        || str_eq(name, "after")
        || str_eq(name, "first-line")
        || str_eq(name, "first-letter")
        || str_eq(name, "BEFORE")
        || str_eq(name, "AFTER")
        || str_eq(name, "FIRST-LINE")
        || str_eq(name, "FIRST-LETTER");
}

/// Feature flag for WHATWG HTML ASCII case-insensitive attribute table.
const FEATURE_HTML_ATTR_TABLE: bool = true;

/// Returns true if `local_name` (expected ASCII lowercase) is one of the 46 HTML
/// attributes whose values are matched ASCII case-insensitively in HTML documents.
///
/// Mirrors `build.rs` / `ASCII_CASE_INSENSITIVE_HTML_ATTRIBUTES` from `selectors-0.33.0`
/// (<https://html.spec.whatwg.org/multipage/#selectors>).
@cfg(FEATURE_HTML_ATTR_TABLE)
pub fn is_ascii_case_insensitive_html_attribute(local_name: string): bool {
    if (local_name.len < 3 || local_name.len > 14) return false;
    const first = local_name[0];
    if (first == 'a') {
        return str_eq(local_name, "accept")
            || str_eq(local_name, "accept-charset")
            || str_eq(local_name, "align")
            || str_eq(local_name, "alink")
            || str_eq(local_name, "axis");
    }
    if (first == 'b') return str_eq(local_name, "bgcolor");
    if (first == 'c') {
        return str_eq(local_name, "charset")
            || str_eq(local_name, "checked")
            || str_eq(local_name, "clear")
            || str_eq(local_name, "codetype")
            || str_eq(local_name, "color")
            || str_eq(local_name, "compact");
    }
    if (first == 'd') {
        return str_eq(local_name, "declare")
            || str_eq(local_name, "defer")
            || str_eq(local_name, "dir")
            || str_eq(local_name, "direction")
            || str_eq(local_name, "disabled");
    }
    if (first == 'e') return str_eq(local_name, "enctype");
    if (first == 'f') return str_eq(local_name, "face") || str_eq(local_name, "frame");
    if (first == 'h') return str_eq(local_name, "hreflang") || str_eq(local_name, "http-equiv");
    if (first == 'l') {
        return str_eq(local_name, "lang")
            || str_eq(local_name, "language")
            || str_eq(local_name, "link");
    }
    if (first == 'm') {
        return str_eq(local_name, "media")
            || str_eq(local_name, "method")
            || str_eq(local_name, "multiple");
    }
    if (first == 'n') {
        return str_eq(local_name, "nohref")
            || str_eq(local_name, "noresize")
            || str_eq(local_name, "noshade")
            || str_eq(local_name, "nowrap");
    }
    if (first == 'r') {
        return str_eq(local_name, "readonly")
            || str_eq(local_name, "rel")
            || str_eq(local_name, "rev")
            || str_eq(local_name, "rules");
    }
    if (first == 's') {
        return str_eq(local_name, "scope")
            || str_eq(local_name, "scrolling")
            || str_eq(local_name, "selected")
            || str_eq(local_name, "shape");
    }
    if (first == 't') {
        return str_eq(local_name, "target")
            || str_eq(local_name, "text")
            || str_eq(local_name, "type");
    }
    if (first == 'v') {
        return str_eq(local_name, "valign")
            || str_eq(local_name, "valuetype")
            || str_eq(local_name, "vlink");
    }
    return false;
}

/// Returns true if `s` contains no ASCII uppercase characters (`'A'..='Z'`).
pub fn is_all_ascii_lowercase(s: string): bool {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] >= 'A' && s[i] <= 'Z') return false;
        i += 1;
    }
    return true;
}

/// Convert `s` to ASCII lowercase into `out` and return the lowercased slice.
/// If `s` is already all lowercase, returns `s` directly without copying.
pub fn to_ascii_lowercase_buf(s: string, out: []u8): string {
    if (is_all_ascii_lowercase(s)) {
        return s;
    }
    let n = s.len;
    if (n > out.len) n = out.len;
    let i: usize = 0;
    while (i < n) {
        out[i] = ascii_to_lower(s[i]);
        i += 1;
    }
    return out[0..n] as string;
}

/// Returns true if byte `c` can start a CSS identifier (excluding leading backslash).
pub fn is_ident_start_byte(c: u8): bool {
    return isAlpha(c) || c == '_' || c == '-' || c >= 0x80;
}

/// Returns true if byte `c` can continue a CSS identifier.
pub fn is_ident_continue_byte(c: u8): bool {
    return is_ident_start_byte(c) || isDigit(c);
}

/// Saved cursor position inside `CssInput` for backtracking.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CssInputState {
    /// Byte offset in input.
    pos: usize,
    /// Current 0-based line number.
    line: u32,
    /// Current 0-based column number.
    column: u32,
}

/// Zero-allocation CSS selector lexer/cursor over a UTF-8 `string` slice.
@[Copy, Clone, Debug]
pub struct CssInput {
    /// Source CSS selector string.
    src: string,
    /// Current byte position.
    pos: usize,
    /// Current 0-based line.
    line: u32,
    /// Current 0-based column.
    column: u32,

    /// Construct a new `CssInput` positioned at byte 0.
    pub static fn new(src: string): CssInput {
        return CssInput{ src: src, pos: 0, line: 0, column: 0 };
    }

    /// Save the current scanner state for potential backtracking.
    pub fn state(): CssInputState {
        return CssInputState{ pos: _.pos, line: _.line, column: _.column };
    }

    /// Restore a previously saved scanner state.
    pub fn reset(*_, st: CssInputState) {
        _.pos = st.pos;
        _.line = st.line;
        _.column = st.column;
    }

    /// Return the current `SourceLocation`.
    pub fn location(): SourceLocation {
        return SourceLocation.new(_.line, _.column);
    }

    /// Return true if all input bytes have been consumed.
    pub fn is_exhausted(): bool {
        return _.pos >= _.src.len;
    }

    /// Peek the current byte without advancing, or `null` at EOF.
    pub fn peek(): u8? {
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    /// Peek byte at `_.pos + offset`, or `null` if out of bounds.
    pub fn peek_at(offset: usize): u8? {
        if (_.pos + offset >= _.src.len) return null;
        return _.src[_.pos + offset];
    }

    /// Advance by one byte, updating line/column tracking.
    pub fn advance(*_): u8? {
        if (_.pos >= _.src.len) return null;
        const b = _.src[_.pos];
        _.pos += 1;
        if (b == '\n') {
            _.line += 1;
            _.column = 0;
        } else {
            _.column += 1;
        }
        return b;
    }

    /// Skip CSS whitespace and `/* ... */` comments; returns true if any whitespace was skipped.
    pub fn skip_whitespace(*_): bool {
        let skipped = false;
        while (_.pos < _.src.len) {
            const b = _.src[_.pos];
            if (is_selector_whitespace(b) || isSpace(b)) {
                * = _.advance();
                skipped = true;
                continue;
            }
            if (b == '/' && _.pos + 1 < _.src.len && _.src[_.pos + 1] == '*') {
                * = _.advance();
                * = _.advance();
                skipped = true;
                while (_.pos + 1 < _.src.len) {
                    if (_.src[_.pos] == '*' && _.src[_.pos + 1] == '/') {
                        * = _.advance();
                        * = _.advance();
                        break;
                    }
                    * = _.advance();
                }
                continue;
            }
            break;
        }
        return skipped;
    }

    /// Scan a CSS identifier starting at the current position, or return `null` if none.
    pub fn scan_ident(*_): string? {
        if (_.pos >= _.src.len) return null;
        const start = _.pos;
        const first = _.src[_.pos];
        if (first != '\\' && !is_ident_start_byte(first)) {
            return null;
        }
        // A bare `-` followed by non-ident-start (and not `--`) is not an ident.
        if (first == '-') {
            if (_.pos + 1 >= _.src.len) return null;
            const next_b = _.src[_.pos + 1];
            if (next_b != '-' && next_b != '\\' && !is_ident_start_byte(next_b)) {
                return null;
            }
        }
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '\\') {
                if (_.pos + 1 >= _.src.len) {
                    return null;
                }
                * = _.advance();
                * = _.advance();
            } else if (is_ident_continue_byte(c)) {
                * = _.advance();
            } else {
                break;
            }
        }
        if (_.pos == start) return null;
        return _.src[start.._.pos];
    }

    /// Scan a quoted CSS string (`"..."` or `'...'`), returning the inner content slice.
    pub fn scan_quoted_string(*_): string? {
        if (_.pos >= _.src.len) return null;
        const quote = _.src[_.pos];
        if (quote != '"' && quote != '\'') return null;
        * = _.advance();
        const start = _.pos;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '\\') {
                if (_.pos + 1 >= _.src.len) return null;
                * = _.advance();
                * = _.advance();
                continue;
            }
            if (c == quote) {
                const content = _.src[start.._.pos];
                * = _.advance();
                return content;
            }
            * = _.advance();
        }
        return null;
    }

    /// Scan a balanced `(...)` block starting just AFTER the opening `'('`,
    /// returning the inner slice and consuming the closing `')'`.
    pub fn scan_balanced_parens(*_): string? {
        const start = _.pos;
        let depth: i32 = 1;
        let in_quote: u8 = 0;
        while (_.pos < _.src.len && depth > 0) {
            const c = _.src[_.pos];
            if (c == '\\') {
                if (_.pos + 1 >= _.src.len) return null;
                * = _.advance();
                * = _.advance();
                continue;
            }
            if (in_quote != 0) {
                if (c == in_quote) in_quote = 0;
                * = _.advance();
                continue;
            }
            if (c == '"' || c == '\'') {
                in_quote = c;
                * = _.advance();
                continue;
            }
            if (c == '(') {
                depth += 1;
                * = _.advance();
                continue;
            }
            if (c == ')') {
                depth -= 1;
                if (depth == 0) {
                    const inner = _.src[start.._.pos];
                    * = _.advance();
                    return inner;
                }
                * = _.advance();
                continue;
            }
            * = _.advance();
        }
        return null;
    }

    /// Scan a balanced `[...]` block starting just AFTER the opening `'['`,
    /// returning the inner slice and consuming the closing `']'`.
    pub fn scan_balanced_brackets(*_): string? {
        const start = _.pos;
        let depth: i32 = 1;
        let in_quote: u8 = 0;
        while (_.pos < _.src.len && depth > 0) {
            const c = _.src[_.pos];
            if (c == '\\') {
                if (_.pos + 1 >= _.src.len) return null;
                * = _.advance();
                * = _.advance();
                continue;
            }
            if (in_quote != 0) {
                if (c == in_quote) in_quote = 0;
                * = _.advance();
                continue;
            }
            if (c == '"' || c == '\'') {
                in_quote = c;
                * = _.advance();
                continue;
            }
            if (c == '[') {
                depth += 1;
                * = _.advance();
                continue;
            }
            if (c == ']') {
                depth -= 1;
                if (depth == 0) {
                    const inner = _.src[start.._.pos];
                    * = _.advance();
                    return inner;
                }
                * = _.advance();
                continue;
            }
            * = _.advance();
        }
        return null;
    }

    /// Return the remaining unconsumed slice starting at `start_pos`.
    pub fn slice_from(start_pos: usize): string {
        if (start_pos >= _.src.len) return "";
        return _.src[start_pos.._.src.len];
    }

    /// Advance until the next top-level `,` (not inside `()`, `[]`, or quotes) or EOF.
    pub fn skip_until_comma(*_): string {
        const start = _.pos;
        let paren_depth: i32 = 0;
        let bracket_depth: i32 = 0;
        let in_quote: u8 = 0;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == '\\' && _.pos + 1 < _.src.len) {
                * = _.advance();
                * = _.advance();
                continue;
            }
            if (in_quote != 0) {
                if (c == in_quote) in_quote = 0;
                * = _.advance();
                continue;
            }
            if (c == '"' || c == '\'') {
                in_quote = c;
            } else if (c == '(') {
                paren_depth += 1;
            } else if (c == ')') {
                if (paren_depth > 0) paren_depth -= 1;
            } else if (c == '[') {
                bracket_depth += 1;
            } else if (c == ']') {
                if (bracket_depth > 0) bracket_depth -= 1;
            } else if (c == ',' && paren_depth == 0 && bracket_depth == 0) {
                break;
            }
            * = _.advance();
        }
        return _.src[start.._.pos];
    }
}

/// Result wrapper for parsing a single `Selector`.
