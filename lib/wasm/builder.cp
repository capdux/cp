// Source: cp/lib/wasm/builder.cp (Minimal WebAssembly 1.0 Binary Module Builder)
// Pure CP WebAssembly 1.0 binary module encoder producing spec-compliant `.wasm`
// binaries with Type, Import, Function, Memory, Export, Start, Code & Custom sections.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { WasmError, Leb128 } from "./leb128.cp";
import {
    WASM_MAGIC,
    WASM_VERSION,
    WasmValType,
    WasmExternKind,
    WasmLimits,
    WasmFuncType,
    WasmImport,
    WasmExport,
    WasmCustomSection,
    WasmLocalDecl,
} from "./module.cp";

struct BuilderCodeEntry {
    locals: []const WasmLocalDecl = [],
    body: []const u8 = "",
}

fn appendName(out: *OwnedBytes, name: []const u8): void ! WasmError {
    Leb128.writeU32(out, name.len as u32)?;
    if (name.len > 0) {
        out.appendSlice(name) catch return WasmError.OutOfMemory;
    }
}

fn appendSection(out: *OwnedBytes, sec_id: u8, payload: []const u8): void ! WasmError {
    out.appendByte(sec_id) catch return WasmError.OutOfMemory;
    Leb128.writeU32(out, payload.len as u32)?;
    if (payload.len > 0) {
        out.appendSlice(payload) catch return WasmError.OutOfMemory;
    }
}

fn appendLimits(out: *OwnedBytes, lim: WasmLimits): void ! WasmError {
    if (max_p := lim.max) {
        out.appendByte(0x01) catch return WasmError.OutOfMemory;
        Leb128.writeU32(out, lim.min)?;
        Leb128.writeU32(out, max_p)?;
    } else {
        out.appendByte(0x00) catch return WasmError.OutOfMemory;
        Leb128.writeU32(out, lim.min)?;
    }
}

/// Incremental WebAssembly 1.0 binary module builder backed by an internal Arena.
pub struct WasmBuilder {
    owned_arena: (*std.heap.ArenaAllocator)? = null,
    parent_alloc: std.mem.Allocator? = null,
    types: ManagedVec<WasmFuncType>,
    imports: ManagedVec<WasmImport>,
    functions: ManagedVec<u32>,
    memories: ManagedVec<WasmLimits>,
    exports: ManagedVec<WasmExport>,
    codes: ManagedVec<BuilderCodeEntry>,
    custom_sections: ManagedVec<WasmCustomSection>,
    start_func: u32? = null,
    import_func_count: u32 = 0,

    /// Initializes a new `WasmBuilder` whose temporary section data is managed by an internal Arena.
    pub static fn init(alloc: std.mem.Allocator): WasmBuilder {
        let arena_ptr = unsafe { alloc.create(std.heap.ArenaAllocator) } catch {
            return WasmBuilder{
                owned_arena: null,
                parent_alloc: alloc,
                types: ManagedVec<WasmFuncType>.init(alloc),
                imports: ManagedVec<WasmImport>.init(alloc),
                functions: ManagedVec<u32>.init(alloc),
                memories: ManagedVec<WasmLimits>.init(alloc),
                exports: ManagedVec<WasmExport>.init(alloc),
                codes: ManagedVec<BuilderCodeEntry>.init(alloc),
                custom_sections: ManagedVec<WasmCustomSection>.init(alloc),
            };
        };
        unsafe {
            arena_ptr.* = std.heap.ArenaAllocator.init(alloc);
        }
        return WasmBuilder{
            owned_arena: arena_ptr,
            parent_alloc: alloc,
            types: ManagedVec<WasmFuncType>.init(alloc),
            imports: ManagedVec<WasmImport>.init(alloc),
            functions: ManagedVec<u32>.init(alloc),
            memories: ManagedVec<WasmLimits>.init(alloc),
            exports: ManagedVec<WasmExport>.init(alloc),
            codes: ManagedVec<BuilderCodeEntry>.init(alloc),
            custom_sections: ManagedVec<WasmCustomSection>.init(alloc),
        };
    }

    /// Releases all memory owned by this `WasmBuilder`.
    pub fn deinit(*_) {
        _.types.deinit();
        _.imports.deinit();
        _.functions.deinit();
        _.memories.deinit();
        _.exports.deinit();
        _.codes.deinit();
        _.custom_sections.deinit();
        if (owned := _.owned_arena) {
            owned.deinit();
            if (p := _.parent_alloc) {
                unsafe { p.destroy(owned); }
            }
            _.owned_arena = null;
            _.parent_alloc = null;
        }
        _.start_func = null;
        _.import_func_count = 0;
    }

    fn arenaAlloc(): (std.mem.Allocator) ! WasmError {
        if (owned := _.owned_arena) {
            return owned.allocator();
        }
        return WasmError.OutOfMemory;
    }

