// Source: crates.io/selectors (https://github.com/servo/stylo)
// Core selector AST types, traits, specificity, iterators, ancestor hashes, and CSS serialization.

import { CssWriter, ToCss } from "./sink.cp";
import {
    AttrSelectorOperator,
    AttrSelectorWithOptionalNamespace,
    NamespaceConstraint,
    NamespacePrefixConstraint,
    ParsedAttrSelectorOperation,
    ParsedCaseSensitivity,
    str_eq,
} from "./attr.cp";
import { BLOOM_HASH_MASK, bloom_hash_str } from "./bloom.cp";

/// Feature flag mirroring `selectors`'s `to_shmem` optional feature.
const FEATURE_TO_SHMEM: bool = true;

/// Feature flag for debug-mode invariant assertions.
const FEATURE_DEBUG_ASSERTIONS: bool = true;

/// Maximum 10-bit value used for each specificity component (id, class, element).
pub const MAX_10BIT: u32 = 1023;

/// Maximum inline components stored in a single `Selector` without heap allocation.
pub const MAX_SELECTOR_COMPONENTS: usize = 64;

/// Maximum inline selectors stored in a single `SelectorList`.
pub const MAX_SELECTOR_LIST_LEN: usize = 32;

/// Maximum inline selectors stored inside nested `:is()`, `:where()`, `:not()`, `:nth-child(... of S)`.
pub const MAX_NESTED_SELECTORS: usize = 16;

/// Maximum inline components stored inside a nested `NestedSelector`.
pub const MAX_NESTED_COMPONENTS: usize = 24;

/// Maximum inline part names in `::part(a b c)`.
pub const MAX_PART_NAMES: usize = 8;

/// Maximum inline relative selectors inside `:has(...)`.
pub const MAX_RELATIVE_SELECTORS: usize = 8;

/// Source location (0-based line and column) for parser error reporting.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SourceLocation {
    /// 0-based line number.
    line: u32,
    /// 0-based byte/column offset within the line.
    column: u32,

    /// Construct a `SourceLocation`.
    pub static fn new(line: u32, column: u32): SourceLocation {
        return SourceLocation{ line: line, column: column };
    }
}

/// Bitflags recording structural properties of a parsed `Selector`.
///
/// Mirrors `selectors::builder::SelectorFlags`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectorFlags {
    /// Raw 8-bit flag mask.
    bits: u8,

    /// Selector contains a pseudo-element (`::before`, `::after`, etc.).
    pub const HAS_PSEUDO: u8 = 1 << 0;
    /// Selector contains `::slotted(...)`.
    pub const HAS_SLOTTED: u8 = 1 << 1;
    /// Selector contains `::part(...)`.
    pub const HAS_PART: u8 = 1 << 2;
    /// Selector contains a CSS nesting parent selector (`&`).
    pub const HAS_PARENT: u8 = 1 << 3;
    /// Selector contains `:host` or `:host(...)`.
    pub const HAS_HOST: u8 = 1 << 4;
    /// Selector contains `:scope` or implicit `:scope`.
    pub const HAS_SCOPE: u8 = 1 << 5;

    /// Construct an empty `SelectorFlags`.
    pub static fn empty(): SelectorFlags {
        return SelectorFlags{ bits: 0 };
    }

    /// Construct `SelectorFlags` from a raw bitmask.
    pub static fn from_bits(bits: u8): SelectorFlags {
        return SelectorFlags{ bits: bits & 0x3F };
    }

    /// Flags that cannot propagate from nested selectors to outer nesting parents
    /// (`::before { & { .. } }` is invalid because `:is(::before)` is invalid).
    pub static fn forbidden_for_nesting(): SelectorFlags {
        return SelectorFlags{
            bits: SelectorFlags.HAS_PSEUDO | SelectorFlags.HAS_SLOTTED | SelectorFlags.HAS_PART,
        };
    }

    /// Return true if no flags are set.
    pub fn is_empty(): bool {
        return _.bits == 0;
    }

    /// Return true if any bit in `mask` is set.
    pub fn intersects_bits(mask: u8): bool {
        return (_.bits & mask) != 0;
    }

    /// Return true if any flag in `other` is set.
    pub fn intersects(other: SelectorFlags): bool {
        return (_.bits & other.bits) != 0;
    }

    /// Return true if all flags in `other` are set.
    pub fn contains(other: SelectorFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    /// Insert all bits from `other`.
    pub fn insert(*_, other: SelectorFlags) {
        _.bits = _.bits | other.bits;
    }

    /// Insert raw flag bits.
    pub fn insert_bits(*_, mask: u8) {
        _.bits = _.bits | mask;
    }

    /// Remove all bits from `other`.
    pub fn remove(*_, other: SelectorFlags) {
        _.bits = _.bits & (~other.bits);
    }

    /// Return the difference `self - other`.
    pub fn difference(other: SelectorFlags): SelectorFlags {
        return SelectorFlags{ bits: _.bits & (~other.bits) };
    }

    /// Return the union `self | other`.
    pub fn union_with(other: SelectorFlags): SelectorFlags {
        return SelectorFlags{ bits: _.bits | other.bits };
    }
}

/// Three-component CSS selector specificity `(id, class-like, element)`.
///
/// Mirrors `selectors::builder::Specificity`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Specificity {
    /// Count of `#id` selectors.
    id_selectors: u32,
    /// Count of `.class`, `[attr]`, and `:pseudo-class` selectors.
    class_like_selectors: u32,
    /// Count of type (`div`) and `::pseudo-element` selectors.
    element_selectors: u32,

    /// Construct zero specificity `(0, 0, 0)`.
    pub static fn zero(): Specificity {
        return Specificity{
            id_selectors: 0,
            class_like_selectors: 0,
            element_selectors: 0,
        };
    }

    /// Return the specificity of a single class-like selector `(0, 1, 0)`.
    pub static fn single_class_like(): Specificity {
        return Specificity{
            id_selectors: 0,
            class_like_selectors: 1,
            element_selectors: 0,
        };
    }

    /// Unpack a 30-bit packed specificity integer into its three 10-bit components.
    pub static fn from_u32(value: u32): Specificity {
        return Specificity{
            id_selectors: (value >> 20) & MAX_10BIT,
            class_like_selectors: (value >> 10) & MAX_10BIT,
            element_selectors: value & MAX_10BIT,
        };
    }

    /// Pack into a single 30-bit `u32` saturating each component at `MAX_10BIT`.
    pub fn to_u32(): u32 {
        let ids = _.id_selectors;
        if (ids > MAX_10BIT) ids = MAX_10BIT;
        let cls = _.class_like_selectors;
        if (cls > MAX_10BIT) cls = MAX_10BIT;
        let els = _.element_selectors;
        if (els > MAX_10BIT) els = MAX_10BIT;
        return (ids << 20) | (cls << 10) | els;
    }

    /// Return the component-wise sum `self + other`.
    pub fn add(other: Specificity): Specificity {
        return Specificity{
            id_selectors: _.id_selectors + other.id_selectors,
            class_like_selectors: _.class_like_selectors + other.class_like_selectors,
            element_selectors: _.element_selectors + other.element_selectors,
        };
    }

    /// Add `other` into `self` in place.
    pub fn add_assign(*_, other: Specificity) {
        _.id_selectors += other.id_selectors;
        _.class_like_selectors += other.class_like_selectors;
        _.element_selectors += other.element_selectors;
    }

    /// Compare two specificities lexicographically (`-1`, `0`, `1`).
    pub fn cmp(other: Specificity): i32 {
        const a = _.to_u32();
        const b = other.to_u32();
        if (a < b) return -1;
        if (a > b) return 1;
        return 0;
    }
}

