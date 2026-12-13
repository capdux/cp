// Type definitions for CP

export class Similarity {
    raw: u16,
    fn fromScore(raw_score: u16): Similarity?;
    fn zero(): Similarity;
    fn exact(): Similarity;
    fn score(): u16;
    fn percentage(): u8;
    fn fraction(): f32;
    fn eql(other: Similarity): bool;
}

export enum CopySource {
    FromSetOfModifiedFiles,
    FromSetOfModifiedFilesAndAllSources
}

export class Copies {
    source: CopySource,
    percentage: f32?,
    fn defaultValue(): Copies;
    fn thresholdScore(): u16;
}

export class Rewrites {
    copies: Copies?,
    percentage: f32?,
    limit: usize,
    track_empty: bool,
    fn defaultValue(): Rewrites;
    fn thresholdScore(): u16;
}

export fn fractionToScore(frac: f32): u16;
export class RewriteOutcome {
    options: Rewrites,
    num_similarity_checks: usize,
    num_similarity_checks_skipped_for_rename_tracking_due_to_limit: usize,
    num_similarity_checks_skipped_for_copy_tracking_due_to_limit: usize,
    fn init(opts: Rewrites): RewriteOutcome;
}

export class SpanBucket {
    hash: u32,
    byte_count: usize,
}

export class Signature {
    orig_size: usize,
    spans: std.ArrayList(SpanBucket),
    fn init(alloc: std.mem.Allocator, data: &[]u8, is_binary: bool): !Signature;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn size(): usize;
    fn similarity(other: &Signature): u16;
    fn similarityScore(other: &Signature): Similarity;
}

export fn computeBytesSimilarity(alloc: std.mem.Allocator, src: &[]u8, dst: &[]u8, is_binary: bool): !Similarity;
export fn sizeAllowsSimilarity(size_a: usize, size_b: usize, min_score: u16): bool;
export fn pathBasename(path: &[]u8): &[]u8;
export fn pathDirname(path: &[]u8): &[]u8;
export enum Algorithm {
    Histogram,
    Myers,
    MyersMinimal
}

export fn isBinaryData(data: &[]u8): bool;
export enum NewlineMode {
    Lf,
    Crlf
}

export class ContextSize {
    before: u32,
    after: u32,
    fn symmetrical(n: u32): ContextSize;
    fn defaultValue(): ContextSize;
    fn asymmetrical(before: u32, after: u32): ContextSize;
}

export class HunkRange {
    before_start: u32,
    before_end: u32,
    after_start: u32,
    after_end: u32,
}

export class HunkHeader {
    before_hunk_start: u32,
    before_hunk_len: u32,
    after_hunk_start: u32,
    after_hunk_len: u32,
    fn fromHunkRange(h: HunkRange): HunkHeader;
    fn format(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8)): !void;
}

export class DiffLineStats {
    removals: u32,
    insertions: u32,
    hunks: u32,
    is_binary: bool,
    fn zero(): DiffLineStats;
    fn totalChangedLines(): u32;
    fn isEmpty(): bool;
}

export class UnifiedDiffOptions {
    algorithm: Algorithm,
    context: ContextSize,
    newline: NewlineMode?,
    include_file_headers: bool,
    old_path: (&[]u8)?,
    new_path: (&[]u8)?,
    fn defaultValue(): UnifiedDiffOptions;
    fn withHeaders(old_p: &[]u8, new_p: &[]u8): UnifiedDiffOptions;
}

export fn computeHunkRanges(alloc: std.mem.Allocator, before: &[]u8, after: &[]u8): !std.ArrayList(HunkRange);
export fn computeBlobLineStats(alloc: std.mem.Allocator, before: &[]u8, after: &[]u8, _algorithm: Algorithm): !DiffLineStats;
export fn computeUnifiedDiff(alloc: std.mem.Allocator, before: &[]u8, after: &[]u8, opts: UnifiedDiffOptions): ![]u8;
export fn splitLinesPreserveNewline(alloc: std.mem.Allocator, content: &[]u8): !std.ArrayList([]const u8);
export fn renderUnifiedDiffDetailed(alloc: std.mem.Allocator, before: &[]u8, after: &[]u8, opts: UnifiedDiffOptions): ![]u8;
export enum ResourceKind {
    OldOrSource,
    NewOrDestination
}

