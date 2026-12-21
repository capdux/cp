// Production Retrieval-Augmented Generation (RAG) Pipeline for ai@7.1.1
// Implements Document Ingestion & Metadata Enrichment, Hierarchical Parent-Child
// Chunking, Contextual Retrieval Header Injection, HyDE & Multi-Query Expansion,
// Token-Budgeted Context Window Packing with Deduplication & [1]/[2] Citations,
// and Grounded Citation Extraction & Verification.

import { strEq } from "cap:ascii";
import { JSONValue, JSONEntry, stringifyJson } from "./types.cp";
import {
    fnv1aHash64,
    currentTimeMs,
    trimWhitespace,
    startsWith,
    endsWith,
    containsStr,
    toLowerAlloc,
    eqlIgnoreCase,
    appendEscapedJsonString,
} from "./util.cp";
import { cosineSimilarity } from "./embed.cp";
import {
    Bm25Index,
    Bm25Document,
    InMemoryVectorStore,
    VectorRecord,
    VectorSearchHit,
    VectorQueryOptions,
    MetadataFilter,
    tokenizeForBm25,
    hybridFuseSearchHits,
    splitTextRecursive,
    TextSplitOptions,
} from "./embedding_index.cp";
import { TokenizerEncoding, countTokens } from "./tokenizer.cp";
const std = @import("std");

// ============================================================================
// Document Ingestion, Statistics & Metadata Enrichment
// ============================================================================

pub struct RagMetadataField {
    key: string,
    value: string,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { allocator.free(_.key); }
        if (_.value.len > 0) unsafe { allocator.free(_.value); }
    }
}

pub struct RagDocument {
    doc_id: string,
    title: string = "",
    source_url: string = "",
    content: string,
    content_type: string = "text/plain",
    author: string = "",
    created_at_ms: i64 = 0,
    content_hash: u64 = 0,
    token_count: u64 = 0,
    word_count: usize = 0,
    char_count: usize = 0,
    metadata: []RagMetadataField = [],

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.doc_id.len > 0) unsafe { allocator.free(_.doc_id); }
        if (_.title.len > 0) unsafe { allocator.free(_.title); }
        if (_.source_url.len > 0) unsafe { allocator.free(_.source_url); }
        if (_.content.len > 0) unsafe { allocator.free(_.content); }
        if (_.content_type.len > 0) unsafe { allocator.free(_.content_type); }
        if (_.author.len > 0) unsafe { allocator.free(_.author); }
        let i: usize = 0;
        while (i < _.metadata.len) {
            _.metadata[i].deinit(allocator);
            i += 1;
        }
        if (_.metadata.len > 0) unsafe { allocator.free(_.metadata); }
    }

    pub fn getMeta(key: string): string? {
        for (m of _.metadata) {
            if (strEq(m.key, key)) return m.value;
        }
        return null;
    }
}

pub enum RagChunkLevel {
    Parent,
    Child,
    Summary,
}

pub struct RagChunk {
    chunk_id: string,
    doc_id: string,
    parent_id: string = "",
    section_heading: string = "",
    chunk_index: usize = 0,
    total_siblings: usize = 0,
    level: RagChunkLevel = .Child,
    raw_text: string,
    contextual_header: string = "",
    enriched_text: string = "",
    start_offset: usize = 0,
    end_offset: usize = 0,
    token_count: u64 = 0,
    content_hash: u64 = 0,
    title: string = "",
    source_url: string = "",

    pub fn effectiveText(): string {
        if (_.enriched_text.len > 0) return _.enriched_text;
        return _.raw_text;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.chunk_id.len > 0) unsafe { allocator.free(_.chunk_id); }
        if (_.doc_id.len > 0) unsafe { allocator.free(_.doc_id); }
        if (_.parent_id.len > 0) unsafe { allocator.free(_.parent_id); }
        if (_.section_heading.len > 0) unsafe { allocator.free(_.section_heading); }
        if (_.raw_text.len > 0) unsafe { allocator.free(_.raw_text); }
        if (_.contextual_header.len > 0) unsafe { allocator.free(_.contextual_header); }
        if (_.enriched_text.len > 0) unsafe { allocator.free(_.enriched_text); }
        if (_.title.len > 0) unsafe { allocator.free(_.title); }
        if (_.source_url.len > 0) unsafe { allocator.free(_.source_url); }
    }

    pub fn clone(allocator: std.mem.Allocator): !RagChunk {
        return RagChunk{
            chunk_id: try unsafe { allocator.dupe(u8, _.chunk_id) },
            doc_id: try unsafe { allocator.dupe(u8, _.doc_id) },
            parent_id: if (_.parent_id.len > 0) try unsafe { allocator.dupe(u8, _.parent_id) } else "",
            section_heading: if (_.section_heading.len > 0) try unsafe { allocator.dupe(u8, _.section_heading) } else "",
            chunk_index: _.chunk_index,
            total_siblings: _.total_siblings,
            level: _.level,
            raw_text: try unsafe { allocator.dupe(u8, _.raw_text) },
            contextual_header: if (_.contextual_header.len > 0) try unsafe { allocator.dupe(u8, _.contextual_header) } else "",
            enriched_text: if (_.enriched_text.len > 0) try unsafe { allocator.dupe(u8, _.enriched_text) } else "",
            start_offset: _.start_offset,
            end_offset: _.end_offset,
            token_count: _.token_count,
            content_hash: _.content_hash,
            title: if (_.title.len > 0) try unsafe { allocator.dupe(u8, _.title) } else "",
            source_url: if (_.source_url.len > 0) try unsafe { allocator.dupe(u8, _.source_url) } else "",
        };
    }
}

pub struct DocumentStats {
    char_count: usize = 0,
    word_count: usize = 0,
    line_count: usize = 0,
    paragraph_count: usize = 0,
    sentence_count: usize = 0,
    token_count: u64 = 0,
    estimated_read_seconds: u64 = 0,
    has_code_blocks: bool = false,
    has_markdown_headings: bool = false,
}

pub fn analyzeDocumentText(text: string, encoding: TokenizerEncoding): DocumentStats {
    if (text.len == 0) return DocumentStats{};

    let words: usize = 0;
    let lines: usize = 1;
    let sentences: usize = 0;
    let paragraphs: usize = 0;
    let in_word = false;
    let in_para = false;
    let consecutive_newlines: usize = 0;

    let i: usize = 0;
    while (i < text.len) {
        let b = text[i];
        if (b == '\n') {
            lines += 1;
            consecutive_newlines += 1;
            if (consecutive_newlines >= 2 && in_para) {
                paragraphs += 1;
                in_para = false;
            }
            in_word = false;
        } else if (b == ' ' || b == '\t' || b == '\r') {
            in_word = false;
        } else {
            consecutive_newlines = 0;
            if (!in_para) in_para = true;
            if (!in_word) {
                words += 1;
                in_word = true;
            }
            if (b == '.' || b == '!' || b == '?') {
                sentences += 1;
            }
        }
        i += 1;
    }
    if (in_para) paragraphs += 1;
    if (sentences == 0 && words > 0) sentences = 1;

    let tokens = countTokens(text, encoding);
    let words_u64: u64 = @intCast(words);
    let read_sec = (words_u64 * 60 + 224) / 225;

    return DocumentStats{
        char_count: text.len,
        word_count: words,
        line_count: lines,
        paragraph_count: paragraphs,
        sentence_count: sentences,
        token_count: tokens,
        estimated_read_seconds: read_sec,
        has_code_blocks: containsStr(text, "```"),
        has_markdown_headings: startsWith(trimWhitespace(text), "#") || containsStr(text, "\n#"),
    };
}

