// lib/css/tailwindGen.cp
// Pure-CP On-Demand Tailwind CSS Source Scanner & Atomic Utility Class Generator
// Scans HTML/JS/TS/CP source files for utility class tokens and emits minimal atomic CSS rules
// (layout, flex/grid, spacing, sizing, typography, colors, borders, radius, shadows, responsive & state variants).

const std = @import("std");

pub struct TailwindGenOptions {
    pub include_preflight: bool = false,
    pub minify: bool = false,

    pub static fn default(): TailwindGenOptions {
        return TailwindGenOptions{};
    }
}

pub struct TailwindGenResult {
    pub css: []u8,
    pub classes_scanned: usize,
    pub rules_generated: usize,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.css);
        _.css = "";
    }
}

/// Scan HTML & JS/TS/CP source strings and generate on-demand Tailwind CSS in one call.
pub fn compileTailwindFromSources(
    allocator: std.mem.Allocator,
    sources: []const []const u8,
    opts: TailwindGenOptions,
): !TailwindGenResult {
    let classes: std.ArrayListUnmanaged([]u8) = .empty;
    defer {
        let i: usize = 0;
        while (i < classes.items.len) {
            allocator.free(classes.items[i]);
            i += 1;
        }
        classes.deinit(allocator);
    }

    let s: usize = 0;
    while (s < sources.len) {
        try scanTailwindClasses(allocator, sources[s], &classes);
        s += 1;
    }

    return generateTailwindCss(allocator, classes.items, opts);
}

/// Extract candidate Tailwind utility class tokens from HTML `class="..."` or JS/TS/CP string literals.
pub fn scanTailwindClasses(
    allocator: std.mem.Allocator,
    source: []const u8,
    out_classes: *std.ArrayListUnmanaged([]u8),
): !void {
    let i: usize = 0;
    while (i < source.len) {
        const ch = source[i];
        if (ch == '"' or ch == '\'' or ch == '`') {
            const q = ch;
            let j = i + 1;
            while (j < source.len) {
                if (source[j] == '\\' and j + 1 < source.len) {
                    j += 2;
                    continue;
                }
                if (source[j] == q) break;
                j += 1;
            }
            const lit = source[i + 1 .. j];
            try extractClassTokens(allocator, lit, out_classes);
            i = if (j < source.len) j + 1 else source.len;
            continue;
        }
        i += 1;
    }
}

fn extractClassTokens(
    allocator: std.mem.Allocator,
    text: []const u8,
    out_classes: *std.ArrayListUnmanaged([]u8),
): !void {
    let i: usize = 0;
    while (i < text.len) {
        while (i < text.len and isWs(text[i])) i += 1;
        const start = i;
        while (i < text.len and !isWs(text[i])) i += 1;
        if (i > start) {
            const tok = text[start..i];
            if (tok.len <= 80 and !listHas(out_classes.items, tok)) {
                try out_classes.append(allocator, try allocator.dupe(u8, tok));
            }
        }
    }
}

/// Generate atomic CSS rules for a deduplicated list of candidate Tailwind utility class names.
pub fn generateTailwindCss(
    allocator: std.mem.Allocator,
    classes: []const []u8,
    opts: TailwindGenOptions,
): !TailwindGenResult {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    if (opts.include_preflight) {
        try out.appendSlice(allocator, "*,::before,::after{box-sizing:border-box;border-width:0;border-style:solid}\n");
    }

    let generated: usize = 0;
    let i: usize = 0;
    while (i < classes.len) {
        const cls = classes[i];
        if (try emitRuleForClass(allocator, cls, &out)) {
            generated += 1;
        }
        i += 1;
    }

    return TailwindGenResult{
        .css = try out.toOwnedSlice(allocator),
        .classes_scanned = classes.len,
        .rules_generated = generated,
    };
}

