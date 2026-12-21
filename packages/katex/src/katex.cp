// KaTeX Top-Level Public API (renderToString, renderToMathML, renderToTree, parseTree)
// Ported from katex.ts
const std = @import("std");
import { OutputType } from "./types.cp";
import { Settings, SettingsOptions } from "./settings.cp";
import { NodePool } from "./nodes.cp";
import { Parser } from "./parser.cp";
import { buildTreeMarkup, BuiltTreeMarkup } from "./buildTree.cp";
import { escapeHtml } from "./utils.cp";

pub const VERSION: []const u8 = "0.19.1";

pub struct ParsedTree {
    allocator: std.mem.Allocator,
    pool: NodePool,
    roots: []u32,

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.roots); }
        _.pool.deinit();
    }

    pub fn nodeCount(): usize {
        return _.pool.count();
    }

    pub fn rootCount(): usize {
        return _.roots.len;
    }
}

/// Parse a TeX expression into a KaTeX ParseNode AST (`ParsedTree`).
pub fn parseTree(
    allocator: std.mem.Allocator,
    expression: []const u8,
    opts: SettingsOptions,
): !ParsedTree {
    const settings = Settings.init(opts);
    let parser = try Parser.init(allocator, expression, settings);
    errdefer parser.deinit();
    const roots = try parser.parse();
    errdefer { unsafe { allocator.free(roots); } }

    // Move NodePool out of parser cleanly
    const pool = parser.pool;
    parser.pool = NodePool.init(allocator);
    parser.deinit();

    return ParsedTree{
        allocator: allocator,
        pool: pool,
        roots: roots,
    };
}

/// Render a TeX expression to a KaTeX HTML+MathML string (respects `throwOnError` and `errorColor`).
pub fn renderToString(
    allocator: std.mem.Allocator,
    expression: []const u8,
    opts: SettingsOptions,
): ![]u8 {
    const settings = Settings.init(opts);
    let parser = try Parser.init(allocator, expression, settings);
    defer parser.deinit();

    const roots = parser.parse() catch |e| {
        if (settings.throwOnError) {
            return e;
        }
        return try renderErrorFallback(allocator, expression, settings.errorColor);
    };
    defer { unsafe { allocator.free(roots); } }

    let built = try buildTreeMarkup(allocator, &parser.pool, roots, expression, settings);
    defer {
        if (built.html.len > 0) unsafe { allocator.free(built.html); }
        if (built.mathml.len > 0) unsafe { allocator.free(built.mathml); }
    }
    return built.combined;
}

/// Render a TeX expression strictly to MathML markup (`<math xmlns="...">...</math>`).
pub fn renderToMathML(
    allocator: std.mem.Allocator,
    expression: []const u8,
    opts: SettingsOptions,
): ![]u8 {
    let settings = Settings.init(opts);
    settings.output = .mathml;
    let parser = try Parser.init(allocator, expression, settings);
    defer parser.deinit();

    const roots = try parser.parse();
    defer { unsafe { allocator.free(roots); } }

    let built = try buildTreeMarkup(allocator, &parser.pool, roots, expression, settings);
    defer {
        if (built.html.len > 0) unsafe { allocator.free(built.html); }
        if (built.combined.len > 0) unsafe { allocator.free(built.combined); }
    }
    return built.mathml;
}

/// Render a TeX expression to a full `BuiltTreeMarkup` struct (html, mathml, and combined).
pub fn renderToTree(
    allocator: std.mem.Allocator,
    expression: []const u8,
    opts: SettingsOptions,
): !BuiltTreeMarkup {
    const settings = Settings.init(opts);
    let parser = try Parser.init(allocator, expression, settings);
    defer parser.deinit();

    const roots = try parser.parse();
    defer { unsafe { allocator.free(roots); } }

    return try buildTreeMarkup(allocator, &parser.pool, roots, expression, settings);
}

fn renderErrorFallback(allocator: std.mem.Allocator, expression: []const u8, errorColor: []const u8): ![]u8 {
    const escaped = try escapeHtml(allocator, expression);
    defer { unsafe { allocator.free(escaped); } }
    return try std.fmt.allocPrint(
        allocator,
        "<span class=\"katex-error\" style=\"color:{s}\">{s}</span>",
        .{ errorColor, escaped },
    );
}
