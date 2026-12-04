// Source: crates.io/pulldown-cmark (https://github.com/pulldown-cmark/pulldown-cmark)
// lib/md/events.cp — Pull-parser Event, Tag, TagEnd, Options bitflags, and extension types

import { CowStr } from "./strings.cp";

/// Feature flag enabling GFM blockquote alert kinds (`[!NOTE]`, `[!TIP]`, etc.).
const FEATURE_GFM_ALERTS: bool = true;

/// Feature flag enabling YAML / TOML (`+++`) metadata blocks.
const FEATURE_METADATA_BLOCKS: bool = true;

/// Feature flag enabling heading attribute extensions (`#id .class key=val`).
const FEATURE_HEADING_ATTRS: bool = true;

/// Feature flag enabling Obsidian-style wikilink metadata.
const FEATURE_WIKILINKS: bool = true;

/// Feature flag enabling CJK-friendly emphasis option flag.
const FEATURE_CJK_EMPHASIS: bool = true;

/// Bitflags struct controlling optional CommonMark extensions in `pulldown-cmark`.
///
/// Mirrors `pulldown_cmark::Options` 1:1.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Options {
    /// Underlying 32-bit flag mask.
    pub bits: u32 = 0,

    /// Enables GitHub Flavored Markdown tables.
    pub const ENABLE_TABLES: u32 = 1 << 1;

    /// Enables GitHub-compatible footnote syntax (`[^1]` / `[^1]: ...`).
    pub const ENABLE_FOOTNOTES: u32 = 1 << 2;

    /// Enables strikethrough (`~~deleted~~`).
    pub const ENABLE_STRIKETHROUGH: u32 = 1 << 3;

    /// Enables GFM task lists (`- [ ]` / `- [x]`).
    pub const ENABLE_TASKLISTS: u32 = 1 << 4;

    /// Enables ASCII punctuation replacement with typographic smart punctuation
    /// (`--` → `–`, `---` → `—`, `...` → `…`, smart quotes).
    pub const ENABLE_SMART_PUNCTUATION: u32 = 1 << 5;

    /// Enables heading attributes (`# text { #id .class key=val }`).
    pub const ENABLE_HEADING_ATTRIBUTES: u32 = 1 << 6;

    /// Enables YAML-style frontmatter metadata blocks delimited by `---` / `---` or `...`.
    pub const ENABLE_YAML_STYLE_METADATA_BLOCKS: u32 = 1 << 7;

    /// Enables TOML-style frontmatter metadata blocks delimited by `+++` / `+++`.
    pub const ENABLE_PLUSES_DELIMITED_METADATA_BLOCKS: u32 = 1 << 8;

    /// Enables legacy pulldown-cmark footnote syntax (implies `ENABLE_FOOTNOTES`).
    pub const ENABLE_OLD_FOOTNOTES: u32 = (1 << 9) | (1 << 2);

    /// Enables TeX inline (`$...$`) and display (`$$...$$`) math events.
    pub const ENABLE_MATH: u32 = 1 << 10;

    /// Enables misc GFM features such as GitHub alert blockquotes (`> [!NOTE]`).
    pub const ENABLE_GFM: u32 = 1 << 11;

    /// Enables CommonMark-HS-Extensions compatible definition lists (`term\n: def`).
    pub const ENABLE_DEFINITION_LIST: u32 = 1 << 12;

    /// Enables superscript (`^sup^`).
    pub const ENABLE_SUPERSCRIPT: u32 = 1 << 13;

    /// Enables subscript (`~sub~`).
    pub const ENABLE_SUBSCRIPT: u32 = 1 << 14;

    /// Enables Obsidian-style wikilinks (`[[page]]` and `[[page|alias]]`).
    pub const ENABLE_WIKILINKS: u32 = 1 << 15;

    /// Enables colon-delimited container extension blocks (`:::spoiler`).
    pub const ENABLE_CONTAINER_EXTENSIONS: u32 = 1 << 16;

    /// Enables highlight spans (`==highlighted==` → `<mark>`).
    pub const ENABLE_HIGHLIGHT: u32 = 1 << 17;

    /// Enables CommonMark CJK-friendly emphasis heuristics.
    pub const ENABLE_CJK_FRIENDLY_EMPHASIS: u32 = 1 << 18;

    /// Returns an `Options` value with no extensions enabled (pure CommonMark 0.31.2).
    pub static fn empty(): Options {
        return Options{ bits: 0 };
    }

    /// Constructs `Options` from raw bitflags.
    pub static fn fromBits(bits: u32): Options {
        return Options{ bits: bits };
    }

    /// Returns an `Options` value with all standard GFM extensions enabled.
    pub static fn gfm(): Options {
        return Options{
            bits: Options.ENABLE_TABLES | Options.ENABLE_FOOTNOTES | Options.ENABLE_STRIKETHROUGH | Options.ENABLE_TASKLISTS | Options.ENABLE_GFM,
        };
    }

    /// Returns an `Options` value with every extension enabled (using modern GFM footnotes).
    pub static fn all(): Options {
        return Options{
            bits: Options.ENABLE_TABLES
                | Options.ENABLE_FOOTNOTES
                | Options.ENABLE_STRIKETHROUGH
                | Options.ENABLE_TASKLISTS
                | Options.ENABLE_SMART_PUNCTUATION
                | Options.ENABLE_HEADING_ATTRIBUTES
                | Options.ENABLE_YAML_STYLE_METADATA_BLOCKS
                | Options.ENABLE_PLUSES_DELIMITED_METADATA_BLOCKS
                | Options.ENABLE_MATH
                | Options.ENABLE_GFM
                | Options.ENABLE_DEFINITION_LIST
                | Options.ENABLE_SUPERSCRIPT
                | Options.ENABLE_SUBSCRIPT
                | Options.ENABLE_WIKILINKS
                | Options.ENABLE_CONTAINER_EXTENSIONS
                | Options.ENABLE_HIGHLIGHT
                | Options.ENABLE_CJK_FRIENDLY_EMPHASIS,
        };
    }

    /// Returns `true` if all bits in `flag` are set in `_.bits`.
    pub fn contains(flag: u32): bool {
        return (_.bits & flag) == flag;
    }

    /// Returns `true` if any bit in `flag` is set in `_.bits`.
    pub fn intersects(flag: u32): bool {
        return (_.bits & flag) != 0;
    }

    /// Returns `true` if no extension flags are enabled.
    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    /// Enables all bits in `flag`.
    pub fn insert(*_, flag: u32) {
        _.bits |= flag;
    }

    /// Disables all bits in `flag`.
    pub fn remove(*_, flag: u32) {
        _.bits &= ~flag;
    }

    /// Returns a new `Options` with the union of `_.bits` and `other.bits`.
    pub fn unionWith(other: Options): Options {
        return Options{ bits: _.bits | other.bits };
    }

    /// Returns a new `Options` with the intersection of `_.bits` and `other.bits`.
    pub fn intersection(other: Options): Options {
        return Options{ bits: _.bits & other.bits };
    }

    /// Returns `true` when modern GFM footnote syntax is active (not legacy footnotes).
    pub fn hasGfmFootnotes(): bool {
        return _.contains(Options.ENABLE_FOOTNOTES) && !_.contains(Options.ENABLE_OLD_FOOTNOTES);
    }

    /// Returns `true` when CJK-friendly emphasis heuristics are enabled.
    @cfg(FEATURE_CJK_EMPHASIS)
    pub fn hasCjkFriendlyEmphasis(): bool {
        return _.contains(Options.ENABLE_CJK_FRIENDLY_EMPHASIS);
    }
}

