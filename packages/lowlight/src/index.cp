// Source: npm/lowlight@3.3.0 (https://github.com/wooorm/lowlight, MIT) | Upstream LOC: 896 -> CP LOC: 923 (103.0%)
const std = @import("std");
import { strEq, eqIgnoreCase, isSpace, isAlpha, isDigit } from "cap:ascii";
import {
    tokenize,
    Token,
    TOK_PLAIN,
    TOK_KEYWORD,
    TOK_STRING,
    TOK_NUMBER,
    TOK_COMMENT,
    TOK_OPERATOR,
    TOK_TYPE,
    TOK_PUNCT,
    LANG_CODE,
    LANG_JSON,
    LANG_SQL,
} from "highlight.js";
export { ALL_LANGUAGES } from "./all.cp";
export { COMMON_LANGUAGES } from "./common.cp";
export { HastNodeType, HastData, HastNode, HastEmitter } from "./hast_emitter.cp";
import { ALL_LANGUAGES } from "./all.cp";
import { COMMON_LANGUAGES } from "./common.cp";
import { HastNode, HastEmitter } from "./hast_emitter.cp";

pub const DEFAULT_PREFIX: []const u8 = "hljs-";

pub const LowlightError = error{
    UnknownLanguage,
    OutOfMemory,
};

pub struct HighlightOptions {
    prefix: []const u8 = DEFAULT_PREFIX,
}

pub struct AutoOptions {
    prefix: []const u8 = DEFAULT_PREFIX,
    subset: ([]const []const u8)? = null,
}

pub enum GrammarKind {
    Code,
    Json,
    Sql,
    Css,
    Xml,
    Diff,
    Yaml,
    Markdown,
    Plaintext,
}

struct AliasEntry {
    alias: []const u8,
    target: []const u8,
}

struct DefaultAlias {
    alias: []const u8,
    target: []const u8,
}

const BUILTIN_ALIASES: [18]DefaultAlias = [
    DefaultAlias{ alias: "js", target: "javascript" },
    DefaultAlias{ alias: "jsx", target: "javascript" },
    DefaultAlias{ alias: "mjs", target: "javascript" },
    DefaultAlias{ alias: "cjs", target: "javascript" },
    DefaultAlias{ alias: "ts", target: "typescript" },
    DefaultAlias{ alias: "tsx", target: "typescript" },
    DefaultAlias{ alias: "py", target: "python" },
    DefaultAlias{ alias: "rb", target: "ruby" },
    DefaultAlias{ alias: "rs", target: "rust" },
    DefaultAlias{ alias: "sh", target: "bash" },
    DefaultAlias{ alias: "zsh", target: "bash" },
    DefaultAlias{ alias: "html", target: "xml" },
    DefaultAlias{ alias: "svg", target: "xml" },
    DefaultAlias{ alias: "xhtml", target: "xml" },
    DefaultAlias{ alias: "yml", target: "yaml" },
    DefaultAlias{ alias: "md", target: "markdown" },
    DefaultAlias{ alias: "cs", target: "csharp" },
    DefaultAlias{ alias: "txt", target: "plaintext" },
];

fn classifyGrammar(lang: []const u8): GrammarKind {
    if (strEq(lang, "json")) return .Json;
    if (strEq(lang, "sql") or strEq(lang, "pgsql")) return .Sql;
    if (strEq(lang, "css") or strEq(lang, "scss") or strEq(lang, "less")) return .Css;
    if (strEq(lang, "xml") or strEq(lang, "html") or strEq(lang, "svg")) return .Xml;
    if (strEq(lang, "diff") or strEq(lang, "patch")) return .Diff;
    if (strEq(lang, "yaml") or strEq(lang, "yml")) return .Yaml;
    if (strEq(lang, "markdown") or strEq(lang, "md")) return .Markdown;
    if (strEq(lang, "plaintext") or strEq(lang, "txt")) return .Plaintext;
    return .Code;
}

fn scopeForTokenKind(kind: u8): ([]const u8)? {
    if (kind == TOK_KEYWORD) return "keyword";
    if (kind == TOK_STRING) return "string";
    if (kind == TOK_NUMBER) return "number";
    if (kind == TOK_COMMENT) return "comment";
    if (kind == TOK_OPERATOR) return "operator";
    if (kind == TOK_TYPE) return "type";
    if (kind == TOK_PUNCT) return "punctuation";
    return null;
}