    /// Adds a function signature `(params) -> (results)` to the Type section and returns its type index.
    pub fn addType(*_, params: []const WasmValType, results: []const WasmValType): u32 ! WasmError {
        const arena_alloc = _.arenaAlloc()?;
        const idx = _.types.length() as u32;
        const p_dup = unsafe { arena_alloc.dupe(WasmValType, params) } catch return WasmError.OutOfMemory;
        const r_dup = unsafe { arena_alloc.dupe(WasmValType, results) } catch return WasmError.OutOfMemory;
        _.types.push(WasmFuncType{
            params: p_dup,
            results: r_dup,
        }) catch return WasmError.OutOfMemory;
        return idx;
    }

    /// Adds an imported function `(module, name, type_idx)` to the Import section and returns its function index.
    /// Note: per WebAssembly 1.0 index space ordering, call `addImportFunc` before `addFunction`.
    pub fn addImportFunc(*_, module: []const u8, name: []const u8, type_idx: u32): u32 ! WasmError {
        const arena_alloc = _.arenaAlloc()?;
        const idx = _.import_func_count;
        const m_dup = unsafe { arena_alloc.dupe(u8, module) } catch return WasmError.OutOfMemory;
        const n_dup = unsafe { arena_alloc.dupe(u8, name) } catch return WasmError.OutOfMemory;
        _.imports.push(WasmImport{
            module: m_dup,
            name: n_dup,
            kind: .Func,
            type_idx: type_idx,
        }) catch return WasmError.OutOfMemory;
        _.import_func_count += 1;
        return idx;
    }

    /// Adds a locally defined function with signature `type_idx` and instruction `body_bytes` (0 locals).
    /// Returns the global function index (`import_func_count + local_index`).
    pub fn addFunction(*_, type_idx: u32, body_bytes: []const u8): u32 ! WasmError {
        return _.addFunctionWithLocals(type_idx, [], body_bytes);
    }

    /// Adds a locally defined function with explicit local declarations and instruction `body_bytes`.
    /// Returns the global function index (`import_func_count + local_index`).
    pub fn addFunctionWithLocals(
        *_,
        type_idx: u32,
        locals: []const WasmLocalDecl,
        body_bytes: []const u8,
    ): u32 ! WasmError {
        const arena_alloc = _.arenaAlloc()?;
        const local_idx = _.functions.length() as u32;
        const l_dup = unsafe { arena_alloc.dupe(WasmLocalDecl, locals) } catch return WasmError.OutOfMemory;
        const b_dup = unsafe { arena_alloc.dupe(u8, body_bytes) } catch return WasmError.OutOfMemory;
        _.functions.push(type_idx) catch return WasmError.OutOfMemory;
        _.codes.push(BuilderCodeEntry{
            locals: l_dup,
            body: b_dup,
        }) catch return WasmError.OutOfMemory;
        return _.import_func_count + local_idx;
    }

    /// Adds a linear memory definition `(min_pages, max_pages)` to the Memory section and returns its memory index.
    pub fn addMemory(*_, min_pages: u32, max_pages: u32?): u32 ! WasmError {
        * = _.arenaAlloc()?;
        if (max_p := max_pages) {
            if (max_p < min_pages) {
                return WasmError.MalformedSection;
            }
        }
        const idx = _.memories.length() as u32;
        _.memories.push(WasmLimits{
            min: min_pages,
            max: max_pages,
        }) catch return WasmError.OutOfMemory;
        return idx;
    }

    /// Adds an export entry `(name, kind, index)` to the Export section.
    pub fn addExport(*_, name: []const u8, kind: WasmExternKind, index: u32): void ! WasmError {
        const arena_alloc = _.arenaAlloc()?;
        const n_dup = unsafe { arena_alloc.dupe(u8, name) } catch return WasmError.OutOfMemory;
        _.exports.push(WasmExport{
            name: n_dup,
            kind: kind,
            index: index,
        }) catch return WasmError.OutOfMemory;
    }

    /// Sets the optional Start section entry function index.
    pub fn setStart(*_, func_idx: u32) {
        _.start_func = func_idx;
    }

    /// Adds a Custom section (`id = 0`) with `name` and raw `data` payload.
    pub fn addCustomSection(*_, name: []const u8, data: []const u8): void ! WasmError {
        const arena_alloc = _.arenaAlloc()?;
        const n_dup = unsafe { arena_alloc.dupe(u8, name) } catch return WasmError.OutOfMemory;
        const d_dup = unsafe { arena_alloc.dupe(u8, data) } catch return WasmError.OutOfMemory;
        _.custom_sections.push(WasmCustomSection{
            name: n_dup,
            data: d_dup,
        }) catch return WasmError.OutOfMemory;
    }

