// Workspace Folder Store, Configuration Store, File Operations Matcher & Node CLI Transport Parser
// Ported from vscode-languageserver@11.0.2 (lib/common/workspaceFolder.js, configuration.js,
// fileOperations.js, lib/node/main.js, lib/node/resolve.js)

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import {
    URI,
    WorkspaceFolder,
    FileOperationPatternKind,
    FileOperationFilter,
} from "../../vscode-languageserver-protocol/src/index.cp";
import { TransportKind } from "./server.cp";

// ============================================================================
// WorkspaceFolderStore (tracks workspace folders & delta updates)
// ============================================================================

pub struct OwnedWorkspaceFolder {
    uri: []u8;
    name: []u8;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.uri); }
        unsafe { _.allocator.free(_.name); }
    }

    pub fn asProtocol(): WorkspaceFolder {
        return WorkspaceFolder{ .uri = _.uri, .name = _.name };
    }
}

pub struct WorkspaceFolderStore {
    allocator: std.mem.Allocator;
    folders: std.ArrayList(OwnedWorkspaceFolder);

    pub static fn init(allocator: std.mem.Allocator): WorkspaceFolderStore {
        return WorkspaceFolderStore{
            .allocator = allocator,
            .folders = std.ArrayList(OwnedWorkspaceFolder).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.folders.items.len) : (i += 1) {
            _.folders.items[i].deinit();
        }
        _.folders.deinit(_.allocator);
    }

    pub fn count(): usize {
        return _.folders.items.len;
    }

    pub fn findIndex(uri: URI): usize? {
        let i: usize = 0;
        while (i < _.folders.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.folders.items[i].uri, uri)) {
                return i;
            }
        }
        return null;
    }

    pub fn addFolder(*_, uri: URI, name: []const u8): void! {
        if (_.findIndex(uri) != null) { return; }
        const u = try unsafe { _.allocator.dupe(u8, uri) };
        errdefer { unsafe { _.allocator.free(u); } }
        const n = try unsafe { _.allocator.dupe(u8, name) };
        errdefer { unsafe { _.allocator.free(n); } }
        try _.folders.append(_.allocator, OwnedWorkspaceFolder{
            .uri = u,
            .name = n,
            .allocator = _.allocator,
        });
    }

    pub fn removeFolder(*_, uri: URI): bool {
        if (idx := _.findIndex(uri)) {
            _.folders.items[idx].deinit();
            * = _.folders.orderedRemove(idx);
            return true;
        }
        return false;
    }

    pub fn applyChange(*_, added: []const WorkspaceFolder, removed: []const WorkspaceFolder): void! {
        let r: usize = 0;
        while (r < removed.len) : (r += 1) {
            * = _.removeFolder(removed[r].uri);
        }
        let a: usize = 0;
        while (a < added.len) : (a += 1) {
            try _.addFolder(added[a].uri, added[a].name);
        }
    }

    pub fn findFolderForUri(*_, document_uri: URI): (*const OwnedWorkspaceFolder)? {
        let best_idx: usize? = null;
        let best_len: usize = 0;
        let i: usize = 0;
        while (i < _.folders.items.len) : (i += 1) {
            const f_uri = _.folders.items[i].uri;
            if (std.mem.startsWith(u8, document_uri, f_uri)) {
                if (f_uri.len > best_len) {
                    best_len = f_uri.len;
                    best_idx = i;
                }
            }
        }
        if (idx := best_idx) {
            return &_.folders.items[idx];
        }
        return null;
    }
}

// ============================================================================
// ConfigurationCache (per-scope section configuration store)
// ============================================================================

pub struct ConfigEntry {
    scope_uri: []u8;
    section: []u8;
    value_json: []u8;
    allocator: std.mem.Allocator;

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.scope_uri); }
        unsafe { _.allocator.free(_.section); }
        unsafe { _.allocator.free(_.value_json); }
    }
}

pub struct ConfigurationCache {
    allocator: std.mem.Allocator;
    entries: std.ArrayList(ConfigEntry);

    pub static fn init(allocator: std.mem.Allocator): ConfigurationCache {
        return ConfigurationCache{
            .allocator = allocator,
            .entries = std.ArrayList(ConfigEntry).empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit();
        }
        _.entries.deinit(_.allocator);
    }

