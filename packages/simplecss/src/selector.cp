// Copyright 2019 the SimpleCSS Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Pure CP 1:1 port of crates.io/simplecss@0.2.2 (src/selector.rs)

const std = @import("std");
import { CssError, Stream, trimCssStr } from "./stream.cp";

/// An attribute selector operator.
pub const AttributeOperator = union(enum) {
    Exists: void,
    Matches: []const u8,
    Contains: []const u8,
    StartsWith: []const u8,

    /// Checks that `value` is matching the operator.
    pub fn matches(value: []const u8): bool {
        return switch (_.*) {
            .Exists => true,
            .Matches => |v| std.mem.eql(u8, value, v),
            .Contains => |v| {
                let it = std.mem.splitScalar(u8, value, ' ');
                while (part := it.next()) {
                    if (std.mem.eql(u8, part, v)) return true;
                }
                return false;
            },
            .StartsWith => |v| {
                if (std.mem.eql(u8, value, v)) return true;
                if (std.mem.startsWith(u8, value, v)) {
                    return value.len > v.len && value[v.len] == '-';
                }
                return false;
            },
        };
    }

    pub fn eql(other: AttributeOperator): bool {
        if (std.meta.activeTag(_.*) != std.meta.activeTag(other)) return false;
        return switch (_.*) {
            .Exists => true,
            .Matches => |a| std.mem.eql(u8, a, other.Matches),
            .Contains => |a| std.mem.eql(u8, a, other.Contains),
            .StartsWith => |a| std.mem.eql(u8, a, other.StartsWith),
        };
    }
};

/// A pseudo-class.
pub const PseudoClass = union(enum) {
    FirstChild: void,
    Link: void,
    Visited: void,
    Hover: void,
    Active: void,
    Focus: void,
    Lang: []const u8,

    pub fn eql(other: PseudoClass): bool {
        if (std.meta.activeTag(_.*) != std.meta.activeTag(other)) return false;
        return switch (_.*) {
            .Lang => |a| std.mem.eql(u8, a, other.Lang),
            else => true,
        };
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.*) {
            .FirstChild => try out.appendSlice(allocator, "first-child"),
            .Link => try out.appendSlice(allocator, "link"),
            .Visited => try out.appendSlice(allocator, "visited"),
            .Hover => try out.appendSlice(allocator, "hover"),
            .Active => try out.appendSlice(allocator, "active"),
            .Focus => try out.appendSlice(allocator, "focus"),
            .Lang => |lang| {
                try out.appendSlice(allocator, "lang(");
                try out.appendSlice(allocator, lang);
                try out.append(allocator, ')');
            },
        }
    }
};

pub struct AttributeSelectorData {
    pub name: []const u8,
    pub op: AttributeOperator,

    pub fn eql(other: AttributeSelectorData): bool {
        return std.mem.eql(u8, _.name, other.name) && _.op.eql(other.op);
    }
}

pub const SimpleSelectorType = union(enum) {
    Type: []const u8,
    Universal: void,
};

pub const SubSelector = union(enum) {
    Attribute: AttributeSelectorData,
    PseudoClass: PseudoClass,
};

pub struct SimpleSelector {
    pub kind: SimpleSelectorType,
    pub subselectors: std.ArrayList(SubSelector),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.subselectors.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !SimpleSelector {
        let copy: std.ArrayList(SubSelector) = .empty;
        try copy.appendSlice(allocator, _.subselectors.items);
        return SimpleSelector { kind: _.kind, subselectors: copy };
    }
}

pub enum Combinator {
    None,
    Descendant,
    Child,
    AdjacentSibling,
}

pub struct Component {
    pub combinator: Combinator,
    pub selector: SimpleSelector,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.selector.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !Component {
        return Component { combinator: _.combinator, selector: try _.selector.clone(allocator) };
    }
}

/// A parsed CSS selector.
pub struct Selector {
    pub components: std.ArrayList(Component),

