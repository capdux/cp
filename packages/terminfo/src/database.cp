// Terminfo capability Database and Builder
// 1:1 port of terminfo/src/database.rs

const std = @import("std");
import { ManagedVec } from "cap:col";

import { TerminfoError } from "./error.cp";
import { Value } from "./capability.cp";
import { resolveAlias } from "./names.cp";
import { parseCompiled } from "./parser_compiled.cp";

/// A capability database for a terminal type.
pub struct Database {
    term_name: []u8,
    term_aliases: std.ArrayList([]u8),
    term_description: []u8,
    inner: std.StringHashMap(Value),
    allocator: std.mem.Allocator,

    /// Creates a [`Builder`] for constructing a `Database`.
    pub static fn new(allocator: std.mem.Allocator) -> Builder {
        return Builder.init(allocator);
    }

    /// Loads a database from the current `TERM` environment variable.
    pub static fn fromEnv(allocator: std.mem.Allocator) -> TerminfoError!Database {
        if (ptr := std.c.getenv("TERM")) {
            return Database.fromName(allocator, std.mem.span(ptr));
        }
        return TerminfoError.NotFound;
    }

    /// Loads a database by terminal name using standard ncurses search paths.
    pub static fn fromName(allocator: std.mem.Allocator, term: []const u8) -> TerminfoError!Database {
        if (term.len == 0) {
            return TerminfoError.NotFound;
        }
        const first = term[0];
        let search = ManagedVec<[]u8>.init(allocator);
        defer {
            for (p of search.items) {
                unsafe { allocator.free(p); }
            }
            search.deinit();
        }

        if (ti_ptr := std.c.getenv("TERMINFO")) {
            const dup = unsafe { allocator.dupe(u8, std.mem.span(ti_ptr)) } catch return TerminfoError.OutOfMemory;
            search.push(dup) catch {
                unsafe { allocator.free(dup); }
                return TerminfoError.OutOfMemory;
            };
        } else if (home_ptr := std.c.getenv("HOME")) {
            const joined = std.fmt.allocPrint(allocator, "{s}/.terminfo", .{ std.mem.span(home_ptr) }) catch return TerminfoError.OutOfMemory;
            search.push(joined) catch {
                unsafe { allocator.free(joined); }
                return TerminfoError.OutOfMemory;
            };
        }

        if (dirs_ptr := std.c.getenv("TERMINFO_DIRS")) {
            let it = std.mem.splitScalar(u8, std.mem.span(dirs_ptr), ':');
            while (dir := it.next()) {
                if (dir.len > 0) {
                    const dup = unsafe { allocator.dupe(u8, dir) } catch return TerminfoError.OutOfMemory;
                    search.push(dup) catch {
                        unsafe { allocator.free(dup); }
                        return TerminfoError.OutOfMemory;
                    };
                }
            }
        }

        if (prefix_ptr := std.c.getenv("PREFIX")) {
            const pfx = std.mem.span(prefix_ptr);
            const suffixes: [3][]const u8 = ["etc/terminfo", "lib/terminfo", "share/terminfo"];
            for (suf of suffixes) {
                const joined = std.fmt.allocPrint(allocator, "{s}/{s}", .{ pfx, suf }) catch return TerminfoError.OutOfMemory;
                search.push(joined) catch {
                    unsafe { allocator.free(joined); }
                    return TerminfoError.OutOfMemory;
                };
            }
        }

        const std_dirs: [6][]const u8 = [
            "/etc/terminfo",
            "/lib/terminfo",
            "/usr/share/terminfo",
            "/usr/local/share/terminfo",
            "/usr/local/share/site-terminfo",
            "/boot/system/data/terminfo",
        ];
        for (d of std_dirs) {
            const dup = unsafe { allocator.dupe(u8, d) } catch return TerminfoError.OutOfMemory;
            search.push(dup) catch {
                unsafe { allocator.free(dup); }
                return TerminfoError.OutOfMemory;
            };
        }

        for (base_dir of search.items) {
            // Standard location: <dir>/<first_char>/<term>
            const p1 = std.fmt.allocPrint(allocator, "{s}/{c}/{s}", .{ base_dir, first, term }) catch return TerminfoError.OutOfMemory;
            defer { unsafe { allocator.free(p1); } }
            if (db := Database.fromPath(allocator, p1) catch null) {
                return db;
            }

            // Non-standard (macOS/Darwin hex) location: <dir>/<hex>/<term>
            const p2 = std.fmt.allocPrint(allocator, "{s}/{x}/{s}", .{ base_dir, first, term }) catch return TerminfoError.OutOfMemory;
            defer { unsafe { allocator.free(p2); } }
            if (db := Database.fromPath(allocator, p2) catch null) {
                return db;
            }
        }

        return TerminfoError.NotFound;
    }