/// Packed specificity integer paired with `SelectorFlags`.
///
/// Mirrors `selectors::builder::SpecificityAndFlags`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SpecificityAndFlags {
    /// 30-bit packed specificity (10 bits each for id, class, element).
    specificity: u32,
    /// Structural flags for fast matching/invalidation checks.
    flags: SelectorFlags,

    /// Construct default empty `SpecificityAndFlags`.
    pub static fn zero(): SpecificityAndFlags {
        return SpecificityAndFlags{
            specificity: 0,
            flags: SelectorFlags.empty(),
        };
    }

    /// Construct `SpecificityAndFlags` from explicit packed specificity and flags.
    pub static fn new(specificity: u32, flags: SelectorFlags): SpecificityAndFlags {
        return SpecificityAndFlags{ specificity: specificity, flags: flags };
    }
}

/// A trait that represents a CSS pseudo-element (e.g., `::before`, `::after`).
///
/// Mirrors `selectors::parser::PseudoElement`.
pub trait PseudoElement {
    /// Whether the pseudo-element supports state pseudo-classes to its right.
    fn accepts_state_pseudo_classes(): bool {
        return false;
    }

    /// Whether this pseudo-element is valid after `::slotted(..)`.
    fn valid_after_slotted(): bool {
        return false;
    }

    /// Whether this pseudo-element is valid directly after `::before` or `::after`.
    fn valid_after_before_or_after(): bool {
        return false;
    }

    /// Whether this pseudo-element is element-backed.
    fn is_element_backed(): bool {
        return false;
    }

    /// Whether this pseudo-element is `::before` or `::after`.
    fn is_before_or_after(): bool {
        return false;
    }

    /// The count contributed to element specificity by this pseudo-element.
    fn specificity_count(): u32 {
        return 1;
    }

    /// Whether this pseudo-element resides in a pseudo-element tree.
    fn is_in_pseudo_element_tree(): bool {
        return false;
    }
}

/// A trait that represents a non-tree-structural pseudo-class (e.g., `:hover`, `:active`, `:link`).
///
/// Mirrors `selectors::parser::NonTSPseudoClass`.
pub trait NonTSPseudoClass {
    /// Whether this pseudo-class is `:active` or `:hover`.
    fn is_active_or_hover(): bool;

    /// Whether this pseudo-class belongs to CSS Selectors 4 user-action pseudo-classes.
    fn is_user_action_state(): bool;
}

/// Migrated from Rust `macro_rules! with_all_bounds!` and `macro_rules! with_bounds!`
/// in `selectors/parser.rs`.
///
/// In Rust, `with_bounds!` delegates to `with_all_bounds!` to synthesize the
/// `SelectorImpl` trait with uniform trait bounds (`Clone + Eq + From<&str> + ToCss`).
/// In CP, `SelectorImpl` is declared directly as a first-class trait paired with
/// `selector_impl_bounds_check` metadata helpers.
pub trait SelectorImpl {
    /// Whether attribute hashes should be collected for Bloom filter rejection.
    fn should_collect_attr_hash(local_name: string): bool {
        * = local_name;
        return false;
    }

    /// Return the default empty namespace URL string.
    fn empty_namespace(): string {
        return "";
    }
}

/// Runtime descriptor mirroring the bounds synthesized by Rust `macro_rules! with_all_bounds!`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectorBoundsSpec {
    /// Whether `ToCss` serialization bound is required (set by `with_bounds!`).
    requires_to_css: bool,
    /// Whether `From<&str>` construction bound is required.
    requires_from_str: bool,
    /// Whether `Clone + Eq` common bounds are required.
    requires_clone_eq: bool,

    /// Instantiate bounds corresponding to `with_all_bounds!`.
    pub static fn with_all_bounds(
        requires_to_css: bool,
        requires_clone_eq: bool,
        requires_from_str: bool,
    ): SelectorBoundsSpec {
        return SelectorBoundsSpec{
            requires_to_css: requires_to_css,
            requires_from_str: requires_from_str,
            requires_clone_eq: requires_clone_eq,
        };
    }

    /// Instantiate bounds corresponding to `with_bounds!([Clone + Eq], [From<&str>])`.
    pub static fn with_bounds(): SelectorBoundsSpec {
        return SelectorBoundsSpec.with_all_bounds(true, true, true);
    }
}

/// Concrete pseudo-element representation for default selector parsing and matching.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GenericPseudoElement {
    /// Pseudo-element identifier name (without leading `::`).
    name: string,
    /// Optional functional argument slice (empty for non-functional pseudo-elements).
    arg: string,
    /// Whether this pseudo-element is functional (`::name(arg)`).
    is_functional: bool,

    /// Construct a non-functional pseudo-element (`::before`, `::after`, etc.).
    pub static fn new(name: string): GenericPseudoElement {
        return GenericPseudoElement{ name: name, arg: "", is_functional: false };
    }

    /// Construct a functional pseudo-element (`::highlight(foo)`, etc.).
    pub static fn functional(name: string, arg: string): GenericPseudoElement {
        return GenericPseudoElement{ name: name, arg: arg, is_functional: true };
    }

    /// Return true if this pseudo-element is `::before` or `::after`.
    pub fn is_before_or_after_pe(): bool {
        return str_eq(_.name, "before") || str_eq(_.name, "after");
    }

    /// Return true if this pseudo-element is `::marker` or `::backdrop`.
    pub fn is_valid_after_before_or_after_pe(): bool {
        return str_eq(_.name, "marker");
    }
}

impl PseudoElement for GenericPseudoElement {
    fn accepts_state_pseudo_classes(): bool {
        return str_eq(_.name, "marker") || str_eq(_.name, "part");
    }

    fn valid_after_slotted(): bool {
        return _.is_before_or_after_pe() || str_eq(_.name, "marker");
    }

    fn valid_after_before_or_after(): bool {
        return _.is_valid_after_before_or_after_pe();
    }

    fn is_element_backed(): bool {
        return false;
    }

    fn is_before_or_after(): bool {
        return _.is_before_or_after_pe();
    }

    fn specificity_count(): u32 {
        return 1;
    }

    fn is_in_pseudo_element_tree(): bool {
        return false;
    }
}

impl ToCss for GenericPseudoElement {
    fn to_css(dest: *CssWriter): bool {
        if (!dest.write_str("::")) return false;
        if (!dest.write_ident(_.name)) return false;
        if (_.is_functional) {
            if (!dest.write_byte('(')) return false;
            if (!dest.write_str(_.arg)) return false;
            if (!dest.write_byte(')')) return false;
        }
        return true;
    }
}

