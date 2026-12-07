// Input diagnostic structures: Report, Group, Element, Snippet, Annotation,
// AnnotationKind, Patch, Origin, Padding, and re-exports of Title / DiagnosticMessage.

const std = @import("std");
pub import {
    ERROR_TXT,
    HELP_TXT,
    INFO_TXT,
    NOTE_TXT,
    WARNING_TXT,
    Level,
    LevelInner,
    LevelNameMode,
    Id,
    Title,
    DiagnosticMessage,
    HeaderView,
} from "./level.cp";

/// Half-open byte range `[start, end)` within a snippet's source text.
pub struct Span {
    pub start: usize,
    pub end: usize,

    pub static fn init(start: usize, end: usize): Span {
        return Span { start: start, end: end };
    }

    pub fn len(): usize {
        if (_.end > _.start) return _.end - _.start;
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    pub fn equals(other: Span): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// The type of `Annotation` being applied to a `Snippet`.
pub enum AnnotationKind {
    /// Highlights the primary source span referenced by the Group's Title.
    Primary,
    /// Additional context to help understand the Primary annotation.
    Context,
    /// Prevents the annotated lines from being folded without drawing underlines.
    Visible,

    /// Create an `Annotation` covering the half-open byte span `[start, end)`.
    pub fn span(start: usize, end: usize): Annotation {
        return Annotation {
            span: Span.init(start, end),
            label: null,
            kind: _,
            highlight_source: false,
        };
    }

    /// Create an `Annotation` from a `Span` value.
    pub fn fromSpan(s: Span): Annotation {
        return Annotation {
            span: s,
            label: null,
            kind: _,
            highlight_source: false,
        };
    }

    /// Returns `true` if this annotation kind is `Primary`.
    pub fn isPrimary(): bool {
        return _ == AnnotationKind.Primary;
    }

    /// Returns `true` if this annotation kind is `Visible`.
    pub fn isVisible(): bool {
        return _ == AnnotationKind.Visible;
    }

    /// Numeric rank for deterministic ordering.
    pub fn rank(): u8 {
        switch (_) {
            .Primary => return 0,
            .Context => return 1,
            .Visible => return 2,
        }
    }
}

/// Highlight and describe a byte span of text within a `Snippet`.
pub struct Annotation {
    pub span: Span,
    pub label: ([]const u8)?,
    pub kind: AnnotationKind,
    pub highlight_source: bool,

    /// Construct a new `Annotation` directly.
    pub static fn init(kind: AnnotationKind, start: usize, end: usize): Annotation {
        return Annotation {
            span: Span.init(start, end),
            label: null,
            kind: kind,
            highlight_source: false,
        };
    }

    /// Describe the reason the span is highlighted.
    pub fn withLabel(text: ([]const u8)?): Annotation {
        let res = _.*;
        res.label = text;
        return res;
    }

    /// Alias for `withLabel` matching upstream `Annotation::label`.
    pub fn setLabel(text: ([]const u8)?): Annotation {
        return _.withLabel(text);
    }

    /// Style the source code itself according to the `AnnotationKind`.
    pub fn withHighlightSource(yes: bool): Annotation {
        let res = _.*;
        res.highlight_source = yes;
        return res;
    }
}

/// Suggested edit to a `Snippet` (insertion, deletion, or replacement).
pub struct Patch {
    pub span: Span,
    pub replacement: []const u8,

    /// Splice `replacement` into the `Snippet` at `[start, end)`.
    pub static fn init(start: usize, end: usize, replacement: []const u8): Patch {
        return Patch {
            span: Span.init(start, end),
            replacement: replacement,
        };
    }

    /// Construct a `Patch` from a `Span` and replacement string.
    pub static fn fromSpan(s: Span, replacement: []const u8): Patch {
        return Patch {
            span: s,
            replacement: replacement,
        };
    }
}

/// A source location `Element` in a `Group` (used when source text is unavailable
/// or as the header location of a `Snippet`).
pub struct Origin {
    pub path: ([]const u8)?,
    pub section: ([]const u8)?,
    pub line: usize?,
    pub char_column: usize?,

    /// Create an `Origin` from a file path.
    pub static fn fromPath(path_str: []const u8): Origin {
        return Origin {
            path: path_str,
            section: null,
            line: null,
            char_column: null,
        };
    }

    /// Create an empty `Origin` with no fields set.
    pub static fn empty(): Origin {
        return Origin {
            path: null,
            section: null,
            line: null,
            char_column: null,
        };
    }

    /// Set a named section (e.g. `"cell 1"`) that `line` is relative to.
    pub fn withSection(sec: ([]const u8)?): Origin {
        let res = _.*;
        res.section = sec;
        return res;
    }

    /// Set the 1-based line number to display.
    pub fn withLine(line_num: usize): Origin {
        let res = _.*;
        res.line = line_num;
        return res;
    }

    /// Set the 1-based character column to display (only respected when `line` is set).
    pub fn withCharColumn(col: usize): Origin {
        let res = _.*;
        res.char_column = col;
        return res;
    }
}

/// A whitespace separator `Element` in a `Group`.
pub struct Padding {
    pub _marker: u8,

    pub static fn init(): Padding {
        return Padding { _marker: 0 };
    }
}

/// A source code view `Element` in a `Group`.
/// Can carry either `Annotation`s (for `Element.Cause`) or `Patch`es (for `Element.Suggestion`).
pub struct Snippet {
    pub alloc: std.mem.Allocator,
    pub path: ([]const u8)?,
    pub section: ([]const u8)?,
    pub line_start: usize,
    pub source_text: []const u8,
    pub annotations: std.ArrayList(Annotation),
    pub patches: std.ArrayList(Patch),
    pub line_numbering: bool,
    pub fold: bool,

    /// Create a new `Snippet` wrapping `src` with defaults: `line_start = 1`,
    /// `line_numbering = true`, `fold = true`.
    pub static fn source(alloc: std.mem.Allocator, src: []const u8): Snippet {
        return Snippet {
            alloc: alloc,
            path: null,
            section: null,
            line_start: 1,
            source_text: src,
            annotations: .empty,
            patches: .empty,
            line_numbering: true,
            fold: true,
        };
    }

    /// Release dynamically allocated marker lists.
    pub fn deinit(*_) {
        _.annotations.deinit(_.alloc);
        _.patches.deinit(_.alloc);
    }

    /// Set whether to display line numbers in the gutter (default: `true`).
    pub fn setLineNumbering(*_, yes: bool) {
        _.line_numbering = yes;
    }

    /// Set the 1-based starting line number for the snippet (default: `1`).
    pub fn setLineStart(*_, start_line: usize) {
        _.line_start = start_line;
    }

    /// Set the file path shown in the snippet header.
    pub fn setPath(*_, path_str: ([]const u8)?) {
        _.path = path_str;
    }

    /// Set the container section name shown in the snippet header.
    pub fn setSection(*_, sec: ([]const u8)?) {
        _.section = sec;
    }

    /// Control whether unannotated lines are folded (default: `true`).
    pub fn setFold(*_, yes: bool) {
        _.fold = yes;
    }

    /// Builder-style setter for `line_numbering`.
    pub fn withLineNumbering(yes: bool): Snippet {
        let res = _.*;
        res.line_numbering = yes;
        return res;
    }

    /// Builder-style setter for `line_start`.
    pub fn withLineStart(start_line: usize): Snippet {
        let res = _.*;
        res.line_start = start_line;
        return res;
    }

    /// Builder-style setter for `path`.
    pub fn withPath(path_str: ([]const u8)?): Snippet {
        let res = _.*;
        res.path = path_str;
        return res;
    }

    /// Builder-style setter for `section`.
    pub fn withSection(sec: ([]const u8)?): Snippet {
        let res = _.*;
        res.section = sec;
        return res;
    }

    /// Builder-style setter for `fold`.
    pub fn withFold(yes: bool): Snippet {
        let res = _.*;
        res.fold = yes;
        return res;
    }

    /// Append a single `Annotation` to this snippet.
    pub fn addAnnotation(*_, ann: Annotation): void! {
        try _.annotations.append(_.alloc, ann);
    }

    /// Append a slice of `Annotation`s to this snippet.
    pub fn addAnnotations(*_, anns: []const Annotation): void! {
        try _.annotations.appendSlice(_.alloc, anns);
    }

    /// Append a single `Patch` to this snippet.
    pub fn addPatch(*_, p: Patch): void! {
        try _.patches.append(_.alloc, p);
    }

    /// Append a slice of `Patch`es to this snippet.
    pub fn addPatches(*_, ps: []const Patch): void! {
        try _.patches.appendSlice(_.alloc, ps);
    }

    /// Derive an `Origin` from this snippet's `path` and `section`, if either is present.
    pub fn toOrigin(): Origin? {
        if (_.path == null && _.section == null) {
            return null;
        }
        return Origin {
            path: _.path,
            section: _.section,
            line: null,
            char_column: null,
        };
    }

    /// Deep-copy this snippet's marker lists using `alloc`.
    pub fn clone(alloc: std.mem.Allocator): Snippet! {
        let out = Snippet {
            alloc: alloc,
            path: _.path,
            section: _.section,
            line_start: _.line_start,
            source_text: _.source_text,
            annotations: .empty,
            patches: .empty,
            line_numbering: _.line_numbering,
            fold: _.fold,
        };
        try out.annotations.appendSlice(alloc, _.annotations.items);
        try out.patches.appendSlice(alloc, _.patches.items);
        return out;
    }
}

/// A section of content within a `Group`.
pub union(enum) Element {
    Message: DiagnosticMessage,
    Cause: Snippet,
    Suggestion: Snippet,
    Origin: Origin,
    Padding: Padding,

    /// Release any heap allocations owned by this element.
    pub fn deinit(*_) {
        switch (_.*) {
            .Cause => |*s| s.deinit(),
            .Suggestion => |*s| s.deinit(),
            .Message, .Origin, .Padding => {},
        }
    }
}

/// A `Title` with supporting context `Element`s within a `Report`.
pub struct Group {
    pub alloc: std.mem.Allocator,
    pub primary_level: Level,
    pub title: Title?,
    pub elements: std.ArrayList(Element),

    /// Create a `Group` with a `Title`, deriving `primary_level` from the title's level.
    pub static fn withTitle(alloc: std.mem.Allocator, title_val: Title): Group {
        return Group {
            alloc: alloc,
            primary_level: title_val.level,
            title: title_val,
            elements: .empty,
        };
    }

    /// Create a title-less `Group` with a primary `Level`.
    pub static fn withLevel(alloc: std.mem.Allocator, level_val: Level): Group {
        return Group {
            alloc: alloc,
            primary_level: level_val,
            title: null,
            elements: .empty,
        };
    }

    /// Free all owned elements and the element list.
    pub fn deinit(*_) {
        for (i of 0.._.elements.items.len) {
            _.elements.items[i].deinit();
        }
        _.elements.deinit(_.alloc);
    }

    /// Append an `Element` to this group.
    pub fn addElement(*_, elem: Element): void! {
        try _.elements.append(_.alloc, elem);
    }

    /// Append a `DiagnosticMessage` element to this group.
    pub fn addMessage(*_, msg: DiagnosticMessage): void! {
        try _.elements.append(_.alloc, Element { .Message = msg });
    }

    /// Append a cause `Snippet` (annotated source) element to this group.
    pub fn addCause(*_, snip: Snippet): void! {
        try _.elements.append(_.alloc, Element { .Cause = snip });
    }

    /// Append a suggestion `Snippet` (patched source) element to this group.
    pub fn addSuggestion(*_, snip: Snippet): void! {
        try _.elements.append(_.alloc, Element { .Suggestion = snip });
    }

    /// Append an `Origin` element to this group.
    pub fn addOrigin(*_, orig: Origin): void! {
        try _.elements.append(_.alloc, Element { .Origin = orig });
    }

    /// Append a `Padding` element to this group.
    pub fn addPadding(*_): void! {
        try _.elements.append(_.alloc, Element { .Padding = Padding.init() });
    }

    /// Returns `true` if this group has neither a title nor any elements.
    pub fn isEmpty(): bool {
        return _.elements.items.len == 0 && _.title == null;
    }
}

/// A diagnostic report consisting of one primary `Group` followed by optional secondary `Group`s.
pub type Report = []const Group;

/// Helper to compare two optional byte slices for equality.
pub fn optStrEql(a: ([]const u8)?, b: ([]const u8)?): bool {
    if (sa := a) {
        if (sb := b) {
            return std.mem.eql(u8, sa, sb);
        }
        return false;
    }
    return b == null;
}

/// Helper to compare two `Option<Option<&str>>`-like path pairs (outer optional + inner optional).
pub fn optOptStrEql(has_a: bool, a: ([]const u8)?, has_b: bool, b: ([]const u8)?): bool {
    if (has_a != has_b) return false;
    if (!has_a) return true;
    return optStrEql(a, b);
}