    /// Loads a database from a compiled terminfo file at `path`.
    pub static fn fromPath(allocator: std.mem.Allocator, path: []const u8) -> TerminfoError!Database {
        let file = std.fs.openFileAbsolute(path, .{}) catch return TerminfoError.Io;
        defer file.close();
        const bytes = file.readToEndAlloc(allocator, 4 * 1024 * 1024) catch return TerminfoError.Io;
        defer { unsafe { allocator.free(bytes); } }
        return Database.fromBuffer(allocator, bytes);
    }

    /// Loads a database from an in-memory compiled terminfo binary buffer.
    pub static fn fromBuffer(allocator: std.mem.Allocator, buffer: []const u8) -> TerminfoError!Database {
        let compiled = try parseCompiled(allocator, buffer);
        defer compiled.deinit();
        return compiled.intoDatabase(allocator);
    }

    /// Releases all memory owned by this `Database`.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.term_name); }
        for (a of _.term_aliases.items) {
            unsafe { _.allocator.free(a); }
        }
        _.term_aliases.deinit(_.allocator);
        unsafe { _.allocator.free(_.term_description); }

        let it = _.inner.iterator();
        while (entry := it.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            entry.value_ptr.deinit(_.allocator);
        }
        _.inner.deinit();
    }

    /// Returns the terminal name.
    pub fn name() -> []const u8 {
        return _.term_name;
    }

    /// Returns the terminal aliases slice.
    pub fn aliases() -> []const []u8 {
        return _.term_aliases.items;
    }

    /// Returns the terminal description.
    pub fn description() -> []const u8 {
        return _.term_description;
    }

    /// Looks up a typed capability `C` (e.g. `MaxColors`, `Columns`, `SetAForeground`).
    pub fn get(comptime C: type) -> C? {
        const val_ptr = _.inner.getPtr(C.name());
        return C.fromValue(val_ptr);
    }

    /// Looks up a raw capability by long name or short terminfo/termcap alias.
    pub fn raw(cap_name: []const u8) -> (*const Value)? {
        const canonical = resolveAlias(cap_name);
        return _.inner.getPtr(canonical);
    }
}

/// Builder for constructing a [`Database`].
pub struct Builder {
    term_name: ([]u8)?,
    term_aliases: std.ArrayList([]u8),
    term_description: ([]u8)?,
    inner: std.StringHashMap(Value),
    allocator: std.mem.Allocator,

    /// Creates an empty `Builder`.
    pub static fn init(allocator: std.mem.Allocator) -> Builder {
        return Builder {
            term_name: null,
            term_aliases: .empty,
            term_description: null,
            inner: std.StringHashMap(Value).init(allocator),
            allocator: allocator,
        };
    }

    /// Releases all owned buffers if `build()` was not called.
    pub fn deinit(*_) {
        if (n := _.term_name) {
            unsafe { _.allocator.free(n); }
            _.term_name = null;
        }
        for (a of _.term_aliases.items) {
            unsafe { _.allocator.free(a); }
        }
        _.term_aliases.deinit(_.allocator);
        if (d := _.term_description) {
            unsafe { _.allocator.free(d); }
            _.term_description = null;
        }
        let it = _.inner.iterator();
        while (entry := it.next()) {
            unsafe { _.allocator.free(entry.key_ptr.*); }
            entry.value_ptr.deinit(_.allocator);
        }
        _.inner.deinit();
    }

