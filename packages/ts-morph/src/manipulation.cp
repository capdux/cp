// AST text manipulation, formatting, organizeImports, fixMissingImports, and token-aware symbol renaming.
import { strEq, isSpace } from "cap:ascii";
import {
    SyntaxKind, IndentationText, NewLineKind, QuoteKind, isIdentifierOrKeyword,
} from "./syntax_kind.cp";
import { TsMorphErr } from "./errors.cp";
import { CodeBlockWriter, CodeBlockWriterOptions } from "./code_writer.cp";
import { Scanner, Token } from "./scanner.cp";
import { AstTree, Node } from "./ast_node.cp";
import { parseSourceFile } from "./parser.cp";
import { ImportDeclaration, stripQuotes } from "./ast_modules.cp";
import { ImportDeclarationStructure, ImportSpecifierStructure } from "./structures.cp";
const std = @import("std");

/// Manipulation settings mirroring ts-morph `ManipulationSettingsContainer`.
pub struct ManipulationSettings {
    indentation_text: IndentationText = .FourSpaces,
    new_line_kind: NewLineKind = .LineFeed,
    quote_kind: QuoteKind = .Double,
    use_prefix_and_suffix_text_for_rename: bool = false,
    use_trailing_commas: bool = false,
    insert_space_after_opening_and_before_closing_nonempty_braces: bool = true,

    pub fn getIndentationText(): string {
        return _.indentation_text.asStr();
    }

    pub fn getNewLineKindAsString(): string {
        return _.new_line_kind.asStr();
    }

    pub fn getQuoteKind(): QuoteKind {
        return _.quote_kind;
    }

    pub fn toWriterOptions(): CodeBlockWriterOptions {
        return CodeBlockWriterOptions.fromSettings(_.indentation_text, _.new_line_kind, _.quote_kind);
    }
}

/// Formatting options mirroring TypeScript / ts-morph `FormatCodeSettings`.
pub struct FormatCodeSettings {
    indent_size: usize = 4,
    convert_tabs_to_spaces: bool = true,
    new_line_character: string = "\n",
    trim_trailing_whitespace: bool = true,
    ensure_new_line_at_eof: bool = true,
    insert_space_after_comma_delimiter: bool = true,
    insert_space_after_semicolon_in_for_statements: bool = true,
    insert_space_before_and_after_binary_operators: bool = true,
    insert_space_after_keywords_in_control_flow_statements: bool = true,
    insert_space_after_opening_and_before_closing_nonempty_braces: bool = true,
    semicolons: bool = true,

    pub static fn fromManipulationSettings(ms: ManipulationSettings): FormatCodeSettings {
        return FormatCodeSettings{
            indent_size: ms.indentation_text.spaceCount(),
            convert_tabs_to_spaces: !ms.indentation_text.isTab(),
            new_line_character: ms.new_line_kind.asStr(),
            insert_space_after_opening_and_before_closing_nonempty_braces: ms.insert_space_after_opening_and_before_closing_nonempty_braces,
        };
    }
}

/// Half-open byte range `[start, end)` in source text.
pub struct TextRange {
    start: usize = 0,
    end: usize = 0,

    pub fn length(): usize {
        return if (_.end >= _.start) (_.end - _.start) else 0;
    }

    pub fn overlaps(other: TextRange): bool {
        return _.start < other.end and other.start < _.end;
    }
}

/// Atomic text replacement `[start, end) -> new_text`.
pub struct TextChange {
    start: usize = 0,
    end: usize = 0,
    new_text: string = "",
}

/// Apply a single text replacement `[start, end) -> replacement` to `source`.
pub fn replaceTextRange(alloc: std.mem.Allocator, source: string, start: usize, end: usize, replacement: string): []u8! {
    const s = if (start > source.len) source.len else start;
    const e = if (end > source.len) source.len else if (end < s) s else end;
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, source[0..s]);
    try out.appendSlice(alloc, replacement);
    try out.appendSlice(alloc, source[e..]);
    return try out.toOwnedSlice(alloc);
}

/// Insert `text` at byte offset `pos` in `source`.
pub fn insertTextAt(alloc: std.mem.Allocator, source: string, pos: usize, text: string): []u8! {
    return try replaceTextRange(alloc, source, pos, pos, text);
}