/// Concrete non-tree-structural pseudo-class representation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GenericNonTSPseudoClass {
    /// Pseudo-class name (without leading `:`).
    name: string,
    /// Optional functional argument (e.g., `"en"` for `:lang(en)`).
    arg: string,
    /// Whether this pseudo-class is functional.
    is_functional: bool,

    /// Construct a simple non-functional pseudo-class (`:hover`, `:focus`, etc.).
    pub static fn new(name: string): GenericNonTSPseudoClass {
        return GenericNonTSPseudoClass{ name: name, arg: "", is_functional: false };
    }

    /// Construct a functional pseudo-class (`:lang(en)`, `:dir(rtl)`, etc.).
    pub static fn functional(name: string, arg: string): GenericNonTSPseudoClass {
        return GenericNonTSPseudoClass{ name: name, arg: arg, is_functional: true };
    }

    /// Return true if this pseudo-class is `:active` or `:hover`.
    pub fn is_active_or_hover_pc(): bool {
        return str_eq(_.name, "active") || str_eq(_.name, "hover");
    }

    /// Return true if this pseudo-class is a CSS user-action state
    /// (`:hover`, `:active`, `:focus`, `:focus-visible`, `:focus-within`).
    pub fn is_user_action_state_pc(): bool {
        return _.is_active_or_hover_pc()
            || str_eq(_.name, "focus")
            || str_eq(_.name, "focus-visible")
            || str_eq(_.name, "focus-within");
    }
}

impl NonTSPseudoClass for GenericNonTSPseudoClass {
    fn is_active_or_hover(): bool {
        return _.is_active_or_hover_pc();
    }

    fn is_user_action_state(): bool {
        return _.is_user_action_state_pc();
    }
}

impl ToCss for GenericNonTSPseudoClass {
    fn to_css(dest: *CssWriter): bool {
        if (!dest.write_byte(':')) return false;
        if (!dest.write_ident(_.name)) return false;
        if (_.is_functional) {
            if (!dest.write_byte('(')) return false;
            if (!dest.write_str(_.arg)) return false;
            if (!dest.write_byte(')')) return false;
        }
        return true;
    }
}

/// Default concrete `SelectorImpl` implementation backed by string slices.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DefaultSelectorImpl {
    /// Whether attribute local-name hashes should be collected for Bloom rejection.
    collect_attr_hashes: bool,

    /// Construct a default `DefaultSelectorImpl`.
    pub static fn new(): DefaultSelectorImpl {
        return DefaultSelectorImpl{ collect_attr_hashes: false };
    }
}

impl SelectorImpl for DefaultSelectorImpl {
    fn should_collect_attr_hash(local_name: string): bool {
        * = local_name;
        return _.collect_attr_hashes;
    }

    fn empty_namespace(): string {
        return "";
    }
}

/// Parser configuration trait mirroring `selectors::parser::Parser`.
pub trait Parser {
    /// Whether to parse the `::slotted()` pseudo-element.
    fn parse_slotted(): bool {
        return false;
    }

    /// Whether to parse the `::part()` pseudo-element.
    fn parse_part(): bool {
        return false;
    }

    /// Whether to parse the selector list of `:nth-child(... of S)` or `:nth-last-child(... of S)`.
    fn parse_nth_child_of(): bool {
        return false;
    }

    /// Whether to parse `:is()` and `:where()` pseudo-classes.
    fn parse_is_and_where(): bool {
        return false;
    }

    /// Whether to parse the `:has()` relative selector pseudo-class.
    fn parse_has(): bool {
        return false;
    }

    /// Whether to parse the `&` delimiter as a CSS nesting parent selector.
    fn parse_parent_selector(): bool {
        return false;
    }

    /// Whether the given function name is an alias for `:is()`.
    fn is_is_alias(name: string): bool {
        * = name;
        return false;
    }

    /// Whether to parse the `:host` / `:host()` pseudo-class.
    fn parse_host(): bool {
        return false;
    }

    /// Whether to allow forgiving selector-list parsing in `:is()` / `:where()`.
    fn allow_forgiving_selectors(): bool {
        return true;
    }

    /// Return the default namespace URL, if any.
    fn default_namespace(): string? {
        return null;
    }

    /// Resolve a declared namespace prefix to its URL, if registered.
    fn namespace_for_prefix(prefix: string): string? {
        * = prefix;
        return null;
    }
}

/// Configurable concrete parser implementing `Parser` with all Selectors Level 4
/// features enabled by default.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DefaultParser {
    /// Enable `::slotted()` parsing.
    enable_slotted: bool,
    /// Enable `::part()` parsing.
    enable_part: bool,
    /// Enable `:nth-child(An+B of S)` parsing.
    enable_nth_child_of: bool,
    /// Enable `:is()` and `:where()` parsing.
    enable_is_and_where: bool,
    /// Enable `:has()` parsing.
    enable_has: bool,
    /// Enable `&` parent nesting selector parsing.
    enable_parent_selector: bool,
    /// Enable `:host` / `:host()` parsing.
    enable_host: bool,
    /// Enable forgiving selector lists in `:is()` / `:where()`.
    forgiving_selectors: bool,
    /// Optional default namespace URL.
    default_ns: string?,

    /// Construct a `DefaultParser` with all Selectors Level 4 features enabled.
    pub static fn new(): DefaultParser {
        return DefaultParser{
            enable_slotted: true,
            enable_part: true,
            enable_nth_child_of: true,
            enable_is_and_where: true,
            enable_has: true,
            enable_parent_selector: true,
            enable_host: true,
            forgiving_selectors: true,
            default_ns: null,
        };
    }

    /// Construct a strict Selectors Level 3 parser with Level 4 extensions disabled.
    pub static fn strict_level3(): DefaultParser {
        return DefaultParser{
            enable_slotted: false,
            enable_part: false,
            enable_nth_child_of: false,
            enable_is_and_where: false,
            enable_has: false,
            enable_parent_selector: false,
            enable_host: false,
            forgiving_selectors: false,
            default_ns: null,
        };
    }
}

impl Parser for DefaultParser {
    fn parse_slotted(): bool { return _.enable_slotted; }
    fn parse_part(): bool { return _.enable_part; }
    fn parse_nth_child_of(): bool { return _.enable_nth_child_of; }
    fn parse_is_and_where(): bool { return _.enable_is_and_where; }
    fn parse_has(): bool { return _.enable_has; }
    fn parse_parent_selector(): bool { return _.enable_parent_selector; }
    fn parse_host(): bool { return _.enable_host; }
    fn allow_forgiving_selectors(): bool { return _.forgiving_selectors; }
    fn default_namespace(): string? { return _.default_ns; }
}

