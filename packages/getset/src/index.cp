// Source: crates.io/getset@0.1.7 (https://github.com/jbaublitz/getset, MIT) | Upstream LOC: 837 -> CP LOC: 733 (87.6%)
// Struct accessor code generator: `Getters`, `CopyGetters`, `CloneGetters`, `MutGetters`, `Setters`, and `WithSetters`.

const std = @import("std");

/// Which `getset` derive mode is being generated.
pub enum GenMode {
    Get,
    GetCopy,
    GetClone,
    GetMut,
    Set,
    SetWith,

    pub fn attributeName(): []const u8 {
        return switch (_) {
            .Get => "get",
            .GetCopy => "get_copy",
            .GetClone => "get_clone",
            .GetMut => "get_mut",
            .Set => "set",
            .SetWith => "set_with",
        };
    }

    pub fn deriveName(): []const u8 {
        return switch (_) {
            .Get => "Getters",
            .GetCopy => "CopyGetters",
            .GetClone => "CloneGetters",
            .GetMut => "MutGetters",
            .Set => "Setters",
            .SetWith => "WithSetters",
        };
    }

    pub fn isGetter(): bool {
        return switch (_) {
            .Get, .GetCopy, .GetClone, .GetMut => true,
            .Set, .SetWith => false,
        };
    }

    pub fn isSetter(): bool {
        return _ == GenMode.Set or _ == GenMode.SetWith;
    }

    /// Parse a `#[getset(...)]` key name into a `GenMode`.
    pub static fn parseKey(key: []const u8): GenMode? {
        if (std.mem.eql(u8, key, "get")) return GenMode.Get;
        if (std.mem.eql(u8, key, "get_copy")) return GenMode.GetCopy;
        if (std.mem.eql(u8, key, "get_clone")) return GenMode.GetClone;
        if (std.mem.eql(u8, key, "get_mut")) return GenMode.GetMut;
        if (std.mem.eql(u8, key, "set")) return GenMode.Set;
        if (std.mem.eql(u8, key, "set_with")) return GenMode.SetWith;
        return null;
    }
}

/// Visibility parsed from `#[getset(get = "pub")]`, `#[getset(get = "pub(crate)")]`, `#[getset(get = "pub with_prefix")]`.
pub struct GenParams {
    pub mode: GenMode,
    pub visibility: []const u8,
    pub with_prefix: bool,
    pub skip: bool,

    pub static fn init(mode: GenMode, visibility: []const u8, with_prefix: bool): GenParams {
        return GenParams{
            .mode = mode,
            .visibility = visibility,
            .with_prefix = with_prefix,
            .skip = false,
        };
    }

    pub static fn skipped(mode: GenMode): GenParams {
        return GenParams{
            .mode = mode,
            .visibility = "",
            .with_prefix = false,
            .skip = true,
        };
    }

    /// Parse a visibility/modifier value string such as `""`, `"pub"`, `"pub(crate)"`, `"pub with_prefix"`, `"with_prefix"`.
    pub static fn parseValue(mode: GenMode, raw_val: []const u8): GenParams {
        const s = std.mem.trim(u8, raw_val, " \t");
        if (std.mem.eql(u8, s, "skip")) return GenParams.skipped(mode);

        let with_prefix = false;
        let vis = s;
        if (std.mem.endsWith(u8, s, "with_prefix")) {
            with_prefix = true;
            vis = std.mem.trim(u8, s[0 .. s.len - "with_prefix".len], " \t");
        }
        return GenParams{
            .mode = mode,
            .visibility = vis,
            .with_prefix = with_prefix,
            .skip = false,
        };
    }
}

/// Struct field descriptor passed to `generateImpl`.
pub struct FieldSpec {
    pub name: []const u8,
    pub ty: []const u8,
    pub doc: ([]const u8)?,
    pub params: []const GenParams,

