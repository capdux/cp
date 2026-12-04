// Source: crates.io/selectors (https://github.com/servo/stylo)
// Full CSS Selectors Level 4 recursive-descent parser, An+B parser, namespace/attribute
// parser, CSS Nesting `&` substitution, and CSSOM serializer.

import { isAlpha, isDigit, isSpace } from "cap:ascii";
import { CssWriter } from "./sink.cp";
import {
    AttrSelectorOperator,
    AttrSelectorWithOptionalNamespace,
    NamespacePrefixConstraint,
    ParsedAttrSelectorOperation,
    ParsedCaseSensitivity,
    ascii_to_lower,
    is_selector_whitespace,
    str_eq,
    str_eq_ignore_ascii_case,
} from "./attr.cp";
import {
    AnPlusB,
    Combinator,
    Component,
    ComponentKind,
    DefaultParser,
    ForgivingParsing,
    GenericNonTSPseudoClass,
    GenericPseudoElement,
    MAX_SELECTOR_COMPONENTS,
    NthSelectorData,
    NthType,
    ParseRelative,
    PseudoElement,
    RelativeSelectorMatchHint,
    SelectorFlags,
    SelectorParseError,
    SelectorParseErrorKind,
    SelectorParsingState,
    SourceLocation,
    Specificity,
    SpecificityAndFlags,
} from "./parser_types.cp";
import {
    CssInput,
    CssInputState,
    RelativeSelector,
    Selector,
    SelectorList,
    is_all_ascii_lowercase,
    is_ascii_case_insensitive_html_attribute,
    is_css2_pseudo_element,
} from "./selector_ast.cp";
import {
    SelectorBuilder,
    selector_list_specificity_and_flags,
    specificity_and_flags,
} from "./builder.cp";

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

/// Feature flag for CSS Nesting `&` parent-selector substitution helpers.
const FEATURE_NESTING: bool = true;

@[Clone, Debug]
pub struct ParseSelectorResult {
    /// True if parsing succeeded.
    ok: bool,
    /// Parsed `Selector` when `ok == true`.
    selector: Selector,
    /// Error details when `ok == false`.
    err: SelectorParseError,

    /// Construct a successful result.
    pub static fn success(sel: Selector): ParseSelectorResult {
        return ParseSelectorResult{
            ok: true,
            selector: sel,
            err: SelectorParseError.new(.EmptySelector, SourceLocation.new(0, 0), ""),
        };
    }

    /// Construct an error result.
    pub static fn failure(err: SelectorParseError): ParseSelectorResult {
        return ParseSelectorResult{
            ok: false,
            selector: Selector.empty(),
            err: err,
        };
    }
}

/// Result wrapper for parsing a `SelectorList`.
@[Clone, Debug]
pub struct ParseSelectorListResult {
    /// True if parsing succeeded.
    ok: bool,
    /// Parsed `SelectorList` when `ok == true`.
    list: SelectorList,
    /// Error details when `ok == false`.
    err: SelectorParseError,

    /// Construct a successful result.
    pub static fn success(list: SelectorList): ParseSelectorListResult {
        return ParseSelectorListResult{
            ok: true,
            list: list,
            err: SelectorParseError.new(.EmptySelector, SourceLocation.new(0, 0), ""),
        };
    }

    /// Construct an error result.
    pub static fn failure(err: SelectorParseError): ParseSelectorListResult {
        return ParseSelectorListResult{
            ok: false,
            list: SelectorList.empty(),
            err: err,
        };
    }
}

/// Result wrapper for parsing a single `Component`.
@[Copy, Clone, Debug]
struct ParseComponentResult {
    ok: bool,
    component: Component,
    err: SelectorParseError,

    static fn success(c: Component): ParseComponentResult {
        return ParseComponentResult{
            ok: true,
            component: c,
            err: SelectorParseError.new(.EmptySelector, SourceLocation.new(0, 0), ""),
        };
    }

    static fn failure(err: SelectorParseError): ParseComponentResult {
        return ParseComponentResult{
            ok: false,
            component: Component.explicit_universal_type(),
            err: err,
        };
    }
}

/// Attribute case-sensitivity flag parsed inside `[attr=val <flag>]`.
@[Copy, Clone, PartialEq, Eq, Debug]
enum AttributeFlags {
    CaseSensitive,
    AsciiCaseInsensitive,
    CaseSensitivityDependsOnName,

    fn to_case_sensitivity(local_name_lower: string, have_namespace: bool): ParsedCaseSensitivity {
        if (_ == .CaseSensitive) return .ExplicitCaseSensitive;
        if (_ == .AsciiCaseInsensitive) return .AsciiCaseInsensitive;
        if (!have_namespace && is_ascii_case_insensitive_html_attribute(local_name_lower)) {
            return .AsciiCaseInsensitiveIfInHtmlElementInHtmlDocument;
        }
        return .CaseSensitive;
    }
}

/// Internal qualified-name namespace prefix kind.
@[Copy, Clone, PartialEq, Eq, Debug]
enum QNamePrefixKind {
    ImplicitNoNamespace,
    ImplicitAnyNamespace,
    ImplicitDefaultNamespace,
    ExplicitNoNamespace,
    ExplicitAnyNamespace,
    ExplicitNamespace,
}

/// Internal result of `parse_qualified_name`.
@[Copy, Clone, Debug]
struct ParsedQName {
    found: bool,
    ok: bool,
    prefix_kind: QNamePrefixKind,
    prefix: string,
    url: string,
    has_local_name: bool,
    local_name: string,
    err: SelectorParseError,
}

/// Kind of simple selector returned by `parse_one_simple_selector`.
@[Copy, Clone, PartialEq, Eq, Debug]
enum SimpleResultKind {
    None,
    SimpleSelector,
    PseudoElement,
    SlottedPseudo,
    PartPseudo,
    Error,
}

/// Result of `parse_one_simple_selector`.
@[Copy, Clone, Debug]
struct SimpleSelectorParseResult {
    kind: SimpleResultKind,
    component: Component,
    pseudo_element: GenericPseudoElement,
    err: SelectorParseError,
}