/// Bitflags tracking the current parser state within a compound/complex selector.
///
/// Mirrors `selectors::parser::SelectorParsingState`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectorParsingState {
    /// Raw 16-bit state bitmask.
    bits: u16,

    /// Avoid adding default namespaces to non-type/universal selectors.
    pub const SKIP_DEFAULT_NAMESPACE: u16 = 1 << 0;
    /// A `::slotted()` pseudo-element has already been parsed.
    pub const AFTER_SLOTTED: u16 = 1 << 1;
    /// A `::part()` or element-backed pseudo-element has already been parsed.
    pub const AFTER_PART_LIKE: u16 = 1 << 2;
    /// A non-element-backed pseudo-element has already been parsed.
    pub const AFTER_NON_ELEMENT_BACKED_PSEUDO: u16 = 1 << 3;
    /// A non-stateful pseudo-element has already been parsed.
    pub const AFTER_NON_STATEFUL_PSEUDO_ELEMENT: u16 = 1 << 4;
    /// A generated pseudo-element (`::before`/`::after`) has already been parsed.
    pub const AFTER_BEFORE_OR_AFTER_PSEUDO: u16 = 1 << 5;
    /// Combined mask for any pseudo-element state.
    pub const AFTER_PSEUDO: u16 = (1 << 1) | (1 << 2) | (1 << 3) | (1 << 5);
    /// Explicitly disallow combinators (e.g., inside `:host()` or `::slotted()`).
    pub const DISALLOW_COMBINATORS: u16 = 1 << 6;
    /// Explicitly disallow pseudo-elements (e.g., inside `:is()`, `:where()`, `:not()`).
    pub const DISALLOW_PSEUDOS: u16 = 1 << 7;
    /// Explicitly disallow relative selectors (`:has()` inside `:has()`).
    pub const DISALLOW_RELATIVE_SELECTOR: u16 = 1 << 8;
    /// Inside a pseudo-element tree.
    pub const IN_PSEUDO_ELEMENT_TREE: u16 = 1 << 9;

    /// Construct an empty `SelectorParsingState`.
    pub static fn empty(): SelectorParsingState {
        return SelectorParsingState{ bits: 0 };
    }

    /// Construct from raw bits.
    pub static fn from_bits(bits: u16): SelectorParsingState {
        return SelectorParsingState{ bits: bits };
    }

    /// Return true if any bit in `mask` is set.
    pub fn intersects_bits(mask: u16): bool {
        return (_.bits & mask) != 0;
    }

    /// Return the union with `mask`.
    pub fn with_bits(mask: u16): SelectorParsingState {
        return SelectorParsingState{ bits: _.bits | mask };
    }

    /// Insert `mask` in place.
    pub fn insert_bits(*_, mask: u16) {
        _.bits = _.bits | mask;
    }

    /// Whether `::slotted()` is currently allowed.
    pub fn allows_slotted(): bool {
        return !_.intersects_bits(SelectorParsingState.AFTER_PSEUDO | SelectorParsingState.DISALLOW_PSEUDOS);
    }

    /// Whether `::part()` is currently allowed.
    pub fn allows_part(): bool {
        return !_.intersects_bits(SelectorParsingState.AFTER_PSEUDO | SelectorParsingState.DISALLOW_PSEUDOS);
    }

    /// Whether non-functional pseudo-classes are currently allowed.
    pub fn allows_non_functional_pseudo_classes(): bool {
        return !_.intersects_bits(
            SelectorParsingState.AFTER_SLOTTED | SelectorParsingState.AFTER_NON_STATEFUL_PSEUDO_ELEMENT,
        );
    }

    /// Whether tree-structural pseudo-classes (`:nth-child`, `:first-child`, etc.) are allowed.
    pub fn allows_tree_structural_pseudo_classes(): bool {
        return !_.intersects_bits(SelectorParsingState.AFTER_PSEUDO)
            || _.intersects_bits(SelectorParsingState.IN_PSEUDO_ELEMENT_TREE);
    }

    /// Whether combinators are allowed in this parsing state.
    pub fn allows_combinators(): bool {
        return !_.intersects_bits(SelectorParsingState.DISALLOW_COMBINATORS);
    }

    /// Whether only `:only-child` is allowed among tree-structural pseudo-classes.
    pub fn allows_only_child_pseudo_class_only(): bool {
        return _.intersects_bits(SelectorParsingState.IN_PSEUDO_ELEMENT_TREE);
    }
}

/// Specific error kinds produced during CSS selector parsing.
///
/// Mirrors `selectors::parser::SelectorParseErrorKind`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SelectorParseErrorKind {
    /// Missing qualified name in `[...]`.
    NoQualifiedNameInAttributeSelector,
    /// Selector or selector list was empty.
    EmptySelector,
    /// Trailing combinator with no following compound selector.
    DanglingCombinator,
    /// Expected a compound selector (combinator disallowed).
    NonCompoundSelector,
    /// Non-pseudo-element appeared after `::slotted()`.
    NonPseudoElementAfterSlotted,
    /// Invalid pseudo-element appeared after `::slotted()`.
    InvalidPseudoElementAfterSlotted,
    /// Pseudo-element appeared inside `:where()` / `:is()` / `:not()`.
    InvalidPseudoElementInsideWhere,
    /// Parser reached an invalid state.
    InvalidState,
    /// Unexpected token inside `[...]`.
    UnexpectedTokenInAttributeSelector,
    /// Expected `:` for a pseudo-element.
    PseudoElementExpectedColon,
    /// Expected identifier after `::`.
    PseudoElementExpectedIdent,
    /// Missing identifier after `:`.
    NoIdentForPseudo,
    /// Unsupported or unknown pseudo-class or pseudo-element.
    UnsupportedPseudoClassOrElement,
    /// Unexpected identifier token.
    UnexpectedIdent,
    /// Expected a declared namespace prefix.
    ExpectedNamespace,
    /// Expected `|` in attribute namespace selector.
    ExpectedBarInAttr,
    /// Invalid value token in attribute selector.
    BadValueInAttr,
    /// Invalid qualified name in attribute selector.
    InvalidQualNameInAttr,
    /// Unexpected token after explicit namespace `|`.
    ExplicitNamespaceUnexpectedToken,
    /// Expected identifier after `.` class prefix.
    ClassNeedsIdent,
    /// Unexpected end of input or unclosed delimiter.
    UnexpectedEof,
    /// Invalid `An+B` syntax in `:nth-*()`.
    InvalidAnPlusB,
    /// Fixed buffer capacity exceeded during zero-allocation parse.
    CapacityExceeded,
}

/// Structured selector parse error carrying error kind, location, and offending token text.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectorParseError {
    /// Error kind discriminant.
    kind: SelectorParseErrorKind,
    /// Location in input where the error occurred.
    location: SourceLocation,
    /// Optional offending token or identifier slice.
    token_text: string,

    /// Construct a new `SelectorParseError`.
    pub static fn new(
        kind: SelectorParseErrorKind,
        location: SourceLocation,
        token_text: string,
    ): SelectorParseError {
        return SelectorParseError{
            kind: kind,
            location: location,
            token_text: token_text,
        };
    }
}

/// Whether forgiving selector-list error recovery is active (`:is()` / `:where()`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ForgivingParsing {
    /// Reject the entire selector list on any invalid selector.
    No,
    /// Preserve invalid selectors as `Component.Invalid` entries.
    Yes,
}

/// Flag indicating whether relative selectors are being parsed.
///
/// Mirrors `selectors::parser::ParseRelative`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParseRelative {
    /// Expect selectors to start with a combinator (defaulting to descendant) for `:has()`.
    ForHas,
    /// Allow leading combinator and prepend `&` parent selector if omitted for CSS Nesting.
    ForNesting,
    /// Allow leading combinator and prepend implicit `:scope` if omitted for `@scope`.
    ForScope,
    /// Disallow leading combinators.
    No,
}

/// Whether a selector may match a featureless shadow host element.
///
/// Mirrors `selectors::parser::MatchesFeaturelessHost`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum MatchesFeaturelessHost {
    /// May match both a featureless host and a normal element.
    Yes,
    /// Guaranteed to only match a featureless host.
    Only,
    /// Never matches a featureless host.
    Never,

    /// Return true if this selector may match a featureless host.
    pub fn may_match(): bool {
        return _ != .Never;
    }
}

