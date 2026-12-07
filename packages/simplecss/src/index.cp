// Source: crates.io/simplecss@0.2.2 (https://github.com/linebender/simplecss, Apache-2.0 OR MIT) | Upstream LOC: 1518 -> CP LOC: 1583 (104.3%)

//! A simple CSS 2.1 parser and selector.
//!
//! Pure CP 1:1 port of `crates.io/simplecss@0.2.2` featuring:
//! - Selector matching support (descendant, child, adjacent sibling, attributes, pseudo-classes)
//! - Rules sorted by CSS specificity
//! - `!important` declaration parsing
//! - High-level `StyleSheet` parser and low-level zero-allocation `SelectorTokenizer` / `DeclarationTokenizer`

const std = @import("std");
import { isDigit, isHexDigit } from "cap:ascii";
import {
    TextPos,
    InvalidByteInfo,
    CssError,
    ByteResult,
    SliceResult,
    UnitResult,
    Stream,
    trimCssStr,
} from "./stream.cp";
import {
    AttributeOperator,
    PseudoClass,
    AttributeSelectorData,
    SimpleSelectorType,
    SubSelector,
    SimpleSelector,
    Combinator,
    Component,
    Selector,
    ParseSelectorResult,
    SelectorToken,
    SelectorTokenResult,
    SelectorTokenizer,
    parseSelectorWithOffset,
} from "./selector.cp";

export {
    TextPos,
    InvalidByteInfo,
    CssError,
    ByteResult,
    SliceResult,
    UnitResult,
} from "./stream.cp";

export {
    AttributeOperator,
    PseudoClass,
    AttributeSelectorData,
    SimpleSelectorType,
    SubSelector,
    SimpleSelector,
    Combinator,
    Component,
    Selector,
    SelectorToken,
    SelectorTokenResult,
    SelectorTokenizer,
} from "./selector.cp";

/// A CSS property declaration (`name: value [!important]`).
pub struct Declaration {
    pub name: []const u8,
    pub value: []const u8,
    pub important: bool,

    pub fn eql(other: Declaration): bool {
        return std.mem.eql(u8, _.name, other.name)
            && std.mem.eql(u8, _.value, other.value)
            && _.important == other.important;
    }
}

/// Result of parsing a single declaration.
pub const DeclarationResult = union(enum) {
    ok: Declaration,
    err: CssError,
};

/// A CSS rule pairing a `Selector` with its list of `Declaration`s.
pub struct Rule {
    /// A rule selector.
    pub selector: Selector,
    /// A rule's declarations.
    pub declarations: std.ArrayList(Declaration),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.selector.deinit(allocator);
        _.declarations.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !Rule {
        let sel = try _.selector.clone(allocator);
        errdefer sel.deinit(allocator);
        let decls: std.ArrayList(Declaration) = .empty;
        errdefer decls.deinit(allocator);
        try decls.appendSlice(allocator, _.declarations.items);
        return Rule {
            selector: sel,
            declarations: decls,
        };
    }
}

/// A parsed CSS style sheet.
pub struct StyleSheet {
    pub allocator: std.mem.Allocator,
    /// A list of rules sorted by specificity.
    pub rules: std.ArrayList(Rule),

    /// Creates an empty style sheet.
    pub static fn init(allocator: std.mem.Allocator): StyleSheet {
        return StyleSheet {
            allocator: allocator,
            rules: .empty,
        };
    }

    /// Releases all memory owned by this style sheet.
    pub fn deinit(*_) {
        for (i of 0.._.rules.items.len) {
            _.rules.items[i].deinit(_.allocator);
        }
        _.rules.deinit(_.allocator);
    }

    /// Parses a style sheet from text.
    ///
    /// At-rules are not supported and will be skipped.
    /// Doesn't produce any errors; in the worst case returns an empty stylesheet.
    pub static fn parse(allocator: std.mem.Allocator, text: []const u8): StyleSheet {
        let sheet = StyleSheet.init(allocator);
        sheet.parseMore(text);
        return sheet;
    }

    /// Parses additional CSS text into the current style sheet.
    pub fn parseMore(*_, text: []const u8) {
        let s = Stream.from(text);

        if (s.skipSpacesAndComments().isErr()) {
            return;
        }

        while (!s.atEnd()) {
            if (s.skipSpacesAndComments().isErr()) {
                break;
            }
            * = consumeStatement(_.allocator, &s, &_.rules);
        }

        // Remove empty rules (retain in-place preserving order).
        let write_idx: usize = 0;
        for (read_idx of 0.._.rules.items.len) {
            if (_.rules.items[read_idx].declarations.items.len > 0) {
                if (write_idx != read_idx) {
                    _.rules.items[write_idx] = _.rules.items[read_idx];
                }
                write_idx += 1;
            } else {
                _.rules.items[read_idx].deinit(_.allocator);
            }
        }
        _.rules.shrinkRetainingCapacity(write_idx);

        // Stable insertion sort by specificity (matches Rust slice::sort_by_cached_key stability).
        let i: usize = 1;
        while (i < _.rules.items.len) : (i += 1) {
            const key_rule = _.rules.items[i];
            const key_spec = key_rule.selector.specificity();
            let j: usize = i;
            while (j > 0 && specificityGreater(_.rules.items[j - 1].selector.specificity(), key_spec)) {
                _.rules.items[j] = _.rules.items[j - 1];
                j -= 1;
            }
            _.rules.items[j] = key_rule;
        }
    }