    /// Parses a selector from a string. Parsing stops at EOF, `,` or `{`.
    pub static fn parse(allocator: std.mem.Allocator, text: []const u8): Selector? {
        return parseSelectorWithOffset(allocator, text).selector;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (i of 0.._.components.items.len) _.components.items[i].deinit(allocator);
        _.components.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !Selector {
        let comps: std.ArrayList(Component) = .empty;
        errdefer freeComponents(allocator, &comps);
        for (i of 0.._.components.items.len) {
            try comps.append(allocator, try _.components.items[i].clone(allocator));
        }
        return Selector { components: comps };
    }

    /// Compute the selector's specificity `[id, class/attr/pseudo, type]`.
    pub fn specificity(): [3]u8 {
        let spec: [3]u8 = [0, 0, 0];
        for (i of 0.._.components.items.len) {
            const selector = _.components.items[i].selector;
            switch (selector.kind) {
                .Type => { spec[2] = spec[2] +| 1; },
                .Universal => {},
            }
            for (j of 0..selector.subselectors.items.len) {
                switch (selector.subselectors.items[j]) {
                    .Attribute => |attr| {
                        if (std.mem.eql(u8, attr.name, "id")) {
                            spec[0] = spec[0] +| 1;
                        } else {
                            spec[1] = spec[1] +| 1;
                        }
                    },
                    .PseudoClass => { spec[1] = spec[1] +| 1; },
                }
            }
        }
        return spec;
    }

    /// Checks that the provided element matches the current selector.
    pub fn matches(element: anytype): bool {
        std.debug.assert(_.components.items.len > 0);
        std.debug.assert(_.components.items[0].combinator == Combinator.None);
        return _.matchesImpl(_.components.items.len - 1, element);
    }

    fn matchesImpl(idx: usize, element: anytype): bool {
        const component = _.components.items[idx];
        if (!matchSimpleSelector(component.selector, element)) return false;

        return switch (component.combinator) {
            .Descendant => {
                let parent = element.parentElement();
                while (e := parent) {
                    if (_.matchesImpl(idx - 1, e)) return true;
                    parent = e.parentElement();
                }
                return false;
            },
            .Child => {
                if (parent := element.parentElement()) {
                    if (_.matchesImpl(idx - 1, parent)) return true;
                }
                return false;
            },
            .AdjacentSibling => {
                if (prev := element.prevSiblingElement()) {
                    if (_.matchesImpl(idx - 1, prev)) return true;
                }
                return false;
            },
            .None => true,
        };
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        for (i of 0.._.components.items.len) {
            const component = _.components.items[i];
            switch (component.combinator) {
                .Descendant => try out.appendSlice(allocator, " "),
                .Child => try out.appendSlice(allocator, " > "),
                .AdjacentSibling => try out.appendSlice(allocator, " + "),
                .None => {},
            }
            switch (component.selector.kind) {
                .Universal => try out.append(allocator, '*'),
                .Type => |ident| try out.appendSlice(allocator, ident),
            }
            for (j of 0..component.selector.subselectors.items.len) {
                switch (component.selector.subselectors.items[j]) {
                    .Attribute => |attr| {
                        try out.append(allocator, '[');
                        try out.appendSlice(allocator, attr.name);
                        switch (attr.op) {
                            .Exists => {},
                            .Matches => |v| {
                                try out.appendSlice(allocator, "='");
                                try out.appendSlice(allocator, v);
                                try out.append(allocator, '\'');
                            },
                            .Contains => |v| {
                                try out.appendSlice(allocator, "~='");
                                try out.appendSlice(allocator, v);
                                try out.append(allocator, '\'');
                            },
                            .StartsWith => |v| {
                                try out.appendSlice(allocator, "|='");
                                try out.appendSlice(allocator, v);
                                try out.append(allocator, '\'');
                            },
                        }
                        try out.append(allocator, ']');
                    },
                    .PseudoClass => |pclass| {
                        try out.append(allocator, ':');
                        try pclass.writeTo(allocator, out);
                    },
                }
            }
        }
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);
        try _.writeTo(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }
}

fn matchSimpleSelector(selector: SimpleSelector, element: anytype): bool {
    switch (selector.kind) {
        .Type => |ident| {
            if (!element.hasLocalName(ident)) return false;
        },
        .Universal => {},
    }
    for (i of 0..selector.subselectors.items.len) {
        switch (selector.subselectors.items[i]) {
            .Attribute => |attr| {
                if (!element.attributeMatches(attr.name, attr.op)) return false;
            },
            .PseudoClass => |pclass| {
                if (!element.pseudoClassMatches(pclass)) return false;
            },
        }
    }
    return true;
}

pub struct ParseSelectorResult {
    pub selector: Selector?,
    pub offset: usize,
}

fn freeComponents(allocator: std.mem.Allocator, components: *std.ArrayList(Component)) {
    for (i of 0..components.items.len) components.items[i].deinit(allocator);
    components.deinit(allocator);
}

fn addSubSelector(
    allocator: std.mem.Allocator,
    components: *std.ArrayList(Component),
    combinator: *Combinator,
    sub: SubSelector,
): !void {
    if (combinator.* == Combinator.None && components.items.len > 0) {
        try components.items[components.items.len - 1].selector.subselectors.append(allocator, sub);
    } else {
        let subs: std.ArrayList(SubSelector) = .empty;
        errdefer subs.deinit(allocator);
        try subs.append(allocator, sub);
        try components.append(allocator, Component {
            selector: SimpleSelector { kind: SimpleSelectorType { .Universal = {} }, subselectors: subs },
            combinator: combinator.*,
        });
        combinator.* = Combinator.None;
    }
}

pub fn parseSelectorWithOffset(allocator: std.mem.Allocator, text: []const u8): ParseSelectorResult {
    let components: std.ArrayList(Component) = .empty;
    let combinator: Combinator = Combinator.None;
    let tokenizer = SelectorTokenizer.from(text);

    while (item := tokenizer.next()) {
        const token = switch (item) {
            .ok => |t| t,
            .err => {
                freeComponents(allocator, &components);
                return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
            },
        };

        switch (token) {
            .UniversalSelector => {
                components.append(allocator, Component {
                    selector: SimpleSelector { kind: SimpleSelectorType { .Universal = {} }, subselectors: .empty },
                    combinator: combinator,
                }) catch {
                    freeComponents(allocator, &components);
                    return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
                };
                combinator = Combinator.None;
            },
            .TypeSelector => |ident| {
                components.append(allocator, Component {
                    selector: SimpleSelector { kind: SimpleSelectorType { .Type = ident }, subselectors: .empty },
                    combinator: combinator,
                }) catch {
                    freeComponents(allocator, &components);
                    return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
                };
                combinator = Combinator.None;
            },
            .ClassSelector => |ident| {
                const sub = SubSelector {
                    .Attribute = AttributeSelectorData { name: "class", op: AttributeOperator { .Contains = ident } },
                };
                addSubSelector(allocator, &components, &combinator, sub) catch {
                    freeComponents(allocator, &components);
                    return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
                };
            },
            .IdSelector => |id| {
                const sub = SubSelector {
                    .Attribute = AttributeSelectorData { name: "id", op: AttributeOperator { .Matches = id } },
                };
                addSubSelector(allocator, &components, &combinator, sub) catch {
                    freeComponents(allocator, &components);
                    return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
                };
            },
            .AttributeSelector => |attr| {
                addSubSelector(allocator, &components, &combinator, SubSelector { .Attribute = attr }) catch {
                    freeComponents(allocator, &components);
                    return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
                };
            },
            .PseudoClass => |ident| {
                let pclass: PseudoClass = undefined;
                if (std.mem.eql(u8, ident, "first-child")) {
                    pclass = PseudoClass { .FirstChild = {} };
                } else if (std.mem.eql(u8, ident, "link")) {
                    pclass = PseudoClass { .Link = {} };
                } else if (std.mem.eql(u8, ident, "visited")) {
                    pclass = PseudoClass { .Visited = {} };
                } else if (std.mem.eql(u8, ident, "hover")) {
                    pclass = PseudoClass { .Hover = {} };
                } else if (std.mem.eql(u8, ident, "active")) {
                    pclass = PseudoClass { .Active = {} };
                } else if (std.mem.eql(u8, ident, "focus")) {
                    pclass = PseudoClass { .Focus = {} };
                } else {
                    freeComponents(allocator, &components);
                    return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
                }
                addSubSelector(allocator, &components, &combinator, SubSelector { .PseudoClass = pclass }) catch {
                    freeComponents(allocator, &components);
                    return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
                };
            },
            .LangPseudoClass => |lang| {
                const sub = SubSelector { .PseudoClass = PseudoClass { .Lang = lang } };
                addSubSelector(allocator, &components, &combinator, sub) catch {
                    freeComponents(allocator, &components);
                    return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
                };
            },
            .DescendantCombinator => { combinator = Combinator.Descendant; },
            .ChildCombinator => { combinator = Combinator.Child; },
            .AdjacentCombinator => { combinator = Combinator.AdjacentSibling; },
        }
    }

    if (components.items.len == 0 || components.items[0].combinator != Combinator.None) {
        freeComponents(allocator, &components);
        return ParseSelectorResult { selector: null, offset: tokenizer.stream.getPos() };
    }
    return ParseSelectorResult { selector: Selector { components: components }, offset: tokenizer.stream.getPos() };
}

/// A selector token.
pub const SelectorToken = union(enum) {
    UniversalSelector: void,
    TypeSelector: []const u8,
    ClassSelector: []const u8,
    IdSelector: []const u8,
    AttributeSelector: AttributeSelectorData,
    PseudoClass: []const u8,
    LangPseudoClass: []const u8,
    DescendantCombinator: void,
    ChildCombinator: void,
    AdjacentCombinator: void,

    pub fn eql(other: SelectorToken): bool {
        if (std.meta.activeTag(_.*) != std.meta.activeTag(other)) return false;
        return switch (_.*) {
            .TypeSelector => |a| std.mem.eql(u8, a, other.TypeSelector),
            .ClassSelector => |a| std.mem.eql(u8, a, other.ClassSelector),
            .IdSelector => |a| std.mem.eql(u8, a, other.IdSelector),
            .AttributeSelector => |a| a.eql(other.AttributeSelector),
            .PseudoClass => |a| std.mem.eql(u8, a, other.PseudoClass),
            .LangPseudoClass => |a| std.mem.eql(u8, a, other.LangPseudoClass),
            else => true,
        };
    }
};

pub const SelectorTokenResult = union(enum) {
    ok: SelectorToken,
    err: CssError,
};

/// A zero-allocation selector tokenizer.
pub struct SelectorTokenizer {
    pub stream: Stream,
    pub after_combinator: bool,
    pub finished: bool,

