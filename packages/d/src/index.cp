// Source: npm/d@1.0.2 (https://github.com/medikoo/d, ISC) | Upstream LOC: 210 -> CP LOC: 238 (113.3%)
const std = @import("std");
import { JsonValue } from "cap:json";

export {
    CtxPtr,
    ContextResolver,
    BoundMethodFn,
    AutoBindOptions,
    BoundCall,
    AutoBindDescriptor,
    autoBind,
} from "./auto_bind";
export {
    LazyFactoryFn,
    LazySetResult,
    LazyOptions,
    LazyDescriptor,
    lazy,
} from "./lazy";

pub const GetterFn = *const fn () JsonValue;
pub const SetterFn = *const fn (JsonValue) void;

pub struct DescriptorFlags {
    pub configurable: bool,
    pub enumerable: bool,
    pub writable: bool,
}

pub struct DataDescriptor {
    pub value: JsonValue,
    pub configurable: bool,
    pub enumerable: bool,
    pub writable: bool,
}

pub struct AccessorDescriptor {
    pub get: GetterFn?,
    pub set: SetterFn?,
    pub configurable: bool,
    pub enumerable: bool,
}

fn containsChar(s: []const u8, ch: u8): bool {
    return std.mem.indexOfScalar(u8, s, ch) != null;
}

/// Parses `d` flag string ("c", "e", "w") for data descriptors.
/// Default when `flags` is null: configurable=true, enumerable=false, writable=true ("cw").
pub fn parseDataFlags(flags: ([]const u8)?): DescriptorFlags {
    if (f := flags) {
        return DescriptorFlags {
            configurable: containsChar(f, 'c'),
            enumerable: containsChar(f, 'e'),
            writable: containsChar(f, 'w'),
        };
    }
    return DescriptorFlags { configurable: true, enumerable: false, writable: true };
}

/// Parses `d.gs` flag string ("c", "e") for accessor descriptors.
/// Default when `flags` is null: configurable=true, enumerable=false ("c").
pub fn parseAccessorFlags(flags: ([]const u8)?): DescriptorFlags {
    if (f := flags) {
        return DescriptorFlags {
            configurable: containsChar(f, 'c'),
            enumerable: containsChar(f, 'e'),
            writable: false,
        };
    }
    return DescriptorFlags { configurable: true, enumerable: false, writable: false };
}

/// Creates a data property descriptor with optional `c`/`e`/`w` flag string.
pub fn d(flags: ([]const u8)?, value: JsonValue): DataDescriptor {
    const parsed = parseDataFlags(flags);
    return DataDescriptor {
        value: value,
        configurable: parsed.configurable,
        enumerable: parsed.enumerable,
        writable: parsed.writable,
    };
}

/// Shorthand `d(value)` using default flags (`configurable: true, enumerable: false, writable: true`).
pub fn dDefault(value: JsonValue): DataDescriptor {
    return d(null, value);
}

/// Creates an accessor property descriptor (`d.gs`) with optional `c`/`e` flag string.
pub fn gs(flags: ([]const u8)?, getter: GetterFn?, setter: SetterFn?): AccessorDescriptor {
    const parsed = parseAccessorFlags(flags);
    return AccessorDescriptor {
        get: getter,
        set: setter,
        configurable: parsed.configurable,
        enumerable: parsed.enumerable,
    };
}

/// Shorthand `d.gs(get, set)` using default flags (`configurable: true, enumerable: false`).
pub fn gsDefault(getter: GetterFn?, setter: SetterFn?): AccessorDescriptor {
    return gs(null, getter, setter);
}
