// Source: crates.io/selectors (https://github.com/servo/stylo)
// Attribute selector types, namespace constraints, case sensitivity, and matching operations.

import { CssWriter, ToCss } from "./sink.cp";

/// Feature flag mirroring `selectors`'s `to_shmem` optional feature.
const FEATURE_TO_SHMEM: bool = true;

/// The definition of whitespace per CSS Selectors Level 3 § 4:
/// U+0020 SPACE, U+0009 TAB, U+000A LF, U+000D CR, U+000C FF.
pub const SELECTOR_WHITESPACE: [5]u8 = [' ', '\t', '\n', '\r', 0x0C];

/// Returns true if byte `b` is CSS selector whitespace.
pub fn is_selector_whitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C;
}

/// Convert an ASCII uppercase byte to lowercase.
pub fn ascii_to_lower(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

/// Compare two byte slices for exact equality.
pub fn bytes_eq(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// Compare two byte slices for ASCII case-insensitive equality.
pub fn bytes_eq_ignore_ascii_case(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (ascii_to_lower(a[i]) != ascii_to_lower(b[i])) return false;
        i += 1;
    }
    return true;
}

/// Compare two strings for exact equality.
pub fn str_eq(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

/// Compare two strings for ASCII case-insensitive equality.
pub fn str_eq_ignore_ascii_case(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (ascii_to_lower(a[i]) != ascii_to_lower(b[i])) return false;
        i += 1;
    }
    return true;
}

/// Namespace constraint on an attribute or type selector.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum NamespaceConstraintKind {
    /// Matches any namespace (`*|attr`).
    Any,
    /// Matches a specific namespace URL (empty string means no namespace).
    Specific,
}

/// Namespace constraint carrying an optional specific namespace URL.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NamespaceConstraint {
    /// Whether this constraint is `Any` or `Specific`.
    kind: NamespaceConstraintKind,
    /// Namespace URL when `kind == .Specific` (empty string for no namespace).
    url: string,

    /// Construct a wildcard (`*|`) namespace constraint.
    pub static fn any(): NamespaceConstraint {
        return NamespaceConstraint{ kind: .Any, url: "" };
    }

    /// Construct a specific namespace constraint.
    pub static fn specific(url: string): NamespaceConstraint {
        return NamespaceConstraint{ kind: .Specific, url: url };
    }

    /// Construct a constraint for the empty (no) namespace.
    pub static fn no_namespace(): NamespaceConstraint {
        return NamespaceConstraint{ kind: .Specific, url: "" };
    }

    /// Return true if this constraint matches any namespace.
    pub fn is_any(): bool {
        return _.kind == .Any;
    }

    /// Return true if this constraint matches a specific namespace.
    pub fn is_specific(): bool {
        return _.kind == .Specific;
    }

    /// Return whether `candidate_ns` satisfies this namespace constraint.
    pub fn matches(candidate_ns: string): bool {
        if (_.kind == .Any) return true;
        return str_eq(_.url, candidate_ns);
    }
}

/// Namespace constraint with both prefix and URL, used in parsed attribute selectors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NamespacePrefixConstraint {
    /// Whether this constraint is `Any` or `Specific`.
    kind: NamespaceConstraintKind,
    /// Declared namespace prefix (e.g., `"svg"` or `""`).
    prefix: string,
    /// Resolved namespace URL (empty string for no namespace).
    url: string,

    /// Construct a wildcard (`*|`) constraint.
    pub static fn any(): NamespacePrefixConstraint {
        return NamespacePrefixConstraint{ kind: .Any, prefix: "", url: "" };
    }

    /// Construct a specific `(prefix, url)` constraint.
    pub static fn specific(prefix: string, url: string): NamespacePrefixConstraint {
        return NamespacePrefixConstraint{ kind: .Specific, prefix: prefix, url: url };
    }

    /// Drop the prefix and project to a `NamespaceConstraint`.
    pub fn to_url_constraint(): NamespaceConstraint {
        if (_.kind == .Any) {
            return NamespaceConstraint.any();
        }
        return NamespaceConstraint.specific(_.url);
    }
}