    /// Formats the style sheet matching Rust `fmt::Display for StyleSheet`.
    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(allocator);

        for (i of 0.._.rules.items.len) {
            const rule = _.rules.items[i];
            try rule.selector.writeTo(allocator, &out);
            try out.appendSlice(allocator, " { ");
            for (j of 0..rule.declarations.items.len) {
                const dec = rule.declarations.items[j];
                try out.appendSlice(allocator, dec.name);
                try out.append(allocator, ':');
                try out.appendSlice(allocator, dec.value);
                if (dec.important) {
                    try out.appendSlice(allocator, " !important");
                }
                try out.append(allocator, ';');
            }
            try out.appendSlice(allocator, " }");

            if (i != _.rules.items.len - 1) {
                try out.append(allocator, '\n');
            }
        }

        return try out.toOwnedSlice(allocator);
    }
}

fn specificityGreater(a: [3]u8, b: [3]u8): bool {
    if (a[0] != b[0]) return a[0] > b[0];
    if (a[1] != b[1]) return a[1] > b[1];
    return a[2] > b[2];
}

fn consumeStatement(allocator: std.mem.Allocator, s: *Stream, rules: *std.ArrayList(Rule)): UnitResult {
    if (s.currByte().isEq('@')) {
        s.advance(1);
        return consumeAtRule(s);
    } else {
        return consumeRuleSet(allocator, s, rules);
    }
}

fn consumeAtRule(s: *Stream): UnitResult {
    switch (s.consumeIdent()) {
        .ok => {},
        .err => |e| return UnitResult { .err = e },
    }

    s.skipBytesUntil(';', '{');

    const b = switch (s.currByte()) {
        .ok => |v| v,
        .err => |e| return UnitResult { .err = e },
    };

    switch (b) {
        ';' => s.advance(1),
        '{' => consumeBlock(s),
        else => {},
    }

    return UnitResult { .ok = {} };
}

fn consumeRuleSet(allocator: std.mem.Allocator, s: *Stream, rules: *std.ArrayList(Rule)): UnitResult {
    const start_rule_idx = rules.items.len;

    while (true) {
        const cur = switch (s.currByte()) {
            .ok => |v| v,
            .err => |e| return UnitResult { .err = e },
        };
        if (cur != ',' && start_rule_idx != rules.items.len) {
            break;
        }
        if (cur == ',') {
            s.advance(1);
        }

        const parsed = parseSelectorWithOffset(allocator, s.sliceTail());
        s.advance(parsed.offset);
        s.skipSpaces();

        if (sel := parsed.selector) {
            rules.append(allocator, Rule {
                selector: sel,
                declarations: .empty,
            }) catch {
                let mut_sel = sel;
                mut_sel.deinit(allocator);
            };
        }

        const after_b = switch (s.currByte()) {
            .ok => |v| v,
            .err => |e| return UnitResult { .err = e },
        };
        switch (after_b) {
            '{' => break,
            ',' => {},
            else => {
                s.skipBytesUntil('{', '{');
                break;
            },
        }
    }

    s.tryConsumeByte('{');

    let declarations = consumeDeclarations(allocator, s);
    defer declarations.deinit(allocator);

    let idx: usize = start_rule_idx;
    while (idx < rules.items.len) : (idx += 1) {
        rules.items[idx].declarations.clearRetainingCapacity();
        rules.items[idx].declarations.appendSlice(allocator, declarations.items) catch {};
    }

    s.tryConsumeByte('}');

    return UnitResult { .ok = {} };
}

fn consumeBlock(s: *Stream) {
    s.tryConsumeByte('{');
    consumeUntilBlockEnd(s);
}

fn consumeUntilBlockEnd(s: *Stream) {
    // Block can have nested blocks, so we count matching braces.
    let braces: usize = 0;
    while (!s.atEnd()) {
        const b = s.currByteUnchecked();
        if (b == '{') {
            braces += 1;
        } else if (b == '}') {
            if (braces == 0) {
                break;
            } else {
                braces -= 1;
            }
        }
        s.advance(1);
    }

    s.tryConsumeByte('}');
}

fn consumeDeclarations(allocator: std.mem.Allocator, s: *Stream): std.ArrayList(Declaration) {
    let declarations: std.ArrayList(Declaration) = .empty;

    while (!s.atEnd() && !s.currByte().isEq('}')) {
        switch (consumeDeclaration(s)) {
            .ok => |declaration| {
                declarations.append(allocator, declaration) catch {};
            },
            .err => {
                consumeUntilBlockEnd(s);
                break;
            },
        }
    }

    return declarations;
}

