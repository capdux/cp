// CSSOM CSSStyleDeclaration implementation
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { strEq } from "cap:ascii";
import { CssomError, isCssSpace, trimCss } from "./types.cp";

pub struct StyleProperty {
    pub name: []u8,
    pub value: []u8,
    pub priority: []u8,
}

/// W3C CSSOM CSSStyleDeclaration interface
pub struct CSSStyleDeclaration {
    pub alloc: std.mem.Allocator,
    pub props: std.ArrayList(StyleProperty),
    pub starts: usize = 0,

    pub static fn init(alloc: std.mem.Allocator): CSSStyleDeclaration {
        return CSSStyleDeclaration { alloc: alloc, props: .empty };
    }

    pub fn deinit(*_) {
        _.clear();
        _.props.deinit(_.alloc);
    }

    pub fn clear(*_) {
        for (i of 0.._.props.items.len) {
            unsafe { _.alloc.free(_.props.items[i].name); }
            unsafe { _.alloc.free(_.props.items[i].value); }
            unsafe { _.alloc.free(_.props.items[i].priority); }
        }
        _.props.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.props.items.len;
    }

    pub fn item(idx: usize): ([]const u8)? {
        if (idx >= _.props.items.len) return null;
        return _.props.items[idx].name;
    }

    pub fn getPropertyValue(name: []const u8): []const u8 {
        for (i of 0.._.props.items.len) {
            if (strEq(_.props.items[i].name, name)) {
                return _.props.items[i].value;
            }
        }
        return "";
    }

    pub fn getPropertyPriority(name: []const u8): []const u8 {
        for (i of 0.._.props.items.len) {
            if (strEq(_.props.items[i].name, name)) {
                return _.props.items[i].priority;
            }
        }
        return "";
    }

    pub fn setProperty(*_, name: []const u8, value: []const u8, priority: []const u8): void! {
        for (i of 0.._.props.items.len) {
            if (strEq(_.props.items[i].name, name)) {
                const new_val = try unsafe { _.alloc.dupe(u8, value) };
                errdefer { unsafe { _.alloc.free(new_val); } }
                const new_pri = try unsafe { _.alloc.dupe(u8, priority) };
                unsafe { _.alloc.free(_.props.items[i].value); }
                unsafe { _.alloc.free(_.props.items[i].priority); }
                _.props.items[i].value = new_val;
                _.props.items[i].priority = new_pri;
                return;
            }
        }
        const n = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(n); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        errdefer { unsafe { _.alloc.free(v); } }
        const p = try unsafe { _.alloc.dupe(u8, priority) };
        errdefer { unsafe { _.alloc.free(p); } }
        try _.props.append(_.alloc, StyleProperty { name: n, value: v, priority: p });
    }

    pub fn removeProperty(*_, alloc: std.mem.Allocator, name: []const u8): []u8! {
        for (i of 0.._.props.items.len) {
            if (strEq(_.props.items[i].name, name)) {
                const removed = _.props.orderedRemove(i);
                const prev_val = try unsafe { alloc.dupe(u8, removed.value) };
                unsafe { _.alloc.free(removed.name); }
                unsafe { _.alloc.free(removed.value); }
                unsafe { _.alloc.free(removed.priority); }
                return prev_val;
            }
        }
        return unsafe { alloc.dupe(u8, "") };
    }

    pub fn cssText(alloc: std.mem.Allocator): []u8! {
        let buf = OwnedBytes.init(alloc);
        for (i of 0.._.props.items.len) {
            if (i > 0) try buf.appendByte(' ');
            const prop = _.props.items[i];
            try buf.appendSlice(prop.name);
            try buf.appendSlice(": ");
            try buf.appendSlice(prop.value);
            if (prop.priority.len > 0) {
                try buf.appendSlice(" !");
                try buf.appendSlice(prop.priority);
            }
            try buf.appendByte(';');
        }
        return buf.toOwnedSlice();
    }

    pub fn setCssText(*_, text: []const u8): void! {
        _.clear();
        try parseDeclarationsInto(_, text);
    }

    pub fn clone(alloc: std.mem.Allocator): CSSStyleDeclaration! {
        let out = CSSStyleDeclaration.init(alloc);
        errdefer out.deinit();
        out.starts = _.starts;
        for (i of 0.._.props.items.len) {
            const p = _.props.items[i];
            try out.setProperty(p.name, p.value, p.priority);
        }
        return out;
    }
}

/// Lightweight declaration block parser used by CSSStyleDeclaration.setCssText
pub fn parseDeclarationsInto(decl: *CSSStyleDeclaration, text: []const u8): void! {
    let i: usize = 0;
    let state: u8 = 0; // 0 = name, 1 = value
    let buf = OwnedBytes.init(decl.alloc);
    let prop_name = OwnedBytes.init(decl.alloc);
    let priority: []const u8 = "";
    let paren_depth: usize = 0;

    while (i < text.len) {
        const c = text[i];
        if (c == '"' || c == '\'') {
            const quote = c;
            let end = i + 1;
            let closed = false;
            while (end < text.len) {
                if (text[end] == quote && text[end - 1] != '\\') {
                    end += 1;
                    closed = true;
                    break;
                }
                end += 1;
            }
            if (!closed) return if (quote == '"') CssomError.UnmatchedDoubleQuote else CssomError.UnmatchedSingleQuote;
            try buf.appendSlice(text[i..end]);
            i = end;
            continue;
        }
        if (c == '/' && i + 1 < text.len && text[i + 1] == '*') {
            const close = std.mem.indexOfPos(u8, text, i + 2, "*/") ?? return CssomError.MissingCommentEnd;
            i = close + 2;
            continue;
        }
        if (c == ':' && state == 0) {
            prop_name.clearRetainingCapacity();
            try prop_name.appendSlice(trimCss(buf.items));
            buf.clearRetainingCapacity();
            state = 1;
            i += 1;
            continue;
        }
        if (c == '(' && state == 1) {
            paren_depth += 1;
            try buf.appendByte(c);
            i += 1;
            continue;
        }
        if (c == ')' && state == 1) {
            if (paren_depth > 0) paren_depth -= 1;
            try buf.appendByte(c);
            i += 1;
            continue;
        }
        if (c == '!' && state == 1 && paren_depth == 0 && i + 10 <= text.len && strEq(text[i..(i + 10)], "!important")) {
            priority = "important";
            i += 10;
            continue;
        }
        if (c == ';' && state == 1 && paren_depth == 0) {
            if (prop_name.items.len > 0) {
                try decl.setProperty(prop_name.items, trimCss(buf.items), priority);
            }
            prop_name.clearRetainingCapacity();
            buf.clearRetainingCapacity();
            priority = "";
            state = 0;
            i += 1;
            continue;
        }
        if (isCssSpace(c)) {
            if (state == 1 && buf.items.len > 0) try buf.appendByte(c);
        } else {
            try buf.appendByte(c);
        }
        i += 1;
    }

    if (state == 1 && prop_name.items.len > 0) {
        try decl.setProperty(prop_name.items, trimCss(buf.items), priority);
    }
}
