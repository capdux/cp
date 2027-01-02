// Pretty-printer for ISLE AST definitions via S-expressions.
// Ported from `crates.io/cranelift-isle@0.138.1/src/printer.rs`.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import {
    Def,
    DefKind,
    Ident,
    Type,
    TypeValue,
    TypeValueKind,
    Variant,
    Fields,
    FieldsKind,
    StructField,
    TupleField,
    Decl,
    Attr,
    AttrTargetKind,
    AttrKind,
    AttrKindTag,
    Lanes,
    SpecOp,
    ModelType,
    ModelTypeKind,
    ModelField,
    SpecExpr,
    SpecExprKind,
    Arm,
    FieldInit,
    SpecMacro,
    Modifies,
    Spec,
    ModelValue,
    ModelValueKind,
    Model,
    State,
    Signature,
    Form,
    Instantiation,
    Pattern,
    PatternKind,
    LetDef,
    Expr,
    ExprKind,
    IfLet,
    Rule,
    Extractor,
    Extern,
    ExternKind,
    Converter,
} from "./ast.cp";

/// Discriminant for `SExpr`.
pub enum SExprKind {
    Atom,
    Binding,
    List,
}

/// S-expression representation of ISLE source code prior to printing.
pub struct SExpr {
    pub kind: SExprKind = SExprKind.Atom;
    pub text: []u8 = "",
    pub inner: (*SExpr)? = null;
    pub items: ManagedVec<SExpr> = ManagedVec<SExpr>.init(std.heap.page_allocator);

    /// Create an owned `Atom` S-expression.
    pub static fn atom(alloc: std.mem.Allocator, s: []const u8): !SExpr {
        return SExpr {
            kind: SExprKind.Atom,
            text: try unsafe { alloc.dupe(u8, s) },
        };
    }

    /// Create an `Atom` from a signed integer.
    pub static fn atomInt(alloc: std.mem.Allocator, val: i128): !SExpr {
        return SExpr {
            kind: SExprKind.Atom,
            text: try std.fmt.allocPrint(alloc, "{d}", .{val}),
        };
    }

    /// Create an `Atom` from a `usize`.
    pub static fn atomUsize(alloc: std.mem.Allocator, val: usize): !SExpr {
        return SExpr {
            kind: SExprKind.Atom,
            text: try std.fmt.allocPrint(alloc, "{d}", .{val}),
        };
    }

    /// Create a `Binding` S-expression (`name @ inner`).
    pub static fn binding(alloc: std.mem.Allocator, name: []const u8, sub: SExpr): !SExpr {
        const dup_name = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(dup_name); } }
        let boxed = try unsafe { alloc.create(SExpr) };
        boxed.* = sub;
        return SExpr {
            kind: SExprKind.Binding,
            text: dup_name,
            inner: boxed,
        };
    }

    /// Create a `List` S-expression.
    pub static fn list(items: ManagedVec<SExpr>): SExpr {
        return SExpr {
            kind: SExprKind.List,
            items: items,
        };
    }

    /// Free all owned memory in this `SExpr`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) {
            unsafe { alloc.free(_.text); }
            _.text = "";
        }
        if (sub := _.inner) {
            sub.deinit(alloc);
            unsafe { alloc.destroy(sub); }
            _.inner = null;
        }
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(alloc);
            i += 1;
        }
        _.items.deinit();
    }
}

enum Wrapping {
    Wrap,
    SingleLine,
}

/// Line-wrapping S-expression pretty printer.
pub struct Printer {
    pub out: OwnedBytes = OwnedBytes.init(std.heap.page_allocator);
    pub col: usize = 0;
    pub indent: usize = 0;
    pub width: usize = 80;

    pub static fn new(width: usize): Printer {
        return Printer { width: width };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.out.deinit();
    }

    /// Print an `SExpr` into `_.out`.
    pub fn print(*_, alloc: std.mem.Allocator, sexpr: *const SExpr): !void {
        if (_.out.capacity() == 0) _.out.alloc = alloc;
        try _.printWrapped(alloc, sexpr, Wrapping.Wrap);
    }

