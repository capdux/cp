// Source: crates.io/selectors (https://github.com/servo/stylo)
// High-performance CSS Selectors Level 4 matching engine with 4-hash Bloom filter
// fast-rejection, Kleene three-valued invalidation, backtracking combinator matching,
// :nth-child caching, :has() relative selector traversal, and shadow-DOM matching.

import {
    AttrSelectorOperation,
    CaseSensitivity,
    NamespaceConstraint,
    ParsedCaseSensitivity,
    is_selector_whitespace,
    str_eq,
} from "./attr.cp";
import { BLOOM_HASH_MASK, BloomFilter } from "./bloom.cp";
import { KleeneValue } from "./kleene_value.cp";
import { OpaqueElement } from "./nth_index_cache.cp";
import {
    Combinator,
    Component,
    ComponentKind,
    DefaultParser,
    MatchesFeaturelessHost,
    NthSelectorData,
    ParseRelative,
    RelativeSelectorMatchHint,
} from "./parser_types.cp";
import {
    AncestorHashes,
    RelativeSelector,
    Selector,
    SelectorIter,
    SelectorList,
    namespace_empty_string,
} from "./selector_ast.cp";
import {
    ElementSelectorFlags,
    MatchingContext,
    MatchingMode,
    QuirksMode,
    RelativeSelectorCachedMatch,
    VisitedHandlingMode,
} from "./context.cp";
import { DomNode, DomTree } from "./tree.cp";
import { parse_inner_compound_selector, parse_selector_list_with_state } from "./parser.cp";

export {
    ElementSelectorFlags,
    IncludeStartingStyle,
    MatchingContext,
    MatchingForInvalidation,
    MatchingMode,
    NeedsSelectorFlags,
    QuirksMode,
    RelativeSelectorCache,
    RelativeSelectorCachedMatch,
    RelativeSelectorFilterMap,
    SelectorCaches,
    VisitedHandlingMode,
} from "./context.cp";

/// Feature flag for `:has(...)` relative selector matching support.
const FEATURE_RELATIVE_SELECTORS: bool = true;

/// Feature flag for WHATWG Quirks Mode `:hover` / `:active` quirk handling.
const FEATURE_QUIRKS_MODE: bool = true;

/// Recommended Bloom filter size for ancestor selector fast-rejection (<1% false positive rate).
///
/// Mirrors `selectors::matching::RECOMMENDED_SELECTOR_BLOOM_FILTER_SIZE`.
pub const RECOMMENDED_SELECTOR_BLOOM_FILTER_SIZE: usize = 4096;

/// Whether the current compound selector being matched is the rightmost subject
/// compound or a pseudo-element compound.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SubjectOrPseudoElement {
    /// Subject compound or pseudo-element compound.
    Yes,
    /// Non-subject ancestor/sibling compound.
    No,
}

/// Internal result of matching a complex selector, encoding backtracking restart points.
///
/// Mirrors `selectors::matching::SelectorMatchingResult`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SelectorMatchingResult {
    /// Selector matched.
    Matched,
    /// Did not match; backtrack to the closest `LaterSibling` (`~`) combinator.
    NotMatchedAndRestartFromClosestLaterSibling,
    /// Did not match; backtrack to the closest `Descendant` (` `) combinator.
    NotMatchedAndRestartFromClosestDescendant,
    /// Did not match and no ancestor/sibling backtracking can succeed.
    NotMatchedGlobally,
    /// Indeterminate match result used during before/after invalidation comparison.
    Unknown,

    /// Convert this `SelectorMatchingResult` into a `KleeneValue`.
    pub fn to_kleene(): KleeneValue {
        if (_ == .Matched) return .True;
        if (_ == .Unknown) return .Unknown;
        return .False;
    }
}

/// Result of matching a single compound selector in `matches_compound_selector_from`.
///
/// Mirrors `selectors::matching::CompoundSelectorMatchingResult`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CompoundMatchKind {
    /// The entire selector was matched.
    FullyMatched,
    /// This compound matched and another combinator follows at `next_combinator_offset`.
    Matched,
    /// This compound did not match.
    NotMatched,
}

/// Concrete return struct for `matches_compound_selector_from`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CompoundSelectorMatchingResult {
    /// Outcome kind.
    kind: CompoundMatchKind,
    /// Offset of the next combinator when `kind == .Matched`.
    next_combinator_offset: usize,

    /// Construct `FullyMatched`.
    pub static fn fully_matched(): CompoundSelectorMatchingResult {
        return CompoundSelectorMatchingResult{ kind: .FullyMatched, next_combinator_offset: 0 };
    }

    /// Construct `Matched { next_combinator_offset }`.
    pub static fn matched(offset: usize): CompoundSelectorMatchingResult {
        return CompoundSelectorMatchingResult{ kind: .Matched, next_combinator_offset: offset };
    }

    /// Construct `NotMatched`.
    pub static fn not_matched(): CompoundSelectorMatchingResult {
        return CompoundSelectorMatchingResult{ kind: .NotMatched, next_combinator_offset: 0 };
    }
}