/// Attribute selector matching operators per CSS Selectors Level 4.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AttrSelectorOperator {
    /// `[attr=val]` — exact equality.
    Equal,
    /// `[attr~=val]` — whitespace-separated word inclusion.
    Includes,
    /// `[attr|=val]` — exact match or prefix followed by `'-'`.
    DashMatch,
    /// `[attr^=val]` — prefix match.
    Prefix,
    /// `[attr*=val]` — substring match.
    Substring,
    /// `[attr$=val]` — suffix match.
    Suffix,

    /// Return the CSS operator token string (`"="`, `"~="`, `"|="`, `"^="`, `"*="`, `"$="`).
    pub fn as_str(): string {
        if (_ == .Equal) return "=";
        if (_ == .Includes) return "~=";
        if (_ == .DashMatch) return "|=";
        if (_ == .Prefix) return "^=";
        if (_ == .Substring) return "*=";
        return "$=";
    }

    /// Evaluate this attribute operator against `element_attr_value` and
    /// `attr_selector_value` using the given `case_sensitivity`.
    pub fn eval_str(element_attr_value: string,
        attr_selector_value: string,
        case_sensitivity: CaseSensitivity,
    ): bool {
        if (_ == .Equal) {
            return case_sensitivity.eq_str(element_attr_value, attr_selector_value);
        }
        if (_ == .Prefix) {
            if (attr_selector_value.len == 0 || element_attr_value.len < attr_selector_value.len) {
                return false;
            }
            return case_sensitivity.eq_str(
                element_attr_value[0..attr_selector_value.len],
                attr_selector_value,
            );
        }
        if (_ == .Suffix) {
            if (attr_selector_value.len == 0 || element_attr_value.len < attr_selector_value.len) {
                return false;
            }
            const start = element_attr_value.len - attr_selector_value.len;
            return case_sensitivity.eq_str(
                element_attr_value[start..element_attr_value.len],
                attr_selector_value,
            );
        }
        if (_ == .Substring) {
            if (attr_selector_value.len == 0) {
                return false;
            }
            return case_sensitivity.contains(element_attr_value, attr_selector_value);
        }
        if (_ == .Includes) {
            if (attr_selector_value.len == 0) {
                return false;
            }
            let pos: usize = 0;
            const n = element_attr_value.len;
            while (pos < n) {
                while (pos < n && is_selector_whitespace(element_attr_value[pos])) {
                    pos += 1;
                }
                if (pos >= n) break;
                const word_start = pos;
                while (pos < n && !is_selector_whitespace(element_attr_value[pos])) {
                    pos += 1;
                }
                if (case_sensitivity.eq_str(element_attr_value[word_start..pos], attr_selector_value)) {
                    return true;
                }
            }
            return false;
        }
        // DashMatch: exact match or prefix followed immediately by '-'.
        if (case_sensitivity.eq_str(element_attr_value, attr_selector_value)) {
            return true;
        }
        if (element_attr_value.len > attr_selector_value.len && element_attr_value[attr_selector_value.len] == '-') {
            return case_sensitivity.eq_str(
                element_attr_value[0..attr_selector_value.len],
                attr_selector_value,
            );
        }
        return false;
    }
}

impl ToCss for AttrSelectorOperator {
    fn to_css(dest: *CssWriter): bool {
        return dest.write_str(_.as_str());
    }
}

/// Case-sensitivity mode as parsed from an attribute selector.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ParsedCaseSensitivity {
    /// `'s'` flag was explicitly specified.
    ExplicitCaseSensitive,
    /// `'i'` flag was explicitly specified.
    AsciiCaseInsensitive,
    /// No flags were specified and HTML says this is a case-sensitive attribute.
    CaseSensitive,
    /// No flags were specified and HTML says this is a case-insensitive attribute
    /// when matching an HTML element in an HTML document.
    AsciiCaseInsensitiveIfInHtmlElementInHtmlDocument,

    /// Resolve this parsed case-sensitivity into a concrete `CaseSensitivity`
    /// given whether the target element is an HTML element in an HTML document.
    pub fn to_unconditional(is_html_element_in_html_document: bool): CaseSensitivity {
        if (_ == .AsciiCaseInsensitive) {
            return .AsciiCaseInsensitive;
        }
        if (_ == .AsciiCaseInsensitiveIfInHtmlElementInHtmlDocument && is_html_element_in_html_document) {
            return .AsciiCaseInsensitive;
        }
        return .CaseSensitive;
    }
}