    fn printWrapped(*_, alloc: std.mem.Allocator, sexpr: *const SExpr, wrapping: Wrapping): !void {
        switch (sexpr.kind) {
            .Atom => try _.put(alloc, sexpr.text),
            .Binding => {
                try _.put(alloc, sexpr.text);
                try _.put(alloc, " @ ");
                if (sub := sexpr.inner) {
                    try _.printWrapped(alloc, sub, wrapping);
                }
            },
            .List => {
                if (sexpr.items.items.len == 0) {
                    try _.put(alloc, "()");
                    return;
                }
                if (wrapping == .SingleLine or (try _.fits(alloc, sexpr))) {
                    try _.put(alloc, "(");
                    let i: usize = 0;
                    while (i < sexpr.items.items.len) {
                        if (i > 0) try _.put(alloc, " ");
                        try _.printWrapped(alloc, &sexpr.items.items[i], Wrapping.SingleLine);
                        i += 1;
                    }
                    try _.put(alloc, ")");
                } else {
                    try _.put(alloc, "(");
                    try _.printWrapped(alloc, &sexpr.items.items[0], wrapping);
                    _.indent += 1;
                    let i: usize = 1;
                    while (i < sexpr.items.items.len) {
                        try _.nl(alloc);
                        try _.printWrapped(alloc, &sexpr.items.items[i], wrapping);
                        i += 1;
                    }
                    _.indent -= 1;
                    try _.nl(alloc);
                    try _.put(alloc, ")");
                }
            },
        }
    }

    fn fits(alloc: std.mem.Allocator, sexpr: *const SExpr): !bool {
        if (_.col > _.width) return false;
        let remaining = _.width - _.col;
        let stack = ManagedVec<*const SExpr>.init(alloc);
        try stack.push(sexpr);

        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            let consume: usize = 0;
            switch (cur.kind) {
                .Atom => consume = cur.text.len,
                .Binding => {
                    if (sub := cur.inner) {
                        try stack.push(sub);
                    }
                    consume = cur.text.len + 3;
                },
                .List => {
                    let j = cur.items.items.len;
                    while (j > 0) {
                        j -= 1;
                        try stack.push(&cur.items.items[j]);
                    }
                    if (cur.items.items.len == 0) {
                        consume = 2;
                    } else {
                        consume = cur.items.items.len + 1;
                    }
                },
            }
            if (consume > remaining) return false;
            remaining -= consume;
        }
        return true;
    }

    fn put(*_, alloc: std.mem.Allocator, s: []const u8): !void {
        try _.out.appendSlice(s);
        _.col += s.len;
    }

    fn nl(*_, alloc: std.mem.Allocator): !void {
        try _.out.appendByte('\n');
        _.col = 0;
        let i: usize = 0;
        while (i < _.indent) {
            try _.out.appendSlice("    ");
            i += 1;
        }
    }
}

/// Format a list of ISLE definitions into a newly allocated string with the given line width.
pub fn printDefs(alloc: std.mem.Allocator, defs: []const Def, width: usize): ![]u8 {
    let p = Printer.new(width);
    p.out.alloc = alloc;
    errdefer p.deinit(alloc);

    let i: usize = 0;
    while (i < defs.len) {
        if (i > 0) {
            try p.out.appendByte('\n');
            p.col = 0;
        }
        let sexpr = try defToSExpr(alloc, &defs[i]);
        defer sexpr.deinit(alloc);
        try p.print(alloc, &sexpr);
        try p.out.appendByte('\n');
        p.col = 0;
        i += 1;
    }
    return p.out.toOwnedSlice();
}

/// Convert a top-level `Def` to an `SExpr`.
pub fn defToSExpr(alloc: std.mem.Allocator, def: *const Def): !SExpr {
    switch (def.kind) {
        .Pragma => return SExpr.atom(alloc, "(pragma)"),
        .Type => return typeToSExpr(alloc, &def.ty),
        .Rule => return ruleToSExpr(alloc, &def.rule),
        .Extractor => return extractorToSExpr(alloc, &def.extractor),
        .Decl => return declToSExpr(alloc, &def.decl),
        .Spec => return specToSExpr(alloc, &def.spec),
        .Model => return modelToSExpr(alloc, &def.model),
        .Form => return formToSExpr(alloc, &def.form),
        .Instantiation => return instantiationToSExpr(alloc, &def.instantiation),
        .Extern => return externToSExpr(alloc, &def.ext),
        .Converter => return converterToSExpr(alloc, &def.converter),
        .Attr => return attrToSExpr(alloc, &def.attr),
        .SpecMacro => return specMacroToSExpr(alloc, &def.spec_macro),
        .State => return stateToSExpr(alloc, &def.state),
    }
}

