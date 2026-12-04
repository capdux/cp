// Source: crates.io/selectors (https://github.com/servo/stylo)
// @cap/css-what — Complete 1:1 CP port of crates.io/selectors (Servo/Stylo CSS Selectors Level 4
// parser, Bloom filter, AST, specificity builder, visitor, caches, and matching engine),
// plus thin backward-compatible legacy css-what token API wrappers.

import { isSpace } from "cap:ascii";
import { CssWriter } from "./sink.cp";
import { CssInput } from "./selector_ast.cp";

/// Feature flag for backward-compatible legacy `css-what` flat-token wrapper API.
const FEATURE_LEGACY_CSS_WHAT: bool = true;

// ---------------------------------------------------------------------------
// Official Rust `selectors` 0.33.0 Public Re-exports
// ---------------------------------------------------------------------------

export {
    CssWriter,
    PresenceSink,
    PushByte,
    PushU32,
    SliceSink,
    ToCss,
} from "./sink.cp";

export {
    KleeneBitAnd,
    KleeneBitOr,
    KleeneNot,
    KleeneValue,
} from "./kleene_value.cp";

export {
    NTH_CACHE_CAPACITY,
    NTH_OF_SELECTOR_CACHES_CAPACITY,
    NthIndexCache,
    NthIndexCacheInner,
    NthIndexOfSelectorsCaches,
    OpaqueElement,
    SelectorListCacheKey,
} from "./nth_index_cache.cp";

export {
    AttrOperationKind,
    AttrSelectorOperation,
    AttrSelectorOperator,
    AttrSelectorWithOptionalNamespace,
    CaseSensitivity,
    NamespaceConstraint,
    NamespaceConstraintKind,
    NamespacePrefixConstraint,
    ParsedAttrSelectorOperation,
    ParsedCaseSensitivity,
    SELECTOR_WHITESPACE,
    ascii_to_lower,
    bytes_eq,
    bytes_eq_ignore_ascii_case,
    is_selector_whitespace,
    str_eq,
    str_eq_ignore_ascii_case,
} from "./attr.cp";

export {
    ARRAY_SIZE,
    BLOOM_HASH_MASK,
    BOOL_STORAGE_BYTES,
    BenchHashGenerator,
    BloomFilter,
    BloomStorage,
    BloomStorageBool,
    BloomStorageU8,
    KEY_MASK,
    KEY_SIZE,
    NonCountingBloomFilter,
    bloom_hash_str,
    bloom_hash_str_lower,
    hash1,
    hash2,
} from "./bloom.cp";

export {
    AnPlusB,
    Combinator,
    CombinatorComposition,
    Component,
    ComponentKind,
    DefaultParser,
    DefaultSelectorImpl,
    ForgivingParsing,
    GenericNonTSPseudoClass,
    GenericPseudoElement,
    LocalName,
    MAX_10BIT,
    MAX_SELECTOR_COMPONENTS,
    MAX_SELECTOR_LIST_LEN,
    MatchesFeaturelessHost,
    NonTSPseudoClass,
    NthSelectorData,
    NthType,
    ParseRelative,
    Parser,
    PseudoElement,
    RelativeSelectorMatchHint,
    SelectorBoundsSpec,
    SelectorFlags,
    SelectorImpl,
    SelectorParseError,
    SelectorParseErrorKind,
    SelectorParsingState,
    SourceLocation,
    Specificity,
    SpecificityAndFlags,
} from "./parser_types.cp";

export {
    AncestorHashes,
    AncestorIter,
    CombinatorIter,
    CssInput,
    CssInputState,
    RelativeSelector,
    RelativeSelectorCombinatorCount,
    Selector,
    SelectorIter,
    SelectorKey,
    SelectorList,
    collect_selector_hashes,
    component_bloom_hash,
    is_all_ascii_lowercase,
    is_ascii_case_insensitive_html_attribute,
    is_css2_pseudo_element,
    is_ident_continue_byte,
    is_ident_start_byte,
    namespace_empty_string,
    to_ascii_lowercase_buf,
} from "./selector_ast.cp";