/// Per-compound matching state wrapping the shared `MatchingContext`.
struct LocalMatchingContext {
    /// Shared matching context across selectors.
    shared: *MatchingContext,
    /// Whether we are currently matching the rightmost subject compound.
    rightmost: SubjectOrPseudoElement,
    /// Optional snapshot of the compound iterator for the `:hover`/`:active` quirk.
    has_quirks_data: bool,
    quirks_data: SelectorIter,
}

/// Given the precomputed `AncestorHashes` of a selector and an element's ancestor
/// `BloomFilter`, return `false` if the selector is guaranteed NOT to match.
///
/// Mirrors `selectors::matching::selector_may_match`.
pub fn selector_may_match(hashes: *const AncestorHashes, bf: *const BloomFilter): bool {
    let i: usize = 0;
    while (i < 3) {
        const packed_val = hashes.packed_hashes[i];
        if (packed_val == 0) {
            return true;
        }
        if (!bf.might_contain_hash(packed_val & BLOOM_HASH_MASK)) {
            return false;
        }
        i += 1;
    }
    const fourth = hashes.fourth_hash();
    return fourth == 0 || bf.might_contain_hash(fourth);
}

/// Select `local_name_lower` for HTML elements in HTML documents, or `local_name` otherwise.
///
/// Mirrors `selectors::matching::select_name`.
pub fn select_name(
    element: *const DomNode,
    local_name: string,
    local_name_lower: string,
): string {
    if (element.is_html_in_html) {
        return local_name_lower;
    }
    return local_name;
}

/// Resolve a `ParsedCaseSensitivity` into a concrete `CaseSensitivity` for `element`.
///
/// Mirrors `selectors::matching::to_unconditional_case_sensitivity`.
pub fn to_unconditional_case_sensitivity(
    case_sensitivity: ParsedCaseSensitivity,
    element: *const DomNode,
): CaseSensitivity {
    return case_sensitivity.to_unconditional(element.is_html_in_html);
}

/// Determine whether a compound selector may match a featureless shadow host element.
///
/// Mirrors `selectors::matching::compound_matches_featureless_host`.
pub fn compound_matches_featureless_host(
    iter: *SelectorIter,
    scope_matches_featureless_host: bool,
): MatchesFeaturelessHost {
    let result: MatchesFeaturelessHost = .Yes;
    while (true) {
        const comp_opt = iter.next();
        if (comp_opt == null) break;
        const comp = comp_opt.?;
        if (comp.kind == .Host) {
            result = .Only;
        } else if (comp.kind == .Scope || comp.kind == .ImplicitScope) {
            if (!scope_matches_featureless_host) {
                return .Never;
            }
        } else if (comp.kind == .Is || comp.kind == .Where) {
            // Conservative: nested selector lists may contain :host.
            result = .Yes;
        } else if (comp.kind == .Negation) {
            result = .Yes;
        } else {
            return .Never;
        }
    }
    return result;
}