/// CSS selector combinators (including internal pseudo-element, slot, and part jumps).
///
/// Mirrors `selectors::parser::Combinator`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Combinator {
    /// Child combinator (`>`).
    Child,
    /// Descendant combinator (` `).
    Descendant,
    /// Next-sibling combinator (`+`).
    NextSibling,
    /// Subsequent-sibling combinator (`~`).
    LaterSibling,
    /// Internal combinator to the left of pseudo-elements.
    PseudoElement,
    /// Internal combinator for `::slotted()` jumping to the assigned `<slot>`.
    SlotAssignment,
    /// Internal combinator for `::part()` jumping to the containing shadow host.
    Part,

    /// Returns true if this combinator traverses toward ancestors.
    pub fn is_ancestor(): bool {
        return _ == .Child || _ == .Descendant || _ == .PseudoElement || _ == .SlotAssignment;
    }

    /// Returns true if this combinator is `Combinator.PseudoElement`.
    pub fn is_pseudo_element(): bool {
        return _ == .PseudoElement;
    }

    /// Returns true if this combinator is `NextSibling` (`+`) or `LaterSibling` (`~`).
    pub fn is_sibling(): bool {
        return _ == .NextSibling || _ == .LaterSibling;
    }

    /// Internal CSS serialization with optional leading space.
    pub fn to_css_internal(dest: *CssWriter, prefix_space: bool): bool {
        if (_ == .PseudoElement || _ == .Part || _ == .SlotAssignment) {
            return true;
        }
        if (prefix_space) {
            if (!dest.write_byte(' ')) return false;
        }
        if (_ == .Child) return dest.write_str("> ");
        if (_ == .Descendant) return true;
        if (_ == .NextSibling) return dest.write_str("+ ");
        if (_ == .LaterSibling) return dest.write_str("~ ");
        return true;
    }

    /// Serialize this combinator in relative-selector position (no leading space).
    pub fn to_css_relative(dest: *CssWriter): bool {
        return _.to_css_internal(dest, false);
    }
}

impl ToCss for Combinator {
    fn to_css(dest: *CssWriter): bool {
        return _.to_css_internal(dest, true);
    }
}

/// Discriminant for the six `:nth-*` tree-structural pseudo-classes.
///
/// Mirrors `selectors::parser::NthType`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NthType {
    /// `:nth-child` / `:first-child`.
    Child,
    /// `:nth-last-child` / `:last-child`.
    LastChild,
    /// `:only-child`.
    OnlyChild,
    /// `:nth-of-type` / `:first-of-type`.
    OfType,
    /// `:nth-last-of-type` / `:last-of-type`.
    LastOfType,
    /// `:only-of-type`.
    OnlyOfType,

    /// Return true if this is `:only-child` or `:only-of-type`.
    pub fn is_only(): bool {
        return _ == .OnlyChild || _ == .OnlyOfType;
    }

    /// Return true if this matches siblings of the same type.
    pub fn is_of_type(): bool {
        return _ == .OfType || _ == .LastOfType || _ == .OnlyOfType;
    }

    /// Return true if counting starts from the last sibling.
    pub fn is_from_end(): bool {
        return _ == .LastChild || _ == .LastOfType;
    }
}

/// The `An+B` microsyntax coefficients for `:nth-*()` pseudo-classes.
///
/// Mirrors `selectors::parser::AnPlusB`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AnPlusB {
    /// Step coefficient `A`.
    a: i32,
    /// Offset coefficient `B`.
    b: i32,

    /// Construct an `AnPlusB(a, b)` value.
    pub static fn new(a: i32, b: i32): AnPlusB {
        return AnPlusB{ a: a, b: b };
    }

    /// Return true if there exists a non-negative integer `n >= 0` such that `a * n + b == i`.
    pub fn matches_index(i: i32): bool {
        const an: i64 = (i as i64) - (_.b as i64);
        if (_.a == 0) {
            return an == 0;
        }
        const a64: i64 = _.a as i64;
        if (an % a64 != 0) {
            return false;
        }
        const n: i64 = an / a64;
        return n >= 0;
    }

    /// Serialize `<an+b>` per CSS Syntax Level 3 § 6.
    pub fn serialize_css(dest: *CssWriter): bool {
        if (_.a == 0 && _.b == 0) {
            return dest.write_byte('0');
        }
        if (_.a == 0) {
            return dest.write_i32(_.b);
        }
        if (_.a == 1) {
            if (!dest.write_byte('n')) return false;
        } else if (_.a == -1) {
            if (!dest.write_str("-n")) return false;
        } else {
            if (!dest.write_i32(_.a)) return false;
            if (!dest.write_byte('n')) return false;
        }
        if (_.b == 0) {
            return true;
        }
        if (_.b > 0) {
            if (!dest.write_byte('+')) return false;
        }
        return dest.write_i32(_.b);
    }
}

impl ToCss for AnPlusB {
    fn to_css(dest: *CssWriter): bool {
        return _.serialize_css(dest);
    }
}

/// Data for a Selectors Level 3 `:nth-*` / `:first-*` / `:last-*` / `:only-*` pseudo-class.
///
/// Mirrors `selectors::parser::NthSelectorData`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NthSelectorData {
    /// Which `:nth-*` family this pseudo-class belongs to.
    ty: NthType,
    /// True if parsed in functional form (`:nth-child(...)`), false for keywords (`:first-child`).
    is_function: bool,
    /// `An+B` coefficients.
    an_plus_b: AnPlusB,

    /// Construct `:only-child` (`of_type == false`) or `:only-of-type` (`of_type == true`).
    pub static fn only(of_type: bool): NthSelectorData {
        let ty: NthType = .OnlyChild;
        if (of_type) ty = .OnlyOfType;
        return NthSelectorData{
            ty: ty,
            is_function: false,
            an_plus_b: AnPlusB.new(0, 1),
        };
    }

    /// Construct `:first-child` or `:first-of-type`.
    pub static fn first(of_type: bool): NthSelectorData {
        let ty: NthType = .Child;
        if (of_type) ty = .OfType;
        return NthSelectorData{
            ty: ty,
            is_function: false,
            an_plus_b: AnPlusB.new(0, 1),
        };
    }

    /// Construct `:last-child` or `:last-of-type`.
    pub static fn last(of_type: bool): NthSelectorData {
        let ty: NthType = .LastChild;
        if (of_type) ty = .LastOfType;
        return NthSelectorData{
            ty: ty,
            is_function: false,
            an_plus_b: AnPlusB.new(0, 1),
        };
    }

    /// Construct a functional `:nth-*(An+B)` selector.
    pub static fn functional(ty: NthType, a: i32, b: i32): NthSelectorData {
        return NthSelectorData{
            ty: ty,
            is_function: true,
            an_plus_b: AnPlusB.new(a, b),
        };
    }

    /// Returns true if this is a simple edge selector (`:first-child` / `:last-child`).
    pub fn is_simple_edge(): bool {
        return _.an_plus_b.a == 0
            && _.an_plus_b.b == 1
            && !_.ty.is_of_type()
            && !_.ty.is_only();
    }

    /// Write the opening pseudo-class prefix (e.g., `":nth-child("` or `":first-child"`).
    pub fn write_start(dest: *CssWriter): bool {
        if (_.ty == .Child) {
            if (_.is_function) return dest.write_str(":nth-child(");
            return dest.write_str(":first-child");
        }
        if (_.ty == .LastChild) {
            if (_.is_function) return dest.write_str(":nth-last-child(");
            return dest.write_str(":last-child");
        }
        if (_.ty == .OfType) {
            if (_.is_function) return dest.write_str(":nth-of-type(");
            return dest.write_str(":first-of-type");
        }
        if (_.ty == .LastOfType) {
            if (_.is_function) return dest.write_str(":nth-last-of-type(");
            return dest.write_str(":last-of-type");
        }
        if (_.ty == .OnlyChild) {
            return dest.write_str(":only-child");
        }
        return dest.write_str(":only-of-type");
    }

    /// Serialize this `NthSelectorData` in CSS syntax.
    pub fn serialize_css(dest: *CssWriter): bool {
        if (!_.write_start(dest)) return false;
        if (_.is_function) {
            if (!_.an_plus_b.serialize_css(dest)) return false;
            if (!dest.write_byte(')')) return false;
        }
        return true;
    }
}