fn freeList(alloc: std.mem.Allocator, list: *ManagedVec<SExpr>) {
    let i: usize = 0;
    while (i < list.items.len) {
        list.items[i].deinit(alloc);
        i += 1;
    }
    list.deinit();
}

fn typeToSExpr(alloc: std.mem.Allocator, ty: *const Type): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "type"));
    try parts.push(try SExpr.atom(alloc, ty.name.name));
    if (ty.is_extern) try parts.push(try SExpr.atom(alloc, "extern"));
    if (ty.is_nodebug) try parts.push(try SExpr.atom(alloc, "nodebug"));
    try parts.push(try typeValueToSExpr(alloc, &ty.ty));
    return SExpr { kind: SExprKind.List, items: parts };
}

fn typeValueToSExpr(alloc: std.mem.Allocator, tv: *const TypeValue): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    switch (tv.kind) {
        .Primitive => {
            try parts.push(try SExpr.atom(alloc, "primitive"));
            try parts.push(try SExpr.atom(alloc, tv.primitive_ident.name));
        },
        .Enum => {
            try parts.push(try SExpr.atom(alloc, "enum"));
            for (v of tv.variants.items) {
                try parts.push(try variantToSExpr(alloc, &v));
            }
        },
        .Struct => {
            try parts.push(try SExpr.atom(alloc, "struct"));
            try appendFieldsSExpr(alloc, &parts, &tv.struct_fields);
        },
    }
    return SExpr { kind: SExprKind.List, items: parts };
}

fn variantToSExpr(alloc: std.mem.Allocator, v: *const Variant): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, v.name.name));
    try appendFieldsSExpr(alloc, &parts, &v.fields);
    return SExpr { kind: SExprKind.List, items: parts };
}

fn appendFieldsSExpr(alloc: std.mem.Allocator, parts: *ManagedVec<SExpr>, fields: *const Fields): !void {
    switch (fields.kind) {
        .Unit => {},
        .Struct => {
            for (f of fields.struct_fields.fields.items) {
                let fp = ManagedVec<SExpr>.init(alloc);
                errdefer freeList(alloc, &fp);
                try fp.push(try SExpr.atom(alloc, f.name.name));
                try fp.push(try SExpr.atom(alloc, f.ty.name));
                try parts.push(SExpr { kind: SExprKind.List, items: fp });
            }
        },
        .Tuple => {
            for (f of fields.tuple_fields.fields.items) {
                try parts.push(try SExpr.atom(alloc, f.ty.name));
            }
        },
    }
}

fn declToSExpr(alloc: std.mem.Allocator, d: *const Decl): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "decl"));
    if (d.pure) try parts.push(try SExpr.atom(alloc, "pure"));
    if (d.multi) try parts.push(try SExpr.atom(alloc, "multi"));
    if (d.partial) try parts.push(try SExpr.atom(alloc, "partial"));
    if (d.rec) try parts.push(try SExpr.atom(alloc, "rec"));
    try parts.push(try SExpr.atom(alloc, d.term.name));

    let arg_list = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &arg_list);
    for (a of d.arg_tys.items) {
        try arg_list.push(try SExpr.atom(alloc, a.name));
    }
    try parts.push(SExpr { kind: SExprKind.List, items: arg_list });
    try parts.push(try SExpr.atom(alloc, d.ret_ty.name));
    return SExpr { kind: SExprKind.List, items: parts };
}

fn ruleToSExpr(alloc: std.mem.Allocator, r: *const Rule): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "rule"));
    if (n := r.name) {
        try parts.push(try SExpr.atom(alloc, n.name));
    }
    if (pr := r.prio) {
        try parts.push(try SExpr.atomInt(alloc, pr));
    }
    try parts.push(try patternToSExpr(alloc, &r.pattern));
    for (ifl of r.iflets.items) {
        let il = ManagedVec<SExpr>.init(alloc);
        errdefer freeList(alloc, &il);
        try il.push(try SExpr.atom(alloc, "if-let"));
        try il.push(try patternToSExpr(alloc, &ifl.pattern));
        try il.push(try exprToSExpr(alloc, &ifl.expr));
        try parts.push(SExpr { kind: SExprKind.List, items: il });
    }
    try parts.push(try exprToSExpr(alloc, &r.expr));
    return SExpr { kind: SExprKind.List, items: parts };
}

