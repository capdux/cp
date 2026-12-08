// WebAssembly Component Model structural & index-space validator.
// Verifies resolved Component ASTs for index bounds, duplicate import/export names,
// and Canonical ABI option invariants.

import { Span } from "../error.cp";
import { Index, IndexKind } from "../token.cp";
import { IssueSeverity, ValidationIssue } from "../core/validate.cp";
import { CanonicalFuncKind, CanonOptKind } from "./func.cp";
import { ComponentSort, CoreInstanceKind, ComponentInstanceKind, AliasTargetKind } from "./instance.cp";
import { ComponentExternDescKind } from "./import_export.cp";
import { Component, ComponentKind, ComponentFieldKind } from "./component.cp";

const std = @import("std");

/// Validation report for a Component Model `Component`.
pub struct ComponentValidationReport {
    pub issues: std.ArrayListUnmanaged(ValidationIssue),
    pub core_modules: u32,
    pub core_instances: u32,
    pub core_types: u32,
    pub core_funcs: u32,
    pub core_memories: u32,
    pub comp_types: u32,
    pub comp_funcs: u32,
    pub comp_instances: u32,
    pub comp_components: u32,
    pub comp_values: u32,

    pub static fn init(): ComponentValidationReport {
        return ComponentValidationReport {
            issues: std.ArrayListUnmanaged(ValidationIssue).empty,
            core_modules: 0,
            core_instances: 0,
            core_types: 0,
            core_funcs: 0,
            core_memories: 0,
            comp_types: 0,
            comp_funcs: 0,
            comp_instances: 0,
            comp_components: 0,
            comp_values: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.issues.deinit(alloc);
    }

    pub fn isOk(): bool {
        for (iss of _.issues.items) {
            if (iss.severity == IssueSeverity.Error) return false;
        }
        return true;
    }

    pub fn addError(*_, alloc: std.mem.Allocator, span: Span, msg: []const u8): void! {
        try _.issues.append(alloc, ValidationIssue {
            severity: IssueSeverity.Error,
            span: span,
            message: msg,
        });
    }
}

/// Validates a resolved Component Model `Component` in definition order.
pub fn validateComponent(alloc: std.mem.Allocator, comp: *const Component): ComponentValidationReport! {
    let rep = ComponentValidationReport.init();
    errdefer rep.deinit(alloc);

    if (comp.kind == ComponentKind.Binary) return rep;

    let seen_imports = std.ArrayListUnmanaged([]const u8).empty;
    defer seen_imports.deinit(alloc);

    let seen_exports = std.ArrayListUnmanaged([]const u8).empty;
    defer seen_exports.deinit(alloc);

    for (f of comp.fields.items) {
        switch (f.kind) {
            ComponentFieldKind.CoreModule => rep.core_modules += 1,
            ComponentFieldKind.CoreType => rep.core_types += 1,
            ComponentFieldKind.CoreInstance => {
                const ci = &f.core_instance.?;
                if (ci.kind == CoreInstanceKind.Instantiate) {
                    try checkBound(alloc, &rep, ci.module_idx, rep.core_modules, ci.span, "core module index out of bounds");
                    for (arg of ci.args.items) {
                        try checkBound(alloc, &rep, arg.instance_idx, rep.core_instances, ci.span, "core instance arg out of bounds");
                    }
                }
                rep.core_instances += 1;
            },
            ComponentFieldKind.Type => rep.comp_types += 1,
            ComponentFieldKind.Canon => {
                const cf = &f.canon.?;
                let enc_count: u32 = 0;
                let mem_count: u32 = 0;
                for (opt of cf.opts.items) {
                    switch (opt.kind) {
                        CanonOptKind.StringUtf8, CanonOptKind.StringUtf16, CanonOptKind.StringLatin1Utf16 => enc_count += 1,
                        CanonOptKind.Memory => {
                            mem_count += 1;
                            try checkBound(alloc, &rep, opt.index, rep.core_memories, cf.span, "canon memory index out of bounds");
                        },
                        CanonOptKind.Realloc, CanonOptKind.PostReturn, CanonOptKind.Callback => {
                            try checkBound(alloc, &rep, opt.index, rep.core_funcs, cf.span, "canon core func index out of bounds");
                        },
                        else => {},
                    }
                }
                if (enc_count > 1) {
                    try rep.addError(alloc, cf.span, "canonical option specifies multiple string encodings");
                }
                if (mem_count > 1) {
                    try rep.addError(alloc, cf.span, "canonical option specifies multiple memories");
                }
                if (cf.kind == CanonicalFuncKind.Lift) {
                    try checkBound(alloc, &rep, cf.func_idx, rep.core_funcs, cf.span, "canon lift core func index out of bounds");
                    rep.comp_funcs += 1;
                } else if (cf.kind == CanonicalFuncKind.Lower) {
                    try checkBound(alloc, &rep, cf.func_idx, rep.comp_funcs, cf.span, "canon lower func index out of bounds");
                    rep.core_funcs += 1;
                } else {
                    rep.core_funcs += 1;
                }
            },
            ComponentFieldKind.Alias => {
                const al = &f.alias.?;
                if (al.target_kind == AliasTargetKind.Export) {
                    try checkBound(alloc, &rep, al.instance_idx, rep.comp_instances, al.span, "alias instance index out of bounds");
                } else if (al.target_kind == AliasTargetKind.CoreExport) {
                    try checkBound(alloc, &rep, al.instance_idx, rep.core_instances, al.span, "alias core instance index out of bounds");
                }
                incrementSort(&rep, al.sort);
            },
            ComponentFieldKind.Instance => {
                const inst = &f.instance.?;
                if (inst.kind == ComponentInstanceKind.Instantiate) {
                    try checkBound(alloc, &rep, inst.component_idx, rep.comp_components, inst.span, "instantiate component index out of bounds");
                }
                rep.comp_instances += 1;
            },
            ComponentFieldKind.Import => {
                const imp = &f.import_item.?;
                for (prev of seen_imports.items) {
                    if (std.mem.eql(u8, prev, imp.name)) {
                        try rep.addError(alloc, imp.span, "duplicate component import name");
                        break;
                    }
                }
                try seen_imports.append(alloc, imp.name);
                switch (imp.desc.kind) {
                    ComponentExternDescKind.CoreModule => rep.core_modules += 1,
                    ComponentExternDescKind.Func => rep.comp_funcs += 1,
                    ComponentExternDescKind.Value => rep.comp_values += 1,
                    ComponentExternDescKind.Type => rep.comp_types += 1,
                    ComponentExternDescKind.Component => rep.comp_components += 1,
                    ComponentExternDescKind.Instance => rep.comp_instances += 1,
                }
            },
            ComponentFieldKind.Export => {
                const exp = &f.export_item.?;
                for (prev of seen_exports.items) {
                    if (std.mem.eql(u8, prev, exp.name)) {
                        try rep.addError(alloc, exp.span, "duplicate component export name");
                        break;
                    }
                }
                try seen_exports.append(alloc, exp.name);
                incrementSort(&rep, exp.sort);
            },
            else => {},
        }
    }

    return rep;
}

fn incrementSort(rep: *ComponentValidationReport, sort: ComponentSort) {
    switch (sort) {
        ComponentSort.CoreFunc => rep.core_funcs += 1,
        ComponentSort.CoreMemory => rep.core_memories += 1,
        ComponentSort.CoreType => rep.core_types += 1,
        ComponentSort.CoreModule => rep.core_modules += 1,
        ComponentSort.CoreInstance => rep.core_instances += 1,
        ComponentSort.Func => rep.comp_funcs += 1,
        ComponentSort.Value => rep.comp_values += 1,
        ComponentSort.Type => rep.comp_types += 1,
        ComponentSort.Component => rep.comp_components += 1,
        ComponentSort.Instance => rep.comp_instances += 1,
        else => {},
    }
}

fn checkBound(
    alloc: std.mem.Allocator,
    rep: *ComponentValidationReport,
    idx: Index,
    limit: u32,
    span: Span,
    msg: []const u8,
): void! {
    if (idx.kind != IndexKind.Num) {
        try rep.addError(alloc, span, "unresolved symbolic identifier in component");
        return;
    }
    if (idx.num >= limit) {
        try rep.addError(alloc, span, msg);
    }
}
