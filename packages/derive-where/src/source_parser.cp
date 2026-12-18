// packages/derive-where/src/source_parser.cp — Pure-CP Rust struct/enum/union + #[derive_where(...)] source parser
// Enables end-to-end macro expansion directly from Rust item source text

import { CpVec } from "cap:collections";
import {
    FieldAttr,
    VariantAttr,
    trimAscii,
    startsWith,
    splitTopLevel,
    findTopLevelByte,
    parseItemAttribute,
    parseFieldAttribute,
    parseVariantAttribute,
} from "./attr.cp";
import {
    DeriveInput,
    ItemKind,
    FieldsModel,
    FieldsStyle,
} from "./data.cp";
import { ErrorBag, DeriveErrorKind } from "./error.cp";
import { DeriveOutput, deriveWhere } from "./codegen_ext.cp";

/// Returns true if `b` is an ASCII whitespace byte.
fn isWs(b: u8): bool {
    return b == 32 || b == 9 || b == 10 || b == 13;
}

/// Returns true if `b` is a valid Rust identifier start byte.
fn isIdentStart(b: u8): bool {
    return (b >= 65 && b <= 90) || (b >= 97 && b <= 122) || b == 95;
}

/// Returns true if `b` is a valid Rust identifier continuation byte.
fn isIdentCont(b: u8): bool {
    return isIdentStart(b) || (b >= 48 && b <= 57);
}

/// Lightweight cursor scanner over Rust item source code.
pub struct SourceScanner {
    pub src: string;
    pub pos: usize;

    pub static fn new(src: string): SourceScanner {
        return SourceScanner { src: src, pos: 0 };
    }

    pub fn isEof(): bool {
        return _.pos >= _.src.len;
    }

    pub fn peek(): u8 {
        if (_.pos >= _.src.len) {
            return 0;
        }
        return _.src[_.pos];
    }

    pub fn skipWsAndComments(*_) {
        while (_.pos < _.src.len) {
            const b = _.src[_.pos];
            if (isWs(b)) {
                _.pos += 1;
                continue;
            }
            // Line comment `// ...`
            if (b == 47 && _.pos + 1 < _.src.len && _.src[_.pos + 1] == 47) {
                _.pos += 2;
                while (_.pos < _.src.len && _.src[_.pos] != 10) {
                    _.pos += 1;
                }
                continue;
            }
            // Block comment `/* ... */`
            if (b == 47 && _.pos + 1 < _.src.len && _.src[_.pos + 1] == 42) {
                _.pos += 2;
                while (_.pos + 1 < _.src.len) {
                    if (_.src[_.pos] == 42 && _.src[_.pos + 1] == 47) {
                        _.pos += 2;
                        break;
                    }
                    _.pos += 1;
                }
                continue;
            }
            break;
        }
    }

    /// Reads an identifier token if present at the current cursor.
    pub fn readIdent(*_): string {
        _.skipWsAndComments();
        const start = _.pos;
        if (_.pos < _.src.len && isIdentStart(_.src[_.pos])) {
            _.pos += 1;
            while (_.pos < _.src.len && isIdentCont(_.src[_.pos])) {
                _.pos += 1;
            }
        }
        return _.src[start.._.pos];
    }

    /// Consumes a matching delimiter group `( ... )`, `[ ... ]`, `{ ... }`, or `< ... >`
    /// and returns the inner slice (excluding outer delimiters).
    pub fn readBalanced(*_, open_ch: u8, close_ch: u8): string? {
        _.skipWsAndComments();
        if (_.pos >= _.src.len || _.src[_.pos] != open_ch) {
            return null;
        }
        _.pos += 1;
        const inner_start = _.pos;
        let depth: usize = 1;
        while (_.pos < _.src.len && depth > 0) {
            const c = _.src[_.pos];
            if (c == open_ch) {
                depth += 1;
            } else if (c == close_ch) {
                depth -= 1;
                if (depth == 0) {
                    const inner_end = _.pos;
                    _.pos += 1;
                    return _.src[inner_start..inner_end];
                }
            }
            _.pos += 1;
        }
        return null;
    }