fn extractorToSExpr(alloc: std.mem.Allocator, e: *const Extractor): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "extractor"));
    let sig = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &sig);
    try sig.push(try SExpr.atom(alloc, e.term.name));
    for (a of e.args.items) {
        try sig.push(try SExpr.atom(alloc, a.name));
    }
    try parts.push(SExpr { kind: SExprKind.List, items: sig });
    try parts.push(try patternToSExpr(alloc, &e.template));
    return SExpr { kind: SExprKind.List, items: parts };
}

fn externToSExpr(alloc: std.mem.Allocator, e: *const Extern): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "extern"));
    switch (e.kind) {
        .Extractor => {
            try parts.push(try SExpr.atom(alloc, "extractor"));
            if (e.infallible) try parts.push(try SExpr.atom(alloc, "infallible"));
            try parts.push(try SExpr.atom(alloc, e.term.name));
            try parts.push(try SExpr.atom(alloc, e.func.name));
        },
        .Constructor => {
            try parts.push(try SExpr.atom(alloc, "constructor"));
            try parts.push(try SExpr.atom(alloc, e.term.name));
            try parts.push(try SExpr.atom(alloc, e.func.name));
        },
        .Const => {
            try parts.push(try SExpr.atom(alloc, "const"));
            const cname = try std.fmt.allocPrint(alloc, "${s}", .{e.term.name});
            try parts.push(SExpr { kind: SExprKind.Atom, text: cname });
            try parts.push(try SExpr.atom(alloc, e.func.name));
        },
    }
    return SExpr { kind: SExprKind.List, items: parts };
}

fn converterToSExpr(alloc: std.mem.Allocator, c: *const Converter): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "convert"));
    try parts.push(try SExpr.atom(alloc, c.inner_ty.name));
    try parts.push(try SExpr.atom(alloc, c.outer_ty.name));
    try parts.push(try SExpr.atom(alloc, c.term.name));
    return SExpr { kind: SExprKind.List, items: parts };
}

fn attrToSExpr(alloc: std.mem.Allocator, a: *const Attr): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "attr"));
    if (a.target.kind == .Rule) {
        try parts.push(try SExpr.atom(alloc, "rule"));
    }
    try parts.push(try SExpr.atom(alloc, a.target.ident.name));
    for (k of a.kinds.items) {
        let kp = ManagedVec<SExpr>.init(alloc);
        errdefer freeList(alloc, &kp);
        switch (k.tag) {
            .Chain => {
                try kp.push(try SExpr.atom(alloc, "veri"));
                try kp.push(try SExpr.atom(alloc, "chain"));
            },
            .Priority => {
                try kp.push(try SExpr.atom(alloc, "veri"));
                try kp.push(try SExpr.atom(alloc, "priority"));
            },
            .Tag => {
                try kp.push(try SExpr.atom(alloc, "tag"));
                try kp.push(try SExpr.atom(alloc, k.tag_ident.name));
            },
        }
        try parts.push(SExpr { kind: SExprKind.List, items: kp });
    }
    return SExpr { kind: SExprKind.List, items: parts };
}

fn specToSExpr(alloc: std.mem.Allocator, s: *const Spec): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "spec"));
    let sig = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &sig);
    try sig.push(try SExpr.atom(alloc, s.term.name));
    for (a of s.args.items) try sig.push(try SExpr.atom(alloc, a.name));
    try parts.push(SExpr { kind: SExprKind.List, items: sig });

    if (s.provides.items.len > 0) {
        let prov = ManagedVec<SExpr>.init(alloc);
        errdefer freeList(alloc, &prov);
        try prov.push(try SExpr.atom(alloc, "provide"));
        for (e of s.provides.items) try prov.push(try specExprToSExpr(alloc, &e));
        try parts.push(SExpr { kind: SExprKind.List, items: prov });
    }
    if (s.requires.items.len > 0) {
        let req = ManagedVec<SExpr>.init(alloc);
        errdefer freeList(alloc, &req);
        try req.push(try SExpr.atom(alloc, "require"));
        for (e of s.requires.items) try req.push(try specExprToSExpr(alloc, &e));
        try parts.push(SExpr { kind: SExprKind.List, items: req });
    }
    if (s.matches.items.len > 0) {
        let mat = ManagedVec<SExpr>.init(alloc);
        errdefer freeList(alloc, &mat);
        try mat.push(try SExpr.atom(alloc, "match"));
        for (e of s.matches.items) try mat.push(try specExprToSExpr(alloc, &e));
        try parts.push(SExpr { kind: SExprKind.List, items: mat });
    }
    for (m of s.modifies.items) {
        let mp = ManagedVec<SExpr>.init(alloc);
        errdefer freeList(alloc, &mp);
        try mp.push(try SExpr.atom(alloc, "modifies"));
        try mp.push(try SExpr.atom(alloc, m.state.name));
        if (c := m.cond) try mp.push(try SExpr.atom(alloc, c.name));
        try parts.push(SExpr { kind: SExprKind.List, items: mp });
    }
    return SExpr { kind: SExprKind.List, items: parts };
}

