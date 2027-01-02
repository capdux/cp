// WebAssembly Component Model binary encoder (`\0asm\x0d\0\x01\0`).
// Ported from crates.io/wast@264.0.0 src/component/binary.rs.

import {
    BinaryWriter,
    EncodeOptions,
    COMP_SEC_CUSTOM,
    COMP_SEC_CORE_MODULE,
    COMP_SEC_CORE_INSTANCE,
    COMP_SEC_CORE_TYPE,
    COMP_SEC_COMPONENT,
    COMP_SEC_INSTANCE,
    COMP_SEC_ALIAS,
    COMP_SEC_TYPE,
    COMP_SEC_CANON,
    COMP_SEC_START,
    COMP_SEC_IMPORT,
    COMP_SEC_EXPORT,
} from "../encode.cp";
import { exportKindByte } from "../core/import_export.cp";
import { encodeCoreModule, writeSubType } from "../core/binary.cp";
import {
    PrimitiveValType,
    primitiveValTypeByte,
    ComponentValType,
    ComponentValTypeKind,
    ComponentDefinedType,
    ComponentDefinedTypeKind,
    ComponentTypeDef,
    ComponentTypeDefKind,
    CoreTypeDef,
    CoreTypeDefKind,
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
import { Component, ComponentKind, ComponentField, ComponentFieldKind } from "./component.cp";
import { resolveComponent } from "./resolve.cp";
import { OwnedBytes } from "cap:col";

const std = @import("std");

/// Resolves and encodes a Component Model `Component` to its `.wasm` binary format.
pub fn encodeComponent(alloc: std.mem.Allocator, comp: *Component, opts: EncodeOptions): []u8! {
    if (comp.kind == ComponentKind.Binary) {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();
        for (chunk of comp.binary_chunks.items) {
            try out.appendSlice(chunk);
        }
        return out.toOwnedSlice();
    }

    let ns = try resolveComponent(alloc, comp);
    defer ns.deinit(alloc);

    let out = BinaryWriter.init(alloc);
    errdefer out.deinit();

    try out.writeComponentHeader();

    let i: usize = 0;
    while (i < comp.fields.items.len) {
        let f = &comp.fields.items[i];
        switch (f.kind) {
            ComponentFieldKind.CoreModule => {
                const mod_bytes = try encodeCoreModule(alloc, &f.core_module.?, opts);
                defer { unsafe { alloc.free(mod_bytes); } }
                try out.writeSection(COMP_SEC_CORE_MODULE, mod_bytes);
            },
            ComponentFieldKind.CoreInstance => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                try sec.writeU32(1);
                try writeCoreInstance(&sec, &f.core_instance.?);
                try out.writeSection(COMP_SEC_CORE_INSTANCE, sec.bytes());
            },
            ComponentFieldKind.CoreType => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                try sec.writeU32(1);
                try writeCoreTypeDef(&sec, &f.core_type.?);
                try out.writeSection(COMP_SEC_CORE_TYPE, sec.bytes());
            },
            ComponentFieldKind.Type => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                try sec.writeU32(1);
                try writeComponentTypeDef(&sec, &f.comp_type.?);
                try out.writeSection(COMP_SEC_TYPE, sec.bytes());
            },
            ComponentFieldKind.Canon => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                try sec.writeU32(1);
                try writeCanonicalFunc(&sec, &f.canon.?);
                try out.writeSection(COMP_SEC_CANON, sec.bytes());
            },
            ComponentFieldKind.Alias => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                try sec.writeU32(1);
                try writeAlias(&sec, &f.alias.?);
                try out.writeSection(COMP_SEC_ALIAS, sec.bytes());
            },
            ComponentFieldKind.Instance => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                try sec.writeU32(1);
                try writeComponentInstance(&sec, &f.instance.?);
                try out.writeSection(COMP_SEC_INSTANCE, sec.bytes());
            },
            ComponentFieldKind.Import => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                try sec.writeU32(1);
                const imp = &f.import_item.?;
                try sec.writeByte(0x00); // kebab/interface name discriminant
                try sec.writeName(imp.name);
                try writeComponentExternDesc(&sec, &imp.desc);
                try out.writeSection(COMP_SEC_IMPORT, sec.bytes());
            },
            ComponentFieldKind.Export => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                try sec.writeU32(1);
                const exp = &f.export_item.?;
                try sec.writeByte(0x00);
                try sec.writeName(exp.name);
                try writeComponentSort(&sec, exp.sort);
                try sec.writeU32(try exp.index.unwrapNum());
                if (exp.ty != null) {
                    try sec.writeByte(0x01);
                    try writeComponentExternDesc(&sec, &exp.ty.?);
                } else {
                    try sec.writeByte(0x00);
                }
                try out.writeSection(COMP_SEC_EXPORT, sec.bytes());
            },
            ComponentFieldKind.Start => {
                let sec = BinaryWriter.init(alloc);
                defer sec.deinit();
                const st = &f.start.?;
                try sec.writeU32(try st.func.unwrapNum());
                try sec.writeUsize(st.args.items.len);
                for (arg of st.args.items) {
                    try sec.writeU32(try arg.unwrapNum());
                }
                try sec.writeU32(st.results);
                try out.writeSection(COMP_SEC_START, sec.bytes());
            },
            ComponentFieldKind.Custom => {
                const c = &f.custom.?;
                const payload = try c.encodePayload(alloc);
                defer { unsafe { alloc.free(payload); } }
                try out.writeCustomSection(c.name(), payload);
            },
            else => {},
        }
        i += 1;
    }

    return out.toOwnedSlice();
}