pub fn extractLeadingMarkdownTitle(text: string): string? {
    let i: usize = 0;
    while (i < text.len) {
        let line_start = i;
        while (i < text.len && text[i] != '\n') i += 1;
        let line = trimWhitespace(text[line_start..i]);
        if (i < text.len && text[i] == '\n') i += 1;
        if (line.len == 0) continue;
        if (startsWith(line, "# ")) {
            let title = trimWhitespace(line[2..line.len]);
            if (title.len > 0) return title;
        }
        // Only check top 15 lines
        if (line_start > 1024) break;
    }
    return null;
}

pub fn ingestAndEnrichDocument(
    allocator: std.mem.Allocator,
    doc_id: string,
    title: string,
    source_url: string,
    content: string,
    content_type: string,
    encoding: TokenizerEncoding,
): !RagDocument {
    let stats = analyzeDocumentText(content, encoding);
    let resolved_title = if (title.len > 0) title else (extractLeadingMarkdownTitle(content) orelse doc_id);

    let meta: std.ArrayListUnmanaged(RagMetadataField) = std.ArrayListUnmanaged(RagMetadataField).empty;
    errdefer {
        let k: usize = 0;
        while (k < meta.items.len) { meta.items[k].deinit(allocator); k += 1; }
        meta.deinit(allocator);
    }

    try meta.append(allocator, RagMetadataField{
        key: try unsafe { allocator.dupe(u8, "word_count") },
        value: try std.fmt.allocPrint(allocator, "{d}", .{stats.word_count}),
    });
    try meta.append(allocator, RagMetadataField{
        key: try unsafe { allocator.dupe(u8, "token_count") },
        value: try std.fmt.allocPrint(allocator, "{d}", .{stats.token_count}),
    });
    try meta.append(allocator, RagMetadataField{
        key: try unsafe { allocator.dupe(u8, "paragraph_count") },
        value: try std.fmt.allocPrint(allocator, "{d}", .{stats.paragraph_count}),
    });
    try meta.append(allocator, RagMetadataField{
        key: try unsafe { allocator.dupe(u8, "has_code_blocks") },
        value: try unsafe { allocator.dupe(u8, if (stats.has_code_blocks) "true" else "false") },
    });

    return RagDocument{
        doc_id: try unsafe { allocator.dupe(u8, doc_id) },
        title: try unsafe { allocator.dupe(u8, resolved_title) },
        source_url: try unsafe { allocator.dupe(u8, source_url) },
        content: try unsafe { allocator.dupe(u8, content) },
        content_type: try unsafe { allocator.dupe(u8, content_type) },
        created_at_ms: currentTimeMs(),
        content_hash: fnv1aHash64(content),
        token_count: stats.token_count,
        word_count: stats.word_count,
        char_count: stats.char_count,
        metadata: try meta.toOwnedSlice(allocator),
    };
}

// ============================================================================
// Hierarchical Parent-Child Chunker (Markdown-Aware & Recursive Splitting)
// ============================================================================

pub struct MarkdownSection {
    heading: string,
    body: string,
    start_offset: usize,
    end_offset: usize,
}

pub fn splitMarkdownSections(allocator: std.mem.Allocator, text: string): ![]MarkdownSection {
    let sections: std.ArrayListUnmanaged(MarkdownSection) = std.ArrayListUnmanaged(MarkdownSection).empty;
    errdefer sections.deinit(allocator);

    let current_heading: string = "";
    let section_start: usize = 0;
    let i: usize = 0;

    while (i < text.len) {
        let line_start = i;
        while (i < text.len && text[i] != '\n') i += 1;
        let line_end = i;
        if (i < text.len && text[i] == '\n') i += 1;

        let line = trimWhitespace(text[line_start..line_end]);
        if (isMarkdownHeadingLine(line)) {
            if (line_start > section_start) {
                let body = trimWhitespace(text[section_start..line_start]);
                if (body.len > 0) {
                    try sections.append(allocator, MarkdownSection{
                        heading: current_heading,
                        body: body,
                        start_offset: section_start,
                        end_offset: line_start,
                    });
                }
            }
            current_heading = stripHeadingHashes(line);
            section_start = line_start;
        }
    }

    if (section_start < text.len) {
        let body = trimWhitespace(text[section_start..text.len]);
        if (body.len > 0) {
            try sections.append(allocator, MarkdownSection{
                heading: current_heading,
                body: body,
                start_offset: section_start,
                end_offset: text.len,
            });
        }
    }

    return try sections.toOwnedSlice(allocator);
}

fn isMarkdownHeadingLine(line: string): bool {
    if (line.len < 2 || line[0] != '#') return false;
    let hashes: usize = 0;
    while (hashes < line.len && hashes < 6 && line[hashes] == '#') hashes += 1;
    return hashes < line.len && line[hashes] == ' ';
}

fn stripHeadingHashes(line: string): string {
    let i: usize = 0;
    while (i < line.len && line[i] == '#') i += 1;
    return trimWhitespace(line[i..line.len]);
}

pub struct HierarchicalChunkOptions {
    parent_max_chars: usize = 2000,
    parent_overlap: usize = 200,
    child_max_chars: usize = 450,
    child_overlap: usize = 60,
    min_chunk_chars: usize = 24,
    respect_markdown_sections: bool = true,
    encoding: TokenizerEncoding = .O200kBase,
}

pub struct HierarchicalChunkResult {
    allocator: std.mem.Allocator,
    parents: []RagChunk,
    children: []RagChunk,
    total_parent_tokens: u64 = 0,
    total_child_tokens: u64 = 0,

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.parents.len) { _.parents[i].deinit(_.allocator); i += 1; }
        unsafe { _.allocator.free(_.parents); }
        let j: usize = 0;
        while (j < _.children.len) { _.children[j].deinit(_.allocator); j += 1; }
        unsafe { _.allocator.free(_.children); }
    }

    pub fn findParent(parent_id: string): RagChunk? {
        for (p of _.parents) {
            if (strEq(p.chunk_id, parent_id)) return p;
        }
        return null;
    }

    pub fn countChildrenForParent(parent_id: string): usize {
        let count: usize = 0;
        for (c of _.children) {
            if (strEq(c.parent_id, parent_id)) count += 1;
        }
        return count;
    }
}

pub struct HierarchicalChunker {
    options: HierarchicalChunkOptions,

    pub static fn init(options: HierarchicalChunkOptions): HierarchicalChunker {
        return HierarchicalChunker{ options: options };
    }

