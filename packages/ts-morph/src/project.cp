// Project root orchestrator mirroring ts-morph's `Project` class.
import { strEq } from "cap:ascii";
import { TsMorphErr } from "./errors.cp";
import { InMemoryFileSystemHost, resolvePath, standardizePath, getDirName } from "./vfs.cp";
import { ManipulationSettings } from "./manipulation.cp";
import { SourceFile } from "./source_file.cp";
import { Directory } from "./directory.cp";
import { TypeChecker, Diagnostic } from "./type_checker.cp";
import {
    CompilerOptions, MemoryEmitResult, EmittedFile, parseCompilerOptionsFromTsConfig,
} from "./emit.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Options passed to `Project.init(alloc, opts)`.
pub struct ProjectOptions {
    compiler_options: CompilerOptions = CompilerOptions{},
    manipulation_settings: ManipulationSettings = ManipulationSettings{},
    use_in_memory_file_system: bool = true,
    ts_config_file_path: string = "",
    skip_adding_files_from_ts_config: bool = false,
}

/// Options for `Project.createSourceFile`.
pub struct SourceFileCreateOptions {
    overwrite: bool = false,
}

/// Cross-file reference match returned by `Project.findReferences`.
pub struct ReferenceMatch {
    file_path: string,
    start: usize,
    end: usize,
    line: usize,
    column: usize,
}

/// Root ts-morph Project managing virtual file system, SourceFiles, Directories, TypeChecker, and Emit.
pub struct Project {
    alloc: std.mem.Allocator,
    fs: InMemoryFileSystemHost,
    compiler_options: CompilerOptions = CompilerOptions{},
    manipulation_settings: ManipulationSettings = ManipulationSettings{},
    source_files: std.ArrayListUnmanaged(*SourceFile) = std.ArrayListUnmanaged(*SourceFile).empty,
    type_checker: TypeChecker,

    pub static fn init(alloc: std.mem.Allocator, opts: ProjectOptions): Project! {
        let fs = try InMemoryFileSystemHost.init(alloc);
        errdefer fs.deinit();
        return Project{
            alloc: alloc,
            fs: fs,
            compiler_options: opts.compiler_options,
            manipulation_settings: opts.manipulation_settings,
            type_checker: TypeChecker.init(alloc),
        };
    }

    pub static fn initDefault(alloc: std.mem.Allocator): Project! {
        return try Project.init(alloc, ProjectOptions{});
    }

    pub fn deinit(*_) {
        for (sf of _.source_files.items) {
            sf.deinit();
            unsafe { _.alloc.destroy(sf); }
        }
        _.source_files.deinit(_.alloc);
        _.type_checker.deinit();
        _.fs.deinit();
    }

    // ==================== Configuration ====================

    pub fn getFileSystem(*_): *InMemoryFileSystemHost { return &_.fs; }
    pub fn getCompilerOptions(): CompilerOptions { return _.compiler_options; }
    pub fn setCompilerOptions(*_, opts: CompilerOptions) { _.compiler_options = opts; }
    pub fn getManipulationSettings(): ManipulationSettings { return _.manipulation_settings; }
    pub fn setManipulationSettings(*_, settings: ManipulationSettings) {
        _.manipulation_settings = settings;
        for (sf of _.source_files.items) {
            sf.manipulation_settings = settings;
        }
    }

    /// Load `tsconfig.json` from the virtual file system and apply its compilerOptions.
    pub fn loadTsConfigFromHost(*_, config_path: string): !void {
        const raw = try _.fs.readFileSync(config_path);
        _.compiler_options = parseCompilerOptionsFromTsConfig(raw);
    }

    // ==================== SourceFile Management ====================

    fn findSourceFileIndex(norm_path: string): usize? {
        let i: usize = 0;
        while (i < _.source_files.items.len) : (i += 1) {
            if (strEq(_.source_files.items[i].getFilePath(), norm_path)) return i;
        }
        return null;
    }

    /// Create a new SourceFile in the project (and write it to the VFS).
    pub fn createSourceFile(
        *_,
        file_path: string,
        source_text: string,
        opts: SourceFileCreateOptions,
    ): !*SourceFile {
        const norm = try resolvePath(_.alloc, _.fs.getCurrentDirectory(), file_path);
        defer { unsafe { _.alloc.free(norm); } }

        if (idx := _.findSourceFileIndex(norm)) {
            if (!opts.overwrite) {
                return TsMorphErr.InvalidOperationError;
            }
            const existing = _.source_files.items[idx];
            try existing.replaceWithText(source_text);
            try _.fs.writeFileSync(norm, source_text);
            return existing;
        }

        let sf = try unsafe { _.alloc.create(SourceFile) };
        errdefer { unsafe { _.alloc.destroy(sf); } }
        sf.* = try SourceFile.init(_.alloc, norm, source_text, _.manipulation_settings);
        errdefer sf.deinit();

        try _.source_files.append(_.alloc, sf);
        try _.fs.writeFileSync(norm, source_text);
        return sf;
    }