    pub static fn init(name: []const u8, ty: []const u8, params: []const GenParams): FieldSpec {
        return FieldSpec{
            .name = name,
            .ty = ty,
            .doc = null,
            .params = params,
        };
    }

    pub fn withDoc(doc_str: []const u8): FieldSpec {
        return FieldSpec{
            .name = _.name,
            .ty = _.ty,
            .doc = doc_str,
            .params = _.params,
        };
    }

    /// Look up field-level `GenParams` for `mode`.
    pub fn findParams(mode: GenMode): GenParams? {
        let i: usize = 0;
        while (i < _.params.len) {
            if (_.params[i].mode == mode) return _.params[i];
            i += 1;
        }
        return null;
    }
}

/// Struct declaration descriptor (name, optional generic parameters, optional where clause, and fields).
pub struct StructSpec {
    pub name: []const u8,
    pub generics: []const u8,
    pub where_clause: []const u8,
    pub global_params: []const GenParams,
    pub fields: []const FieldSpec,

    pub static fn init(name: []const u8, fields: []const FieldSpec): StructSpec {
        return StructSpec{
            .name = name,
            .generics = "",
            .where_clause = "",
            .global_params = EMPTY_PARAMS,
            .fields = fields,
        };
    }

    pub fn withGenerics(generics: []const u8, where_clause: []const u8): StructSpec {
        return StructSpec{
            .name = _.name,
            .generics = generics,
            .where_clause = where_clause,
            .global_params = _.global_params,
            .fields = _.fields,
        };
    }

    pub fn withGlobalParams(global_params: []const GenParams): StructSpec {
        return StructSpec{
            .name = _.name,
            .generics = _.generics,
            .where_clause = _.where_clause,
            .global_params = global_params,
            .fields = _.fields,
        };
    }

    /// Find struct-level default `GenParams` for `mode`.
    pub fn findGlobalParams(mode: GenMode): GenParams? {
        let i: usize = 0;
        while (i < _.global_params.len) {
            if (_.global_params[i].mode == mode) return _.global_params[i];
            i += 1;
        }
        return null;
    }
}

const EMPTY_PARAMS_BACKING: [1]GenParams = .{GenParams.skipped(GenMode.Get)};
const EMPTY_PARAMS: []const GenParams = EMPTY_PARAMS_BACKING[0..0];

/// Compute the generated method identifier for `field_name` under `params` (mirrors `generate::implement`).
pub fn methodNameForField(allocator: std.mem.Allocator, field_name: []const u8, params: GenParams): ![]u8 {
    return switch (params.mode) {
        .Get, .GetCopy, .GetClone => if (params.with_prefix)
            std.fmt.allocPrint(allocator, "get_{s}", .{field_name})
        else
            allocator.dupe(u8, field_name),
        .GetMut => if (params.with_prefix)
            std.fmt.allocPrint(allocator, "get_{s}_mut", .{field_name})
        else
            std.fmt.allocPrint(allocator, "{s}_mut", .{field_name}),
        .Set => std.fmt.allocPrint(allocator, "set_{s}", .{field_name}),
        .SetWith => std.fmt.allocPrint(allocator, "with_{s}", .{field_name}),
    };
}