fn emitRuleForClass(
    allocator: std.mem.Allocator,
    full_class: []const u8,
    out: *std.ArrayListUnmanaged(u8),
): !bool {
    // Split optional variant prefixes (`sm:`, `md:`, `lg:`, `xl:`, `hover:`, `focus:`, `active:`, `dark:`)
    let media_prefix: ([]const u8)? = null;
    let pseudo_suffix: ([]const u8)? = null;
    let is_dark = false;

    let base = full_class;
    while (colon := findVariantColon(base)) {
        const prefix = base[0..colon];
        base = base[colon + 1 ..];
        if (std.mem.eql(u8, prefix, "sm")) {
            media_prefix = "@media (min-width: 640px)";
        } else if (std.mem.eql(u8, prefix, "md")) {
            media_prefix = "@media (min-width: 768px)";
        } else if (std.mem.eql(u8, prefix, "lg")) {
            media_prefix = "@media (min-width: 1024px)";
        } else if (std.mem.eql(u8, prefix, "xl")) {
            media_prefix = "@media (min-width: 1280px)";
        } else if (std.mem.eql(u8, prefix, "hover")) {
            pseudo_suffix = ":hover";
        } else if (std.mem.eql(u8, prefix, "focus")) {
            pseudo_suffix = ":focus";
        } else if (std.mem.eql(u8, prefix, "active")) {
            pseudo_suffix = ":active";
        } else if (std.mem.eql(u8, prefix, "dark")) {
            is_dark = true;
        }
    }

    const decl_opt = try resolveUtilityDecl(allocator, base);
    if (decl_opt == null) return false;
    const decl = decl_opt.?;
    defer allocator.free(decl);

    const esc_sel = try escapeCssClassSelector(allocator, full_class);
    defer allocator.free(esc_sel);

    if (mp := media_prefix) {
        try out.appendSlice(allocator, mp);
        try out.appendSlice(allocator, " { ");
    }
    if (is_dark) try out.appendSlice(allocator, ".dark ");
    try out.append(allocator, '.');
    try out.appendSlice(allocator, esc_sel);
    if (ps := pseudo_suffix) try out.appendSlice(allocator, ps);
    try out.appendSlice(allocator, " { ");
    try out.appendSlice(allocator, decl);
    try out.appendSlice(allocator, " }");
    if (media_prefix != null) try out.appendSlice(allocator, " }");
    try out.append(allocator, '\n');
    return true;
}

