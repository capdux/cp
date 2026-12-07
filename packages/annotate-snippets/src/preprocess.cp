// Preprocessing stage: computes SourceMaps, folded AnnotatedLineInfos, SplicedLines,
// DisplaySuggestion modes, primary paths, and global max_line_num across a Report.
// Ported 1:1 from annotate-snippets/src/renderer/preprocess.rs.

const std = @import("std");
import {
    Group,
    Element,
    DiagnosticMessage,
    Snippet,
    Origin,
    Padding,
    Span,
} from "./snippet.cp";
import { trimWhitespace } from "./graphics_types.cp";
import {
    SourceMap,
    AnnotatedLineInfo,
    SplicedLines,
    TrimmedPatch,
    PatchKind,
} from "./source_map.cp";

fn maxUsize(a: usize, b: usize): usize {
    if (a > b) return a;
    return b;
}

fn minUsize(a: usize, b: usize): usize {
    if (a < b) return a;
    return b;
}

/// Count logical lines in `body` matching Rust's `str::lines().count()`.
pub fn countLines(body: []const u8): usize {
    if (body.len == 0) return 0;
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < body.len) {
        count += 1;
        if (nl := std.mem.indexOfScalarPos(u8, body, pos, '\n')) {
            pos = nl + 1;
        } else {
            break;
        }
    }
    return count;
}

/// Number of internal line breaks in `body` (trailing `\n` excluded),
/// matching `body.lines().count().saturating_sub(1)`.
pub fn newlineCount(body: []const u8): usize {
    const n = countLines(body);
    if (n > 0) return n - 1;
    return 0;
}

/// Visual strategy for rendering a `Suggestion` snippet.
pub enum DisplaySuggestion {
    Underline,
    Diff,
    None,
    Add,

    /// Determine the `DisplaySuggestion` mode from the spliced code and trimmed patches.
    pub static fn compute(
        complete: []const u8,
        patches: []const TrimmedPatch,
        sm: SourceMap,
    ): DisplaySuggestion {
        let has_deletion = false;
        for (i of 0..patches.len) {
            const p = patches[i];
            let is_del = false;
            if (k := p.kind) {
                is_del = (k == PatchKind.Deletion);
            }
            if (is_del || p.isDestructiveReplacement(sm)) {
                has_deletion = true;
                break;
            }
        }

        const is_multiline = countLines(complete) > 1;
        if (has_deletion && !is_multiline) {
            return DisplaySuggestion.Diff;
        }

        if (patches.len == 1) {
            const first = patches[0];
            if (first.replacement.len > 0 &&
                first.replacement[first.replacement.len - 1] == '\n' &&
                std.mem.eql(u8, trimWhitespace(first.replacement), trimWhitespace(complete)))
            {
                return DisplaySuggestion.Add;
            }
        }

        const single_exact = patches.len == 1 &&
            std.mem.eql(u8, trimWhitespace(patches[0].replacement), trimWhitespace(complete));
        if (!single_exact && !is_multiline) {
            return DisplaySuggestion.Underline;
        }

        return DisplaySuggestion.None;
    }
}

/// Preprocessed cause snippet payload.
pub struct PreprocessedCause {
    pub snippet: *const Snippet,
    pub source_map: SourceMap,
    pub annotated_lines: std.ArrayList(AnnotatedLineInfo),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.source_map.deinit();
        for (i of 0.._.annotated_lines.items.len) {
            _.annotated_lines.items[i].deinit(alloc);
        }
        _.annotated_lines.deinit(alloc);
    }
}

/// Preprocessed suggestion snippet payload.
pub struct PreprocessedSuggestion {
    pub snippet: *const Snippet,
    pub source_map: SourceMap,
    pub spliced_lines: SplicedLines,
    pub display_suggestion: DisplaySuggestion,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.source_map.deinit();
        _.spliced_lines.deinit(alloc);
    }
}

/// A preprocessed element inside a `PreprocessedGroup`.
pub union(enum) PreprocessedElement {
    Message: *const DiagnosticMessage,
    Cause: PreprocessedCause,
    Suggestion: PreprocessedSuggestion,
    Origin: *const Origin,
    Padding: Padding,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .Cause => |*c| c.deinit(alloc),
            .Suggestion => |*s| s.deinit(alloc),
            .Message, .Origin, .Padding => {},
        }
    }
}

/// A preprocessed `Group` with resolved `primary_path` and `max_depth`.
pub struct PreprocessedGroup {
    pub group: *const Group,
    pub elements: std.ArrayList(PreprocessedElement),
    pub primary_path: ([]const u8)?,
    pub max_depth: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.elements.items.len) {
            _.elements.items[i].deinit(alloc);
        }
        _.elements.deinit(alloc);
    }
}

/// Preprocessed representation of an entire `Report`.
pub struct Preprocessed {
    pub max_line_num: usize?,
    pub report_primary_path: ([]const u8)?,
    pub groups: std.ArrayList(PreprocessedGroup),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.groups.items.len) {
            _.groups.items[i].deinit(alloc);
        }
        _.groups.deinit(alloc);
    }
}