fn specMacroToSExpr(alloc: std.mem.Allocator, m: *const SpecMacro): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "macro"));
    let sig = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &sig);
    try sig.push(try SExpr.atom(alloc, m.name.name));
    for (p of m.params.items) try sig.push(try SExpr.atom(alloc, p.name));
    try parts.push(SExpr { kind: SExprKind.List, items: sig });
    try parts.push(try specExprToSExpr(alloc, &m.body));
    return SExpr { kind: SExprKind.List, items: parts };
}

fn stateToSExpr(alloc: std.mem.Allocator, s: *const State): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "state"));
    try parts.push(try SExpr.atom(alloc, s.name.name));

    let tp = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &tp);
    try tp.push(try SExpr.atom(alloc, "type"));
    try tp.push(try modelTypeToSExpr(alloc, &s.ty));
    try parts.push(SExpr { kind: SExprKind.List, items: tp });

    let dp = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &dp);
    try dp.push(try SExpr.atom(alloc, "default"));
    try dp.push(try specExprToSExpr(alloc, &s.default_expr));
    try parts.push(SExpr { kind: SExprKind.List, items: dp });
    return SExpr { kind: SExprKind.List, items: parts };
}

fn modelToSExpr(alloc: std.mem.Allocator, m: *const Model): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "model"));
    try parts.push(try SExpr.atom(alloc, m.name.name));

    let vp = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &vp);
    if (m.val.kind == .TypeValue) {
        try vp.push(try SExpr.atom(alloc, "type"));
        try vp.push(try modelTypeToSExpr(alloc, &m.val.ty));
    } else {
        try vp.push(try SExpr.atom(alloc, "const"));
        try vp.push(try specExprToSExpr(alloc, &m.val.const_expr));
    }
    try parts.push(SExpr { kind: SExprKind.List, items: vp });
    return SExpr { kind: SExprKind.List, items: parts };
}

fn formToSExpr(alloc: std.mem.Allocator, f: *const Form): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "form"));
    try parts.push(try SExpr.atom(alloc, f.name.name));
    for (sig of f.signatures.items) {
        try parts.push(try signatureToSExpr(alloc, &sig));
    }
    return SExpr { kind: SExprKind.List, items: parts };
}

fn signatureToSExpr(alloc: std.mem.Allocator, sig: *const Signature): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);

    let ap = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &ap);
    try ap.push(try SExpr.atom(alloc, "args"));
    for (a of sig.args.items) try ap.push(try modelTypeToSExpr(alloc, &a));
    try parts.push(SExpr { kind: SExprKind.List, items: ap });

    let rp = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &rp);
    try rp.push(try SExpr.atom(alloc, "ret"));
    try rp.push(try modelTypeToSExpr(alloc, &sig.ret));
    try parts.push(SExpr { kind: SExprKind.List, items: rp });
    return SExpr { kind: SExprKind.List, items: parts };
}

fn instantiationToSExpr(alloc: std.mem.Allocator, inst: *const Instantiation): !SExpr {
    let parts = ManagedVec<SExpr>.init(alloc);
    errdefer freeList(alloc, &parts);
    try parts.push(try SExpr.atom(alloc, "instantiate"));
    try parts.push(try SExpr.atom(alloc, inst.term.name));
    if (f := inst.form) {
        try parts.push(try SExpr.atom(alloc, f.name));
    } else {
        for (sig of inst.signatures.items) {
            try parts.push(try signatureToSExpr(alloc, &sig));
        }
    }
    for (t of inst.tags.items) {
        let tp = ManagedVec<SExpr>.init(alloc);
        errdefer freeList(alloc, &tp);
        try tp.push(try SExpr.atom(alloc, "tag"));
        try tp.push(try SExpr.atom(alloc, t.name));
        try parts.push(SExpr { kind: SExprKind.List, items: tp });
    }
    return SExpr { kind: SExprKind.List, items: parts };
}