/// Match a `SelectorList` against `node_idx` in `tree`.
///
/// Mirrors `selectors::matching::matches_selector_list`.
pub fn matches_selector_list(
    selector_list: *const SelectorList,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
): bool {
    let i: usize = 0;
    while (i < selector_list.count) {
        if (matches_selector(&selector_list.selectors[i], 0, null, tree, node_idx, context)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Match a single `Selector` starting at `offset`, fast-rejecting with optional
/// `AncestorHashes` against `context.bloom_filter`.
///
/// Mirrors `selectors::matching::matches_selector`.
pub fn matches_selector(
    selector: *const Selector,
    offset: usize,
    hashes: (*const AncestorHashes)?,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
): bool {
    const result = matches_selector_kleene(selector, offset, hashes, tree, node_idx, context);
    return result.to_bool(true);
}

/// Same as `matches_selector`, returning the raw `KleeneValue`.
///
/// Mirrors `selectors::matching::matches_selector_kleene`.
pub fn matches_selector_kleene(
    selector: *const Selector,
    offset: usize,
    hashes: (*const AncestorHashes)?,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
): KleeneValue {
    if (hashes != null && context.bloom_filter != null) {
        if (!selector_may_match(hashes.?, context.bloom_filter.?)) {
            return .False;
        }
    }
    let rightmost: SubjectOrPseudoElement = .No;
    if (selector.is_rightmost(offset)) {
        rightmost = .Yes;
    }
    return matches_complex_selector(
        selector.iter_from(offset),
        tree,
        node_idx,
        context,
        rightmost,
    );
}

/// Match a single compound selector within `selector` starting at parse-order offset
/// `from_offset` (used by invalidation).
///
/// Mirrors `selectors::matching::matches_compound_selector_from`.
pub fn matches_compound_selector_from(
    selector: *const Selector,
    from_offset_in: usize,
    context: *MatchingContext,
    tree: *DomTree,
    node_idx: usize,
): CompoundSelectorMatchingResult {
    if (node_idx >= tree.len || selector.count == 0) {
        return CompoundSelectorMatchingResult.not_matched();
    }
    let from_offset = from_offset_in;
    // Scan in parse order until the next combinator or end of selector.
    while (from_offset < selector.count) {
        const rev_idx = selector.count - from_offset - 1;
        if (selector.components[rev_idx].kind == .Combinator) {
            break;
        }
        from_offset += 1;
    }

    let iter = selector.iter_from(selector.count - from_offset);
    let local_ctx = LocalMatchingContext{
        shared: context,
        rightmost: .No,
        has_quirks_data: false,
        quirks_data: iter,
    };

    while (true) {
        const comp_opt = iter.next();
        if (comp_opt == null) break;
        const r = matches_simple_selector(comp_opt.?, tree, node_idx, &local_ctx);
        if (!r.to_bool(true)) {
            return CompoundSelectorMatchingResult.not_matched();
        }
    }

    if (from_offset != selector.count) {
        return CompoundSelectorMatchingResult.matched(from_offset);
    }
    return CompoundSelectorMatchingResult.fully_matched();
}

/// Match a complex selector represented by `iter` against `node_idx` in `tree`.
fn matches_complex_selector(
    iter_in: SelectorIter,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
    rightmost: SubjectOrPseudoElement,
): KleeneValue {
    let iter = iter_in.clone();
    if (context.get_matching_mode() == .ForStatelessPseudoElement && !context.is_nested()) {
        // Consume the rightmost pseudo-element sequence.
        if (!iter.matches_for_stateless_pseudo_element()) {
            return .False;
        }
        const comb = iter.next_sequence();
        if (comb == null || comb.? != .PseudoElement) {
            return .False;
        }
    }
    const res = matches_complex_selector_internal(iter, tree, node_idx, context, rightmost);
    return res.to_kleene();
}

/// Return true if the WHATWG Quirks Mode `:hover` / `:active` quirk applies to
/// the current compound selector.
///
/// Mirrors `selectors::matching::hover_and_active_quirk_applies`.
@cfg(FEATURE_QUIRKS_MODE)
fn hover_and_active_quirk_applies(
    iter_in: SelectorIter,
    context: *const MatchingContext,
    rightmost: SubjectOrPseudoElement,
): bool {
    if (context.get_quirks_mode() != .Quirks) return false;
    if (context.is_nested()) return false;
    if (rightmost != .Yes) return false;

    let iter = iter_in.clone();
    while (true) {
        const c_opt = iter.next();
        if (c_opt == null) break;
        const c = c_opt.?;
        if (c.kind == .LocalName
            || c.kind == .ID
            || c.kind == .Class
            || c.kind == .AttributeInNoNamespace
            || c.kind == .AttributeInNoNamespaceExists
            || c.kind == .AttributeOther
            || c.kind == .ExplicitUniversalType
            || c.kind == .Root
            || c.kind == .Empty
            || c.kind == .Nth
            || c.kind == .NthOf)
        {
            return false;
        }
        if (c.kind == .NonTSPseudoClass && !c.pseudo_class.is_active_or_hover_pc()) {
            return false;
        }
    }
    return true;
}

/// Step to the next candidate DOM node for `combinator`.
fn next_element_for_combinator(
    tree: *const DomTree,
    node_idx: usize,
    combinator: Combinator,
    context: *const MatchingContext,
): usize? {
    if (node_idx >= tree.len) return null;
    const node = tree.nodes[node_idx];
    if (combinator == .NextSibling || combinator == .LaterSibling) {
        return node.prev_sibling;
    }
    if (combinator == .Child || combinator == .Descendant) {
        return node.parent;
    }
    if (combinator == .Part) {
        return node.shadow_host;
    }
    if (combinator == .SlotAssignment) {
        * = context;
        return node.assigned_slot;
    }
    if (combinator == .PseudoElement) {
        if (node.is_pseudo) {
            return node.parent;
        }
        return node_idx;
    }
    return null;
}

/// Core backtracking complex-selector matching loop.
///
/// Mirrors `selectors::matching::matches_complex_selector_internal`.
fn matches_complex_selector_internal(
    selector_iter_in: SelectorIter,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
    rightmost: SubjectOrPseudoElement,
): SelectorMatchingResult {
    if (node_idx >= tree.len) {
        return .NotMatchedGlobally;
    }
    let selector_iter = selector_iter_in.clone();
    const compound_result = matches_compound_selector(&selector_iter, tree, node_idx, context, rightmost);
    if (compound_result == .False) {
        return .NotMatchedAndRestartFromClosestLaterSibling;
    }

    const comb_opt = selector_iter.next_sequence();
    if (comb_opt == null) {
        if (compound_result == .Unknown) {
            return .Unknown;
        }
        return .Matched;
    }
    const combinator = comb_opt.?;

    if (combinator == .NextSibling || combinator == .LaterSibling) {
        if (context.needs_flags()) {
            const parent_opt = tree.nodes[node_idx].parent;
            if (parent_opt != null && parent_opt.? < tree.len) {
                tree.nodes[parent_opt.?].selector_flags.insert_bits(
                    ElementSelectorFlags.HAS_SLOW_SELECTOR_LATER_SIBLINGS,
                );
            }
        }
    }

    let candidate_opt = next_element_for_combinator(tree, node_idx, combinator, context);
    let result_if_matched: SelectorMatchingResult = .Matched;
    if (compound_result == .Unknown) {
        result_if_matched = .Unknown;
    }

    while (candidate_opt != null) {
        const candidate = candidate_opt.?;
        const next_res = matches_complex_selector_internal(
            selector_iter,
            tree,
            candidate,
            context,
            .No,
        );

        if (next_res == .Matched) {
            return result_if_matched;
        }
        if (next_res == .Unknown) {
            return .Unknown;
        }
        if (next_res == .NotMatchedGlobally) {
            return .NotMatchedGlobally;
        }
        if (next_res == .NotMatchedAndRestartFromClosestDescendant) {
            if (combinator != .Descendant) {
                return .NotMatchedAndRestartFromClosestDescendant;
            }
        }
        if (next_res == .NotMatchedAndRestartFromClosestLaterSibling) {
            if (combinator == .Child) {
                return .NotMatchedAndRestartFromClosestDescendant;
            }
            if (combinator == .NextSibling) {
                return .NotMatchedAndRestartFromClosestLaterSibling;
            }
            if (combinator == .PseudoElement || combinator == .SlotAssignment || combinator == .Part) {
                return .NotMatchedGlobally;
            }
        }

        // Advance candidate along the combinator axis (`Descendant` or `LaterSibling`).
        if (combinator == .Descendant || combinator == .LaterSibling) {
            candidate_opt = next_element_for_combinator(tree, candidate, combinator, context);
        } else {
            break;
        }
    }

    if (combinator == .Child || combinator == .Descendant
        || combinator == .PseudoElement || combinator == .SlotAssignment || combinator == .Part)
    {
        return .NotMatchedGlobally;
    }
    return .NotMatchedAndRestartFromClosestDescendant;
}

/// Match all simple selectors in the current compound sequence of `selector_iter`.
///
/// Mirrors `selectors::matching::matches_compound_selector`.
fn matches_compound_selector(
    selector_iter: *SelectorIter,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
    rightmost: SubjectOrPseudoElement,
): KleeneValue {
    const quirks_snapshot = *selector_iter;
    let local_ctx = LocalMatchingContext{
        shared: context,
        rightmost: rightmost,
        has_quirks_data: context.get_quirks_mode() == .Quirks,
        quirks_data: quirks_snapshot,
    };

    let result: KleeneValue = .True;
    while (true) {
        const comp_opt = selector_iter.next();
        if (comp_opt == null) break;
        const r = matches_simple_selector(comp_opt.?, tree, node_idx, &local_ctx);
        if (r == .False) {
            return .False;
        }
        result = result.and_val(r);
    }
    return result;
}

/// Match a single simple selector `Component` against `node_idx` in `tree`.
///
/// Mirrors `selectors::matching::matches_simple_selector`.
fn matches_simple_selector(
    component: Component,
    tree: *DomTree,
    node_idx: usize,
    context: *LocalMatchingContext,
): KleeneValue {
    if (node_idx >= tree.len) return .False;
    const k = component.kind;

    // Featureless elements only match :host, :scope, :is, :where, :not.
    if (context.shared.is_featureless()) {
        if (k != .Host && k != .Scope && k != .ImplicitScope
            && k != .Is && k != .Where && k != .Negation)
        {
            return .False;
        }
    }

    if (k == .LocalName) {
        const expected = select_name(&tree.nodes[node_idx], component.text, component.text2);
        return KleeneValue.from_bool(str_eq(tree.nodes[node_idx].local_name, expected));
    }
    if (k == .ExplicitUniversalType || k == .ExplicitAnyNamespace) {
        return .True;
    }
    if (k == .ExplicitNoNamespace) {
        return KleeneValue.from_bool(tree.nodes[node_idx].namespace.len == 0);
    }
    if (k == .DefaultNamespace || k == .Namespace) {
        return KleeneValue.from_bool(str_eq(tree.nodes[node_idx].namespace, component.text));
    }
    if (k == .ID) {
        const cs = context.shared.get_classes_and_ids_case_sensitivity();
        return KleeneValue.from_bool(tree.nodes[node_idx].has_id(component.text, cs));
    }
    if (k == .Class) {
        const cs = context.shared.get_classes_and_ids_case_sensitivity();
        return KleeneValue.from_bool(tree.nodes[node_idx].has_class(component.text, cs));
    }
    if (k == .AttributeInNoNamespaceExists) {
        const attr_name = select_name(&tree.nodes[node_idx], component.text, component.text2);
        return KleeneValue.from_bool(tree.nodes[node_idx].has_attr_in_no_namespace(attr_name));
    }
    if (k == .AttributeInNoNamespace) {
        const cs = to_unconditional_case_sensitivity(component.attr_case, &tree.nodes[node_idx]);
        const op = AttrSelectorOperation.with_value(component.attr_op, cs, component.text2);
        return KleeneValue.from_bool(
            tree.nodes[node_idx].attr_matches(
                NamespaceConstraint.specific(namespace_empty_string()),
                component.text,
                op,
            ),
        );
    }
    if (k == .AttributeOther) {
        return KleeneValue.from_bool(
            matches_rare_attribute_selector(&tree.nodes[node_idx], &component),
        );
    }
    if (k == .Root) {
        return KleeneValue.from_bool(tree.nodes[node_idx].is_root());
    }
    if (k == .Empty) {
        if (context.shared.needs_flags()) {
            tree.nodes[node_idx].selector_flags.insert_bits(ElementSelectorFlags.HAS_EMPTY_SELECTOR);
        }
        return KleeneValue.from_bool(tree.nodes[node_idx].is_empty());
    }
    if (k == .Scope || k == .ImplicitScope) {
        if (context.shared.scope_element != null) {
            return KleeneValue.from_bool(
                tree.nodes[node_idx].opaque_element().equals(context.shared.scope_element.?),
            );
        }
        return KleeneValue.from_bool(tree.nodes[node_idx].is_root());
    }
    if (k == .RelativeSelectorAnchor) {
        if (context.shared.relative_selector_anchor() != null) {
            return KleeneValue.from_bool(
                tree.nodes[node_idx].opaque_element().equals(context.shared.relative_selector_anchor().?),
            );
        }
        return .False;
    }
    if (k == .Nth) {
        return KleeneValue.from_bool(
            matches_generic_nth_child(tree, node_idx, context.shared, component.nth_data, null),
        );
    }
    if (k == .NthOf) {
        const parsed = parse_selector_list_with_state(
            DefaultParser.new(),
            component.text,
            .from_bits(0),
            .No,
            .No,
        );
        if (!parsed.ok) return .False;
        return KleeneValue.from_bool(
            matches_generic_nth_child(tree, node_idx, context.shared, component.nth_data, &parsed.list),
        );
    }
    if (k == .NonTSPseudoClass) {
        if (component.pseudo_class.is_active_or_hover_pc()
            && context.has_quirks_data
            && hover_and_active_quirk_applies(context.quirks_data, context.shared, context.rightmost))
        {
            if (tree.nodes[node_idx].is_html_in_html && !tree.nodes[node_idx].is_link_node) {
                return .False;
            }
        }
        return KleeneValue.from_bool(
            tree.nodes[node_idx].match_non_ts_pseudo_class(component.pseudo_class, context.shared),
        );
    }
    if (k == .PseudoElement) {
        return KleeneValue.from_bool(
            tree.nodes[node_idx].match_pseudo_element(component.pseudo_element, context.shared),
        );
    }
    if (k == .Negation) {
        const parsed = parse_selector_list_with_state(
            DefaultParser.new(),
            component.text,
            .from_bits(0),
            .No,
            .No,
        );
        if (!parsed.ok) return .False;
        const prev = context.shared.enter_negation();
        const inner = matches_complex_selector_list(&parsed.list, tree, node_idx, context.shared);
        context.shared.exit_negation(prev);
        return inner.invert();
    }
    if (k == .Is || k == .Where) {
        const parsed = parse_selector_list_with_state(
            DefaultParser.new(),
            component.text,
            .from_bits(0),
            .Yes,
            .No,
        );
        if (!parsed.ok) return .False;
        context.shared.enter_nest();
        const inner = matches_complex_selector_list(&parsed.list, tree, node_idx, context.shared);
        context.shared.exit_nest();
        return inner;
    }
    if (k == .Has) {
        return matches_has_component(component.text, tree, node_idx, context.shared, context.rightmost);
    }
    if (k == .Host) {
        return KleeneValue.from_bool(
            matches_host(component, tree, node_idx, context.shared),
        );
    }
    if (k == .Slotted) {
        return KleeneValue.from_bool(
            matches_slotted(component.text, tree, node_idx, context.shared),
        );
    }
    if (k == .Part) {
        return KleeneValue.from_bool(matches_part(component.text, &tree.nodes[node_idx]));
    }
    if (k == .Invalid || k == .ParentSelector) {
        return .False;
    }
    return .False;
}

/// Match an `AttributeOther` selector against `node`.
fn matches_rare_attribute_selector(node: *const DomNode, comp: *const Component): bool {
    const attr = comp.attr_other;
    if (attr.never_matches()) return false;
    let ns = NamespaceConstraint.specific(namespace_empty_string());
    const opt_ns = attr.namespace_constraint();
    if (opt_ns != null) {
        ns = opt_ns.?;
    }
    const local_name = select_name(node, attr.local_name, attr.local_name_lower);
    const op = attr.operation.to_operation(node.is_html_in_html);
    return node.attr_matches(ns, local_name, op);
}

/// Match a `SelectorList` using Kleene OR semantics across all selectors in the list.
fn matches_complex_selector_list(
    list: *const SelectorList,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
): KleeneValue {
    let result: KleeneValue = .False;
    let i: usize = 0;
    while (i < list.count) {
        const r = matches_complex_selector(
            list.selectors[i].iter(),
            tree,
            node_idx,
            context,
            .Yes,
        );
        if (r == .True) return .True;
        result = result.or_val(r);
        i += 1;
    }
    return result;
}

/// Match `:host` or `:host(<compound-selector>)`.
fn matches_host(
    component: Component,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
): bool {
    const host_opt = context.shadow_host();
    if (host_opt == null) return false;
    if (!tree.nodes[node_idx].opaque_element().equals(host_opt.?)) {
        return false;
    }
    if (!component.has_inner_selector) {
        return true;
    }
    const parsed = parse_inner_compound_selector(DefaultParser.new(), component.text, .from_bits(0));
    if (!parsed.ok) return false;
    const prev_featureless = context.swap_featureless(false);
    context.enter_nest();
    const matched = matches_complex_selector(
        parsed.selector.iter(),
        tree,
        node_idx,
        context,
        .Yes,
    ).to_bool(false);
    context.exit_nest();
    * = context.swap_featureless(prev_featureless);
    return matched;
}

/// Match `::slotted(<compound-selector>)`.
fn matches_slotted(
    selector_src: string,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
): bool {
    const parsed = parse_inner_compound_selector(DefaultParser.new(), selector_src, .from_bits(0));
    if (!parsed.ok) return false;
    context.enter_nest();
    const matched = matches_complex_selector(
        parsed.selector.iter(),
        tree,
        node_idx,
        context,
        .Yes,
    ).to_bool(false);
    context.exit_nest();
    return matched;
}

/// Match `::part(<ident>+)` verifying all whitespace-separated part names are exposed.
fn matches_part(part_names: string, node: *const DomNode): bool {
    let pos: usize = 0;
    const n = part_names.len;
    let saw_any = false;
    while (pos < n) {
        while (pos < n && is_selector_whitespace(part_names[pos])) {
            pos += 1;
        }
        if (pos >= n) break;
        const start = pos;
        while (pos < n && !is_selector_whitespace(part_names[pos])) {
            pos += 1;
        }
        saw_any = true;
        if (!node.is_part(part_names[start..pos])) {
            return false;
        }
    }
    return saw_any;
}

/// Match `:has(<relative-selector-list>)` against `node_idx` as anchor.
@cfg(FEATURE_RELATIVE_SELECTORS)
fn matches_has_component(
    args_src: string,
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
    rightmost: SubjectOrPseudoElement,
): KleeneValue {
    const parsed = parse_selector_list_with_state(
        DefaultParser.new(),
        args_src,
        .from_bits(0),
        .No,
        .ForHas,
    );
    if (!parsed.ok) return .False;

    if (context.needs_flags()) {
        if (rightmost == .Yes) {
            tree.nodes[node_idx].selector_flags.insert_bits(ElementSelectorFlags.ANCHORS_RELATIVE_SELECTOR);
        } else {
            tree.nodes[node_idx].selector_flags.insert_bits(
                ElementSelectorFlags.ANCHORS_RELATIVE_SELECTOR_NON_SUBJECT,
            );
        }
    }

    let i: usize = 0;
    while (i < parsed.list.count) {
        const rel = RelativeSelector.from_selector(parsed.list.selectors[i]);
        if (matches_relative_selector(&rel, tree, node_idx, context)) {
            return .True;
        }
        i += 1;
    }
    return .False;
}

/// Evaluate a single `RelativeSelector` anchored at `anchor_idx`, using
/// `RelativeSelectorCache` and `RelativeSelectorMatchHint` to prune traversal.
///
/// Mirrors `selectors::matching::matches_relative_selector`.
@cfg(FEATURE_RELATIVE_SELECTORS)
pub fn matches_relative_selector(
    rel: *const RelativeSelector,
    tree: *DomTree,
    anchor_idx: usize,
    context: *MatchingContext,
): bool {
    if (anchor_idx >= tree.len) return false;
    const anchor_opaque = tree.nodes[anchor_idx].opaque_element();

    const cached = context.selector_caches.relative_selector.lookup(anchor_opaque, rel);
    if (cached != null) {
        return cached.?.matched();
    }

    const prev_anchor = context.enter_relative_selector(anchor_opaque);
    let matched = false;
    const hint = rel.match_hint;

    if (hint == .InChild) {
        let child = tree.nodes[anchor_idx].first_child;
        while (child != null) {
            if (matches_complex_selector(rel.selector.iter(), tree, child.?, context, .Yes).to_bool(false)) {
                matched = true;
                break;
            }
            child = tree.nodes[child.?].next_sibling;
        }
    } else if (hint == .InSubtree) {
        matched = matches_relative_selector_subtree(rel, tree, anchor_idx, context);
    } else if (hint == .InNextSibling) {
        const sib = tree.nodes[anchor_idx].next_sibling;
        if (sib != null) {
            matched = matches_complex_selector(rel.selector.iter(), tree, sib.?, context, .Yes).to_bool(false);
        }
    } else if (hint == .InNextSiblingSubtree) {
        const sib = tree.nodes[anchor_idx].next_sibling;
        if (sib != null) {
            matched = matches_relative_selector_subtree(rel, tree, sib.?, context);
        }
    } else if (hint == .InSibling) {
        let sib = tree.nodes[anchor_idx].next_sibling;
        while (sib != null) {
            if (matches_complex_selector(rel.selector.iter(), tree, sib.?, context, .Yes).to_bool(false)) {
                matched = true;
                break;
            }
            sib = tree.nodes[sib.?].next_sibling;
        }
    } else {
        // InSiblingSubtree
        let sib = tree.nodes[anchor_idx].next_sibling;
        while (sib != null) {
            if (matches_complex_selector(rel.selector.iter(), tree, sib.?, context, .Yes).to_bool(false)
                || matches_relative_selector_subtree(rel, tree, sib.?, context))
            {
                matched = true;
                break;
            }
            sib = tree.nodes[sib.?].next_sibling;
        }
    }

    context.exit_relative_selector(prev_anchor);
    let cache_val: RelativeSelectorCachedMatch = .NotMatched;
    if (matched) cache_val = .Matched;
    context.selector_caches.relative_selector.add(anchor_opaque, rel, cache_val);
    return matched;
}

/// Depth-first traversal of all descendants of `root_idx` testing `rel`.
@cfg(FEATURE_RELATIVE_SELECTORS)
fn matches_relative_selector_subtree(
    rel: *const RelativeSelector,
    tree: *DomTree,
    root_idx: usize,
    context: *MatchingContext,
): bool {
    let child = tree.nodes[root_idx].first_child;
    while (child != null) {
        const c_idx = child.?;
        if (matches_complex_selector(rel.selector.iter(), tree, c_idx, context, .Yes).to_bool(false)) {
            return true;
        }
        if (matches_relative_selector_subtree(rel, tree, c_idx, context)) {
            return true;
        }
        child = tree.nodes[c_idx].next_sibling;
    }
    return false;
}

/// Match `:nth-child`, `:nth-last-child`, `:first-child`, `:last-child`,
/// `:only-child`, `:nth-of-type`, `:nth-last-of-type`, `:first-of-type`,
/// `:last-of-type`, `:only-of-type`, and `:nth-child(An+B of S)`.
///
/// Mirrors `selectors::matching::matches_generic_nth_child`.
fn matches_generic_nth_child(
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
    nth_data: NthSelectorData,
    of_selectors: (*const SelectorList)?,
): bool {
    if (node_idx >= tree.len) return false;
    if (tree.nodes[node_idx].ignores_nth_child_selectors()) return false;

    const is_of_type = nth_data.ty.is_of_type();
    const is_from_end = nth_data.ty.is_from_end();
    const is_only = nth_data.ty.is_only();

    // Record invalidation flags on parent element if requested.
    if (context.needs_flags()) {
        const parent_opt = tree.nodes[node_idx].parent;
        if (parent_opt != null && parent_opt.? < tree.len) {
            if (nth_data.is_simple_edge() && of_selectors == null) {
                tree.nodes[parent_opt.?].selector_flags.insert_bits(
                    ElementSelectorFlags.HAS_EDGE_CHILD_SELECTOR,
                );
            } else if (is_from_end || is_only) {
                tree.nodes[parent_opt.?].selector_flags.insert_bits(
                    ElementSelectorFlags.HAS_SLOW_SELECTOR | ElementSelectorFlags.HAS_SLOW_SELECTOR_NTH,
                );
            } else {
                tree.nodes[parent_opt.?].selector_flags.insert_bits(
                    ElementSelectorFlags.HAS_SLOW_SELECTOR_LATER_SIBLINGS | ElementSelectorFlags.HAS_SLOW_SELECTOR_NTH,
                );
            }
            if (of_selectors != null) {
                tree.nodes[parent_opt.?].selector_flags.insert_bits(
                    ElementSelectorFlags.HAS_SLOW_SELECTOR_NTH_OF,
                );
            }
        }
    }

    // For `:nth-child(An+B of S)`, the element itself must match S.
    if (of_selectors != null) {
        context.enter_nest();
        const self_matches = matches_selector_list(of_selectors.?, tree, node_idx, context);
        context.exit_nest();
        if (!self_matches) return false;
    }

    if (is_only) {
        const from_start = nth_child_index(tree, node_idx, context, is_of_type, false, of_selectors);
        if (from_start != 1) return false;
        const from_end = nth_child_index(tree, node_idx, context, is_of_type, true, of_selectors);
        return from_end == 1;
    }

    const index = nth_child_index(tree, node_idx, context, is_of_type, is_from_end, of_selectors);
    return nth_data.an_plus_b.matches_index(index);
}

/// Compute (with `NthIndexCache` memoization) the 1-based sibling index of `node_idx`.
///
/// Mirrors `selectors::matching::nth_child_index`.
fn nth_child_index(
    tree: *DomTree,
    node_idx: usize,
    context: *MatchingContext,
    is_of_type: bool,
    is_from_end: bool,
    of_selectors: (*const SelectorList)?,
): i32 {
    const el_opaque = tree.nodes[node_idx].opaque_element();
    let list_key: usize = 0;
    if (of_selectors != null && of_selectors.?.count > 0) {
        list_key = (of_selectors.?.selectors[0].specificity() as usize) + 1;
    }

    const cached = context.selector_caches.nth_index.lookup(
        is_of_type,
        is_from_end,
        list_key,
        el_opaque,
    );
    if (cached != null) {
        return cached.?;
    }

    let index: i32 = 1;
    let cur = if (is_from_end) tree.nodes[node_idx].next_sibling else tree.nodes[node_idx].prev_sibling;

    while (cur != null) {
        const sib_idx = cur.?;
        if (sib_idx >= tree.len) break;

        let counts = true;
        if (is_of_type) {
            counts = tree.nodes[node_idx].is_same_type(&tree.nodes[sib_idx]);
        } else if (of_selectors != null) {
            context.enter_nest();
            counts = matches_selector_list(of_selectors.?, tree, sib_idx, context);
            context.exit_nest();
        }

        if (counts) {
            const sib_cached = context.selector_caches.nth_index.lookup(
                is_of_type,
                is_from_end,
                list_key,
                tree.nodes[sib_idx].opaque_element(),
            );
            if (sib_cached != null) {
                index += sib_cached.?;
                break;
            }
            index += 1;
        }

        cur = if (is_from_end) tree.nodes[sib_idx].next_sibling else tree.nodes[sib_idx].prev_sibling;
    }

    context.selector_caches.nth_index.insert(
        is_of_type,
        is_from_end,
        list_key,
        el_opaque,
        index,
    );
    return index;
}