export {
    ComponentSink,
    ExactChain,
    SelectorBuilder,
    complex_selector_specificity_and_flags,
    relative_selector_list_specificity_and_flags,
    selector_from_components,
    selector_list_specificity_and_flags,
    specificity_and_flags,
} from "./builder.cp";

export {
    SelectorListKind,
    SelectorStatsVisitor,
    SelectorVisitor,
} from "./visitor.cp";

export {
    ElementSelectorFlags,
    IncludeStartingStyle,
    MatchingContext,
    MatchingForInvalidation,
    MatchingMode,
    NeedsSelectorFlags,
    QuirksMode,
    RELATIVE_CACHE_CAPACITY,
    RELATIVE_FILTER_CAPACITY,
    RelativeSelectorCache,
    RelativeSelectorCachedMatch,
    RelativeSelectorFilterMap,
    RelativeTraversalKind,
    SelectorCaches,
    VisitedHandlingMode,
} from "./context.cp";

export {
    DomAttr,
    DomElementState,
    DomNode,
    DomTree,
    Element,
    MAX_DOM_ATTRS,
    MAX_DOM_NODES,
    MAX_DOM_PARTS,
    MAX_DOM_STATES,
} from "./tree.cp";

export {
    ParseSelectorListResult,
    ParseSelectorResult,
    parse_an_plus_b,
    parse_inner_compound_selector,
    parse_selector,
    parse_selector_from_input,
    parse_selector_list,
    parse_selector_list_disallow_pseudo,
    parse_selector_list_forgiving,
    parse_selector_list_with_state,
    replace_parent_selector,
    replace_parent_selector_list,
    serialize_selector,
    serialize_selector_list,
    try_parse_combinator,
} from "./parser.cp";

export {
    CompoundMatchKind,
    CompoundSelectorMatchingResult,
    RECOMMENDED_SELECTOR_BLOOM_FILTER_SIZE,
    SelectorMatchingResult,
    SubjectOrPseudoElement,
    compound_matches_featureless_host,
    matches_compound_selector_from,
    matches_relative_selector,
    matches_selector,
    matches_selector_kleene,
    matches_selector_list,
    select_name,
    selector_may_match,
    to_unconditional_case_sensitivity,
} from "./matching.cp";

// ---------------------------------------------------------------------------
// Thin Legacy Wrappers (Backward compatibility for @cap/css-what callers)
// ---------------------------------------------------------------------------

/// Legacy flat selector token kind.
@cfg(FEATURE_LEGACY_CSS_WHAT)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CssTokenKind {
    Tag,
    Universal,
    Id,
    Class,
    Attribute,
    Pseudo,
    PseudoElement,
    Descendant,
    Child,
    Adjacent,
    Sibling,
    Comma,
}

/// Legacy flat attribute selector operator kind.
@cfg(FEATURE_LEGACY_CSS_WHAT)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AttrAction {
    Exists,
    Equals,
    Start,
    End,
    Any,
    Not,
    Element,
    Hyphen,
}

/// Legacy flat selector token struct.
@cfg(FEATURE_LEGACY_CSS_WHAT)
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CssSelectorToken {
    kind: CssTokenKind,
    name: string,
    value: string,
    action: AttrAction,
    ignore_case: bool,
}

@cfg(FEATURE_LEGACY_CSS_WHAT)
fn legacy_tok(kind: CssTokenKind, name: string, value: string, action: AttrAction, ignore_case: bool): CssSelectorToken {
    return CssSelectorToken{ kind: kind, name: name, value: value, action: action, ignore_case: ignore_case };
}

