const std = @import("std");

pub enum NodeErrCode {
    ERR_INVALID_MODULE_SPECIFIER,
    ERR_INVALID_PACKAGE_CONFIG,
    ERR_INVALID_PACKAGE_TARGET,
    ERR_PACKAGE_PATH_NOT_EXPORTED,
    ERR_PACKAGE_IMPORT_NOT_DEFINED,
    ERR_MODULE_NOT_FOUND,
    ERR_UNSUPPORTED_DIR_IMPORT,
    ERR_UNKNOWN_FILE_EXTENSION,
    ERR_UNSUPPORTED_ESM_URL_SCHEME,
    ERR_INVALID_FILE_URL_HOST,
    ERR_INVALID_FILE_URL_PATH,
    ERR_INVALID_ARG_TYPE,
    ERR_INVALID_ARG_VALUE,
    ERR_INVALID_RETURN_VALUE,
    ERR_NETWORK_IMPORT_DISALLOWED,
    ERR_UNSUPPORTED_RESOLVE_REQUEST,
}

pub fn errCodeName(code: NodeErrCode): []const u8 {
    return switch (code) {
        NodeErrCode.ERR_INVALID_MODULE_SPECIFIER => "ERR_INVALID_MODULE_SPECIFIER",
        NodeErrCode.ERR_INVALID_PACKAGE_CONFIG => "ERR_INVALID_PACKAGE_CONFIG",
        NodeErrCode.ERR_INVALID_PACKAGE_TARGET => "ERR_INVALID_PACKAGE_TARGET",
        NodeErrCode.ERR_PACKAGE_PATH_NOT_EXPORTED => "ERR_PACKAGE_PATH_NOT_EXPORTED",
        NodeErrCode.ERR_PACKAGE_IMPORT_NOT_DEFINED => "ERR_PACKAGE_IMPORT_NOT_DEFINED",
        NodeErrCode.ERR_MODULE_NOT_FOUND => "ERR_MODULE_NOT_FOUND",
        NodeErrCode.ERR_UNSUPPORTED_DIR_IMPORT => "ERR_UNSUPPORTED_DIR_IMPORT",
        NodeErrCode.ERR_UNKNOWN_FILE_EXTENSION => "ERR_UNKNOWN_FILE_EXTENSION",
        NodeErrCode.ERR_UNSUPPORTED_ESM_URL_SCHEME => "ERR_UNSUPPORTED_ESM_URL_SCHEME",
        NodeErrCode.ERR_INVALID_FILE_URL_HOST => "ERR_INVALID_FILE_URL_HOST",
        NodeErrCode.ERR_INVALID_FILE_URL_PATH => "ERR_INVALID_FILE_URL_PATH",
        NodeErrCode.ERR_INVALID_ARG_TYPE => "ERR_INVALID_ARG_TYPE",
        NodeErrCode.ERR_INVALID_ARG_VALUE => "ERR_INVALID_ARG_VALUE",
        NodeErrCode.ERR_INVALID_RETURN_VALUE => "ERR_INVALID_RETURN_VALUE",
        NodeErrCode.ERR_NETWORK_IMPORT_DISALLOWED => "ERR_NETWORK_IMPORT_DISALLOWED",
        NodeErrCode.ERR_UNSUPPORTED_RESOLVE_REQUEST => "ERR_UNSUPPORTED_RESOLVE_REQUEST",
    };
}

pub fn isNotFoundErrorCode(code: NodeErrCode): bool {
    return code == NodeErrCode.ERR_MODULE_NOT_FOUND ||
        code == NodeErrCode.ERR_UNSUPPORTED_DIR_IMPORT ||
        code == NodeErrCode.ERR_PACKAGE_PATH_NOT_EXPORTED ||
        code == NodeErrCode.ERR_PACKAGE_IMPORT_NOT_DEFINED;
}

pub fn isNotFoundErrorCodeStr(code: []const u8): bool {
    return std.mem.eql(u8, code, "ERR_MODULE_NOT_FOUND") ||
        std.mem.eql(u8, code, "ERR_UNSUPPORTED_DIR_IMPORT") ||
        std.mem.eql(u8, code, "MODULE_NOT_FOUND") ||
        std.mem.eql(u8, code, "ERR_PACKAGE_PATH_NOT_EXPORTED");
}

pub fn formatList(alloc: std.mem.Allocator, items: []const []const u8, conj: []const u8): ![]u8 {
    if (items.len == 0) return try alloc.alloc(u8, 0);
    if (items.len == 1) return try alloc.dupe(u8, items[0]);
    if (items.len == 2) {
        return try std.fmt.allocPrint(alloc, "{s} {s} {s}", .{ items[0], conj, items[1] });
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..items.len) {
        if (i == items.len - 1) {
            try out.appendSlice(alloc, ", ");
            try out.appendSlice(alloc, conj);
            try out.appendSlice(alloc, " ");
        } else if (i > 0) {
            try out.appendSlice(alloc, ", ");
        }
        try out.appendSlice(alloc, items[i]);
    }
    return try out.toOwnedSlice(alloc);
}

