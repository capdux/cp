// Source: crates.io/selectors (https://github.com/servo/stylo)
// Visitor traits and traversal helpers for inspecting parsed CSS selectors.

import { NamespaceConstraint } from "./attr.cp";
import {
    Combinator,
    Component,
} from "./parser_types.cp";
import {
    RelativeSelector,
    Selector,
    namespace_empty_string,
} from "./selector_ast.cp";

/// Feature flag for visitor utility implementations.
const FEATURE_VISITOR_UTILS: bool = true;

/// Bitflags indicating the kind of nested selector list currently being visited.
///
/// Mirrors `selectors::visitor::SelectorListKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectorListKind {
    /// Raw 8-bit flag mask.
    bits: u8,

    /// Visitor is inside `:not(..)`.
    pub const NEGATION: u8 = 1 << 0;
    /// Visitor is inside `:is(..)`.
    pub const IS: u8 = 1 << 1;
    /// Visitor is inside `:where(..)`.
    pub const WHERE: u8 = 1 << 2;
    /// Visitor is inside `:nth-child(.. of <selector-list>)` or `:nth-last-child(.. of <selector-list>)`.
    pub const NTH_OF: u8 = 1 << 3;
    /// Visitor is inside `:has(..)`.
    pub const HAS: u8 = 1 << 4;

    /// Construct an empty `SelectorListKind`.
    pub static fn empty(): SelectorListKind {
        return SelectorListKind{ bits: 0 };
    }

    /// Construct from raw bits.
    pub static fn from_bits(bits: u8): SelectorListKind {
        return SelectorListKind{ bits: bits & 0x1F };
    }

    /// Construct a `SelectorListKind` corresponding to a `Component`.
    pub static fn from_component(component: Component): SelectorListKind {
        if (component.kind == .Negation) return SelectorListKind.from_bits(SelectorListKind.NEGATION);
        if (component.kind == .Is) return SelectorListKind.from_bits(SelectorListKind.IS);
        if (component.kind == .Where) return SelectorListKind.from_bits(SelectorListKind.WHERE);
        if (component.kind == .NthOf) return SelectorListKind.from_bits(SelectorListKind.NTH_OF);
        if (component.kind == .Has) return SelectorListKind.from_bits(SelectorListKind.HAS);
        return SelectorListKind.empty();
    }

    /// Return true if no flags are set.
    pub fn is_empty(): bool {
        return _.bits == 0;
    }

    /// Return true if any bit in `mask` is set.
    pub fn intersects_bits(mask: u8): bool {
        return (_.bits & mask) != 0;
    }

    /// Return true if visiting inside `:not(..)`.
    pub fn in_negation(): bool {
        return _.intersects_bits(SelectorListKind.NEGATION);
    }

    /// Return true if visiting inside `:is(..)`.
    pub fn in_is(): bool {
        return _.intersects_bits(SelectorListKind.IS);
    }

    /// Return true if visiting inside `:where(..)`.
    pub fn in_where(): bool {
        return _.intersects_bits(SelectorListKind.WHERE);
    }

    /// Return true if visiting inside `:nth-child(.. of ..)` or `:nth-last-child(.. of ..)`.
    pub fn in_nth_of(): bool {
        return _.intersects_bits(SelectorListKind.NTH_OF);
    }

    /// Return true if visiting inside `:has(..)`.
    pub fn in_has(): bool {
        return _.intersects_bits(SelectorListKind.HAS);
    }

    /// Whether this nested selector is relevant for `:nth-child(.. of ..)` invalidation dependencies.
    pub fn relevant_to_nth_of_dependencies(): bool {
        return _.in_nth_of() && !_.in_has();
    }

    /// Union with another `SelectorListKind`.
    pub fn union_with(other: SelectorListKind): SelectorListKind {
        return SelectorListKind{ bits: _.bits | other.bits };
    }
}

/// A trait to visit selector properties in match order.
///
/// All `visit_*` methods return a boolean indicating whether traversal
/// should continue (`true`) or terminate early (`false`).
///
/// Mirrors `selectors::visitor::SelectorVisitor`.
pub trait SelectorVisitor {
    /// Visit an attribute selector that may match.
    fn visit_attribute_selector(
        *_,
        namespace: NamespaceConstraint,
        local_name: string,
        local_name_lower: string,
    ): bool {
        * = namespace;
        * = local_name;
        * = local_name_lower;
        return true;
    }

    /// Visit a simple selector `Component`.
    fn visit_simple_selector(*_, component: Component): bool {
        * = component;
        return true;
    }