/// Kind of code block (indented or fenced with an optional info string).
///
/// Mirrors `pulldown_cmark::CodeBlockKind<'a>`.
@[derive(Clone, Copy, Debug)]
pub enum CodeBlockKind {
    /// An indented code block (4 spaces or 1 tab).
    Indented,
    /// A fenced code block (` ``` ` or `~~~`) with its info string (which may be empty).
    Fenced(CowStr),

    /// Returns `true` if this is an indented code block.
    pub fn isIndented(): bool {
        switch (_) {
            .Indented => return true,
            .Fenced => return false,
        }
    }

    /// Returns `true` if this is a fenced code block.
    pub fn isFenced(): bool {
        switch (_) {
            .Indented => return false,
            .Fenced => return true,
        }
    }

    /// Returns the fenced info string, or `""` for indented code blocks.
    pub fn infoString(): []const u8 {
        switch (_) {
            .Indented => return "",
            .Fenced => |info| return info.asStr(),
        }
    }
}

/// GitHub Flavored Markdown alert blockquote kind (`> [!NOTE]`, etc.).
///
/// Mirrors `pulldown_cmark::BlockQuoteKind`.
@cfg(FEATURE_GFM_ALERTS)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum BlockQuoteKind: u8 {
    /// `> [!NOTE]`
    Note = 0,
    /// `> [!TIP]`
    Tip = 1,
    /// `> [!IMPORTANT]`
    Important = 2,
    /// `> [!WARNING]`
    Warning = 3,
    /// `> [!CAUTION]`
    Caution = 4,

    /// Returns the CSS class name emitted by `pulldown-cmark`'s HTML writer.
    pub fn htmlClass(): []const u8 {
        switch (_) {
            .Note => return "markdown-alert-note",
            .Tip => return "markdown-alert-tip",
            .Important => return "markdown-alert-important",
            .Warning => return "markdown-alert-warning",
            .Caution => return "markdown-alert-caution",
        }
    }

    /// Parses a GFM alert keyword (case-insensitive ASCII: `NOTE`, `TIP`, `IMPORTANT`, `WARNING`, `CAUTION`).
    pub static fn fromTag(tag: []const u8): BlockQuoteKind? {
        if (eqlAsciiIgnoreCase(tag, "note")) return BlockQuoteKind.Note;
        if (eqlAsciiIgnoreCase(tag, "tip")) return BlockQuoteKind.Tip;
        if (eqlAsciiIgnoreCase(tag, "important")) return BlockQuoteKind.Important;
        if (eqlAsciiIgnoreCase(tag, "warning")) return BlockQuoteKind.Warning;
        if (eqlAsciiIgnoreCase(tag, "caution")) return BlockQuoteKind.Caution;
        return null;
    }
}