/// Legacy zero-allocation flat selector tokenizer wrapper backed by `CssInput`.
@cfg(FEATURE_LEGACY_CSS_WHAT)
pub fn parseCssSelector(selector: string, out: []CssSelectorToken): i64 {
    let input = CssInput.new(selector);
    * = input.skip_whitespace();
    if (input.is_exhausted()) return 0;

    let count: usize = 0;
    let expect_selector = true;
    let had_space = false;

    while (!input.is_exhausted()) {
        if (input.skip_whitespace()) {
            had_space = true;
            if (input.is_exhausted()) break;
        }
        const ch = input.peek().?;

        if (ch == '>' || ch == '+' || ch == '~' || ch == ',') {
            if (expect_selector || count >= out.len) return -1;
            let k: CssTokenKind = .Comma;
            if (ch == '>') k = .Child;
            else if (ch == '+') k = .Adjacent;
            else if (ch == '~') k = .Sibling;
            out[count] = legacy_tok(k, "", "", .Exists, false);
            count += 1;
            * = input.advance();
            expect_selector = true;
            had_space = false;
            continue;
        }

        if (had_space && !expect_selector) {
            if (count >= out.len) return -1;
            out[count] = legacy_tok(.Descendant, "", "", .Exists, false);
            count += 1;
        }
        had_space = false;

        if (ch == '*') {
            if (count >= out.len) return -1;
            out[count] = legacy_tok(.Universal, "*", "", .Exists, false);
            count += 1;
            * = input.advance();
            expect_selector = false;
            continue;
        }

        if (ch == '#' || ch == '.') {
            * = input.advance();
            const id = input.scan_ident();
            if (id == null || count >= out.len) return -1;
            let k: CssTokenKind = .Id;
            if (ch == '.') k = .Class;
            out[count] = legacy_tok(k, id.?, "", .Exists, false);
            count += 1;
            expect_selector = false;
            continue;
        }

        if (ch == '[') {
            * = input.advance();
            const inner = input.scan_balanced_brackets();
            if (inner == null || count >= out.len) return -1;
            let sub = CssInput.new(inner.?);
            * = sub.skip_whitespace();
            const aname = sub.scan_ident();
            if (aname == null) return -1;
            * = sub.skip_whitespace();
            if (sub.is_exhausted()) {
                out[count] = legacy_tok(.Attribute, aname.?, "", .Exists, false);
                count += 1;
                expect_selector = false;
                continue;
            }
            const op_c = sub.peek().?;
            let action: AttrAction = .Equals;
            if (op_c == '=') {
                * = sub.advance();
            } else if (sub.peek_at(1) != null && sub.peek_at(1).? == '=') {
                if (op_c == '^') action = .Start;
                else if (op_c == '$') action = .End;
                else if (op_c == '*') action = .Any;
                else if (op_c == '!') action = .Not;
                else if (op_c == '~') action = .Element;
                else if (op_c == '|') action = .Hyphen;
                else return -1;
                * = sub.advance();
                * = sub.advance();
            } else {
                return -1;
            }
            * = sub.skip_whitespace();
            if (sub.is_exhausted()) return -1;
            let val_s = "";
            const vb = sub.peek().?;
            if (vb == '"' || vb == '\'') {
                const qs = sub.scan_quoted_string();
                if (qs == null) return -1;
                val_s = qs.?;
            } else {
                const vstart = sub.pos;
                while (!sub.is_exhausted() && !isSpace(sub.peek().?)) {
                    if (sub.peek().? == '\\') {
                        * = sub.advance();
                        if (sub.is_exhausted()) return -1;
                    }
                    * = sub.advance();
                }
                if (sub.pos == vstart) return -1;
                val_s = sub.src[vstart..sub.pos];
            }
            * = sub.skip_whitespace();
            let ignore_case = false;
            if (!sub.is_exhausted()) {
                const fb = sub.peek().?;
                if (fb == 'i' || fb == 'I') ignore_case = true;
                else if (fb == 's' || fb == 'S') ignore_case = false;
                else return -1;
                * = sub.advance();
                * = sub.skip_whitespace();
                if (!sub.is_exhausted()) return -1;
            }
            out[count] = legacy_tok(.Attribute, aname.?, val_s, action, ignore_case);
            count += 1;
            expect_selector = false;
            continue;
        }

        if (ch == ':') {
            * = input.advance();
            let is_elem = false;
            if (input.peek() != null && input.peek().? == ':') {
                is_elem = true;
                * = input.advance();
            }
            const pname = input.scan_ident();
            if (pname == null) return -1;
            let parg = "";
            if (input.peek() != null && input.peek().? == '(') {
                * = input.advance();
                const pa = input.scan_balanced_parens();
                if (pa == null) return -1;
                parg = pa.?;
            }
            if (count >= out.len) return -1;
            let k: CssTokenKind = .Pseudo;
            if (is_elem) k = .PseudoElement;
            out[count] = legacy_tok(k, pname.?, parg, .Exists, false);
            count += 1;
            expect_selector = false;
            continue;
        }

        const tag = input.scan_ident();
        if (tag == null || count >= out.len) return -1;
        out[count] = legacy_tok(.Tag, tag.?, "", .Exists, false);
        count += 1;
        expect_selector = false;
    }

    if (expect_selector) return -1;
    return count as i64;
}