fn modelTypeToSExpr(alloc: std.mem.Allocator, mt: *const ModelType): !SExpr {
    switch (mt.kind) {
        .Unit => return SExpr.atom(alloc, "Unit"),
        .Int => return SExpr.atom(alloc, "Int"),
        .Bool => return SExpr.atom(alloc, "Bool"),
        .Unspecified => return SExpr.atom(alloc, "!"),
        .Auto => return SExpr.atom(alloc, "_"),
        .BitVec => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "bv"));
            if (w := mt.bv_width) {
                try parts.push(try SExpr.atomUsize(alloc, w));
            }
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .BitVecOneOf => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "bv"));
            let ws = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &ws);
            for (w of mt.bv_widths.items) try ws.push(try SExpr.atomUsize(alloc, w));
            try parts.push(SExpr { kind: SExprKind.List, items: ws });
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .BitVecLanes => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "bv"));
            try parts.push(try SExpr.atomUsize(alloc, mt.lane_bits));
            try parts.push(try SExpr.atom(alloc, "x"));
            try parts.push(try SExpr.atomUsize(alloc, mt.lanes));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Struct => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "struct"));
            for (f of mt.struct_fields.items) {
                let fp = ManagedVec<SExpr>.init(alloc);
                errdefer freeList(alloc, &fp);
                try fp.push(try SExpr.atom(alloc, f.name.name));
                if (ft := f.ty) try fp.push(try modelTypeToSExpr(alloc, ft));
                try parts.push(SExpr { kind: SExprKind.List, items: fp });
            }
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Named => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "named"));
            try parts.push(try SExpr.atom(alloc, mt.named.name));
            return SExpr { kind: SExprKind.List, items: parts };
        },
    }
}

fn specExprToSExpr(alloc: std.mem.Allocator, e: *const SpecExpr): !SExpr {
    switch (e.kind) {
        .ConstInt => return SExpr.atomInt(alloc, e.int_val),
        .ConstBitVec => {
            const s = try std.fmt.allocPrint(alloc, "#x{x}", .{e.bv_val});
            return SExpr { kind: SExprKind.Atom, text: s };
        },
        .ConstBool => return SExpr.atom(alloc, if (e.bool_val) "true" else "false"),
        .Var => return SExpr.atom(alloc, e.ident.name),
        .Op => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, specOpName(e.op)));
            for (a of e.args.items) try parts.push(try specExprToSExpr(alloc, &a));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .As => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "as"));
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            if (mt := e.model_ty) try parts.push(try modelTypeToSExpr(alloc, mt));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Field => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            const fname = try std.fmt.allocPrint(alloc, ":{s}", .{e.ident.name});
            try parts.push(SExpr { kind: SExprKind.Atom, text: fname });
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Discriminator => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            const dname = try std.fmt.allocPrint(alloc, "{s}?", .{e.ident.name});
            try parts.push(SExpr { kind: SExprKind.Atom, text: dname });
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Match => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "match"));
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            for (arm of e.arms.items) {
                let ap = ManagedVec<SExpr>.init(alloc);
                errdefer freeList(alloc, &ap);
                let head = ManagedVec<SExpr>.init(alloc);
                errdefer freeList(alloc, &head);
                try head.push(try SExpr.atom(alloc, arm.variant.name));
                for (a of arm.args.items) try head.push(try SExpr.atom(alloc, a.name));
                try ap.push(SExpr { kind: SExprKind.List, items: head });
                if (b := arm.body) try ap.push(try specExprToSExpr(alloc, b));
                try parts.push(SExpr { kind: SExprKind.List, items: ap });
            }
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Let => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "let"));
            let defs = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &defs);
            for (b of e.bindings.items) {
                let bp = ManagedVec<SExpr>.init(alloc);
                errdefer freeList(alloc, &bp);
                try bp.push(try SExpr.atom(alloc, b.name.name));
                if (be := b.expr) try bp.push(try specExprToSExpr(alloc, be));
                try defs.push(SExpr { kind: SExprKind.List, items: bp });
            }
            try parts.push(SExpr { kind: SExprKind.List, items: defs });
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .LaneMap => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            const kw = switch (e.reduce) {
                .Map => "lanemap",
                .All => "all_lanes",
                .Any => "any_lanes",
            };
            try parts.push(try SExpr.atom(alloc, kw));
            let defs = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &defs);
            for (b of e.bindings.items) {
                let bp = ManagedVec<SExpr>.init(alloc);
                errdefer freeList(alloc, &bp);
                try bp.push(try SExpr.atom(alloc, b.name.name));
                if (be := b.expr) try bp.push(try specExprToSExpr(alloc, be));
                try defs.push(SExpr { kind: SExprKind.List, items: bp });
            }
            try parts.push(SExpr { kind: SExprKind.List, items: defs });
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .With => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "with"));
            let decls = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &decls);
            for (id of e.idents.items) try decls.push(try SExpr.atom(alloc, id.name));
            try parts.push(SExpr { kind: SExprKind.List, items: decls });
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Macro => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "macro"));
            let params = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &params);
            for (id of e.idents.items) try params.push(try SExpr.atom(alloc, id.name));
            try parts.push(SExpr { kind: SExprKind.List, items: params });
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Expand => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            const ename = try std.fmt.allocPrint(alloc, "{s}!", .{e.ident.name});
            try parts.push(SExpr { kind: SExprKind.Atom, text: ename });
            for (a of e.args.items) try parts.push(try specExprToSExpr(alloc, &a));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Pair => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            if (sa := e.sub_a) try parts.push(try specExprToSExpr(alloc, sa));
            if (sb := e.sub_b) try parts.push(try specExprToSExpr(alloc, sb));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Enum => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            const qname = try std.fmt.allocPrint(alloc, "{s}.{s}", .{ e.ident.name, e.ident2.name });
            try parts.push(SExpr { kind: SExprKind.Atom, text: qname });
            for (a of e.args.items) try parts.push(try specExprToSExpr(alloc, &a));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Struct => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "struct"));
            for (f of e.fields.items) {
                let fp = ManagedVec<SExpr>.init(alloc);
                errdefer freeList(alloc, &fp);
                try fp.push(try SExpr.atom(alloc, f.name.name));
                if (v := f.value) try fp.push(try specExprToSExpr(alloc, v));
                try parts.push(SExpr { kind: SExprKind.List, items: fp });
            }
            return SExpr { kind: SExprKind.List, items: parts };
        },
    }
}