    /// Serializes all configured sections into a spec-compliant WebAssembly 1.0 binary slice.
    /// Caller owns the returned slice and must free it with `alloc.free(...)`.
    pub fn build(alloc: std.mem.Allocator): ([]u8) ! WasmError {
        let out = OwnedBytes.init(alloc);
        errdefer out.deinit();

        // 1. Magic + Version header
        out.appendSlice(WASM_MAGIC[0..]) catch return WasmError.OutOfMemory;
        const ver_bytes: [4]u8 = [
            (WASM_VERSION & 0xFF) as u8,
            ((WASM_VERSION >> 8) & 0xFF) as u8,
            ((WASM_VERSION >> 16) & 0xFF) as u8,
            ((WASM_VERSION >> 24) & 0xFF) as u8,
        ];
        out.appendSlice(&ver_bytes) catch return WasmError.OutOfMemory;

        let sec = OwnedBytes.init(alloc);
        defer sec.deinit();

        // 2. Type Section (id = 1)
        if (_.types.length() > 0) {
            sec.clearRetainingCapacity();
            Leb128.writeU32(&sec, _.types.length() as u32)?;
            for (ft of _.types.asSlice()) {
                sec.appendByte(0x60) catch return WasmError.OutOfMemory;
                Leb128.writeU32(&sec, ft.params.len as u32)?;
                for (pt of ft.params) {
                    sec.appendByte(pt.toByte()) catch return WasmError.OutOfMemory;
                }
                Leb128.writeU32(&sec, ft.results.len as u32)?;
                for (rt of ft.results) {
                    sec.appendByte(rt.toByte()) catch return WasmError.OutOfMemory;
                }
            }
            appendSection(&out, 1, sec.asSlice())?;
        }

        // 3. Import Section (id = 2)
        if (_.imports.length() > 0) {
            sec.clearRetainingCapacity();
            Leb128.writeU32(&sec, _.imports.length() as u32)?;
            for (imp of _.imports.asSlice()) {
                appendName(&sec, imp.module)?;
                appendName(&sec, imp.name)?;
                sec.appendByte(imp.kind.toByte()) catch return WasmError.OutOfMemory;
                Leb128.writeU32(&sec, imp.type_idx)?;
            }
            appendSection(&out, 2, sec.asSlice())?;
        }

        // 4. Function Section (id = 3)
        if (_.functions.length() > 0) {
            sec.clearRetainingCapacity();
            Leb128.writeU32(&sec, _.functions.length() as u32)?;
            for (tidx of _.functions.asSlice()) {
                Leb128.writeU32(&sec, tidx)?;
            }
            appendSection(&out, 3, sec.asSlice())?;
        }

        // 5. Memory Section (id = 5)
        if (_.memories.length() > 0) {
            sec.clearRetainingCapacity();
            Leb128.writeU32(&sec, _.memories.length() as u32)?;
            for (lim of _.memories.asSlice()) {
                appendLimits(&sec, lim)?;
            }
            appendSection(&out, 5, sec.asSlice())?;
        }

        // 6. Export Section (id = 7)
        if (_.exports.length() > 0) {
            sec.clearRetainingCapacity();
            Leb128.writeU32(&sec, _.exports.length() as u32)?;
            for (exp of _.exports.asSlice()) {
                appendName(&sec, exp.name)?;
                sec.appendByte(exp.kind.toByte()) catch return WasmError.OutOfMemory;
                Leb128.writeU32(&sec, exp.index)?;
            }
            appendSection(&out, 7, sec.asSlice())?;
        }

        // 7. Start Section (id = 8)
        if (start_idx := _.start_func) {
            sec.clearRetainingCapacity();
            Leb128.writeU32(&sec, start_idx)?;
            appendSection(&out, 8, sec.asSlice())?;
        }

        // 8. Code Section (id = 10)
        if (_.codes.length() > 0) {
            sec.clearRetainingCapacity();
            Leb128.writeU32(&sec, _.codes.length() as u32)?;
            let body_buf = OwnedBytes.init(alloc);
            defer body_buf.deinit();
            for (entry of _.codes.asSlice()) {
                body_buf.clearRetainingCapacity();
                Leb128.writeU32(&body_buf, entry.locals.len as u32)?;
                for (loc of entry.locals) {
                    Leb128.writeU32(&body_buf, loc.count)?;
                    body_buf.appendByte(loc.val_type.toByte()) catch return WasmError.OutOfMemory;
                }
                if (entry.body.len > 0) {
                    body_buf.appendSlice(entry.body) catch return WasmError.OutOfMemory;
                }
                Leb128.writeU32(&sec, body_buf.length() as u32)?;
                sec.appendSlice(body_buf.asSlice()) catch return WasmError.OutOfMemory;
            }
            appendSection(&out, 10, sec.asSlice())?;
        }

        // 9. Custom Sections (id = 0)
        for (cs of _.custom_sections.asSlice()) {
            sec.clearRetainingCapacity();
            appendName(&sec, cs.name)?;
            if (cs.data.len > 0) {
                sec.appendSlice(cs.data) catch return WasmError.OutOfMemory;
            }
            appendSection(&out, 0, sec.asSlice())?;
        }

        return out.toOwnedSlice() catch return WasmError.OutOfMemory;
    }
}