/// Parse a CSS `<an+b>` microsyntax expression (`odd`, `even`, `2n+1`, `-n+3`, `5`, etc.).
///
/// Mirrors `cssparser::parse_nth`.
pub fn parse_an_plus_b(input: *CssInput): AnPlusB? {
    * = input.skip_whitespace();
    if (input.is_exhausted()) return null;

    const st = input.state();
    const ident = input.scan_ident();
    if (ident != null) {
        const w = ident.?;
        if (str_eq_ignore_ascii_case(w, "even")) {
            return AnPlusB.new(2, 0);
        }
        if (str_eq_ignore_ascii_case(w, "odd")) {
            return AnPlusB.new(2, 1);
        }
        // Handle `n`, `-n`, `n-3`, `-n-3`
        let sign: i32 = 1;
        let idx: usize = 0;
        if (w.len > 0 && w[0] == '-') {
            sign = -1;
            idx = 1;
        }
        if (idx < w.len && (w[idx] == 'n' || w[idx] == 'N')) {
            idx += 1;
            if (idx == w.len) {
                // Optional `+ B` or `- B` following whitespace
                const after_n = input.state();
                * = input.skip_whitespace();
                const nb = input.peek();
                if (nb != null && (nb.? == '+' || nb.? == '-')) {
                    const b_sign: i32 = if (nb.? == '-') -1 else 1;
                    * = input.advance();
                    * = input.skip_whitespace();
                    const b_val = parse_unsigned_i32(input);
                    if (b_val == null) return null;
                    return AnPlusB.new(sign, b_sign * b_val.?);
                }
                input.reset(after_n);
                return AnPlusB.new(sign, 0);
            }
            if (w[idx] == '-') {
                idx += 1;
                const b_val = parse_digits_slice(w[idx..w.len]);
                if (b_val == null) return null;
                return AnPlusB.new(sign, -b_val.?);
            }
            return null;
        }
        input.reset(st);
        return null;
    }

    // Parse optional sign + digits, optionally followed by `n` / `N`
    let sign: i32 = 1;
    const ch = input.peek();
    if (ch == null) return null;
    if (ch.? == '+') {
        * = input.advance();
    } else if (ch.? == '-') {
        sign = -1;
        * = input.advance();
    }

    // `+n` or `+n+1`
    const after_sign = input.peek();
    if (after_sign != null && (after_sign.? == 'n' || after_sign.? == 'N')) {
        * = input.advance();
        return parse_an_plus_b_tail(input, sign);
    }

    const num = parse_unsigned_i32(input);
    if (num == null) return null;
    const val = sign * num.?;

    const next_c = input.peek();
    if (next_c != null && (next_c.? == 'n' || next_c.? == 'N')) {
        * = input.advance();
        return parse_an_plus_b_tail(input, val);
    }
    return AnPlusB.new(0, val);
}

fn parse_an_plus_b_tail(input: *CssInput, a_val: i32): AnPlusB? {
    // Handle `2n-1` directly attached or `2n + 1` with whitespace.
    const st = input.state();
    * = input.skip_whitespace();
    const nb = input.peek();
    if (nb != null && (nb.? == '+' || nb.? == '-')) {
        const b_sign: i32 = if (nb.? == '-') -1 else 1;
        * = input.advance();
        * = input.skip_whitespace();
        const b_num = parse_unsigned_i32(input);
        if (b_num == null) return null;
        return AnPlusB.new(a_val, b_sign * b_num.?);
    }
    input.reset(st);
    return AnPlusB.new(a_val, 0);
}

fn parse_unsigned_i32(input: *CssInput): i32? {
    let val: i64 = 0;
    let digits: usize = 0;
    while (true) {
        const b = input.peek();
        if (b == null || !isDigit(b.?)) break;
        val = val * 10 + ((b.? - '0') as i64);
        if (val > 2147483647) val = 2147483647;
        * = input.advance();
        digits += 1;
    }
    if (digits == 0) return null;
    return val as i32;
}

fn parse_digits_slice(s: string): i32? {
    if (s.len == 0) return null;
    let val: i64 = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (!isDigit(s[i])) return null;
        val = val * 10 + ((s[i] - '0') as i64);
        if (val > 2147483647) val = 2147483647;
        i += 1;
    }
    return val as i32;
}

/// Try to parse a combinator (`>`, `+`, `~`, or whitespace descendant combinator).
///
/// Mirrors `selectors::parser::try_parse_combinator`.
pub fn try_parse_combinator(input: *CssInput): Combinator? {
    let any_whitespace = false;
    while (true) {
        const before = input.state();
        if (input.skip_whitespace()) {
            any_whitespace = true;
        }
        const b = input.peek();
        if (b == null) {
            return null;
        }
        if (b.? == '>') {
            * = input.advance();
            return .Child;
        }
        if (b.? == '+') {
            * = input.advance();
            return .NextSibling;
        }
        if (b.? == '~') {
            * = input.advance();
            return .LaterSibling;
        }
        if (b.? == ',' || b.? == ')' || b.? == ']') {
            input.reset(before);
            return null;
        }
        if (any_whitespace) {
            return .Descendant;
        }
        input.reset(before);
        return null;
    }
}

/// Parse a qualified name (`ns|foo`, `*|foo`, `|foo`, `foo`, `*`).
///
/// Mirrors `selectors::parser::parse_qualified_name`.
fn parse_qualified_name(
    parser: DefaultParser,
    input: *CssInput,
    in_attr_selector: bool,
): ParsedQName {
    const start = input.state();
    const b = input.peek();
    if (b == null) {
        return ParsedQName{
            found: false,
            ok: true,
            prefix_kind: .ImplicitAnyNamespace,
            prefix: "",
            url: "",
            has_local_name: false,
            local_name: "",
            err: SelectorParseError.new(.UnexpectedEof, input.location(), ""),
        };
    }

    // Explicit empty namespace `|foo` or `|*`
    if (b.? == '|') {
        * = input.advance();
        return finish_explicit_namespace(input, .ExplicitNoNamespace, "", "", in_attr_selector);
    }

    // Universal `*` or `*|foo`
    if (b.? == '*') {
        * = input.advance();
        const after_star = input.state();
        if (input.peek() != null && input.peek().? == '|') {
            * = input.advance();
            return finish_explicit_namespace(input, .ExplicitAnyNamespace, "", "", in_attr_selector);
        }
        if (!in_attr_selector) {
            input.reset(after_star);
            let pk: QNamePrefixKind = .ImplicitAnyNamespace;
            let url = "";
            if (parser.default_ns != null) {
                pk = .ImplicitDefaultNamespace;
                url = parser.default_ns.?;
            }
            return ParsedQName{
                found: true,
                ok: true,
                prefix_kind: pk,
                prefix: "",
                url: url,
                has_local_name: false,
                local_name: "",
                err: SelectorParseError.new(.EmptySelector, input.location(), ""),
            };
        }
        return ParsedQName{
            found: false,
            ok: false,
            prefix_kind: .ImplicitNoNamespace,
            prefix: "",
            url: "",
            has_local_name: false,
            local_name: "",
            err: SelectorParseError.new(.ExpectedBarInAttr, input.location(), "*"),
        };
    }

    // Identifier: either `ident` or `prefix|local_name`
    const ident = input.scan_ident();
    if (ident != null) {
        const value = ident.?;
        const after_ident = input.state();
        if (input.peek() != null && input.peek().? == '|') {
            // Do not confuse `|=` DashMatch operator in attribute selector with namespace separator.
            if (in_attr_selector && input.peek_at(1) != null && input.peek_at(1).? == '=') {
                input.reset(after_ident);
                return ParsedQName{
                    found: true,
                    ok: true,
                    prefix_kind: .ImplicitNoNamespace,
                    prefix: "",
                    url: "",
                    has_local_name: true,
                    local_name: value,
                    err: SelectorParseError.new(.EmptySelector, input.location(), ""),
                };
            }
            * = input.advance();
            // DefaultParser has no registered namespace prefixes -> ExpectedNamespace error
            return ParsedQName{
                found: false,
                ok: false,
                prefix_kind: .ExplicitNamespace,
                prefix: value,
                url: "",
                has_local_name: false,
                local_name: "",
                err: SelectorParseError.new(.ExpectedNamespace, input.location(), value),
            };
        }
        input.reset(after_ident);
        if (in_attr_selector) {
            return ParsedQName{
                found: true,
                ok: true,
                prefix_kind: .ImplicitNoNamespace,
                prefix: "",
                url: "",
                has_local_name: true,
                local_name: value,
                err: SelectorParseError.new(.EmptySelector, input.location(), ""),
            };
        }
        let pk: QNamePrefixKind = .ImplicitAnyNamespace;
        let url = "";
        if (parser.default_ns != null) {
            pk = .ImplicitDefaultNamespace;
            url = parser.default_ns.?;
        }
        return ParsedQName{
            found: true,
            ok: true,
            prefix_kind: pk,
            prefix: "",
            url: url,
            has_local_name: true,
            local_name: value,
            err: SelectorParseError.new(.EmptySelector, input.location(), ""),
        };
    }

    input.reset(start);
    return ParsedQName{
        found: false,
        ok: true,
        prefix_kind: .ImplicitAnyNamespace,
        prefix: "",
        url: "",
        has_local_name: false,
        local_name: "",
        err: SelectorParseError.new(.EmptySelector, input.location(), ""),
    };
}

