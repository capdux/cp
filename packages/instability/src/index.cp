// Source: crates.io/instability@0.3.14 (https://github.com/ratatui/instability, MIT) | Upstream LOC: 567 -> CP LOC: 455 (80.2%)
// API stability attribute processor: `UnstableAttribute`, `StableAttribute`, `ItemDecl`, visibility gating, and doc generation.

const std = @import("std");

/// Visibility of an annotated item (mirrors `syn::Visibility`).
pub enum Visibility {
    Public,
    Crate,
    Restricted,
    Inherited,

    pub fn isPublic(): bool {
        return _ == Visibility.Public;
    }

    pub fn asKeyword(): []const u8 {
        return switch (_) {
            .Public => "pub ",
            .Crate => "pub(crate) ",
            .Restricted => "pub(super) ",
            .Inherited => "",
        };
    }
}

/// Kind of Rust/CP item that can carry `#[instability::unstable]` or `#[instability::stable]`.
pub enum ItemKind {
    Type,
    Enum,
    Struct,
    Fn,
    Mod,
    Trait,
    Const,
    Static,
    Use,
    Impl,

    pub fn keyword(): []const u8 {
        return switch (_) {
            .Type => "type",
            .Enum => "enum",
            .Struct => "struct",
            .Fn => "fn",
            .Mod => "mod",
            .Trait => "trait",
            .Const => "const",
            .Static => "static",
            .Use => "use",
            .Impl => "impl",
        };
    }

    /// Lint names suppressed on the hidden `pub(crate)` fallback item (mirrors `ItemLike::allowed_lints`).
    pub fn allowedLint(): ([]const u8)? {
        return switch (_) {
            .Type, .Enum, .Struct, .Fn, .Mod, .Trait, .Const, .Static => "dead_code",
            .Use => "unused_imports",
            .Impl => null,
        };
    }

    /// True if `#[stable]` / `#[unstable]` should skip injecting doc attributes (`pub use` re-exports).
    pub fn skipsDocInjection(): bool {
        return _ == ItemKind.Use;
    }
}

/// Child field/variant visibility descriptor (e.g. struct fields whose visibility tracks the parent item).
pub struct ChildField {
    pub name: []const u8,
    pub ty: []const u8,
    pub visibility: Visibility,

    pub static fn init(name: []const u8, ty: []const u8, visibility: Visibility): ChildField {
        return ChildField{ .name = name, .ty = ty, .visibility = visibility };
    }
}

/// Lightweight item declaration passed to `UnstableAttribute` / `StableAttribute` expanders.
pub struct ItemDecl {
    pub kind: ItemKind,
    pub visibility: Visibility,
    pub name: []const u8,
    pub body: []const u8,
    pub doc_comment: ([]const u8)?,
    pub fields: ([]const ChildField)?,

    pub static fn init(kind: ItemKind, visibility: Visibility, name: []const u8, body: []const u8): ItemDecl {
        return ItemDecl{
            .kind = kind,
            .visibility = visibility,
            .name = name,
            .body = body,
            .doc_comment = null,
            .fields = null,
        };
    }

    pub fn withDoc(doc: []const u8): ItemDecl {
        return ItemDecl{
            .kind = _.kind,
            .visibility = _.visibility,
            .name = _.name,
            .body = _.body,
            .doc_comment = doc,
            .fields = _.fields,
        };
    }

    pub fn withFields(fields: []const ChildField): ItemDecl {
        return ItemDecl{
            .kind = _.kind,
            .visibility = _.visibility,
            .name = _.name,
            .body = _.body,
            .doc_comment = _.doc_comment,
            .fields = fields,
        };
    }

    pub fn isPublic(): bool {
        return _.visibility.isPublic();
    }

