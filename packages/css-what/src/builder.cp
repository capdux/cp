// Source: crates.io/selectors (https://github.com/servo/stylo)
// Helper module to build up a CSS selector safely and efficiently in right-to-left
// match order while preserving left-to-right simple-selector order inside each compound.

import {
    Combinator,
    Component,
    ComponentKind,
    MAX_10BIT,
    MAX_SELECTOR_COMPONENTS,
    ParseRelative,
    PseudoElement,
    SelectorFlags,
    Specificity,
    SpecificityAndFlags,
} from "./parser_types.cp";
import {
    RelativeSelector,
    Selector,
    SelectorList,
} from "./selector_ast.cp";

export { MAX_10BIT, SelectorFlags, Specificity, SpecificityAndFlags } from "./parser_types.cp";

/// Feature flag mirroring `selectors`'s `to_shmem` optional feature.
const FEATURE_TO_SHMEM: bool = true;

/// Trait for pushing `Component` values into a selector builder container.
pub trait ComponentSink {
    /// Append a `Component` to this sink.
    fn push_component(*_, value: Component);
}

/// Top-level `SelectorBuilder` struct.
///
/// Callers push simple selectors and combinators in parse order (left-to-right)
/// via `push_simple_selector` and `push_combinator`. Calling `build()` reverses
/// compounds into matching order (right-to-left across combinators, left-to-right
/// within each compound) and computes `SpecificityAndFlags`.
///
/// Example: `.bar:hover > .baz:nth-child(2) + .qux`
/// is stored in match order as:
/// `[.qux, +, .baz, :nth-child(2), >, .bar, :hover]`
///
/// Mirrors `selectors::builder::SelectorBuilder`.
@[Clone, Debug]
pub struct SelectorBuilder {
    /// Inline component buffer.
    components: [64]Component,
    /// Number of pushed components.
    len: usize,
    /// Start index of the most recently opened compound selector, or `null` if no
    /// combinator has been pushed yet.
    last_compound_start: usize?,
    /// True if pushing exceeded `MAX_SELECTOR_COMPONENTS`.
    overflow: bool,

    /// Construct a new empty `SelectorBuilder`.
    pub static fn new(): SelectorBuilder {
        return SelectorBuilder{
            components: [Component.explicit_universal_type(); 64],
            len: 0,
            last_compound_start: null,
            overflow: false,
        };
    }

    /// Return the current number of components in the builder.
    pub fn component_count(): usize {
        return _.len;
    }

    /// Return true if no components have been pushed yet.
    pub fn is_empty(): bool {
        return _.len == 0;
    }

    /// Return true if pushing overflowed the inline buffer.
    pub fn has_overflow(): bool {
        return _.overflow;
    }

    /// Pushes a simple selector onto the current compound selector.
    pub fn push_simple_selector(*_, ss: Component) {
        if (_.len >= MAX_SELECTOR_COMPONENTS) {
            _.overflow = true;
            return;
        }
        _.components[_.len] = ss;
        _.len += 1;
    }

    /// Completes the current compound selector and starts a new one delimited by `c`.
    pub fn push_combinator(*_, c: Combinator) {
        _.reverse_last_compound();
        if (_.len >= MAX_SELECTOR_COMPONENTS) {
            _.overflow = true;
            return;
        }
        _.components[_.len] = Component.combinator_comp(c);
        _.len += 1;
        _.last_compound_start = _.len;
    }

    /// Reverse the components of the most recent compound selector in place.
    fn reverse_last_compound(*_) {
        let start: usize = 0;
        if (_.last_compound_start != null) {
            start = _.last_compound_start.?;
        }
        if (_.len <= start + 1) {
            return;
        }
        let lo = start;
        let hi = _.len - 1;
        while (lo < hi) {
            const tmp = _.components[lo];
            _.components[lo] = _.components[hi];
            _.components[hi] = tmp;
            lo += 1;
            hi -= 1;
        }
    }

    /// Returns true if any combinator has been pushed to this builder.
    pub fn has_combinators(): bool {
        return _.last_compound_start != null;
    }

    /// Reset the builder to an empty state for reuse.
    pub fn clear(*_) {
        _.len = 0;
        _.last_compound_start = null;
        _.overflow = false;
    }

    /// Consume the builder, compute specificity and flags, and produce a `Selector`.
    pub fn build(*_, parse_relative: ParseRelative): Selector {
        const sf = specificity_and_flags(_.components[0.._.len], false);
        return _.build_with_specificity_and_flags(sf, parse_relative);
    }