/// Legacy zero-allocation flat selector serializer wrapper backed by `CssWriter`.
@cfg(FEATURE_LEGACY_CSS_WHAT)
pub fn stringifyCssSelector(tokens: []const CssSelectorToken, out: []u8): usize {
    if (tokens.len == 0) return 0;
    let w = CssWriter.new(out);
    let i: usize = 0;
    while (i < tokens.len) {
        const tok = tokens[i];
        if (tok.kind == .Tag) {
            * = w.write_str(tok.name);
        } else if (tok.kind == .Universal) {
            * = w.write_byte('*');
        } else if (tok.kind == .Id) {
            * = w.write_byte('#');
            * = w.write_str(tok.name);
        } else if (tok.kind == .Class) {
            * = w.write_byte('.');
            * = w.write_str(tok.name);
        } else if (tok.kind == .Attribute) {
            * = w.write_byte('[');
            * = w.write_str(tok.name);
            if (tok.action != .Exists) {
                if (tok.action == .Equals) * = w.write_byte('=');
                else if (tok.action == .Start) * = w.write_str("^=");
                else if (tok.action == .End) * = w.write_str("$=");
                else if (tok.action == .Any) * = w.write_str("*=");
                else if (tok.action == .Not) * = w.write_str("!=");
                else if (tok.action == .Element) * = w.write_str("~=");
                else if (tok.action == .Hyphen) * = w.write_str("|=");
                * = w.write_byte('"');
                * = w.write_str(tok.value);
                * = w.write_byte('"');
                if (tok.ignore_case) * = w.write_str(" i");
            }
            * = w.write_byte(']');
        } else if (tok.kind == .Pseudo) {
            * = w.write_byte(':');
            * = w.write_str(tok.name);
            if (tok.value.len > 0) {
                * = w.write_byte('(');
                * = w.write_str(tok.value);
                * = w.write_byte(')');
            }
        } else if (tok.kind == .PseudoElement) {
            * = w.write_str("::");
            * = w.write_str(tok.name);
            if (tok.value.len > 0) {
                * = w.write_byte('(');
                * = w.write_str(tok.value);
                * = w.write_byte(')');
            }
        } else if (tok.kind == .Descendant) {
            * = w.write_byte(' ');
        } else if (tok.kind == .Child) {
            * = w.write_str(" > ");
        } else if (tok.kind == .Adjacent) {
            * = w.write_str(" + ");
        } else if (tok.kind == .Sibling) {
            * = w.write_str(" ~ ");
        } else if (tok.kind == .Comma) {
            * = w.write_str(", ");
        }
        i += 1;
    }
    if (w.has_overflow()) return 0;
    return w.len();
}
