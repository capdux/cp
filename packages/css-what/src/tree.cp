// Source: crates.io/selectors (https://github.com/servo/stylo)
// DOM tree and Element trait abstraction breaking the cyclic dependency between
// layout/DOM and selector matching.

import {
    AttrSelectorOperation,
    CaseSensitivity,
    NamespaceConstraint,
    is_selector_whitespace,
    str_eq,
} from "./attr.cp";
import { BloomFilter, bloom_hash_str } from "./bloom.cp";
import { OpaqueElement } from "./nth_index_cache.cp";
import { ElementSelectorFlags, MatchingContext } from "./context.cp";
import {
    GenericNonTSPseudoClass,
    GenericPseudoElement,
} from "./parser_types.cp";
import {
    namespace_empty_string,
} from "./selector_ast.cp";

export { OpaqueElement } from "./nth_index_cache.cp";

/// Feature flag for the built-in arena-backed reference `DomTree` implementation.
const FEATURE_DOM_TREE: bool = true;

/// Maximum attributes stored per `DomNode` in the reference `DomTree`.
pub const MAX_DOM_ATTRS: usize = 16;

/// Maximum custom states (`:state(foo)`) stored per `DomNode`.
pub const MAX_DOM_STATES: usize = 8;

/// Maximum exported/declared shadow parts stored per `DomNode`.
pub const MAX_DOM_PARTS: usize = 8;

/// Maximum nodes in a stack/arena `DomTree`.
pub const MAX_DOM_NODES: usize = 256;

/// Trait that DOM element handles must implement to participate in CSS selector matching.
///
/// Mirrors all 27 methods of `selectors::tree::Element`.
pub trait Element {
    /// Convert `self` into an opaque identity handle (`OpaqueElement`).
    fn opaque_element(): OpaqueElement;

    /// Return the parent element, or `null` if this is the root or parent is not an element.
    fn parent_element_id(): usize?;

    /// Return whether the parent node of this element is a ShadowRoot.
    fn parent_node_is_shadow_root(): bool;

    /// Return the containing shadow host's node id, if this element is inside a shadow tree.
    fn containing_shadow_host_id(): usize?;

    /// Return whether we are matching on a pseudo-element.
    fn is_pseudo_element(): bool;

    /// Return the previous sibling element's node id, skipping non-element nodes.
    fn prev_sibling_element_id(): usize?;

    /// Return the next sibling element's node id, skipping non-element nodes.
    fn next_sibling_element_id(): usize?;

    /// Return the first child element's node id, skipping non-element nodes.
    fn first_element_child_id(): usize?;

    /// Return whether this element is an HTML element inside an HTML document.
    fn is_html_element_in_html_document(): bool;

    /// Return whether this element's local name matches `local_name`.
    fn has_local_name(local_name: string): bool;

    /// Return whether this element's namespace URL matches `ns` (empty string for no namespace).
    fn has_namespace(ns: string): bool;

    /// Return whether this element matches an attribute selector `(ns, local_name, operation)`.
    fn attr_matches(
        ns: NamespaceConstraint,
        local_name: string,
        operation: AttrSelectorOperation,
    ): bool;

    /// Convenience helper checking attribute existence in no namespace.
    fn has_attr_in_no_namespace(local_name: string): bool {
        return _.attr_matches(
            NamespaceConstraint.specific(namespace_empty_string()),
            local_name,
            AttrSelectorOperation.exists(),
        );
    }

    /// Match a non-tree-structural pseudo-class (`:hover`, `:focus`, `:link`, `:visited`, etc.).
    fn match_non_ts_pseudo_class(
        pc: GenericNonTSPseudoClass,
        context: *MatchingContext,
    ): bool;

    /// Match a pseudo-element (`::before`, `::after`, etc.).
    fn match_pseudo_element(
        pe: GenericPseudoElement,
        context: *MatchingContext,
    ): bool;

    /// Record selector invalidation flags on this element or its parent.
    fn apply_selector_flags(*_, flags: ElementSelectorFlags);

    /// Return whether this element is a hyperlink (`<a>`, `<area>`, `<link>` with `href`).
    fn is_link(): bool;

    /// Return whether this element is an HTML `<slot>` element.
    fn is_html_slot_element(): bool;

    /// Return the assigned `<slot>` element id for `::slotted()` matching, if any.
    fn assigned_slot_id(): usize? {
        return null;
    }