/// Generate a single accessor method for `field` under `params` (mirrors `generate::implement`).
pub fn generateMethod(allocator: std.mem.Allocator, field: FieldSpec, params: GenParams): ![]u8 {
    if (params.skip) return allocator.dupe(u8, "");

    const fn_name = try methodNameForField(allocator, field.name, params);
    defer allocator.free(fn_name);

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    if (doc := field.doc) {
        const dline = try std.fmt.allocPrint(allocator, "    /// {s}\n", .{doc});
        defer allocator.free(dline);
        try out.appendSlice(allocator, dline);
    }

    try out.appendSlice(allocator, "    #[inline(always)]\n");
    const vis_space = if (params.visibility.len > 0) " " else "";

    const body = switch (params.mode) {
        .Get => try std.fmt.allocPrint(
            allocator,
            "    {s}{s}fn {s}(&self) -> &{s} {{\n        &self.{s}\n    }}",
            .{ params.visibility, vis_space, fn_name, field.ty, field.name },
        ),
        .GetCopy => try std.fmt.allocPrint(
            allocator,
            "    {s}{s}fn {s}(&self) -> {s} {{\n        self.{s}\n    }}",
            .{ params.visibility, vis_space, fn_name, field.ty, field.name },
        ),
        .GetClone => try std.fmt.allocPrint(
            allocator,
            "    {s}{s}fn {s}(&self) -> {s} {{\n        self.{s}.clone()\n    }}",
            .{ params.visibility, vis_space, fn_name, field.ty, field.name },
        ),
        .GetMut => try std.fmt.allocPrint(
            allocator,
            "    {s}{s}fn {s}(&mut self) -> &mut {s} {{\n        &mut self.{s}\n    }}",
            .{ params.visibility, vis_space, fn_name, field.ty, field.name },
        ),
        .Set => try std.fmt.allocPrint(
            allocator,
            "    {s}{s}fn {s}(&mut self, val: {s}) -> &mut Self {{\n        self.{s} = val;\n        self\n    }}",
            .{ params.visibility, vis_space, fn_name, field.ty, field.name },
        ),
        .SetWith => try std.fmt.allocPrint(
            allocator,
            "    {s}{s}fn {s}(mut self, val: {s}) -> Self {{\n        self.{s} = val;\n        self\n    }}",
            .{ params.visibility, vis_space, fn_name, field.ty, field.name },
        ),
    };
    defer allocator.free(body);
    try out.appendSlice(allocator, body);
    return out.toOwnedSlice(allocator);
}

/// Generate a complete `impl` block for `spec` in a given `GenMode` (mirrors `produce`).
pub fn generateImpl(allocator: std.mem.Allocator, spec: StructSpec, mode: GenMode): ![]u8 {
    let methods_buf: std.ArrayListUnmanaged(u8) = .empty;
    defer methods_buf.deinit(allocator);

    let generated_count: usize = 0;
    const global_opt = spec.findGlobalParams(mode);

    let i: usize = 0;
    while (i < spec.fields.len) {
        const fld = spec.fields[i];
        const eff_opt = fld.findParams(mode) orelse global_opt;
        if (params := eff_opt) {
            if (!params.skip) {
                const m = try generateMethod(allocator, fld, params);
                defer allocator.free(m);
                if (m.len > 0) {
                    if (generated_count > 0) try methods_buf.append(allocator, '\n');
                    try methods_buf.appendSlice(allocator, m);
                    try methods_buf.append(allocator, '\n');
                    generated_count += 1;
                }
            }
        }
        i += 1;
    }

    if (generated_count == 0) return allocator.dupe(u8, "");

    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    if (spec.generics.len > 0) {
        const hdr = try std.fmt.allocPrint(allocator, "impl{s} {s}{s}", .{ spec.generics, spec.name, spec.generics });
        defer allocator.free(hdr);
        try out.appendSlice(allocator, hdr);
    } else {
        const hdr = try std.fmt.allocPrint(allocator, "impl {s}", .{spec.name});
        defer allocator.free(hdr);
        try out.appendSlice(allocator, hdr);
    }
    if (spec.where_clause.len > 0) {
        try out.append(allocator, '\n');
        try out.appendSlice(allocator, spec.where_clause);
    }
    try out.appendSlice(allocator, " {\n");
    try out.appendSlice(allocator, methods_buf.items);
    try out.append(allocator, '}');
    return out.toOwnedSlice(allocator);
}

