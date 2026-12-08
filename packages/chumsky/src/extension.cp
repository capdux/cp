// packages/chumsky/src/extension.cp — Custom parser extension API v1 (chumsky::extension::v1)
// Faithful port of chumsky@0.14.2 src/extension.rs.

const std = @import("std");
import { ParseValue, ParseMode } from "./extra.cp";
import { InputRef } from "./input.cp";
import { ParserEngine, ParserNode, Parser, OptParseValue, CustomCallback } from "./parser_core.cp";

/// Extension parser callback signature for `chumsky::extension::v1::ExtParser`.
pub type ExtParseFn = fn (*InputRef, ParseMode) OptParseValue ! anyerror;

/// Metadata describing a registered parser extension.
pub struct ExtDescriptor {
    name: string,
    version: u32 = 1,
    callback: CustomCallback,

    static fn init(name: string, cb: CustomCallback): ExtDescriptor {
        return ExtDescriptor{
            name: name,
            version: 1,
            callback: cb,
        };
    }

    fn getName(): string {
        return _.name;
    }

    fn getVersion(): u32 {
        return _.version;
    }
}

/// Wrapper converting a custom `ExtDescriptor` into a first-class `Parser` (`chumsky::extension::v1::Ext`).
pub struct Ext {
    parser: Parser,
    descriptor: ExtDescriptor,

    static fn init(engine: *ParserEngine, desc: ExtDescriptor): Ext! {
        const id = try engine.addNode(ParserNode{
            kind: .Custom,
            name: desc.name,
            custom_cb: desc.callback,
        });
        return Ext{
            parser: engine.parserOf(id),
            descriptor: desc,
        };
    }

    fn asParser(): Parser {
        return _.parser;
    }

    fn getName(): string {
        return _.descriptor.name;
    }
}

/// Registry allowing third-party crates to register and look up named parser extensions.
pub struct ExtensionRegistry {
    entries: std.ArrayListUnmanaged(ExtDescriptor) = .empty,

    static fn init(): ExtensionRegistry {
        return ExtensionRegistry{ entries: .empty };
    }

    fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    fn register(*_, alloc: std.mem.Allocator, desc: ExtDescriptor)! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].name, desc.name)) {
                _.entries.items[i] = desc;
                return;
            }
        }
        try _.entries.append(alloc, desc);
    }

    fn lookup(ext_name: string): ExtDescriptor? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].name, ext_name)) {
                return _.entries.items[i];
            }
        }
        return null;
    }

    fn instantiate(engine: *ParserEngine, ext_name: string): Parser?! {
        if (desc := _.lookup(ext_name)) {
            const e = try Ext.init(engine, desc);
            return e.asParser();
        }
        return null;
    }

    fn len(): usize {
        return _.entries.items.len;
    }
}

/// Convenience constructor for `Ext` (`chumsky::extension::v1::Ext`).
pub fn ext(engine: *ParserEngine, name: string, cb: CustomCallback): Parser! {
    const e = try Ext.init(engine, ExtDescriptor.init(name, cb));
    return e.asParser();
}