fn finish_explicit_namespace(
    input: *CssInput,
    pk: QNamePrefixKind,
    prefix: string,
    url: string,
    in_attr_selector: bool,
): ParsedQName {
    const loc = input.location();
    if (!in_attr_selector && input.peek() != null && input.peek().? == '*') {
        * = input.advance();
        return ParsedQName{
            found: true,
            ok: true,
            prefix_kind: pk,
            prefix: prefix,
            url: url,
            has_local_name: false,
            local_name: "",
            err: SelectorParseError.new(.EmptySelector, loc, ""),
        };
    }
    const local = input.scan_ident();
    if (local != null) {
        return ParsedQName{
            found: true,
            ok: true,
            prefix_kind: pk,
            prefix: prefix,
            url: url,
            has_local_name: true,
            local_name: local.?,
            err: SelectorParseError.new(.EmptySelector, loc, ""),
        };
    }
    let err_kind: SelectorParseErrorKind = .ExplicitNamespaceUnexpectedToken;
    if (in_attr_selector) {
        err_kind = .InvalidQualNameInAttr;
    }
    return ParsedQName{
        found: false,
        ok: false,
        prefix_kind: pk,
        prefix: prefix,
        url: url,
        has_local_name: false,
        local_name: "",
        err: SelectorParseError.new(err_kind, loc, ""),
    };
}

fn set_parse_error(dst: *SelectorParseError, src: SelectorParseError) {
    dst.kind = src.kind;
    dst.location = src.location;
    dst.token_text = src.token_text;
}

/// Parse a type or universal selector into `builder`.
/// Returns `1` if parsed, `0` if not a type selector, `-1` on parse error.
fn parse_type_selector(
    parser: DefaultParser,
    input: *CssInput,
    state: SelectorParsingState,
    builder: *SelectorBuilder,
    err_out: *SelectorParseError,
): i32 {
    const qn = parse_qualified_name(parser, input, false);
    if (!qn.ok) {
        set_parse_error(err_out, qn.err);
        return -1;
    }
    if (!qn.found) {
        return 0;
    }
    if (state.intersects_bits(SelectorParsingState.AFTER_PSEUDO)) {
        set_parse_error(err_out, SelectorParseError.new(.InvalidState, input.location(), ""));
        return -1;
    }
    if (qn.prefix_kind == .ImplicitDefaultNamespace) {
        builder.push_simple_selector(Component.default_namespace(qn.url));
    } else if (qn.prefix_kind == .ExplicitNamespace) {
        if (parser.default_ns != null && str_eq(qn.url, parser.default_ns.?)) {
            builder.push_simple_selector(Component.default_namespace(qn.url));
        } else {
            builder.push_simple_selector(Component.namespace(qn.prefix, qn.url));
        }
    } else if (qn.prefix_kind == .ExplicitNoNamespace) {
        builder.push_simple_selector(Component.explicit_no_namespace());
    } else if (qn.prefix_kind == .ExplicitAnyNamespace) {
        if (parser.default_ns != null) {
            builder.push_simple_selector(Component.explicit_any_namespace());
        }
    }

    if (qn.has_local_name) {
        builder.push_simple_selector(Component.local_name(qn.local_name, qn.local_name));
    } else {
        builder.push_simple_selector(Component.explicit_universal_type());
    }
    return 1;
}

