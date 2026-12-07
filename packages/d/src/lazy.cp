// lazy property descriptor helper for npm/d@1.0.2
const std = @import("std");
import { JsonValue } from "cap:json";

pub const LazyFactoryFn = *const fn () JsonValue;

pub enum LazySetResult {
    ok,
    already_defined,
    not_writable,
}

pub struct LazyOptions {
    pub cache_name: ([]const u8)? = null,
    pub flat: bool = false,
    pub desc: ([]const u8)? = null,
    pub configurable: bool = false,
    pub enumerable: bool = false,
    pub writable: bool = false,
}

pub struct LazyDescriptor {
    pub name: []const u8,
    pub cache_name: []const u8,
    pub flat: bool,
    pub configurable: bool,
    pub enumerable: bool,
    pub writable: bool,
    pub factory: *const fn () JsonValue,
    pub initialized: bool,
    pub cached_value: JsonValue,

    /// Resolves and caches the lazy property value on first access.
    pub fn get(*_): JsonValue {
        if (!_.initialized) {
            const f = _.factory;
            _.cached_value = f();
            _.initialized = true;
        }
        return _.cached_value;
    }

    /// Assigns a value to a lazy property; reports already_defined or not_writable when forbidden.
    pub fn set(*_, val: JsonValue): LazySetResult {
        if (_.initialized) {
            if (!_.writable) return .already_defined;
            _.cached_value = val;
            return .ok;
        }
        * = _.get();
        if (!_.writable) return .not_writable;
        _.cached_value = val;
        return .ok;
    }
}

pub fn lazy(name: []const u8, factory: *const fn () JsonValue, options: LazyOptions): LazyDescriptor {
    const cache_name = options.cache_name ?? name;
    let conf = options.configurable;
    let enum_flag = options.enumerable;
    let writ = options.writable;
    if (d_str := options.desc) {
        conf = std.mem.indexOfScalar(u8, d_str, 'c') != null;
        enum_flag = std.mem.indexOfScalar(u8, d_str, 'e') != null;
        writ = std.mem.indexOfScalar(u8, d_str, 'w') != null;
    }
    return LazyDescriptor {
        name: name,
        cache_name: cache_name,
        flat: options.flat,
        configurable: conf,
        enumerable: enum_flag,
        writable: writ,
        factory: factory,
        initialized: false,
        cached_value: JsonValue {},
    };
}