/// Concrete case-sensitivity mode used during attribute and identifier matching.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CaseSensitivity {
    /// Exact byte-for-byte comparison.
    CaseSensitive,
    /// ASCII case-insensitive comparison.
    AsciiCaseInsensitive,

    /// Compare two byte slices according to this case sensitivity.
    pub fn eq(a: []const u8, b: []const u8): bool {
        if (_ == .CaseSensitive) {
            return bytes_eq(a, b);
        }
        return bytes_eq_ignore_ascii_case(a, b);
    }

    /// Compare two strings according to this case sensitivity.
    pub fn eq_str(a: string, b: string): bool {
        if (_ == .CaseSensitive) {
            return str_eq(a, b);
        }
        return str_eq_ignore_ascii_case(a, b);
    }

    /// Return whether `haystack` contains `needle` under this case sensitivity.
    pub fn contains(haystack: string, needle: string): bool {
        if (needle.len == 0) {
            return true;
        }
        if (needle.len > haystack.len) {
            return false;
        }
        const limit = haystack.len - needle.len;
        if (_ == .CaseSensitive) {
            let i: usize = 0;
            while (i <= limit) {
                if (str_eq(haystack[i..(i + needle.len)], needle)) {
                    return true;
                }
                i += 1;
            }
            return false;
        }
        const first_lower = ascii_to_lower(needle[0]);
        let i: usize = 0;
        while (i <= limit) {
            if (ascii_to_lower(haystack[i]) == first_lower) {
                if (str_eq_ignore_ascii_case(haystack[i..(i + needle.len)], needle)) {
                    return true;
                }
            }
            i += 1;
        }
        return false;
    }
}

/// Discriminant for attribute selector operations.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AttrOperationKind {
    /// `[attr]` — attribute existence check.
    Exists,
    /// `[attr op val]` — attribute value comparison.
    WithValue,
}

/// Parsed attribute selector operation (retaining `ParsedCaseSensitivity`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ParsedAttrSelectorOperation {
    /// Whether this is an `Exists` or `WithValue` check.
    kind: AttrOperationKind,
    /// Operator when `kind == .WithValue`.
    operator: AttrSelectorOperator,
    /// Parsed case-sensitivity flag.
    case_sensitivity: ParsedCaseSensitivity,
    /// Expected attribute value when `kind == .WithValue`.
    value: string,

    /// Construct an attribute-existence operation (`[attr]`).
    pub static fn exists(): ParsedAttrSelectorOperation {
        return ParsedAttrSelectorOperation{
            kind: .Exists,
            operator: .Equal,
            case_sensitivity: .CaseSensitive,
            value: "",
        };
    }

    /// Construct a value-matching operation (`[attr op val]`).
    pub static fn with_value(
        operator: AttrSelectorOperator,
        case_sensitivity: ParsedCaseSensitivity,
        value: string,
    ): ParsedAttrSelectorOperation {
        return ParsedAttrSelectorOperation{
            kind: .WithValue,
            operator: operator,
            case_sensitivity: case_sensitivity,
            value: value,
        };
    }

    /// Resolve into a concrete `AttrSelectorOperation` for matching.
    pub fn to_operation(is_html_element_in_html_document: bool): AttrSelectorOperation {
        if (_.kind == .Exists) {
            return AttrSelectorOperation.exists();
        }
        return AttrSelectorOperation.with_value(
            _.operator,
            _.case_sensitivity.to_unconditional(is_html_element_in_html_document),
            _.value,
        );
    }
}

