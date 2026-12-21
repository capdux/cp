// Main FileMap coordinator for metro-file-map@0.88.1 (port of src/index.js).
// Orchestrates DiskCacheManager/NoopCacheManager, Node/Watchman crawlers, TreeFS,
// FileProcessor, HastePlugin, MockPlugin, DependencyPlugin, and Watcher.

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    VERSION,
    FileMetaData,
    FileEntry,
    ChangeEventType,
    RawFileChange,
    FileMapError,
} from "./constants.cp";
import { RootPathUtils, CacheKeyConfig, computeRootRelativeCacheKey } from "./pathUtils.cp";
import { TreeFS, TreeFSStats } from "./treeFs.cp";
import { FileProcessor, FileProcessorOptions, FileSystemChangeAggregator } from "./fileProcessor.cp";
import { HastePlugin, HastePluginOptions, HasteConflict } from "./hastePlugin.cp";
import { MockPlugin, MockPluginOptions } from "./mockPlugin.cp";
import { DependencyPlugin } from "./dependencyPlugin.cp";
import {
    CacheSnapshot,
    CacheClockEntry,
    DiskCacheManager,
    DiskCacheManagerOptions,
} from "./cacheManager.cp";
import { CrawlOptions, CrawlStats, nodeCrawl } from "./crawlers.cp";
import { Watcher, WatcherOptions } from "./watchers.cp";

pub struct FileMapOptions {
    pub root_dir: []const u8 = "/",
    pub roots: []const []const u8 = &.{},
    pub extensions: []const []const u8 = &.{},
    pub platforms: []const []const u8 = &.{},
    pub ignore_substrings: []const []const u8 = &.{},
    pub compute_dependencies: bool = true,
    pub compute_sha1: bool = false,
    pub enable_haste_packages: bool = true,
    pub enable_symlinks: bool = false,
    pub fail_validation_on_conflicts: bool = false,
    pub force_node_filesystem_api: bool = false,
    pub mocks_pattern: []const u8 = "__mocks__",
    pub reset_cache: bool = false,
    pub retain_all_files: bool = true,
    pub throw_on_module_collision: bool = false,
    pub use_watchman: bool = false,
    pub watch: bool = false,
    pub cache_directory: ([]const u8)? = null,
    pub cache_breaker: []const u8 = "",
    pub max_workers: usize = 4,
}

pub struct FileMapBuildStats {
    pub cache_hit: bool = false,
    pub crawl_stats: CrawlStats = CrawlStats{},
    pub files_processed: usize = 0,
    pub tree_stats: TreeFSStats = TreeFSStats{},
    pub haste_modules: usize = 0,
    pub mock_modules: usize = 0,
    pub tracked_dep_files: usize = 0,
}

pub struct FileMapChangeEvent {
    pub added_count: usize = 0;
    pub modified_count: usize = 0;
    pub removed_count: usize = 0;
}

pub struct FileMap {
    pub allocator: std.mem.Allocator = undefined;
    pub options: FileMapOptions = FileMapOptions{},
    pub tree_fs: TreeFS = undefined;
    pub haste_plugin: HastePlugin = undefined;
    pub mock_plugin: MockPlugin = undefined;
    pub dep_plugin: DependencyPlugin = undefined;
    pub processor: FileProcessor = FileProcessor{},
    pub cache_manager: DiskCacheManager? = null;
    pub watcher: Watcher? = null;
    pub clocks: std.ArrayList(CacheClockEntry) = std.ArrayList(CacheClockEntry).empty;
    pub built: bool = false;
    pub ended: bool = false;

    pub static fn create(allocator: std.mem.Allocator, options: FileMapOptions): FileMap! {
        let fm = FileMap{
            allocator: allocator,
            options: options,
            tree_fs: try TreeFS.init(allocator, options.root_dir),
            haste_plugin: HastePlugin.init(allocator, HastePluginOptions{
                platforms: options.platforms,
                enable_haste_packages: options.enable_haste_packages,
                fail_validation_on_conflicts: options.fail_validation_on_conflicts,
                root_dir: options.root_dir,
            }),
            mock_plugin: MockPlugin.init(allocator, MockPluginOptions{
                root_dir: options.root_dir,
                mocks_pattern: options.mocks_pattern,
                throw_on_module_collision: options.throw_on_module_collision,
            }),
            dep_plugin: DependencyPlugin.init(allocator),
            processor: FileProcessor.init(FileProcessorOptions{
                compute_sha1: options.compute_sha1,
                compute_dependencies: options.compute_dependencies,
                enable_haste_packages: options.enable_haste_packages,
                max_workers: options.max_workers,
            }),
            clocks: std.ArrayList(CacheClockEntry).empty,
        };

        if (cache_dir := options.cache_directory) {
            fm.cache_manager = try DiskCacheManager.init(allocator, DiskCacheManagerOptions{
                cache_directory: cache_dir,
                root_dir: options.root_dir,
                key_config: CacheKeyConfig{
                    roots: options.roots,
                    extensions: options.extensions,
                    platforms: options.platforms,
                    compute_sha1: options.compute_sha1,
                    enable_symlinks: options.enable_symlinks,
                    retain_all_files: options.retain_all_files,
                    cache_breaker: options.cache_breaker,
                },
            });
        }
        return fm;
    }