    pub fn chunkDocument(allocator: std.mem.Allocator, doc: RagDocument): !HierarchicalChunkResult {
        let parents: std.ArrayListUnmanaged(RagChunk) = std.ArrayListUnmanaged(RagChunk).empty;
        errdefer {
            let k: usize = 0;
            while (k < parents.items.len) { parents.items[k].deinit(allocator); k += 1; }
            parents.deinit(allocator);
        }

        let children: std.ArrayListUnmanaged(RagChunk) = std.ArrayListUnmanaged(RagChunk).empty;
        errdefer {
            let k: usize = 0;
            while (k < children.items.len) { children.items[k].deinit(allocator); k += 1; }
            children.deinit(allocator);
        }

        let total_parent_toks: u64 = 0;
        let total_child_toks: u64 = 0;
        let parent_seq: usize = 0;
        let child_seq: usize = 0;

        let sections = if (_.options.respect_markdown_sections)
            try splitMarkdownSections(allocator, doc.content)
        else
            try singleSectionSlice(allocator, doc.content);
        defer { unsafe { allocator.free(sections); } }

        for (sec of sections) {
            let p_splits = try splitTextRecursive(allocator, sec.body, TextSplitOptions{
                chunk_size: _.options.parent_max_chars,
                chunk_overlap: _.options.parent_overlap,
            });
            defer { unsafe { allocator.free(p_splits); } }

            for (ps of p_splits) {
                let p_text = trimWhitespace(ps.text);
                if (p_text.len < _.options.min_chunk_chars && p_splits.len > 1) continue;

                let p_id = try std.fmt.allocPrint(allocator, "{s}#p{d}", .{ doc.doc_id, parent_seq });
                errdefer { unsafe { allocator.free(p_id); } }
                let p_toks = countTokens(p_text, _.options.encoding);
                total_parent_toks += p_toks;

                let c_splits = try splitTextRecursive(allocator, p_text, TextSplitOptions{
                    chunk_size: _.options.child_max_chars,
                    chunk_overlap: _.options.child_overlap,
                });
                defer { unsafe { allocator.free(c_splits); } }

                let valid_children: usize = 0;
                for (cs of c_splits) {
                    if (trimWhitespace(cs.text).len >= _.options.min_chunk_chars || c_splits.len == 1) {
                        valid_children += 1;
                    }
                }

                let local_c_idx: usize = 0;
                for (cs of c_splits) {
                    let c_text = trimWhitespace(cs.text);
                    if (c_text.len < _.options.min_chunk_chars && c_splits.len > 1) continue;

                    let c_id = try std.fmt.allocPrint(allocator, "{s}#p{d}.c{d}", .{ doc.doc_id, parent_seq, child_seq });
                    let c_toks = countTokens(c_text, _.options.encoding);
                    total_child_toks += c_toks;

                    try children.append(allocator, RagChunk{
                        chunk_id: c_id,
                        doc_id: try unsafe { allocator.dupe(u8, doc.doc_id) },
                        parent_id: try unsafe { allocator.dupe(u8, p_id) },
                        section_heading: if (sec.heading.len > 0) try unsafe { allocator.dupe(u8, sec.heading) } else "",
                        chunk_index: local_c_idx,
                        total_siblings: valid_children,
                        level: .Child,
                        raw_text: try unsafe { allocator.dupe(u8, c_text) },
                        start_offset: sec.start_offset + ps.start_offset + cs.start_offset,
                        end_offset: sec.start_offset + ps.start_offset + cs.end_offset,
                        token_count: c_toks,
                        content_hash: fnv1aHash64(c_text),
                        title: if (doc.title.len > 0) try unsafe { allocator.dupe(u8, doc.title) } else "",
                        source_url: if (doc.source_url.len > 0) try unsafe { allocator.dupe(u8, doc.source_url) } else "",
                    });
                    local_c_idx += 1;
                    child_seq += 1;
                }

                try parents.append(allocator, RagChunk{
                    chunk_id: p_id,
                    doc_id: try unsafe { allocator.dupe(u8, doc.doc_id) },
                    section_heading: if (sec.heading.len > 0) try unsafe { allocator.dupe(u8, sec.heading) } else "",
                    chunk_index: parent_seq,
                    total_siblings: 0,
                    level: .Parent,
                    raw_text: try unsafe { allocator.dupe(u8, p_text) },
                    start_offset: sec.start_offset + ps.start_offset,
                    end_offset: sec.start_offset + ps.end_offset,
                    token_count: p_toks,
                    content_hash: fnv1aHash64(p_text),
                    title: if (doc.title.len > 0) try unsafe { allocator.dupe(u8, doc.title) } else "",
                    source_url: if (doc.source_url.len > 0) try unsafe { allocator.dupe(u8, doc.source_url) } else "",
                });
                parent_seq += 1;
            }
        }

        // Backfill total_siblings on parents
        let pi: usize = 0;
        while (pi < parents.items.len) {
            parents.items[pi].total_siblings = parents.items.len;
            pi += 1;
        }

        return HierarchicalChunkResult{
            allocator: allocator,
            parents: try parents.toOwnedSlice(allocator),
            children: try children.toOwnedSlice(allocator),
            total_parent_tokens: total_parent_toks,
            total_child_tokens: total_child_toks,
        };
    }
}

fn singleSectionSlice(allocator: std.mem.Allocator, text: string): ![]MarkdownSection {
    let out = try unsafe { allocator.alloc(MarkdownSection, 1) };
    out[0] = MarkdownSection{
        heading: "",
        body: text,
        start_offset: 0,
        end_offset: text.len,
    };
    return out;
}

// ============================================================================
// Contextual Retrieval Header Injection (Anthropic Contextual Retrieval Style)
// ============================================================================

pub struct ContextualHeaderConfig {
    include_title: bool = true,
    include_source: bool = true,
    include_section: bool = true,
    include_position: bool = true,
    include_doc_summary: bool = true,
    max_summary_chars: usize = 180,
    encoding: TokenizerEncoding = .O200kBase,
}

pub fn summarizeLeadingContext(text: string, max_chars: usize): string {
    let trimmed = trimWhitespace(text);
    if (trimmed.len <= max_chars) return trimmed;
    let cut = max_chars;
    while (cut > 0 && trimmed[cut] != ' ' && trimmed[cut] != '\n') cut -= 1;
    if (cut < max_chars / 2) cut = max_chars;
    return trimWhitespace(trimmed[0..cut]);
}

pub fn buildContextualHeaderForChunk(
    allocator: std.mem.Allocator,
    doc: RagDocument,
    chunk: RagChunk,
    config: ContextualHeaderConfig,
): !string {
    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "[Context:");
    let wrote_any = false;

    if (config.include_title && doc.title.len > 0) {
        try out.appendSlice(allocator, " Document=\"");
        try out.appendSlice(allocator, doc.title);
        try out.append(allocator, '"');
        wrote_any = true;
    }
    if (config.include_section && chunk.section_heading.len > 0) {
        if (wrote_any) try out.append(allocator, ';');
        try out.appendSlice(allocator, " Section=\"");
        try out.appendSlice(allocator, chunk.section_heading);
        try out.append(allocator, '"');
        wrote_any = true;
    }
    if (config.include_source && doc.source_url.len > 0) {
        if (wrote_any) try out.append(allocator, ';');
        try out.appendSlice(allocator, " Source=");
        try out.appendSlice(allocator, doc.source_url);
        wrote_any = true;
    }
    if (config.include_position && chunk.total_siblings > 0) {
        if (wrote_any) try out.append(allocator, ';');
        let pos_s = try std.fmt.allocPrint(allocator, " Part {d}/{d}", .{ chunk.chunk_index + 1, chunk.total_siblings });
        defer { unsafe { allocator.free(pos_s); } }
        try out.appendSlice(allocator, pos_s);
        wrote_any = true;
    }
    if (config.include_doc_summary && doc.content.len > 0) {
        let summary = summarizeLeadingContext(doc.content, config.max_summary_chars);
        if (summary.len > 0) {
            if (wrote_any) try out.append(allocator, ';');
            try out.appendSlice(allocator, " Overview=\"");
            try out.appendSlice(allocator, summary);
            try out.append(allocator, '"');
        }
    }
    try out.appendSlice(allocator, "]");
    return try out.toOwnedSlice(allocator);
}

