// error-chain/src/registry.cp — Declarative error_chain! schema registry (links, foreign_links, errors)
const std = @import("std");
import { ErrorKind } from "./kind.cp";
import { ChainError, ChainRuntimeError } from "./chain.cp";

/// Specification of a `foreign_links` entry (e.g. `Io(::std::io::Error)`).
pub struct ForeignLinkSpec {
    variant_name: []u8,
    source_type: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.variant_name);
        alloc.free(_.source_type);
    }
}

/// Specification of a `links` entry bridging another `error_chain!` crate.
pub struct ChainLinkSpec {
    variant_name: []u8,
    target_error_type: []u8,
    target_kind_type: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.variant_name);
        alloc.free(_.target_error_type);
        alloc.free(_.target_kind_type);
    }
}

/// Specification of a custom `errors { Name { description("...") display("...") } }` variant.
pub struct CustomErrorSpec {
    variant_name: []u8,
    description_template: []u8,
    display_template: []u8,
    code: u32,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.variant_name);
        alloc.free(_.description_template);
        alloc.free(_.display_template);
    }
}

/// Runtime registry modeling an `error_chain! { types { ... } links { ... } foreign_links { ... } errors { ... } }` definition.
pub struct ErrorChainDef {
    error_type_name: []u8,
    kind_type_name: []u8,
    result_ext_name: []u8,
    foreign_links: std.ArrayListUnmanaged(ForeignLinkSpec),
    chain_links: std.ArrayListUnmanaged(ChainLinkSpec),
    custom_errors: std.ArrayListUnmanaged(CustomErrorSpec),
    next_code: u32,

    pub static fn init(alloc: std.mem.Allocator): !ErrorChainDef {
        return ErrorChainDef.withTypes(alloc, "Error", "ErrorKind", "ResultExt");
    }

    pub static fn withTypes(
        alloc: std.mem.Allocator,
        error_type_name: []const u8,
        kind_type_name: []const u8,
        result_ext_name: []const u8,
    ): !ErrorChainDef {
        const et = try alloc.dupe(u8, error_type_name);
        errdefer alloc.free(et);
        const kt = try alloc.dupe(u8, kind_type_name);
        errdefer alloc.free(kt);
        const rt = try alloc.dupe(u8, result_ext_name);
        return ErrorChainDef {
            error_type_name: et,
            kind_type_name: kt,
            result_ext_name: rt,
            foreign_links: std.ArrayListUnmanaged(ForeignLinkSpec).empty,
            chain_links: std.ArrayListUnmanaged(ChainLinkSpec).empty,
            custom_errors: std.ArrayListUnmanaged(CustomErrorSpec).empty,
            next_code: 1,
        };
    }

    pub fn addForeignLink(
        *_,
        alloc: std.mem.Allocator,
        variant_name: []const u8,
        source_type: []const u8,
    ): !void {
        for (fl of _.foreign_links.items) {
            if (std.mem.eql(u8, fl.variant_name, variant_name)) {
                return ChainRuntimeError.DuplicateVariant;
            }
        }
        const vn = try alloc.dupe(u8, variant_name);
        errdefer alloc.free(vn);
        const st = try alloc.dupe(u8, source_type);
        try _.foreign_links.append(alloc, ForeignLinkSpec {
            variant_name: vn,
            source_type: st,
        });
    }

    pub fn addChainLink(
        *_,
        alloc: std.mem.Allocator,
        variant_name: []const u8,
        target_error_type: []const u8,
        target_kind_type: []const u8,
    ): !void {
        for (cl of _.chain_links.items) {
            if (std.mem.eql(u8, cl.variant_name, variant_name)) {
                return ChainRuntimeError.DuplicateVariant;
            }
        }
        const vn = try alloc.dupe(u8, variant_name);
        errdefer alloc.free(vn);
        const te = try alloc.dupe(u8, target_error_type);
        errdefer alloc.free(te);
        const tk = try alloc.dupe(u8, target_kind_type);
        try _.chain_links.append(alloc, ChainLinkSpec {
            variant_name: vn,
            target_error_type: te,
            target_kind_type: tk,
        });
    }