/// Parse an attribute selector from the inner slice of `[...]`.
///
/// Mirrors `selectors::parser::parse_attribute_selector`.
fn parse_attribute_selector(
    parser: DefaultParser,
    inner_src: string,
    loc: SourceLocation,
): ParseComponentResult {
    let input = CssInput.new(inner_src);
    * = input.skip_whitespace();

    const qn = parse_qualified_name(parser, &input, true);
    if (!qn.ok) {
        return ParseComponentResult.failure(qn.err);
    }
    if (!qn.found || !qn.has_local_name) {
        return ParseComponentResult.failure(
            SelectorParseError.new(.NoQualifiedNameInAttributeSelector, loc, inner_src),
        );
    }

    let ns_opt: NamespacePrefixConstraint? = null;
    if (qn.prefix_kind == .ExplicitNamespace) {
        ns_opt = NamespacePrefixConstraint.specific(qn.prefix, qn.url);
    } else if (qn.prefix_kind == .ExplicitAnyNamespace) {
        ns_opt = NamespacePrefixConstraint.any();
    }

    const attr_name = qn.local_name;
    * = input.skip_whitespace();

    if (input.is_exhausted()) {
        if (ns_opt != null) {
            return ParseComponentResult.success(
                Component.attr_other_sel(
                    AttrSelectorWithOptionalNamespace.new(
                        ns_opt,
                        attr_name,
                        attr_name,
                        ParsedAttrSelectorOperation.exists(),
                    ),
                ),
            );
        }
        return ParseComponentResult.success(
            Component.attr_in_no_namespace_exists(attr_name, attr_name),
        );
    }

    // Parse attribute operator: `=`, `~=`, `|=`, `^=`, `*=`, `$=`
    const op_b = input.peek().?;
    let op: AttrSelectorOperator = .Equal;
    if (op_b == '=') {
        op = .Equal;
        * = input.advance();
    } else if (input.peek_at(1) != null && input.peek_at(1).? == '=') {
        if (op_b == '~') {
            op = .Includes;
        } else if (op_b == '|') {
            op = .DashMatch;
        } else if (op_b == '^') {
            op = .Prefix;
        } else if (op_b == '*') {
            op = .Substring;
        } else if (op_b == '$') {
            op = .Suffix;
        } else {
            return ParseComponentResult.failure(
                SelectorParseError.new(.UnexpectedTokenInAttributeSelector, input.location(), ""),
            );
        }
        * = input.advance();
        * = input.advance();
    } else {
        return ParseComponentResult.failure(
            SelectorParseError.new(.UnexpectedTokenInAttributeSelector, input.location(), ""),
        );
    }

    * = input.skip_whitespace();
    let val_str = "";
    const vb = input.peek();
    if (vb == null) {
        return ParseComponentResult.failure(
            SelectorParseError.new(.BadValueInAttr, input.location(), ""),
        );
    }
    if (vb.? == '"' || vb.? == '\'') {
        const qs = input.scan_quoted_string();
        if (qs == null) {
            return ParseComponentResult.failure(
                SelectorParseError.new(.BadValueInAttr, input.location(), ""),
            );
        }
        val_str = qs.?;
    } else {
        const id_val = input.scan_ident();
        if (id_val == null) {
            return ParseComponentResult.failure(
                SelectorParseError.new(.BadValueInAttr, input.location(), ""),
            );
        }
        val_str = id_val.?;
    }

    * = input.skip_whitespace();
    let attr_flags: AttributeFlags = .CaseSensitivityDependsOnName;
    if (!input.is_exhausted()) {
        const flag_ident = input.scan_ident();
        if (flag_ident == null) {
            return ParseComponentResult.failure(
                SelectorParseError.new(.UnexpectedTokenInAttributeSelector, input.location(), ""),
            );
        }
        if (str_eq_ignore_ascii_case(flag_ident.?, "i")) {
            attr_flags = .AsciiCaseInsensitive;
        } else if (str_eq_ignore_ascii_case(flag_ident.?, "s")) {
            attr_flags = .CaseSensitive;
        } else {
            return ParseComponentResult.failure(
                SelectorParseError.new(.UnexpectedTokenInAttributeSelector, input.location(), flag_ident.?),
            );
        }
        * = input.skip_whitespace();
        if (!input.is_exhausted()) {
            return ParseComponentResult.failure(
                SelectorParseError.new(.UnexpectedTokenInAttributeSelector, input.location(), ""),
            );
        }
    }

    const is_lower = is_all_ascii_lowercase(attr_name);
    const case_sens = attr_flags.to_case_sensitivity(attr_name, ns_opt != null);

    if (ns_opt != null || !is_lower) {
        return ParseComponentResult.success(
            Component.attr_other_sel(
                AttrSelectorWithOptionalNamespace.new(
                    ns_opt,
                    attr_name,
                    attr_name,
                    ParsedAttrSelectorOperation.with_value(op, case_sens, val_str),
                ),
            ),
        );
    }
    return ParseComponentResult.success(
        Component.attr_in_no_namespace(attr_name, op, val_str, case_sens),
    );
}

/// Parse a simple (non-functional) pseudo-class (`:hover`, `:first-child`, `:root`, etc.).
///
/// Mirrors `selectors::parser::parse_simple_pseudo_class`.
fn parse_simple_pseudo_class(
    parser: DefaultParser,
    loc: SourceLocation,
    name: string,
    state: SelectorParsingState,
): ParseComponentResult {
    if (!state.allows_non_functional_pseudo_classes()) {
        return ParseComponentResult.failure(SelectorParseError.new(.InvalidState, loc, name));
    }
    if (state.allows_tree_structural_pseudo_classes()) {
        if (state.allows_only_child_pseudo_class_only()) {
            if (str_eq_ignore_ascii_case(name, "only-child")) {
                return ParseComponentResult.success(Component.nth(NthSelectorData.only(false)));
            }
            return ParseComponentResult.failure(SelectorParseError.new(.InvalidState, loc, name));
        }
        if (str_eq_ignore_ascii_case(name, "first-child")) {
            return ParseComponentResult.success(Component.nth(NthSelectorData.first(false)));
        }
        if (str_eq_ignore_ascii_case(name, "last-child")) {
            return ParseComponentResult.success(Component.nth(NthSelectorData.last(false)));
        }
        if (str_eq_ignore_ascii_case(name, "only-child")) {
            return ParseComponentResult.success(Component.nth(NthSelectorData.only(false)));
        }
        if (str_eq_ignore_ascii_case(name, "root")) {
            return ParseComponentResult.success(Component.root());
        }
        if (str_eq_ignore_ascii_case(name, "empty")) {
            return ParseComponentResult.success(Component.empty_pseudo());
        }
        if (str_eq_ignore_ascii_case(name, "scope")) {
            return ParseComponentResult.success(Component.scope());
        }
        if (str_eq_ignore_ascii_case(name, "host") && parser.enable_host) {
            return ParseComponentResult.success(Component.host_plain());
        }
        if (str_eq_ignore_ascii_case(name, "first-of-type")) {
            return ParseComponentResult.success(Component.nth(NthSelectorData.first(true)));
        }
        if (str_eq_ignore_ascii_case(name, "last-of-type")) {
            return ParseComponentResult.success(Component.nth(NthSelectorData.last(true)));
        }
        if (str_eq_ignore_ascii_case(name, "only-of-type")) {
            return ParseComponentResult.success(Component.nth(NthSelectorData.only(true)));
        }
    }

    const pc = GenericNonTSPseudoClass.new(name);
    if (state.intersects_bits(SelectorParsingState.AFTER_NON_ELEMENT_BACKED_PSEUDO)
        && !pc.is_user_action_state_pc())
    {
        return ParseComponentResult.failure(SelectorParseError.new(.InvalidState, loc, name));
    }
    return ParseComponentResult.success(Component.non_ts_pseudo_class(pc));
}

/// Parse `:nth-child(...)`, `:nth-last-child(...)`, `:nth-of-type(...)`, `:nth-last-of-type(...)`.
///
/// Mirrors `selectors::parser::parse_nth_pseudo_class`.
fn parse_nth_pseudo_class(
    parser: DefaultParser,
    args: string,
    loc: SourceLocation,
    state: SelectorParsingState,
    ty: NthType,
): ParseComponentResult {
    if (!state.allows_tree_structural_pseudo_classes()) {
        return ParseComponentResult.failure(SelectorParseError.new(.InvalidState, loc, args));
    }
    let sub = CssInput.new(args);
    const anb = parse_an_plus_b(&sub);
    if (anb == null) {
        return ParseComponentResult.failure(SelectorParseError.new(.InvalidAnPlusB, loc, args));
    }
    const nth_data = NthSelectorData.functional(ty, anb.?.a, anb.?.b);
    * = sub.skip_whitespace();
    if (sub.is_exhausted()) {
        return ParseComponentResult.success(Component.nth(nth_data));
    }

    if (!parser.enable_nth_child_of || ty.is_of_type()) {
        return ParseComponentResult.failure(SelectorParseError.new(.InvalidAnPlusB, loc, args));
    }

    const of_kw = sub.scan_ident();
    if (of_kw == null || !str_eq_ignore_ascii_case(of_kw.?, "of")) {
        return ParseComponentResult.failure(SelectorParseError.new(.InvalidAnPlusB, loc, args));
    }
    * = sub.skip_whitespace();
    const sel_src = sub.slice_from(sub.pos);
    const inner_state = state.with_bits(
        SelectorParsingState.SKIP_DEFAULT_NAMESPACE | SelectorParsingState.DISALLOW_PSEUDOS,
    );
    const parsed_list = parse_selector_list_with_state(parser, sel_src, inner_state, .No, .No);
    if (!parsed_list.ok) {
        return ParseComponentResult.failure(parsed_list.err);
    }
    const sf = selector_list_specificity_and_flags(parsed_list.list.slice(), false);
    return ParseComponentResult.success(Component.nth_of(nth_data, sel_src, sf));
}