    /// Attempts to read a single `#[...]` attribute, returning the inner content between `[` and `]`.
    pub fn readAttribute(*_): string? {
        _.skipWsAndComments();
        if (_.pos + 1 >= _.src.len) {
            return null;
        }
        if (_.src[_.pos] != 35 || _.src[_.pos + 1] != 91) { // '#['
            return null;
        }
        _.pos += 1; // now at '['
        return _.readBalanced(91, 93);
    }

    /// Consumes an optional visibility modifier (`pub`, `pub(crate)`, `pub(super)`).
    pub fn skipVisibility(*_) {
        _.skipWsAndComments();
        const saved = _.pos;
        const id = _.readIdent();
        if (id == "pub") {
            _.skipWsAndComments();
            if (_.peek() == 40) { // '('
                * = _.readBalanced(40, 41);
            }
        } else {
            _.pos = saved;
        }
    }
}

/// Extracts the argument body from an attribute string if it matches `name(...)`.
fn extractAttrCall(attr_inner: string, name: string): string? {
    const t = trimAscii(attr_inner);
    if (!startsWith(t, name)) {
        return null;
    }
    const rest = trimAscii(t[name.len..t.len]);
    if (rest.len >= 2 && rest[0] == 40 && rest[rest.len - 1] == 41) {
        return trimAscii(rest[1..rest.len - 1]);
    }
    return null;
}

/// Parses a `<'a, T: Clone, const N: usize>` generic parameter list into `input`.
fn parseGenericsInto(generics_str: string, input: *DeriveInput) {
    let parts = splitTopLevel(generics_str, 44);
    defer parts.deinit();
    let i: usize = 0;
    while (i < parts.len) {
        if (tok := parts.get(i)) {
            if (tok.len == 0) {
                i += 1;
                continue;
            }
            if (tok[0] == 39) { // '\'' lifetime
                input.addLifetimeParam(tok);
            } else if (startsWith(tok, "const ")) {
                const rest = trimAscii(tok[6..tok.len]);
                if (colon := findTopLevelByte(rest, 58)) {
                    const cname = trimAscii(rest[0..colon]);
                    const cty = trimAscii(rest[colon + 1..rest.len]);
                    input.addConstParam(cname, cty);
                } else {
                    input.addConstParam(rest, "usize");
                }
            } else {
                // Type parameter `T` or `T: Bound` or `T = Default`
                let head = tok;
                if (eq := findTopLevelByte(head, 61)) {
                    head = trimAscii(head[0..eq]);
                }
                if (colon := findTopLevelByte(head, 58)) {
                    const tname = trimAscii(head[0..colon]);
                    input.addTypeParam(tname);
                } else {
                    input.addTypeParam(head);
                }
            }
        }
        i += 1;
    }
}

/// Parses a named struct/variant field block (`{ #[derive_where(...)] pub a: T, b: U }`).
fn parseNamedFields(body: string, fields: *FieldsModel, errors: *ErrorBag) {
    let sc = SourceScanner.new(body);
    while (!sc.isEof()) {
        sc.skipWsAndComments();
        if (sc.isEof()) {
            break;
        }
        let fattr = FieldAttr.empty();
        while (attr := sc.readAttribute()) {
            if (dw := extractAttrCall(attr, "derive_where")) {
                parseFieldAttribute(dw, *fattr, errors);
            }
        }
        sc.skipVisibility();
        const fname = sc.readIdent();
        if (fname.len == 0) {
            break;
        }
        sc.skipWsAndComments();
        if (sc.peek() == 58) { // ':'
            sc.pos += 1;
        }
        // Read type up to top-level ','
        const ty_start = sc.pos;
        let paren: usize = 0;
        let angle: usize = 0;
        let bracket: usize = 0;
        while (!sc.isEof()) {
            const c = sc.peek();
            if (c == 40) { paren += 1; }
            else if (c == 41 && paren > 0) { paren -= 1; }
            else if (c == 60) { angle += 1; }
            else if (c == 62 && angle > 0) { angle -= 1; }
            else if (c == 91) { bracket += 1; }
            else if (c == 93 && bracket > 0) { bracket -= 1; }
            else if (c == 44 && paren == 0 && angle == 0 && bracket == 0) {
                break;
            }
            sc.pos += 1;
        }
        const fty = trimAscii(sc.src[ty_start..sc.pos]);
        if (sc.peek() == 44) {
            sc.pos += 1;
        }
        fields.addNamed(fname, fty, fattr);
    }
}