    pub fn addCustomError(
        *_,
        alloc: std.mem.Allocator,
        variant_name: []const u8,
        description_template: []const u8,
        display_template: []const u8,
    ): !u32 {
        for (ce of _.custom_errors.items) {
            if (std.mem.eql(u8, ce.variant_name, variant_name)) {
                return ChainRuntimeError.DuplicateVariant;
            }
        }
        const code = _.next_code;
        _.next_code += 1;
        const vn = try alloc.dupe(u8, variant_name);
        errdefer alloc.free(vn);
        const dt = try alloc.dupe(u8, description_template);
        errdefer alloc.free(dt);
        const disp = try alloc.dupe(u8, display_template);
        try _.custom_errors.append(alloc, CustomErrorSpec {
            variant_name: vn,
            description_template: dt,
            display_template: disp,
            code: code,
        });
        return code;
    }

    /// Instantiate a registered custom error variant with optional formatted argument substitution.
    pub fn makeCustom(
        alloc: std.mem.Allocator,
        variant_name: []const u8,
        arg: ([]const u8)?,
    ): !ChainError {
        for (spec of _.custom_errors.items) {
            if (std.mem.eql(u8, spec.variant_name, variant_name)) {
                const disp = try renderTemplate(alloc, spec.display_template, arg);
                defer alloc.free(disp);
                return ChainError.fromCustom(alloc, spec.variant_name, spec.description_template, disp, spec.code);
            }
        }
        return ChainRuntimeError.UnknownVariant;
    }

    /// Instantiate a registered foreign link error.
    pub fn makeForeign(
        alloc: std.mem.Allocator,
        variant_name: []const u8,
        message: []const u8,
        errno_code: i32?,
    ): !ChainError {
        for (spec of _.foreign_links.items) {
            if (std.mem.eql(u8, spec.variant_name, variant_name)) {
                return ChainError.fromForeign(alloc, spec.variant_name, spec.source_type, message, errno_code);
            }
        }
        return ChainRuntimeError.UnknownVariant;
    }

    /// Wrap an existing sub-chain `ChainError` using a registered `links` entry.
    pub fn wrapLinked(
        alloc: std.mem.Allocator,
        variant_name: []const u8,
        inner: ChainError,
    ): !ChainError {
        for (spec of _.chain_links.items) {
            if (std.mem.eql(u8, spec.variant_name, variant_name)) {
                const desc = inner.displayText();
                const kind = try ErrorKind.linked(alloc, spec.variant_name, desc);
                return ChainError.withChain(alloc, inner, kind);
            }
        }
        return ChainRuntimeError.UnknownVariant;
    }

    pub fn variantCount(): usize {
        return 1 + _.foreign_links.items.len + _.chain_links.items.len + _.custom_errors.items.len;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.error_type_name);
        alloc.free(_.kind_type_name);
        alloc.free(_.result_ext_name);
        let i: usize = 0;
        while (i < _.foreign_links.items.len) {
            _.foreign_links.items[i].deinit(alloc);
            i += 1;
        }
        _.foreign_links.deinit(alloc);
        i = 0;
        while (i < _.chain_links.items.len) {
            _.chain_links.items[i].deinit(alloc);
            i += 1;
        }
        _.chain_links.deinit(alloc);
        i = 0;
        while (i < _.custom_errors.items.len) {
            _.custom_errors.items[i].deinit(alloc);
            i += 1;
        }
        _.custom_errors.deinit(alloc);
    }
}

fn renderTemplate(alloc: std.mem.Allocator, tmpl: []const u8, arg: ([]const u8)?): ![]u8 {
    if (a := arg) {
        if (idx := std.mem.indexOf(u8, tmpl, "{}")) {
            let out = std.ArrayListUnmanaged(u8).empty;
            errdefer out.deinit(alloc);
            try out.appendSlice(alloc, tmpl[0..idx]);
            try out.appendSlice(alloc, a);
            try out.appendSlice(alloc, tmpl[idx + 2..]);
            return out.toOwnedSlice(alloc);
        }
    }
    return alloc.dupe(u8, tmpl);
}