/// Resolve a base Tailwind utility token (without variant prefixes) into CSS declaration(s), or `null` if unknown.
pub fn resolveUtilityDecl(allocator: std.mem.Allocator, tok: []const u8): !(([]u8)?) {
    // 1. Display & Positioning
    if (std.mem.eql(u8, tok, "block")) return try allocator.dupe(u8, "display: block;");
    if (std.mem.eql(u8, tok, "inline-block")) return try allocator.dupe(u8, "display: inline-block;");
    if (std.mem.eql(u8, tok, "inline")) return try allocator.dupe(u8, "display: inline;");
    if (std.mem.eql(u8, tok, "flex")) return try allocator.dupe(u8, "display: flex;");
    if (std.mem.eql(u8, tok, "inline-flex")) return try allocator.dupe(u8, "display: inline-flex;");
    if (std.mem.eql(u8, tok, "grid")) return try allocator.dupe(u8, "display: grid;");
    if (std.mem.eql(u8, tok, "hidden")) return try allocator.dupe(u8, "display: none;");
    if (std.mem.eql(u8, tok, "relative")) return try allocator.dupe(u8, "position: relative;");
    if (std.mem.eql(u8, tok, "absolute")) return try allocator.dupe(u8, "position: absolute;");
    if (std.mem.eql(u8, tok, "fixed")) return try allocator.dupe(u8, "position: fixed;");
    if (std.mem.eql(u8, tok, "sticky")) return try allocator.dupe(u8, "position: sticky;");

    // 2. Flexbox & Alignment
    if (std.mem.eql(u8, tok, "flex-row")) return try allocator.dupe(u8, "flex-direction: row;");
    if (std.mem.eql(u8, tok, "flex-col")) return try allocator.dupe(u8, "flex-direction: column;");
    if (std.mem.eql(u8, tok, "flex-wrap")) return try allocator.dupe(u8, "flex-wrap: wrap;");
    if (std.mem.eql(u8, tok, "flex-1")) return try allocator.dupe(u8, "flex: 1 1 0%;");
    if (std.mem.eql(u8, tok, "flex-auto")) return try allocator.dupe(u8, "flex: 1 1 auto;");
    if (std.mem.eql(u8, tok, "flex-none")) return try allocator.dupe(u8, "flex: none;");
    if (std.mem.eql(u8, tok, "items-start")) return try allocator.dupe(u8, "align-items: flex-start;");
    if (std.mem.eql(u8, tok, "items-center")) return try allocator.dupe(u8, "align-items: center;");
    if (std.mem.eql(u8, tok, "items-end")) return try allocator.dupe(u8, "align-items: flex-end;");
    if (std.mem.eql(u8, tok, "items-stretch")) return try allocator.dupe(u8, "align-items: stretch;");
    if (std.mem.eql(u8, tok, "justify-start")) return try allocator.dupe(u8, "justify-content: flex-start;");
    if (std.mem.eql(u8, tok, "justify-center")) return try allocator.dupe(u8, "justify-content: center;");
    if (std.mem.eql(u8, tok, "justify-end")) return try allocator.dupe(u8, "justify-content: flex-end;");
    if (std.mem.eql(u8, tok, "justify-between")) return try allocator.dupe(u8, "justify-content: space-between;");
    if (std.mem.eql(u8, tok, "justify-around")) return try allocator.dupe(u8, "justify-content: space-around;");

    // 3. Typography & Overflow & Cursor & Shadow & Rounded
    if (std.mem.eql(u8, tok, "font-bold")) return try allocator.dupe(u8, "font-weight: 700;");
    if (std.mem.eql(u8, tok, "font-semibold")) return try allocator.dupe(u8, "font-weight: 600;");
    if (std.mem.eql(u8, tok, "font-medium")) return try allocator.dupe(u8, "font-weight: 500;");
    if (std.mem.eql(u8, tok, "font-normal")) return try allocator.dupe(u8, "font-weight: 400;");
    if (std.mem.eql(u8, tok, "text-left")) return try allocator.dupe(u8, "text-align: left;");
    if (std.mem.eql(u8, tok, "text-center")) return try allocator.dupe(u8, "text-align: center;");
    if (std.mem.eql(u8, tok, "text-right")) return try allocator.dupe(u8, "text-align: right;");
    if (std.mem.eql(u8, tok, "text-xs")) return try allocator.dupe(u8, "font-size: 0.75rem; line-height: 1rem;");
    if (std.mem.eql(u8, tok, "text-sm")) return try allocator.dupe(u8, "font-size: 0.875rem; line-height: 1.25rem;");
    if (std.mem.eql(u8, tok, "text-base")) return try allocator.dupe(u8, "font-size: 1rem; line-height: 1.5rem;");
    if (std.mem.eql(u8, tok, "text-lg")) return try allocator.dupe(u8, "font-size: 1.125rem; line-height: 1.75rem;");
    if (std.mem.eql(u8, tok, "text-xl")) return try allocator.dupe(u8, "font-size: 1.25rem; line-height: 1.75rem;");
    if (std.mem.eql(u8, tok, "text-2xl")) return try allocator.dupe(u8, "font-size: 1.5rem; line-height: 2rem;");
    if (std.mem.eql(u8, tok, "truncate")) return try allocator.dupe(u8, "overflow: hidden; text-overflow: ellipsis; white-space: nowrap;");
    if (std.mem.eql(u8, tok, "overflow-hidden")) return try allocator.dupe(u8, "overflow: hidden;");
    if (std.mem.eql(u8, tok, "overflow-auto")) return try allocator.dupe(u8, "overflow: auto;");
    if (std.mem.eql(u8, tok, "cursor-pointer")) return try allocator.dupe(u8, "cursor: pointer;");
    if (std.mem.eql(u8, tok, "rounded")) return try allocator.dupe(u8, "border-radius: 0.25rem;");
    if (std.mem.eql(u8, tok, "rounded-md")) return try allocator.dupe(u8, "border-radius: 0.375rem;");
    if (std.mem.eql(u8, tok, "rounded-lg")) return try allocator.dupe(u8, "border-radius: 0.5rem;");
    if (std.mem.eql(u8, tok, "rounded-xl")) return try allocator.dupe(u8, "border-radius: 0.75rem;");
    if (std.mem.eql(u8, tok, "rounded-full")) return try allocator.dupe(u8, "border-radius: 9999px;");
    if (std.mem.eql(u8, tok, "border")) return try allocator.dupe(u8, "border-width: 1px;");
    if (std.mem.eql(u8, tok, "shadow")) return try allocator.dupe(u8, "box-shadow: 0 1px 3px 0 rgb(0 0 0 / 0.1);");
    if (std.mem.eql(u8, tok, "shadow-md")) return try allocator.dupe(u8, "box-shadow: 0 4px 6px -1px rgb(0 0 0 / 0.1);");
    if (std.mem.eql(u8, tok, "shadow-lg")) return try allocator.dupe(u8, "box-shadow: 0 10px 15px -3px rgb(0 0 0 / 0.1);");

    // 4. Spacing (`p-4`, `px-2`, `py-3`, `m-auto`, `mx-auto`, `mt-4`, `gap-2`, etc.)
    if (std.mem.startsWith(u8, tok, "px-")) {
        if (v := try resolveSpacingVal(allocator, tok[3..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "padding-left: {s}; padding-right: {s};", .{ v, v });
        }
    }
    if (std.mem.startsWith(u8, tok, "py-")) {
        if (v := try resolveSpacingVal(allocator, tok[3..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "padding-top: {s}; padding-bottom: {s};", .{ v, v });
        }
    }
    if (std.mem.startsWith(u8, tok, "p-")) {
        if (v := try resolveSpacingVal(allocator, tok[2..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "padding: {s};", .{v});
        }
    }
    if (std.mem.startsWith(u8, tok, "pt-")) {
        if (v := try resolveSpacingVal(allocator, tok[3..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "padding-top: {s};", .{v});
        }
    }
    if (std.mem.startsWith(u8, tok, "pb-")) {
        if (v := try resolveSpacingVal(allocator, tok[3..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "padding-bottom: {s};", .{v});
        }
    }
    if (std.mem.startsWith(u8, tok, "mx-")) {
        if (v := try resolveSpacingVal(allocator, tok[3..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "margin-left: {s}; margin-right: {s};", .{ v, v });
        }
    }
    if (std.mem.startsWith(u8, tok, "my-")) {
        if (v := try resolveSpacingVal(allocator, tok[3..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "margin-top: {s}; margin-bottom: {s};", .{ v, v });
        }
    }
    if (std.mem.startsWith(u8, tok, "m-")) {
        if (v := try resolveSpacingVal(allocator, tok[2..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "margin: {s};", .{v});
        }
    }
    if (std.mem.startsWith(u8, tok, "mt-")) {
        if (v := try resolveSpacingVal(allocator, tok[3..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "margin-top: {s};", .{v});
        }
    }
    if (std.mem.startsWith(u8, tok, "mb-")) {
        if (v := try resolveSpacingVal(allocator, tok[3..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "margin-bottom: {s};", .{v});
        }
    }
    if (std.mem.startsWith(u8, tok, "gap-")) {
        if (v := try resolveSpacingVal(allocator, tok[4..])) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "gap: {s};", .{v});
        }
    }

    // 5. Sizing (`w-full`, `w-1/2`, `w-[120px]`, `h-screen`, `h-10`)
    if (std.mem.startsWith(u8, tok, "w-")) {
        if (v := try resolveSizeVal(allocator, tok[2..], true)) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "width: {s};", .{v});
        }
    }
    if (std.mem.startsWith(u8, tok, "h-")) {
        if (v := try resolveSizeVal(allocator, tok[2..], false)) {
            defer allocator.free(v);
            return try std.fmt.allocPrint(allocator, "height: {s};", .{v});
        }
    }

    // 6. Colors (`bg-*`, `text-*`, `border-*`) including arbitrary `[#hex]`
    if (std.mem.startsWith(u8, tok, "bg-")) {
        if (c := resolveColorVal(tok[3..])) {
            return try std.fmt.allocPrint(allocator, "background-color: {s};", .{c});
        }
    }
    if (std.mem.startsWith(u8, tok, "text-")) {
        if (c := resolveColorVal(tok[5..])) {
            return try std.fmt.allocPrint(allocator, "color: {s};", .{c});
        }
    }
    if (std.mem.startsWith(u8, tok, "border-")) {
        if (c := resolveColorVal(tok[7..])) {
            return try std.fmt.allocPrint(allocator, "border-color: {s};", .{c});
        }
    }

    // 7. Z-index & Opacity
    if (std.mem.startsWith(u8, tok, "z-")) {
        const zv = tok[2..];
        if (std.mem.eql(u8, zv, "auto") or isDigits(zv)) {
            return try std.fmt.allocPrint(allocator, "z-index: {s};", .{zv});
        }
    }
    if (std.mem.startsWith(u8, tok, "opacity-")) {
        const ov = std.fmt.parseInt(u32, tok[8..], 10) catch return null;
        if (ov <= 100) {
            return try std.fmt.allocPrint(allocator, "opacity: {d:.2};", .{@as(f64, @floatFromInt(ov)) / 100.0});
        }
    }

    return null;
}

fn resolveSpacingVal(allocator: std.mem.Allocator, raw: []const u8): !(([]u8)?) {
    if (std.mem.eql(u8, raw, "auto")) return try allocator.dupe(u8, "auto");
    if (std.mem.eql(u8, raw, "px")) return try allocator.dupe(u8, "1px");
    if (raw.len >= 3 and raw[0] == '[' and raw[raw.len - 1] == ']') {
        return try allocator.dupe(u8, raw[1 .. raw.len - 1]);
    }
    const n = std.fmt.parseFloat(f64, raw) catch return null;
    if (n == 0.0) return try allocator.dupe(u8, "0px");
    const rem = n * 0.25;
    return try std.fmt.allocPrint(allocator, "{d}rem", .{rem});
}

fn resolveSizeVal(allocator: std.mem.Allocator, raw: []const u8, is_width: bool): !(([]u8)?) {
    if (std.mem.eql(u8, raw, "full")) return try allocator.dupe(u8, "100%");
    if (std.mem.eql(u8, raw, "screen")) return try allocator.dupe(u8, if (is_width) "100vw" else "100vh");
    if (std.mem.eql(u8, raw, "auto")) return try allocator.dupe(u8, "auto");
    if (std.mem.eql(u8, raw, "1/2")) return try allocator.dupe(u8, "50%");
    if (std.mem.eql(u8, raw, "1/3")) return try allocator.dupe(u8, "33.333333%");
    if (std.mem.eql(u8, raw, "2/3")) return try allocator.dupe(u8, "66.666667%");
    if (std.mem.eql(u8, raw, "1/4")) return try allocator.dupe(u8, "25%");
    if (std.mem.eql(u8, raw, "3/4")) return try allocator.dupe(u8, "75%");
    return resolveSpacingVal(allocator, raw);
}

fn resolveColorVal(raw: []const u8): ([]const u8)? {
    if (raw.len >= 3 and raw[0] == '[' and raw[raw.len - 1] == ']') return raw[1 .. raw.len - 1];
    if (std.mem.eql(u8, raw, "white")) return "#ffffff";
    if (std.mem.eql(u8, raw, "black")) return "#000000";
    if (std.mem.eql(u8, raw, "transparent")) return "transparent";
    if (std.mem.eql(u8, raw, "gray-100")) return "#f3f4f6";
    if (std.mem.eql(u8, raw, "gray-200")) return "#e5e7eb";
    if (std.mem.eql(u8, raw, "gray-500")) return "#6b7280";
    if (std.mem.eql(u8, raw, "gray-700")) return "#374151";
    if (std.mem.eql(u8, raw, "gray-900")) return "#111827";
    if (std.mem.eql(u8, raw, "blue-500")) return "#3b82f6";
    if (std.mem.eql(u8, raw, "blue-600")) return "#2563eb";
    if (std.mem.eql(u8, raw, "red-500")) return "#ef4444";
    if (std.mem.eql(u8, raw, "green-500")) return "#22c55e";
    if (std.mem.eql(u8, raw, "yellow-500")) return "#eab308";
    return null;
}

fn escapeCssClassSelector(allocator: std.mem.Allocator, cls: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < cls.len) {
        const c = cls[i];
        const needs_esc = c == ':' or c == '[' or c == ']' or c == '/' or c == '#' or c == '.' or c == '%' or c == '!';
        if (needs_esc) try out.append(allocator, '\\');
        try out.append(allocator, c);
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

fn findVariantColon(s: []const u8): usize? {
    let in_bracket = false;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '[') {
            in_bracket = true;
        } else if (s[i] == ']') {
            in_bracket = false;
        } else if (s[i] == ':' and !in_bracket) {
            return i;
        }
        i += 1;
    }
    return null;
}

fn listHas(items: []const []u8, target: []const u8): bool {
    let i: usize = 0;
    while (i < items.len) {
        if (std.mem.eql(u8, items[i], target)) return true;
        i += 1;
    }
    return false;
}

fn isDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] < '0' or s[i] > '9') return false;
        i += 1;
    }
    return true;
}

fn isWs(c: u8): bool {
    return c == ' ' or c == '\t' or c == '\r' or c == '\n';
}
