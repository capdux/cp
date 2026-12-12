// Attribute parsers and combiners mirroring `delegate/src/attributes.rs`.

const std = @import("std");

pub const DelegateError = error{
    InvalidCallAttribute,
    InvalidFieldAttribute,
    InvalidIntoAttribute,
    TryIntoUnwrapDeprecated,
    InvalidAwaitAttribute,
    InvalidThroughAttribute,
    InvalidConstAttribute,
    InvalidExprAttribute,
    MultipleAwaitAttributes,
    MultipleFieldOrCallAttributes,
    MultipleThroughAttributes,
    MultipleConstAttributes,
    MultipleExprAttributes,
    FieldCallAndConstConflict,
    FieldCallOnSegmentForbidden,
    ConstOnSegmentForbidden,
    DeprecatedTargetKeyword,
    ExpectedToKeyword,
    MethodBodyNotAllowed,
    InvalidArgumentModifier,
    MultipleArgumentModifiers,
    InvalidClosureArgPattern,
    ParseError,
    OutOfMemory,
};

pub enum RefKind {
    None,
    Shared,
    Mutable,

    pub fn prefixStr(): []const u8 {
        return switch (_) {
            .None => "",
            .Shared => "&",
            .Mutable => "&mut ",
        };
    }
}

/// Parsed `#[field]`, `#[field(name)]`, `#[field(&name)]`, `#[field(&mut name)]`, or `#[field(&)]`.
pub struct GetFieldAttribute {
    pub ref_kind: RefKind,
    pub member: ([]const u8)?,

    pub static fn defaultAttr(): GetFieldAttribute {
        return .{ .ref_kind = .None, .member = null };
    }

    pub static fn parse(raw: []const u8): !GetFieldAttribute {
        let t = std.mem.trim(u8, raw, " \t\r\n");
        if (t.len == 0) return GetFieldAttribute.defaultAttr();
        let ref_kind: RefKind = .None;
        if (t[0] == '&') {
            ref_kind = .Shared;
            t = std.mem.trimStart(u8, t[1..], " \t\r\n");
            if (std.mem.startsWith(u8, t, "mut") and (t.len == 3 or t[3] == ' ' or t[3] == '\t')) {
                ref_kind = .Mutable;
                t = std.mem.trimStart(u8, t[3..], " \t\r\n");
            }
        }
        const member: ([]const u8)? = if (t.len == 0) null else t;
        return .{ .ref_kind = ref_kind, .member = member };
    }

    pub fn referenceTokens(): []const u8 {
        return _.ref_kind.prefixStr();
    }
}

/// Parsed `#[const(path::to::Trait::CONST_NAME)]`.
pub struct AssociatedConstant {
    pub trait_path: []const u8,
    pub const_name: []const u8,

    pub static fn parse(raw: []const u8): !AssociatedConstant {
        const t = std.mem.trim(u8, raw, " \t\r\n");
        const sep = std.mem.lastIndexOf(u8, t, "::") orelse return DelegateError.InvalidConstAttribute;
        const trait_p = std.mem.trim(u8, t[0..sep], " \t\r\n");
        const cname = std.mem.trim(u8, t[sep + 2 ..], " \t\r\n");
        if (trait_p.len == 0 or cname.len == 0) return DelegateError.InvalidConstAttribute;
        return .{ .trait_path = trait_p, .const_name = cname };
    }
}

/// Parsed `#[expr(...)]` template where `$` is replaced by the delegated expression.
pub struct TemplateExpr {
    pub raw_template: []const u8,

    pub static fn parse(raw: []const u8): !TemplateExpr {
        const t = std.mem.trim(u8, raw, " \t\r\n");
        if (t.len == 0) return DelegateError.InvalidExprAttribute;
        return .{ .raw_template = t };
    }

    /// Expand every `$` placeholder in `raw_template` with `replacement`.
    pub fn expandTemplate(allocator: std.mem.Allocator, replacement: []const u8): ![]u8 {
        let out: std.ArrayListUnmanaged(u8) = .empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.raw_template.len) {
            if (_.raw_template[i] == '$') {
                try out.appendSlice(allocator, replacement);
            } else {
                try out.append(allocator, _.raw_template[i]);
            }
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }
}