/// Generate all 6 derive blocks (`Getters`, `CopyGetters`, `CloneGetters`, `MutGetters`, `Setters`, `WithSetters`) for `spec`.
pub fn generateAll(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    const modes: [6]GenMode = .{
        GenMode.Get,
        GenMode.GetCopy,
        GenMode.GetClone,
        GenMode.GetMut,
        GenMode.Set,
        GenMode.SetWith,
    };
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < modes.len) {
        const block = try generateImpl(allocator, spec, modes[i]);
        defer allocator.free(block);
        if (block.len > 0) {
            if (out.items.len > 0) try out.appendSlice(allocator, "\n\n");
            try out.appendSlice(allocator, block);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Parse a `#[getset(get = "pub", set = "pub", get_mut, skip)]` attribute argument list into `GenParams`.
pub fn parseGetsetAttr(allocator: std.mem.Allocator, raw_args: []const u8): !std.ArrayListUnmanaged(GenParams) {
    let out: std.ArrayListUnmanaged(GenParams) = .empty;
    errdefer out.deinit(allocator);

    let pos: usize = 0;
    while (pos < raw_args.len) {
        const next_c = std.mem.indexOfScalarPos(u8, raw_args, pos, ',') orelse raw_args.len;
        const entry = std.mem.trim(u8, raw_args[pos..next_c], " \t\n\r");
        if (entry.len > 0) {
            if (eq := std.mem.indexOfScalar(u8, entry, '=')) {
                const key = std.mem.trim(u8, entry[0..eq], " \t");
                let val = std.mem.trim(u8, entry[eq + 1 ..], " \t");
                if (val.len >= 2 and val[0] == '"' and val[val.len - 1] == '"') {
                    val = val[1 .. val.len - 1];
                }
                const mode = GenMode.parseKey(key) orelse return error.UnknownGetsetKey;
                try out.append(allocator, GenParams.parseValue(mode, val));
            } else if (std.mem.eql(u8, entry, "skip")) {
                try out.append(allocator, GenParams.skipped(GenMode.Get));
                try out.append(allocator, GenParams.skipped(GenMode.Set));
            } else {
                const mode = GenMode.parseKey(entry) orelse return error.UnknownGetsetKey;
                try out.append(allocator, GenParams.init(mode, "", false));
            }
        }
        pos = if (next_c < raw_args.len) next_c + 1 else raw_args.len;
    }
    return out;
}

/// Check whether `field` has any active (non-skipped) accessor in `mode`.
pub fn fieldHasAccessor(spec: StructSpec, field: FieldSpec, mode: GenMode): bool {
    const eff = field.findParams(mode) orelse spec.findGlobalParams(mode);
    if (p := eff) return !p.skip;
    return false;
}

/// Count total methods that `generateAll` will emit for `spec`.
pub fn countGeneratedMethods(spec: StructSpec): usize {
    const modes: [6]GenMode = .{
        GenMode.Get,
        GenMode.GetCopy,
        GenMode.GetClone,
        GenMode.GetMut,
        GenMode.Set,
        GenMode.SetWith,
    };
    let count: usize = 0;
    let m: usize = 0;
    while (m < modes.len) {
        let i: usize = 0;
        while (i < spec.fields.len) {
            if (fieldHasAccessor(spec, spec.fields[i], modes[m])) count += 1;
            i += 1;
        }
        m += 1;
    }
    return count;
}

/// Check if a field has conflicting `get` + `get_copy` or `get` + `get_clone` attributes.
pub fn hasConflictingGetters(field: FieldSpec): bool {
    let getter_count: usize = 0;
    if (p := field.findParams(GenMode.Get)) {
        if (!p.skip) getter_count += 1;
    }
    if (p := field.findParams(GenMode.GetCopy)) {
        if (!p.skip) getter_count += 1;
    }
    if (p := field.findParams(GenMode.GetClone)) {
        if (!p.skip) getter_count += 1;
    }
    return getter_count > 1;
}

/// Validate a `StructSpec` for duplicate/conflicting getters on any field.
pub fn validateStructSpec(spec: StructSpec): !void {
    let i: usize = 0;
    while (i < spec.fields.len) {
        if (spec.fields[i].name.len == 0) return error.EmptyFieldName;
        if (spec.fields[i].ty.len == 0) return error.EmptyFieldType;
        if (hasConflictingGetters(spec.fields[i])) return error.ConflictingGetterModes;
        i += 1;
    }
}

/// Generate a CP-idiomatic getter/setter block (`pub fn field()` / `pub fn setField(*_, val)`) for a `StructSpec`.
pub fn generateCpMethods(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < spec.fields.len) {
        const fld = spec.fields[i];
        if (fieldHasAccessor(spec, fld, GenMode.Get) or fieldHasAccessor(spec, fld, GenMode.GetCopy)) {
            const g = try std.fmt.allocPrint(allocator, "    pub fn {s}(): {s} {{ return _.{s}; }}\n", .{ fld.name, fld.ty, fld.name });
            defer allocator.free(g);
            try out.appendSlice(allocator, g);
        }
        if (fieldHasAccessor(spec, fld, GenMode.Set)) {
            const s = try std.fmt.allocPrint(allocator, "    pub fn set_{s}(*_, val: {s}) {{ _.{s} = val; }}\n", .{ fld.name, fld.ty, fld.name });
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Build a summary list of all generated method names for `spec`.
pub fn listMethodNames(allocator: std.mem.Allocator, spec: StructSpec): !std.ArrayListUnmanaged([]u8) {
    let names: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer {
        let k: usize = 0;
        while (k < names.items.len) {
            allocator.free(names.items[k]);
            k += 1;
        }
        names.deinit(allocator);
    }

    const modes: [6]GenMode = .{
        GenMode.Get,
        GenMode.GetCopy,
        GenMode.GetClone,
        GenMode.GetMut,
        GenMode.Set,
        GenMode.SetWith,
    };
    let m: usize = 0;
    while (m < modes.len) {
        const global_opt = spec.findGlobalParams(modes[m]);
        let i: usize = 0;
        while (i < spec.fields.len) {
            const eff = spec.fields[i].findParams(modes[m]) orelse global_opt;
            if (p := eff) {
                if (!p.skip) {
                    const nm = try methodNameForField(allocator, spec.fields[i].name, p);
                    try names.append(allocator, nm);
                }
            }
            i += 1;
        }
        m += 1;
    }
    return names;
}

/// Free a list of heap-allocated method names returned by `listMethodNames`.
pub fn freeMethodNames(allocator: std.mem.Allocator, names: *std.ArrayListUnmanaged([]u8)) {
    let i: usize = 0;
    while (i < names.items.len) {
        allocator.free(names.items[i]);
        i += 1;
    }
    names.deinit(allocator);
}

/// Check if a visibility string grants public external visibility (`"pub"`).
pub fn isPublicVisibility(vis: []const u8): bool {
    return std.mem.eql(u8, std.mem.trim(u8, vis, " \t"), "pub");
}

/// Check if a visibility string is crate-restricted (`"pub(crate)"`).
pub fn isCrateVisibility(vis: []const u8): bool {
    return std.mem.eql(u8, std.mem.trim(u8, vis, " \t"), "pub(crate)");
}

/// Format a `#[derive(...)]` header line for a slice of `GenMode`s.
pub fn formatDeriveHeader(allocator: std.mem.Allocator, modes: []const GenMode): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "#[derive(");
    let i: usize = 0;
    while (i < modes.len) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, modes[i].deriveName());
        i += 1;
    }
    try out.appendSlice(allocator, ")]");
    return out.toOwnedSlice(allocator);
}