/// Remove byte range `[start, end)` from `source`.
pub fn removeTextRange(alloc: std.mem.Allocator, source: string, start: usize, end: usize): []u8! {
    return try replaceTextRange(alloc, source, start, end, "");
}

/// Apply multiple non-overlapping `TextChange`s to `source` (sorted descending by start offset).
pub fn applyTextChanges(alloc: std.mem.Allocator, source: string, changes: []const TextChange): []u8! {
    if (changes.len == 0) return try alloc.dupe(u8, source);

    let sorted = try alloc.dupe(TextChange, changes);
    defer alloc.free(sorted);

    // Insertion sort descending by `start`
    let i: usize = 1;
    while (i < sorted.len) : (i += 1) {
        const key = sorted[i];
        let j = i;
        while (j > 0 and sorted[j - 1].start < key.start) : (j -= 1) {
            sorted[j] = sorted[j - 1];
        }
        sorted[j] = key;
    }

    let current = try alloc.dupe(u8, source);
    errdefer alloc.free(current);

    for (chg of sorted) {
        const next = try replaceTextRange(alloc, current, chg.start, chg.end, chg.new_text);
        alloc.free(current);
        current = next;
    }
    return current;
}

/// Remove a node's source range cleanly, collapsing surrounding empty line if the node occupied its own line(s).
pub fn removeNodeFromText(alloc: std.mem.Allocator, source: string, node: Node): []u8! {
    let start = node.getStart();
    let end = node.getEnd();

    // Expand start backwards across leading spaces/tabs on the same line
    let line_start = start;
    while (line_start > 0 and (source[line_start - 1] == ' ' or source[line_start - 1] == '\t')) {
        line_start -= 1;
    }
    const at_line_start = line_start == 0 or source[line_start - 1] == '\n' or source[line_start - 1] == '\r';

    // Expand end forwards across trailing spaces/tabs and a single newline
    let line_end = end;
    while (line_end < source.len and (source[line_end] == ' ' or source[line_end] == '\t')) {
        line_end += 1;
    }
    const at_line_end = line_end == source.len or source[line_end] == '\n' or source[line_end] == '\r';

    if (at_line_start and at_line_end) {
        start = line_start;
        end = line_end;
        if (end < source.len and source[end] == '\r') end += 1;
        if (end < source.len and source[end] == '\n') end += 1;
    }

    return try removeTextRange(alloc, source, start, end);
}

/// Insert a new member text cleanly inside a class/interface/enum/block node before its closing `}`.
pub fn insertInsideBlockNode(
    alloc: std.mem.Allocator,
    source: string,
    container: Node,
    member_text: string,
    settings: ManipulationSettings,
): []u8! {
    const end_pos = container.getEnd();
    if (end_pos == 0 or end_pos > source.len) {
        return try alloc.dupe(u8, source);
    }

    // Locate closing `}` of the container
    let close_pos = end_pos;
    while (close_pos > container.getStart()) {
        close_pos -= 1;
        if (source[close_pos] == '}') break;
    }
    if (source[close_pos] != '}') {
        return try alloc.dupe(u8, source);
    }

    const nl = settings.getNewLineKindAsString();
    const indent_unit = settings.getIndentationText();
    const base_indent = container.getIndentationText();

    let buf = std.ArrayListUnmanaged(u8).empty;
    defer buf.deinit(alloc);

    // Ensure preceding newline before inserted member
    let prev = close_pos;
    while (prev > 0 and (source[prev - 1] == ' ' or source[prev - 1] == '\t')) {
        prev -= 1;
    }
    if (prev > 0 and source[prev - 1] != '\n') {
        try buf.appendSlice(alloc, nl);
    }

    // Indent each line of `member_text`
    let it = std.mem.splitScalar(u8, member_text, '\n');
    while (raw_line := it.next()) {
        const line = std.mem.trimEnd(u8, raw_line, "\r");
        if (line.len > 0) {
            try buf.appendSlice(alloc, base_indent);
            try buf.appendSlice(alloc, indent_unit);
            try buf.appendSlice(alloc, line);
        }
        try buf.appendSlice(alloc, nl);
    }
    try buf.appendSlice(alloc, base_indent);

    return try replaceTextRange(alloc, source, prev, close_pos, buf.items);
}