pub enum ReturnExprKind {
    Into,
    TryInto,
    Unwrap,
}

pub struct ReturnExpression {
    pub kind: ReturnExprKind,
    pub into_type: ([]const u8)?,

    pub static fn intoAny(): ReturnExpression {
        return .{ .kind = .Into, .into_type = null };
    }

    pub static fn intoType(ty: []const u8): ReturnExpression {
        return .{ .kind = .Into, .into_type = ty };
    }

    pub static fn tryInto(): ReturnExpression {
        return .{ .kind = .TryInto, .into_type = null };
    }

    pub static fn unwrapExpr(): ReturnExpression {
        return .{ .kind = .Unwrap, .into_type = null };
    }
}

pub enum TargetSpecKind {
    Field,
    Method,
}

pub struct TargetSpecifier {
    pub kind: TargetSpecKind,
    pub field_attr: GetFieldAttribute,
    pub method_name: []const u8,

    pub static fn forField(fa: GetFieldAttribute): TargetSpecifier {
        return .{ .kind = .Field, .field_attr = fa, .method_name = "" };
    }

    pub static fn forMethod(mname: []const u8): TargetSpecifier {
        return .{ .kind = .Method, .field_attr = GetFieldAttribute.defaultAttr(), .method_name = mname };
    }

    pub fn getMember(default_name: []const u8): []const u8 {
        return switch (_.kind) {
            .Field => _.field_attr.member orelse default_name,
            .Method => _.method_name,
        };
    }
}

pub struct SplitAttr {
    pub name: []const u8,
    pub args: ([]const u8)?,
}

/// Extract attribute name and optional `(...)` body from a raw attribute string like `call(push)` or `unwrap`.
pub fn splitAttrNameAndArgs(raw_attr: []const u8): SplitAttr {
    const t = std.mem.trim(u8, raw_attr, " \t\r\n");
    if (open := std.mem.indexOfScalar(u8, t, '(')) {
        if (t[t.len - 1] == ')') {
            return .{
                .name = std.mem.trim(u8, t[0..open], " \t\r\n"),
                .args = std.mem.trim(u8, t[open + 1 .. t.len - 1], " \t\r\n"),
            };
        }
    }
    return .{ .name = t, .args = null };
}

pub struct MethodAttributes {
    pub other_attrs: std.ArrayListUnmanaged([]const u8),
    pub target_specifier: TargetSpecifier?,
    pub expressions: std.ArrayListUnmanaged(ReturnExpression),
    pub generate_await: bool?,
    pub target_trait: ([]const u8)?,
    pub associated_constant: AssociatedConstant?,
    pub expr_attr: TemplateExpr?,

    pub static fn init(): MethodAttributes {
        return .{
            .other_attrs = .empty,
            .target_specifier = null,
            .expressions = .empty,
            .generate_await = null,
            .target_trait = null,
            .associated_constant = null,
            .expr_attr = null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.other_attrs.deinit(allocator);
        _.expressions.deinit(allocator);
    }

    pub fn hasInlineAttribute(): bool {
        let i: usize = 0;
        while (i < _.other_attrs.items.len) {
            const sp = splitAttrNameAndArgs(_.other_attrs.items[i]);
            if (std.mem.eql(u8, sp.name, "inline")) return true;
            i += 1;
        }
        return false;
    }
}

pub struct SegmentAttributes {
    pub other_attrs: std.ArrayListUnmanaged([]const u8),
    pub expressions: std.ArrayListUnmanaged(ReturnExpression),
    pub generate_await: bool?,
    pub target_trait: ([]const u8)?,
    pub expr_attr: TemplateExpr?,