fn highlightCss(emitter: *HastEmitter, src: []const u8): !usize {
    let relevance: usize = 0;
    let i: usize = 0;
    let in_block = false;
    while (i < src.len) {
        const c = src[i];
        if (c == '{') {
            in_block = true;
            try emitter.addText("{");
            i += 1;
            continue;
        }
        if (c == '}') {
            in_block = false;
            try emitter.addText("}");
            i += 1;
            continue;
        }
        if (c == '/' and i + 1 < src.len and src[i + 1] == '*') {
            const start = i;
            i += 2;
            while (i + 1 < src.len and !(src[i] == '*' and src[i + 1] == '/')) i += 1;
            if (i + 1 < src.len) i += 2;
            try emitter.startScope("comment");
            try emitter.addText(src[start..i]);
            emitter.endScope();
            continue;
        }
        if (isAlpha(c) or c == '.' or c == '#' or c == '-') {
            const start = i;
            while (i < src.len and (isAlpha(src[i]) or isDigit(src[i]) or src[i] == '-' or src[i] == '_' or src[i] == '.' or src[i] == '#')) {
                i += 1;
            }
            const word = src[start..i];
            if (!in_block) {
                const scope: []const u8 = if (word[0] == '.') "selector-class" else if (word[0] == '#') "selector-id" else "selector-tag";
                try emitter.startScope(scope);
                try emitter.addText(word);
                emitter.endScope();
                relevance += 1;
            } else {
                let look = i;
                while (look < src.len and isSpace(src[look])) look += 1;
                if (look < src.len and src[look] == ':') {
                    try emitter.startScope("attribute");
                    try emitter.addText(word);
                    emitter.endScope();
                    relevance += 2;
                } else {
                    try emitter.addText(word);
                }
            }
            continue;
        }
        try emitter.addText(src[i .. i + 1]);
        i += 1;
    }
    return relevance;
}

fn highlightXml(emitter: *HastEmitter, src: []const u8): !usize {
    let relevance: usize = 0;
    let i: usize = 0;
    while (i < src.len) {
        if (src[i] == '<') {
            if (i + 3 < src.len and strEq(src[i .. i + 4], "<!--")) {
                const start = i;
                i += 4;
                while (i + 2 < src.len and !strEq(src[i .. i + 3], "-->")) i += 1;
                if (i + 2 < src.len) i += 3;
                try emitter.startScope("comment");
                try emitter.addText(src[start..i]);
                emitter.endScope();
                relevance += 2;
                continue;
            }
            const start = i;
            try emitter.startScope("tag");
            try emitter.addText("<");
            i += 1;
            if (i < src.len and src[i] == '/') {
                try emitter.addText("/");
                i += 1;
            }
            const name_start = i;
            while (i < src.len and (isAlpha(src[i]) or isDigit(src[i]) or src[i] == '-' or src[i] == ':')) i += 1;
            if (i > name_start) {
                try emitter.startScope("name");
                try emitter.addText(src[name_start..i]);
                emitter.endScope();
                relevance += 2;
            }
            while (i < src.len and src[i] != '>') {
                if (src[i] == '"' or src[i] == '\'') {
                    const q = src[i];
                    const qs = i;
                    i += 1;
                    while (i < src.len and src[i] != q) i += 1;
                    if (i < src.len) i += 1;
                    try emitter.startScope("string");
                    try emitter.addText(src[qs..i]);
                    emitter.endScope();
                } else if (isAlpha(src[i])) {
                    const attr_start = i;
                    while (i < src.len and (isAlpha(src[i]) or isDigit(src[i]) or src[i] == '-')) i += 1;
                    try emitter.startScope("attr");
                    try emitter.addText(src[attr_start..i]);
                    emitter.endScope();
                } else {
                    try emitter.addText(src[i .. i + 1]);
                    i += 1;
                }
            }
            if (i < src.len and src[i] == '>') {
                try emitter.addText(">");
                i += 1;
            }
            emitter.endScope();
            if (i == start) i += 1;
            continue;
        }
        const t_start = i;
        while (i < src.len and src[i] != '<') i += 1;
        try emitter.addText(src[t_start..i]);
    }
    return relevance;
}