    pub fn deinit(*_) {
        if (*w := _.watcher) w.deinit();
        if (*cm := _.cache_manager) cm.deinit(_.allocator);
        _.clocks.deinit(_.allocator);
        _.dep_plugin.deinit();
        _.mock_plugin.deinit();
        _.haste_plugin.deinit();
        _.tree_fs.deinit();
    }

    pub fn getCacheFilePath(): ([]const u8)? {
        if (cm := _.cache_manager) return cm.getCacheFilePath();
        return null;
    }

    /// Build the file map: load disk cache (unless reset_cache), crawl filesystem,
    /// process changed files (SHA-1, Haste ID, dependencies), update plugins, persist cache,
    /// and optionally start watching.
    pub fn build(*_): FileMapBuildStats! {
        let stats = FileMapBuildStats{};

        // 1. Attempt to warm TreeFS from disk cache
        if (!_.options.reset_cache) {
            if (cm := _.cache_manager) {
                if (snap := try cm.read(_.allocator)) {
                    stats.cache_hit = true;
                    for (fe of snap.files) {
                        try _.tree_fs.addOrModify(fe.path, fe.meta);
                        try _.haste_plugin.onChanged(fe.path, fe.meta);
                        try _.mock_plugin.onChanged(fe.path, fe.meta);
                        try _.dep_plugin.onChanged(fe.path, fe.meta);
                    }
                    for (clk of snap.clocks) {
                        try _.clocks.append(_.allocator, clk);
                    }
                }
            }
        }

        // 2. Crawl filesystem (incremental when cache was warm)
        const prev_ptr: (*const TreeFS)? = if (stats.cache_hit) &_.tree_fs else null;
        const crawl_res = try nodeCrawl(_.allocator, CrawlOptions{
            root_dir: _.options.root_dir,
            roots: _.options.roots,
            extensions: _.options.extensions,
            ignore_substrings: _.options.ignore_substrings,
            enable_symlinks: _.options.enable_symlinks,
            compute_sha1: _.options.compute_sha1,
            force_node_filesystem_api: _.options.force_node_filesystem_api,
        }, prev_ptr);
        stats.crawl_stats = crawl_res.stats;

        // 3. Apply removals
        for (rem_path of crawl_res.removed_files) {
            * = try _.tree_fs.remove(rem_path);
            _.haste_plugin.onRemovedFile(rem_path);
            _.mock_plugin.onRemovedFile(rem_path);
            _.dep_plugin.onRemovedFile(rem_path);
            unsafe { _.allocator.free(rem_path); }
        }
        unsafe { _.allocator.free(crawl_res.removed_files); }

        // 4. Process changed/added files (SHA-1, Haste @providesModule / package.json, dependencies)
        for (entry of crawl_res.changed_files) {
            let meta = entry.meta;
            if (!meta.isSymlink()) {
                const abs_path = try _.tree_fs.path_utils.normalToAbsolute(_.allocator, entry.path);
                defer { unsafe { _.allocator.free(abs_path); } }
                if (proc := _.processor.processFileOnDisk(_.allocator, abs_path) catch null) {
                    meta.visited = true;
                    if (sh := proc.sha1) meta.sha1 = sh;
                    if (hid := proc.haste_id) meta.id = hid;
                    if (deps := proc.dependencies) meta.dependencies = deps;
                }
            }
            try _.tree_fs.addOrModify(entry.path, meta);
            try _.haste_plugin.onChanged(entry.path, meta);
            try _.mock_plugin.onChanged(entry.path, meta);
            try _.dep_plugin.onChanged(entry.path, meta);
            stats.files_processed += 1;
        }
        unsafe { _.allocator.free(crawl_res.changed_files); }
        unsafe { _.allocator.free(crawl_res.clocks); }

        // 5. Validate Haste conflicts if requested
        if (_.options.fail_validation_on_conflicts) {
            const conflicts = try _.haste_plugin.computeConflicts(_.allocator);
            defer {
                for (c of conflicts) unsafe { _.allocator.free(c.absolute_paths); }
                unsafe { _.allocator.free(conflicts); }
            }
            if (conflicts.len > 0) return FileMapError.HasteConflicts;
        }

        // 6. Persist updated snapshot to disk cache
        if (cm := _.cache_manager) {
            let entries = ManagedVec<FileEntry>.init(_.allocator);
            let it = _.tree_fs.files.iterator();
            while (kv := it.next()) {
                try entries.push(FileEntry{
                    path: kv.key_ptr.*,
                    meta: kv.value_ptr.*,
                });
            }
            try cm.write(_.allocator, CacheSnapshot{
                version: 1,
                root_dir: _.tree_fs.path_utils.root_dir,
                clocks: _.clocks.items,
                files: entries.items,
            });
        }

        // 7. Start watcher if requested
        if (_.options.watch) {
            let w = try Watcher.init(_.allocator, WatcherOptions{
                root_dir: _.options.root_dir,
                roots: _.options.roots,
                ignored_substrings: _.options.ignore_substrings,
                watchman: _.options.use_watchman,
            });
            try w.watch();
            _.watcher = w;
        }

        _.built = true;
        stats.tree_stats = _.tree_fs.getStats();
        stats.haste_modules = _.haste_plugin.moduleCount();
        stats.mock_modules = _.mock_plugin.mockCount();
        stats.tracked_dep_files = _.dep_plugin.trackedFileCount();
        return stats;
    }

