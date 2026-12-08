// WebAssembly Component Model AST expansion (desugaring inline func types on imports & canon lift).
// Ported from crates.io/wast@264.0.0 src/component/expand.rs.

import { Span } from "../error.cp";
import { Index } from "../token.cp";
import { Gensym } from "../names.cp";
import {
    ComponentTypeDef,
    ComponentTypeDefKind,
    ComponentTypeUse,
} from "./types.cp";
import { CanonicalFuncKind } from "./func.cp";
import { ComponentExternDescKind } from "./import_export.cp";
import { Component, ComponentKind, ComponentField, ComponentFieldKind } from "./component.cp";

const std = @import("std");

/// Expands inline type definitions in a Component Model `Component` into explicit `(type ...)` fields
/// preceding the items that reference them.
pub fn expandComponent(alloc: std.mem.Allocator, comp: *Component): void! {
    if (comp.kind == ComponentKind.Binary) return;

    let gensym = Gensym.init();
    let expanded = std.ArrayListUnmanaged(ComponentField).empty;
    errdefer {
        let k: usize = 0;
        while (k < expanded.items.len) {
            expanded.items[k].deinit(alloc);
            k += 1;
        }
        expanded.deinit(alloc);
    }

    let i: usize = 0;
    while (i < comp.fields.items.len) {
        let field = comp.fields.items[i];
        i += 1;

        switch (field.kind) {
            ComponentFieldKind.Import => {
                let imp = &field.import_item.?;
                if (imp.desc.kind == ComponentExternDescKind.Func) {
                    try expandTypeUseInto(alloc, &imp.desc.func_ty, imp.span, &gensym, &expanded);
                }
                try expanded.append(alloc, field);
            },
            ComponentFieldKind.Canon => {
                let cf = &field.canon.?;
                if (cf.kind == CanonicalFuncKind.Lift) {
                    try expandTypeUseInto(alloc, &cf.ty_use, cf.span, &gensym, &expanded);
                }
                try expanded.append(alloc, field);
            },
            else => {
                try expanded.append(alloc, field);
            },
        }
    }

    comp.fields.deinit(alloc);
    comp.fields = expanded;
}

fn expandTypeUseInto(
    alloc: std.mem.Allocator,
    tu: *ComponentTypeUse,
    span: Span,
    gensym: *Gensym,
    out: *std.ArrayListUnmanaged(ComponentField),
): void! {
    if (tu.index != null) return;
    if (tu.inline_func == null) return;

    const tid = gensym.gen(span);
    let td = ComponentTypeDef.init(span, tid, ComponentTypeDefKind.Func);
    td.func = tu.inline_func.?;
    tu.inline_func = null;
    tu.index = Index.fromId(tid);

    let f = ComponentField.empty(ComponentFieldKind.Type);
    f.comp_type = td;
    try out.append(alloc, f);
}