fn highlightDiff(emitter: *HastEmitter, src: []const u8): !usize {
    let relevance: usize = 0;
    let it = std.mem.splitScalar(u8, src, '\n');
    let first = true;
    while (line := it.next()) {
        if (!first) try emitter.addText("\n");
        first = false;
        if (line.len > 0 and line[0] == '+') {
            try emitter.startScope("addition");
            try emitter.addText(line);
            emitter.endScope();
            relevance += 2;
        } else if (line.len > 0 and line[0] == '-') {
            try emitter.startScope("deletion");
            try emitter.addText(line);
            emitter.endScope();
            relevance += 2;
        } else if (std.mem.startsWith(u8, line, "@@")) {
            try emitter.startScope("meta");
            try emitter.addText(line);
            emitter.endScope();
            relevance += 3;
        } else {
            try emitter.addText(line);
        }
    }
    return relevance;
}

fn highlightYaml(emitter: *HastEmitter, src: []const u8): !usize {
    let relevance: usize = 0;
    let it = std.mem.splitScalar(u8, src, '\n');
    let first = true;
    while (line := it.next()) {
        if (!first) try emitter.addText("\n");
        first = false;
        const trimmed = std.mem.trimStart(u8, line, " \t");
        if (trimmed.len > 0 and trimmed[0] == '#') {
            try emitter.startScope("comment");
            try emitter.addText(line);
            emitter.endScope();
            continue;
        }
        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
            if (colon > 0) {
                try emitter.startScope("attr");
                try emitter.addText(line[0..colon]);
                emitter.endScope();
                try emitter.addText(line[colon..]);
                relevance += 2;
                continue;
            }
        }
        try emitter.addText(line);
    }
    return relevance;
}

fn highlightMarkdown(emitter: *HastEmitter, src: []const u8): !usize {
    let relevance: usize = 0;
    let it = std.mem.splitScalar(u8, src, '\n');
    let first = true;
    while (line := it.next()) {
        if (!first) try emitter.addText("\n");
        first = false;
        if (line.len > 0 and line[0] == '#') {
            try emitter.startScope("section");
            try emitter.addText(line);
            emitter.endScope();
            relevance += 2;
        } else {
            try emitter.addText(line);
        }
    }
    return relevance;
}

fn highlightWithHljs(emitter: *HastEmitter, src: []const u8, lang_code: u8): !usize {
    let tok_buf: [2048]Token = undefined;
    const count = tokenize(src, lang_code, &tok_buf);
    let relevance: usize = 0;
    for (i of 0..count) {
        const tok = tok_buf[i];
        const slice = src[tok.start .. tok.start + tok.len];
        if (scope := scopeForTokenKind(tok.kind)) {
            try emitter.startScope(scope);
            try emitter.addText(slice);
            emitter.endScope();
            if (tok.kind == TOK_KEYWORD) {
                relevance += 2;
            } else if (tok.kind == TOK_STRING or tok.kind == TOK_COMMENT or tok.kind == TOK_TYPE) {
                relevance += 1;
            }
        } else {
            try emitter.addText(slice);
        }
    }
    return relevance;
}

pub struct Lowlight {
    alloc: std.mem.Allocator,
    languages: std.ArrayList([]const u8),
    aliases: std.ArrayList(AliasEntry),

    pub static fn init(alloc: std.mem.Allocator, initial_grammars: ([]const []const u8)?): !Lowlight {
        let inst = Lowlight{
            alloc: alloc,
            languages: std.ArrayList([]const u8).empty,
            aliases: std.ArrayList(AliasEntry).empty,
        };
        errdefer inst.deinit();
        if (grammars := initial_grammars) {
            try inst.registerMany(grammars);
        }
        return inst;
    }

    pub fn deinit(*_) {
        _.languages.deinit(_.alloc);
        _.aliases.deinit(_.alloc);
    }

    /// Register a single language grammar by name.
    pub fn register(*_, name: []const u8): !void {
        for (i of 0.._.languages.items.len) {
            if (strEq(_.languages.items[i], name)) return;
        }
        try _.languages.append(_.alloc, name);
        for (i of 0..BUILTIN_ALIASES.len) {
            if (strEq(BUILTIN_ALIASES[i].target, name)) {
                try _.registerAlias(name, BUILTIN_ALIASES[i].alias);
            }
        }
    }

