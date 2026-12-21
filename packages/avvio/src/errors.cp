// Error codes and structured diagnostics for avvio@10.0.0 (port of lib/errors.js)
const std = @import("std");

pub const AvvioError = error{
    ExposeAlreadyDefined,
    AttributeAlreadyDefined,
    CallbackNotFunction,
    PluginNotValid,
    RootPluginBooted,
    ParentPluginLoaded,
    ReadyTimeout,
    PluginExecTimeout,
    PluginFailed,
    CloseFailed,
    OutOfMemory,
};

pub enum ErrorCode {
    AVV_ERR_EXPOSE_ALREADY_DEFINED,
    AVV_ERR_ATTRIBUTE_ALREADY_DEFINED,
    AVV_ERR_CALLBACK_NOT_FN,
    AVV_ERR_PLUGIN_NOT_VALID,
    AVV_ERR_ROOT_PLG_BOOTED,
    AVV_ERR_PARENT_PLG_LOADED,
    AVV_ERR_READY_TIMEOUT,
    AVV_ERR_PLUGIN_EXEC_TIMEOUT,
    AVV_ERR_PLUGIN_FAILED,
}

pub fn errorCodeString(code: ErrorCode): []const u8 {
    switch (code) {
        .AVV_ERR_EXPOSE_ALREADY_DEFINED => return "AVV_ERR_EXPOSE_ALREADY_DEFINED",
        .AVV_ERR_ATTRIBUTE_ALREADY_DEFINED => return "AVV_ERR_ATTRIBUTE_ALREADY_DEFINED",
        .AVV_ERR_CALLBACK_NOT_FN => return "AVV_ERR_CALLBACK_NOT_FN",
        .AVV_ERR_PLUGIN_NOT_VALID => return "AVV_ERR_PLUGIN_NOT_VALID",
        .AVV_ERR_ROOT_PLG_BOOTED => return "AVV_ERR_ROOT_PLG_BOOTED",
        .AVV_ERR_PARENT_PLG_LOADED => return "AVV_ERR_PARENT_PLG_LOADED",
        .AVV_ERR_READY_TIMEOUT => return "AVV_ERR_READY_TIMEOUT",
        .AVV_ERR_PLUGIN_EXEC_TIMEOUT => return "AVV_ERR_PLUGIN_EXEC_TIMEOUT",
        .AVV_ERR_PLUGIN_FAILED => return "AVV_ERR_PLUGIN_FAILED",
    }
}

pub struct ErrorDetail {
    code: ErrorCode,
    detail: []u8,
    plugin_name: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.detail); }
        if (pn := _.plugin_name) unsafe { alloc.free(pn); }
    }

    pub fn codeName(): []const u8 {
        return errorCodeString(_.code);
    }
}

pub fn makeExposeAlreadyDefined(alloc: std.mem.Allocator, key: []const u8, hook: []const u8): !ErrorDetail {
    const msg = try std.fmt.allocPrint(alloc, "'{s}' is already defined, specify an expose option for '{s}'", .{ key, hook });
    return ErrorDetail{ code: .AVV_ERR_EXPOSE_ALREADY_DEFINED, detail: msg };
}

pub fn makeAttributeAlreadyDefined(alloc: std.mem.Allocator, attr: []const u8): !ErrorDetail {
    const msg = try std.fmt.allocPrint(alloc, "'{s}' is already defined", .{ attr });
    return ErrorDetail{ code: .AVV_ERR_ATTRIBUTE_ALREADY_DEFINED, detail: msg };
}

pub fn makeCallbackNotFn(alloc: std.mem.Allocator, hook: []const u8, received: []const u8): !ErrorDetail {
    const msg = try std.fmt.allocPrint(alloc, "Callback for '{s}' hook is not a function. Received: '{s}'", .{ hook, received });
    return ErrorDetail{ code: .AVV_ERR_CALLBACK_NOT_FN, detail: msg };
}

pub fn makePluginNotValid(alloc: std.mem.Allocator, received: []const u8): !ErrorDetail {
    const msg = try std.fmt.allocPrint(alloc, "Plugin must be a function or a promise. Received: '{s}'", .{ received });
    return ErrorDetail{ code: .AVV_ERR_PLUGIN_NOT_VALID, detail: msg };
}

pub fn makeRootPluginBooted(alloc: std.mem.Allocator): !ErrorDetail {
    const msg = try unsafe { alloc.dupe(u8, "Root plugin has already booted") };
    return ErrorDetail{ code: .AVV_ERR_ROOT_PLG_BOOTED, detail: msg };
}

pub fn makeParentPluginLoaded(alloc: std.mem.Allocator, child_name: []const u8, parent_name: []const u8): !ErrorDetail {
    const msg = try std.fmt.allocPrint(
        alloc,
        "Impossible to load '{s}' plugin because the parent '{s}' was already loaded",
        .{ child_name, parent_name },
    );
    const pn = try unsafe { alloc.dupe(u8, child_name) };
    return ErrorDetail{ code: .AVV_ERR_PARENT_PLG_LOADED, detail: msg, plugin_name: pn };
}

pub fn makeReadyTimeout(alloc: std.mem.Allocator, plugin_name: []const u8): !ErrorDetail {
    const msg = try std.fmt.allocPrint(
        alloc,
        "Plugin did not start in time: '{s}'. You may have forgotten to call 'done' function or to resolve a Promise",
        .{ plugin_name },
    );
    const pn = try unsafe { alloc.dupe(u8, plugin_name) };
    return ErrorDetail{ code: .AVV_ERR_READY_TIMEOUT, detail: msg, plugin_name: pn };
}

pub fn makePluginExecTimeout(alloc: std.mem.Allocator, plugin_name: []const u8): !ErrorDetail {
    const msg = try std.fmt.allocPrint(
        alloc,
        "Plugin did not start in time: '{s}'. You may have forgotten to call 'done' function or to resolve a Promise",
        .{ plugin_name },
    );
    const pn = try unsafe { alloc.dupe(u8, plugin_name) };
    return ErrorDetail{ code: .AVV_ERR_PLUGIN_EXEC_TIMEOUT, detail: msg, plugin_name: pn };
}

pub fn makePluginFailed(alloc: std.mem.Allocator, plugin_name: []const u8, reason: []const u8): !ErrorDetail {
    const msg = try std.fmt.allocPrint(alloc, "Plugin '{s}' failed: {s}", .{ plugin_name, reason });
    const pn = try unsafe { alloc.dupe(u8, plugin_name) };
    return ErrorDetail{ code: .AVV_ERR_PLUGIN_FAILED, detail: msg, plugin_name: pn };
}