    pub static fn init(): SegmentAttributes {
        return .{
            .other_attrs = .empty,
            .expressions = .empty,
            .generate_await = null,
            .target_trait = null,
            .expr_attr = null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.other_attrs.deinit(allocator);
        _.expressions.deinit(allocator);
    }
}

/// Parse method-level delegation attributes (`#[call]`, `#[field]`, `#[into]`, `#[try_into]`,
/// `#[unwrap]`, `#[await(bool)]`, `#[through(Trait)]`, `#[const(Trait::C)]`, `#[expr(...)]`).
pub fn parseMethodAttributes(allocator: std.mem.Allocator, attrs: []const []const u8): !MethodAttributes {
    let out = MethodAttributes.init();
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < attrs.len) {
        const raw = std.mem.trim(u8, attrs[i], " \t\r\n");
        const sp = splitAttrNameAndArgs(raw);
        if (std.mem.eql(u8, sp.name, "call")) {
            const arg = sp.args orelse return DelegateError.InvalidCallAttribute;
            if (arg.len == 0) return DelegateError.InvalidCallAttribute;
            if (out.target_specifier != null) return DelegateError.MultipleFieldOrCallAttributes;
            out.target_specifier = TargetSpecifier.forMethod(arg);
        } else if (std.mem.eql(u8, sp.name, "field")) {
            if (out.target_specifier != null) return DelegateError.MultipleFieldOrCallAttributes;
            const fa = if (a := sp.args) try GetFieldAttribute.parse(a) else GetFieldAttribute.defaultAttr();
            out.target_specifier = TargetSpecifier.forField(fa);
        } else if (std.mem.eql(u8, sp.name, "into")) {
            if (a := sp.args) {
                if (a.len == 0) return DelegateError.InvalidIntoAttribute;
                try out.expressions.append(allocator, ReturnExpression.intoType(a));
            } else {
                try out.expressions.append(allocator, ReturnExpression.intoAny());
            }
        } else if (std.mem.eql(u8, sp.name, "try_into")) {
            if (a := sp.args) {
                if (std.mem.indexOf(u8, a, "unwrap") != null) return DelegateError.TryIntoUnwrapDeprecated;
            }
            try out.expressions.append(allocator, ReturnExpression.tryInto());
        } else if (std.mem.eql(u8, sp.name, "unwrap")) {
            try out.expressions.append(allocator, ReturnExpression.unwrapExpr());
        } else if (std.mem.eql(u8, sp.name, "await")) {
            const a = sp.args orelse return DelegateError.InvalidAwaitAttribute;
            if (out.generate_await != null) return DelegateError.MultipleAwaitAttributes;
            if (std.mem.eql(u8, a, "true")) {
                out.generate_await = true;
            } else if (std.mem.eql(u8, a, "false")) {
                out.generate_await = false;
            } else {
                return DelegateError.InvalidAwaitAttribute;
            }
        } else if (std.mem.eql(u8, sp.name, "through")) {
            const a = sp.args orelse return DelegateError.InvalidThroughAttribute;
            if (a.len == 0) return DelegateError.InvalidThroughAttribute;
            if (out.target_trait != null) return DelegateError.MultipleThroughAttributes;
            out.target_trait = a;
        } else if (std.mem.eql(u8, sp.name, "const")) {
            const a = sp.args orelse return DelegateError.InvalidConstAttribute;
            if (out.associated_constant != null) return DelegateError.MultipleConstAttributes;
            out.associated_constant = try AssociatedConstant.parse(a);
        } else if (std.mem.eql(u8, sp.name, "expr")) {
            const a = sp.args orelse return DelegateError.InvalidExprAttribute;
            if (out.expr_attr != null) return DelegateError.MultipleExprAttributes;
            out.expr_attr = try TemplateExpr.parse(a);
        } else {
            try out.other_attrs.append(allocator, raw);
        }
        i += 1;
    }