    pub static fn from(text: []const u8): SelectorTokenizer {
        return SelectorTokenizer { stream: Stream.from(text), after_combinator: true, finished: false };
    }

    fn fail(*_, e: CssError): SelectorTokenResult {
        _.finished = true;
        return SelectorTokenResult { .err = e };
    }

    pub fn next(*_): SelectorTokenResult? {
        while (true) {
            if (_.finished || _.stream.atEnd()) {
                if (_.after_combinator) {
                    _.after_combinator = false;
                    return SelectorTokenResult { .err = CssError { .SelectorMissing = {} } };
                }
                return null;
            }

            switch (_.stream.currByteUnchecked()) {
                '*' => {
                    if (!_.after_combinator) return _.fail(CssError { .UnexpectedSelector = {} });
                    _.after_combinator = false;
                    _.stream.advance(1);
                    return SelectorTokenResult { .ok = SelectorToken { .UniversalSelector = {} } };
                },
                '#' => {
                    _.after_combinator = false;
                    _.stream.advance(1);
                    return switch (_.stream.consumeIdent()) {
                        .ok => |ident| SelectorTokenResult { .ok = SelectorToken { .IdSelector = ident } },
                        .err => |e| _.fail(e),
                    };
                },
                '.' => {
                    _.after_combinator = false;
                    _.stream.advance(1);
                    return switch (_.stream.consumeIdent()) {
                        .ok => |ident| SelectorTokenResult { .ok = SelectorToken { .ClassSelector = ident } },
                        .err => |e| _.fail(e),
                    };
                },
                '[' => {
                    _.after_combinator = false;
                    _.stream.advance(1);
                    const ident = switch (_.stream.consumeIdent()) {
                        .ok => |v| v,
                        .err => |e| return _.fail(e),
                    };
                    const op_byte = switch (_.stream.currByte()) {
                        .ok => |v| v,
                        .err => |e| return _.fail(e),
                    };

                    let op: AttributeOperator = undefined;
                    switch (op_byte) {
                        ']' => { op = AttributeOperator { .Exists = {} }; },
                        '=' => {
                            _.stream.advance(1);
                            const value = switch (_.stream.consumeString()) {
                                .ok => |v| v,
                                .err => |e| return _.fail(e),
                            };
                            op = AttributeOperator { .Matches = value };
                        },
                        '~' => {
                            _.stream.advance(1);
                            switch (_.stream.consumeByte('=')) { .ok => {}, .err => |e| return _.fail(e) }
                            const value = switch (_.stream.consumeString()) {
                                .ok => |v| v,
                                .err => |e| return _.fail(e),
                            };
                            op = AttributeOperator { .Contains = value };
                        },
                        '|' => {
                            _.stream.advance(1);
                            switch (_.stream.consumeByte('=')) { .ok => {}, .err => |e| return _.fail(e) }
                            const value = switch (_.stream.consumeString()) {
                                .ok => |v| v,
                                .err => |e| return _.fail(e),
                            };
                            op = AttributeOperator { .StartsWith = value };
                        },
                        else => return _.fail(CssError { .InvalidAttributeSelector = {} }),
                    }

                    switch (_.stream.consumeByte(']')) { .ok => {}, .err => |e| return _.fail(e) }
                    return SelectorTokenResult {
                        .ok = SelectorToken { .AttributeSelector = AttributeSelectorData { name: ident, op: op } },
                    };
                },
                ':' => {
                    _.after_combinator = false;
                    _.stream.advance(1);
                    const ident = switch (_.stream.consumeIdent()) {
                        .ok => |v| v,
                        .err => |e| return _.fail(e),
                    };
                    if (std.mem.eql(u8, ident, "lang")) {
                        switch (_.stream.consumeByte('(')) { .ok => {}, .err => |e| return _.fail(e) }
                        const lang = trimCssStr(_.stream.consumeBytesUntil(')'));
                        switch (_.stream.consumeByte(')')) { .ok => {}, .err => |e| return _.fail(e) }
                        if (lang.len == 0) return _.fail(CssError { .InvalidLanguagePseudoClass = {} });
                        return SelectorTokenResult { .ok = SelectorToken { .LangPseudoClass = lang } };
                    }
                    return SelectorTokenResult { .ok = SelectorToken { .PseudoClass = ident } };
                },
                '>' => {
                    if (_.after_combinator) {
                        _.after_combinator = false;
                        return _.fail(CssError { .UnexpectedCombinator = {} });
                    }
                    _.stream.advance(1);
                    _.after_combinator = true;
                    return SelectorTokenResult { .ok = SelectorToken { .ChildCombinator = {} } };
                },
                '+' => {
                    if (_.after_combinator) {
                        _.after_combinator = false;
                        return _.fail(CssError { .UnexpectedCombinator = {} });
                    }
                    _.stream.advance(1);
                    _.after_combinator = true;
                    return SelectorTokenResult { .ok = SelectorToken { .AdjacentCombinator = {} } };
                },
                ' ', '\t', '\n', '\r', 0x0C => {
                    _.stream.skipSpaces();
                    if (_.after_combinator) continue;

                    while (_.stream.currByte().isEq('/')) {
                        switch (_.stream.skipComment()) { .ok => {}, .err => |e| return _.fail(e) }
                        _.stream.skipSpaces();
                    }

                    switch (_.stream.currByte()) {
                        .err => continue,
                        .ok => |ch| {
                            if (ch == '>' || ch == '+' || ch == ',' || ch == '{') continue;
                            if (_.after_combinator) {
                                _.after_combinator = false;
                                return _.fail(CssError { .UnexpectedSelector = {} });
                            }
                            _.after_combinator = true;
                            return SelectorTokenResult { .ok = SelectorToken { .DescendantCombinator = {} } };
                        },
                    }
                },
                '/' => {
                    if (_.stream.nextByte().isEq('*')) {
                        switch (_.stream.skipComment()) { .ok => {}, .err => |e| return _.fail(e) }
                    } else {
                        _.finished = true;
                    }
                    continue;
                },
                ',', '{' => {
                    _.finished = true;
                    continue;
                },
                else => {
                    const ident = switch (_.stream.consumeIdent()) {
                        .ok => |v| v,
                        .err => |e| return _.fail(e),
                    };
                    if (!_.after_combinator) return _.fail(CssError { .UnexpectedSelector = {} });
                    _.after_combinator = false;
                    return SelectorTokenResult { .ok = SelectorToken { .TypeSelector = ident } };
                },
            }
        }
    }
}