/// Format a `#[getset(...)]` field attribute string from a slice of `GenParams`.
pub fn formatGetsetAttr(allocator: std.mem.Allocator, params: []const GenParams): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, "#[getset(");
    let i: usize = 0;
    while (i < params.len) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        const p = params[i];
        try out.appendSlice(allocator, p.mode.attributeName());
        if (p.skip) {
            try out.appendSlice(allocator, " = \"skip\"");
        } else if (p.visibility.len > 0 or p.with_prefix) {
            try out.appendSlice(allocator, " = \"");
            try out.appendSlice(allocator, p.visibility);
            if (p.with_prefix) {
                if (p.visibility.len > 0) try out.append(allocator, ' ');
                try out.appendSlice(allocator, "with_prefix");
            }
            try out.append(allocator, '"');
        }
        i += 1;
    }
    try out.appendSlice(allocator, ")]");
    return out.toOwnedSlice(allocator);
}

/// Convenience helper: generate a single `#[derive(Getters)]` impl block.
pub fn deriveGetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    return generateImpl(allocator, spec, GenMode.Get);
}

/// Convenience helper: generate a single `#[derive(CopyGetters)]` impl block.
pub fn deriveCopyGetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    return generateImpl(allocator, spec, GenMode.GetCopy);
}

/// Convenience helper: generate a single `#[derive(CloneGetters)]` impl block.
pub fn deriveCloneGetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    return generateImpl(allocator, spec, GenMode.GetClone);
}