    pub fn set(*_, scope_uri: []const u8, section: []const u8, value_json: []const u8): void! {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].scope_uri, scope_uri) and
                std.mem.eql(u8, _.entries.items[i].section, section))
            {
                unsafe { _.allocator.free(_.entries.items[i].value_json); }
                _.entries.items[i].value_json = try unsafe { _.allocator.dupe(u8, value_json) };
                return;
            }
        }
        const s_uri = try unsafe { _.allocator.dupe(u8, scope_uri) };
        errdefer { unsafe { _.allocator.free(s_uri); } }
        const sec = try unsafe { _.allocator.dupe(u8, section) };
        errdefer { unsafe { _.allocator.free(sec); } }
        const val = try unsafe { _.allocator.dupe(u8, value_json) };
        errdefer { unsafe { _.allocator.free(val); } }
        try _.entries.append(_.allocator, ConfigEntry{
            .scope_uri = s_uri,
            .section = sec,
            .value_json = val,
            .allocator = _.allocator,
        });
    }

    pub fn get(scope_uri: []const u8, section: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.entries.items[i].scope_uri, scope_uri) and
                std.mem.eql(u8, _.entries.items[i].section, section))
            {
                return _.entries.items[i].value_json;
            }
        }
        // Fallback to global scope ("")
        if (scope_uri.len > 0) {
            i = 0;
            while (i < _.entries.items.len) : (i += 1) {
                if (_.entries.items[i].scope_uri.len == 0 and
                    std.mem.eql(u8, _.entries.items[i].section, section))
                {
                    return _.entries.items[i].value_json;
                }
            }
        }
        return null;
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit();
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

// ============================================================================
// FileOperationFilter Matcher (simple glob matching for LSP fileOperations)
// ============================================================================

pub fn matchFileOperationFilter(filter: FileOperationFilter, uri: URI, is_folder: bool): bool {
    if (sch := filter.scheme) {
        if (!std.mem.startsWith(u8, uri, sch)) { return false; }
        if (uri.len <= sch.len or uri[sch.len] != ':') { return false; }
    }
    if (m := filter.pattern.matches) {
        if (std.mem.eql(u8, m, FileOperationPatternKind.file) and is_folder) { return false; }
        if (std.mem.eql(u8, m, FileOperationPatternKind.folder) and !is_folder) { return false; }
    }
    const ignore_case = if (opts := filter.pattern.options) (opts.ignoreCase orelse false) else false;
    return simpleGlobMatch(filter.pattern.glob, uri, ignore_case);
}

pub fn simpleGlobMatch(pattern: []const u8, text: []const u8, ignore_case: bool): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len and pattern[pi] == '*') {
            while (pi < pattern.len and pattern[pi] == '*') : (pi += 1) {}
            star_pi = pi;
            star_ti = ti;
        } else if (pi < pattern.len and (pattern[pi] == '?' or charEq(pattern[pi], text[ti], ignore_case))) {
            pi += 1;
            ti += 1;
        } else if (sp := star_pi) {
            star_ti += 1;
            ti = star_ti;
            pi = sp;
        } else {
            return false;
        }
    }

    while (pi < pattern.len and pattern[pi] == '*') : (pi += 1) {}
    return pi == pattern.len;
}

fn charEq(a: u8, b: u8, ignore_case: bool): bool {
    if (a == b) { return true; }
    if (!ignore_case) { return false; }
    const la: u8 = if (a >= 'A' and a <= 'Z') a + 32 else a;
    const lb: u8 = if (b >= 'A' and b <= 'Z') b + 32 else b;
    return la == lb;
}

// ============================================================================
// Node Language Server CLI Transport Arguments Parser (lib/node/main.js)
// ============================================================================

pub struct ParsedTransportArgs {
    transport: TransportKind = .stdio;
    pipe_name: ([]const u8)? = null;
    socket_port: u16? = null;
    client_process_id: i64? = null;
}

pub fn parseTransportArgs(args: []const []const u8): ParsedTransportArgs {
    let out = ParsedTransportArgs{};
    let i: usize = 0;
    while (i < args.len) : (i += 1) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "--stdio")) {
            out.transport = .stdio;
        } else if (std.mem.eql(u8, arg, "--node-ipc")) {
            out.transport = .ipc;
        } else if (std.mem.startsWith(u8, arg, "--pipe=")) {
            out.transport = .pipe;
            out.pipe_name = arg[7..];
        } else if (std.mem.eql(u8, arg, "--pipe") and i + 1 < args.len) {
            i += 1;
            out.transport = .pipe;
            out.pipe_name = args[i];
        } else if (std.mem.startsWith(u8, arg, "--socket=")) {
            out.transport = .socket;
            out.socket_port = std.fmt.parseInt(u16, arg[9..], 10) catch null;
        } else if (std.mem.eql(u8, arg, "--socket") and i + 1 < args.len) {
            i += 1;
            out.transport = .socket;
            out.socket_port = std.fmt.parseInt(u16, args[i], 10) catch null;
        } else if (std.mem.startsWith(u8, arg, "--clientProcessId=")) {
            out.client_process_id = std.fmt.parseInt(i64, arg[18..], 10) catch null;
        } else if (std.mem.eql(u8, arg, "--clientProcessId") and i + 1 < args.len) {
            i += 1;
            out.client_process_id = std.fmt.parseInt(i64, args[i], 10) catch null;
        }
    }
    return out;
}