/// Container extension block kind (`:::name` vs `:::spoiler`).
///
/// Mirrors `pulldown_cmark::ContainerKind`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum ContainerKind: u8 {
    /// Default `<div class="...">` container.
    Default = 0,
    /// Collapsible `<details><summary>...</summary>` spoiler container.
    Spoiler = 1,
}

/// Frontmatter metadata block delimiter style.
///
/// Mirrors `pulldown_cmark::MetadataBlockKind`.
@cfg(FEATURE_METADATA_BLOCKS)
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum MetadataBlockKind: u8 {
    /// YAML-style frontmatter delimited by `---` / (`---` or `...`).
    YamlStyle = 0,
    /// TOML-style frontmatter delimited by `+++` / `+++`.
    PlusesStyle = 1,
}

/// Markdown heading level (`h1` through `h6`).
///
/// Mirrors `pulldown_cmark::HeadingLevel`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum HeadingLevel: u8 {
    H1 = 1,
    H2 = 2,
    H3 = 3,
    H4 = 4,
    H5 = 5,
    H6 = 6,

    /// Converts an integer `1..=6` to `HeadingLevel`, or returns `null` if out of range.
    pub static fn fromUsize(value: usize): HeadingLevel? {
        if (value == 1) return HeadingLevel.H1;
        if (value == 2) return HeadingLevel.H2;
        if (value == 3) return HeadingLevel.H3;
        if (value == 4) return HeadingLevel.H4;
        if (value == 5) return HeadingLevel.H5;
        if (value == 6) return HeadingLevel.H6;
        return null;
    }

    /// Returns the numeric heading level `1..=6`.
    pub fn asU8(): u8 {
        switch (_) {
            .H1 => return 1,
            .H2 => return 2,
            .H3 => return 3,
            .H4 => return 4,
            .H5 => return 5,
            .H6 => return 6,
        }
    }

    /// Returns the lowercase HTML tag name (`"h1"` .. `"h6"`).
    pub fn tagName(): []const u8 {
        switch (_) {
            .H1 => return "h1",
            .H2 => return "h2",
            .H3 => return "h3",
            .H4 => return "h4",
            .H5 => return "h5",
            .H6 => return "h6",
        }
    }
}