    /// Build a `Selector` with an explicit `SpecificityAndFlags` header.
    pub fn build_with_specificity_and_flags(
        *_,
        spec_in: SpecificityAndFlags,
        parse_relative: ParseRelative,
    ): Selector {
        let spec = spec_in;
        let has_implicit = false;
        let implicit_comp = Component.parent_selector();

        if (parse_relative == .ForNesting && !spec.flags.intersects_bits(SelectorFlags.HAS_PARENT)) {
            has_implicit = true;
            implicit_comp = Component.parent_selector();
            spec.flags.insert_bits(SelectorFlags.HAS_PARENT);
        } else if (parse_relative == .ForScope
            && !spec.flags.intersects_bits(SelectorFlags.HAS_SCOPE | SelectorFlags.HAS_PARENT))
        {
            has_implicit = true;
            implicit_comp = Component.implicit_scope();
            spec.flags.insert_bits(SelectorFlags.HAS_SCOPE);
        }

        let sel = Selector.empty();
        sel.header = spec;

        if (_.last_compound_start == null) {
            // Fast path: no combinators -> keep order as-is.
            let i: usize = 0;
            while (i < _.len && sel.count < MAX_SELECTOR_COMPONENTS) {
                sel.components[sel.count] = _.components[i];
                sel.count += 1;
                i += 1;
            }
        } else {
            // Reverse the final compound, then copy all components in reverse order.
            _.reverse_last_compound();
            let i: usize = _.len;
            while (i > 0 && sel.count < MAX_SELECTOR_COMPONENTS) {
                i -= 1;
                sel.components[sel.count] = _.components[i];
                sel.count += 1;
            }
        }

        if (has_implicit && sel.count + 2 <= MAX_SELECTOR_COMPONENTS) {
            sel.components[sel.count] = Component.combinator_comp(.Descendant);
            sel.components[sel.count + 1] = implicit_comp;
            sel.count += 2;
        }

        _.clear();
        return sel;
    }
}

impl ComponentSink for SelectorBuilder {
    fn push_component(*_, value: Component) {
        _.push_simple_selector(value);
    }
}

/// Exact-size chained slice view mirroring `selectors::builder::ExactChain`.
@[Copy, Clone, Debug]
pub struct ExactChain {
    /// First component slice.
    first: []const Component,
    /// Cursor into `first`.
    first_pos: usize,
    /// Second component slice.
    second: []const Component,
    /// Cursor into `second`.
    second_pos: usize,

    /// Construct a new `ExactChain` over two component slices.
    pub static fn new(first: []const Component, second: []const Component): ExactChain {
        return ExactChain{
            first: first,
            first_pos: 0,
            second: second,
            second_pos: 0,
        };
    }

    /// Return the exact number of remaining elements across both slices.
    pub fn remaining(): usize {
        return (_.first.len - _.first_pos) + (_.second.len - _.second_pos);
    }

    /// Yield the next component from `first`, then `second`, or `null` when exhausted.
    pub fn next(*_): Component? {
        if (_.first_pos < _.first.len) {
            const c = _.first[_.first_pos];
            _.first_pos += 1;
            return c;
        }
        if (_.second_pos < _.second.len) {
            const c = _.second[_.second_pos];
            _.second_pos += 1;
            return c;
        }
        return null;
    }
}

/// Accumulate specificity and flags for a single `Component`.
fn component_specificity(
    simple_selector: Component,
    spec: *Specificity,
    sel_flags: *SelectorFlags,
    for_nesting_parent: bool,
) {
    const k = simple_selector.kind;
    if (k == .Combinator) {
        return;
    }
    if (k == .ParentSelector) {
        sel_flags.insert_bits(SelectorFlags.HAS_PARENT);
        return;
    }
    if (k == .Part) {
        sel_flags.insert_bits(SelectorFlags.HAS_PART);
        if (!for_nesting_parent) {
            spec.element_selectors += 1;
        }
        return;
    }
    if (k == .PseudoElement) {
        sel_flags.insert_bits(SelectorFlags.HAS_PSEUDO);
        if (!for_nesting_parent) {
            spec.element_selectors += simple_selector.pseudo_element.specificity_count();
        }
        return;
    }
    if (k == .LocalName) {
        spec.element_selectors += 1;
        return;
    }
    if (k == .Slotted) {
        sel_flags.insert_bits(SelectorFlags.HAS_SLOTTED);
        if (!for_nesting_parent) {
            spec.element_selectors += 1;
            spec.add_assign(Specificity.from_u32(simple_selector.nested_specificity));
        }
        sel_flags.insert(simple_selector.nested_flags);
        return;
    }
    if (k == .Host) {
        sel_flags.insert_bits(SelectorFlags.HAS_HOST);
        spec.class_like_selectors += 1;
        if (simple_selector.has_inner_selector) {
            spec.add_assign(Specificity.from_u32(simple_selector.nested_specificity));
            sel_flags.insert(simple_selector.nested_flags);
        }
        return;
    }
    if (k == .ID) {
        spec.id_selectors += 1;
        return;
    }
    if (k == .Class
        || k == .AttributeInNoNamespace
        || k == .AttributeInNoNamespaceExists
        || k == .AttributeOther
        || k == .Root
        || k == .Empty
        || k == .Nth
        || k == .NonTSPseudoClass)
    {
        spec.class_like_selectors += 1;
        return;
    }
    if (k == .Scope || k == .ImplicitScope) {
        sel_flags.insert_bits(SelectorFlags.HAS_SCOPE);
        if (k == .Scope) {
            spec.class_like_selectors += 1;
        }
        return;
    }
    if (k == .NthOf) {
        // https://drafts.csswg.org/selectors/#specificity-rules
        spec.class_like_selectors += 1;
        spec.add_assign(Specificity.from_u32(simple_selector.nested_specificity));
        sel_flags.insert(simple_selector.nested_flags);
        return;
    }
    if (k == .Where || k == .Negation || k == .Is) {
        if (k != .Where) {
            spec.add_assign(Specificity.from_u32(simple_selector.nested_specificity));
        }
        sel_flags.insert(simple_selector.nested_flags);
        return;
    }
    if (k == .Has) {
        spec.add_assign(Specificity.from_u32(simple_selector.nested_specificity));
        sel_flags.insert(simple_selector.nested_flags);
        return;
    }
    // ExplicitUniversalType, ExplicitAnyNamespace, ExplicitNoNamespace,
    // DefaultNamespace, Namespace, RelativeSelectorAnchor, Invalid:
    // zero specificity impact.
}