pub fn injectContextualHeaders(
    allocator: std.mem.Allocator,
    doc: RagDocument,
    chunks: *[]RagChunk,
    config: ContextualHeaderConfig
): !void {
    let i: usize = 0;
    while (i < chunks.*.len) {
        let header = try buildContextualHeaderForChunk(allocator, doc, chunks.*[i], config);
        errdefer { unsafe { allocator.free(header); } }

        let enriched = try std.fmt.allocPrint(allocator, "{s}\n\n{s}", .{ header, chunks.*[i].raw_text });
        errdefer { unsafe { allocator.free(enriched); } }

        if (chunks.*[i].contextual_header.len > 0) unsafe { allocator.free(chunks.*[i].contextual_header); }
        if (chunks.*[i].enriched_text.len > 0) unsafe { allocator.free(chunks.*[i].enriched_text); }

        chunks.*[i].contextual_header = header;
        chunks.*[i].enriched_text = enriched;
        chunks.*[i].token_count = countTokens(enriched, config.encoding);
        i += 1;
    }
}

pub fn stripContextualHeader(text: string): string {
    if (!startsWith(text, "[Context:")) return text;
    let i: usize = 0;
    while (i < text.len) {
        if (text[i] == ']') {
            let rest = text[i + 1 .. text.len];
            return trimWhitespace(rest);
        }
        i += 1;
    }
    return text;
}

// ============================================================================
// Query Expansion, Decomposition & HyDE Prompt Generators
// ============================================================================

pub enum HydeStyle {
    ConciseAnswer,
    TechnicalPassage,
    DocumentationExcerpt,
    FaqEntry,
}

pub struct HydePromptOptions {
    style: HydeStyle = .TechnicalPassage,
    domain_hint: string = "",
    max_words: usize = 160,
    language: string = "English",
}

pub fn buildHydePrompt(
    allocator: std.mem.Allocator,
    query: string,
    opts: HydePromptOptions,
): !string {
    let style_instr: string = switch (opts.style) {
        .ConciseAnswer => "Write a concise, factual answer passage that directly addresses the question.",
        .TechnicalPassage => "Write a detailed, authoritative technical passage that would appear in a reference manual answering the question.",
        .DocumentationExcerpt => "Write an official API or architecture documentation excerpt containing the key terms and explanation needed to answer the question.",
        .FaqEntry => "Write a clear knowledge-base FAQ entry that explains the answer with concrete details.",
    };

    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, "Generate a hypothetical document passage for dense semantic retrieval (HyDE).\n");
    try out.appendSlice(allocator, style_instr);
    try out.append(allocator, '\n');

    if (opts.domain_hint.len > 0) {
        try out.appendSlice(allocator, "Domain context: ");
        try out.appendSlice(allocator, opts.domain_hint);
        try out.append(allocator, '\n');
    }

    let len_line = try std.fmt.allocPrint(
        allocator,
        "Language: {s}. Target length: up to {d} words. Do not include meta-commentary.\n\nQuery: {s}\n\nHypothetical Passage:",
        .{ opts.language, opts.max_words, trimWhitespace(query) },
    );
    defer { unsafe { allocator.free(len_line); } }
    try out.appendSlice(allocator, len_line);
    return try out.toOwnedSlice(allocator);
}

pub struct MultiQueryOptions {
    num_variants: usize = 4,
    include_keyword_variant: bool = true,
    include_step_back_variant: bool = false,
    domain_hint: string = "",
}

pub fn buildMultiQueryPrompt(
    allocator: std.mem.Allocator,
    query: string,
    opts: MultiQueryOptions,
): !string {
    let count = if (opts.num_variants == 0) 3 else opts.num_variants;
    let out: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);

    let header = try std.fmt.allocPrint(
        allocator,
        "You are a search query expansion assistant. Generate {d} diverse alternative search queries for the user question below to maximize retrieval recall.\n",
        .{count},
    );
    defer { unsafe { allocator.free(header); } }
    try out.appendSlice(allocator, header);

    if (opts.include_keyword_variant) {
        try out.appendSlice(allocator, "- Include at least one concise keyword-focused query suitable for BM25 lexical search.\n");
    }
    if (opts.include_step_back_variant) {
        try out.appendSlice(allocator, "- Include at least one broader step-back conceptual query.\n");
    }
    if (opts.domain_hint.len > 0) {
        try out.appendSlice(allocator, "- Domain focus: ");
        try out.appendSlice(allocator, opts.domain_hint);
        try out.append(allocator, '\n');
    }

    try out.appendSlice(allocator, "Output one query per line as a numbered list (1. ...), with no explanations.\n\nOriginal Query: ");
    try out.appendSlice(allocator, trimWhitespace(query));
    try out.appendSlice(allocator, "\n\nExpanded Queries:");
    return try out.toOwnedSlice(allocator);
}

pub fn buildStepBackPrompt(allocator: std.mem.Allocator, query: string): !string {
    return try std.fmt.allocPrint(
        allocator,
        "Rewrite the following specific question into a broader, high-level conceptual step-back question whose answer provides the foundational context needed to solve the original question.\n\nOriginal Question: {s}\n\nStep-Back Question:",
        .{trimWhitespace(query)},
    );
}

pub fn buildSubQuestionDecompositionPrompt(
    allocator: std.mem.Allocator,
    complex_query: string,
    max_sub_questions: usize,
): !string {
    let limit = if (max_sub_questions == 0) 4 else max_sub_questions;
    return try std.fmt.allocPrint(
        allocator,
        "Break down the complex question below into at most {d} independent, atomic sub-questions that can be answered separately from a knowledge base. Output one numbered sub-question per line.\n\nComplex Question: {s}\n\nSub-Questions:",
        .{ limit, trimWhitespace(complex_query) },
    );
}

pub fn parseExpandedQueries(
    allocator: std.mem.Allocator,
    llm_output: string,
    original_query: string,
    max_queries: usize,
): ![]string {
    let out: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }

    let orig_trim = trimWhitespace(original_query);
    if (orig_trim.len > 0) {
        try out.append(allocator, try unsafe { allocator.dupe(u8, orig_trim) });
    }

    let i: usize = 0;
    while (i < llm_output.len) {
        if (max_queries > 0 && out.items.len >= max_queries) break;
        let line_start = i;
        while (i < llm_output.len && llm_output[i] != '\n') i += 1;
        let raw_line = trimWhitespace(llm_output[line_start..i]);
        if (i < llm_output.len && llm_output[i] == '\n') i += 1;

        if (raw_line.len == 0) continue;
        let cleaned = stripListPrefixAndQuotes(raw_line);
        if (cleaned.len < 3) continue;

        let dup = false;
        for (existing of out.items) {
            if (eqlIgnoreCase(existing, cleaned)) {
                dup = true;
                break;
            }
        }
        if (!dup) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, cleaned) });
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn stripListPrefixAndQuotes(line: string): string {
    let s = trimWhitespace(line);
    // Strip bullet prefixes: "- ", "* ", "• "
    if (s.len >= 2 && (s[0] == '-' || s[0] == '*') && s[1] == ' ') {
        s = trimWhitespace(s[2..s.len]);
    } else if (s.len >= 2 && s[0] >= '0' && s[0] <= '9') {
        // Strip numbered list prefixes like "1. ", "12) ", "3: "
        let k: usize = 0;
        while (k < s.len && s[k] >= '0' && s[k] <= '9') k += 1;
        if (k < s.len && (s[k] == '.' || s[k] == ')' || s[k] == ':')) {
            s = trimWhitespace(s[k + 1 .. s.len]);
        }
    }
    // Strip surrounding quotes
    if (s.len >= 2 && ((s[0] == '"' && s[s.len - 1] == '"') || (s[0] == '\'' && s[s.len - 1] == '\''))) {
        s = trimWhitespace(s[1 .. s.len - 1]);
    }
    return s;
}