/// Preprocess all groups in a `Report` prior to graphical or no-graphics rendering.
pub fn preprocess(alloc: std.mem.Allocator, groups: []const Group): Preprocessed! {
    let max_line_num: usize? = null;
    let report_primary_path: ([]const u8)? = null;
    let out_groups: std.ArrayList(PreprocessedGroup) = .empty;
    errdefer {
        for (i of 0..out_groups.items.len) out_groups.items[i].deinit(alloc);
        out_groups.deinit(alloc);
    }

    for (g_idx of 0..groups.len) {
        const group_ptr = &groups[g_idx];
        let elements: std.ArrayList(PreprocessedElement) = .empty;
        errdefer {
            for (k of 0..elements.items.len) elements.items[k].deinit(alloc);
            elements.deinit(alloc);
        }

        let has_primary_path = false;
        let primary_path: ([]const u8)? = null;
        let max_depth: usize = 0;

        for (e_idx of 0..group_ptr.elements.items.len) {
            const elem_ptr = &group_ptr.elements.items[e_idx];
            switch (elem_ptr.*) {
                .Message => |*msg| {
                    try elements.append(alloc, PreprocessedElement { .Message = msg });
                },
                .Cause => |*cause| {
                    let sm = try SourceMap.init(alloc, cause.source_text, cause.line_start);
                    errdefer sm.deinit();
                    let ann_res = try sm.annotatedLines(alloc, cause.annotations.items, cause.fold);
                    errdefer ann_res.deinit(alloc);

                    if (cause.line_numbering) {
                        if (cause.fold) {
                            let end: usize = cause.source_text.len;
                            if (cause.annotations.items.len > 0) {
                                end = 0;
                                for (a_i of 0..cause.annotations.items.len) {
                                    end = maxUsize(end, cause.annotations.items[a_i].span.end);
                                }
                                end = minUsize(end, cause.source_text.len);
                            }
                            const cand = cause.line_start + newlineCount(cause.source_text[0..end]);
                            max_line_num = maxUsize(cand, max_line_num orelse 0);
                        } else {
                            const cand = cause.line_start + newlineCount(cause.source_text);
                            max_line_num = maxUsize(cand, max_line_num orelse 0);
                        }
                    }

                    if (!has_primary_path) {
                        has_primary_path = true;
                        primary_path = cause.path;
                    }
                    max_depth = maxUsize(ann_res.max_depth, max_depth);
                    try elements.append(alloc, PreprocessedElement {
                        .Cause = PreprocessedCause {
                            snippet: cause,
                            source_map: sm,
                            annotated_lines: ann_res.lines,
                        },
                    });
                },
                .Suggestion => |*suggestion| {
                    let sm = try SourceMap.init(alloc, suggestion.source_text, suggestion.line_start);
                    const spliced_opt = try sm.spliceLines(alloc, suggestion.patches.items, suggestion.fold);
                    if (spliced_lines := spliced_opt) {
                        const display_suggestion = DisplaySuggestion.compute(
                            spliced_lines.complete,
                            spliced_lines.patches.items,
                            sm,
                        );

                        if (suggestion.line_numbering) {
                            if (suggestion.fold) {
                                if (spliced_lines.patches.items.len > 0) {
                                    const first = spliced_lines.patches.items[0];
                                    const locs = sm.spanToLocations(first.original_span);
                                    const l_start = locs.start;
                                    const nc = newlineCount(spliced_lines.complete);
                                    let sugg_max_line: usize = l_start.line + nc;
                                    switch (display_suggestion) {
                                        .Underline => {
                                            sugg_max_line = l_start.line;
                                        },
                                        .Diff => {
                                            let fl = try sm.spanToLines(alloc, first.span);
                                            defer fl.deinit(alloc);
                                            if (fl.items.len > 0) {
                                                sugg_max_line = fl.items[fl.items.len - 1].line_index;
                                            } else {
                                                sugg_max_line = l_start.line + nc;
                                            }
                                        },
                                        .None, .Add => {
                                            sugg_max_line = l_start.line + nc;
                                        },
                                    }
                                    max_line_num = maxUsize(sugg_max_line, max_line_num orelse 0);
                                }
                            } else {
                                const cand = suggestion.line_start + newlineCount(spliced_lines.complete);
                                max_line_num = maxUsize(cand, max_line_num orelse 0);
                            }
                        }

                        try elements.append(alloc, PreprocessedElement {
                            .Suggestion = PreprocessedSuggestion {
                                snippet: suggestion,
                                source_map: sm,
                                spliced_lines: spliced_lines,
                                display_suggestion: display_suggestion,
                            },
                        });
                    } else {
                        sm.deinit();
                    }
                },
                .Origin => |*origin| {
                    if (!has_primary_path) {
                        has_primary_path = true;
                        primary_path = origin.path;
                    }
                    try elements.append(alloc, PreprocessedElement { .Origin = origin });
                },
                .Padding => |pad| {
                    try elements.append(alloc, PreprocessedElement { .Padding = pad });
                },
            }
        }

        if (report_primary_path == null && primary_path != null) {
            report_primary_path = primary_path;
        }

        try out_groups.append(alloc, PreprocessedGroup {
            group: group_ptr,
            elements: elements,
            primary_path: primary_path,
            max_depth: max_depth,
        });
    }

    return Preprocessed {
        max_line_num: max_line_num,
        report_primary_path: report_primary_path,
        groups: out_groups,
    };
}