    /// Visit a nested relative selector list (`:has(...)`).
    fn visit_relative_selector_list(*_, list: []const RelativeSelector): bool {
        * = list;
        return true;
    }

    /// Visit a nested selector list (`:is()`, `:where()`, `:not()`, `:nth-child(.. of ..)`).
    fn visit_selector_list(
        *_,
        list_kind: SelectorListKind,
        list: []const Selector,
    ): bool {
        * = list_kind;
        * = list;
        return true;
    }

    /// Visit a complex selector sequence, receiving the combinator to its right
    /// (or `null` for the rightmost subject compound).
    fn visit_complex_selector(*_, combinator_to_right: Combinator?): bool {
        * = combinator_to_right;
        return true;
    }
}

/// Summary visitor that counts visited components, attributes, and combinators.
@cfg(FEATURE_VISITOR_UTILS)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectorStatsVisitor {
    /// Total simple selectors visited.
    simple_count: usize,
    /// Total attribute selectors visited.
    attr_count: usize,
    /// Total compound sequences visited.
    compound_count: usize,
    /// Total nested selector lists visited.
    nested_list_count: usize,
    /// True if any `:has()` relative selector was observed.
    saw_relative: bool,

    /// Construct a zeroed `SelectorStatsVisitor`.
    pub static fn new(): SelectorStatsVisitor {
        return SelectorStatsVisitor{
            simple_count: 0,
            attr_count: 0,
            compound_count: 0,
            nested_list_count: 0,
            saw_relative: false,
        };
    }

    /// Visit a `Component` and record its statistics.
    pub fn visit_comp(*_, comp: Component): bool {
        _.simple_count += 1;
        if (comp.kind == .AttributeInNoNamespaceExists) {
            return _.visit_attr(
                NamespaceConstraint.specific(namespace_empty_string()),
                comp.text,
                comp.text2,
            );
        }
        if (comp.kind == .AttributeInNoNamespace) {
            return _.visit_attr(
                NamespaceConstraint.specific(namespace_empty_string()),
                comp.text,
                comp.text,
            );
        }
        if (comp.kind == .AttributeOther) {
            let ns = NamespaceConstraint.specific(namespace_empty_string());
            const opt_ns = comp.attr_other.namespace_constraint();
            if (opt_ns != null) {
                ns = opt_ns.?;
            }
            return _.visit_attr(ns, comp.attr_other.local_name, comp.attr_other.local_name_lower);
        }
        if (comp.kind == .Negation || comp.kind == .Is || comp.kind == .Where || comp.kind == .NthOf) {
            _.nested_list_count += 1;
        } else if (comp.kind == .Has) {
            _.saw_relative = true;
            _.nested_list_count += 1;
        }
        return true;
    }

    /// Record an attribute selector visit.
    pub fn visit_attr(*_, _ns: NamespaceConstraint, _local_name: string, _local_name_lower: string): bool {
        _.attr_count += 1;
        return true;
    }

    /// Traverse an entire `Selector` in match order and collect statistics.
    pub fn visit_selector(*_, selector: *const Selector): bool {
        let iter = selector.iter();
        let combinator: Combinator? = null;
        while (true) {
            _.compound_count += 1;
            * = combinator;
            while (true) {
                const c = iter.next();
                if (c == null) break;
                if (!_.visit_comp(c.?)) {
                    return false;
                }
            }
            combinator = iter.next_sequence();
            if (combinator == null) break;
        }
        return true;
    }
}

@cfg(FEATURE_VISITOR_UTILS)
impl SelectorVisitor for SelectorStatsVisitor {
    fn visit_attribute_selector(
        *_,
        namespace: NamespaceConstraint,
        local_name: string,
        local_name_lower: string,
    ): bool {
        return _.visit_attr(namespace, local_name, local_name_lower);
    }

    fn visit_simple_selector(*_, component: Component): bool {
        return _.visit_comp(component);
    }

    fn visit_relative_selector_list(*_, _list: []const RelativeSelector): bool {
        _.saw_relative = true;
        _.nested_list_count += 1;
        return true;
    }

    fn visit_selector_list(
        *_,
        _list_kind: SelectorListKind,
        list: []const Selector,
    ): bool {
        _.nested_list_count += 1;
        let i: usize = 0;
        while (i < list.len) {
            if (!_.visit_selector(&list[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    fn visit_complex_selector(*_, _combinator_to_right: Combinator?): bool {
        _.compound_count += 1;
        return true;
    }
}