// ============================================================================
// Context Window Packing with Deduplication & Citation Numbering [1], [2]
// ============================================================================

pub enum ContextOrderingStrategy {
    RelevanceDesc,
    LostInTheMiddle,
    DocumentGrouped,
}

pub struct RetrievedCandidate {
    chunk_id: string,
    doc_id: string,
    title: string = "",
    source_url: string = "",
    text: string,
    score: f64 = 0.0,
}

pub struct ContextPackOptions {
    max_tokens: u64 = 4096,
    encoding: TokenizerEncoding = .O200kBase,
    dedup_jaccard_threshold: f64 = 0.80,
    ordering: ContextOrderingStrategy = .RelevanceDesc,
    include_source_header: bool = true,
    max_chunks: usize = 20,
    per_doc_limit: usize = 0,
    snippet_max_chars: usize = 160,
}

pub struct CitationSourceRef {
    citation_index: usize,
    chunk_id: string,
    doc_id: string,
    title: string,
    source_url: string,
    snippet: string,
    text: string,
    score: f64,
    token_count: u64,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.chunk_id.len > 0) unsafe { allocator.free(_.chunk_id); }
        if (_.doc_id.len > 0) unsafe { allocator.free(_.doc_id); }
        if (_.title.len > 0) unsafe { allocator.free(_.title); }
        if (_.source_url.len > 0) unsafe { allocator.free(_.source_url); }
        if (_.snippet.len > 0) unsafe { allocator.free(_.snippet); }
        if (_.text.len > 0) unsafe { allocator.free(_.text); }
    }
}

pub struct PackedContextResult {
    allocator: std.mem.Allocator,
    formatted_context: string,
    citations: []CitationSourceRef,
    included_count: usize = 0,
    dropped_budget_count: usize = 0,
    dropped_dedup_count: usize = 0,
    dropped_per_doc_count: usize = 0,
    total_tokens: u64 = 0,
    budget_utilization: f64 = 0.0,

    pub fn deinit(*_) {
        if (_.formatted_context.len > 0) unsafe { _.allocator.free(_.formatted_context); }
        let i: usize = 0;
        while (i < _.citations.len) {
            _.citations[i].deinit(_.allocator);
            i += 1;
        }
        unsafe { _.allocator.free(_.citations); }
    }
}

pub fn jaccardTokenOverlap(allocator: std.mem.Allocator, a: string, b: string): !f64 {
    let toks_a = try tokenizeForBm25(allocator, a);
    defer {
        for (t of toks_a) unsafe { allocator.free(t); }
        unsafe { allocator.free(toks_a); }
    }
    let toks_b = try tokenizeForBm25(allocator, b);
    defer {
        for (t of toks_b) unsafe { allocator.free(t); }
        unsafe { allocator.free(toks_b); }
    }

    if (toks_a.len == 0 && toks_b.len == 0) return 1.0;
    if (toks_a.len == 0 || toks_b.len == 0) return 0.0;

    // Deduplicate both sets
    let uniq_a: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
    defer uniq_a.deinit(allocator);
    for (ta of toks_a) {
        if (!sliceContainsStr(uniq_a.items, ta)) try uniq_a.append(allocator, ta);
    }

    let uniq_b: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
    defer uniq_b.deinit(allocator);
    for (tb of toks_b) {
        if (!sliceContainsStr(uniq_b.items, tb)) try uniq_b.append(allocator, tb);
    }

    let inter: usize = 0;
    for (ua of uniq_a.items) {
        if (sliceContainsStr(uniq_b.items, ua)) inter += 1;
    }
    let uni = uniq_a.items.len + uniq_b.items.len - inter;
    if (uni == 0) return 0.0;
    let inf: f64 = @floatFromInt(inter);
    let unf: f64 = @floatFromInt(uni);
    return inf / unf;
}

fn sliceContainsStr(items: []const string, target: string): bool {
    for (it of items) {
        if (strEq(it, target)) return true;
    }
    return false;
}

fn sortCandidatesByScoreDesc(items: []RetrievedCandidate) {
    let i: usize = 1;
    while (i < items.len) {
        let key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].score < key.score) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

pub fn reorderLostInTheMiddle(
    allocator: std.mem.Allocator,
    ranked: []const RetrievedCandidate,
): ![]RetrievedCandidate {
    let n = ranked.len;
    let out = try unsafe { allocator.alloc(RetrievedCandidate, n) };
    if (n == 0) return out;

    // Place highest relevance items at the start and end, lower relevance in the middle
    let left: usize = 0;
    let right: usize = n - 1;
    let i: usize = 0;
    while (i < n) {
        if (i % 2 == 0) {
            out[left] = ranked[i];
            left += 1;
        } else {
            out[right] = ranked[i];
            if (right > 0) right -= 1;
        }
        i += 1;
    }
    return out;
}

