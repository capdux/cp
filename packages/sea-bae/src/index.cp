// Source: crates.io/sea-bae@0.2.2 (https://github.com/SeaQL/sea-bae.git, MIT) | Upstream LOC: 379 -> CP LOC: 321 (84.7%)
// `#[derive(FromAttributes)]` attribute parser codegen and runtime key-value/switch attribute parser.

const std = @import("std");

pub const SeaBaeError = error{
    UnnamedField,
    EmptyTypePath,
    MissingAttribute,
    MissingMandatoryArgument,
    UnknownArgument,
    ExpectedEqualsSign,
    InvalidSyntax,
    OutOfMemory,
};

pub struct FieldSpec {
    pub ident: ([]const u8)?,
    /// Rust type string (e.g. `"syn::Type"`, `"Option<syn::Type>"`, `"Option<()>"`).
    pub ty: []const u8,

    pub static fn named(ident: []const u8, ty: []const u8): FieldSpec {
        return .{ .ident = ident, .ty = ty };
    }
}

pub struct StructSpec {
    pub ident: []const u8,
    pub fields: []const FieldSpec,
}

/// Convert a PascalCase struct name (e.g. `MyAttr`) to `snake_case` (`my_attr`).
pub fn toSnakeCase(allocator: std.mem.Allocator, name: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c >= 'A' and c <= 'Z') {
            if (i > 0) {
                const prev = name[i - 1];
                const prev_lower = prev >= 'a' and prev <= 'z';
                const prev_digit = prev >= '0' and prev <= '9';
                const next_lower = (i + 1 < name.len) and (name[i + 1] >= 'a' and name[i + 1] <= 'z');
                if (prev_lower or prev_digit or (prev >= 'A' and prev <= 'Z' and next_lower)) {
                    try out.append(allocator, '_');
                }
            }
            try out.append(allocator, c + 32);
        } else {
            try out.append(allocator, c);
        }
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Extract the inner type `T` from `Option<T>` or `std::option::Option<T>`, or `null` if not an Option.
pub fn extractOptionInnerType(ty: []const u8): ([]const u8)? {
    const t = std.mem.trim(u8, ty, " \t\r\n");
    const open = std.mem.indexOfScalar(u8, t, '<') orelse return null;
    if (t[t.len - 1] != '>') return null;
    const head = std.mem.trim(u8, t[0..open], " \t\r\n");
    let last_seg = head;
    if (sep := std.mem.lastIndexOf(u8, head, "::")) {
        last_seg = head[sep + 2 ..];
    }
    if (!std.mem.eql(u8, last_seg, "Option")) return null;
    return std.mem.trim(u8, t[open + 1 .. t.len - 1], " \t\r\n");
}

/// Return true if a field type is `Option<...>`.
pub fn fieldIsOptional(field: FieldSpec): bool {
    return extractOptionInnerType(field.ty) != null;
}

/// Return true if a field type is `Option<()>` (a boolean switch attribute taking no `= value`).
pub fn fieldIsSwitch(field: FieldSpec): bool {
    const inner = extractOptionInnerType(field.ty) orelse return false;
    return std.mem.eql(u8, inner, "()");
}

/// Format sorted backtick-quoted supported argument names (`\`a\`, \`b\``) for error messages.
pub fn formatSupportedArgs(allocator: std.mem.Allocator, fields: []const FieldSpec): ![]u8 {
    let names: std.ArrayListUnmanaged([]const u8) = .empty;
    defer names.deinit(allocator);
    let i: usize = 0;
    while (i < fields.len) {
        const n = fields[i].ident orelse return SeaBaeError.UnnamedField;
        try names.append(allocator, n);
        i += 1;
    }
    // Insertion sort lexicographically
    i = 1;
    while (i < names.items.len) {
        const key = names.items[i];
        let j = i;
        while (j > 0 and std.mem.order(u8, names.items[j - 1], key) == .gt) {
            names.items[j] = names.items[j - 1];
            j -= 1;
        }
        names.items[j] = key;
        i += 1;
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    i = 0;
    while (i < names.items.len) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        try out.append(allocator, '`');
        try out.appendSlice(allocator, names.items[i]);
        try out.append(allocator, '`');
        i += 1;
    }
    return out.toOwnedSlice(allocator);
}