/// Parse a functional pseudo-class (`:not()`, `:is()`, `:where()`, `:has()`, `:nth-*()`, `:host()`, etc.).
///
/// Mirrors `selectors::parser::parse_functional_pseudo_class`.
fn parse_functional_pseudo_class(
    parser: DefaultParser,
    name: string,
    args: string,
    loc: SourceLocation,
    state: SelectorParsingState,
): ParseComponentResult {
    if (str_eq_ignore_ascii_case(name, "nth-child")) {
        return parse_nth_pseudo_class(parser, args, loc, state, .Child);
    }
    if (str_eq_ignore_ascii_case(name, "nth-of-type")) {
        return parse_nth_pseudo_class(parser, args, loc, state, .OfType);
    }
    if (str_eq_ignore_ascii_case(name, "nth-last-child")) {
        return parse_nth_pseudo_class(parser, args, loc, state, .LastChild);
    }
    if (str_eq_ignore_ascii_case(name, "nth-last-of-type")) {
        return parse_nth_pseudo_class(parser, args, loc, state, .LastOfType);
    }
    if (str_eq_ignore_ascii_case(name, "is") && parser.enable_is_and_where) {
        const inner_state = state.with_bits(
            SelectorParsingState.SKIP_DEFAULT_NAMESPACE | SelectorParsingState.DISALLOW_PSEUDOS,
        );
        const res = parse_selector_list_with_state(parser, args, inner_state, .Yes, .No);
        if (!res.ok) return ParseComponentResult.failure(res.err);
        const sf = selector_list_specificity_and_flags(res.list.slice(), true);
        return ParseComponentResult.success(Component.is_pseudo(args, sf));
    }
    if (str_eq_ignore_ascii_case(name, "where") && parser.enable_is_and_where) {
        const inner_state = state.with_bits(
            SelectorParsingState.SKIP_DEFAULT_NAMESPACE | SelectorParsingState.DISALLOW_PSEUDOS,
        );
        const res = parse_selector_list_with_state(parser, args, inner_state, .Yes, .No);
        if (!res.ok) return ParseComponentResult.failure(res.err);
        const sf = selector_list_specificity_and_flags(res.list.slice(), true);
        return ParseComponentResult.success(Component.where_pseudo(args, sf.flags));
    }
    if (str_eq_ignore_ascii_case(name, "has") && parser.enable_has) {
        if (state.intersects_bits(SelectorParsingState.DISALLOW_RELATIVE_SELECTOR)) {
            return ParseComponentResult.failure(SelectorParseError.new(.InvalidState, loc, name));
        }
        const inner_state = state.with_bits(
            SelectorParsingState.SKIP_DEFAULT_NAMESPACE
                | SelectorParsingState.DISALLOW_PSEUDOS
                | SelectorParsingState.DISALLOW_RELATIVE_SELECTOR,
        );
        const res = parse_selector_list_with_state(parser, args, inner_state, .No, .ForHas);
        if (!res.ok) return ParseComponentResult.failure(res.err);
        const sf = selector_list_specificity_and_flags(res.list.slice(), false);
        let hint: RelativeSelectorMatchHint = .InSubtree;
        if (res.list.len() > 0) {
            const rel = RelativeSelector.from_selector(res.list.selectors[0]);
            hint = rel.match_hint;
        }
        return ParseComponentResult.success(Component.has_pseudo(args, sf, hint));
    }
    if (str_eq_ignore_ascii_case(name, "host")) {
        if (!state.allows_tree_structural_pseudo_classes()) {
            return ParseComponentResult.failure(SelectorParseError.new(.InvalidState, loc, name));
        }
        const inner_res = parse_inner_compound_selector(parser, args, state);
        if (!inner_res.ok) return ParseComponentResult.failure(inner_res.err);
        const sf = SpecificityAndFlags.new(inner_res.selector.specificity(), inner_res.selector.flags());
        return ParseComponentResult.success(Component.host_with_selector(args, sf));
    }
    if (str_eq_ignore_ascii_case(name, "not")) {
        const inner_state = state.with_bits(
            SelectorParsingState.SKIP_DEFAULT_NAMESPACE | SelectorParsingState.DISALLOW_PSEUDOS,
        );
        const res = parse_selector_list_with_state(parser, args, inner_state, .No, .No);
        if (!res.ok) return ParseComponentResult.failure(res.err);
        const sf = selector_list_specificity_and_flags(res.list.slice(), true);
        return ParseComponentResult.success(Component.negation(args, sf));
    }

    if (state.intersects_bits(
        SelectorParsingState.AFTER_NON_ELEMENT_BACKED_PSEUDO | SelectorParsingState.AFTER_SLOTTED,
    )) {
        return ParseComponentResult.failure(SelectorParseError.new(.InvalidState, loc, name));
    }

    return ParseComponentResult.success(
        Component.non_ts_pseudo_class(GenericNonTSPseudoClass.functional(name, args)),
    );
}