fn writeComponentSort(w: *BinaryWriter, sort: ComponentSort): void! {
    switch (sort) {
        ComponentSort.CoreFunc => {
            try w.writeByte(0x00);
            try w.writeByte(0x00);
        },
        ComponentSort.CoreTable => {
            try w.writeByte(0x00);
            try w.writeByte(0x01);
        },
        ComponentSort.CoreMemory => {
            try w.writeByte(0x00);
            try w.writeByte(0x02);
        },
        ComponentSort.CoreGlobal => {
            try w.writeByte(0x00);
            try w.writeByte(0x03);
        },
        ComponentSort.CoreType => {
            try w.writeByte(0x00);
            try w.writeByte(0x10);
        },
        ComponentSort.CoreModule => {
            try w.writeByte(0x00);
            try w.writeByte(0x11);
        },
        ComponentSort.CoreInstance => {
            try w.writeByte(0x00);
            try w.writeByte(0x12);
        },
        ComponentSort.Func => try w.writeByte(0x01),
        ComponentSort.Value => try w.writeByte(0x02),
        ComponentSort.Type => try w.writeByte(0x03),
        ComponentSort.Component => try w.writeByte(0x04),
        ComponentSort.Instance => try w.writeByte(0x05),
    }
}

fn writeComponentValType(w: *BinaryWriter, vt: ComponentValType): void! {
    if (vt.kind == ComponentValTypeKind.Primitive) {
        try w.writeByte(primitiveValTypeByte(vt.prim));
    } else {
        try w.writeS33(@as(i64, try vt.index.unwrapNum()));
    }
}

