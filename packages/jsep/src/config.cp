// Configuration, Hooks, and Plugins registry for jsep (npm/jsep@1.6.0)
const std = @import("std");
import { isAlpha, isDigit } from "cap:ascii";
import { LiteralValue, Expr, JsepError } from "./ast.cp";

pub const VERSION: []const u8 = "1.6.0";
pub const DESCRIPTION: []const u8 = "JavaScript Expression Parser (JSEP) v1.6.0";

pub struct HookEnv {
    pub node: (*Expr)?,
    pub expr: []const u8,
    pub index: *usize,
    pub arena: std.mem.Allocator,
}

pub type HookCallback = *const fn (*HookEnv) JsepError!void;

pub struct HookEntry {
    pub name: []const u8,
    pub callbacks: std.ArrayList(HookCallback),
}

pub struct Hooks {
    entries: std.ArrayList(HookEntry),

    pub static fn init(): Hooks {
        return Hooks{ entries: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.entries.items.len) {
            _.entries.items[i].callbacks.deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    pub fn add(*_, alloc: std.mem.Allocator, name: []const u8, callback: HookCallback, first: bool): !void {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                if (first) {
                    try _.entries.items[i].callbacks.insert(alloc, 0, callback);
                } else {
                    try _.entries.items[i].callbacks.append(alloc, callback);
                }
                return;
            }
        }
        let cbs: std.ArrayList(HookCallback) = .empty;
        errdefer cbs.deinit(alloc);
        try cbs.append(alloc, callback);
        try _.entries.append(alloc, HookEntry{ name: name, callbacks: cbs });
    }

    pub fn getCallbacks(name: []const u8): []const HookCallback {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.name, name)) {
                return entry.callbacks.items;
            }
        }
        return &.{};
    }

    pub fn run(name: []const u8, env: *HookEnv): JsepError!void {
        const cbs = _.getCallbacks(name);
        for (cb of cbs) {
            try cb(env);
        }
    }

    pub fn search(name: []const u8, env: *HookEnv): JsepError!(*Expr)? {
        const cbs = _.getCallbacks(name);
        for (cb of cbs) {
            try cb(env);
            if (env.node != null) {
                return env.node;
            }
        }
        return null;
    }
}

pub type PluginInitFn = *const fn (*JsepConfig, std.mem.Allocator) JsepError!void;

pub struct Plugin {
    pub name: []const u8,
    pub init_fn: PluginInitFn,
}

pub struct Plugins {
    registered: std.ArrayList([]const u8),

    pub static fn init(): Plugins {
        return Plugins{ registered: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.registered.deinit(alloc);
    }

    pub fn isRegistered(name: []const u8): bool {
        for (n of _.registered.items) {
            if (std.mem.eql(u8, n, name)) return true;
        }
        return false;
    }

    pub fn register(*_, alloc: std.mem.Allocator, cfg: *JsepConfig, plugin: Plugin): JsepError!void {
        if (plugin.name.len == 0) {
            return JsepError.InvalidPlugin;
        }
        if (_.isRegistered(plugin.name)) {
            return;
        }
        try plugin.init_fn(cfg, alloc);
        try _.registered.append(alloc, plugin.name);
    }
}

pub struct JsepConfig {
    pub unary_ops: std.StringHashMapUnmanaged(u8),
    pub binary_ops: std.StringHashMapUnmanaged(f64),
    pub right_associative: std.StringHashMapUnmanaged(u8),
    pub additional_identifier_chars: std.ArrayList(u8),
    pub literals: std.StringHashMapUnmanaged(LiteralValue),
    pub this_str: []const u8,
    pub max_unop_len: usize,
    pub max_binop_len: usize,
    pub enable_ternary: bool,
    pub hooks: Hooks,
    pub plugins: Plugins,

    pub static fn initDefault(alloc: std.mem.Allocator): !JsepConfig {
        let cfg = JsepConfig{
            unary_ops: .empty,
            binary_ops: .empty,
            right_associative: .empty,
            additional_identifier_chars: .empty,
            literals: .empty,
            this_str: "this",
            max_unop_len: 0,
            max_binop_len: 0,
            enable_ternary: true,
            hooks: Hooks.init(),
            plugins: Plugins.init(),
        };
        errdefer cfg.deinit(alloc);

        // Default unary operators
        try cfg.addUnaryOp(alloc, "-");
        try cfg.addUnaryOp(alloc, "!");
        try cfg.addUnaryOp(alloc, "~");
        try cfg.addUnaryOp(alloc, "+");

        // Default binary operators & precedences (matching MDN / JSEP 1.6.0)
        try cfg.addBinaryOp(alloc, "||", 1.0, false);
        try cfg.addBinaryOp(alloc, "??", 1.0, false);
        try cfg.addBinaryOp(alloc, "&&", 2.0, false);
        try cfg.addBinaryOp(alloc, "|", 3.0, false);
        try cfg.addBinaryOp(alloc, "^", 4.0, false);
        try cfg.addBinaryOp(alloc, "&", 5.0, false);
        try cfg.addBinaryOp(alloc, "==", 6.0, false);
        try cfg.addBinaryOp(alloc, "!=", 6.0, false);
        try cfg.addBinaryOp(alloc, "===", 6.0, false);
        try cfg.addBinaryOp(alloc, "!==", 6.0, false);
        try cfg.addBinaryOp(alloc, "<", 7.0, false);
        try cfg.addBinaryOp(alloc, ">", 7.0, false);
        try cfg.addBinaryOp(alloc, "<=", 7.0, false);
        try cfg.addBinaryOp(alloc, ">=", 7.0, false);
        try cfg.addBinaryOp(alloc, "<<", 8.0, false);
        try cfg.addBinaryOp(alloc, ">>", 8.0, false);
        try cfg.addBinaryOp(alloc, ">>>", 8.0, false);
        try cfg.addBinaryOp(alloc, "+", 9.0, false);
        try cfg.addBinaryOp(alloc, "-", 9.0, false);
        try cfg.addBinaryOp(alloc, "*", 10.0, false);
        try cfg.addBinaryOp(alloc, "/", 10.0, false);
        try cfg.addBinaryOp(alloc, "%", 10.0, false);
        try cfg.addBinaryOp(alloc, "**", 11.0, true);

        // Default additional identifier chars
        try cfg.addIdentifierChar(alloc, '$');
        try cfg.addIdentifierChar(alloc, '_');

        // Default literals
        try cfg.addLiteral(alloc, "true", LiteralValue{ boolean: true });
        try cfg.addLiteral(alloc, "false", LiteralValue{ boolean: false });
        try cfg.addLiteral(alloc, "null", LiteralValue{ null_val: {} });

        return cfg;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.unary_ops.deinit(alloc);
        _.binary_ops.deinit(alloc);
        _.right_associative.deinit(alloc);
        _.additional_identifier_chars.deinit(alloc);
        _.literals.deinit(alloc);
        _.hooks.deinit(alloc);
        _.plugins.deinit(alloc);
    }