export enum BlobDataKind {
    Text,
    Binary,
    Missing,
    TooLarge
}

export enum ConversionMode {
    Identity,
    NormalizeLf
}

export class BlobPlatformOptions {
    algorithm: Algorithm,
    max_blob_size: usize,
    conversion: ConversionMode,
    skip_internal_diff_if_external_is_configured: bool,
    fn defaultValue(): BlobPlatformOptions;
}

export class BlobResource {
    id: ObjectId?,
    mode: EntryMode?,
    rela_path: std.ArrayList(u8),
    data: std.ArrayList(u8),
    data_kind: BlobDataKind,
    cached_sig: Signature?,
    fn init(): BlobResource;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn isBinary(): bool;
    fn isMissing(): bool;
    fn bytes(): &[]u8;
    fn path(): &[]u8;
    fn signature(_: auto, alloc: std.mem.Allocator): !&Signature;
}

export class BlobPlatform {
    old: BlobResource,
    new: BlobResource,
    options: BlobPlatformOptions,
    fn init(options: BlobPlatformOptions): BlobPlatform;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clearResourceCache(_: auto, alloc: std.mem.Allocator);
    fn slotMut(_: auto, kind: ResourceKind): &mut BlobResource;
    fn setResourceFromOdb(_: auto, alloc: std.mem.Allocator, id: ObjectId, mode: EntryMode, rela_path: &[]u8, kind: ResourceKind, finder: ObjectFinder): !void;
    fn setResourceFromBytes(_: auto, alloc: std.mem.Allocator, id: ObjectId?, mode: EntryMode?, rela_path: &[]u8, kind: ResourceKind, content: &[]u8): !void;
    fn lineStats(alloc: std.mem.Allocator): !DiffLineStats;
    fn unifiedDiff(alloc: std.mem.Allocator, opts: UnifiedDiffOptions): ![]u8;
    fn similarity(_: auto, alloc: std.mem.Allocator): !Similarity;
}

export enum TreeLocationMode {
    Path,
    FileName
}

export enum TreeChangeKind {
    Addition,
    Deletion,
    Modification
}

export class TreeChange {
    kind: TreeChangeKind,
    path: []u8,
    entry_mode: EntryMode,
    oid: ObjectId,
    previous_entry_mode: EntryMode?,
    previous_oid: ObjectId?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !TreeChange;
}

export class TreeDiffRecorder {
    location_mode: TreeLocationMode?,
    records: std.ArrayList(TreeChange),
    current_path: std.ArrayList(u8),
    fn init(): TreeDiffRecorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn trackLocation(_: auto, mode: TreeLocationMode?);
    fn formatEntryPath(_: auto, alloc: std.mem.Allocator, prefix: &[]u8, filename: &[]u8): ![]u8;
    fn recordAddition(_: auto, alloc: std.mem.Allocator, prefix: &[]u8, entry: TreeEntryRef): !void;
    fn recordDeletion(_: auto, alloc: std.mem.Allocator, prefix: &[]u8, entry: TreeEntryRef): !void;
    fn recordModification(_: auto, alloc: std.mem.Allocator, prefix: &[]u8, lhs: TreeEntryRef, rhs: TreeEntryRef): !void;
}

export class TreeDiffState {
    buf1: std.ArrayList(u8),
    buf2: std.ArrayList(u8),
    fn init(): TreeDiffState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto);
}

export class TreeDiffOptions {
    emit_trees: bool,
    fn defaultValue(): TreeDiffOptions;
}

export fn diffTrees(alloc: std.mem.Allocator, lhs_tree: ObjectId?, rhs_tree: ObjectId?, state: &mut TreeDiffState, finder: ObjectFinder, opts: TreeDiffOptions, recorder: &mut TreeDiffRecorder): !void;
export enum TrackedKind {
    Addition,
    Deletion,
    Modification,
    SourceOnly
}