fn writeComponentDefinedType(w: *BinaryWriter, dt: *const ComponentDefinedType): void! {
    switch (dt.kind) {
        ComponentDefinedTypeKind.Primitive => try w.writeByte(primitiveValTypeByte(dt.prim)),
        ComponentDefinedTypeKind.Record => {
            try w.writeByte(0x72);
            try w.writeUsize(dt.fields.items.len);
            for (fld of dt.fields.items) {
                try w.writeName(fld.name);
                try writeComponentValType(w, fld.ty);
            }
        },
        ComponentDefinedTypeKind.Variant => {
            try w.writeByte(0x71);
            try w.writeUsize(dt.cases.items.len);
            for (c of dt.cases.items) {
                try w.writeName(c.name);
                if (cty := c.ty) {
                    try w.writeByte(0x01);
                    try writeComponentValType(w, cty);
                } else {
                    try w.writeByte(0x00);
                }
                try w.writeByte(0x00); // refines = None
            }
        },
        ComponentDefinedTypeKind.List => {
            try w.writeByte(0x70);
            try writeComponentValType(w, dt.elem_ty.?);
        },
        ComponentDefinedTypeKind.FixedSizeList => {
            try w.writeByte(0x67);
            try writeComponentValType(w, dt.elem_ty.?);
            try w.writeU32(dt.fixed_len);
        },
        ComponentDefinedTypeKind.Tuple => {
            try w.writeByte(0x6f);
            try w.writeUsize(dt.tuple_types.items.len);
            for (tt of dt.tuple_types.items) {
                try writeComponentValType(w, tt);
            }
        },
        ComponentDefinedTypeKind.Flags => {
            try w.writeByte(0x6e);
            try w.writeUsize(dt.names.items.len);
            for (n of dt.names.items) {
                try w.writeName(n);
            }
        },
        ComponentDefinedTypeKind.Enum => {
            try w.writeByte(0x6d);
            try w.writeUsize(dt.names.items.len);
            for (n of dt.names.items) {
                try w.writeName(n);
            }
        },
        ComponentDefinedTypeKind.Option => {
            try w.writeByte(0x6b);
            try writeComponentValType(w, dt.elem_ty.?);
        },
        ComponentDefinedTypeKind.Result => {
            try w.writeByte(0x6a);
            if (ok_ty := dt.elem_ty) {
                try w.writeByte(0x01);
                try writeComponentValType(w, ok_ty);
            } else {
                try w.writeByte(0x00);
            }
            if (err_ty := dt.err_ty) {
                try w.writeByte(0x01);
                try writeComponentValType(w, err_ty);
            } else {
                try w.writeByte(0x00);
            }
        },
        ComponentDefinedTypeKind.Own => {
            try w.writeByte(0x69);
            try w.writeU32(try dt.resource_idx.unwrapNum());
        },
        ComponentDefinedTypeKind.Borrow => {
            try w.writeByte(0x68);
            try w.writeU32(try dt.resource_idx.unwrapNum());
        },
        ComponentDefinedTypeKind.Future => {
            try w.writeByte(0x65);
            if (et := dt.elem_ty) {
                try w.writeByte(0x01);
                try writeComponentValType(w, et);
            } else {
                try w.writeByte(0x00);
            }
        },
        ComponentDefinedTypeKind.Stream => {
            try w.writeByte(0x66);
            if (et := dt.elem_ty) {
                try w.writeByte(0x01);
                try writeComponentValType(w, et);
            } else {
                try w.writeByte(0x00);
            }
        },
    }
}

fn writeComponentTypeDef(w: *BinaryWriter, td: *const ComponentTypeDef): void! {
    switch (td.kind) {
        ComponentTypeDefKind.Defined => try writeComponentDefinedType(w, &td.defined),
        ComponentTypeDefKind.Func => {
            try w.writeByte(if (td.func.is_async) 0x43 else 0x40);
            try w.writeUsize(td.func.params.items.len);
            for (param of td.func.params.items) {
                try w.writeName(param.name);
                try writeComponentValType(w, param.ty);
            }
            if (res := td.func.result) {
                try w.writeByte(0x00); // single unnamed result
                try writeComponentValType(w, res);
            } else {
                try w.writeByte(0x01); // 0 results
                try w.writeByte(0x00);
            }
        },
        ComponentTypeDefKind.Resource => {
            try w.writeByte(0x3f);
            try w.writeByte(0x7f); // i32 rep
            if (dtor := td.resource.dtor) {
                try w.writeByte(0x01);
                try w.writeU32(try dtor.unwrapNum());
            } else {
                try w.writeByte(0x00);
            }
        },
        ComponentTypeDefKind.Component => {
            try w.writeByte(0x41);
            try w.writeU32(0);
        },
        ComponentTypeDefKind.Instance => {
            try w.writeByte(0x42);
            try w.writeU32(0);
        },
    }
}