pub fn packRetrievedContext(
    allocator: std.mem.Allocator,
    candidates: []const RetrievedCandidate,
    opts: ContextPackOptions,
): !PackedContextResult {
    let sorted = try unsafe { allocator.dupe(RetrievedCandidate, candidates) };
    defer { unsafe { allocator.free(sorted); } }
    sortCandidatesByScoreDesc(sorted);

    let selected: std.ArrayListUnmanaged(RetrievedCandidate) = std.ArrayListUnmanaged(RetrievedCandidate).empty;
    defer selected.deinit(allocator);

    let seen_hashes: std.ArrayListUnmanaged(u64) = std.ArrayListUnmanaged(u64).empty;
    defer seen_hashes.deinit(allocator);

    let dropped_dedup: usize = 0;
    let dropped_per_doc: usize = 0;
    let dropped_budget: usize = 0;
    let used_tokens: u64 = 0;

    for (cand of sorted) {
        if (opts.max_chunks > 0 && selected.items.len >= opts.max_chunks) {
            dropped_budget += 1;
            continue;
        }
        let trimmed = trimWhitespace(cand.text);
        if (trimmed.len == 0) continue;

        // Exact hash deduplication
        let h = fnv1aHash64(trimmed);
        let is_exact_dup = false;
        for (sh of seen_hashes.items) {
            if (sh == h) { is_exact_dup = true; break; }
        }
        if (is_exact_dup) {
            dropped_dedup += 1;
            continue;
        }

        // Near-duplicate Jaccard check
        let is_near_dup = false;
        if (opts.dedup_jaccard_threshold > 0.0 && opts.dedup_jaccard_threshold < 1.0) {
            for (prev of selected.items) {
                let overlap = try jaccardTokenOverlap(allocator, trimmed, prev.text);
                if (overlap >= opts.dedup_jaccard_threshold) {
                    is_near_dup = true;
                    break;
                }
            }
        }
        if (is_near_dup) {
            dropped_dedup += 1;
            continue;
        }

        // Per-document cap
        if (opts.per_doc_limit > 0) {
            let doc_seen: usize = 0;
            for (prev of selected.items) {
                if (strEq(prev.doc_id, cand.doc_id)) doc_seen += 1;
            }
            if (doc_seen >= opts.per_doc_limit) {
                dropped_per_doc += 1;
                continue;
            }
        }

        // Token budget check (include ~14 tokens overhead for citation header)
        let chunk_toks = countTokens(trimmed, opts.encoding) + 14;
        if (used_tokens + chunk_toks > opts.max_tokens) {
            dropped_budget += 1;
            continue;
        }

        try seen_hashes.append(allocator, h);
        try selected.append(allocator, cand);
        used_tokens += chunk_toks;
    }

    // Apply final ordering strategy
    let ordered = switch (opts.ordering) {
        .LostInTheMiddle => try reorderLostInTheMiddle(allocator, selected.items),
        .DocumentGrouped => try groupCandidatesByDoc(allocator, selected.items),
        .RelevanceDesc => try unsafe { allocator.dupe(RetrievedCandidate, selected.items) },
    };
    defer { unsafe { allocator.free(ordered); } }

    let out_buf: std.ArrayListUnmanaged(u8) = std.ArrayListUnmanaged(u8).empty;
    errdefer out_buf.deinit(allocator);

    let citations: std.ArrayListUnmanaged(CitationSourceRef) = std.ArrayListUnmanaged(CitationSourceRef).empty;
    errdefer {
        let k: usize = 0;
        while (k < citations.items.len) { citations.items[k].deinit(allocator); k += 1; }
        citations.deinit(allocator);
    }

    let i: usize = 0;
    while (i < ordered.len) {
        let cite_num = i + 1;
        let item = ordered[i];
        let clean_text = trimWhitespace(item.text);
        let toks = countTokens(clean_text, opts.encoding);

        if (i > 0) try out_buf.appendSlice(allocator, "\n\n");

        if (opts.include_source_header) {
            let label = if (item.title.len > 0) item.title else item.doc_id;
            let hdr = if (item.source_url.len > 0)
                try std.fmt.allocPrint(allocator, "[{d}] {s} ({s})\n", .{ cite_num, label, item.source_url })
            else
                try std.fmt.allocPrint(allocator, "[{d}] {s}\n", .{ cite_num, label });
            defer { unsafe { allocator.free(hdr); } }
            try out_buf.appendSlice(allocator, hdr);
        } else {
            let tag = try std.fmt.allocPrint(allocator, "[{d}] ", .{cite_num});
            defer { unsafe { allocator.free(tag); } }
            try out_buf.appendSlice(allocator, tag);
        }
        try out_buf.appendSlice(allocator, clean_text);

        let snip = summarizeLeadingContext(clean_text, opts.snippet_max_chars);
        try citations.append(allocator, CitationSourceRef{
            citation_index: cite_num,
            chunk_id: try unsafe { allocator.dupe(u8, item.chunk_id) },
            doc_id: try unsafe { allocator.dupe(u8, item.doc_id) },
            title: try unsafe { allocator.dupe(u8, item.title) },
            source_url: try unsafe { allocator.dupe(u8, item.source_url) },
            snippet: try unsafe { allocator.dupe(u8, snip) },
            text: try unsafe { allocator.dupe(u8, clean_text) },
            score: item.score,
            token_count: toks,
        });
        i += 1;
    }

    let formatted = try out_buf.toOwnedSlice(allocator);
    let actual_tokens = countTokens(formatted, opts.encoding);
    let util = if (opts.max_tokens == 0) 0.0 else @as(f64, @floatFromInt(actual_tokens)) / @as(f64, @floatFromInt(opts.max_tokens));

    return PackedContextResult{
        allocator: allocator,
        formatted_context: formatted,
        citations: try citations.toOwnedSlice(allocator),
        included_count: ordered.len,
        dropped_budget_count: dropped_budget,
        dropped_dedup_count: dropped_dedup,
        dropped_per_doc_count: dropped_per_doc,
        total_tokens: actual_tokens,
        budget_utilization: if (util > 1.0) 1.0 else util,
    };
}

fn groupCandidatesByDoc(
    allocator: std.mem.Allocator,
    items: []const RetrievedCandidate,
): ![]RetrievedCandidate {
    let out: std.ArrayListUnmanaged(RetrievedCandidate) = std.ArrayListUnmanaged(RetrievedCandidate).empty;
    errdefer out.deinit(allocator);
    let visited = try unsafe { allocator.alloc(bool, items.len) };
    defer { unsafe { allocator.free(visited); } }
    let z: usize = 0;
    while (z < visited.len) { visited[z] = false; z += 1; }

    let i: usize = 0;
    while (i < items.len) {
        if (visited[i]) { i += 1; continue; }
        let target_doc = items[i].doc_id;
        let j = i;
        while (j < items.len) {
            if (!visited[j] && strEq(items[j].doc_id, target_doc)) {
                try out.append(allocator, items[j]);
                visited[j] = true;
            }
            j += 1;
        }
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn buildGroundedRagPrompt(
    allocator: std.mem.Allocator,
    question: string,
    packed_ctx: PackedContextResult,
    system_persona: string,
): !string {
    let persona = if (system_persona.len > 0) system_persona else "You are a precise, evidence-grounded assistant.";
    return try std.fmt.allocPrint(
        allocator,
        "{s}\nAnswer the user's question using ONLY the numbered sources below. Cite every factual claim inline using bracketed numbers like [1] or [2]. If the sources do not contain the answer, state that clearly.\n\n### Sources\n{s}\n\n### Question\n{s}\n\n### Grounded Answer\n",
        .{ persona, packed_ctx.formatted_context, trimWhitespace(question) },
    );
}

// ============================================================================
// Grounded Citation Extractor & Verifier ([1], [1, 2], [1-3])
// ============================================================================

pub struct CitationSpan {
    citation_index: usize,
    start_offset: usize,
    end_offset: usize,
}

pub fn extractCitationSpans(allocator: std.mem.Allocator, answer_text: string): ![]CitationSpan {
    let spans: std.ArrayListUnmanaged(CitationSpan) = std.ArrayListUnmanaged(CitationSpan).empty;
    errdefer spans.deinit(allocator);

    let i: usize = 0;
    while (i < answer_text.len) {
        if (answer_text[i] != '[') {
            i += 1;
            continue;
        }
        let open_pos = i;
        let j = i + 1;
        while (j < answer_text.len && answer_text[j] != ']' && j - open_pos <= 32) j += 1;
        if (j >= answer_text.len || answer_text[j] != ']') {
            i += 1;
            continue;
        }
        let inner = trimWhitespace(answer_text[open_pos + 1 .. j]);
        if (isCitationInnerValid(inner)) {
            try parseCitationInnerIntoSpans(allocator, &spans, inner, open_pos, j + 1);
            i = j + 1;
            continue;
        }
        i += 1;
    }
    return try spans.toOwnedSlice(allocator);
}

fn isCitationInnerValid(inner: string): bool {
    if (inner.len == 0) return false;
    let has_digit = false;
    for (ch of inner) {
        if (ch >= '0' && ch <= '9') {
            has_digit = true;
        } else if (ch != ',' && ch != '-' && ch != ' ') {
            return false;
        }
    }
    return has_digit;
}

fn parseCitationInnerIntoSpans(
    allocator: std.mem.Allocator,
    spans: *std.ArrayListUnmanaged(CitationSpan),
    inner: string,
    start_pos: usize,
    end_pos: usize,
): !void {
    let i: usize = 0;
    while (i < inner.len) {
        while (i < inner.len && (inner[i] == ' ' || inner[i] == ',')) i += 1;
        if (i >= inner.len) break;

        let n1_start = i;
        while (i < inner.len && inner[i] >= '0' && inner[i] <= '9') i += 1;
        if (i == n1_start) { i += 1; continue; }
        let n1 = std.fmt.parseInt(usize, inner[n1_start..i], 10) catch 0;

        while (i < inner.len && inner[i] == ' ') i += 1;
        if (i < inner.len && inner[i] == '-') {
            i += 1;
            while (i < inner.len && inner[i] == ' ') i += 1;
            let n2_start = i;
            while (i < inner.len && inner[i] >= '0' && inner[i] <= '9') i += 1;
            let n2 = std.fmt.parseInt(usize, inner[n2_start..i], 10) catch n1;
            let lo = if (n1 <= n2) n1 else n2;
            let hi = if (n1 <= n2) n2 else n1;
            // Cap range expansion to prevent runaway allocations
            let capped_hi = if (hi > lo + 64) lo + 64 else hi;
            let cur = lo;
            while (cur <= capped_hi) {
                if (cur > 0) {
                    try spans.append(allocator, CitationSpan{
                        citation_index: cur,
                        start_offset: start_pos,
                        end_offset: end_pos,
                    });
                }
                cur += 1;
            }
        } else {
            if (n1 > 0) {
                try spans.append(allocator, CitationSpan{
                    citation_index: n1,
                    start_offset: start_pos,
                    end_offset: end_pos,
                });
            }
        }
    }
}

pub fn extractCitationIndices(allocator: std.mem.Allocator, answer_text: string): ![]usize {
    let spans = try extractCitationSpans(allocator, answer_text);
    defer { unsafe { allocator.free(spans); } }

    let unique: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty;
    errdefer unique.deinit(allocator);

    for (sp of spans) {
        let exists = false;
        for (u of unique.items) {
            if (u == sp.citation_index) { exists = true; break; }
        }
        if (!exists) try unique.append(allocator, sp.citation_index);
    }

    // Sort ascending
    let i: usize = 1;
    while (i < unique.items.len) {
        let key = unique.items[i];
        let j = i;
        while (j > 0 && unique.items[j - 1] > key) {
            unique.items[j] = unique.items[j - 1];
            j -= 1;
        }
        unique.items[j] = key;
        i += 1;
    }
    return try unique.toOwnedSlice(allocator);
}

pub struct CitationClaimCheck {
    sentence: string,
    cited_indices: []usize,
    valid_count: usize = 0,
    invalid_count: usize = 0,
    lexical_support_score: f64 = 0.0,
    is_grounded: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.sentence.len > 0) unsafe { allocator.free(_.sentence); }
        if (_.cited_indices.len > 0) unsafe { allocator.free(_.cited_indices); }
    }
}