/// Concrete attribute selector operation ready for matching against an element.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AttrSelectorOperation {
    /// Whether this is an `Exists` or `WithValue` check.
    kind: AttrOperationKind,
    /// Operator when `kind == .WithValue`.
    operator: AttrSelectorOperator,
    /// Resolved case-sensitivity mode.
    case_sensitivity: CaseSensitivity,
    /// Expected attribute value when `kind == .WithValue`.
    value: string,

    /// Construct an attribute-existence operation.
    pub static fn exists(): AttrSelectorOperation {
        return AttrSelectorOperation{
            kind: .Exists,
            operator: .Equal,
            case_sensitivity: .CaseSensitive,
            value: "",
        };
    }

    /// Construct a value-matching operation.
    pub static fn with_value(
        operator: AttrSelectorOperator,
        case_sensitivity: CaseSensitivity,
        value: string,
    ): AttrSelectorOperation {
        return AttrSelectorOperation{
            kind: .WithValue,
            operator: operator,
            case_sensitivity: case_sensitivity,
            value: value,
        };
    }

    /// Evaluate this operation against an element's attribute value string.
    pub fn eval_str(element_attr_value: string): bool {
        if (_.kind == .Exists) {
            return true;
        }
        return _.operator.eval_str(element_attr_value, _.value, _.case_sensitivity);
    }
}

/// An attribute selector with an optional namespace constraint, local name
/// (both original case and ASCII-lowercased), and parsed operation.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AttrSelectorWithOptionalNamespace {
    /// Optional namespace constraint (`null` means no namespace prefix was specified).
    namespace: NamespacePrefixConstraint?,
    /// Original-case attribute local name.
    local_name: string,
    /// ASCII-lowercased attribute local name (used for HTML documents).
    local_name_lower: string,
    /// Parsed attribute matching operation.
    operation: ParsedAttrSelectorOperation,

    /// Construct a new `AttrSelectorWithOptionalNamespace`.
    pub static fn new(
        namespace: NamespacePrefixConstraint?,
        local_name: string,
        local_name_lower: string,
        operation: ParsedAttrSelectorOperation,
    ): AttrSelectorWithOptionalNamespace {
        return AttrSelectorWithOptionalNamespace{
            namespace: namespace,
            local_name: local_name,
            local_name_lower: local_name_lower,
            operation: operation,
        };
    }

    /// Project the optional `(prefix, url)` namespace constraint to a URL-only constraint.
    pub fn namespace_constraint(): NamespaceConstraint? {
        if (_.namespace == null) {
            return null;
        }
        const ns = _.namespace.?;
        return ns.to_url_constraint();
    }

    /// Return whether this selector will never match (e.g., empty prefix/suffix/substring).
    pub fn never_matches(): bool {
        if (_.operation.kind == .Exists) {
            return false;
        }
        const op = _.operation.operator;
        if (_.operation.value.len == 0) {
            return op == .Prefix || op == .Suffix || op == .Substring || op == .Includes;
        }
        if (op == .Includes) {
            let i: usize = 0;
            while (i < _.operation.value.len) {
                if (is_selector_whitespace(_.operation.value[i])) {
                    return true;
                }
                i += 1;
            }
        }
        return false;
    }

    /// Serialize this attribute selector in CSS syntax.
    pub fn serialize_css(dest: *CssWriter): bool {
        if (!dest.write_byte('[')) return false;
        if (_.namespace != null) {
            const ns = _.namespace.?;
            if (ns.kind == .Any) {
                if (!dest.write_str("*|")) return false;
            } else {
                if (ns.prefix.len > 0) {
                    if (!dest.write_ident(ns.prefix)) return false;
                }
                if (!dest.write_byte('|')) return false;
            }
        }
        if (!dest.write_ident(_.local_name)) return false;
        if (_.operation.kind == .WithValue) {
            if (!dest.write_str(_.operation.operator.as_str())) return false;
            if (!dest.write_css_string(_.operation.value)) return false;
            if (_.operation.case_sensitivity == .AsciiCaseInsensitive) {
                if (!dest.write_str(" i")) return false;
            } else if (_.operation.case_sensitivity == .ExplicitCaseSensitive) {
                if (!dest.write_str(" s")) return false;
            }
        }
        return dest.write_byte(']');
    }
}

@cfg(FEATURE_TO_SHMEM)
impl ToCss for AttrSelectorWithOptionalNamespace {
    fn to_css(dest: *CssWriter): bool {
        return _.serialize_css(dest);
    }
}