fn writeCoreTypeDef(w: *BinaryWriter, ct: *const CoreTypeDef): void! {
    if (ct.kind == CoreTypeDefKind.DefType) {
        try writeSubType(w, &ct.def_type.?.sub_type);
        return;
    }
    try w.writeByte(0x50); // module type
    try w.writeU32(0);
}

fn writeComponentExternDesc(w: *BinaryWriter, desc: *const ComponentExternDesc): void! {
    switch (desc.kind) {
        ComponentExternDescKind.CoreModule => {
            try w.writeByte(0x00);
            try w.writeByte(0x11);
            try w.writeU32(if (ti := desc.type_idx) try ti.unwrapNum() else 0);
        },
        ComponentExternDescKind.Func => {
            try w.writeByte(0x01);
            try w.writeU32(if (ti := desc.func_ty.index) try ti.unwrapNum() else 0);
        },
        ComponentExternDescKind.Value => {
            try w.writeByte(0x02);
            try writeComponentValType(w, desc.val_ty.?);
        },
        ComponentExternDescKind.Type => {
            try w.writeByte(0x03);
            if (tb := desc.type_bounds) {
                if (tb.kind == TypeBoundsKind.Eq) {
                    try w.writeByte(0x00);
                    try w.writeU32(try tb.index.unwrapNum());
                } else {
                    try w.writeByte(0x01);
                }
            } else {
                try w.writeByte(0x01);
            }
        },
        ComponentExternDescKind.Component => {
            try w.writeByte(0x04);
            try w.writeU32(if (ti := desc.type_idx) try ti.unwrapNum() else 0);
        },
        ComponentExternDescKind.Instance => {
            try w.writeByte(0x05);
            try w.writeU32(if (ti := desc.type_idx) try ti.unwrapNum() else 0);
        },
    }
}

fn writeCanonOpts(w: *BinaryWriter, opts: []const CanonOpt): void! {
    try w.writeUsize(opts.len);
    for (opt of opts) {
        switch (opt.kind) {
            CanonOptKind.StringUtf8 => try w.writeByte(0x00),
            CanonOptKind.StringUtf16 => try w.writeByte(0x01),
            CanonOptKind.StringLatin1Utf16 => try w.writeByte(0x02),
            CanonOptKind.Memory => {
                try w.writeByte(0x03);
                try w.writeU32(try opt.index.unwrapNum());
            },
            CanonOptKind.Realloc => {
                try w.writeByte(0x04);
                try w.writeU32(try opt.index.unwrapNum());
            },
            CanonOptKind.PostReturn => {
                try w.writeByte(0x05);
                try w.writeU32(try opt.index.unwrapNum());
            },
            CanonOptKind.Async => try w.writeByte(0x06),
            CanonOptKind.Callback => {
                try w.writeByte(0x07);
                try w.writeU32(try opt.index.unwrapNum());
            },
            CanonOptKind.CoreType => {
                try w.writeByte(0x08);
                try w.writeU32(try opt.index.unwrapNum());
            },
            CanonOptKind.Gc => try w.writeByte(0x09),
        }
    }
}

