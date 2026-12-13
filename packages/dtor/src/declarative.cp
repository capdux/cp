// dtor::declarative — Declarative `dtor::declarative::dtor! { ... }` block parser & multi-item expander
const std = @import("std");
import { DtorAttr, DtorError, parseDtorAttribute } from "./attrs.cp";
import { GeneratedDtor, generateDtorCode } from "./codegen.cp";
import { ParsedFn, parseFnItem } from "./parse.cp";
import { TargetSpec } from "./target.cp";

/// A single item inside a `dtor::declarative::dtor! { ... }` macro invocation.
pub struct DeclarativeItem {
    pub attr: DtorAttr,
    pub func: ParsedFn,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.attr.deinit(allocator);
        _.func.deinit(allocator);
    }
}

/// Parsed collection of items inside a `declarative::dtor!` block.
pub struct DeclarativeBlock {
    pub items: std.ArrayList(DeclarativeItem),

    pub static fn empty(): DeclarativeBlock {
        return .{ .items = .empty };
    }

    pub fn itemCount(): usize {
        return _.items.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) _.items.items[i].deinit(allocator);
        _.items.deinit(allocator);
    }
}

/// Output of expanding a `DeclarativeBlock` for a target triple.
pub struct ExpandedBlock {
    pub outputs: std.ArrayList(GeneratedDtor),
    pub combined_code: []u8,

    pub fn count(): usize {
        return _.outputs.items.len;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.outputs.items.len) : (i += 1) _.outputs.items[i].deinit(allocator);
        _.outputs.deinit(allocator);
        allocator.free(_.combined_code);
    }
}

fn isSpace(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n';
}

fn skipWsDecl(src: []const u8, pos: usize): usize {
    let i = pos;
    while (i < src.len) {
        if (isSpace(src[i])) {
            i += 1;
        } else if (i + 1 < src.len and src[i] == '/' and src[i + 1] == '/') {
            while (i < src.len and src[i] != '\n') i += 1;
        } else {
            break;
        }
    }
    return i;
}

fn findBalanced(src: []const u8, start: usize, open_ch: u8, close_ch: u8): usize? {
    if (start >= src.len or src[start] != open_ch) return null;
    let depth: usize = 0;
    let in_str = false;
    let i = start;
    while (i < src.len) : (i += 1) {
        const c = src[i];
        if (c == '"' and (i == 0 or src[i - 1] != '\\')) {
            in_str = !in_str;
            continue;
        }
        if (in_str) continue;
        if (c == open_ch) {
            depth += 1;
        } else if (c == close_ch) {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

/// Extract the attribute argument payload from `#[dtor]` or `#[dtor(...)]`.
pub fn extractDtorAttrArgs(raw_attr: []const u8): ![]const u8 {
    const t = std.mem.trim(u8, raw_attr, " \t\r\n");
    if (!std.mem.startsWith(u8, t, "#[") or !std.mem.endsWith(u8, t, "]")) {
        return DtorError.InvalidAttribute;
    }
    const inner = std.mem.trim(u8, t[2 .. t.len - 1], " \t\r\n");
    if (std.mem.eql(u8, inner, "dtor")) return "";
    if (std.mem.startsWith(u8, inner, "dtor(") and std.mem.endsWith(u8, inner, ")")) {
        return inner[5 .. inner.len - 1];
    }
    return DtorError.InvalidAttribute;
}

/// Parse one or more `#[dtor(...)] fn name() { ... }` items inside a declarative macro block.
pub fn parseDeclarativeBlock(allocator: std.mem.Allocator, block_src: []const u8): !DeclarativeBlock {
    let block = DeclarativeBlock.empty();
    errdefer block.deinit(allocator);

    let pos: usize = skipWsDecl(block_src, 0);
    while (pos < block_src.len) {
        let attr = DtorAttr.defaults();
        errdefer attr.deinit(allocator);

        // Parse leading #[dtor...] attribute if present
        if (pos + 1 < block_src.len and block_src[pos] == '#' and block_src[pos + 1] == '[') {
            const close_attr = findBalanced(block_src, pos + 1, '[', ']') orelse return DtorError.InvalidAttribute;
            const raw_attr = block_src[pos .. close_attr + 1];
            const args = try extractDtorAttrArgs(raw_attr);
            attr.deinit(allocator);
            attr = try parseDtorAttribute(allocator, args);
            pos = skipWsDecl(block_src, close_attr + 1);
        }

        // Locate the `{ ... }` body of the function item
        const fn_start = pos;
        let brace_pos: usize? = null;
        let scan = pos;
        let in_str = false;
        while (scan < block_src.len) : (scan += 1) {
            const c = block_src[scan];
            if (c == '"' and (scan == 0 or block_src[scan - 1] != '\\')) {
                in_str = !in_str;
                continue;
            }
            if (!in_str and c == '{') {
                brace_pos = scan;
                break;
            }
        }
        const bp = brace_pos orelse return DtorError.InvalidFnSignature;
        const close_brace = findBalanced(block_src, bp, '{', '}') orelse return DtorError.InvalidFnSignature;
        const fn_slice = block_src[fn_start .. close_brace + 1];

        let parsed_fn = try parseFnItem(allocator, fn_slice);
        errdefer parsed_fn.deinit(allocator);
        try parsed_fn.validateForDtor();

        try block.items.append(allocator, .{
            .attr = attr,
            .func = parsed_fn,
        });
        pos = skipWsDecl(block_src, close_brace + 1);
    }

    return block;
}

/// Expand all items in a `DeclarativeBlock` for the specified `TargetSpec`.
pub fn expandDeclarativeBlock(
    allocator: std.mem.Allocator,
    block: *const DeclarativeBlock,
    target: TargetSpec,
): !ExpandedBlock {
    let outputs: std.ArrayList(GeneratedDtor) = .empty;
    errdefer {
        let i: usize = 0;
        while (i < outputs.items.len) : (i += 1) outputs.items[i].deinit(allocator);
        outputs.deinit(allocator);
    }

    let combined: std.ArrayList(u8) = .empty;
    errdefer combined.deinit(allocator);

    for (item of block.items.items) {
        let gen = try generateDtorCode(allocator, &item.func, &item.attr, target);
        try combined.appendSlice(allocator, gen.code);
        try combined.append(allocator, '\n');
        try outputs.append(allocator, gen);
    }

    return .{
        .outputs = outputs,
        .combined_code = try combined.toOwnedSlice(allocator),
    };
}

/// Convenience one-shot helper: parse a declarative macro block string and expand it for `target`.
pub fn expandDeclarativeSource(
    allocator: std.mem.Allocator,
    block_src: []const u8,
    target: TargetSpec,
): !ExpandedBlock {
    let block = try parseDeclarativeBlock(allocator, block_src);
    defer block.deinit(allocator);
    return try expandDeclarativeBlock(allocator, &block, target);
}