export class TrackedItem {
    path: []u8,
    mode: EntryMode,
    id: ObjectId,
    previous_mode: EntryMode?,
    previous_id: ObjectId?,
    kind: TrackedKind,
    emitted: bool,
    sig_loaded: bool,
    blob_size: usize,
    sig: Signature?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn ensureSignature(_: auto, alloc: std.mem.Allocator, finder: ObjectFinder, use_previous_id: bool): !void;
}

export enum EmittedChangeKind {
    Addition,
    Deletion,
    Modification,
    Rewrite
}

export class EmittedChange {
    kind: EmittedChangeKind,
    location: []u8,
    entry_mode: EntryMode,
    id: ObjectId,
    source_location: ([]u8)?,
    source_entry_mode: EntryMode?,
    source_id: ObjectId?,
    copy: bool,
    similarity: Similarity?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RewritesTracker {
    items: std.ArrayList(TrackedItem),
    rewrites: Rewrites,
    fn init(rewrites: Rewrites): RewritesTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn pushItem(_: auto, alloc: std.mem.Allocator, path: &[]u8, mode: EntryMode, id: ObjectId, previous_mode: EntryMode?, previous_id: ObjectId?, kind: TrackedKind): !void;
    fn emit(_: auto, alloc: std.mem.Allocator, finder: ObjectFinder?, out: &mut std.ArrayList(EmittedChange)): !RewriteOutcome;
    fn emitRewrite(_: auto, alloc: std.mem.Allocator, src_idx: usize, dst_idx: usize, is_copy: bool, sim: Similarity, out: &mut std.ArrayList(EmittedChange)): !void;
    fn matchUniqueBasenameRenames(_: auto, alloc: std.mem.Allocator, finder: ObjectFinder, rem_dels: &[]usize, rem_adds: &[]usize, threshold: u16, del_used: []bool, add_matched: []bool, outcome: &mut RewriteOutcome, out: &mut std.ArrayList(EmittedChange)): !void;
    fn matchExhaustiveRenames(_: auto, alloc: std.mem.Allocator, finder: ObjectFinder, rem_dels: &[]usize, rem_adds: &[]usize, threshold: u16, del_used: []bool, add_matched: []bool, outcome: &mut RewriteOutcome, out: &mut std.ArrayList(EmittedChange)): !void;
    fn detectCopies(_: auto, alloc: std.mem.Allocator, finder: ObjectFinder?, copies_cfg: Copies, add_indices: &[]usize, add_matched: []bool, outcome: &mut RewriteOutcome, out: &mut std.ArrayList(EmittedChange)): !void;
}

export class TreeWithRewritesOptions {
    location: TreeLocationMode?,
    rewrites: Rewrites?,
    detect_directory_renames: bool,
    fn defaultValue(): TreeWithRewritesOptions;
}

export class DirectoryRename {
    source_dir: []u8,
    dest_dir: []u8,
    file_count: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DirectoryRenameMap {
    entries: std.ArrayList(DirectoryRename),
    fn init(): DirectoryRenameMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findDestination(source_dir: &[]u8): (&[]u8)?;
    fn computeFromChanges(alloc: std.mem.Allocator, changes: &[]EmittedChange): !DirectoryRenameMap;
}

export class TreeWithRewritesOutcome {
    changes: std.ArrayList(EmittedChange),
    rewrite_outcome: RewriteOutcome?,
    directory_renames: DirectoryRenameMap,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn countKind(k: EmittedChangeKind): usize;
}

export fn diffTreesWithRewrites(alloc: std.mem.Allocator, lhs_tree: ObjectId?, rhs_tree: ObjectId?, finder: ObjectFinder, opts: TreeWithRewritesOptions): !TreeWithRewritesOutcome;
export class IndexEntry {
    path: []u8,
    id: ObjectId,
    mode: EntryMode,
    stat_size: u32,
    stage: u8,
    flags: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isIntentToAdd(): bool;
    fn isSkipWorktree(): bool;
}

export class IndexState {
    entries: std.ArrayList(IndexEntry),
    fn init(): IndexState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addEntry(_: auto, alloc: std.mem.Allocator, path: &[]u8, id: ObjectId, mode: EntryMode, stat_size: u32): !void;
    fn sort(_: auto);
    fn len(): usize;
}

export class IndexDiffOptions {
    rewrites: Rewrites?,
    ignore_submodules: bool,
    path_prefix_filter: (&[]u8)?,
    fn defaultValue(): IndexDiffOptions;
}

export class IndexDiffOutcome {
    changes: std.ArrayList(EmittedChange),
    rewrite_outcome: RewriteOutcome?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn countKind(k: EmittedChangeKind): usize;
}

export fn diffIndices(alloc: std.mem.Allocator, lhs: &IndexState, rhs: &IndexState, finder: ObjectFinder?, opts: IndexDiffOptions): !IndexDiffOutcome;
export class GitPatchOptions {
    algorithm: Algorithm,
    context_lines: u32,
    abbrev_len: usize,
    src_prefix: &[]u8,
    dst_prefix: &[]u8,
    show_binary_notice: bool,
    fn defaultValue(): GitPatchOptions;
}

export fn formatOctalMode(mode: EntryMode, buf: &mut [6]u8): &[]u8;
export fn formatAbbrevOid(id: ObjectId, abbrev_len: usize, buf: &mut [64]u8): &[]u8;
export fn formatChangeStatusCode(ch: &EmittedChange, buf: &mut [8]u8): &[]u8;
export fn renderNameStatus(alloc: std.mem.Allocator, changes: &[]EmittedChange): ![]u8;
export fn renderRawFormat(alloc: std.mem.Allocator, changes: &[]EmittedChange, abbrev_len: usize): ![]u8;
export class FileDiffStat {
    path: []u8,
    source_path: ([]u8)?,
    stats: DiffLineStats,
    kind: EmittedChangeKind,
    is_copy: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn computeFileDiffStats(alloc: std.mem.Allocator, changes: &[]EmittedChange, finder: ObjectFinder, algorithm: Algorithm): !std.ArrayList(FileDiffStat);
export fn renderNumstat(alloc: std.mem.Allocator, file_stats: &[]FileDiffStat): ![]u8;
export fn renderShortstat(alloc: std.mem.Allocator, file_stats: &[]FileDiffStat): ![]u8;
export fn renderGitPatch(alloc: std.mem.Allocator, changes: &[]EmittedChange, finder: ObjectFinder, opts: GitPatchOptions): ![]u8;
export enum BinaryOverride {
    Auto,
    ForceBinary,
    ForceText
}

export class DiffDriver {
    name: &[]u8,
    command: (&[]u8)?,
    textconv: (&[]u8)?,
    algorithm: Algorithm?,
    binary_override: BinaryOverride,
    is_binary: bool?,
    fn init(driver_name: &[]u8): DiffDriver;
    fn withBinaryOverride(ov: BinaryOverride): DiffDriver;
    fn withAlgorithm(alg: Algorithm): DiffDriver;
    fn withCommand(cmd: &[]u8): DiffDriver;
    fn hasExternalCommand(): bool;
}

export class DriverRule {
    suffix: &[]u8,
    driver_name: &[]u8,
}

export class DriverRegistry {
    drivers: std.ArrayList(DiffDriver),
    rules: std.ArrayList(DriverRule),
    fn init(): DriverRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerDriver(_: auto, alloc: std.mem.Allocator, driver: DiffDriver): !void;
    fn bindSuffix(_: auto, alloc: std.mem.Allocator, suffix: &[]u8, driver_name: &[]u8): !void;
    fn findByName(target: &[]u8): DiffDriver?;
    fn resolveForPath(path: &[]u8): DiffDriver?;
}

export class CachedBlob {
    bytes: []u8,
    is_binary: bool,
    sig: Signature?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BlobCache {
    entries: std.HashMapUnmanaged(ObjectId, CachedBlob, ObjectIdContext, 80),
    max_bytes: usize,
    current_bytes: usize,
    hits: u64,
    misses: u64,
    fn init(max_bytes: usize): BlobCache;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clear(_: auto, alloc: std.mem.Allocator);
    fn count(): usize;
    fn getOrLoad(_: auto, alloc: std.mem.Allocator, id: ObjectId, finder: ObjectFinder): !(&mut CachedBlob)?;
    fn getSignature(_: auto, alloc: std.mem.Allocator, id: ObjectId, finder: ObjectFinder): !(&Signature)?;
}

export fn splitWordTokens(alloc: std.mem.Allocator, text: &[]u8): !std.ArrayList([]const u8);
export fn computeWordDiff(alloc: std.mem.Allocator, before: &[]u8, after: &[]u8, _algorithm: Algorithm): ![]u8;
export fn changeIsAddition(ch: &EmittedChange): bool;
export fn changeIsDeletion(ch: &EmittedChange): bool;
export fn changeIsModification(ch: &EmittedChange): bool;
export fn changeIsRename(ch: &EmittedChange): bool;
export fn changeIsCopy(ch: &EmittedChange): bool;
export fn changeIsModeChange(ch: &EmittedChange): bool;
export fn changeIsContentChange(ch: &EmittedChange): bool;
export fn changeSimilarityPercent(ch: &EmittedChange): u8?;
export fn cloneEmittedChange(alloc: std.mem.Allocator, ch: &EmittedChange): !EmittedChange;
export class DiffChangeSummary {
    total: usize,
    additions: usize,
    deletions: usize,
    modifications: usize,
    renames: usize,
    copies: usize,
    mode_changes: usize,
    fn fromChanges(changes: &[]EmittedChange): DiffChangeSummary;
    fn isEmpty(): bool;
}

export class ChangeFilter {
    include_additions: bool,
    include_deletions: bool,
    include_modifications: bool,
    include_renames: bool,
    include_copies: bool,
    path_prefix: (&[]u8)?,
    path_suffix: (&[]u8)?,
    min_similarity_pct: u8?,
    fn acceptAll(): ChangeFilter;
    fn fromGitSpec(spec: &[]u8): ChangeFilter;
    fn matches(ch: &EmittedChange): bool;
}

export fn filterChanges(alloc: std.mem.Allocator, changes: &[]EmittedChange, filter: ChangeFilter): !std.ArrayList(EmittedChange);
export fn invertChanges(alloc: std.mem.Allocator, changes: &[]EmittedChange): !std.ArrayList(EmittedChange);
export fn applyChangesToIndex(alloc: std.mem.Allocator, base: &IndexState, changes: &[]EmittedChange): !IndexState;
export fn sortChangesByLocation(changes: []EmittedChange);
export enum HunkLineKind {
    Context,
    Removal,
    Addition
}

export class HunkLine {
    kind: HunkLineKind,
    text: []u8,
    has_newline: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ParsedHunk {
    old_start: u32,
    old_count: u32,
    new_start: u32,
    new_count: u32,
    header_context: []u8,
    lines: std.ArrayList(HunkLine),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn additionsCount(): u32;
    fn removalsCount(): u32;
}

export class ParsedFilePatch {
    old_path: []u8,
    new_path: []u8,
    is_binary: bool,
    is_new_file: bool,
    is_deleted_file: bool,
    is_rename: bool,
    is_copy: bool,
    similarity_pct: u8?,
    hunks: std.ArrayList(ParsedHunk),
    fn init(alloc: std.mem.Allocator): !ParsedFilePatch;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn totalAdditions(): u32;
    fn totalRemovals(): u32;
}

export fn parseUnifiedPatch(alloc: std.mem.Allocator, patch_text: &[]u8): !std.ArrayList(ParsedFilePatch);
export fn applyParsedHunks(alloc: std.mem.Allocator, original_text: &[]u8, hunks: &[]ParsedHunk): ![]u8;
export fn renderDiffStat(alloc: std.mem.Allocator, file_stats: &[]FileDiffStat, graph_width: usize): ![]u8;
export class ParsedPatchSummary {
    total_files: usize,
    binary_files: usize,
    new_files: usize,
    deleted_files: usize,
    renamed_files: usize,
    copied_files: usize,
    total_hunks: usize,
    total_additions: u64,
    total_removals: u64,
    fn fromPatches(patches: &[]ParsedFilePatch): ParsedPatchSummary;
}

export fn reverseParsedHunks(alloc: std.mem.Allocator, hunks: &[]ParsedHunk): !std.ArrayList(ParsedHunk);
export fn serializeParsedFilePatch(alloc: std.mem.Allocator, patch: &ParsedFilePatch): ![]u8;