/// Convenience helper: generate a single `#[derive(MutGetters)]` impl block.
pub fn deriveMutGetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    return generateImpl(allocator, spec, GenMode.GetMut);
}

/// Convenience helper: generate a single `#[derive(Setters)]` impl block.
pub fn deriveSetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    return generateImpl(allocator, spec, GenMode.Set);
}

/// Convenience helper: generate a single `#[derive(WithSetters)]` impl block.
pub fn deriveWithSetters(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    return generateImpl(allocator, spec, GenMode.SetWith);
}

/// Convenience builder for a `pub` getter + setter parameter pair.
pub fn pubGetSetParams(): [2]GenParams {
    return .{
        GenParams.init(GenMode.Get, "pub", false),
        GenParams.init(GenMode.Set, "pub", false),
    };
}

/// Convenience builder for a `pub` copy-getter + setter + with-setter parameter triple.
pub fn pubCopySetWithParams(): [3]GenParams {
    return .{
        GenParams.init(GenMode.GetCopy, "pub", false),
        GenParams.init(GenMode.Set, "pub", false),
        GenParams.init(GenMode.SetWith, "pub", false),
    };
}

/// Convenience builder for a `pub` clone-getter + mut-getter parameter pair.
pub fn pubCloneMutParams(): [2]GenParams {
    return .{
        GenParams.init(GenMode.GetClone, "pub", false),
        GenParams.init(GenMode.GetMut, "pub", false),
    };
}

/// Return true if a field name is a Rust raw identifier (`r#type`).
pub fn isRawIdent(name: []const u8): bool {
    return std.mem.startsWith(u8, name, "r#");
}

/// Strip leading `r#` from a raw identifier for composing prefixed names (`get_type`, `set_type`).
pub fn stripRawIdent(name: []const u8): []const u8 {
    if (isRawIdent(name)) return name[2..];
    return name;
}

/// Return the expected return type syntax for a field in a given `GenMode`.
pub fn methodReturnType(allocator: std.mem.Allocator, field_ty: []const u8, mode: GenMode): ![]u8 {
    return switch (mode) {
        .Get => std.fmt.allocPrint(allocator, "&{s}", .{field_ty}),
        .GetCopy, .GetClone => allocator.dupe(u8, field_ty),
        .GetMut => std.fmt.allocPrint(allocator, "&mut {s}", .{field_ty}),
        .Set => allocator.dupe(u8, "&mut Self"),
        .SetWith => allocator.dupe(u8, "Self"),
    };
}

/// Check if a `StructSpec` contains any generic parameters.
pub fn isGenericStruct(spec: StructSpec): bool {
    return spec.generics.len > 0;
}

/// Return the number of fields in `spec`.
pub fn fieldCount(spec: StructSpec): usize {
    return spec.fields.len;
}