/// Result of renaming a symbol across source text.
pub struct RenameResult {
    new_text: []u8,
    occurrences_renamed: usize = 0,
}

/// Token-aware symbol rename across `source` (skips string literals, comments, and keywords).
pub fn renameSymbolInText(
    alloc: std.mem.Allocator,
    source: string,
    old_name: string,
    new_name: string,
): RenameResult! {
    if (old_name.len == 0 or strEq(old_name, new_name)) {
        return RenameResult{
            new_text: try alloc.dupe(u8, source),
            occurrences_renamed: 0,
        };
    }

    let scanner = Scanner.init(source);
    let scan_res = try scanner.scanAll(alloc);
    defer scan_res.deinit(alloc);

    let changes = std.ArrayListUnmanaged(TextChange).empty;
    defer changes.deinit(alloc);

    for (tok of scan_res.tokens.items) {
        if (tok.kind == .Identifier) {
            const text = tok.getText(source);
            if (strEq(text, old_name)) {
                try changes.append(alloc, TextChange{
                    start: tok.start,
                    end: tok.end,
                    new_text: new_name,
                });
            }
        }
    }

    const updated = try applyTextChanges(alloc, source, changes.items);
    return RenameResult{
        new_text: updated,
        occurrences_renamed: changes.items.len,
    };
}

/// Format TypeScript source text according to `FormatCodeSettings`.
pub fn formatSourceText(alloc: std.mem.Allocator, source: string, settings: FormatCodeSettings): []u8! {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(alloc);

    const nl = if (settings.new_line_character.len > 0) settings.new_line_character else "\n";
    let indent_level: usize = 0;
    let in_block_comment = false;

    let it = std.mem.splitScalar(u8, source, '\n');
    let line_idx: usize = 0;
    while (raw_line := it.next()) {
        let line = std.mem.trimEnd(u8, raw_line, "\r");
        if (settings.trim_trailing_whitespace) {
            line = std.mem.trimEnd(u8, line, " \t");
        }
        const trimmed = std.mem.trimStart(u8, line, " \t");

        if (line_idx > 0) {
            try out.appendSlice(alloc, nl);
        }
        line_idx += 1;

        if (trimmed.len == 0) {
            continue;
        }

        // Decrease indent before closing brace/bracket/paren at start of line
        let leading_closes: usize = 0;
        let k: usize = 0;
        while (k < trimmed.len and (trimmed[k] == '}' or trimmed[k] == ']' or trimmed[k] == ')')) : (k += 1) {
            leading_closes += 1;
        }
        let effective_indent = if (indent_level >= leading_closes) (indent_level - leading_closes) else 0;

        // Handle case/default labels in switch blocks
        if (std.mem.startsWith(u8, trimmed, "case ") or std.mem.startsWith(u8, trimmed, "default:")) {
            if (effective_indent > 0) effective_indent -= 1;
        }

        // Write indentation
        let lvl: usize = 0;
        while (lvl < effective_indent) : (lvl += 1) {
            if (settings.convert_tabs_to_spaces) {
                let s: usize = 0;
                while (s < settings.indent_size) : (s += 1) {
                    try out.append(alloc, ' ');
                }
            } else {
                try out.append(alloc, '\t');
            }
        }
        if (in_block_comment and std.mem.startsWith(u8, trimmed, "*")) {
            try out.append(alloc, ' ');
        }
        try out.appendSlice(alloc, trimmed);

        // Update brace balance for next line (ignoring strings & comments)
        let in_str: u8 = 0;
        let escaped = false;
        let i: usize = 0;
        while (i < trimmed.len) : (i += 1) {
            const ch = trimmed[i];
            if (in_block_comment) {
                if (ch == '*' and i + 1 < trimmed.len and trimmed[i + 1] == '/') {
                    in_block_comment = false;
                    i += 1;
                }
                continue;
            }
            if (in_str != 0) {
                if (escaped) {
                    escaped = false;
                } else if (ch == '\\') {
                    escaped = true;
                } else if (ch == in_str) {
                    in_str = 0;
                }
                continue;
            }
            if (ch == '/' and i + 1 < trimmed.len and trimmed[i + 1] == '/') {
                break;
            }
            if (ch == '/' and i + 1 < trimmed.len and trimmed[i + 1] == '*') {
                in_block_comment = true;
                i += 1;
                continue;
            }
            if (ch == '\'' or ch == '"' or ch == '`') {
                in_str = ch;
                continue;
            }
            if (ch == '{' or ch == '[' or ch == '(') {
                indent_level += 1;
            } else if (ch == '}' or ch == ']' or ch == ')') {
                if (indent_level > 0) indent_level -= 1;
            }
        }
    }

    if (settings.ensure_new_line_at_eof and out.items.len > 0 and !std.mem.endsWith(u8, out.items, nl)) {
        try out.appendSlice(alloc, nl);
    }

    return try out.toOwnedSlice(alloc);
}

