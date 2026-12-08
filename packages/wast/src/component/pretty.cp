// Component Model WAT S-expression pretty-printer (`ComponentFormatter`).
// Formats parsed or resolved Component Model ASTs and `WastVal` values back into WAT text.

import { Id, Index, IndexKind } from "../token.cp";
import { WatFormatter } from "../core/pretty.cp";
import {
    PrimitiveValType,
    ComponentValType,
    ComponentValTypeKind,
    ComponentDefinedType,
    ComponentDefinedTypeKind,
    ComponentFuncType,
    ComponentTypeDef,
    ComponentTypeDefKind,
    TypeBounds,
    TypeBoundsKind,
} from "./types.cp";
import { CanonicalFunc, CanonicalFuncKind, CanonOpt, CanonOptKind } from "./func.cp";
import {
    ComponentSort,
    CoreInstance,
    CoreInstanceKind,
    ComponentInstance,
    ComponentInstanceKind,
    Alias,
    AliasTargetKind,
} from "./instance.cp";
import { ComponentExternDesc, ComponentExternDescKind } from "./import_export.cp";
import { Component, ComponentKind, ComponentFieldKind } from "./component.cp";
import { WastVal, WastValKind } from "./wast_comp.cp";

const std = @import("std");

/// Indenting S-expression formatter for Component Model WAT ASTs and `WastVal`.
pub struct ComponentFormatter {
    pub fmt: WatFormatter,

