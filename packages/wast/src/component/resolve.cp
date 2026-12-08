// WebAssembly Component Model name resolution across all core & component index spaces.
// Ported from crates.io/wast@264.0.0 src/component/resolve.rs.

import { Index } from "../token.cp";
import { Namespace } from "../names.cp";
import { ExportKind } from "../core/import_export.cp";
import {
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
import { CanonicalFunc, CanonicalFuncKind, CanonOptKind } from "./func.cp";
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
import { expandComponent } from "./expand.cp";

const std = @import("std");

/// All index spaces tracked during Component Model name resolution.
pub struct ComponentNamespaces {
    pub core_modules: Namespace,
    pub core_instances: Namespace,
    pub core_types: Namespace,
    pub core_funcs: Namespace,
    pub core_tables: Namespace,
    pub core_memories: Namespace,
    pub core_globals: Namespace,
    pub core_tags: Namespace,

    pub comp_types: Namespace,
    pub comp_funcs: Namespace,
    pub comp_values: Namespace,
    pub comp_instances: Namespace,
    pub comp_components: Namespace,

    pub static fn init(): ComponentNamespaces {
        return ComponentNamespaces {
            core_modules: Namespace.init("core module"),
            core_instances: Namespace.init("core instance"),
            core_types: Namespace.init("core type"),
            core_funcs: Namespace.init("core func"),
            core_tables: Namespace.init("core table"),
            core_memories: Namespace.init("core memory"),
            core_globals: Namespace.init("core global"),
            core_tags: Namespace.init("core tag"),
            comp_types: Namespace.init("type"),
            comp_funcs: Namespace.init("func"),
            comp_values: Namespace.init("value"),
            comp_instances: Namespace.init("instance"),
            comp_components: Namespace.init("component"),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.core_modules.deinit(alloc);
        _.core_instances.deinit(alloc);
        _.core_types.deinit(alloc);
        _.core_funcs.deinit(alloc);
        _.core_tables.deinit(alloc);
        _.core_memories.deinit(alloc);
        _.core_globals.deinit(alloc);
        _.core_tags.deinit(alloc);
        _.comp_types.deinit(alloc);
        _.comp_funcs.deinit(alloc);
        _.comp_values.deinit(alloc);
        _.comp_instances.deinit(alloc);
        _.comp_components.deinit(alloc);
    }

    pub fn resolveSort(*_, sort: ComponentSort, idx: *Index): u32! {
        return switch (sort) {
            ComponentSort.CoreFunc => _.core_funcs.resolve(idx),
            ComponentSort.CoreTable => _.core_tables.resolve(idx),
            ComponentSort.CoreMemory => _.core_memories.resolve(idx),
            ComponentSort.CoreGlobal => _.core_globals.resolve(idx),
            ComponentSort.CoreType => _.core_types.resolve(idx),
            ComponentSort.CoreModule => _.core_modules.resolve(idx),
            ComponentSort.CoreInstance => _.core_instances.resolve(idx),
            ComponentSort.Func => _.comp_funcs.resolve(idx),
            ComponentSort.Value => _.comp_values.resolve(idx),
            ComponentSort.Type => _.comp_types.resolve(idx),
            ComponentSort.Component => _.comp_components.resolve(idx),
            ComponentSort.Instance => _.comp_instances.resolve(idx),
        };
    }

    pub fn registerSort(*_, alloc: std.mem.Allocator, sort: ComponentSort, id: anytype): u32! {
        return switch (sort) {
            ComponentSort.CoreFunc => _.core_funcs.register(alloc, id),
            ComponentSort.CoreTable => _.core_tables.register(alloc, id),
            ComponentSort.CoreMemory => _.core_memories.register(alloc, id),
            ComponentSort.CoreGlobal => _.core_globals.register(alloc, id),
            ComponentSort.CoreType => _.core_types.register(alloc, id),
            ComponentSort.CoreModule => _.core_modules.register(alloc, id),
            ComponentSort.CoreInstance => _.core_instances.register(alloc, id),
            ComponentSort.Func => _.comp_funcs.register(alloc, id),
            ComponentSort.Value => _.comp_values.register(alloc, id),
            ComponentSort.Type => _.comp_types.register(alloc, id),
            ComponentSort.Component => _.comp_components.register(alloc, id),
            ComponentSort.Instance => _.comp_instances.register(alloc, id),
        };
    }
}

/// Expands and resolves all symbolic `$id`s inside a Component Model `Component` in definition order.
pub fn resolveComponent(alloc: std.mem.Allocator, comp: *Component): ComponentNamespaces! {
    let ns = ComponentNamespaces.init();
    errdefer ns.deinit(alloc);

    if (comp.kind == ComponentKind.Binary) return ns;

    try expandComponent(alloc, comp);

    let i: usize = 0;
    while (i < comp.fields.items.len) {
        let f = &comp.fields.items[i];
        switch (f.kind) {
            ComponentFieldKind.CoreModule => {
                * = try ns.core_modules.register(alloc, f.core_module.?.id);
            },
            ComponentFieldKind.CoreType => {
                * = try ns.core_types.register(alloc, f.core_type.?.id);
            },
            ComponentFieldKind.CoreInstance => {
                let ci = &f.core_instance.?;
                if (ci.kind == CoreInstanceKind.Instantiate) {
                    * = try ns.core_modules.resolve(&ci.module_idx);
                    let k: usize = 0;
                    while (k < ci.args.items.len) {
                        * = try ns.core_instances.resolve(&ci.args.items[k].instance_idx);
                        k += 1;
                    }
                } else {
                    let k: usize = 0;
                    while (k < ci.exports.items.len) {
                        switch (ci.exports.items[k].kind) {
                            ExportKind.Func => { * = try ns.core_funcs.resolve(&ci.exports.items[k].item); },
                            ExportKind.Table => { * = try ns.core_tables.resolve(&ci.exports.items[k].item); },
                            ExportKind.Memory => { * = try ns.core_memories.resolve(&ci.exports.items[k].item); },
                            ExportKind.Global => { * = try ns.core_globals.resolve(&ci.exports.items[k].item); },
                            ExportKind.Tag => { * = try ns.core_tags.resolve(&ci.exports.items[k].item); },
                        }
                        k += 1;
                    }
                }
                * = try ns.core_instances.register(alloc, ci.id);
            },
            ComponentFieldKind.Type => {
                let td = &f.comp_type.?;
                try resolveComponentTypeDef(td, &ns);
                * = try ns.comp_types.register(alloc, td.id);
            },
            ComponentFieldKind.Canon => {
                let cf = &f.canon.?;
                try resolveCanonicalFunc(alloc, cf, &ns);
            },
            ComponentFieldKind.Alias => {
                let al = &f.alias.?;
                switch (al.target_kind) {
                    AliasTargetKind.Export => { * = try ns.comp_instances.resolve(&al.instance_idx); },
                    AliasTargetKind.CoreExport => { * = try ns.core_instances.resolve(&al.instance_idx); },
                    AliasTargetKind.Outer => {},
                };
                * = try ns.registerSort(alloc, al.sort, al.id);
            },
            ComponentFieldKind.Instance => {
                let inst = &f.instance.?;
                if (inst.kind == ComponentInstanceKind.Instantiate) {
                    * = try ns.comp_components.resolve(&inst.component_idx);
                }
                let k: usize = 0;
                while (k < inst.args.items.len) {
                    * = try ns.resolveSort(inst.args.items[k].sort, &inst.args.items[k].index);
                    k += 1;
                }
                * = try ns.comp_instances.register(alloc, inst.id);
            },
            ComponentFieldKind.Import => {
                let imp = &f.import_item.?;
                try resolveExternDesc(&imp.desc, &ns);
                switch (imp.desc.kind) {
                    ComponentExternDescKind.CoreModule => { * = try ns.core_modules.register(alloc, imp.desc.id); },
                    ComponentExternDescKind.Func => { * = try ns.comp_funcs.register(alloc, imp.desc.id); },
                    ComponentExternDescKind.Value => { * = try ns.comp_values.register(alloc, imp.desc.id); },
                    ComponentExternDescKind.Type => { * = try ns.comp_types.register(alloc, imp.desc.id); },
                    ComponentExternDescKind.Component => { * = try ns.comp_components.register(alloc, imp.desc.id); },
                    ComponentExternDescKind.Instance => { * = try ns.comp_instances.register(alloc, imp.desc.id); },
                }
            },
            ComponentFieldKind.Export => {
                let exp = &f.export_item.?;
                * = try ns.resolveSort(exp.sort, &exp.index);
                if (exp.ty != null) {
                    try resolveExternDesc(&exp.ty.?, &ns);
                }
                * = try ns.registerSort(alloc, exp.sort, exp.id);
            },
            ComponentFieldKind.Start => {
                let st = &f.start.?;
                * = try ns.comp_funcs.resolve(&st.func);
                let k: usize = 0;
                while (k < st.args.items.len) {
                    * = try ns.comp_values.resolve(&st.args.items[k]);
                    k += 1;
                }
            },
            else => {},
        }
        i += 1;
    }

    return ns;
}

fn resolveComponentValType(vt: *ComponentValType, ns: *ComponentNamespaces): void! {
    if (vt.kind == ComponentValTypeKind.Ref) {
        * = try ns.comp_types.resolve(&vt.index);
    }
}

fn resolveComponentTypeDef(td: *ComponentTypeDef, ns: *ComponentNamespaces): void! {
    switch (td.kind) {
        ComponentTypeDefKind.Defined => {
            let dt = &td.defined;
            switch (dt.kind) {
                ComponentDefinedTypeKind.Record => {
                    let k: usize = 0;
                    while (k < dt.fields.items.len) {
                        try resolveComponentValType(&dt.fields.items[k].ty, ns);
                        k += 1;
                    }
                },
                ComponentDefinedTypeKind.Variant => {
                    let k: usize = 0;
                    while (k < dt.cases.items.len) {
                        if (dt.cases.items[k].ty != null) {
                            try resolveComponentValType(&dt.cases.items[k].ty.?, ns);
                        }
                        k += 1;
                    }
                },
                ComponentDefinedTypeKind.List, ComponentDefinedTypeKind.FixedSizeList, ComponentDefinedTypeKind.Option, ComponentDefinedTypeKind.Future, ComponentDefinedTypeKind.Stream => {
                    if (dt.elem_ty != null) {
                        try resolveComponentValType(&dt.elem_ty.?, ns);
                    }
                },
                ComponentDefinedTypeKind.Result => {
                    if (dt.elem_ty != null) try resolveComponentValType(&dt.elem_ty.?, ns);
                    if (dt.err_ty != null) try resolveComponentValType(&dt.err_ty.?, ns);
                },
                ComponentDefinedTypeKind.Tuple => {
                    let k: usize = 0;
                    while (k < dt.tuple_types.items.len) {
                        try resolveComponentValType(&dt.tuple_types.items[k], ns);
                        k += 1;
                    }
                },
                ComponentDefinedTypeKind.Own, ComponentDefinedTypeKind.Borrow => {
                    * = try ns.comp_types.resolve(&dt.resource_idx);
                },
                else => {},
            }
        },
        ComponentTypeDefKind.Func => {
            let k: usize = 0;
            while (k < td.func.params.items.len) {
                try resolveComponentValType(&td.func.params.items[k].ty, ns);
                k += 1;
            }
            if (td.func.result != null) {
                try resolveComponentValType(&td.func.result.?, ns);
            }
        },
        ComponentTypeDefKind.Resource => {
            if (td.resource.dtor != null) {
                * = try ns.core_funcs.resolve(&td.resource.dtor.?);
            }
        },
        else => {},
    }
}

fn resolveExternDesc(desc: *ComponentExternDesc, ns: *ComponentNamespaces): void! {
    switch (desc.kind) {
        ComponentExternDescKind.CoreModule => {
            if (desc.type_idx != null) * = try ns.core_types.resolve(&desc.type_idx.?);
        },
        ComponentExternDescKind.Func => {
            if (desc.func_ty.index != null) * = try ns.comp_types.resolve(&desc.func_ty.index.?);
        },
        ComponentExternDescKind.Value => {
            if (desc.val_ty != null) try resolveComponentValType(&desc.val_ty.?, ns);
        },
        ComponentExternDescKind.Type => {
            if (desc.type_bounds != null) {
                if (desc.type_bounds.?.kind == TypeBoundsKind.Eq) {
                    * = try ns.comp_types.resolve(&desc.type_bounds.?.index);
                }
            }
        },
        ComponentExternDescKind.Component, ComponentExternDescKind.Instance => {
            if (desc.type_idx != null) * = try ns.comp_types.resolve(&desc.type_idx.?);
        },
    }
}

fn resolveCanonicalFunc(alloc: std.mem.Allocator, cf: *CanonicalFunc, ns: *ComponentNamespaces): void! {
    let k: usize = 0;
    while (k < cf.opts.items.len) {
        switch (cf.opts.items[k].kind) {
            CanonOptKind.Memory => { * = try ns.core_memories.resolve(&cf.opts.items[k].index); },
            CanonOptKind.Realloc, CanonOptKind.PostReturn, CanonOptKind.Callback => { * = try ns.core_funcs.resolve(&cf.opts.items[k].index); },
            CanonOptKind.CoreType => { * = try ns.core_types.resolve(&cf.opts.items[k].index); },
            else => {},
        }
        k += 1;
    }

    switch (cf.kind) {
        CanonicalFuncKind.Lift => {
            * = try ns.core_funcs.resolve(&cf.func_idx);
            if (cf.ty_use.index != null) {
                * = try ns.comp_types.resolve(&cf.ty_use.index.?);
            }
            * = try ns.comp_funcs.register(alloc, cf.id);
        },
        CanonicalFuncKind.Lower => {
            * = try ns.comp_funcs.resolve(&cf.func_idx);
            * = try ns.core_funcs.register(alloc, cf.id);
        },
        CanonicalFuncKind.ResourceNew, CanonicalFuncKind.ResourceDrop, CanonicalFuncKind.ResourceRep, CanonicalFuncKind.StreamNew, CanonicalFuncKind.FutureNew => {
            * = try ns.comp_types.resolve(&cf.ty_idx);
            * = try ns.core_funcs.register(alloc, cf.id);
        },
        else => {
            * = try ns.core_funcs.register(alloc, cf.id);
        },
    }
}
