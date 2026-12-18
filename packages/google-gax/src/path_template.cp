// packages/google-gax/src/path_template.cp
// Pure-CP port of `google-gax@6.18.0` `src/pathTemplate.js`:
// Google API resource path templates (`projects/{project}/locations/{location}/topics/{topic=**}`).

const std = @import("std");

/// Segment type inside a compiled `PathTemplate`.
pub enum SegmentKind {
    Literal = 0,
    SingleWildcard = 1, // `*` or `{var}` or `{var=*}`
    PathWildcard = 2,   // `**` or `{var=**}`
    NestedBinding = 3,  // `{var=prefix/*/suffix}`
}

/// Compiled segment of a `PathTemplate`.
pub struct TemplateSegment {
    pub kind: SegmentKind = SegmentKind.Literal;
    pub literal: string = "";
    pub bindingName: string = "";
    pub pattern: string = "";
}

/// Key-value binding extracted by `PathTemplate.match()` or supplied to `PathTemplate.render()`.
pub struct PathBinding {
    pub name: string = "";
    pub value: string = "";
}

/// Compiled Google API `PathTemplate` (`src/pathTemplate.js`).
pub struct PathTemplate {
    pub raw: string;
    pub segments: std.ArrayListUnmanaged(TemplateSegment);
    pub bindingCount: usize;

    pub static fn parse(alloc: std.mem.Allocator, template: string): PathTemplate! {
        let pt = PathTemplate{
            raw: template,
            segments: .empty,
            bindingCount: 0,
        };
        errdefer pt.deinit(alloc);

        let pos: usize = 0;
        if (pos < template.len && template[pos] == '/') pos += 1;

        while (pos < template.len) {
            if (template[pos] == '{') {
                const close = std.mem.indexOfScalarPos(u8, template, pos, '}') orelse return error.InvalidPathTemplate;
                const inner = template[pos + 1 .. close];
                let seg = TemplateSegment{};
                if (eqPos := std.mem.indexOfScalar(u8, inner, '=')) {
                    seg.bindingName = inner[0..eqPos];
                    seg.pattern = inner[eqPos + 1 ..];
                    if (std.mem.eql(u8, seg.pattern, "*")) {
                        seg.kind = SegmentKind.SingleWildcard;
                    } else if (std.mem.eql(u8, seg.pattern, "**")) {
                        seg.kind = SegmentKind.PathWildcard;
                    } else {
                        seg.kind = SegmentKind.NestedBinding;
                    }
                } else {
                    seg.bindingName = inner;
                    seg.pattern = "*";
                    seg.kind = SegmentKind.SingleWildcard;
                }
                pt.bindingCount += 1;
                try pt.segments.append(alloc, seg);
                pos = close + 1;
                if (pos < template.len && template[pos] == '/') pos += 1;
            } else {
                const nextSlash = std.mem.indexOfScalarPos(u8, template, pos, '/') orelse template.len;
                const tok = template[pos..nextSlash];
                if (std.mem.eql(u8, tok, "*")) {
                    try pt.segments.append(alloc, TemplateSegment{ kind: SegmentKind.SingleWildcard, pattern: "*" });
                } else if (std.mem.eql(u8, tok, "**")) {
                    try pt.segments.append(alloc, TemplateSegment{ kind: SegmentKind.PathWildcard, pattern: "**" });
                } else if (tok.len > 0) {
                    try pt.segments.append(alloc, TemplateSegment{ kind: SegmentKind.Literal, literal: tok });
                }
                pos = nextSlash;
                if (pos < template.len && template[pos] == '/') pos += 1;
            }
        }
        return pt;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.segments.deinit(alloc);
    }

    /// Match a concrete resource path against this template and extract named bindings (`match()`).
    pub fn match(alloc: std.mem.Allocator, pathIn: string): std.ArrayListUnmanaged(PathBinding)?! {
        let path = pathIn;
        if (path.len > 0 && path[0] == '/') path = path[1..];
        if (path.len > 0 && path[path.len - 1] == '/') path = path[0 .. path.len - 1];

        let parts: std.ArrayListUnmanaged(string) = .empty;
        defer parts.deinit(alloc);
        if (path.len > 0) {
            let it = std.mem.splitScalar(u8, path, '/');
            while (p := it.next()) {
                try parts.append(alloc, p);
            }
        }

        let bindings: std.ArrayListUnmanaged(PathBinding) = .empty;
        errdefer bindings.deinit(alloc);

        const ok = try _.matchRecursive(alloc, parts.items, 0, 0, &bindings);
        if (!ok) {
            bindings.deinit(alloc);
            return null;
        }
        return bindings;
    }

