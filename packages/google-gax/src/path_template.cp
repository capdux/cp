// packages/google-gax/src/path_template.cp
// Pure-CP port of `google-gax@6.18.0` `src/pathTemplate.js`:
// Google API resource path templates (`projects/{project}/locations/{location}/topics/{topic=**}`).

const std = @import("std");

import { OwnedBytes, ManagedVec } from "cap:col";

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
    pub segments: ManagedVec<TemplateSegment>;
    pub bindingCount: usize;

    pub static fn parse(alloc: std.mem.Allocator, template: string): PathTemplate! {
        let pt = PathTemplate{
            raw: template,
            segments: ManagedVec<TemplateSegment>.init(alloc),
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
                try pt.segments.push(seg);
                pos = close + 1;
                if (pos < template.len && template[pos] == '/') pos += 1;
            } else {
                const nextSlash = std.mem.indexOfScalarPos(u8, template, pos, '/') orelse template.len;
                const tok = template[pos..nextSlash];
                if (std.mem.eql(u8, tok, "*")) {
                    try pt.segments.push(TemplateSegment{ kind: SegmentKind.SingleWildcard, pattern: "*" });
                } else if (std.mem.eql(u8, tok, "**")) {
                    try pt.segments.push(TemplateSegment{ kind: SegmentKind.PathWildcard, pattern: "**" });
                } else if (tok.len > 0) {
                    try pt.segments.push(TemplateSegment{ kind: SegmentKind.Literal, literal: tok });
                }
                pos = nextSlash;
                if (pos < template.len && template[pos] == '/') pos += 1;
            }
        }
        return pt;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.segments.deinit();
    }

    /// Match a concrete resource path against this template and extract named bindings (`match()`).
    pub fn match(alloc: std.mem.Allocator, pathIn: string): ManagedVec<PathBinding>?! {
        let path = pathIn;
        if (path.len > 0 && path[0] == '/') path = path[1..];
        if (path.len > 0 && path[path.len - 1] == '/') path = path[0 .. path.len - 1];

        let parts = ManagedVec<string>.init(alloc);
        defer parts.deinit();
        if (path.len > 0) {
            let it = std.mem.splitScalar(u8, path, '/');
            while (p := it.next()) {
                try parts.push(p);
            }
        }

        let bindings = ManagedVec<PathBinding>.init(alloc);
        errdefer bindings.deinit();

        const ok = try _.matchRecursive(alloc, parts.asSlice(), 0, 0, &bindings);
        if (!ok) {
            bindings.deinit();
            return null;
        }
        return bindings;
    }

    fn matchRecursive(
        alloc: std.mem.Allocator,
        parts: []const string,
        segIdx: usize,
        partIdx: usize,
        bindings: *ManagedVec<PathBinding>,
    ): bool! {
        const segs = _.segments.asSlice();
        if (segIdx == segs.len) {
            return partIdx == parts.len;
        }
        const seg = segs[segIdx];
        switch (seg.kind) {
            SegmentKind.Literal => {
                if (partIdx >= parts.len) return false;
                if (!std.mem.eql(u8, parts[partIdx], seg.literal)) return false;
                return _.matchRecursive(alloc, parts, segIdx + 1, partIdx + 1, bindings);
            },
            SegmentKind.SingleWildcard => {
                if (partIdx >= parts.len) return false;
                if (seg.bindingName.len > 0) {
                    try bindings.push(PathBinding{ name: seg.bindingName, value: parts[partIdx] });
                }
                return _.matchRecursive(alloc, parts, segIdx + 1, partIdx + 1, bindings);
            },
            SegmentKind.PathWildcard => {
                // Consume remaining segments except the exact count needed by trailing segments
                const remainingSegs = segs.len - segIdx - 1;
                if (partIdx + remainingSegs > parts.len) return false;
                const endPart = parts.len - remainingSegs;
                if (seg.bindingName.len > 0) {
                    // Find raw slice spanning parts[partIdx..endPart]
                    const val = if (endPart > partIdx) parts[partIdx] else "";
                    try bindings.push(PathBinding{ name: seg.bindingName, value: val });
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
                    try bindings.push(PathBinding{ name: seg.bindingName, value: parts[partIdx] });
                }
                return _.matchRecursive(alloc, parts, segIdx + 1, partIdx + subCount, bindings);
            },
        }
    }

    /// Render a concrete resource path by substituting `bindings` (`render()`).
    pub fn render(alloc: std.mem.Allocator, bindings: []const PathBinding): []u8! {
        let out = OwnedBytes.init(alloc);
        const segs = _.segments.asSlice();

        let i: usize = 0;
        while (i < segs.len) {
            if (i > 0) try out.appendByte('/');
            const seg = segs[i];
            switch (seg.kind) {
                SegmentKind.Literal => {
                    try out.appendSlice(seg.literal);
                },
                SegmentKind.SingleWildcard, SegmentKind.PathWildcard, SegmentKind.NestedBinding => {
                    const val = lookupBinding(bindings, seg.bindingName) orelse return error.MissingPathBinding;
                    if (seg.kind == SegmentKind.SingleWildcard && std.mem.indexOfScalar(u8, val, '/') != null) {
                        return error.InvalidBindingValue;
                    }
                    try out.appendSlice(val);
                },
            }
            i += 1;
        }
        return out.toOwnedSlice();
    }

    /// Return the list of variable names declared in this template (`inspect()`).
    pub fn variableNames(alloc: std.mem.Allocator): ManagedVec<string>! {
        let out = ManagedVec<string>.init(alloc);
        errdefer out.deinit();
        const segs = _.segments.asSlice();
        let i: usize = 0;
        while (i < segs.len) {
            if (segs[i].bindingName.len > 0) {
                try out.push(segs[i].bindingName);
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
        defer bindings.deinit();
        if (val := lookupBinding(bindings.asSlice(), varName)) {
            return try unsafe { alloc.dupe(u8, val) };
        }
    }
    return null;
}