    pub static fn init(alloc: std.mem.Allocator): ComponentFormatter {
        return ComponentFormatter {
            fmt: WatFormatter.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.fmt.deinit();
    }

    pub fn toOwnedSlice(*_): []u8! {
        return _.fmt.toOwnedSlice();
    }

    pub fn writePrim(*_, p: PrimitiveValType): void! {
        switch (p) {
            PrimitiveValType.Bool => try _.fmt.write("bool"),
            PrimitiveValType.S8 => try _.fmt.write("s8"),
            PrimitiveValType.U8 => try _.fmt.write("u8"),
            PrimitiveValType.S16 => try _.fmt.write("s16"),
            PrimitiveValType.U16 => try _.fmt.write("u16"),
            PrimitiveValType.S32 => try _.fmt.write("s32"),
            PrimitiveValType.U32 => try _.fmt.write("u32"),
            PrimitiveValType.S64 => try _.fmt.write("s64"),
            PrimitiveValType.U64 => try _.fmt.write("u64"),
            PrimitiveValType.F32 => try _.fmt.write("f32"),
            PrimitiveValType.F64 => try _.fmt.write("f64"),
            PrimitiveValType.Char => try _.fmt.write("char"),
            PrimitiveValType.String => try _.fmt.write("string"),
            PrimitiveValType.ErrorContext => try _.fmt.write("error-context"),
        }
    }

    pub fn writeValType(*_, vt: ComponentValType): void! {
        if (vt.kind == ComponentValTypeKind.Primitive) {
            try _.writePrim(vt.prim);
        } else {
            try _.fmt.writeIndex(vt.index);
        }
    }

    pub fn writeSort(*_, sort: ComponentSort): void! {
        switch (sort) {
            ComponentSort.CoreFunc => try _.fmt.write("core func"),
            ComponentSort.CoreTable => try _.fmt.write("core table"),
            ComponentSort.CoreMemory => try _.fmt.write("core memory"),
            ComponentSort.CoreGlobal => try _.fmt.write("core global"),
            ComponentSort.CoreType => try _.fmt.write("core type"),
            ComponentSort.CoreModule => try _.fmt.write("core module"),
            ComponentSort.CoreInstance => try _.fmt.write("core instance"),
            ComponentSort.Func => try _.fmt.write("func"),
            ComponentSort.Value => try _.fmt.write("value"),
            ComponentSort.Type => try _.fmt.write("type"),
            ComponentSort.Component => try _.fmt.write("component"),
            ComponentSort.Instance => try _.fmt.write("instance"),
        }
    }

    pub fn writeDefinedType(*_, dt: *const ComponentDefinedType): void! {
        switch (dt.kind) {
            ComponentDefinedTypeKind.Primitive => try _.writePrim(dt.prim),
            ComponentDefinedTypeKind.Record => {
                try _.fmt.write("(record");
                for (fld of dt.fields.items) {
                    try _.fmt.write(" (field ");
                    try _.fmt.writeQuotedString(fld.name);
                    try _.fmt.writeByte(' ');
                    try _.writeValType(fld.ty);
                    try _.fmt.writeByte(')');
                }
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Variant => {
                try _.fmt.write("(variant");
                for (c of dt.cases.items) {
                    try _.fmt.write(" (case ");
                    try _.fmt.writeQuotedString(c.name);
                    if (cty := c.ty) {
                        try _.fmt.writeByte(' ');
                        try _.writeValType(cty);
                    }
                    try _.fmt.writeByte(')');
                }
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.List => {
                try _.fmt.write("(list ");
                try _.writeValType(dt.elem_ty.?);
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.FixedSizeList => {
                try _.fmt.write("(list ");
                try _.writeValType(dt.elem_ty.?);
                try _.fmt.writeByte(' ');
                try _.fmt.writeU64(@as(u64, dt.fixed_len));
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Tuple => {
                try _.fmt.write("(tuple");
                for (tt of dt.tuple_types.items) {
                    try _.fmt.writeByte(' ');
                    try _.writeValType(tt);
                }
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Flags => {
                try _.fmt.write("(flags");
                for (n of dt.names.items) {
                    try _.fmt.writeByte(' ');
                    try _.fmt.writeQuotedString(n);
                }
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Enum => {
                try _.fmt.write("(enum");
                for (n of dt.names.items) {
                    try _.fmt.writeByte(' ');
                    try _.fmt.writeQuotedString(n);
                }
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Option => {
                try _.fmt.write("(option ");
                try _.writeValType(dt.elem_ty.?);
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Result => {
                try _.fmt.write("(result");
                if (ok := dt.elem_ty) {
                    try _.fmt.writeByte(' ');
                    try _.writeValType(ok);
                }
                if (er := dt.err_ty) {
                    try _.fmt.write(" (error ");
                    try _.writeValType(er);
                    try _.fmt.writeByte(')');
                }
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Own => {
                try _.fmt.write("(own ");
                try _.fmt.writeIndex(dt.resource_idx);
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Borrow => {
                try _.fmt.write("(borrow ");
                try _.fmt.writeIndex(dt.resource_idx);
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Future => {
                try _.fmt.write("(future");
                if (et := dt.elem_ty) {
                    try _.fmt.writeByte(' ');
                    try _.writeValType(et);
                }
                try _.fmt.writeByte(')');
            },
            ComponentDefinedTypeKind.Stream => {
                try _.fmt.write("(stream");
                if (et := dt.elem_ty) {
                    try _.fmt.writeByte(' ');
                    try _.writeValType(et);
                }
                try _.fmt.writeByte(')');
            },
        }
    }

    pub fn writeFuncType(*_, ft: *const ComponentFuncType): void! {
        try _.fmt.write("(func");
        if (ft.is_async) try _.fmt.write(" async");
        for (p of ft.params.items) {
            try _.fmt.write(" (param ");
            try _.fmt.writeQuotedString(p.name);
            try _.fmt.writeByte(' ');
            try _.writeValType(p.ty);
            try _.fmt.writeByte(')');
        }
        if (res := ft.result) {
            try _.fmt.write(" (result ");
            try _.writeValType(res);
            try _.fmt.writeByte(')');
        }
        try _.fmt.writeByte(')');
    }

    pub fn writeComponent(*_, comp: *const Component): void! {
        try _.fmt.write("(component");
        if (cid := comp.id) {
            try _.fmt.writeByte(' ');
            try _.fmt.writeId(cid);
        }
        if (comp.kind == ComponentKind.Binary) {
            try _.fmt.write(" binary");
            for (chunk of comp.binary_chunks.items) {
                try _.fmt.writeByte(' ');
                try _.fmt.writeQuotedString(chunk);
            }
            try _.fmt.writeByte(')');
            return;
        }
        if (comp.fields.items.len == 0) {
            try _.fmt.writeByte(')');
            return;
        }
        _.fmt.indent_level += 1;
        for (f of comp.fields.items) {
            try _.fmt.writeNewline();
            switch (f.kind) {
                ComponentFieldKind.CoreModule => {
                    try _.fmt.write("(core ");
                    try _.fmt.writeModule(&f.core_module.?);
                    try _.fmt.writeByte(')');
                },
                ComponentFieldKind.Type => {
                    const td = &f.comp_type.?;
                    try _.fmt.write("(type");
                    if (tid := td.id) {
                        try _.fmt.writeByte(' ');
                        try _.fmt.writeId(tid);
                    }
                    try _.fmt.writeByte(' ');
                    if (td.kind == ComponentTypeDefKind.Defined) {
                        try _.writeDefinedType(&td.defined);
                    } else if (td.kind == ComponentTypeDefKind.Func) {
                        try _.writeFuncType(&td.func);
                    } else if (td.kind == ComponentTypeDefKind.Resource) {
                        try _.fmt.write("(resource (rep i32))");
                    } else {
                        try _.fmt.write("(instance)");
                    }
                    try _.fmt.writeByte(')');
                },
                ComponentFieldKind.Export => {
                    const exp = &f.export_item.?;
                    try _.fmt.write("(export ");
                    try _.fmt.writeQuotedString(exp.name);
                    try _.fmt.write(" (");
                    try _.writeSort(exp.sort);
                    try _.fmt.writeByte(' ');
                    try _.fmt.writeIndex(exp.index);
                    try _.fmt.write("))");
                },
                ComponentFieldKind.Alias => {
                    const al = &f.alias.?;
                    try _.fmt.write("(alias ");
                    if (al.target_kind == AliasTargetKind.CoreExport) {
                        try _.fmt.write("core export ");
                        try _.fmt.writeIndex(al.instance_idx);
                        try _.fmt.writeByte(' ');
                        try _.fmt.writeQuotedString(al.export_name);
                    } else if (al.target_kind == AliasTargetKind.Export) {
                        try _.fmt.write("export ");
                        try _.fmt.writeIndex(al.instance_idx);
                        try _.fmt.writeByte(' ');
                        try _.fmt.writeQuotedString(al.export_name);
                    } else {
                        try _.fmt.write("outer ");
                        try _.fmt.writeU64(@as(u64, al.outer_count));
                        try _.fmt.writeByte(' ');
                        try _.fmt.writeIndex(al.outer_idx);
                    }
                    try _.fmt.write(" (");
                    try _.writeSort(al.sort);
                    if (aid := al.id) {
                        try _.fmt.writeByte(' ');
                        try _.fmt.writeId(aid);
                    }
                    try _.fmt.write("))");
                },
                else => {
                    try _.fmt.write("(; component field ;)");
                },
            }
        }
        _.fmt.indent_level -= 1;
        try _.fmt.writeNewline();
        try _.fmt.writeByte(')');
    }

    pub fn writeWastVal(*_, val: *const WastVal): void! {
        switch (val.kind) {
            WastValKind.Bool => try _.fmt.write(if (val.bool_val) "(bool.const true)" else "(bool.const false)"),
            WastValKind.U8 => { try _.fmt.write("(u8.const "); try _.fmt.writeU64(val.u64_val); try _.fmt.writeByte(')'); },
            WastValKind.S8 => { try _.fmt.write("(s8.const "); try _.fmt.writeI64(val.i64_val); try _.fmt.writeByte(')'); },
            WastValKind.U16 => { try _.fmt.write("(u16.const "); try _.fmt.writeU64(val.u64_val); try _.fmt.writeByte(')'); },
            WastValKind.S16 => { try _.fmt.write("(s16.const "); try _.fmt.writeI64(val.i64_val); try _.fmt.writeByte(')'); },
            WastValKind.U32 => { try _.fmt.write("(u32.const "); try _.fmt.writeU64(val.u64_val); try _.fmt.writeByte(')'); },
            WastValKind.S32 => { try _.fmt.write("(s32.const "); try _.fmt.writeI64(val.i64_val); try _.fmt.writeByte(')'); },
            WastValKind.U64 => { try _.fmt.write("(u64.const "); try _.fmt.writeU64(val.u64_val); try _.fmt.writeByte(')'); },
            WastValKind.S64 => { try _.fmt.write("(s64.const "); try _.fmt.writeI64(val.i64_val); try _.fmt.writeByte(')'); },
            WastValKind.String => { try _.fmt.write("(str.const "); try _.fmt.writeQuotedString(val.str_val); try _.fmt.writeByte(')'); },
            WastValKind.Enum => { try _.fmt.write("(enum.const "); try _.fmt.writeQuotedString(val.tag_name); try _.fmt.writeByte(')'); },
            WastValKind.List => {
                try _.fmt.write("(list.const");
                for (it of val.items.items) {
                    try _.fmt.writeByte(' ');
                    try _.writeWastVal(it);
                }
                try _.fmt.writeByte(')');
            },
            WastValKind.Tuple => {
                try _.fmt.write("(tuple.const");
                for (it of val.items.items) {
                    try _.fmt.writeByte(' ');
                    try _.writeWastVal(it);
                }
                try _.fmt.writeByte(')');
            },
            WastValKind.Record => {
                try _.fmt.write("(record.const");
                for (fld of val.fields.items) {
                    try _.fmt.write(" (field ");
                    try _.fmt.writeQuotedString(fld.name);
                    try _.fmt.writeByte(' ');
                    try _.writeWastVal(fld.value);
                    try _.fmt.writeByte(')');
                }
                try _.fmt.writeByte(')');
            },
            WastValKind.Flags => {
                try _.fmt.write("(flags.const");
                for (n of val.flag_names.items) {
                    try _.fmt.writeByte(' ');
                    try _.fmt.writeQuotedString(n);
                }
                try _.fmt.writeByte(')');
            },
            WastValKind.Option => {
                if (val.has_payload) {
                    try _.fmt.write("(option.some ");
                    try _.writeWastVal(val.payload.?);
                    try _.fmt.writeByte(')');
                } else {
                    try _.fmt.write("(option.none)");
                }
            },
            WastValKind.Result => {
                try _.fmt.write(if (val.is_ok) "(result.ok" else "(result.err");
                if (val.has_payload) {
                    try _.fmt.writeByte(' ');
                    try _.writeWastVal(val.payload.?);
                }
                try _.fmt.writeByte(')');
            },
            WastValKind.Variant => {
                try _.fmt.write("(variant.const ");
                try _.fmt.writeQuotedString(val.tag_name);
                if (val.has_payload) {
                    try _.fmt.writeByte(' ');
                    try _.writeWastVal(val.payload.?);
                }
                try _.fmt.writeByte(')');
            },
            else => try _.fmt.write("(val)"),
        }
    }
}

/// Formats a Component Model `Component` AST into a newly allocated WAT string.
pub fn formatComponent(alloc: std.mem.Allocator, comp: *const Component): []u8! {
    let cf = ComponentFormatter.init(alloc);
    errdefer cf.deinit();
    try cf.writeComponent(comp);
    return cf.toOwnedSlice();
}

/// Formats a Component Model `WastVal` into a newly allocated WAT string.
pub fn formatWastVal(alloc: std.mem.Allocator, val: *const WastVal): []u8! {
    let cf = ComponentFormatter.init(alloc);
    errdefer cf.deinit();
    try cf.writeWastVal(val);
    return cf.toOwnedSlice();
}