    /// Render the item with an overridden visibility (also downgrading `pub` struct fields to match).
    pub fn render(allocator: std.mem.Allocator, vis_override: Visibility?): ![]u8 {
        const eff_vis = vis_override orelse _.visibility;
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        if (doc := _.doc_comment) {
            try appendDocAttr(allocator, &out, doc);
        }

        if (_.kind == ItemKind.Impl) {
            const line = try std.fmt.allocPrint(allocator, "impl {s} {s}", .{ _.name, _.body });
            defer { unsafe { allocator.free(line); } }
            try out.appendSlice(allocator, line);
            return out.toOwnedSlice(allocator);
        }

        const header = try std.fmt.allocPrint(allocator, "{s}{s} {s}", .{
            eff_vis.asKeyword(),
            _.kind.keyword(),
            _.name,
        });
        defer { unsafe { allocator.free(header); } }
        try out.appendSlice(allocator, header);

        if (flds := _.fields) {
            try out.appendSlice(allocator, " {\n");
            let i: usize = 0;
            while (i < flds.len) {
                const fvis = if (flds[i].visibility.isPublic()) eff_vis else flds[i].visibility;
                const fline = try std.fmt.allocPrint(allocator, "    {s}{s}: {s},\n", .{
                    fvis.asKeyword(),
                    flds[i].name,
                    flds[i].ty,
                });
                defer { unsafe { allocator.free(fline); } }
                try out.appendSlice(allocator, fline);
                i += 1;
            }
            try out.append(allocator, '}');
        } else if (_.body.len > 0) {
            try out.append(allocator, ' ');
            try out.appendSlice(allocator, _.body);
        }
        return out.toOwnedSlice(allocator);
    }
}

/// Configuration for `#[instability::unstable(feature = "...", issue = "...")]`.
pub struct UnstableAttribute {
    pub feature: ([]const u8)?,
    pub issue: ([]const u8)?,
    pub disable_unstable_docs: bool,

    pub static fn default(): UnstableAttribute {
        return UnstableAttribute{
            .feature = null,
            .issue = null,
            .disable_unstable_docs = false,
        };
    }

    pub static fn init(feature: ([]const u8)?, issue: ([]const u8)?): UnstableAttribute {
        return UnstableAttribute{
            .feature = feature,
            .issue = issue,
            .disable_unstable_docs = false,
        };
    }

    pub fn withDisableUnstableDocs(flag: bool): UnstableAttribute {
        return UnstableAttribute{
            .feature = _.feature,
            .issue = _.issue,
            .disable_unstable_docs = flag,
        };
    }

    /// Return `"unstable"` when `feature == null`, or `"unstable-<feature>"` otherwise.
    pub fn featureFlag(allocator: std.mem.Allocator): ![]u8 {
        if (name := _.feature) {
            if (name.len > 0) {
                return std.fmt.allocPrint(allocator, "unstable-{s}", .{name});
            }
        }
        return unsafe { allocator.dupe(u8, "unstable") };
    }

    /// Generate the Markdown `# Stability` documentation section for an unstable item.
    pub fn stabilityDoc(allocator: std.mem.Allocator): ![]u8 {
        const flag = try _.featureFlag(allocator);
        defer { unsafe { allocator.free(flag); } }
        return std.fmt.allocPrint(
            allocator,
            "# Stability\n\n**This API is marked as unstable** and is only available when the `{s}`\ncrate feature is enabled. This comes with no stability guarantees, and could be changed\nor removed at any time.",
            .{flag},
        );
    }

    /// Generate the optional tracking-issue doc line (`The tracking issue is: \`...\`.`).
    pub fn issueDoc(allocator: std.mem.Allocator): !(([]u8)?) {
        if (iss := _.issue) {
            return try std.fmt.allocPrint(allocator, "The tracking issue is: `{s}`.", .{iss});
        }
        return null;
    }