    /// Register multiple language grammars.
    pub fn registerMany(*_, names: []const []const u8): !void {
        for (i of 0..names.len) {
            try _.register(names[i]);
        }
    }

    /// Register an alias for a language name.
    pub fn registerAlias(*_, language: []const u8, alias: []const u8): !void {
        for (i of 0.._.aliases.items.len) {
            if (strEq(_.aliases.items[i].alias, alias)) {
                _.aliases.items[i].target = language;
                return;
            }
        }
        try _.aliases.append(_.alloc, AliasEntry{ alias: alias, target: language });
    }

    /// Register multiple aliases for a single language.
    pub fn registerAliases(*_, language: []const u8, alias_list: []const []const u8): !void {
        for (i of 0..alias_list.len) {
            try _.registerAlias(language, alias_list[i]);
        }
    }

    fn resolveLanguage(alias_or_name: []const u8): ([]const u8)? {
        for (i of 0.._.languages.items.len) {
            if (eqIgnoreCase(_.languages.items[i], alias_or_name)) {
                return _.languages.items[i];
            }
        }
        for (i of 0.._.aliases.items.len) {
            if (eqIgnoreCase(_.aliases.items[i].alias, alias_or_name)) {
                const target = _.aliases.items[i].target;
                for (j of 0.._.languages.items.len) {
                    if (strEq(_.languages.items[j], target)) return target;
                }
            }
        }
        return null;
    }

    /// Check whether a language name or alias is registered.
    pub fn registered(alias_or_name: []const u8): bool {
        return _.resolveLanguage(alias_or_name) != null;
    }

    /// Return slice of registered canonical language names.
    pub fn listLanguages(): []const []const u8 {
        return _.languages.items;
    }

    /// Highlight `value` as `language`, returning a HAST Root node.
    pub fn highlight(language: []const u8, value: []const u8, options: HighlightOptions): !*HastNode {
        const canonical = _.resolveLanguage(language) orelse return error.UnknownLanguage;
        let emitter = try HastEmitter.init(_.alloc, options.prefix);
        defer emitter.deinit();
        errdefer {
            emitter.root.deinit(_.alloc);
            unsafe { _.alloc.destroy(emitter.root); }
        }

        const kind = classifyGrammar(canonical);
        let relevance: usize = 0;
        switch (kind) {
            .Json => { relevance = try highlightWithHljs(&emitter, value, LANG_JSON); },
            .Sql => { relevance = try highlightWithHljs(&emitter, value, LANG_SQL); },
            .Css => { relevance = try highlightCss(&emitter, value); },
            .Xml => { relevance = try highlightXml(&emitter, value); },
            .Diff => { relevance = try highlightDiff(&emitter, value); },
            .Yaml => { relevance = try highlightYaml(&emitter, value); },
            .Markdown => { relevance = try highlightMarkdown(&emitter, value); },
            .Plaintext => {
                try emitter.addText(value);
                relevance = 0;
            },
            .Code => { relevance = try highlightWithHljs(&emitter, value, LANG_CODE); },
        }

        emitter.root.data.language = canonical;
        emitter.root.data.relevance = relevance;
        return emitter.root;
    }

    /// Highlight `value` by automatically guessing its language from registered languages (or `options.subset`).
    pub fn highlightAuto(value: []const u8, options: AutoOptions): !*HastNode {
        const candidates = options.subset ?? _.languages.items;
        let best_relevance: usize = 0;
        let best_lang: ([]const u8)? = null;

        for (i of 0..candidates.len) {
            const name = candidates[i];
            if (!_.registered(name)) continue;
            let probe = try _.highlight(name, value, HighlightOptions{ prefix: options.prefix });
            const rel = probe.data.relevance;
            probe.free(_.alloc);
            if (rel > best_relevance) {
                best_relevance = rel;
                best_lang = name;
            }
        }

        if (winner_lang := best_lang) {
            return _.highlight(winner_lang, value, HighlightOptions{ prefix: options.prefix });
        }
        let empty_root = try unsafe { _.alloc.create(HastNode) };
        empty_root.* = HastNode{ node_type: .Root };
        return empty_root;
    }
}

/// Create a new `Lowlight` instance with optional initial language grammars.
pub fn createLowlight(alloc: std.mem.Allocator, grammars: ([]const []const u8)?): !Lowlight {
    return Lowlight.init(alloc, grammars);
}
