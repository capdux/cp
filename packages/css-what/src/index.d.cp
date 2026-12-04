// Type definitions for CP

import { isSpace } from "cap:ascii";
import { CssWriter } from "./sink.cp";
import { CssInput } from "./selector_ast.cp";
export enum CssTokenKind {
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
    Comma
}

export enum AttrAction {
    Exists,
    Equals,
    Start,
    End,
    Any,
    Not,
    Element,
    Hyphen
}

export class CssSelectorToken {
    kind: CssTokenKind,
    name: string,
    value: string,
    action: AttrAction,
    ignore_case: bool,
}

export fn legacy_tok(kind: CssTokenKind, name: string, value: string, action: AttrAction, ignore_case: bool): CssSelectorToken;
export fn parseCssSelector(selector: string, out: []CssSelectorToken): i64;
export fn stringifyCssSelector(tokens: &[]CssSelectorToken, out: []u8): usize;