    /// Expand an item with `#[instability::unstable]` cfg gates, docsrs attr, and `pub(crate)` fallback.
    pub fn expand(allocator: std.mem.Allocator, item: ItemDecl): ![]u8 {
        if (item.kind == ItemKind.Impl) {
            return _.expandImpl(allocator, item);
        }
        if (!item.isPublic()) {
            return item.render(allocator, null);
        }

        const flag = try _.featureFlag(allocator);
        defer { unsafe { allocator.free(flag); } }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        // Public gated branch
        if (_.disable_unstable_docs) {
            const g1 = try std.fmt.allocPrint(allocator, "#[cfg(feature = \"{s}\")]\n", .{flag});
            defer { unsafe { allocator.free(g1); } }
            try out.appendSlice(allocator, g1);
        } else {
            const g1 = try std.fmt.allocPrint(allocator, "#[cfg(any(doc, feature = \"{s}\"))]\n", .{flag});
            defer { unsafe { allocator.free(g1); } }
            try out.appendSlice(allocator, g1);
        }
        const docsrs = try std.fmt.allocPrint(allocator, "#[cfg_attr(docsrs, doc(cfg(feature = \"{s}\")))]\n", .{flag});
        defer { unsafe { allocator.free(docsrs); } }
        try out.appendSlice(allocator, docsrs);

        if (!item.kind.skipsDocInjection()) {
            const sdoc = try _.stabilityDoc(allocator);
            defer { unsafe { allocator.free(sdoc); } }
            try appendDocAttr(allocator, &out, sdoc);
            if (idoc := try _.issueDoc(allocator)) {
                defer { unsafe { allocator.free(idoc); } }
                try appendDocAttr(allocator, &out, idoc);
            }
        }

        const pub_src = try item.render(allocator, null);
        defer { unsafe { allocator.free(pub_src); } }
        try out.appendSlice(allocator, pub_src);
        try out.appendSlice(allocator, "\n\n");

        // Hidden pub(crate) fallback branch
        if (_.disable_unstable_docs) {
            const g2 = try std.fmt.allocPrint(allocator, "#[cfg(not(feature = \"{s}\"))]\n", .{flag});
            defer { unsafe { allocator.free(g2); } }
            try out.appendSlice(allocator, g2);
        } else {
            const g2 = try std.fmt.allocPrint(allocator, "#[cfg(not(any(doc, feature = \"{s}\")))]\n", .{flag});
            defer { unsafe { allocator.free(g2); } }
            try out.appendSlice(allocator, g2);
        }
        if (lint := item.kind.allowedLint()) {
            const allow_line = try std.fmt.allocPrint(allocator, "#[allow({s})]\n", .{lint});
            defer { unsafe { allocator.free(allow_line); } }
            try out.appendSlice(allocator, allow_line);
        }
        const hidden_src = try item.render(allocator, Visibility.Crate);
        defer { unsafe { allocator.free(hidden_src); } }
        try out.appendSlice(allocator, hidden_src);

        return out.toOwnedSlice(allocator);
    }

    /// Expand an `impl` block (removed completely when feature is disabled, no `pub(crate)` copy).
    pub fn expandImpl(allocator: std.mem.Allocator, item: ItemDecl): ![]u8 {
        const flag = try _.featureFlag(allocator);
        defer { unsafe { allocator.free(flag); } }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        if (_.disable_unstable_docs) {
            const g1 = try std.fmt.allocPrint(allocator, "#[cfg(feature = \"{s}\")]\n", .{flag});
            defer { unsafe { allocator.free(g1); } }
            try out.appendSlice(allocator, g1);
        } else {
            const g1 = try std.fmt.allocPrint(allocator, "#[cfg(any(doc, feature = \"{s}\"))]\n", .{flag});
            defer { unsafe { allocator.free(g1); } }
            try out.appendSlice(allocator, g1);
        }
        const docsrs = try std.fmt.allocPrint(allocator, "#[cfg_attr(docsrs, doc(cfg(feature = \"{s}\")))]\n", .{flag});
        defer { unsafe { allocator.free(docsrs); } }
        try out.appendSlice(allocator, docsrs);

        const sdoc = try _.stabilityDoc(allocator);
        defer { unsafe { allocator.free(sdoc); } }
        try appendDocAttr(allocator, &out, sdoc);
        if (idoc := try _.issueDoc(allocator)) {
            defer { unsafe { allocator.free(idoc); } }
            try appendDocAttr(allocator, &out, idoc);
        }

        const impl_src = try item.render(allocator, null);
        defer { unsafe { allocator.free(impl_src); } }
        try out.appendSlice(allocator, impl_src);
        return out.toOwnedSlice(allocator);
    }
}

/// Configuration for `#[instability::stable(since = "v1.0.0", issue = "...")]`.
pub struct StableAttribute {
    pub since: ([]const u8)?,
    pub issue: ([]const u8)?,

    pub static fn default(): StableAttribute {
        return StableAttribute{ .since = null, .issue = null };
    }

    pub static fn init(since: ([]const u8)?, issue: ([]const u8)?): StableAttribute {
        return StableAttribute{ .since = since, .issue = issue };
    }