    pub fn addUnaryOp(*_, alloc: std.mem.Allocator, op_name: []const u8): !void {
        if (op_name.len > _.max_unop_len) {
            _.max_unop_len = op_name.len;
        }
        try _.unary_ops.put(alloc, op_name, 1);
    }

    pub fn addBinaryOp(*_, alloc: std.mem.Allocator, op_name: []const u8, precedence: f64, is_right_associative: bool): !void {
        if (op_name.len > _.max_binop_len) {
            _.max_binop_len = op_name.len;
        }
        try _.binary_ops.put(alloc, op_name, precedence);
        if (is_right_associative) {
            try _.right_associative.put(alloc, op_name, 1);
        } else {
            * = _.right_associative.remove(op_name);
        }
    }

    pub fn addIdentifierChar(*_, alloc: std.mem.Allocator, ch: u8): !void {
        for (existing of _.additional_identifier_chars.items) {
            if (existing == ch) return;
        }
        try _.additional_identifier_chars.append(alloc, ch);
    }

    pub fn addLiteral(*_, alloc: std.mem.Allocator, name: []const u8, value: LiteralValue): !void {
        try _.literals.put(alloc, name, value);
    }

    pub fn removeUnaryOp(*_, op_name: []const u8) {
        * = _.unary_ops.remove(op_name);
        if (op_name.len == _.max_unop_len) {
            let max_len: usize = 0;
            let it = _.unary_ops.keyIterator();
            while (k := it.next()) {
                if (k.*.len > max_len) max_len = k.*.len;
            }
            _.max_unop_len = max_len;
        }
    }

    pub fn removeAllUnaryOps(*_) {
        _.unary_ops.clearRetainingCapacity();
        _.max_unop_len = 0;
    }

    pub fn removeIdentifierChar(*_, ch: u8) {
        let i: usize = 0;
        while (i < _.additional_identifier_chars.items.len) {
            if (_.additional_identifier_chars.items[i] == ch) {
                * = _.additional_identifier_chars.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn removeBinaryOp(*_, op_name: []const u8) {
        * = _.binary_ops.remove(op_name);
        * = _.right_associative.remove(op_name);
        if (op_name.len == _.max_binop_len) {
            let max_len: usize = 0;
            let it = _.binary_ops.keyIterator();
            while (k := it.next()) {
                if (k.*.len > max_len) max_len = k.*.len;
            }
            _.max_binop_len = max_len;
        }
    }

    pub fn removeAllBinaryOps(*_) {
        _.binary_ops.clearRetainingCapacity();
        _.right_associative.clearRetainingCapacity();
        _.max_binop_len = 0;
    }

    pub fn removeLiteral(*_, name: []const u8) {
        * = _.literals.remove(name);
    }

    pub fn removeAllLiterals(*_) {
        _.literals.clearRetainingCapacity();
    }

    pub fn binaryPrecedence(op_val: []const u8): f64 {
        return _.binary_ops.get(op_val) ?? 0.0;
    }

    pub fn isRightAssociative(op_val: []const u8): bool {
        return _.right_associative.contains(op_val);
    }

    pub fn hasAdditionalIdentChar(ch: u8): bool {
        for (c of _.additional_identifier_chars.items) {
            if (c == ch) return true;
        }
        return false;
    }

    pub static fn isDecimalDigit(ch: u8): bool {
        return isDigit(ch);
    }

    pub fn isIdentifierStart(ch: u8): bool {
        if (isAlpha(ch)) return true;
        if (ch >= 128) {
            const one: [1]u8 = [ ch ];
            return !_.binary_ops.contains(&one);
        }
        return _.hasAdditionalIdentChar(ch);
    }

    pub fn isIdentifierPart(ch: u8): bool {
        return _.isIdentifierStart(ch) || isDigit(ch);
    }
}