/// Parse one simple selector other than a type selector (`#id`, `.class`, `[attr]`, `:pseudo`, `::pseudo`, `&`).
///
/// Mirrors `selectors::parser::parse_one_simple_selector`.
fn parse_one_simple_selector(
    parser: DefaultParser,
    input: *CssInput,
    state: SelectorParsingState,
): SimpleSelectorParseResult {
    const start = input.state();
    const loc = input.location();
    const b_opt = input.peek();
    if (b_opt == null) {
        return SimpleSelectorParseResult{
            kind: .None,
            component: Component.explicit_universal_type(),
            pseudo_element: GenericPseudoElement.new(""),
            err: SelectorParseError.new(.EmptySelector, loc, ""),
        };
    }
    const ch = b_opt.?;

    // `#id`
    if (ch == '#') {
        if (state.intersects_bits(SelectorParsingState.AFTER_PSEUDO)) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: SelectorParseError.new(.InvalidState, loc, "#"),
            };
        }
        * = input.advance();
        const id_name = input.scan_ident();
        if (id_name == null) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: SelectorParseError.new(.UnexpectedIdent, loc, "#"),
            };
        }
        return SimpleSelectorParseResult{
            kind: .SimpleSelector,
            component: Component.id(id_name.?),
            pseudo_element: GenericPseudoElement.new(""),
            err: SelectorParseError.new(.EmptySelector, loc, ""),
        };
    }

    // `.class`
    if (ch == '.') {
        if (state.intersects_bits(SelectorParsingState.AFTER_PSEUDO)) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: SelectorParseError.new(.InvalidState, loc, "."),
            };
        }
        * = input.advance();
        const cls_name = input.scan_ident();
        if (cls_name == null) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: SelectorParseError.new(.ClassNeedsIdent, loc, "."),
            };
        }
        return SimpleSelectorParseResult{
            kind: .SimpleSelector,
            component: Component.class_name(cls_name.?),
            pseudo_element: GenericPseudoElement.new(""),
            err: SelectorParseError.new(.EmptySelector, loc, ""),
        };
    }

    // `&` CSS Nesting parent selector
    if (ch == '&' && parser.enable_parent_selector) {
        if (state.intersects_bits(SelectorParsingState.AFTER_PSEUDO)) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: SelectorParseError.new(.InvalidState, loc, "&"),
            };
        }
        * = input.advance();
        return SimpleSelectorParseResult{
            kind: .SimpleSelector,
            component: Component.parent_selector(),
            pseudo_element: GenericPseudoElement.new(""),
            err: SelectorParseError.new(.EmptySelector, loc, ""),
        };
    }

    // `[attr...]`
    if (ch == '[') {
        if (state.intersects_bits(SelectorParsingState.AFTER_PSEUDO)) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: SelectorParseError.new(.InvalidState, loc, "["),
            };
        }
        * = input.advance();
        const inner = input.scan_balanced_brackets();
        if (inner == null) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: SelectorParseError.new(.UnexpectedEof, loc, "["),
            };
        }
        const attr_res = parse_attribute_selector(parser, inner.?, loc);
        if (!attr_res.ok) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: attr_res.err,
            };
        }
        return SimpleSelectorParseResult{
            kind: .SimpleSelector,
            component: attr_res.component,
            pseudo_element: GenericPseudoElement.new(""),
            err: SelectorParseError.new(.EmptySelector, loc, ""),
        };
    }

    // `:pseudo-class` or `::pseudo-element`
    if (ch == ':') {
        * = input.advance();
        let is_single_colon = true;
        if (input.peek() != null && input.peek().? == ':') {
            is_single_colon = false;
            * = input.advance();
        }
        const pname_opt = input.scan_ident();
        if (pname_opt == null) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: SelectorParseError.new(.PseudoElementExpectedIdent, loc, ":"),
            };
        }
        const pname = pname_opt.?;
        let is_functional = false;
        let args = "";
        if (input.peek() != null && input.peek().? == '(') {
            is_functional = true;
            * = input.advance();
            const pargs = input.scan_balanced_parens();
            if (pargs == null) {
                return SimpleSelectorParseResult{
                    kind: .Error,
                    component: Component.explicit_universal_type(),
                    pseudo_element: GenericPseudoElement.new(""),
                    err: SelectorParseError.new(.UnexpectedEof, loc, pname),
                };
            }
            args = pargs.?;
        }

        const is_pseudo_element = !is_single_colon || is_css2_pseudo_element(pname);
        if (is_pseudo_element) {
            if (state.intersects_bits(SelectorParsingState.DISALLOW_PSEUDOS)
                || (state.intersects_bits(SelectorParsingState.AFTER_NON_ELEMENT_BACKED_PSEUDO)
                    && !state.intersects_bits(SelectorParsingState.AFTER_BEFORE_OR_AFTER_PSEUDO)))
            {
                return SimpleSelectorParseResult{
                    kind: .Error,
                    component: Component.explicit_universal_type(),
                    pseudo_element: GenericPseudoElement.new(""),
                    err: SelectorParseError.new(.InvalidState, loc, pname),
                };
            }
            if (is_functional) {
                if (parser.enable_part && str_eq_ignore_ascii_case(pname, "part")) {
                    if (!state.allows_part()) {
                        return SimpleSelectorParseResult{
                            kind: .Error,
                            component: Component.explicit_universal_type(),
                            pseudo_element: GenericPseudoElement.new(""),
                            err: SelectorParseError.new(.InvalidState, loc, pname),
                        };
                    }
                    return SimpleSelectorParseResult{
                        kind: .PartPseudo,
                        component: Component.part(args),
                        pseudo_element: GenericPseudoElement.new(""),
                        err: SelectorParseError.new(.EmptySelector, loc, ""),
                    };
                }
                if (parser.enable_slotted && str_eq_ignore_ascii_case(pname, "slotted")) {
                    if (!state.allows_slotted()) {
                        return SimpleSelectorParseResult{
                            kind: .Error,
                            component: Component.explicit_universal_type(),
                            pseudo_element: GenericPseudoElement.new(""),
                            err: SelectorParseError.new(.InvalidState, loc, pname),
                        };
                    }
                    const inner_sel = parse_inner_compound_selector(parser, args, state);
                    if (!inner_sel.ok) {
                        return SimpleSelectorParseResult{
                            kind: .Error,
                            component: Component.explicit_universal_type(),
                            pseudo_element: GenericPseudoElement.new(""),
                            err: inner_sel.err,
                        };
                    }
                    const sf = SpecificityAndFlags.new(inner_sel.selector.specificity(), inner_sel.selector.flags());
                    return SimpleSelectorParseResult{
                        kind: .SlottedPseudo,
                        component: Component.slotted(args, sf),
                        pseudo_element: GenericPseudoElement.new(""),
                        err: SelectorParseError.new(.EmptySelector, loc, ""),
                    };
                }
                const pe_fn = GenericPseudoElement.functional(pname, args);
                return SimpleSelectorParseResult{
                    kind: .PseudoElement,
                    component: Component.pseudo_elem(pe_fn),
                    pseudo_element: pe_fn,
                    err: SelectorParseError.new(.EmptySelector, loc, ""),
                };
            }

            const pe = GenericPseudoElement.new(pname);
            if (state.intersects_bits(SelectorParsingState.AFTER_BEFORE_OR_AFTER_PSEUDO)
                && !pe.is_valid_after_before_or_after_pe())
            {
                return SimpleSelectorParseResult{
                    kind: .Error,
                    component: Component.explicit_universal_type(),
                    pseudo_element: pe,
                    err: SelectorParseError.new(.InvalidState, loc, pname),
                };
            }
            if (state.intersects_bits(SelectorParsingState.AFTER_SLOTTED)
                && !pe.valid_after_slotted())
            {
                return SimpleSelectorParseResult{
                    kind: .Error,
                    component: Component.explicit_universal_type(),
                    pseudo_element: pe,
                    err: SelectorParseError.new(.InvalidState, loc, pname),
                };
            }
            return SimpleSelectorParseResult{
                kind: .PseudoElement,
                component: Component.pseudo_elem(pe),
                pseudo_element: pe,
                err: SelectorParseError.new(.EmptySelector, loc, ""),
            };
        }

        // Pseudo-class
        let pc_res = ParseComponentResult.failure(SelectorParseError.new(.EmptySelector, loc, ""));
        if (is_functional) {
            pc_res = parse_functional_pseudo_class(parser, pname, args, loc, state);
        } else {
            pc_res = parse_simple_pseudo_class(parser, loc, pname, state);
        }
        if (!pc_res.ok) {
            return SimpleSelectorParseResult{
                kind: .Error,
                component: Component.explicit_universal_type(),
                pseudo_element: GenericPseudoElement.new(""),
                err: pc_res.err,
            };
        }
        return SimpleSelectorParseResult{
            kind: .SimpleSelector,
            component: pc_res.component,
            pseudo_element: GenericPseudoElement.new(""),
            err: SelectorParseError.new(.EmptySelector, loc, ""),
        };
    }

    input.reset(start);
    return SimpleSelectorParseResult{
        kind: .None,
        component: Component.explicit_universal_type(),
        pseudo_element: GenericPseudoElement.new(""),
        err: SelectorParseError.new(.EmptySelector, loc, ""),
    };
}