    /// Generate the Markdown `# Stability` doc section, stripping any leading `'v'` from `since`.
    pub fn stabilityDoc(allocator: std.mem.Allocator): ![]u8 {
        if (ver := _.since) {
            const clean = if (ver.len > 0 and ver[0] == 'v') ver[1..] else ver;
            return std.fmt.allocPrint(allocator, "# Stability\n\nThis API was stabilized in version {s}.", .{clean});
        }
        return unsafe { allocator.dupe(u8, "# Stability\n\nThis API is stable.") };
    }

    /// Generate the optional tracking-issue doc line.
    pub fn issueDoc(allocator: std.mem.Allocator): !(([]u8)?) {
        if (iss := _.issue) {
            return try std.fmt.allocPrint(allocator, "The tracking issue is: `{s}`.", .{iss});
        }
        return null;
    }

    /// Expand an item with `#[instability::stable]` documentation attributes.
    pub fn expand(allocator: std.mem.Allocator, item: ItemDecl): ![]u8 {
        if (item.kind == ItemKind.Use) {
            return item.render(allocator, null);
        }
        if (item.kind != ItemKind.Impl and !item.isPublic()) {
            return item.render(allocator, null);
        }

        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);

        const sdoc = try _.stabilityDoc(allocator);
        defer { unsafe { allocator.free(sdoc); } }
        try appendDocAttr(allocator, &out, sdoc);

        if (idoc := try _.issueDoc(allocator)) {
            defer { unsafe { allocator.free(idoc); } }
            try appendDocAttr(allocator, &out, idoc);
        }

        const src = try item.render(allocator, null);
        defer { unsafe { allocator.free(src); } }
        try out.appendSlice(allocator, src);
        return out.toOwnedSlice(allocator);
    }
}

/// Parsed key-value attribute arguments (e.g. `feature = "experimental", issue = "#123"`).
pub struct ParsedAttrArgs {
    pub feature: ([]const u8)?,
    pub since: ([]const u8)?,
    pub issue: ([]const u8)?,

    pub fn toUnstable(): UnstableAttribute {
        return UnstableAttribute.init(_.feature, _.issue);
    }

    pub fn toStable(): StableAttribute {
        return StableAttribute.init(_.since, _.issue);
    }
}

/// Parse comma-separated `key = "value"` attribute arguments.
pub fn parseAttributeArgs(raw: []const u8): !ParsedAttrArgs {
    let res = ParsedAttrArgs{ .feature = null, .since = null, .issue = null };
    let pos: usize = 0;
    while (pos < raw.len) {
        while (pos < raw.len and (raw[pos] == ' ' or raw[pos] == '\t' or raw[pos] == ',' or raw[pos] == '\n')) {
            pos += 1;
        }
        if (pos >= raw.len) break;
        const eq = std.mem.indexOfScalarPos(u8, raw, pos, '=') orelse return error.InvalidAttributeSyntax;
        const key = std.mem.trim(u8, raw[pos..eq], " \t");
        let vpos = eq + 1;
        while (vpos < raw.len and (raw[vpos] == ' ' or raw[vpos] == '\t')) vpos += 1;
        if (vpos >= raw.len or raw[vpos] != '"') return error.InvalidAttributeValue;
        const close_q = std.mem.indexOfScalarPos(u8, raw, vpos + 1, '"') orelse return error.UnterminatedString;
        const val = raw[vpos + 1 .. close_q];

        if (std.mem.eql(u8, key, "feature")) {
            res.feature = val;
        } else if (std.mem.eql(u8, key, "since")) {
            res.since = val;
        } else if (std.mem.eql(u8, key, "issue")) {
            res.issue = val;
        } else {
            return error.UnknownAttributeKey;
        }
        pos = close_q + 1;
    }
    return res;
}

/// Append a `#[doc = "..."]` attribute with escaped quotes and newlines.
fn appendDocAttr(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), doc: []const u8): !void {
    try out.appendSlice(allocator, "#[doc = \"");
    let i: usize = 0;
    while (i < doc.len) {
        const ch = doc[i];
        switch (ch) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            else => try out.append(allocator, ch),
        }
        i += 1;
    }
    try out.appendSlice(allocator, "\"]\n");
}