    if (out.associated_constant != null and out.target_specifier != null) {
        return DelegateError.FieldCallAndConstConflict;
    }
    return out;
}

/// Parse segment-level attributes applied to all methods in a `to <expr> { ... }` block.
pub fn parseSegmentAttributes(allocator: std.mem.Allocator, attrs: []const []const u8): !SegmentAttributes {
    let out = SegmentAttributes.init();
    errdefer out.deinit(allocator);

    let i: usize = 0;
    while (i < attrs.len) {
        const raw = std.mem.trim(u8, attrs[i], " \t\r\n");
        const sp = splitAttrNameAndArgs(raw);
        if (std.mem.eql(u8, sp.name, "call") or std.mem.eql(u8, sp.name, "field")) {
            return DelegateError.FieldCallOnSegmentForbidden;
        } else if (std.mem.eql(u8, sp.name, "const")) {
            return DelegateError.ConstOnSegmentForbidden;
        } else if (std.mem.eql(u8, sp.name, "into")) {
            if (a := sp.args) {
                try out.expressions.append(allocator, ReturnExpression.intoType(a));
            } else {
                try out.expressions.append(allocator, ReturnExpression.intoAny());
            }
        } else if (std.mem.eql(u8, sp.name, "try_into")) {
            if (a := sp.args) {
                if (std.mem.indexOf(u8, a, "unwrap") != null) return DelegateError.TryIntoUnwrapDeprecated;
            }
            try out.expressions.append(allocator, ReturnExpression.tryInto());
        } else if (std.mem.eql(u8, sp.name, "unwrap")) {
            try out.expressions.append(allocator, ReturnExpression.unwrapExpr());
        } else if (std.mem.eql(u8, sp.name, "await")) {
            const a = sp.args orelse return DelegateError.InvalidAwaitAttribute;
            if (out.generate_await != null) return DelegateError.MultipleAwaitAttributes;
            if (std.mem.eql(u8, a, "true")) {
                out.generate_await = true;
            } else if (std.mem.eql(u8, a, "false")) {
                out.generate_await = false;
            } else {
                return DelegateError.InvalidAwaitAttribute;
            }
        } else if (std.mem.eql(u8, sp.name, "through")) {
            const a = sp.args orelse return DelegateError.InvalidThroughAttribute;
            if (out.target_trait != null) return DelegateError.MultipleThroughAttributes;
            out.target_trait = a;
        } else if (std.mem.eql(u8, sp.name, "expr")) {
            const a = sp.args orelse return DelegateError.InvalidExprAttribute;
            if (out.expr_attr != null) return DelegateError.MultipleExprAttributes;
            out.expr_attr = try TemplateExpr.parse(a);
        } else {
            try out.other_attrs.append(allocator, raw);
        }
        i += 1;
    }
    return out;
}

/// Apply segment-level defaults onto method-level attributes (mirrors `combine_attributes`).
pub fn combineAttributes(
    allocator: std.mem.Allocator,
    method_attrs: *MethodAttributes,
    segment_attrs: SegmentAttributes,
): !void {
    if (method_attrs.generate_await == null) {
        method_attrs.generate_await = segment_attrs.generate_await;
    }
    if (method_attrs.target_trait == null) {
        method_attrs.target_trait = segment_attrs.target_trait;
    }
    if (method_attrs.expr_attr == null) {
        method_attrs.expr_attr = segment_attrs.expr_attr;
    }

    let i: usize = 0;
    while (i < segment_attrs.expressions.items.len) {
        const expr = segment_attrs.expressions.items[i];
        if (expr.kind == .Into) {
            let has_into = false;
            let k: usize = 0;
            while (k < method_attrs.expressions.items.len) {
                if (method_attrs.expressions.items[k].kind == .Into) {
                    has_into = true;
                    break;
                }
                k += 1;
            }
            if (!has_into) {
                try method_attrs.expressions.insert(allocator, 0, expr);
            }
        } else {
            try method_attrs.expressions.insert(allocator, 0, expr);
        }
        i += 1;
    }

    i = 0;
    while (i < segment_attrs.other_attrs.items.len) {
        const seg_attr = segment_attrs.other_attrs.items[i];
        const seg_name = splitAttrNameAndArgs(seg_attr).name;
        let exists = false;
        let k: usize = 0;
        while (k < method_attrs.other_attrs.items.len) {
            if (std.mem.eql(u8, splitAttrNameAndArgs(method_attrs.other_attrs.items[k]).name, seg_name)) {
                exists = true;
                break;
            }
            k += 1;
        }
        if (!exists) {
            try method_attrs.other_attrs.append(allocator, seg_attr);
        }
        i += 1;
    }
}