fn patternToSExpr(alloc: std.mem.Allocator, p: *const Pattern): !SExpr {
    switch (p.kind) {
        .Var => return SExpr.atom(alloc, p.ident.name),
        .BindPattern => {
            const sub = if (sp := p.subpat) try patternToSExpr(alloc, sp) else try SExpr.atom(alloc, "_");
            return SExpr.binding(alloc, p.ident.name, sub);
        },
        .ConstInt => return SExpr.atomInt(alloc, p.int_val),
        .ConstBool => return SExpr.atom(alloc, if (p.bool_val) "true" else "false"),
        .ConstPrim => {
            const s = try std.fmt.allocPrint(alloc, "${s}", .{p.ident.name});
            return SExpr { kind: SExprKind.Atom, text: s };
        },
        .Wildcard => return SExpr.atom(alloc, "_"),
        .Term => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, p.ident.name));
            for (a of p.args.items) try parts.push(try patternToSExpr(alloc, &a));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .And => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "and"));
            for (a of p.args.items) try parts.push(try patternToSExpr(alloc, &a));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .MacroArg => return SExpr.atom(alloc, "<macro-arg>"),
    }
}

fn exprToSExpr(alloc: std.mem.Allocator, e: *const Expr): !SExpr {
    switch (e.kind) {
        .Term => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, e.ident.name));
            for (a of e.args.items) try parts.push(try exprToSExpr(alloc, &a));
            return SExpr { kind: SExprKind.List, items: parts };
        },
        .Var => return SExpr.atom(alloc, e.ident.name),
        .ConstInt => return SExpr.atomInt(alloc, e.int_val),
        .ConstBool => return SExpr.atom(alloc, if (e.bool_val) "true" else "false"),
        .ConstPrim => {
            const s = try std.fmt.allocPrint(alloc, "${s}", .{e.ident.name});
            return SExpr { kind: SExprKind.Atom, text: s };
        },
        .Let => {
            let parts = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &parts);
            try parts.push(try SExpr.atom(alloc, "let"));
            let defs = ManagedVec<SExpr>.init(alloc);
            errdefer freeList(alloc, &defs);
            for (d of e.defs.items) {
                let dp = ManagedVec<SExpr>.init(alloc);
                errdefer freeList(alloc, &dp);
                try dp.push(try SExpr.atom(alloc, d.var_ident.name));
                try dp.push(try SExpr.atom(alloc, d.ty.name));
                if (v := d.val) try dp.push(try exprToSExpr(alloc, v));
                try defs.push(SExpr { kind: SExprKind.List, items: dp });
            }
            try parts.push(SExpr { kind: SExprKind.List, items: defs });
            if (b := e.body) try parts.push(try exprToSExpr(alloc, b));
            return SExpr { kind: SExprKind.List, items: parts };
        },
    }
}