pub struct MllyDiagnostic {
    pub code: NodeErrCode,
    pub message: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.message);
    }
}

pub fn makeModuleNotFoundDiag(alloc: std.mem.Allocator, kind: []const u8, specifier: []const u8, base: ([]const u8)?): !MllyDiagnostic {
    const msg = if (base != null)
        try std.fmt.allocPrint(alloc, "Cannot find {s} '{s}' imported from {s}", .{ kind, specifier, base.? })
    else
        try std.fmt.allocPrint(alloc, "Cannot find {s} '{s}'", .{ kind, specifier });
    return MllyDiagnostic { code: NodeErrCode.ERR_MODULE_NOT_FOUND, message: msg };
}

pub fn makeInvalidSpecifierDiag(alloc: std.mem.Allocator, request: []const u8, reason: []const u8, base: ([]const u8)?): !MllyDiagnostic {
    const msg = if (base != null)
        try std.fmt.allocPrint(alloc, "Invalid module \"{s}\" {s} imported from {s}", .{ request, reason, base.? })
    else
        try std.fmt.allocPrint(alloc, "Invalid module \"{s}\" {s}", .{ request, reason });
    return MllyDiagnostic { code: NodeErrCode.ERR_INVALID_MODULE_SPECIFIER, message: msg };
}

pub fn makePackagePathNotExportedDiag(alloc: std.mem.Allocator, pkg_dir: []const u8, subpath: []const u8, base: ([]const u8)?): !MllyDiagnostic {
    const msg = if (base != null)
        try std.fmt.allocPrint(alloc, "Package subpath '{s}' is not defined by \"exports\" in {s}/package.json imported from {s}", .{ subpath, pkg_dir, base.? })
    else
        try std.fmt.allocPrint(alloc, "Package subpath '{s}' is not defined by \"exports\" in {s}/package.json", .{ subpath, pkg_dir });
    return MllyDiagnostic { code: NodeErrCode.ERR_PACKAGE_PATH_NOT_EXPORTED, message: msg };
}

pub fn makePackageImportNotDefinedDiag(alloc: std.mem.Allocator, specifier: []const u8, pkg_dir: ([]const u8)?, base: []const u8): !MllyDiagnostic {
    const msg = if (pkg_dir != null)
        try std.fmt.allocPrint(alloc, "Package import specifier \"{s}\" is not defined in package {s}/package.json imported from {s}", .{ specifier, pkg_dir.?, base })
    else
        try std.fmt.allocPrint(alloc, "Package import specifier \"{s}\" is not defined imported from {s}", .{ specifier, base });
    return MllyDiagnostic { code: NodeErrCode.ERR_PACKAGE_IMPORT_NOT_DEFINED, message: msg };
}

pub fn makeInvalidPackageConfigDiag(alloc: std.mem.Allocator, pjson_path: []const u8, base: ([]const u8)?, reason: ([]const u8)?): !MllyDiagnostic {
    const msg = if (base != null && reason != null)
        try std.fmt.allocPrint(alloc, "Invalid package config {s} while importing from {s}. {s}", .{ pjson_path, base.?, reason.? })
    else if (reason != null)
        try std.fmt.allocPrint(alloc, "Invalid package config {s}. {s}", .{ pjson_path, reason.? })
    else
        try std.fmt.allocPrint(alloc, "Invalid package config {s}", .{ pjson_path });
    return MllyDiagnostic { code: NodeErrCode.ERR_INVALID_PACKAGE_CONFIG, message: msg };
}

pub fn makeInvalidPackageTargetDiag(alloc: std.mem.Allocator, pkg_dir: []const u8, key: []const u8, target: []const u8, internal: bool, base: ([]const u8)?): !MllyDiagnostic {
    const field = if (internal) "imports" else "exports";
    const msg = if (base != null)
        try std.fmt.allocPrint(alloc, "Invalid \"{s}\" target \"{s}\" defined for '{s}' in {s}/package.json imported from {s}", .{ field, target, key, pkg_dir, base.? })
    else
        try std.fmt.allocPrint(alloc, "Invalid \"{s}\" target \"{s}\" defined for '{s}' in {s}/package.json", .{ field, target, key, pkg_dir });
    return MllyDiagnostic { code: NodeErrCode.ERR_INVALID_PACKAGE_TARGET, message: msg };
}

pub fn makeUnsupportedDirImportDiag(alloc: std.mem.Allocator, dir_path: []const u8, base: []const u8): !MllyDiagnostic {
    const msg = try std.fmt.allocPrint(alloc, "Directory import '{s}' is not supported resolving ES modules imported from {s}", .{ dir_path, base });
    return MllyDiagnostic { code: NodeErrCode.ERR_UNSUPPORTED_DIR_IMPORT, message: msg };
}

pub fn makeUnknownExtensionDiag(alloc: std.mem.Allocator, ext: []const u8, filepath: []const u8): !MllyDiagnostic {
    const msg = try std.fmt.allocPrint(alloc, "Unknown file extension \"{s}\" for {s}", .{ ext, filepath });
    return MllyDiagnostic { code: NodeErrCode.ERR_UNKNOWN_FILE_EXTENSION, message: msg };
}