    /// Apply a batch of incremental RawFileChanges (e.g. from a watcher) to TreeFS and all plugins.
    pub fn applyFileChanges(*_, raw_changes: []const RawFileChange): FileMapChangeEvent! {
        let agg = FileSystemChangeAggregator.init(_.allocator);
        defer agg.deinit();
        for (rc of raw_changes) {
            try agg.addEvent(rc);
        }
        const coalesced = try agg.flush(_.allocator);
        defer { unsafe { _.allocator.free(coalesced); } }

        let evt = FileMapChangeEvent{};
        for (ch of coalesced) {
            switch (ch.event) {
                ChangeEventType.Delete => {
                    * = try _.tree_fs.remove(ch.relative_path);
                    _.haste_plugin.onRemovedFile(ch.relative_path);
                    _.mock_plugin.onRemovedFile(ch.relative_path);
                    _.dep_plugin.onRemovedFile(ch.relative_path);
                    evt.removed_count += 1;
                },
                ChangeEventType.Add, ChangeEventType.Change => {
                    let meta = FileMetaData{
                        mtime: ch.mtime,
                        size: ch.size,
                        symlink_target: ch.symlink_target,
                    };
                    if (!ch.is_symlink) {
                        const abs_path = try _.tree_fs.path_utils.normalToAbsolute(_.allocator, ch.relative_path);
                        defer { unsafe { _.allocator.free(abs_path); } }
                        if (proc := _.processor.processFileOnDisk(_.allocator, abs_path) catch null) {
                            meta.visited = true;
                            if (sh := proc.sha1) meta.sha1 = sh;
                            if (hid := proc.haste_id) meta.id = hid;
                            if (deps := proc.dependencies) meta.dependencies = deps;
                        }
                    }
                    try _.tree_fs.addOrModify(ch.relative_path, meta);
                    try _.haste_plugin.onChanged(ch.relative_path, meta);
                    try _.mock_plugin.onChanged(ch.relative_path, meta);
                    try _.dep_plugin.onChanged(ch.relative_path, meta);
                    if (ch.event == ChangeEventType.Add) evt.added_count += 1 else evt.modified_count += 1;
                },
            }
        }
        return evt;
    }

    /// Poll the active watcher once and apply any detected changes to the FileMap.
    pub fn pollWatcherAndApply(*_): FileMapChangeEvent! {
        if (*w := _.watcher) {
            const changes = try w.pollChanges(_.allocator);
            defer {
                for (c of changes) unsafe { _.allocator.free(c.relative_path); }
                unsafe { _.allocator.free(changes); }
            }
            if (changes.len == 0) return FileMapChangeEvent{};
            return _.applyFileChanges(changes);
        }
        return FileMapChangeEvent{};
    }

    /// Stop any active watcher and mark FileMap ended.
    pub fn end(*_) {
        if (*w := _.watcher) w.close();
        _.ended = true;
    }
}