pub struct CitationVerificationReport {
    allocator: std.mem.Allocator,
    total_citations_found: usize = 0,
    unique_citations_used: []usize = [],
    out_of_range_indices: []usize = [],
    unused_source_indices: []usize = [],
    claim_checks: []CitationClaimCheck = [],
    citation_precision: f64 = 1.0,
    citation_coverage: f64 = 0.0,
    grounding_score: f64 = 0.0,
    all_valid: bool = true,

    pub fn deinit(*_) {
        if (_.unique_citations_used.len > 0) unsafe { _.allocator.free(_.unique_citations_used); }
        if (_.out_of_range_indices.len > 0) unsafe { _.allocator.free(_.out_of_range_indices); }
        if (_.unused_source_indices.len > 0) unsafe { _.allocator.free(_.unused_source_indices); }
        let i: usize = 0;
        while (i < _.claim_checks.len) {
            _.claim_checks[i].deinit(_.allocator);
            i += 1;
        }
        if (_.claim_checks.len > 0) unsafe { _.allocator.free(_.claim_checks); }
    }
}

pub fn verifyCitations(
    allocator: std.mem.Allocator,
    answer_text: string,
    sources: []const CitationSourceRef,
    min_lexical_support: f64,
): !CitationVerificationReport {
    let spans = try extractCitationSpans(allocator, answer_text);
    defer { unsafe { allocator.free(spans); } }

    let unique = try extractCitationIndices(allocator, answer_text);
    errdefer { unsafe { allocator.free(unique); } }

    let out_of_range: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty;
    errdefer out_of_range.deinit(allocator);

    let valid_unique_count: usize = 0;
    for (idx of unique) {
        if (idx >= 1 && idx <= sources.len) {
            valid_unique_count += 1;
        } else {
            try out_of_range.append(allocator, idx);
        }
    }

    let unused: std.ArrayListUnmanaged(usize) = std.ArrayListUnmanaged(usize).empty;
    errdefer unused.deinit(allocator);
    let s_idx: usize = 1;
    while (s_idx <= sources.len) {
        let used = false;
        for (u of unique) {
            if (u == s_idx) { used = true; break; }
        }
        if (!used) try unused.append(allocator, s_idx);
        s_idx += 1;
    }

    // Sentence-level claim verification
    let sentences = try splitSentencesSimple(allocator, answer_text);
    defer { unsafe { allocator.free(sentences); } }

    let checks: std.ArrayListUnmanaged(CitationClaimCheck) = std.ArrayListUnmanaged(CitationClaimCheck).empty;
    errdefer {
        let k: usize = 0;
        while (k < checks.items.len) { checks.items[k].deinit(allocator); k += 1; }
        checks.deinit(allocator);
    }

    let grounded_sentences: usize = 0;
    let cited_sentences: usize = 0;

    for (sent of sentences) {
        let s_indices = try extractCitationIndices(allocator, sent);
        if (s_indices.len == 0) {
            unsafe { allocator.free(s_indices); }
            continue;
        }
        cited_sentences += 1;
        let v_cnt: usize = 0;
        let inv_cnt: usize = 0;
        let best_support: f64 = 0.0;

        for (ci of s_indices) {
            if (ci >= 1 && ci <= sources.len) {
                v_cnt += 1;
                let sup = try computeClaimLexicalSupport(allocator, sent, sources[ci - 1].text);
                if (sup > best_support) best_support = sup;
            } else {
                inv_cnt += 1;
            }
        }

        let is_ok = inv_cnt == 0 && v_cnt > 0 && best_support >= min_lexical_support;
        if (is_ok) grounded_sentences += 1;

        try checks.append(allocator, CitationClaimCheck{
            sentence: try unsafe { allocator.dupe(u8, sent) },
            cited_indices: s_indices,
            valid_count: v_cnt,
            invalid_count: inv_cnt,
            lexical_support_score: best_support,
            is_grounded: is_ok,
        });
    }

    let precision = if (unique.len == 0) 1.0 else @as(f64, @floatFromInt(valid_unique_count)) / @as(f64, @floatFromInt(unique.len));
    let coverage = if (sources.len == 0) 0.0 else @as(f64, @floatFromInt(valid_unique_count)) / @as(f64, @floatFromInt(sources.len));
    let grounding = if (cited_sentences == 0) 0.0 else @as(f64, @floatFromInt(grounded_sentences)) / @as(f64, @floatFromInt(cited_sentences));

    return CitationVerificationReport{
        allocator: allocator,
        total_citations_found: spans.len,
        unique_citations_used: unique,
        out_of_range_indices: try out_of_range.toOwnedSlice(allocator),
        unused_source_indices: try unused.toOwnedSlice(allocator),
        claim_checks: try checks.toOwnedSlice(allocator),
        citation_precision: precision,
        citation_coverage: coverage,
        grounding_score: grounding,
        all_valid: out_of_range.items.len == 0,
    };
}

fn splitSentencesSimple(allocator: std.mem.Allocator, text: string): ![]string {
    let out: std.ArrayListUnmanaged(string) = std.ArrayListUnmanaged(string).empty;
    errdefer out.deinit(allocator);

    let start: usize = 0;
    let i: usize = 0;
    while (i < text.len) {
        let b = text[i];
        if (b == '.' || b == '!' || b == '?' || b == '\n') {
            let seg = trimWhitespace(text[start .. i + 1]);
            if (seg.len > 0) try out.append(allocator, seg);
            start = i + 1;
        }
        i += 1;
    }
    if (start < text.len) {
        let tail = trimWhitespace(text[start..text.len]);
        if (tail.len > 0) try out.append(allocator, tail);
    }
    return try out.toOwnedSlice(allocator);
}