/// Return the canonical ISLE string representation of a `SpecOp`.
pub fn specOpName(op: SpecOp): []const u8 {
    switch (op) {
        .Eq => return "=",
        .And => return "and",
        .Not => return "not",
        .Imp => return "=>",
        .Or => return "or",
        .Add => return "+",
        .Sub => return "-",
        .Mul => return "*",
        .Lte => return "<=",
        .Lt => return "<",
        .Gte => return ">=",
        .Gt => return ">",
        .BVNot => return "bvnot",
        .BVAnd => return "bvand",
        .BVOr => return "bvor",
        .BVXor => return "bvxor",
        .BVNeg => return "bvneg",
        .BVAdd => return "bvadd",
        .BVSub => return "bvsub",
        .BVMul => return "bvmul",
        .BVUdiv => return "bvudiv",
        .BVUrem => return "bvurem",
        .BVSdiv => return "bvsdiv",
        .BVSrem => return "bvsrem",
        .BVShl => return "bvshl",
        .BVLshr => return "bvlshr",
        .BVAshr => return "bvashr",
        .BVSaddo => return "bvsaddo",
        .BVUle => return "bvule",
        .BVUlt => return "bvult",
        .BVUgt => return "bvugt",
        .BVUge => return "bvuge",
        .BVSlt => return "bvslt",
        .BVSle => return "bvsle",
        .BVSgt => return "bvsgt",
        .BVSge => return "bvsge",
        .Rotr => return "rotr",
        .Rotl => return "rotl",
        .Extract => return "extract",
        .ZeroExt => return "zero_ext",
        .SignExt => return "sign_ext",
        .Concat => return "concat",
        .Replicate => return "replicate",
        .ConvTo => return "conv_to",
        .Int2BV => return "int2bv",
        .BV2Nat => return "bv2nat",
        .ToFP => return "to_fp",
        .FPToUBV => return "fp.to_ubv",
        .FPToSBV => return "fp.to_sbv",
        .ToFPUnsigned => return "to_fp_unsigned",
        .ToFPFromFP => return "to_fp_from_fp",
        .WidthOf => return "widthof",
        .LanesOf => return "lanesof",
        .If => return "if",
        .Switch => return "switch",
        .Popcnt => return "popcnt",
        .Rev => return "rev",
        .Cls => return "cls",
        .Clz => return "clz",
        .FPPositiveInfinity => return "fp.+oo",
        .FPNegativeInfinity => return "fp.-oo",
        .FPPositiveZero => return "fp.+zero",
        .FPNegativeZero => return "fp.-zero",
        .FPNaN => return "fp.NaN",
        .FPEq => return "fp.eq",
        .FPNe => return "fp.ne",
        .FPLt => return "fp.lt",
        .FPGt => return "fp.gt",
        .FPLe => return "fp.le",
        .FPGe => return "fp.ge",
        .FPAdd => return "fp.add",
        .FPSub => return "fp.sub",
        .FPMul => return "fp.mul",
        .FPDiv => return "fp.div",
        .FPMin => return "fp.min",
        .FPMax => return "fp.max",
        .FPNeg => return "fp.neg",
        .FPCeil => return "fp.ceil",
        .FPFloor => return "fp.floor",
        .FPSqrt => return "fp.sqrt",
        .FPTrunc => return "fp.trunc",
        .FPNearest => return "fp.nearest",
        .FPIsZero => return "fp.isZero",
        .FPIsInfinite => return "fp.isInfinite",
        .FPIsNaN => return "fp.isNaN",
        .FPIsNegative => return "fp.isNegative",
        .FPIsPositive => return "fp.isPositive",
    }
}