/// Error value representing an out-of-range heading level (outside `1..=6`).
///
/// Mirrors `pulldown_cmark::InvalidHeadingLevel`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct InvalidHeadingLevel {
    /// The invalid numeric value supplied by the caller.
    pub value: usize,
}

/// Custom key/value attribute parsed from a heading attribute block (`{ key=value }`).
@cfg(FEATURE_HEADING_ATTRS)
@[derive(Clone, Copy, Debug)]
pub struct HeadingAttribute {
    /// Attribute name.
    pub name: CowStr,
    /// Optional attribute value (`null` for valueless boolean attributes).
    pub value: CowStr? = null,
}

/// Payload for `Tag.Heading`, carrying level, optional `#id`, `.classes`, and custom `attrs`.
@cfg(FEATURE_HEADING_ATTRS)
@[derive(Clone, Copy, Debug)]
pub struct HeadingTagData {
    /// Heading level `H1`..`H6`.
    pub level: HeadingLevel,
    /// Optional `#id` identifier.
    pub id: CowStr? = null,
    /// Slice of `.class` names.
    pub classes: []const CowStr = &.{},
    /// Slice of custom `key=value` attributes.
    pub attrs: []const HeadingAttribute = &.{},
}

/// Type specifier for inline, reference, autolink, email, and wikilink links.
///
/// Mirrors `pulldown_cmark::LinkType`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum LinkType: u8 {
    /// Inline link like `[foo](bar)`.
    Inline = 0,
    /// Reference link like `[foo][bar]`.
    Reference = 1,
    /// Reference link without a document definition, resolved by `ParserCallbacks`.
    ReferenceUnknown = 2,
    /// Collapsed reference link like `[foo][]`.
    Collapsed = 3,
    /// Collapsed link resolved by `ParserCallbacks`.
    CollapsedUnknown = 4,
    /// Shortcut reference link like `[foo]`.
    Shortcut = 5,
    /// Shortcut link resolved by `ParserCallbacks`.
    ShortcutUnknown = 6,
    /// Autolink like `<https://example.com>`.
    Autolink = 7,
    /// Email autolink like `<user@example.org>`.
    Email = 8,
    /// Unpiped Obsidian wikilink like `[[page]]`.
    WikiLink = 9,
    /// Piped Obsidian wikilink like `[[page|alias]]`.
    WikiLinkPiped = 10,

    /// Maps a reference/collapsed/shortcut link type to its `*Unknown` counterpart.
    pub fn toUnknown(): LinkType {
        switch (_) {
            .Reference => return LinkType.ReferenceUnknown,
            .Collapsed => return LinkType.CollapsedUnknown,
            .Shortcut => return LinkType.ShortcutUnknown,
            else => return _,
        }
    }

    /// Returns `true` if this link is an Obsidian wikilink (`WikiLink` or `WikiLinkPiped`).
    @cfg(FEATURE_WIKILINKS)
    pub fn isWikiLink(): bool {
        return _ == LinkType.WikiLink || _ == LinkType.WikiLinkPiped;
    }

    /// Returns `true` if this is a piped wikilink (`[[target|display]]`).
    @cfg(FEATURE_WIKILINKS)
    pub fn hasPothole(): bool {
        return _ == LinkType.WikiLinkPiped;
    }
}