    /// Sets the terminal name.
    pub fn name(*_, value: []const u8) -> TerminfoError!*Builder {
        if (old := _.term_name) {
            unsafe { _.allocator.free(old); }
        }
        _.term_name = unsafe { _.allocator.dupe(u8, value) } catch return TerminfoError.OutOfMemory;
        return _;
    }

    /// Sets the terminal aliases.
    pub fn aliases(*_, list: []const []const u8) -> TerminfoError!*Builder {
        for (a of _.term_aliases.items) {
            unsafe { _.allocator.free(a); }
        }
        _.term_aliases.clearRetainingCapacity();
        for (item of list) {
            const dup = unsafe { _.allocator.dupe(u8, item) } catch return TerminfoError.OutOfMemory;
            _.term_aliases.append(_.allocator, dup) catch {
                unsafe { _.allocator.free(dup); }
                return TerminfoError.OutOfMemory;
            };
        }
        return _;
    }

    /// Sets the terminal description.
    pub fn description(*_, value: []const u8) -> TerminfoError!*Builder {
        if (old := _.term_description) {
            unsafe { _.allocator.free(old); }
        }
        _.term_description = unsafe { _.allocator.dupe(u8, value) } catch return TerminfoError.OutOfMemory;
        return _;
    }

    /// Sets a typed capability (first-write-wins, matching upstream `Database::Builder::set`).
    pub fn set(*_, cap_value: anytype) -> TerminfoError!*Builder {
        const C = @TypeOf(cap_value);
        const cname = C.name();
        if (!_.inner.contains(cname)) {
            const maybe_val = cap_value.intoValue(_.allocator) catch return TerminfoError.OutOfMemory;
            if (val := maybe_val) {
                const key = unsafe { _.allocator.dupe(u8, cname) } catch {
                    let mut_v: *Value = unsafe { @constCast(&val) };
                    mut_v.deinit(_.allocator);
                    return TerminfoError.OutOfMemory;
                };
                _.inner.put(key, val) catch {
                    unsafe { _.allocator.free(key); }
                    let mut_v: *Value = unsafe { @constCast(&val) };
                    mut_v.deinit(_.allocator);
                    return TerminfoError.OutOfMemory;
                };
            }
        }
        return _;
    }

    /// Sets a raw capability by long name or short alias (first-write-wins).
    /// Takes ownership of `value` on success.
    pub fn raw(*_, cap_name: []const u8, value: Value) -> TerminfoError!*Builder {
        const canonical = resolveAlias(cap_name);
        if (_.inner.contains(canonical)) {
            let mut_v: *Value = unsafe { @constCast(&value) };
            mut_v.deinit(_.allocator);
            return _;
        }
        const key = unsafe { _.allocator.dupe(u8, canonical) } catch return TerminfoError.OutOfMemory;
        _.inner.put(key, value) catch {
            unsafe { _.allocator.free(key); }
            return TerminfoError.OutOfMemory;
        };
        return _;
    }

    /// Consumes the builder's accumulated state and produces a [`Database`].
    pub fn build(*_) -> TerminfoError!Database {
        const n = _.term_name orelse return TerminfoError.MissingName;
        const d = _.term_description orelse (unsafe { _.allocator.dupe(u8, "") } catch return TerminfoError.OutOfMemory);
        const db = Database {
            term_name: n,
            term_aliases: _.term_aliases,
            term_description: d,
            inner: _.inner,
            allocator: _.allocator,
        };
        _.term_name = null;
        _.term_description = null;
        _.term_aliases = .empty;
        _.inner = std.StringHashMap(Value).init(_.allocator);
        return db;
    }
}