/// Look up a `FieldSpec` by name inside `spec`.
pub fn findField(spec: StructSpec, field_name: []const u8): FieldSpec? {
    let i: usize = 0;
    while (i < spec.fields.len) {
        if (std.mem.eql(u8, spec.fields[i].name, field_name)) return spec.fields[i];
        i += 1;
    }
    return null;
}

/// Check whether `spec` uses any struct-level global `#[getset(...)]` defaults.
pub fn hasGlobalDefaults(spec: StructSpec): bool {
    return spec.global_params.len > 0;
}

/// Return the total number of non-skipped parameters declared directly on `field`.
pub fn activeParamCount(field: FieldSpec): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < field.params.len) {
        if (!field.params[i].skip) n += 1;
        i += 1;
    }
    return n;
}

/// Return true if `mode` requires `&mut self` receiver.
pub fn requiresMutSelf(mode: GenMode): bool {
    return mode == GenMode.GetMut or mode == GenMode.Set;
}

/// Return true if `mode` consumes `self` by value (`WithSetters`).
pub fn consumesSelf(mode: GenMode): bool {
    return mode == GenMode.SetWith;
}

/// Return the receiver syntax (`"&self"`, `"&mut self"`, or `"mut self"`) for `mode`.
pub fn receiverSyntax(mode: GenMode): []const u8 {
    return switch (mode) {
        .Get, .GetCopy, .GetClone => "&self",
        .GetMut, .Set => "&mut self",
        .SetWith => "mut self",
    };
}

/// Format a doc-comment line for a generated accessor if `field.doc` is null.
pub fn defaultDocForMethod(allocator: std.mem.Allocator, field_name: []const u8, mode: GenMode): ![]u8 {
    return switch (mode) {
        .Get => std.fmt.allocPrint(allocator, "Returns a reference to `{s}`.", .{field_name}),
        .GetCopy => std.fmt.allocPrint(allocator, "Returns a copy of `{s}`.", .{field_name}),
        .GetClone => std.fmt.allocPrint(allocator, "Returns a clone of `{s}`.", .{field_name}),
        .GetMut => std.fmt.allocPrint(allocator, "Returns a mutable reference to `{s}`.", .{field_name}),
        .Set => std.fmt.allocPrint(allocator, "Sets `{s}` and returns `&mut Self`.", .{field_name}),
        .SetWith => std.fmt.allocPrint(allocator, "Builder setter for `{s}` returning `Self`.", .{field_name}),
    };
}

/// Check if a field has an explicit `skip` directive for `mode`.
pub fn isExplicitlySkipped(field: FieldSpec, mode: GenMode): bool {
    if (p := field.findParams(mode)) return p.skip;
    return false;
}

/// Count how many fields in `spec` have doc comments attached.
pub fn documentedFieldCount(spec: StructSpec): usize {
    let n: usize = 0;
    let i: usize = 0;
    while (i < spec.fields.len) {
        if (spec.fields[i].doc != null) n += 1;
        i += 1;
    }
    return n;
}

/// Check if `spec` has a `where` clause.
pub fn hasWhereClause(spec: StructSpec): bool {
    return spec.where_clause.len > 0;
}

/// Render a full struct signature preview (`pub struct Name<T>`).
pub fn formatStructHeader(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    return std.fmt.allocPrint(allocator, "pub struct {s}{s}", .{ spec.name, spec.generics });
}

/// Render a full `getset` module preview containing derive header + all generated impl blocks.
pub fn renderFullPreview(allocator: std.mem.Allocator, spec: StructSpec, modes: []const GenMode): ![]u8 {
    const drv = try formatDeriveHeader(allocator, modes);
    defer allocator.free(drv);
    const hdr = try formatStructHeader(allocator, spec);
    defer allocator.free(hdr);
    const impls = try generateAll(allocator, spec);
    defer allocator.free(impls);
    return std.fmt.allocPrint(allocator, "{s}\n{s};\n\n{s}", .{ drv, hdr, impls });
}