fn writeCanonicalFunc(w: *BinaryWriter, cf: *const CanonicalFunc): void! {
    switch (cf.kind) {
        CanonicalFuncKind.Lift => {
            try w.writeByte(0x00);
            try w.writeByte(0x00);
            try w.writeU32(try cf.func_idx.unwrapNum());
            try writeCanonOpts(w, cf.opts.items);
            try w.writeU32(if (ti := cf.ty_use.index) try ti.unwrapNum() else 0);
        },
        CanonicalFuncKind.Lower => {
            try w.writeByte(0x01);
            try w.writeByte(0x00);
            try w.writeU32(try cf.func_idx.unwrapNum());
            try writeCanonOpts(w, cf.opts.items);
        },
        CanonicalFuncKind.ResourceNew => {
            try w.writeByte(0x02);
            try w.writeU32(try cf.ty_idx.unwrapNum());
        },
        CanonicalFuncKind.ResourceDrop => {
            try w.writeByte(if (cf.is_async) 0x07 else 0x03);
            try w.writeU32(try cf.ty_idx.unwrapNum());
        },
        CanonicalFuncKind.ResourceRep => {
            try w.writeByte(0x04);
            try w.writeU32(try cf.ty_idx.unwrapNum());
        },
        CanonicalFuncKind.ContextGet => {
            try w.writeByte(0x0a);
            try w.writeByte(0x7f);
            try w.writeU32(cf.ctx_slot);
        },
        CanonicalFuncKind.ContextSet => {
            try w.writeByte(0x0b);
            try w.writeByte(0x7f);
            try w.writeU32(cf.ctx_slot);
        },
        CanonicalFuncKind.StreamNew => {
            try w.writeByte(0x0d);
            try w.writeU32(try cf.ty_idx.unwrapNum());
        },
        CanonicalFuncKind.FutureNew => {
            try w.writeByte(0x13);
            try w.writeU32(try cf.ty_idx.unwrapNum());
        },
        else => {
            try w.writeByte(0x00);
        },
    }
}

fn writeCoreInstance(w: *BinaryWriter, ci: *const CoreInstance): void! {
    if (ci.kind == CoreInstanceKind.Instantiate) {
        try w.writeByte(0x00);
        try w.writeU32(try ci.module_idx.unwrapNum());
        try w.writeUsize(ci.args.items.len);
        for (arg of ci.args.items) {
            try w.writeName(arg.name);
            try w.writeByte(0x12); // core instance sort
            try w.writeU32(try arg.instance_idx.unwrapNum());
        }
    } else {
        try w.writeByte(0x01);
        try w.writeUsize(ci.exports.items.len);
        for (exp of ci.exports.items) {
            try w.writeName(exp.name);
            try w.writeByte(exportKindByte(exp.kind));
            try w.writeU32(try exp.item.unwrapNum());
        }
    }
}

fn writeComponentInstance(w: *BinaryWriter, inst: *const ComponentInstance): void! {
    if (inst.kind == ComponentInstanceKind.Instantiate) {
        try w.writeByte(0x00);
        try w.writeU32(try inst.component_idx.unwrapNum());
        try w.writeUsize(inst.args.items.len);
        for (arg of inst.args.items) {
            try w.writeName(arg.name);
            try writeComponentSort(w, arg.sort);
            try w.writeU32(try arg.index.unwrapNum());
        }
    } else {
        try w.writeByte(0x01);
        try w.writeUsize(inst.args.items.len);
        for (exp of inst.args.items) {
            try w.writeByte(0x00);
            try w.writeName(exp.name);
            try writeComponentSort(w, exp.sort);
            try w.writeU32(try exp.index.unwrapNum());
        }
    }
}

fn writeAlias(w: *BinaryWriter, al: *const Alias): void! {
    try writeComponentSort(w, al.sort);
    switch (al.target_kind) {
        AliasTargetKind.Export => {
            try w.writeByte(0x00);
            try w.writeU32(try al.instance_idx.unwrapNum());
            try w.writeName(al.export_name);
        },
        AliasTargetKind.CoreExport => {
            try w.writeByte(0x01);
            try w.writeU32(try al.instance_idx.unwrapNum());
            try w.writeName(al.export_name);
        },
        AliasTargetKind.Outer => {
            try w.writeByte(0x02);
            try w.writeU32(al.outer_count);
            try w.writeU32(try al.outer_idx.unwrapNum());
        },
    }
}