/// Generate `impl Struct { try_from_attributes, from_attributes }` and `impl syn::parse::Parse for Struct`.
pub fn deriveFromAttributes(allocator: std.mem.Allocator, spec: StructSpec): ![]u8 {
    const attr_name = try toSnakeCase(allocator, spec.ident);
    defer allocator.free(attr_name);

    let var_decls: std.ArrayListUnmanaged(u8) = .empty;
    defer var_decls.deinit(allocator);
    let match_arms: std.ArrayListUnmanaged(u8) = .empty;
    defer match_arms.deinit(allocator);
    let unwraps: std.ArrayListUnmanaged(u8) = .empty;
    defer unwraps.deinit(allocator);
    let set_fields: std.ArrayListUnmanaged(u8) = .empty;
    defer set_fields.deinit(allocator);

    let i: usize = 0;
    while (i < spec.fields.len) {
        const f = spec.fields[i];
        const fname = f.ident orelse return SeaBaeError.UnnamedField;

        const vd = try std.fmt.allocPrint(allocator, "        let mut {s} = std::option::Option::None;\n", .{fname});
        defer allocator.free(vd);
        try var_decls.appendSlice(allocator, vd);

        if (fieldIsSwitch(f)) {
            const arm = try std.fmt.allocPrint(
                allocator,
                "                \"{s}\" => {{\n                    {s} = std::option::Option::Some(());\n                }}\n",
                .{ fname, fname },
            );
            defer allocator.free(arm);
            try match_arms.appendSlice(allocator, arm);
        } else {
            const arm = try std.fmt.allocPrint(
                allocator,
                "                \"{s}\" => {{\n                    input.parse::<syn::Token![=]>()?;\n                    {s} = std::option::Option::Some(input.parse()?);\n                }}\n",
                .{ fname, fname },
            );
            defer allocator.free(arm);
            try match_arms.appendSlice(allocator, arm);
        }

        if (!fieldIsOptional(f)) {
            const uw = try std.fmt.allocPrint(
                allocator,
                "        let {s} = if let std::option::Option::Some({s}) = {s} {{\n            {s}\n        }} else {{\n            return syn::Result::Err(input.error(&format!(\"`#[{{}}]` is missing `{{}}` argument\", \"{s}\", \"{s}\")));\n        }};\n",
                .{ fname, fname, fname, fname, attr_name, fname },
            );
            defer allocator.free(uw);
            try unwraps.appendSlice(allocator, uw);
        }

        if (i > 0) try set_fields.appendSlice(allocator, ", ");
        try set_fields.appendSlice(allocator, fname);
        i += 1;
    }

    const supported = try formatSupportedArgs(allocator, spec.fields);
    defer allocator.free(supported);

    return std.fmt.allocPrint(
        allocator,
        "impl {s} {{\n    pub fn try_from_attributes(attrs: &[syn::Attribute]) -> syn::Result<Option<Self>> {{\n        for attr in attrs {{\n            if attr.path().is_ident(\"{s}\") {{\n                return Some(attr.parse_args::<Self>()).transpose();\n            }}\n        }}\n        Ok(None)\n    }}\n    pub fn from_attributes(attrs: &[syn::Attribute]) -> syn::Result<Self> {{\n        if let Some(attr) = Self::try_from_attributes(attrs)? {{\n            Ok(attr)\n        }} else {{\n            Err(syn::Error::new(proc_macro2::Span::call_site(), &format!(\"missing attribute `#[{{}}]`\", \"{s}\")))\n        }}\n    }}\n}}\n\nimpl syn::parse::Parse for {s} {{\n    #[allow(unreachable_code, unused_imports, unused_variables)]\n    fn parse(input: syn::parse::ParseStream) -> syn::Result<Self> {{\n{s}        while !input.is_empty() {{\n            let bae_attr_ident = input.parse::<syn::Ident>()?;\n            match &*bae_attr_ident.to_string() {{\n{s}                other => {{\n                    return syn::Result::Err(syn::Error::new(bae_attr_ident.span(), &format!(\"`#[{{}}]` got unknown `{{}}` argument. Supported arguments are {{}}\", \"{s}\", other, \"{s}\")));\n                }}\n            }}\n            input.parse::<syn::Token![,]>().ok();\n        }}\n{s}        syn::Result::Ok(Self {{ {s} }})\n    }}\n}}",
        .{
            spec.ident,
            attr_name,
            attr_name,
            spec.ident,
            var_decls.items,
            match_arms.items,
            attr_name,
            supported,
            unwraps.items,
            set_fields.items,
        },
    );
}

/// Parsed runtime key-value/switch entry from a `#[my_attr(...)]` attribute body.
pub struct ParsedArg {
    pub key: []const u8,
    /// `null` for switches (`flag`), non-null for `key = value`.
    pub value: ([]const u8)?,
}