/// Parses a tuple struct/variant field list (`(#[derive_where(...)] pub T, U)`).
fn parseUnnamedFields(body: string, fields: *FieldsModel, errors: *ErrorBag) {
    let sc = SourceScanner.new(body);
    while (!sc.isEof()) {
        sc.skipWsAndComments();
        if (sc.isEof()) {
            break;
        }
        let fattr = FieldAttr.empty();
        while (attr := sc.readAttribute()) {
            if (dw := extractAttrCall(attr, "derive_where")) {
                parseFieldAttribute(dw, *fattr, errors);
            }
        }
        sc.skipVisibility();
        const ty_start = sc.pos;
        let paren: usize = 0;
        let angle: usize = 0;
        let bracket: usize = 0;
        while (!sc.isEof()) {
            const c = sc.peek();
            if (c == 40) { paren += 1; }
            else if (c == 41 && paren > 0) { paren -= 1; }
            else if (c == 60) { angle += 1; }
            else if (c == 62 && angle > 0) { angle -= 1; }
            else if (c == 91) { bracket += 1; }
            else if (c == 93 && bracket > 0) { bracket -= 1; }
            else if (c == 44 && paren == 0 && angle == 0 && bracket == 0) {
                break;
            }
            sc.pos += 1;
        }
        const fty = trimAscii(sc.src[ty_start..sc.pos]);
        if (sc.peek() == 44) {
            sc.pos += 1;
        }
        if (fty.len > 0) {
            fields.addUnnamed(fty, fattr);
        }
    }
}

/// Parses enum variants inside `{ ... }`.
fn parseEnumVariants(body: string, input: *DeriveInput, errors: *ErrorBag) {
    let sc = SourceScanner.new(body);
    while (!sc.isEof()) {
        sc.skipWsAndComments();
        if (sc.isEof()) {
            break;
        }
        let vattr = VariantAttr.empty();
        while (attr := sc.readAttribute()) {
            if (dw := extractAttrCall(attr, "derive_where")) {
                parseVariantAttribute(dw, *vattr, errors);
            }
        }
        const vname = sc.readIdent();
        if (vname.len == 0) {
            break;
        }
        sc.skipWsAndComments();
        let fields = FieldsModel.unit();
        if (sc.peek() == 123) { // '{'
            fields = FieldsModel.named();
            if (inner := sc.readBalanced(123, 125)) {
                parseNamedFields(inner, *fields, errors);
            }
        } else if (sc.peek() == 40) { // '('
            fields = FieldsModel.unnamed();
            if (inner := sc.readBalanced(40, 41)) {
                parseUnnamedFields(inner, *fields, errors);
            }
        }
        sc.skipWsAndComments();
        let discr: string = "";
        if (sc.peek() == 61) { // '='
            sc.pos += 1;
            const dstart = sc.pos;
            while (!sc.isEof() && sc.peek() != 44) {
                sc.pos += 1;
            }
            discr = trimAscii(sc.src[dstart..sc.pos]);
        }
        sc.skipWsAndComments();
        if (sc.peek() == 44) {
            sc.pos += 1;
        }
        input.addVariant(vname, fields, vattr);
        if (discr.len > 0 && input.variants.len > 0) {
            const last = input.variants.len - 1;
            if (v := input.variants.getMut(last)) {
                v.discriminant = discr;
            }
        }
    }
}