/// A zero-allocation declaration tokenizer.
///
/// Tokenizer stops at the first invalid token.
pub struct DeclarationTokenizer {
    pub stream: Stream,

    pub static fn from(text: []const u8): DeclarationTokenizer {
        return DeclarationTokenizer {
            stream: Stream.from(text),
        };
    }

    pub fn next(*_): Declaration? {
        * = _.stream.skipSpacesAndComments();

        if (_.stream.atEnd()) {
            return null;
        }

        return switch (consumeDeclaration(&_.stream)) {
            .ok => |v| v,
            .err => {
                _.stream.jumpToEnd();
                return null;
            },
        };
    }
}

fn consumeDeclaration(s: *Stream): DeclarationResult {
    switch (s.skipSpacesAndComments()) {
        .ok => {},
        .err => |e| return DeclarationResult { .err = e },
    }

    // Parse name (supports IE7 `*property` hack).
    if (s.currByte().isEq('*')) {
        s.advance(1);
    }

    const name = switch (s.consumeIdent()) {
        .ok => |v| v,
        .err => |e| return DeclarationResult { .err = e },
    };

    switch (s.skipSpacesAndComments()) {
        .ok => {},
        .err => |e| return DeclarationResult { .err = e },
    }
    switch (s.consumeByte(':')) {
        .ok => {},
        .err => |e| return DeclarationResult { .err = e },
    }
    switch (s.skipSpacesAndComments()) {
        .ok => {},
        .err => |e| return DeclarationResult { .err = e },
    }

    // Parse value.
    const start = s.getPos();
    let end = s.getPos();
    while (consumeTerm(s).isOk()) {
        end = s.getPos();
        switch (s.skipSpacesAndComments()) {
            .ok => {},
            .err => |e| return DeclarationResult { .err = e },
        }
    }
    const value = trimCssStr(s.sliceRange(start, end));

    switch (s.skipSpacesAndComments()) {
        .ok => {},
        .err => |e| return DeclarationResult { .err = e },
    }

    // Check for `!important`.
    let important = false;
    if (s.currByte().isEq('!')) {
        s.advance(1);
        switch (s.skipSpacesAndComments()) {
            .ok => {},
            .err => |e| return DeclarationResult { .err = e },
        }
        if (std.mem.startsWith(u8, s.sliceTail(), "important")) {
            s.advance(9);
            important = true;
        }
    }

    switch (s.skipSpacesAndComments()) {
        .ok => {},
        .err => |e| return DeclarationResult { .err = e },
    }

    while (s.currByte().isEq(';')) {
        s.advance(1);
        switch (s.skipSpacesAndComments()) {
            .ok => {},
            .err => |e| return DeclarationResult { .err = e },
        }
    }

    switch (s.skipSpacesAndComments()) {
        .ok => {},
        .err => |e| return DeclarationResult { .err = e },
    }

    if (value.len == 0) {
        return DeclarationResult { .err = CssError { .InvalidValue = s.genTextPosFrom(start) } };
    }

    return DeclarationResult {
        .ok = Declaration {
            name: name,
            value: value,
            important: important,
        },
    };
}

fn consumeDigits(s: *Stream) {
    while (true) {
        switch (s.currByte()) {
            .ok => |b| {
                if (isDigit(b)) {
                    s.advance(1);
                } else {
                    break;
                }
            },
            .err => break,
        }
    }
}

fn consumeTerm(s: *Stream): UnitResult {
    const cur = switch (s.currByte()) {
        .ok => |b| b,
        .err => |e| return UnitResult { .err = e },
    };

    switch (cur) {
        '#' => {
            s.advance(1);
            switch (s.consumeIdent()) {
                .ok => {},
                .err => {
                    // Try consume as a hex color.
                    while (true) {
                        switch (s.currByte()) {
                            .ok => |c| {
                                if (isHexDigit(c)) {
                                    s.advance(1);
                                } else {
                                    break;
                                }
                            },
                            .err => break,
                        }
                    }
                },
            }
        },
        '+', '-', '0'...'9', '.' => {
            // Consume number.
            s.advance(1);
            consumeDigits(s);
            if (s.currByte().isEq('.')) {
                s.advance(1);
                consumeDigits(s);
            }

            if (s.currByte().isEq('%')) {
                s.advance(1);
            } else {
                // Consume suffix if any.
                * = s.consumeIdent();
            }
        },
        '\'', '"' => {
            switch (s.consumeString()) {
                .ok => {},
                .err => |e| return UnitResult { .err = e },
            }
        },
        ',' => {
            s.advance(1);
        },
        else => {
            switch (s.consumeIdent()) {
                .ok => {},
                .err => |e| return UnitResult { .err = e },
            }

            // Consume function.
            if (s.currByte().isEq('(')) {
                * = s.consumeBytesUntil(')');
                switch (s.consumeByte(')')) {
                    .ok => {},
                    .err => |e| return UnitResult { .err = e },
                }
            }
        },
    }

    return UnitResult { .ok = {} };
}