/// Parse one compound selector into `builder`.
/// Returns `1` if empty, `0` if non-empty, `-1` on parse error.
///
/// Mirrors `selectors::parser::parse_compound_selector`.
fn parse_compound_selector(
    parser: DefaultParser,
    state: *SelectorParsingState,
    input: *CssInput,
    builder: *SelectorBuilder,
    err_out: *SelectorParseError,
): i32 {
    * = input.skip_whitespace();
    let empty = true;

    const type_rc = parse_type_selector(parser, input, SelectorParsingState.from_bits(state.bits), builder, err_out);
    if (type_rc < 0) return -1;
    if (type_rc > 0) empty = false;

    while (true) {
        const res = parse_one_simple_selector(parser, input, SelectorParsingState.from_bits(state.bits));
        if (res.kind == .None) break;
        if (res.kind == .Error) {
            set_parse_error(err_out, res.err);
            return -1;
        }
        if (empty && parser.default_ns != null) {
            const ignore_default_ns = state.intersects_bits(SelectorParsingState.SKIP_DEFAULT_NAMESPACE)
                || (res.kind == .SimpleSelector && res.component.kind == .Host);
            if (!ignore_default_ns) {
                builder.push_simple_selector(Component.default_namespace(parser.default_ns.?));
            }
        }
        empty = false;

        if (res.kind == .SimpleSelector) {
            builder.push_simple_selector(res.component);
        } else if (res.kind == .PartPseudo) {
            state.insert_bits(SelectorParsingState.AFTER_PART_LIKE);
            builder.push_combinator(.Part);
            builder.push_simple_selector(res.component);
        } else if (res.kind == .SlottedPseudo) {
            state.insert_bits(SelectorParsingState.AFTER_SLOTTED);
            builder.push_combinator(.SlotAssignment);
            builder.push_simple_selector(res.component);
        } else if (res.kind == .PseudoElement) {
            const pe = res.pseudo_element;
            if (pe.is_element_backed()) {
                state.insert_bits(SelectorParsingState.AFTER_PART_LIKE);
            } else {
                state.insert_bits(SelectorParsingState.AFTER_NON_ELEMENT_BACKED_PSEUDO);
                if (pe.is_before_or_after_pe()) {
                    state.insert_bits(SelectorParsingState.AFTER_BEFORE_OR_AFTER_PSEUDO);
                }
            }
            if (!pe.accepts_state_pseudo_classes()) {
                state.insert_bits(SelectorParsingState.AFTER_NON_STATEFUL_PSEUDO_ELEMENT);
            }
            if (pe.is_in_pseudo_element_tree()) {
                state.insert_bits(SelectorParsingState.IN_PSEUDO_ELEMENT_TREE);
            }
            builder.push_combinator(.PseudoElement);
            builder.push_simple_selector(res.component);
        }
    }

    if (empty) return 1;
    return 0;
}

/// Parse one compound selector suitable for `:host(...)` or `::slotted(...)`.
///
/// Mirrors `selectors::parser::parse_inner_compound_selector`.
pub fn parse_inner_compound_selector(
    parser: DefaultParser,
    src: string,
    state: SelectorParsingState,
): ParseSelectorResult {
    let input = CssInput.new(src);
    const inner_state = state.with_bits(
        SelectorParsingState.DISALLOW_PSEUDOS | SelectorParsingState.DISALLOW_COMBINATORS,
    );
    const res = parse_selector_from_input(parser, &input, inner_state, .No);
    if (!res.ok) return res;
    * = input.skip_whitespace();
    if (!input.is_exhausted()) {
        return ParseSelectorResult.failure(
            SelectorParseError.new(.NonCompoundSelector, input.location(), input.slice_from(input.pos)),
        );
    }
    return res;
}

/// Parse a single complex `Selector` from `input`.
///
/// Mirrors `selectors::parser::parse_selector`.
pub fn parse_selector_from_input(
    parser: DefaultParser,
    input: *CssInput,
    state_in: SelectorParsingState,
    parse_relative: ParseRelative,
): ParseSelectorResult {
    let state = state_in;
    let builder = SelectorBuilder.new();
    * = input.skip_whitespace();

    if (parse_relative != .No) {
        const comb = try_parse_combinator(input);
        if (parse_relative == .ForHas) {
            builder.push_simple_selector(Component.relative_selector_anchor());
            if (comb != null) {
                builder.push_combinator(comb.?);
            } else {
                builder.push_combinator(.Descendant);
            }
        } else if (parse_relative == .ForNesting || parse_relative == .ForScope) {
            if (comb != null) {
                if (parse_relative == .ForNesting) {
                    builder.push_simple_selector(Component.parent_selector());
                } else {
                    builder.push_simple_selector(Component.implicit_scope());
                }
                builder.push_combinator(comb.?);
            }
        }
    }

    let err = SelectorParseError.new(.EmptySelector, input.location(), "");
    while (true) {
        const rc = parse_compound_selector(parser, &state, input, &builder, &err);
        if (rc < 0) {
            return ParseSelectorResult.failure(err);
        }
        if (rc > 0) {
            let ek: SelectorParseErrorKind = .EmptySelector;
            if (builder.has_combinators()) {
                ek = .DanglingCombinator;
            }
            return ParseSelectorResult.failure(SelectorParseError.new(ek, input.location(), ""));
        }
        if (state.intersects_bits(SelectorParsingState.AFTER_PSEUDO)) {
            break;
        }
        const comb = try_parse_combinator(input);
        if (comb == null) {
            break;
        }
        if (!state.allows_combinators()) {
            return ParseSelectorResult.failure(SelectorParseError.new(.InvalidState, input.location(), ""));
        }
        builder.push_combinator(comb.?);
    }

    if (builder.has_overflow()) {
        return ParseSelectorResult.failure(
            SelectorParseError.new(.CapacityExceeded, input.location(), ""),
        );
    }
    return ParseSelectorResult.success(builder.build(parse_relative));
}