/// Parses a complete Rust `struct`, `enum`, or `union` declaration annotated with `#[derive_where(...)]`.
pub fn parseDeriveInputFromSource(source: string, errors: *ErrorBag): DeriveInput {
    let sc = SourceScanner.new(source);
    let item_attrs = CpVec<string>.new();
    defer item_attrs.deinit();
    let repr_str: string = "";

    // 1. Collect outer attributes
    while (attr := sc.readAttribute()) {
        if (dw := extractAttrCall(attr, "derive_where")) {
            item_attrs.push(dw);
        } else if (rp := extractAttrCall(attr, "repr")) {
            repr_str = rp;
        }
    }

    // 2. Skip visibility and read item keyword
    sc.skipVisibility();
    const kw = sc.readIdent();
    const item_name = sc.readIdent();

    let input = DeriveInput.newStruct(item_name, FieldsStyle.Unit);
    if (kw == "enum") {
        input.kind = ItemKind.Enum;
    } else if (kw == "union") {
        input.kind = ItemKind.Union;
        input.fields.style = FieldsStyle.Named;
    } else if (kw != "struct") {
        errors.pushKind(DeriveErrorKind.ParseError, kw);
    }
    input.repr = repr_str;

    // 3. Parse item-level #[derive_where(...)] attributes
    let ai: usize = 0;
    while (ai < item_attrs.len) {
        if (a := item_attrs.get(ai)) {
            parseItemAttribute(a, *input.item_attr, errors);
        }
        ai += 1;
    }

    // 4. Optional generics `<...>`
    sc.skipWsAndComments();
    if (sc.peek() == 60) { // '<'
        if (gstr := sc.readBalanced(60, 62)) {
            parseGenericsInto(gstr, *input);
        }
    }

    // 5. Optional tuple fields for tuple struct `struct Foo<T>(...) where ...;`
    sc.skipWsAndComments();
    if (input.kind == ItemKind.Struct && sc.peek() == 40) {
        input.fields.style = FieldsStyle.Unnamed;
        if (tbody := sc.readBalanced(40, 41)) {
            parseUnnamedFields(tbody, *input.fields, errors);
        }
    }

    // 6. Optional `where ...` clause before `{` or `;`
    sc.skipWsAndComments();
    const saved_where = sc.pos;
    const maybe_where = sc.readIdent();
    if (maybe_where == "where") {
        const wstart = sc.pos;
        while (!sc.isEof() && sc.peek() != 123 && sc.peek() != 59) {
            sc.pos += 1;
        }
        const wraw = trimAscii(sc.src[wstart..sc.pos]);
        let preds = splitTopLevel(wraw, 44);
        defer preds.deinit();
        let pi: usize = 0;
        while (pi < preds.len) {
            if (p := preds.get(pi)) {
                input.addWherePredicate(p);
            }
            pi += 1;
        }
    } else {
        sc.pos = saved_where;
    }

    // 7. Body `{ ... }` or `;`
    sc.skipWsAndComments();
    if (sc.peek() == 123) {
        if (body := sc.readBalanced(123, 125)) {
            if (input.kind == ItemKind.Enum) {
                parseEnumVariants(body, *input, errors);
            } else {
                input.fields.style = FieldsStyle.Named;
                parseNamedFields(body, *input.fields, errors);
            }
        }
    }

    return input;
}

/// End-to-end macro expansion directly from a Rust source string with `#[derive_where(...)]`.
pub fn expandDeriveWhereSource(source: string): DeriveOutput {
    let parse_errors = ErrorBag.new();
    defer parse_errors.deinit();
    let input = parseDeriveInputFromSource(source, *parse_errors);
    defer input.deinit();

    if (!parse_errors.isEmpty()) {
        let out = DeriveOutput.new();
        let i: usize = 0;
        while (i < parse_errors.errors.len) {
            if (e := parse_errors.errors.get(i)) {
                out.errors.push(e);
            }
            i += 1;
        }
        return out;
    }
    return deriveWhere(*input);
}