/// Parse a runtime attribute body string like `switch, mandatory_ident = foo, optional_given = Bar`
/// against `spec`, validating unknown keys, missing `=`, and missing mandatory fields.
pub fn parseAttributeBody(allocator: std.mem.Allocator, spec: StructSpec, body: []const u8): ![]ParsedArg {
    let out: std.ArrayListUnmanaged(ParsedArg) = .empty;
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < body.len) {
        while (i < body.len and (body[i] == ' ' or body[i] == '\t' or body[i] == '\r' or body[i] == '\n' or body[i] == ',')) : (i += 1) {}
        if (i >= body.len) break;
        const start = i;
        while (i < body.len and body[i] != ',' and body[i] != '=') : (i += 1) {}
        const key = std.mem.trim(u8, body[start..i], " \t\r\n");

        // Locate field in spec
        let matched: FieldSpec? = null;
        let fi: usize = 0;
        while (fi < spec.fields.len) {
            if (n := spec.fields[fi].ident) {
                if (std.mem.eql(u8, n, key)) {
                    matched = spec.fields[fi];
                    break;
                }
            }
            fi += 1;
        }
        const field = matched orelse return SeaBaeError.UnknownArgument;

        if (fieldIsSwitch(field)) {
            try out.append(allocator, .{ .key = key, .value = null });
            if (i < body.len and body[i] == ',') i += 1;
        } else {
            if (i >= body.len or body[i] != '=') return SeaBaeError.ExpectedEqualsSign;
            i += 1;
            const vstart = i;
            let depth: usize = 0;
            while (i < body.len) {
                if (body[i] == '(' or body[i] == '<' or body[i] == '[') depth += 1;
                if ((body[i] == ')' or body[i] == '>' or body[i] == ']') and depth > 0) depth -= 1;
                if (body[i] == ',' and depth == 0) break;
                i += 1;
            }
            const val = std.mem.trim(u8, body[vstart..i], " \t\r\n");
            if (val.len == 0) return SeaBaeError.InvalidSyntax;
            try out.append(allocator, .{ .key = key, .value = val });
            if (i < body.len and body[i] == ',') i += 1;
        }
    }

    // Verify all mandatory (non-Option) fields were provided
    let fi: usize = 0;
    while (fi < spec.fields.len) {
        if (!fieldIsOptional(spec.fields[fi])) {
            const req_name = spec.fields[fi].ident orelse return SeaBaeError.UnnamedField;
            let found = false;
            let k: usize = 0;
            while (k < out.items.len) {
                if (std.mem.eql(u8, out.items[k].key, req_name)) {
                    found = true;
                    break;
                }
                k += 1;
            }
            if (!found) return SeaBaeError.MissingMandatoryArgument;
        }
        fi += 1;
    }

    return out.toOwnedSlice(allocator);
}

/// Look up a parsed argument's value by key name, returning `null` if absent or switch-only.
pub fn findArgValue(args: []const ParsedArg, key: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < args.len) {
        if (std.mem.eql(u8, args[i].key, key)) return args[i].value;
        i += 1;
    }
    return null;
}

/// Return true if a switch or key-value argument `key` is present in `args`.
pub fn hasArg(args: []const ParsedArg, key: []const u8): bool {
    let i: usize = 0;
    while (i < args.len) {
        if (std.mem.eql(u8, args[i].key, key)) return true;
        i += 1;
    }
    return false;
}

/// Scan a slice of raw attribute strings (e.g. `["other", "my_attr(switch, a = 1)"]`)
/// for the attribute matching `spec.ident` in snake_case, and parse its arguments.
pub fn tryFromAttributes(allocator: std.mem.Allocator, spec: StructSpec, attrs: []const []const u8): !(([]ParsedArg)?) {
    const attr_name = try toSnakeCase(allocator, spec.ident);
    defer allocator.free(attr_name);

    let i: usize = 0;
    while (i < attrs.len) {
        const raw = std.mem.trim(u8, attrs[i], " \t\r\n");
        if (std.mem.startsWith(u8, raw, attr_name)) {
            const after = std.mem.trimStart(u8, raw[attr_name.len..], " \t\r\n");
            if (after.len >= 2 and after[0] == '(' and after[after.len - 1] == ')') {
                return try parseAttributeBody(allocator, spec, after[1 .. after.len - 1]);
            }
            if (after.len == 0) {
                return try parseAttributeBody(allocator, spec, "");
            }
        }
        i += 1;
    }
    return null;
}

/// Like `tryFromAttributes`, but returns `SeaBaeError.MissingAttribute` if not found.
pub fn fromAttributes(allocator: std.mem.Allocator, spec: StructSpec, attrs: []const []const u8): ![]ParsedArg {
    const res_opt = try tryFromAttributes(allocator, spec, attrs);
    return res_opt orelse SeaBaeError.MissingAttribute;
}