impl ToCss for NthSelectorData {
    fn to_css(dest: *CssWriter): bool {
        return _.serialize_css(dest);
    }
}

/// Hint constraining the DOM search space for a `:has(...)` relative selector.
///
/// Mirrors `selectors::parser::RelativeSelectorMatchHint`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum RelativeSelectorMatchHint {
    /// Within this element's subtree.
    InSubtree,
    /// Within this element's direct children.
    InChild,
    /// This element's immediate next sibling.
    InNextSibling,
    /// Within this element's next sibling's subtree.
    InNextSiblingSubtree,
    /// Within this element's subsequent siblings.
    InSibling,
    /// Across this element's subsequent siblings and their subtrees.
    InSiblingSubtree,

    /// Derive the tightest match hint from the leading relative combinator and
    /// whether the remaining selector contains descendant/child or sibling combinators.
    pub static fn new(
        relative_combinator: Combinator,
        has_child_or_descendants: bool,
        has_adjacent_or_next_siblings: bool,
    ): RelativeSelectorMatchHint {
        if (relative_combinator == .Descendant) {
            return .InSubtree;
        }
        if (relative_combinator == .Child) {
            if (!has_child_or_descendants) {
                return .InChild;
            }
            return .InSubtree;
        }
        if (relative_combinator == .NextSibling) {
            if (!has_child_or_descendants && !has_adjacent_or_next_siblings) {
                return .InNextSibling;
            }
            if (!has_child_or_descendants && has_adjacent_or_next_siblings) {
                return .InSibling;
            }
            if (has_child_or_descendants && !has_adjacent_or_next_siblings) {
                return .InNextSiblingSubtree;
            }
            return .InSiblingSubtree;
        }
        if (relative_combinator == .LaterSibling) {
            if (!has_child_or_descendants) {
                return .InSibling;
            }
            return .InSiblingSubtree;
        }
        return .InSubtree;
    }

    /// True if traversal descends into children/descendants (rather than siblings).
    pub fn is_descendant_direction(): bool {
        return _ == .InChild || _ == .InSubtree;
    }

    /// True if sibling traversal stops after the immediate next sibling.
    pub fn is_next_sibling(): bool {
        return _ == .InNextSibling || _ == .InNextSiblingSubtree;
    }

    /// True if traversal must search subtrees.
    pub fn is_subtree(): bool {
        return _ == .InSubtree || _ == .InSiblingSubtree || _ == .InNextSiblingSubtree;
    }
}

/// Bitflags summarizing combinator composition in a relative selector.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CombinatorComposition {
    /// Raw bitmask.
    bits: u8,

    /// Contains at least one `>` or ` ` combinator.
    pub const DESCENDANTS: u8 = 1 << 0;
    /// Contains at least one `+` or `~` combinator.
    pub const SIBLINGS: u8 = 1 << 1;

    /// Construct an empty composition.
    pub static fn empty(): CombinatorComposition {
        return CombinatorComposition{ bits: 0 };
    }

    /// Insert flag bits.
    pub fn insert_bits(*_, mask: u8) {
        _.bits = _.bits | mask;
    }

    /// Check whether `mask` intersects `bits`.
    pub fn intersects_bits(mask: u8): bool {
        return (_.bits & mask) != 0;
    }

    /// Return true if both `DESCENDANTS` and `SIBLINGS` are set.
    pub fn is_all(): bool {
        return (_.bits & (CombinatorComposition.DESCENDANTS | CombinatorComposition.SIBLINGS))
            == (CombinatorComposition.DESCENDANTS | CombinatorComposition.SIBLINGS);
    }
}

/// Type-selector local name carrying both original and ASCII-lowercased forms.
///
/// Mirrors `selectors::parser::LocalName`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LocalName {
    /// Original-case local name.
    name: string,
    /// ASCII-lowercased local name (for HTML documents).
    lower_name: string,

    /// Construct a `LocalName` with explicit `name` and `lower_name`.
    pub static fn new(name: string, lower_name: string): LocalName {
        return LocalName{ name: name, lower_name: lower_name };
    }
}

impl ToCss for LocalName {
    fn to_css(dest: *CssWriter): bool {
        return dest.write_ident(_.name);
    }
}

/// Discriminant for all 28 variants of `selectors::parser::Component`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ComponentKind {
    /// Type selector (`div`, `svg`, etc.).
    LocalName,
    /// ID selector (`#main`).
    ID,
    /// Class selector (`.active`).
    Class,
    /// Attribute existence selector in no namespace (`[disabled]`).
    AttributeInNoNamespaceExists,
    /// Attribute value selector in no namespace with lowercase local name (`[type="text"]`).
    AttributeInNoNamespace,
    /// General attribute selector (with optional namespace or mixed-case name).
    AttributeOther,
    /// Explicit universal type selector (`*`).
    ExplicitUniversalType,
    /// Explicit wildcard namespace (`*|`).
    ExplicitAnyNamespace,
    /// Explicit empty namespace (`|`).
    ExplicitNoNamespace,
    /// Default namespace constraint.
    DefaultNamespace,
    /// Named namespace prefix (`ns|`).
    Namespace,
    /// `:not(<selector-list>)`.
    Negation,
    /// `:root`.
    Root,
    /// `:empty`.
    Empty,
    /// `:scope`.
    Scope,
    /// Implicit `:scope` inserted inside `@scope` rules (zero specificity).
    ImplicitScope,
    /// `&` CSS nesting parent selector.
    ParentSelector,
    /// `:nth-child`, `:first-child`, `:last-child`, `:only-child`, `:nth-of-type`, etc.
    Nth,
    /// `:nth-child(An+B of S)` / `:nth-last-child(An+B of S)`.
    NthOf,
    /// Non-tree-structural pseudo-class (`:hover`, `:focus`, `:lang(en)`, etc.).
    NonTSPseudoClass,
    /// `::slotted(<compound-selector>)`.
    Slotted,
    /// `::part(<ident>+)`.
    Part,
    /// `:host` or `:host(<compound-selector>)`.
    Host,
    /// `:where(<selector-list>)`.
    Where,
    /// `:is(<selector-list>)`.
    Is,
    /// `:has(<relative-selector-list>)`.
    Has,
    /// Invalid selector preserved by forgiving parsing (`:is()` / `:where()`).
    Invalid,
    /// Implementation-defined pseudo-element (`::before`, `::after`, etc.).
    PseudoElement,
    /// Combinator (`>`, ` `, `+`, `~`, pseudo-element, slot, part).
    Combinator,
    /// Anchor pseudo-component at the start of every `:has(...)` relative selector.
    RelativeSelectorAnchor,
}