    /// Return whether this element has the given `#id` under `case_sensitivity`.
    fn has_id(id: string, case_sensitivity: CaseSensitivity): bool;

    /// Return whether this element has the given `.class` under `case_sensitivity`.
    fn has_class(name: string, case_sensitivity: CaseSensitivity): bool;

    /// Return whether this element has the custom state `:state(name)`.
    fn has_custom_state(name: string): bool;

    /// Reverse-map an `exportparts` name from outer tree to inner tree, if mapped.
    fn imported_part(name: string): string?;

    /// Return whether this element exposes shadow part `name` (`::part(name)`).
    fn is_part(name: string): bool;

    /// Return whether this element matches `:empty` (no element children and no non-empty text).
    fn is_empty(): bool;

    /// Return whether this element matches `:root` (document root element).
    fn is_root(): bool;

    /// Return whether `:nth-child` selectors should be ignored on this element.
    fn ignores_nth_child_selectors(): bool {
        return false;
    }

    /// Add hashes unique to this element (local name, id, classes) to `filter`.
    /// Returns `true` if hashes were added.
    fn add_element_unique_hashes(filter: *BloomFilter): bool;
}

/// An attribute key/value pair with optional namespace URL on a `DomNode`.
@cfg(FEATURE_DOM_TREE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DomAttr {
    /// Attribute namespace URL (`""` for no namespace).
    namespace: string,
    /// Attribute local name.
    name: string,
    /// Attribute string value.
    value: string,

    /// Construct a `DomAttr` in no namespace.
    pub static fn new(name: string, value: string): DomAttr {
        return DomAttr{ namespace: "", name: name, value: value };
    }

    /// Construct a namespaced `DomAttr`.
    pub static fn with_namespace(namespace: string, name: string, value: string): DomAttr {
        return DomAttr{ namespace: namespace, name: name, value: value };
    }
}

/// Bitflags for interactive / dynamic DOM element states (`:hover`, `:active`, `:focus`, etc.).
@cfg(FEATURE_DOM_TREE)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DomElementState {
    /// Raw state bitmask.
    bits: u32,

    /// `:hover`
    pub const HOVER: u32 = 1 << 0;
    /// `:active`
    pub const ACTIVE: u32 = 1 << 1;
    /// `:focus`
    pub const FOCUS: u32 = 1 << 2;
    /// `:focus-visible`
    pub const FOCUS_VISIBLE: u32 = 1 << 3;
    /// `:focus-within`
    pub const FOCUS_WITHIN: u32 = 1 << 4;
    /// `:checked`
    pub const CHECKED: u32 = 1 << 5;
    /// `:disabled`
    pub const DISABLED: u32 = 1 << 6;
    /// `:enabled`
    pub const ENABLED: u32 = 1 << 7;
    /// `:visited`
    pub const VISITED: u32 = 1 << 8;
    /// `:target`
    pub const TARGET: u32 = 1 << 9;
    /// `:indeterminate`
    pub const INDETERMINATE: u32 = 1 << 10;
    /// `:read-only`
    pub const READ_ONLY: u32 = 1 << 11;
    /// `:required`
    pub const REQUIRED: u32 = 1 << 12;
    /// `:valid`
    pub const VALID: u32 = 1 << 13;
    /// `:invalid`
    pub const INVALID: u32 = 1 << 14;
    /// `:placeholder-shown`
    pub const PLACEHOLDER_SHOWN: u32 = 1 << 15;

    /// Construct empty `DomElementState`.
    pub static fn empty(): DomElementState {
        return DomElementState{ bits: 0 };
    }

    /// Set a state bit.
    pub fn insert_bits(*_, mask: u32) {
        _.bits = _.bits | mask;
    }

    /// Test whether `mask` is set.
    pub fn intersects_bits(mask: u32): bool {
        return (_.bits & mask) != 0;
    }
}

/// Concrete reference DOM element node stored inside `DomTree`.
@cfg(FEATURE_DOM_TREE)
@[Clone, Debug]
pub struct DomNode {
    /// 1-based unique opaque node id.
    node_id: usize,
    /// Element local tag name (e.g., `"div"`, `"a"`, `"span"`).
    local_name: string,
    /// Element namespace URL (e.g., `""` or `"http://www.w3.org/1999/xhtml"`).
    namespace: string,
    /// Element `id` attribute value (empty if none).
    id_attr: string,
    /// Space-separated `class` attribute value (empty if none).
    class_attr: string,
    /// Language tag (`lang` attribute) for `:lang(...)`.
    lang_attr: string,
    /// Parent element index in `DomTree`, or `null` if root.
    parent: usize?,
    /// Previous sibling element index in `DomTree`, or `null`.
    prev_sibling: usize?,
    /// Next sibling element index in `DomTree`, or `null`.
    next_sibling: usize?,
    /// First child element index in `DomTree`, or `null`.
    first_child: usize?,
    /// Shadow host element index if inside a shadow root.
    shadow_host: usize?,
    /// Assigned `<slot>` element index if slotted.
    assigned_slot: usize?,
    /// True if parent node is a ShadowRoot.
    parent_is_shadow_root: bool,
    /// True if this node is the document root element.
    is_root_node: bool,
    /// True if this node is an HTML element in an HTML document.
    is_html_in_html: bool,
    /// True if this node contains non-empty text children (affects `:empty`).
    has_non_empty_text: bool,
    /// True if this node is a pseudo-element.
    is_pseudo: bool,
    /// Pseudo-element name when `is_pseudo == true`.
    pseudo_name: string,
    /// True if this node is a hyperlink.
    is_link_node: bool,
    /// True if this node is an HTML `<slot>` element.
    is_slot_node: bool,
    /// Interactive state bitflags.
    state: DomElementState,
    /// Recorded selector invalidation flags.
    selector_flags: ElementSelectorFlags,
    /// Inline attributes array.
    attrs: [16]DomAttr,
    /// Number of attributes.
    attr_count: usize,
    /// Inline custom states (`:state(foo)`).
    custom_states: [8]string,
    /// Number of custom states.
    custom_state_count: usize,
    /// Inline shadow parts (`part="foo bar"`).
    part_names: [8]string,
    /// Number of shadow parts.
    part_count: usize,

    /// Construct a new `DomNode` with the given id and tag name.
    pub static fn new(node_id: usize, local_name: string): DomNode {
        return DomNode{
            node_id: node_id,
            local_name: local_name,
            namespace: "",
            id_attr: "",
            class_attr: "",
            lang_attr: "",
            parent: null,
            prev_sibling: null,
            next_sibling: null,
            first_child: null,
            shadow_host: null,
            assigned_slot: null,
            parent_is_shadow_root: false,
            is_root_node: false,
            is_html_in_html: true,
            has_non_empty_text: false,
            is_pseudo: false,
            pseudo_name: "",
            is_link_node: false,
            is_slot_node: false,
            state: DomElementState.empty(),
            selector_flags: ElementSelectorFlags.empty(),
            attrs: [DomAttr.new("", ""); 16],
            attr_count: 0,
            custom_states: [""; 8],
            custom_state_count: 0,
            part_names: [""; 8],
            part_count: 0,
        };
    }

    /// Add an attribute to this node.
    pub fn set_attr(*_, name: string, value: string) {
        if (str_eq(name, "id")) {
            _.id_attr = value;
        } else if (str_eq(name, "class")) {
            _.class_attr = value;
        } else if (str_eq(name, "lang")) {
            _.lang_attr = value;
        } else if (str_eq(name, "href") && (str_eq(_.local_name, "a") || str_eq(_.local_name, "area") || str_eq(_.local_name, "link"))) {
            _.is_link_node = true;
        }
        if (_.attr_count < MAX_DOM_ATTRS) {
            _.attrs[_.attr_count] = DomAttr.new(name, value);
            _.attr_count += 1;
        }
    }

    /// Add a custom state name (`:state(name)`).
    pub fn add_custom_state(*_, name: string) {
        if (_.custom_state_count < MAX_DOM_STATES) {
            _.custom_states[_.custom_state_count] = name;
            _.custom_state_count += 1;
        }
    }

    /// Add a shadow part name (`::part(name)`).
    pub fn add_part(*_, name: string) {
        if (_.part_count < MAX_DOM_PARTS) {
            _.part_names[_.part_count] = name;
            _.part_count += 1;
        }
    }

    /// Check whether this node and `other` have the same local name and namespace.
    pub fn is_same_type(other: *const DomNode): bool {
        return str_eq(_.local_name, other.local_name) && str_eq(_.namespace, other.namespace);
    }
}

@cfg(FEATURE_DOM_TREE)
impl Element for DomNode {
    fn opaque_element(): OpaqueElement {
        return OpaqueElement.new(_.node_id);
    }

    fn parent_element_id(): usize? {
        return _.parent;
    }

    fn parent_node_is_shadow_root(): bool {
        return _.parent_is_shadow_root;
    }

    fn containing_shadow_host_id(): usize? {
        return _.shadow_host;
    }

    fn is_pseudo_element(): bool {
        return _.is_pseudo;
    }

    fn prev_sibling_element_id(): usize? {
        return _.prev_sibling;
    }

    fn next_sibling_element_id(): usize? {
        return _.next_sibling;
    }

    fn first_element_child_id(): usize? {
        return _.first_child;
    }

    fn is_html_element_in_html_document(): bool {
        return _.is_html_in_html;
    }

    fn has_local_name(local_name: string): bool {
        return str_eq(_.local_name, local_name);
    }

    fn has_namespace(ns: string): bool {
        return str_eq(_.namespace, ns);
    }

    fn attr_matches(
        ns: NamespaceConstraint,
        local_name: string,
        operation: AttrSelectorOperation,
    ): bool {
        let i: usize = 0;
        while (i < _.attr_count) {
            const a = _.attrs[i];
            if (ns.matches(a.namespace) && str_eq(a.name, local_name)) {
                if (operation.eval_str(a.value)) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }

    fn match_non_ts_pseudo_class(
        pc: GenericNonTSPseudoClass,
        context: *MatchingContext,
    ): bool {
        if (str_eq(pc.name, "hover")) return _.state.intersects_bits(DomElementState.HOVER);
        if (str_eq(pc.name, "active")) return _.state.intersects_bits(DomElementState.ACTIVE);
        if (str_eq(pc.name, "focus")) return _.state.intersects_bits(DomElementState.FOCUS);
        if (str_eq(pc.name, "focus-visible")) return _.state.intersects_bits(DomElementState.FOCUS_VISIBLE);
        if (str_eq(pc.name, "focus-within")) return _.state.intersects_bits(DomElementState.FOCUS_WITHIN);
        if (str_eq(pc.name, "checked")) return _.state.intersects_bits(DomElementState.CHECKED);
        if (str_eq(pc.name, "disabled")) return _.state.intersects_bits(DomElementState.DISABLED);
        if (str_eq(pc.name, "enabled")) return _.state.intersects_bits(DomElementState.ENABLED);
        if (str_eq(pc.name, "target")) return _.state.intersects_bits(DomElementState.TARGET);
        if (str_eq(pc.name, "indeterminate")) return _.state.intersects_bits(DomElementState.INDETERMINATE);
        if (str_eq(pc.name, "read-only")) return _.state.intersects_bits(DomElementState.READ_ONLY);
        if (str_eq(pc.name, "read-write")) return !_.state.intersects_bits(DomElementState.READ_ONLY);
        if (str_eq(pc.name, "required")) return _.state.intersects_bits(DomElementState.REQUIRED);
        if (str_eq(pc.name, "optional")) return !_.state.intersects_bits(DomElementState.REQUIRED);
        if (str_eq(pc.name, "valid")) return _.state.intersects_bits(DomElementState.VALID);
        if (str_eq(pc.name, "invalid")) return _.state.intersects_bits(DomElementState.INVALID);
        if (str_eq(pc.name, "placeholder-shown")) return _.state.intersects_bits(DomElementState.PLACEHOLDER_SHOWN);
        if (str_eq(pc.name, "link")) {
            return _.is_link_node && context.get_visited_handling().matches_unvisited();
        }
        if (str_eq(pc.name, "visited")) {
            return _.is_link_node && context.get_visited_handling().matches_visited();
        }
        if (str_eq(pc.name, "any-link")) {
            return _.is_link_node;
        }
        if (str_eq(pc.name, "lang") && pc.is_functional) {
            return CaseSensitivity.AsciiCaseInsensitive.eq_str(_.lang_attr, pc.arg);
        }
        if (str_eq(pc.name, "state") && pc.is_functional) {
            return _.has_custom_state(pc.arg);
        }
        return false;
    }

    fn match_pseudo_element(
        pe: GenericPseudoElement,
        _context: *MatchingContext,
    ): bool {
        if (!_.is_pseudo) return false;
        return str_eq(_.pseudo_name, pe.name);
    }

    fn apply_selector_flags(*_, flags: ElementSelectorFlags) {
        _.selector_flags = _.selector_flags.union_with(flags);
    }

    fn is_link(): bool {
        return _.is_link_node;
    }

    fn is_html_slot_element(): bool {
        return _.is_slot_node;
    }

    fn assigned_slot_id(): usize? {
        return _.assigned_slot;
    }

    fn has_id(id: string, case_sensitivity: CaseSensitivity): bool {
        if (_.id_attr.len == 0) return false;
        return case_sensitivity.eq_str(_.id_attr, id);
    }

    fn has_class(name: string, case_sensitivity: CaseSensitivity): bool {
        if (_.class_attr.len == 0 || name.len == 0) return false;
        let pos: usize = 0;
        const n = _.class_attr.len;
        while (pos < n) {
            while (pos < n && is_selector_whitespace(_.class_attr[pos])) {
                pos += 1;
            }
            if (pos >= n) break;
            const start = pos;
            while (pos < n && !is_selector_whitespace(_.class_attr[pos])) {
                pos += 1;
            }
            if (case_sensitivity.eq_str(_.class_attr[start..pos], name)) {
                return true;
            }
        }
        return false;
    }

    fn has_custom_state(name: string): bool {
        let i: usize = 0;
        while (i < _.custom_state_count) {
            if (str_eq(_.custom_states[i], name)) return true;
            i += 1;
        }
        return false;
    }

    fn imported_part(name: string): string? {
        if (_.is_part(name)) return name;
        return null;
    }

    fn is_part(name: string): bool {
        let i: usize = 0;
        while (i < _.part_count) {
            if (str_eq(_.part_names[i], name)) return true;
            i += 1;
        }
        return false;
    }

    fn is_empty(): bool {
        return _.first_child == null && !_.has_non_empty_text;
    }

    fn is_root(): bool {
        return _.is_root_node;
    }

    fn add_element_unique_hashes(filter: *BloomFilter): bool {
        if (_.local_name.len > 0) {
            filter.insert_hash(bloom_hash_str(_.local_name));
        }
        if (_.id_attr.len > 0) {
            filter.insert_hash(bloom_hash_str(_.id_attr));
        }
        let pos: usize = 0;
        const n = _.class_attr.len;
        while (pos < n) {
            while (pos < n && is_selector_whitespace(_.class_attr[pos])) {
                pos += 1;
            }
            if (pos >= n) break;
            const start = pos;
            while (pos < n && !is_selector_whitespace(_.class_attr[pos])) {
                pos += 1;
            }
            filter.insert_hash(bloom_hash_str(_.class_attr[start..pos]));
        }
        return true;
    }
}

/// Fixed-capacity arena DOM tree for zero-allocation selector matching.
@cfg(FEATURE_DOM_TREE)
@[Clone]
pub struct DomTree {
    /// Arena of `DomNode`s.
    nodes: [256]DomNode,
    /// Number of allocated nodes.
    len: usize,

    /// Construct an empty `DomTree`.
    pub static fn new(): DomTree {
        return DomTree{
            nodes: [DomNode.new(0, ""); 256],
            len: 0,
        };
    }

    /// Allocate a new element node with `local_name` and return its arena index.
    pub fn add_element(*_, local_name: string): usize? {
        if (_.len >= MAX_DOM_NODES) return null;
        const idx = _.len;
        _.nodes[idx] = DomNode.new(idx + 1, local_name);
        if (idx == 0) {
            _.nodes[idx].is_root_node = true;
        }
        _.len += 1;
        return idx;
    }

    /// Append `child_idx` as the last element child of `parent_idx`.
    pub fn append_child(*_, parent_idx: usize, child_idx: usize) {
        if (parent_idx >= _.len || child_idx >= _.len) return;
        _.nodes[child_idx].parent = parent_idx;
        if (_.nodes[parent_idx].first_child == null) {
            _.nodes[parent_idx].first_child = child_idx;
            return;
        }
        let cur = _.nodes[parent_idx].first_child.?;
        while (_.nodes[cur].next_sibling != null) {
            cur = _.nodes[cur].next_sibling.?;
        }
        _.nodes[cur].next_sibling = child_idx;
        _.nodes[child_idx].prev_sibling = cur;
    }

    /// Populate a `BloomFilter` with all ancestor hashes of `node_idx`.
    pub fn build_ancestor_bloom_filter(node_idx: usize, filter: *BloomFilter) {
        if (node_idx >= _.len) return;
        let cur = _.nodes[node_idx].parent;
        while (cur != null) {
            const idx = cur.?;
            if (idx >= _.len) break;
            * = _.nodes[idx].add_element_unique_hashes(filter);
            cur = _.nodes[idx].parent;
        }
    }
}