    fn matchRecursive(
        alloc: std.mem.Allocator,
        parts: []const string,
        segIdx: usize,
        partIdx: usize,
        bindings: *std.ArrayListUnmanaged(PathBinding),
    ): bool! {
        if (segIdx == _.segments.items.len) {
            return partIdx == parts.len;
        }
        const seg = _.segments.items[segIdx];
        switch (seg.kind) {
            SegmentKind.Literal => {
                if (partIdx >= parts.len) return false;
                if (!std.mem.eql(u8, parts[partIdx], seg.literal)) return false;
                return _.matchRecursive(alloc, parts, segIdx + 1, partIdx + 1, bindings);
            },
            SegmentKind.SingleWildcard => {
                if (partIdx >= parts.len) return false;
                if (seg.bindingName.len > 0) {
                    try bindings.append(alloc, PathBinding{ name: seg.bindingName, value: parts[partIdx] });
                }
                return _.matchRecursive(alloc, parts, segIdx + 1, partIdx + 1, bindings);
            },
            SegmentKind.PathWildcard => {
                // Consume remaining segments except the exact count needed by trailing segments
                const remainingSegs = _.segments.items.len - segIdx - 1;
                if (partIdx + remainingSegs > parts.len) return false;
                const endPart = parts.len - remainingSegs;
                if (seg.bindingName.len > 0) {
                    // Find raw slice spanning parts[partIdx..endPart]
                    const val = if (endPart > partIdx) parts[partIdx] else "";
                    try bindings.append(alloc, PathBinding{ name: seg.bindingName, value: val });
                }
                return _.matchRecursive(alloc, parts, segIdx + 1, endPart, bindings);
            },
            SegmentKind.NestedBinding => {
                // Count sub-segments inside `seg.pattern`
                let subCount: usize = 1;
                let k: usize = 0;
                while (k < seg.pattern.len) {
                    if (seg.pattern[k] == '/') subCount += 1;
                    k += 1;
                }
                if (partIdx + subCount > parts.len) return false;
                // Verify literal sub-parts
                let pit = std.mem.splitScalar(u8, seg.pattern, '/');
                let subIdx: usize = 0;
                while (patTok := pit.next()) {
                    if (!std.mem.eql(u8, patTok, "*") && !std.mem.eql(u8, patTok, "**")) {
                        if (!std.mem.eql(u8, patTok, parts[partIdx + subIdx])) return false;
                    }
                    subIdx += 1;
                }
                if (seg.bindingName.len > 0) {
                    try bindings.append(alloc, PathBinding{ name: seg.bindingName, value: parts[partIdx] });
                }
                return _.matchRecursive(alloc, parts, segIdx + 1, partIdx + subCount, bindings);
            },
        }
    }

    /// Render a concrete resource path by substituting `bindings` (`render()`).
    pub fn render(alloc: std.mem.Allocator, bindings: []const PathBinding): []u8! {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(alloc);

        let i: usize = 0;
        while (i < _.segments.items.len) {
            if (i > 0) try out.append(alloc, '/');
            const seg = _.segments.items[i];
            switch (seg.kind) {
                SegmentKind.Literal => {
                    try out.appendSlice(alloc, seg.literal);
                },
                SegmentKind.SingleWildcard, SegmentKind.PathWildcard, SegmentKind.NestedBinding => {
                    const val = lookupBinding(bindings, seg.bindingName) orelse return error.MissingPathBinding;
                    if (seg.kind == SegmentKind.SingleWildcard && std.mem.indexOfScalar(u8, val, '/') != null) {
                        return error.InvalidBindingValue;
                    }
                    try out.appendSlice(alloc, val);
                },
            }
            i += 1;
        }
        return out.toOwnedSlice(alloc);
    }

    /// Return the list of variable names declared in this template (`inspect()`).
    pub fn variableNames(alloc: std.mem.Allocator): std.ArrayListUnmanaged(string)! {
        let out: std.ArrayListUnmanaged(string) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.segments.items.len) {
            if (_.segments.items[i].bindingName.len > 0) {
                try out.append(alloc, _.segments.items[i].bindingName);
            }
            i += 1;
        }
        return out;
    }
}

/// Lookup a binding value by variable name.
pub fn lookupBinding(bindings: []const PathBinding, name: string): string? {
    let i: usize = 0;
    while (i < bindings.len) {
        if (std.mem.eql(u8, bindings[i].name, name)) return bindings[i].value;
        i += 1;
    }
    return null;
}

/// Convenience helper: match a resource name against a template and extract a single variable.
pub fn extractPathVariable(alloc: std.mem.Allocator, template: string, path: string, varName: string): ([]u8)?! {
    let pt = try PathTemplate.parse(alloc, template);
    defer pt.deinit(alloc);
    if (b := try pt.match(alloc, path)) {
        let bindings = b;
        defer bindings.deinit(alloc);
        if (val := lookupBinding(bindings.items, varName)) {
            return try alloc.dupe(u8, val);
        }
    }
    return null;
}