/// Parse a single CSS `Selector` from `src`.
///
/// Mirrors `Selector::parse`.
pub fn parse_selector(parser: DefaultParser, src: string): ParseSelectorResult {
    let input = CssInput.new(src);
    const res = parse_selector_from_input(parser, &input, SelectorParsingState.empty(), .No);
    if (!res.ok) return res;
    * = input.skip_whitespace();
    if (!input.is_exhausted()) {
        return ParseSelectorResult.failure(
            SelectorParseError.new(.UnexpectedIdent, input.location(), input.slice_from(input.pos)),
        );
    }
    return res;
}

/// Parse a comma-separated `SelectorList` with explicit parsing state, recovery mode,
/// and relative-selector mode.
///
/// Mirrors `SelectorList::parse_with_state`.
pub fn parse_selector_list_with_state(
    parser: DefaultParser,
    src: string,
    state: SelectorParsingState,
    recovery: ForgivingParsing,
    parse_relative: ParseRelative,
): ParseSelectorListResult {
    let list = SelectorList.empty();
    let input = CssInput.new(src);
    const forgiving = recovery == .Yes && parser.forgiving_selectors;

    while (true) {
        const seg_start = input.pos;
        const sel_res = parse_selector_from_input(parser, &input, state, parse_relative);
        * = input.skip_whitespace();
        const at_delim = input.is_exhausted() || (input.peek() != null && input.peek().? == ',');

        if (!sel_res.ok || !at_delim) {
            if (forgiving) {
                * = input.skip_until_comma();
                const raw = input.src[seg_start..input.pos];
                if (!list.push(Selector.new_invalid(raw))) {
                    return ParseSelectorListResult.failure(
                        SelectorParseError.new(.CapacityExceeded, input.location(), raw),
                    );
                }
            } else {
                if (!sel_res.ok) {
                    return ParseSelectorListResult.failure(sel_res.err);
                }
                return ParseSelectorListResult.failure(
                    SelectorParseError.new(.UnexpectedIdent, input.location(), input.slice_from(input.pos)),
                );
            }
        } else {
            if (!list.push(sel_res.selector)) {
                return ParseSelectorListResult.failure(
                    SelectorParseError.new(.CapacityExceeded, input.location(), ""),
                );
            }
        }

        if (input.peek() != null && input.peek().? == ',') {
            * = input.advance();
            continue;
        }
        break;
    }

    return ParseSelectorListResult.success(list);
}

/// Parse a comma-separated `SelectorList` in standard strict mode.
///
/// Mirrors `SelectorList::parse`.
pub fn parse_selector_list(
    parser: DefaultParser,
    src: string,
    parse_relative: ParseRelative,
): ParseSelectorListResult {
    return parse_selector_list_with_state(
        parser,
        src,
        SelectorParsingState.empty(),
        .No,
        parse_relative,
    );
}

/// Parse a comma-separated `SelectorList` while disallowing pseudo-elements.
///
/// Mirrors `SelectorList::parse_disallow_pseudo`.
pub fn parse_selector_list_disallow_pseudo(
    parser: DefaultParser,
    src: string,
    parse_relative: ParseRelative,
): ParseSelectorListResult {
    return parse_selector_list_with_state(
        parser,
        src,
        SelectorParsingState.from_bits(SelectorParsingState.DISALLOW_PSEUDOS),
        .No,
        parse_relative,
    );
}

/// Parse a comma-separated `SelectorList` using forgiving error recovery (`:is()` / `:where()`).
///
/// Mirrors `SelectorList::parse_forgiving`.
pub fn parse_selector_list_forgiving(
    parser: DefaultParser,
    src: string,
    parse_relative: ParseRelative,
): ParseSelectorListResult {
    return parse_selector_list_with_state(
        parser,
        src,
        SelectorParsingState.empty(),
        .Yes,
        parse_relative,
    );
}

/// Replace any `&` (`Component.ParentSelector`) in `selector` with `:is(<parent_css>)`
/// and recompute specificity and flags.
///
/// Mirrors `Selector::replace_parent_selector`.
@cfg(FEATURE_NESTING)
pub fn replace_parent_selector(
    selector: *const Selector,
    parent: *const SelectorList,
    parent_css_text: string,
): Selector {
    if (!selector.has_parent_selector()) {
        let copy = Selector.empty();
        copy.header = selector.header;
        let k: usize = 0;
        while (k < selector.count && k < MAX_SELECTOR_COMPONENTS) {
            copy.components[k] = selector.components[k];
            k += 1;
        }
        copy.count = selector.count;
        return copy;
    }
    const parent_sf = selector_list_specificity_and_flags(parent.slice(), true);
    const forbidden = SelectorFlags.forbidden_for_nesting();
    let spec = Specificity.from_u32(selector.specificity());
    let new_flags = selector.flags().difference(SelectorFlags.from_bits(SelectorFlags.HAS_PARENT));

    let out = Selector.empty();
    let i: usize = 0;
    while (i < selector.count && out.count < MAX_SELECTOR_COMPONENTS) {
        const comp = selector.components[i];
        if (comp.kind == .ParentSelector) {
            spec.add_assign(Specificity.from_u32(parent_sf.specificity));
            new_flags.insert(parent_sf.flags.difference(forbidden));
            out.components[out.count] = Component.is_pseudo(parent_css_text, parent_sf);
        } else {
            out.components[out.count] = comp;
        }
        out.count += 1;
        i += 1;
    }
    out.header = SpecificityAndFlags.new(spec.to_u32(), new_flags);
    return out;
}

/// Replace `&` parent selectors across every selector in `list`.
///
/// Mirrors `SelectorList::replace_parent_selector`.
@cfg(FEATURE_NESTING)
pub fn replace_parent_selector_list(
    list: *const SelectorList,
    parent: *const SelectorList,
    parent_css_text: string,
): SelectorList {
    let out = SelectorList.empty();
    let i: usize = 0;
    while (i < list.count) {
        const replaced = replace_parent_selector(&list.selectors[i], parent, parent_css_text);
        * = out.push(replaced);
        i += 1;
    }
    return out;
}

/// Serialize a `Selector` into `buf` and return the written byte count (0 on overflow).
pub fn serialize_selector(selector: *const Selector, buf: []u8): usize {
    let w = CssWriter.new(buf);
    if (!selector.serialize_css(&w)) return 0;
    return w.len();
}

/// Serialize a `SelectorList` into `buf` and return the written byte count (0 on overflow).
pub fn serialize_selector_list(list: *const SelectorList, buf: []u8): usize {
    let w = CssWriter.new(buf);
    if (!list.serialize_css(&w)) return 0;
    return w.len();
}