fn computeClaimLexicalSupport(allocator: std.mem.Allocator, claim: string, source: string): !f64 {
    let claim_toks = try tokenizeForBm25(allocator, claim);
    defer {
        for (t of claim_toks) unsafe { allocator.free(t); }
        unsafe { allocator.free(claim_toks); }
    }
    let src_toks = try tokenizeForBm25(allocator, source);
    defer {
        for (t of src_toks) unsafe { allocator.free(t); }
        unsafe { allocator.free(src_toks); }
    }

    if (claim_toks.len == 0) return 0.0;
    let matched: usize = 0;
    let significant: usize = 0;
    for (ct of claim_toks) {
        if (ct.len < 3) continue;
        significant += 1;
        if (sliceContainsStr(src_toks, ct)) matched += 1;
    }
    if (significant == 0) return 1.0;
    let mf: f64 = @floatFromInt(matched);
    let sf: f64 = @floatFromInt(significant);
    return mf / sf;
}

pub fn formatVerificationSummary(allocator: std.mem.Allocator, report: CitationVerificationReport): !string {
    return try std.fmt.allocPrint(
        allocator,
        "citations={d} unique={d} invalid={d} precision={d:.3} coverage={d:.3} grounding={d:.3} all_valid={s}",
        .{
            report.total_citations_found,
            report.unique_citations_used.len,
            report.out_of_range_indices.len,
            report.citation_precision,
            report.citation_coverage,
            report.grounding_score,
            if (report.all_valid) "true" else "false",
        },
    );
}

// ============================================================================
// End-to-End Hybrid RAG Pipeline Orchestrator (Parent-Child + BM25 + Vector)
// ============================================================================

pub struct RagPipelineConfig {
    chunk_options: HierarchicalChunkOptions = HierarchicalChunkOptions{},
    header_config: ContextualHeaderConfig = ContextualHeaderConfig{},
    pack_options: ContextPackOptions = ContextPackOptions{},
    expand_to_parent_chunks: bool = true,
    rrf_k: f64 = 60.0,
    vector_weight: f64 = 0.6,
    bm25_weight: f64 = 0.4,
}

pub struct RagPipeline {
    allocator: std.mem.Allocator,
    config: RagPipelineConfig,
    chunker: HierarchicalChunker,
    bm25: Bm25Index,
    vector_store: InMemoryVectorStore,
    parents: std.ArrayListUnmanaged(RagChunk) = std.ArrayListUnmanaged(RagChunk).empty,
    children: std.ArrayListUnmanaged(RagChunk) = std.ArrayListUnmanaged(RagChunk).empty,
    doc_count: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, config: RagPipelineConfig): RagPipeline {
        return RagPipeline{
            allocator: allocator,
            config: config,
            chunker: HierarchicalChunker.init(config.chunk_options),
            bm25: Bm25Index.init(),
            vector_store: InMemoryVectorStore.init(.Cosine),
        };
    }

    pub fn deinit(*_) {
        _.bm25.deinit(_.allocator);
        _.vector_store.deinit(_.allocator);
        let i: usize = 0;
        while (i < _.parents.items.len) { _.parents.items[i].deinit(_.allocator); i += 1; }
        _.parents.deinit(_.allocator);
        let j: usize = 0;
        while (j < _.children.items.len) { _.children.items[j].deinit(_.allocator); j += 1; }
        _.children.deinit(_.allocator);
    }

    pub fn ingestDocument(*_, doc: RagDocument, child_embeddings: ([]const []const f64)?): !usize {
        let res = try _.chunker.chunkDocument(_.allocator, doc);
        defer res.deinit();

        try injectContextualHeaders(_.allocator, doc, &res.children, _.config.header_config);

        for (p of res.parents) {
            try _.parents.append(_.allocator, try p.clone(_.allocator));
        }

        let added: usize = 0;
        let idx: usize = 0;
        while (idx < res.children.len) {
            let cloned = try res.children[idx].clone(_.allocator);
            errdefer cloned.deinit(_.allocator);

            try _.bm25.addDocument(_.allocator, cloned.chunk_id, cloned.effectiveText());

            if (embs := child_embeddings) {
                if (idx < embs.len) {
                    try _.vector_store.upsert(_.allocator, VectorRecord{
                        id: cloned.chunk_id,
                        vector: embs[idx],
                        text: cloned.effectiveText(),
                    });
                }
            }

            try _.children.append(_.allocator, cloned);
            added += 1;
            idx += 1;
        }
        _.doc_count += 1;
        return added;
    }

    pub fn findChildChunk(chunk_id: string): RagChunk? {
        for (c of _.children.items) {
            if (strEq(c.chunk_id, chunk_id)) return c;
        }
        return null;
    }

    pub fn findParentChunk(parent_id: string): RagChunk? {
        for (p of _.parents.items) {
            if (strEq(p.chunk_id, parent_id)) return p;
        }
        return null;
    }

    pub fn retrieveAndPack(
        allocator: std.mem.Allocator,
        query_text: string,
        query_embedding: ([]const f64)?,
        top_k: usize,
    ): !PackedContextResult {
        let bm25_hits = try _.bm25.search(allocator, query_text, top_k * 2);
        defer { unsafe { allocator.free(bm25_hits); } }

        let fused_hits: []VectorSearchHit = [];
        if (q_emb := query_embedding) {
            let vec_hits = try _.vector_store.query(allocator, q_emb, VectorQueryOptions{ top_k: top_k * 2 });
            defer { unsafe { allocator.free(vec_hits); } }
            fused_hits = try hybridFuseSearchHits(
                allocator,
                vec_hits,
                bm25_hits,
                _.config.rrf_k,
                _.config.vector_weight,
                _.config.bm25_weight,
                top_k * 2,
            );
        } else {
            fused_hits = try unsafe { allocator.dupe(VectorSearchHit, bm25_hits) };
        }
        defer { unsafe { allocator.free(fused_hits); } }

        let cands: std.ArrayListUnmanaged(RetrievedCandidate) = std.ArrayListUnmanaged(RetrievedCandidate).empty;
        defer cands.deinit(allocator);

        for (hit of fused_hits) {
            if (child := _.findChildChunk(hit.id)) {
                if (_.config.expand_to_parent_chunks && child.parent_id.len > 0) {
                    if (parent := _.findParentChunk(child.parent_id)) {
                        try cands.append(allocator, RetrievedCandidate{
                            chunk_id: parent.chunk_id,
                            doc_id: parent.doc_id,
                            title: parent.title,
                            source_url: parent.source_url,
                            text: parent.effectiveText(),
                            score: hit.score,
                        });
                        continue;
                    }
                }
                try cands.append(allocator, RetrievedCandidate{
                    chunk_id: child.chunk_id,
                    doc_id: child.doc_id,
                    title: child.title,
                    source_url: child.source_url,
                    text: child.effectiveText(),
                    score: hit.score,
                });
            }
        }

        return try packRetrievedContext(allocator, cands.items, _.config.pack_options);
    }

    pub fn statsSummary(allocator: std.mem.Allocator): !string {
        return try std.fmt.allocPrint(
            allocator,
            "docs={d} parents={d} children={d} bm25_docs={d} vectors={d}",
            .{
                _.doc_count,
                _.parents.items.len,
                _.children.items.len,
                _.bm25.docs.items.len,
                _.vector_store.count(),
            },
        );
    }
}
