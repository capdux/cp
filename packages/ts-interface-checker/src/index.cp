// Source: npm/ts-interface-checker@1.0.2 (https://github.com/gristlabs/ts-interface-checker, Apache-2.0) | Upstream LOC: 1179 -> CP LOC: 1391 (118.0%)
const std = @import("std");

export { arrayEqual, CacheEntry, CallCache } from "./cache.cp";
export {
    PathSegment,
    ErrorDetail,
    VError,
    NoopContext,
    DetailContext,
    DetailUnionResolver,
    CheckContext,
    collectErrorLines,
} from "./util.cp";
export {
    TypeError,
    LiteralValue,
    BasicKind,
    BasicType,
    TName,
    TLiteral,
    TArray,
    RestType,
    TTuple,
    TUnion,
    TIntersection,
    EnumMember,
    TEnumType,
    TEnumLiteral,
    TProp,
    TIface,
    TOptional,
    TParam,
    TParamList,
    TFunc,
    TType,
    NamedTypeEntry,
    TypeSuite,
    name,
    litStr,
    litInt,
    litFloat,
    litBool,
    litNull,
    array,
    rest,
    tuple,
    unionType,
    intersection,
    enumtype,
    enumlit,
    iface,
    opt,
    prop,
    optProp,
    param,
    func,
    lookupBasicType,
    evaluateType,
} from "./types.cp";

import { ErrorDetail, VError, NoopContext, DetailContext, CheckContext } from "./util.cp";
import { TType, TFunc, NamedTypeEntry, TypeSuite, evaluateType } from "./types.cp";

export const CheckerError = error {
    ValidationFailed,
    PropertyNotFound,
    NotAMethod,
    NotAFunction,
};

/// Result of a check() or strictCheck() call: either ok or a detailed VError.
export union(enum) CheckOutcome {
    ok: void,
    err: VError,

    pub fn isOk(): bool {
        return switch (_) {
            .ok => true,
            .err => false,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.*) {
            .ok => {},
            .err => |*e| e.deinit(allocator),
        }
    }
}

/// Validates runtime JSON values against a TypeScript interface/type descriptor.
export struct Checker {
    allocator: std.mem.Allocator,
    suite: *const TypeSuite,
    ttype: TType,
    _path: []const u8,

    pub static fn init(allocator: std.mem.Allocator, suite: *const TypeSuite, ttype: TType, path: []const u8): Checker {
        return Checker {
            allocator: allocator,
            suite: suite,
            ttype: ttype,
            _path: path,
        };
    }

    /// Sets the reported root path in error messages (default: "value").
    pub fn setReportedPath(*_, path: []const u8) {
        _._path = path;
    }

    /// Returns the reported root path.
    pub fn reportedPath(): []const u8 {
        return _._path;
    }

    /// Returns the underlying TType for this checker.
    pub fn getType(): TType {
        return _.ttype;
    }

    /// Fast boolean check (non-strict): allows extra object/tuple properties.
    pub fn testValue(value: std.json.Value): !bool {
        let noop = NoopContext.init();
        let ctx = CheckContext { .noop = &noop };
        return try evaluateType(_.allocator, _.suite, &_.ttype, value, false, &ctx, 0);
    }

    /// Fast strict boolean check: rejects extraneous object/tuple properties.
    pub fn strictTest(value: std.json.Value): !bool {
        let noop = NoopContext.init();
        let ctx = CheckContext { .noop = &noop };
        return try evaluateType(_.allocator, _.suite, &_.ttype, value, true, &ctx, 0);
    }

    /// Validates `value` non-strictly, returning a CheckOutcome with a formatted VError on failure.
    pub fn checkOutcome(allocator: std.mem.Allocator, value: std.json.Value): !CheckOutcome {
        return try _.doCheck(allocator, value, false);
    }

    /// Validates `value` strictly, returning a CheckOutcome with a formatted VError on failure.
    pub fn strictCheckOutcome(allocator: std.mem.Allocator, value: std.json.Value): !CheckOutcome {
        return try _.doCheck(allocator, value, true);
    }

    /// Validates `value` non-strictly, returning CheckerError.ValidationFailed on mismatch.
    pub fn check(value: std.json.Value): !void {
        if (!(try _.testValue(value))) {
            return CheckerError.ValidationFailed;
        }
    }

    /// Validates `value` strictly, returning CheckerError.ValidationFailed on mismatch.
    pub fn strictCheck(value: std.json.Value): !void {
        if (!(try _.strictTest(value))) {
            return CheckerError.ValidationFailed;
        }
    }

    /// Validates `value` non-strictly, returning structured ErrorDetail list (or null if valid).
    pub fn validate(allocator: std.mem.Allocator, value: std.json.Value): !std.ArrayList(ErrorDetail)? {
        return try _.doValidate(allocator, value, false);
    }

    /// Validates `value` strictly, returning structured ErrorDetail list (or null if valid).
    pub fn strictValidate(allocator: std.mem.Allocator, value: std.json.Value): !std.ArrayList(ErrorDetail)? {
        return try _.doValidate(allocator, value, true);
    }