/// Compute `SpecificityAndFlags` for a slice of selector components.
///
/// Mirrors `selectors::builder::specificity_and_flags`.
pub fn specificity_and_flags(
    components: []const Component,
    for_nesting_parent: bool,
): SpecificityAndFlags {
    return complex_selector_specificity_and_flags(components, for_nesting_parent);
}

/// Compute `SpecificityAndFlags` over a complex selector component slice.
///
/// Mirrors `selectors::builder::complex_selector_specificity_and_flags`.
pub fn complex_selector_specificity_and_flags(
    components: []const Component,
    for_nesting_parent: bool,
): SpecificityAndFlags {
    let spec = Specificity.zero();
    let sel_flags = SelectorFlags.empty();
    let i: usize = 0;
    while (i < components.len) {
        component_specificity(components[i], &spec, &sel_flags, for_nesting_parent);
        i += 1;
    }
    return SpecificityAndFlags.new(spec.to_u32(), sel_flags);
}

/// Compute the maximum specificity and union of flags across a slice of `Selector`s.
///
/// Mirrors `selectors::builder::selector_list_specificity_and_flags`.
pub fn selector_list_specificity_and_flags(
    selectors: []const Selector,
    for_nesting_parent: bool,
): SpecificityAndFlags {
    let max_spec: u32 = 0;
    let combined_flags = SelectorFlags.empty();
    let i: usize = 0;
    while (i < selectors.len) {
        const s = selectors[i];
        const s_flags = s.flags();
        let s_spec = s.specificity();
        if (for_nesting_parent && s_flags.intersects(SelectorFlags.forbidden_for_nesting())) {
            s_spec = specificity_and_flags(s.as_slice(), true).specificity;
        }
        if (s_spec > max_spec) {
            max_spec = s_spec;
        }
        combined_flags.insert(s_flags);
        i += 1;
    }
    return SpecificityAndFlags.new(max_spec, combined_flags);
}

/// Compute the maximum specificity and union of flags across a slice of `RelativeSelector`s.
///
/// Mirrors `selectors::builder::relative_selector_list_specificity_and_flags`.
@cfg(FEATURE_TO_SHMEM)
pub fn relative_selector_list_specificity_and_flags(
    list: []const RelativeSelector,
    for_nesting_parent: bool,
): SpecificityAndFlags {
    let max_spec: u32 = 0;
    let combined_flags = SelectorFlags.empty();
    let i: usize = 0;
    while (i < list.len) {
        const s = list[i].selector;
        const s_flags = s.flags();
        let s_spec = s.specificity();
        if (for_nesting_parent && s_flags.intersects(SelectorFlags.forbidden_for_nesting())) {
            s_spec = specificity_and_flags(s.as_slice(), true).specificity;
        }
        if (s_spec > max_spec) {
            max_spec = s_spec;
        }
        combined_flags.insert(s_flags);
        i += 1;
    }
    return SpecificityAndFlags.new(max_spec, combined_flags);
}

/// Build a `Selector` directly from a parse-order slice of components and explicit
/// specificity/flags (helper mirroring `Selector::from_vec`).
pub fn selector_from_components(
    components: []const Component,
    specificity: u32,
    sel_flags: SelectorFlags,
): Selector {
    let builder = SelectorBuilder.new();
    let i: usize = 0;
    while (i < components.len) {
        const c = components[i];
        if (c.kind == .Combinator) {
            builder.push_combinator(c.combinator);
        } else {
            builder.push_simple_selector(c);
        }
        i += 1;
    }
    return builder.build_with_specificity_and_flags(
        SpecificityAndFlags.new(specificity, sel_flags),
        .No,
    );
}