/// Payload for `Tag.Link` and `Tag.Image`.
@[derive(Clone, Copy, Debug)]
pub struct LinkTagData {
    /// Kind of Markdown link syntax.
    pub link_type: LinkType,
    /// Destination URL.
    pub dest_url: CowStr,
    /// Optional title attribute (empty if omitted).
    pub title: CowStr = CowStr.empty(),
    /// Reference identifier (e.g. `world` in `[hello][world]`).
    pub id: CowStr = CowStr.empty(),
}

/// Payload for `Tag.ContainerBlock`.
@[derive(Clone, Copy, Debug)]
pub struct ContainerBlockData {
    /// Whether this is a default `<div>` or `<details>` spoiler container.
    pub kind: ContainerKind,
    /// Container class name or spoiler summary text.
    pub label: CowStr,
}

/// Table column text alignment.
///
/// Mirrors `pulldown_cmark::Alignment`.
@[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Alignment: u8 {
    /// Default (unspecified) alignment.
    None = 0,
    /// Left-aligned (`:---`).
    Left = 1,
    /// Center-aligned (`:---:`).
    Center = 2,
    /// Right-aligned (`---:`).
    Right = 3,
}

/// Opening tag for Markdown container elements that can enclose nested events.
///
/// Mirrors `pulldown_cmark::Tag<'a>` 1:1.
@[derive(Clone, Copy, Debug)]
pub enum Tag {
    /// A paragraph of text and inline elements.
    Paragraph,
    /// A heading (`#`..`######` or setext) with optional attributes.
    Heading(HeadingTagData),
    /// A block quote, optionally tagged with a GFM alert kind.
    BlockQuote(BlockQuoteKind?),
    /// A fenced or indented code block.
    CodeBlock(CodeBlockKind),
    /// A colon-delimited container extension block.
    ContainerBlock(ContainerBlockData),
    /// A raw HTML block.
    HtmlBlock,
    /// An unordered (`null`) or ordered (`start_number`) list.
    List(u64?),
    /// A list item (`<li>`).
    Item,
    /// A footnote definition with its label.
    FootnoteDefinition(CowStr),
    /// A definition list (`<dl>`).
    DefinitionList,
    /// A definition list term (`<dt>`).
    DefinitionListTitle,
    /// A definition list description (`<dd>`).
    DefinitionListDefinition,
    /// A GFM table with column alignments.
    Table([]const Alignment),
    /// A GFM table header (`<thead>`).
    TableHead,
    /// A GFM table row (`<tr>`).
    TableRow,
    /// A GFM table cell (`<th>` or `<td>`).
    TableCell,
    /// Emphasis (`<em>`).
    Emphasis,
    /// Strong emphasis (`<strong>`).
    Strong,
    /// Strikethrough (`<del>`).
    Strikethrough,
    /// Highlight (`<mark>`).
    Highlight,
    /// Superscript (`<sup>`).
    Superscript,
    /// Subscript (`<sub>`).
    Subscript,
    /// Hyperlink (`<a>`).
    Link(LinkTagData),
    /// Image (`<img>`).
    Image(LinkTagData),
    /// Frontmatter metadata block (`---` or `+++`).
    MetadataBlock(MetadataBlockKind),

    /// Converts this opening `Tag` to its matching closing `TagEnd`.
    pub fn toEnd(): TagEnd {
        switch (_) {
            .Paragraph => return TagEnd.Paragraph,
            .Heading => |h| return TagEnd{ .Heading = h.level },
            .BlockQuote => |kind| return TagEnd{ .BlockQuote = kind },
            .CodeBlock => return TagEnd.CodeBlock,
            .ContainerBlock => |c| return TagEnd{ .ContainerBlock = c.kind },
            .HtmlBlock => return TagEnd.HtmlBlock,
            .List => |start| return TagEnd{ .List = start != null },
            .Item => return TagEnd.Item,
            .FootnoteDefinition => return TagEnd.FootnoteDefinition,
            .DefinitionList => return TagEnd.DefinitionList,
            .DefinitionListTitle => return TagEnd.DefinitionListTitle,
            .DefinitionListDefinition => return TagEnd.DefinitionListDefinition,
            .Table => return TagEnd.Table,
            .TableHead => return TagEnd.TableHead,
            .TableRow => return TagEnd.TableRow,
            .TableCell => return TagEnd.TableCell,
            .Emphasis => return TagEnd.Emphasis,
            .Strong => return TagEnd.Strong,
            .Strikethrough => return TagEnd.Strikethrough,
            .Highlight => return TagEnd.Highlight,
            .Superscript => return TagEnd.Superscript,
            .Subscript => return TagEnd.Subscript,
            .Link => return TagEnd.Link,
            .Image => return TagEnd.Image,
            .MetadataBlock => |kind| return TagEnd{ .MetadataBlock = kind },
        }
    }
}

/// Compact closing tag paired with a preceding `Tag`.
///
/// Mirrors `pulldown_cmark::TagEnd` 1:1.
@[derive(Clone, Copy, Debug)]
pub enum TagEnd {
    Paragraph,
    Heading(HeadingLevel),
    BlockQuote(BlockQuoteKind?),
    CodeBlock,
    ContainerBlock(ContainerKind),
    HtmlBlock,
    /// `true` for ordered lists (`</ol>`), `false` for unordered lists (`</ul>`).
    List(bool),
    Item,
    FootnoteDefinition,
    DefinitionList,
    DefinitionListTitle,
    DefinitionListDefinition,
    Table,
    TableHead,
    TableRow,
    TableCell,
    Emphasis,
    Strong,
    Strikethrough,
    Highlight,
    Superscript,
    Subscript,
    Link,
    Image,
    MetadataBlock(MetadataBlockKind),

    /// Returns `true` if this closing tag terminates a block-level element.
    pub fn isBlock(): bool {
        switch (_) {
            .Emphasis, .Strong, .Strikethrough, .Highlight, .Superscript, .Subscript, .Link, .Image => return false,
            else => return true,
        }
    }
}

/// Markdown pull-parser events emitted in preorder traversal of the document tree.
///
/// Mirrors `pulldown_cmark::Event<'a>` 1:1.
@[derive(Clone, Copy, Debug)]
pub enum Event {
    /// Start of a tagged container element.
    Start(Tag),
    /// End of a tagged container element.
    End(TagEnd),
    /// A text node.
    Text(CowStr),
    /// An inline code span (`` `code` ``).
    Code(CowStr),
    /// An inline TeX math span (`$math$`).
    InlineMath(CowStr),
    /// A display TeX math span (`$$math$$`).
    DisplayMath(CowStr),
    /// A raw HTML block line.
    Html(CowStr),
    /// An inline raw HTML tag/comment.
    InlineHtml(CowStr),
    /// A footnote reference (`[^label]`).
    FootnoteReference(CowStr),
    /// A soft line break.
    SoftBreak,
    /// A hard line break (`<br />`).
    HardBreak,
    /// A thematic break / horizontal rule (`<hr />`).
    Rule,
    /// A GFM task list checkbox (`true` = checked, `false` = unchecked).
    TaskListMarker(bool),

    /// Returns `true` if this event is `Event.Text`.
    pub fn isText(): bool {
        switch (_) {
            .Text => return true,
            else => return false,
        }
    }

    /// Returns `true` if this event is `Event.Start`.
    pub fn isStart(): bool {
        switch (_) {
            .Start => return true,
            else => return false,
        }
    }

    /// Returns `true` if this event is `Event.End`.
    pub fn isEnd(): bool {
        switch (_) {
            .End => return true,
            else => return false,
        }
    }
}

/// Internal ASCII case-insensitive equality helper.
fn eqlAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
        i += 1;
    }
    return true;
}