    /// Load an existing file from the VFS into the Project.
    pub fn addSourceFileAtPath(*_, file_path: string): !*SourceFile {
        const norm = try resolvePath(_.alloc, _.fs.getCurrentDirectory(), file_path);
        defer { unsafe { _.alloc.free(norm); } }

        if (idx := _.findSourceFileIndex(norm)) {
            return _.source_files.items[idx];
        }
        const text = try _.fs.readFileSync(norm);
        let sf = try unsafe { _.alloc.create(SourceFile) };
        errdefer { unsafe { _.alloc.destroy(sf); } }
        sf.* = try SourceFile.init(_.alloc, norm, text, _.manipulation_settings);
        sf.is_saved = true;
        errdefer sf.deinit();
        try _.source_files.append(_.alloc, sf);
        return sf;
    }

    /// Load a file from the VFS if it exists, otherwise return null.
    pub fn addSourceFileAtPathIfExists(*_, file_path: string): !(*SourceFile)? {
        if (!_.fs.fileExistsSync(file_path)) return null;
        return try _.addSourceFileAtPath(file_path);
    }

    /// Add all files matching glob pattern(s) from the VFS into the Project.
    pub fn addSourceFilesAtPaths(*_, alloc: std.mem.Allocator, patterns: []const string): ![]*SourceFile {
        const paths = try _.fs.globSync(alloc, patterns);
        defer { unsafe { alloc.free(paths); } }
        let added = std.ArrayListUnmanaged(*SourceFile).empty;
        errdefer added.deinit(alloc);
        for (p of paths) {
            const sf = try _.addSourceFileAtPath(p);
            try added.append(alloc, sf);
        }
        return try added.toOwnedSlice(alloc);
    }

    /// Look up a SourceFile by exact path or base file name.
    pub fn getSourceFile(*_, path_or_name: string): (*SourceFile)? {
        const norm = resolvePath(_.alloc, _.fs.getCurrentDirectory(), path_or_name) catch null;
        if (np := norm) {
            defer { unsafe { _.alloc.free(np); } }
            if (idx := _.findSourceFileIndex(np)) {
                return _.source_files.items[idx];
            }
        }
        // Fallback: match by basename or trailing path suffix
        for (sf of _.source_files.items) {
            if (strEq(sf.getBaseName(), path_or_name) or std.mem.endsWith(u8, sf.getFilePath(), path_or_name)) {
                return sf;
            }
        }
        return null;
    }

    pub fn getSourceFileOrThrow(*_, path_or_name: string): TsMorphErr!*SourceFile {
        return _.getSourceFile(path_or_name) orelse TsMorphErr.FileNotFoundError;
    }

    pub fn getSourceFiles(): []const *SourceFile {
        return _.source_files.items;
    }

    pub fn getSourceFileCount(): usize {
        return _.source_files.items.len;
    }

    /// Remove a SourceFile from the Project (and free its AST).
    pub fn removeSourceFile(*_, file_path: string): bool {
        const norm = resolvePath(_.alloc, _.fs.getCurrentDirectory(), file_path) catch return false;
        defer { unsafe { _.alloc.free(norm); } }
        if (idx := _.findSourceFileIndex(norm)) {
            const sf = _.source_files.orderedRemove(idx);
            sf.deinit();
            unsafe { _.alloc.destroy(sf); }
            return true;
        }
        return false;
    }

    // ==================== Directory Management ====================

    pub fn createDirectory(*_, dir_path: string): !Directory {
        try _.fs.mkdirSync(dir_path);
        // Find stored directory string in VFS so Directory.path stays valid
        const norm = try resolvePath(_.alloc, _.fs.getCurrentDirectory(), dir_path);
        defer { unsafe { _.alloc.free(norm); } }
        for (d of _.fs.directories.items) {
            if (strEq(d, norm)) return Directory{ fs: &_.fs, path: d };
        }
        return Directory{ fs: &_.fs, path: "/" };
    }