/// Internal merged import group used by `organizeImportsInText`.
struct OrganizedImportGroup {
    module_specifier: string,
    is_type_only: bool = false,
    is_relative: bool = false,
    default_import: string = "",
    namespace_import: string = "",
    named: std.ArrayListUnmanaged(ImportSpecifierStructure) = std.ArrayListUnmanaged(ImportSpecifierStructure).empty,
    is_side_effect: bool = false,

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.named.deinit(alloc);
    }
}

/// Organize imports in TypeScript source text:
/// - Merges duplicate imports from the same module specifier
/// - Removes unused named/default/namespace imports
/// - Sorts named specifiers alphabetically
/// - Orders external package imports before relative `./` / `../` imports
pub fn organizeImportsInText(
    alloc: std.mem.Allocator,
    source: string,
    settings: ManipulationSettings,
): []u8! {
    let tree = try parseSourceFile(alloc, source);
    defer tree.deinit();

    const root = tree.getRootNode() orelse return try alloc.dupe(u8, source);
    const children = root.getChildIds();

    let import_ranges = std.ArrayListUnmanaged(TextRange).empty;
    defer import_ranges.deinit(alloc);
    let groups = std.ArrayListUnmanaged(OrganizedImportGroup).empty;
    defer {
        let gi: usize = 0;
        while (gi < groups.items.len) : (gi += 1) {
            groups.items[gi].deinit(alloc);
        }
        groups.deinit(alloc);
    }

    let first_import_start: usize = source.len;
    for (cid of children) {
        const n = Node{ tree: &tree, id: cid };
        if (n.getKind() != .ImportDeclaration) continue;
        if (n.getStart() < first_import_start) first_import_start = n.getStart();
        try import_ranges.append(alloc, TextRange{ start: n.getStart(), end: n.getEnd() });

        const imp = ImportDeclaration{ node: n };
        const spec = imp.getModuleSpecifierValue();
        const is_rel = imp.isModuleSpecifierRelative();
        const is_type_only = imp.isTypeOnly();

        // Find existing group for same module & type-only flag
        let found_idx: usize? = null;
        if (!imp.isSideEffectOnly()) {
            let gi: usize = 0;
            while (gi < groups.items.len) : (gi += 1) {
                const g = groups.items[gi];
                if (!g.is_side_effect and strEq(g.module_specifier, spec) and g.is_type_only == is_type_only) {
                    found_idx = gi;
                    break;
                }
            }
        }

        let target_idx: usize = 0;
        if (idx := found_idx) {
            target_idx = idx;
        } else {
            try groups.append(alloc, OrganizedImportGroup{
                module_specifier: spec,
                is_type_only: is_type_only,
                is_relative: is_rel,
                is_side_effect: imp.isSideEffectOnly(),
            });
            target_idx = groups.items.len - 1;
        }

        if (def_name := imp.getDefaultImportName()) {
            groups.items[target_idx].default_import = def_name;
        }
        if (ns_name := imp.getNamespaceImportName()) {
            groups.items[target_idx].namespace_import = ns_name;
        }
        const named_list = try imp.getNamedImports(alloc);
        defer alloc.free(named_list);
        for (sp of named_list) {
            const sp_name = sp.getName();
            const sp_alias = sp.getAlias() orelse "";
            let dup = false;
            for (existing of groups.items[target_idx].named.items) {
                if (strEq(existing.name, sp_name) and strEq(existing.alias, sp_alias)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                try groups.items[target_idx].named.append(alloc, ImportSpecifierStructure{
                    name: sp_name,
                    alias: sp_alias,
                    is_type_only: sp.isTypeOnly(),
                });
            }
        }
    }

    if (import_ranges.items.len == 0) {
        return try alloc.dupe(u8, source);
    }

    // Build body without original import statements
    let rest_buf = std.ArrayListUnmanaged(u8).empty;
    defer rest_buf.deinit(alloc);
    let cursor: usize = 0;
    for (r of import_ranges.items) {
        if (r.start > cursor) {
            try rest_buf.appendSlice(alloc, source[cursor..r.start]);
        }
        let next_pos = r.end;
        while (next_pos < source.len and (source[next_pos] == ' ' or source[next_pos] == '\t')) next_pos += 1;
        if (next_pos < source.len and source[next_pos] == '\r') next_pos += 1;
        if (next_pos < source.len and source[next_pos] == '\n') next_pos += 1;
        cursor = next_pos;
    }
    if (cursor < source.len) {
        try rest_buf.appendSlice(alloc, source[cursor..]);
    }
    const rest_text = std.mem.trimStart(u8, rest_buf.items, "\r\n");

    // Scan remaining code to collect all referenced identifier names
    let scanner = Scanner.init(rest_text);
    let rest_scan = try scanner.scanAll(alloc);
    defer rest_scan.deinit(alloc);

    // Filter unused imports and sort named specifiers alphabetically
    let gi: usize = 0;
    while (gi < groups.items.len) : (gi += 1) {
        let g = &groups.items[gi];
        if (g.is_side_effect) continue;
        if (g.default_import.len > 0 and !identifierUsedInTokens(rest_text, rest_scan.tokens.items, g.default_import)) {
            g.default_import = "";
        }
        if (g.namespace_import.len > 0 and !identifierUsedInTokens(rest_text, rest_scan.tokens.items, g.namespace_import)) {
            g.namespace_import = "";
        }
        let ni: usize = 0;
        while (ni < g.named.items.len) {
            const local = if (g.named.items[ni].alias.len > 0) g.named.items[ni].alias else g.named.items[ni].name;
            if (!identifierUsedInTokens(rest_text, rest_scan.tokens.items, local)) {
                * = g.named.orderedRemove(ni);
            } else {
                ni += 1;
            }
        }
        // Sort named imports alphabetically by name
        let a: usize = 1;
        while (a < g.named.items.len) : (a += 1) {
            const key = g.named.items[a];
            let b = a;
            while (b > 0 and std.mem.order(u8, g.named.items[b - 1].name, key.name) == .gt) : (b -= 1) {
                g.named.items[b] = g.named.items[b - 1];
            }
            g.named.items[b] = key;
        }
    }

    // Sort groups: external before relative, then alphabetically by module_specifier
    let a: usize = 1;
    while (a < groups.items.len) : (a += 1) {
        const key = groups.items[a];
        let b = a;
        while (b > 0 and compareImportGroups(groups.items[b - 1], key) == .gt) : (b -= 1) {
            groups.items[b] = groups.items[b - 1];
        }
        groups.items[b] = key;
    }

    // Emit organized imports using CodeBlockWriter
    let writer = CodeBlockWriter.init(alloc, settings.toWriterOptions());
    defer writer.deinit();

    let wrote_any = false;
    for (g of groups.items) {
        if (!g.is_side_effect and g.default_import.len == 0 and g.namespace_import.len == 0 and g.named.items.len == 0) {
            continue;
        }
        const imp_struct = ImportDeclarationStructure{
            is_type_only: g.is_type_only,
            default_import: g.default_import,
            namespace_import: g.namespace_import,
            named_imports: g.named.items,
            module_specifier: g.module_specifier,
        };
        try imp_struct.write(&writer);
        try writer.newLine();
        wrote_any = true;
    }

    if (wrote_any and rest_text.len > 0) {
        try writer.newLine();
    }
    try writer.write(rest_text);
    return try writer.toOwnedSlice();
}

fn identifierUsedInTokens(source: string, tokens: []const Token, name: string): bool {
    for (tok of tokens) {
        if (tok.kind == .Identifier and strEq(tok.getText(source), name)) {
            return true;
        }
    }
    return false;
}

fn compareImportGroups(a: OrganizedImportGroup, b: OrganizedImportGroup): std.math.Order {
    if (a.is_relative != b.is_relative) {
        return if (!a.is_relative and b.is_relative) .lt else .gt;
    }
    return std.mem.order(u8, a.module_specifier, b.module_specifier);
}
