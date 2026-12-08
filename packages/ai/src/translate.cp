// Translation API & ISO 639-1 / BCP-47 Language Code Helpers
// (1:1 port of ai@7.1.1 src/translate/*).

import { AIError } from "./errors.cp";
import { LanguageModelV2, LanguageModelUsage, CallWarning, CallSettings, addLanguageModelUsage } from "./types.cp";
import { generateText, GenerateTextOptions } from "./generate_text.cp";
import { eqlIgnoreCase, trimWhitespace } from "./util.cp";
import { AbortSignal } from "./retry.cp";
const std = @import("std");

pub struct LanguageEntry {
    code: string,
    name: string,
}

pub const KNOWN_LANGUAGES: []const LanguageEntry = &.{
    LanguageEntry{ code: "en", name: "English" },
    LanguageEntry{ code: "zh", name: "Chinese" },
    LanguageEntry{ code: "zh-CN", name: "Chinese (Simplified)" },
    LanguageEntry{ code: "zh-TW", name: "Chinese (Traditional)" },
    LanguageEntry{ code: "es", name: "Spanish" },
    LanguageEntry{ code: "fr", name: "French" },
    LanguageEntry{ code: "de", name: "German" },
    LanguageEntry{ code: "ja", name: "Japanese" },
    LanguageEntry{ code: "ko", name: "Korean" },
    LanguageEntry{ code: "pt", name: "Portuguese" },
    LanguageEntry{ code: "ru", name: "Russian" },
    LanguageEntry{ code: "ar", name: "Arabic" },
    LanguageEntry{ code: "hi", name: "Hindi" },
    LanguageEntry{ code: "it", name: "Italian" },
    LanguageEntry{ code: "nl", name: "Dutch" },
    LanguageEntry{ code: "pl", name: "Polish" },
    LanguageEntry{ code: "tr", name: "Turkish" },
    LanguageEntry{ code: "vi", name: "Vietnamese" },
    LanguageEntry{ code: "th", name: "Thai" },
    LanguageEntry{ code: "sv", name: "Swedish" },
    LanguageEntry{ code: "uk", name: "Ukrainian" },
    LanguageEntry{ code: "id", name: "Indonesian" },
};

pub fn getLanguageName(code: string): string? {
    for (entry of KNOWN_LANGUAGES) {
        if (eqlIgnoreCase(entry.code, code)) return entry.name;
    }
    return null;
}

pub fn isValidLanguageCode(code: string): bool {
    let trimmed = trimWhitespace(code);
    if (trimmed.len < 2 || trimmed.len > 15) return false;
    for (c of trimmed) {
        let ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        if (!ok) return false;
    }
    return true;
}

pub struct GlossaryEntry {
    source_term: string,
    target_term: string,
}

pub struct TranslateOptions {
    model: LanguageModelV2,
    text: string,
    source_language: string = "",
    target_language: string,
    tone: string = "",
    context: string = "",
    glossary: []const GlossaryEntry = [],
    settings: CallSettings = CallSettings{},
    abort_signal: AbortSignal? = null,
}

pub struct TranslateResult {
    text: string = "",
    source_language: string = "",
    target_language: string = "",
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    warnings: []const CallWarning = [],
    err_info: AIError? = null,
}

pub fn translate(allocator: std.mem.Allocator, opts: TranslateOptions): !TranslateResult {
    let sys_buf = std.ArrayListUnmanaged(u8).empty;
    errdefer sys_buf.deinit(allocator);

    let target_name = getLanguageName(opts.target_language) orelse opts.target_language;
    try sys_buf.appendSlice(allocator, "You are a professional translator. Translate the user text into ");
    try sys_buf.appendSlice(allocator, target_name);
    if (opts.source_language.len > 0) {
        let src_name = getLanguageName(opts.source_language) orelse opts.source_language;
        try sys_buf.appendSlice(allocator, " from ");
        try sys_buf.appendSlice(allocator, src_name);
    }
    try sys_buf.appendSlice(allocator, ". Output ONLY the translated text with no extra commentary.");
    if (opts.tone.len > 0) {
        try sys_buf.appendSlice(allocator, " Tone: ");
        try sys_buf.appendSlice(allocator, opts.tone);
        try sys_buf.append(allocator, '.');
    }
    if (opts.context.len > 0) {
        try sys_buf.appendSlice(allocator, " Context: ");
        try sys_buf.appendSlice(allocator, opts.context);
    }
    if (opts.glossary.len > 0) {
        try sys_buf.appendSlice(allocator, "\nGlossary:\n");
        for (g of opts.glossary) {
            try sys_buf.appendSlice(allocator, "- ");
            try sys_buf.appendSlice(allocator, g.source_term);
            try sys_buf.appendSlice(allocator, " => ");
            try sys_buf.appendSlice(allocator, g.target_term);
            try sys_buf.append(allocator, '\n');
        }
    }

    let sys_prompt = try sys_buf.toOwnedSlice(allocator);
    let gen = try generateText(allocator, GenerateTextOptions{
        model: opts.model,
        system: sys_prompt,
        prompt: opts.text,
        settings: opts.settings,
        abort_signal: opts.abort_signal,
    });
    if (ei := gen.err_info) {
        return TranslateResult{
            source_language: opts.source_language,
            target_language: opts.target_language,
            err_info: ei,
        };
    }
    return TranslateResult{
        text: trimWhitespace(gen.text),
        source_language: opts.source_language,
        target_language: opts.target_language,
        usage: gen.total_usage,
        warnings: gen.warnings,
    };
}

pub struct TranslateManyResult {
    texts: []const string = [],
    target_language: string = "",
    usage: LanguageModelUsage = LanguageModelUsage.zero(),
    err_info: AIError? = null,
}

pub fn translateMany(
    allocator: std.mem.Allocator,
    model: LanguageModelV2,
    texts: []const string,
    source_language: string,
    target_language: string
): !TranslateManyResult {
    let out = try allocator.alloc(string, texts.len);
    let total_usage = LanguageModelUsage.zero();
    let i: usize = 0;
    while (i < texts.len) {
        let r = try translate(allocator, TranslateOptions{
            model: model,
            text: texts[i],
            source_language: source_language,
            target_language: target_language,
        });
        if (ei := r.err_info) {
            return TranslateManyResult{
                texts: out[0..i],
                target_language: target_language,
                usage: total_usage,
                err_info: ei,
            };
        }
        out[i] = r.text;
        total_usage = addLanguageModelUsage(total_usage, r.usage);
        i += 1;
    }
    return TranslateManyResult{
        texts: out,
        target_language: target_language,
        usage: total_usage,
    };
}