    /// If this checker is for an interface, returns a Checker for the given property.
    pub fn getProp(prop_name: []const u8): !Checker {
        switch (_.ttype) {
            .t_iface => |fi| {
                for (p of fi.props) {
                    if (std.mem.eql(u8, p.name, prop_name)) {
                        return Checker.init(_.allocator, _.suite, p.ttype.*, prop_name);
                    }
                }
                return CheckerError.PropertyNotFound;
            },
            else => return CheckerError.PropertyNotFound,
        }
    }

    /// If this checker is for an interface, returns a Checker for the method's argument list.
    pub fn methodArgs(method_name: []const u8): !Checker {
        const tf = try _.getMethod(method_name);
        return Checker.init(_.allocator, _.suite, TType { .t_param_list = tf.param_list }, "value");
    }

    /// If this checker is for an interface, returns a Checker for the method's return type.
    pub fn methodResult(method_name: []const u8): !Checker {
        const tf = try _.getMethod(method_name);
        return Checker.init(_.allocator, _.suite, tf.result.*, "value");
    }

    /// If this checker is for a function, returns a Checker for its argument list.
    pub fn getArgs(): !Checker {
        switch (_.ttype) {
            .t_func => |tf| return Checker.init(_.allocator, _.suite, TType { .t_param_list = tf.param_list }, "value"),
            else => return CheckerError.NotAFunction,
        }
    }

    /// If this checker is for a function, returns a Checker for its return type.
    pub fn getResult(): !Checker {
        switch (_.ttype) {
            .t_func => |tf| return Checker.init(_.allocator, _.suite, tf.result.*, "value"),
            else => return CheckerError.NotAFunction,
        }
    }

    fn getMethod(method_name: []const u8): !TFunc {
        switch (_.ttype) {
            .t_iface => |fi| {
                for (p of fi.props) {
                    if (std.mem.eql(u8, p.name, method_name)) {
                        switch (p.ttype.*) {
                            .t_func => |tf| return tf,
                            else => return CheckerError.NotAMethod,
                        }
                    }
                }
                return CheckerError.PropertyNotFound;
            },
            else => return CheckerError.PropertyNotFound,
        }
    }

    fn doCheck(allocator: std.mem.Allocator, value: std.json.Value, strict: bool): !CheckOutcome {
        let noop = NoopContext.init();
        let noop_ctx = CheckContext { .noop = &noop };
        if (try evaluateType(_.allocator, _.suite, &_.ttype, value, strict, &noop_ctx, 0)) {
            return CheckOutcome { .ok = {} };
        }
        let detail = DetailContext.init(allocator);
        defer detail.deinit();
        let detail_ctx = CheckContext { .detail = &detail };
        * = try evaluateType(allocator, _.suite, &_.ttype, value, strict, &detail_ctx, 0);
        const verr = try detail.getError(allocator, _._path);
        return CheckOutcome { .err = verr };
    }

    fn doValidate(allocator: std.mem.Allocator, value: std.json.Value, strict: bool): !std.ArrayList(ErrorDetail)? {
        let noop = NoopContext.init();
        let noop_ctx = CheckContext { .noop = &noop };
        if (try evaluateType(_.allocator, _.suite, &_.ttype, value, strict, &noop_ctx, 0)) {
            return null;
        }
        let detail = DetailContext.init(allocator);
        defer detail.deinit();
        let detail_ctx = CheckContext { .detail = &detail };
        * = try evaluateType(allocator, _.suite, &_.ttype, value, strict, &detail_ctx, 0);
        return try detail.getErrorDetails(allocator, _._path);
    }
}

/// Collection of named Checkers created via createCheckers().
export struct CheckerSuite {
    allocator: std.mem.Allocator,
    suite: *TypeSuite,
    checkers: std.StringHashMap(Checker),

    pub fn deinit(*_) {
        _.checkers.deinit();
        _.suite.deinit();
        unsafe { _.allocator.destroy(_.suite); }
    }

    pub fn get(type_name: []const u8): Checker? {
        return _.checkers.get(type_name);
    }

    pub fn getPtr(*_, type_name: []const u8): (*Checker)? {
        return _.checkers.getPtr(type_name);
    }
}

/// Combines one or more NamedTypeEntry slices into a CheckerSuite.
export fn createCheckers(allocator: std.mem.Allocator, entries: []const NamedTypeEntry): !CheckerSuite {
    let suite = try unsafe { allocator.create(TypeSuite) };
    errdefer { unsafe { allocator.destroy(suite); } }
    suite.* = TypeSuite.init(allocator);
    errdefer suite.deinit();

    for (e of entries) {
        try suite.put(e.name, e.ttype);
    }

    let checkers = std.StringHashMap(Checker).init(allocator);
    errdefer checkers.deinit();
    for (e of entries) {
        try checkers.put(e.name, Checker.init(allocator, suite, e.ttype, "value"));
    }

    return CheckerSuite {
        allocator: allocator,
        suite: suite,
        checkers: checkers,
    };
}