/// Compact flat representation of a CSS simple selector or combinator.
///
/// Mirrors `selectors::parser::Component` with zero-allocation value semantics.
/// Nested selector lists (`:is()`, `:where()`, `:not()`, `:has()`, `:nth-child(... of S)`,
/// `:host(...)`, `::slotted(...)`) store their raw source argument slice and precomputed
/// nested specificity/flags so `Component` stays `Copy` and flat without recursive pointer graphs.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Component {
    /// Variant discriminant.
    kind: ComponentKind,
    /// Primary string payload (local name, id, class, namespace url, invalid text, or nested selector source).
    text: string,
    /// Secondary string payload (lowercase local name, namespace prefix, attribute value, or pseudo arg).
    text2: string,
    /// Attribute selector payload for `AttributeOther`.
    attr_other: AttrSelectorWithOptionalNamespace,
    /// Attribute operator for `AttributeInNoNamespace`.
    attr_op: AttrSelectorOperator,
    /// Attribute case-sensitivity for `AttributeInNoNamespace`.
    attr_case: ParsedCaseSensitivity,
    /// `:nth-*` payload for `Nth` and `NthOf`.
    nth_data: NthSelectorData,
    /// Combinator payload for `Combinator`.
    combinator: Combinator,
    /// Pseudo-class payload for `NonTSPseudoClass`.
    pseudo_class: GenericNonTSPseudoClass,
    /// Pseudo-element payload for `PseudoElement`.
    pseudo_element: GenericPseudoElement,
    /// Whether `:host(...)` has an inner selector argument.
    has_inner_selector: bool,
    /// Precomputed specificity of nested selector argument (for `:is`, `:not`, `:has`, `:nth-of`, `:host`, `::slotted`).
    nested_specificity: u32,
    /// Precomputed flags of nested selector argument.
    nested_flags: SelectorFlags,
    /// Match hint for relative selectors (when representing a `:has(...)` argument).
    relative_hint: RelativeSelectorMatchHint,

    /// Internal zero-initialized helper.
    static fn blank(kind: ComponentKind): Component {
        return Component{
            kind: kind,
            text: "",
            text2: "",
            attr_other: AttrSelectorWithOptionalNamespace.new(
                null,
                "",
                "",
                ParsedAttrSelectorOperation.exists(),
            ),
            attr_op: .Equal,
            attr_case: .CaseSensitive,
            nth_data: NthSelectorData.first(false),
            combinator: .Descendant,
            pseudo_class: GenericNonTSPseudoClass.new(""),
            pseudo_element: GenericPseudoElement.new(""),
            has_inner_selector: false,
            nested_specificity: 0,
            nested_flags: SelectorFlags.empty(),
            relative_hint: .InSubtree,
        };
    }

    /// Construct a `LocalName` component.
    pub static fn local_name(name: string, lower_name: string): Component {
        let c = Component.blank(.LocalName);
        c.text = name;
        c.text2 = lower_name;
        return c;
    }

    /// Construct an `#id` component.
    pub static fn id(name: string): Component {
        let c = Component.blank(.ID);
        c.text = name;
        return c;
    }

    /// Construct a `.class` component.
    pub static fn class_name(name: string): Component {
        let c = Component.blank(.Class);
        c.text = name;
        return c;
    }

    /// Construct an `AttributeInNoNamespaceExists` component (`[attr]`).
    pub static fn attr_in_no_namespace_exists(attr_name: string, attr_name_lower: string): Component {
        let c = Component.blank(.AttributeInNoNamespaceExists);
        c.text = attr_name;
        c.text2 = attr_name_lower;
        return c;
    }

    /// Construct an `AttributeInNoNamespace` component (`[attr=val]`).
    pub static fn attr_in_no_namespace(
        attr_name: string,
        operator: AttrSelectorOperator,
        value: string,
        case_sensitivity: ParsedCaseSensitivity,
    ): Component {
        let c = Component.blank(.AttributeInNoNamespace);
        c.text = attr_name;
        c.text2 = value;
        c.attr_op = operator;
        c.attr_case = case_sensitivity;
        return c;
    }

    /// Construct an `AttributeOther` component.
    pub static fn attr_other_sel(sel: AttrSelectorWithOptionalNamespace): Component {
        let c = Component.blank(.AttributeOther);
        c.attr_other = sel;
        return c;
    }

    /// Construct `ExplicitUniversalType` (`*`).
    pub static fn explicit_universal_type(): Component {
        return Component.blank(.ExplicitUniversalType);
    }

    /// Construct `ExplicitAnyNamespace` (`*|`).
    pub static fn explicit_any_namespace(): Component {
        return Component.blank(.ExplicitAnyNamespace);
    }

    /// Construct `ExplicitNoNamespace` (`|`).
    pub static fn explicit_no_namespace(): Component {
        return Component.blank(.ExplicitNoNamespace);
    }

    /// Construct `DefaultNamespace(url)`.
    pub static fn default_namespace(url: string): Component {
        let c = Component.blank(.DefaultNamespace);
        c.text = url;
        return c;
    }

    /// Construct `Namespace(prefix, url)`.
    pub static fn namespace(prefix: string, url: string): Component {
        let c = Component.blank(.Namespace);
        c.text = url;
        c.text2 = prefix;
        return c;
    }

    /// Construct `:root`.
    pub static fn root(): Component {
        return Component.blank(.Root);
    }

    /// Construct `:empty`.
    pub static fn empty_pseudo(): Component {
        return Component.blank(.Empty);
    }

    /// Construct `:scope`.
    pub static fn scope(): Component {
        return Component.blank(.Scope);
    }

    /// Construct implicit `:scope`.
    pub static fn implicit_scope(): Component {
        return Component.blank(.ImplicitScope);
    }

    /// Construct `&` parent selector.
    pub static fn parent_selector(): Component {
        return Component.blank(.ParentSelector);
    }

    /// Construct `RelativeSelectorAnchor`.
    pub static fn relative_selector_anchor(): Component {
        return Component.blank(.RelativeSelectorAnchor);
    }

    /// Construct `:nth-*` component.
    pub static fn nth(data: NthSelectorData): Component {
        let c = Component.blank(.Nth);
        c.nth_data = data;
        return c;
    }

    /// Construct `:nth-child(An+B of S)` component.
    pub static fn nth_of(data: NthSelectorData, selector_list_src: string, spec: SpecificityAndFlags): Component {
        let c = Component.blank(.NthOf);
        c.nth_data = data;
        c.text = selector_list_src;
        c.nested_specificity = spec.specificity;
        c.nested_flags = spec.flags;
        return c;
    }

    /// Construct a `NonTSPseudoClass` component.
    pub static fn non_ts_pseudo_class(pc: GenericNonTSPseudoClass): Component {
        let c = Component.blank(.NonTSPseudoClass);
        c.pseudo_class = pc;
        return c;
    }

    /// Construct a `PseudoElement` component.
    pub static fn pseudo_elem(pe: GenericPseudoElement): Component {
        let c = Component.blank(.PseudoElement);
        c.pseudo_element = pe;
        return c;
    }

    /// Construct a `Combinator` component.
    pub static fn combinator_comp(comb: Combinator): Component {
        let c = Component.blank(.Combinator);
        c.combinator = comb;
        return c;
    }

    /// Construct `:not(...)`.
    pub static fn negation(selector_list_src: string, spec: SpecificityAndFlags): Component {
        let c = Component.blank(.Negation);
        c.text = selector_list_src;
        c.nested_specificity = spec.specificity;
        c.nested_flags = spec.flags;
        return c;
    }

    /// Construct `:is(...)`.
    pub static fn is_pseudo(selector_list_src: string, spec: SpecificityAndFlags): Component {
        let c = Component.blank(.Is);
        c.text = selector_list_src;
        c.nested_specificity = spec.specificity;
        c.nested_flags = spec.flags;
        return c;
    }

    /// Construct `:where(...)`.
    pub static fn where_pseudo(selector_list_src: string, flags: SelectorFlags): Component {
        let c = Component.blank(.Where);
        c.text = selector_list_src;
        c.nested_specificity = 0;
        c.nested_flags = flags;
        return c;
    }

    /// Construct `:has(...)`.
    pub static fn has_pseudo(
        selector_list_src: string,
        spec: SpecificityAndFlags,
        hint: RelativeSelectorMatchHint,
    ): Component {
        let c = Component.blank(.Has);
        c.text = selector_list_src;
        c.nested_specificity = spec.specificity;
        c.nested_flags = spec.flags;
        c.relative_hint = hint;
        return c;
    }

    /// Construct `::slotted(...)`.
    pub static fn slotted(selector_src: string, spec: SpecificityAndFlags): Component {
        let c = Component.blank(.Slotted);
        c.text = selector_src;
        c.has_inner_selector = true;
        c.nested_specificity = spec.specificity;
        c.nested_flags = spec.flags;
        return c;
    }

    /// Construct `::part(...)` with space-separated part names.
    pub static fn part(part_names: string): Component {
        let c = Component.blank(.Part);
        c.text = part_names;
        return c;
    }

    /// Construct `:host` (without argument).
    pub static fn host_plain(): Component {
        return Component.blank(.Host);
    }

    /// Construct `:host(<compound-selector>)`.
    pub static fn host_with_selector(selector_src: string, spec: SpecificityAndFlags): Component {
        let c = Component.blank(.Host);
        c.text = selector_src;
        c.has_inner_selector = true;
        c.nested_specificity = spec.specificity;
        c.nested_flags = spec.flags;
        return c;
    }

    /// Construct `Invalid(raw_text)` for forgiving selector lists.
    pub static fn invalid(raw_text: string): Component {
        let c = Component.blank(.Invalid);
        c.text = raw_text;
        return c;
    }

    /// Return true if this component is a `Combinator`.
    pub fn is_combinator(): bool {
        return _.kind == .Combinator;
    }

    /// Return true if this component is `:host` or `:host(...)`.
    pub fn is_host(): bool {
        return _.kind == .Host;
    }

    /// Return the `Combinator` if this component is a combinator, else `null`.
    pub fn as_combinator(): Combinator? {
        if (_.kind == .Combinator) {
            return _.combinator;
        }
        return null;
    }

    /// Return true if this component requires sibling index computation (`:nth-*`).
    pub fn has_indexed_selector_in_subject(): bool {
        return _.kind == .Nth || _.kind == .NthOf;
    }

    /// Whether a component to the right of a pseudo-element matches statelessly.
    pub fn matches_for_stateless_pseudo_element(): bool {
        return _.kind == .Negation;
    }

    /// Serialize this component in CSS syntax.
    pub fn serialize_css(dest: *CssWriter): bool {
        if (_.kind == .Combinator) {
            return _.combinator.to_css_internal(dest, true);
        }
        if (_.kind == .LocalName) {
            return dest.write_ident(_.text);
        }
        if (_.kind == .ID) {
            if (!dest.write_byte('#')) return false;
            return dest.write_ident(_.text);
        }
        if (_.kind == .Class) {
            if (!dest.write_byte('.')) return false;
            return dest.write_ident(_.text);
        }
        if (_.kind == .ExplicitUniversalType) {
            return dest.write_byte('*');
        }
        if (_.kind == .ExplicitAnyNamespace) {
            return dest.write_str("*|");
        }
        if (_.kind == .ExplicitNoNamespace) {
            return dest.write_byte('|');
        }
        if (_.kind == .DefaultNamespace) {
            return true;
        }
        if (_.kind == .Namespace) {
            if (!dest.write_ident(_.text2)) return false;
            return dest.write_byte('|');
        }
        if (_.kind == .AttributeInNoNamespaceExists) {
            if (!dest.write_byte('[')) return false;
            if (!dest.write_ident(_.text)) return false;
            return dest.write_byte(']');
        }
        if (_.kind == .AttributeInNoNamespace) {
            if (!dest.write_byte('[')) return false;
            if (!dest.write_ident(_.text)) return false;
            if (!dest.write_str(_.attr_op.as_str())) return false;
            if (!dest.write_css_string(_.text2)) return false;
            if (_.attr_case == .AsciiCaseInsensitive) {
                if (!dest.write_str(" i")) return false;
            } else if (_.attr_case == .ExplicitCaseSensitive) {
                if (!dest.write_str(" s")) return false;
            }
            return dest.write_byte(']');
        }
        if (_.kind == .AttributeOther) {
            return _.attr_other.serialize_css(dest);
        }
        if (_.kind == .Root) {
            return dest.write_str(":root");
        }
        if (_.kind == .Empty) {
            return dest.write_str(":empty");
        }
        if (_.kind == .Scope) {
            return dest.write_str(":scope");
        }
        if (_.kind == .ImplicitScope || _.kind == .RelativeSelectorAnchor) {
            return true;
        }
        if (_.kind == .ParentSelector) {
            return dest.write_byte('&');
        }
        if (_.kind == .Nth) {
            return _.nth_data.serialize_css(dest);
        }
        if (_.kind == .NthOf) {
            if (!_.nth_data.write_start(dest)) return false;
            if (!_.nth_data.an_plus_b.serialize_css(dest)) return false;
            if (!dest.write_str(" of ")) return false;
            if (!dest.write_str(_.text)) return false;
            return dest.write_byte(')');
        }
        if (_.kind == .NonTSPseudoClass) {
            return _.pseudo_class.to_css(dest);
        }
        if (_.kind == .PseudoElement) {
            return _.pseudo_element.to_css(dest);
        }
        if (_.kind == .Slotted) {
            if (!dest.write_str("::slotted(")) return false;
            if (!dest.write_str(_.text)) return false;
            return dest.write_byte(')');
        }
        if (_.kind == .Part) {
            if (!dest.write_str("::part(")) return false;
            if (!dest.write_str(_.text)) return false;
            return dest.write_byte(')');
        }
        if (_.kind == .Host) {
            if (!_.has_inner_selector) {
                return dest.write_str(":host");
            }
            if (!dest.write_str(":host(")) return false;
            if (!dest.write_str(_.text)) return false;
            return dest.write_byte(')');
        }
        if (_.kind == .Negation) {
            if (!dest.write_str(":not(")) return false;
            if (!dest.write_str(_.text)) return false;
            return dest.write_byte(')');
        }
        if (_.kind == .Is) {
            if (!dest.write_str(":is(")) return false;
            if (!dest.write_str(_.text)) return false;
            return dest.write_byte(')');
        }
        if (_.kind == .Where) {
            if (!dest.write_str(":where(")) return false;
            if (!dest.write_str(_.text)) return false;
            return dest.write_byte(')');
        }
        if (_.kind == .Has) {
            if (!dest.write_str(":has(")) return false;
            if (!dest.write_str(_.text)) return false;
            return dest.write_byte(')');
        }
        if (_.kind == .Invalid) {
            return dest.write_str(_.text);
        }
        return true;
    }
}

impl ToCss for Component {
    fn to_css(dest: *CssWriter): bool {
        return _.serialize_css(dest);
    }
}

/// Unique identity key for a `Selector`, used by caches such as `RelativeSelectorCache`.