    pub fn getDirectory(*_, dir_path: string): Directory? {
        const norm = resolvePath(_.alloc, _.fs.getCurrentDirectory(), dir_path) catch return null;
        defer { unsafe { _.alloc.free(norm); } }
        for (d of _.fs.directories.items) {
            if (strEq(d, norm)) return Directory{ fs: &_.fs, path: d };
        }
        return null;
    }

    pub fn getDirectoryOrThrow(*_, dir_path: string): TsMorphErr!Directory {
        return _.getDirectory(dir_path) orelse TsMorphErr.DirectoryNotFoundError;
    }

    pub fn getDirectories(*_, alloc: std.mem.Allocator): ![]Directory {
        let out = try unsafe { alloc.alloc(Directory, _.fs.directories.items.len) };
        let i: usize = 0;
        while (i < _.fs.directories.items.len) : (i += 1) {
            out[i] = Directory{ fs: &_.fs, path: _.fs.directories.items[i] };
        }
        return out;
    }

    // ==================== Persistence, TypeChecking, Diagnostics & Emit ====================

    /// Save all unsaved SourceFiles into the virtual file system.
    pub fn saveSync(*_): !void {
        for (sf of _.source_files.items) {
            try sf.saveToHost(&_.fs);
        }
    }

    /// Rebuild the cross-file symbol table and return the `TypeChecker`.
    pub fn getTypeChecker(*_): !*TypeChecker {
        _.type_checker.clear();
        for (sf of _.source_files.items) {
            try _.type_checker.indexSourceTree(sf.getFilePath(), &sf.tree);
        }
        return &_.type_checker;
    }

    /// Collect all pre-emit diagnostics across all SourceFiles in the Project.
    pub fn getPreEmitDiagnostics(*_, alloc: std.mem.Allocator): ![]Diagnostic {
        const tc = try _.getTypeChecker();
        let diags = std.ArrayListUnmanaged(Diagnostic).empty;
        errdefer diags.deinit(alloc);
        const no_imp_any = _.compiler_options.isNoImplicitAny();
        for (sf of _.source_files.items) {
            try tc.collectDiagnostics(
                alloc,
                sf.getFilePath(),
                &sf.tree,
                &_.fs,
                _.compiler_options.base_url,
                no_imp_any,
                &diags,
            );
        }
        return try diags.toOwnedSlice(alloc);
    }

    /// Format a slice of Diagnostics into a human-readable multi-line report.
    pub fn formatDiagnostics(alloc: std.mem.Allocator, diags: []const Diagnostic): string! {
        * = _;
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < diags.len) : (i += 1) {
            if (i > 0) try out.appendByte('\n');
            const line = try diags[i].format(alloc);
            defer { unsafe { alloc.free(line); } }
            try out.appendSlice(line);
        }
        return try out.toOwnedSlice();
    }

    /// Emit all SourceFiles in memory according to `compiler_options`.
    pub fn emitToMemory(*_, alloc: std.mem.Allocator): MemoryEmitResult! {
        let res = MemoryEmitResult.init(alloc);
        errdefer res.deinit();
        if (_.compiler_options.no_emit) {
            res.emit_skipped = true;
            return res;
        }
        for (sf of _.source_files.items) {
            let file_res = try sf.emitToMemory(alloc, _.compiler_options);
            defer file_res.diagnostics.deinit(alloc);
            for (ef of file_res.files.items) {
                try res.files.append(alloc, ef);
            }
            // Ownership transferred to `res.files`, free container array only
            file_res.files.deinit(alloc);
        }
        return res;
    }

    /// Emit all SourceFiles and write the emitted `.js` / `.d.ts` files into the virtual file system.
    pub fn emit(*_, alloc: std.mem.Allocator): MemoryEmitResult! {
        let res = try _.emitToMemory(alloc);
        errdefer res.deinit();
        if (!res.emit_skipped) {
            for (ef of res.files.items) {
                try _.fs.writeFileSync(ef.getFilePath(), ef.getText());
            }
        }
        return res;
    }

    /// Rename a symbol across every SourceFile in the Project.
    pub fn renameSymbolAcrossProject(*_, old_name: string, new_name: string): usize! {
        let total: usize = 0;
        for (sf of _.source_files.items) {
            total += try sf.renameSymbol(old_name, new_name);
        }
        return total;
    }

    /// Organize imports across every SourceFile in the Project.
    pub fn organizeAllImports(*_): !void {
        for (sf of _.source_files.items) {
            try sf.organizeImports();
        }
    }
}
