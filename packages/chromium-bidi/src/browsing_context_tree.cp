// packages/chromium-bidi/src/browsing_context_tree.cp
// Deep pure-CP port of `src/bidiMapper/modules/context/BrowsingContextImpl.js` (1,825L upstream):
// Recursive frame tree JSON serialization (`getTree` with maxDepth/root), download lifecycle tracking,
// session history stack, and cascading context lifecycle events.

const std = @import("std");
import { BrowsingContextNode, BrowsingContextStorage } from "./browsing_context.cp";

/// Download lifecycle state (`browsingContext.downloadWillBegin` / `downloadEnd`).
pub enum DownloadStatus {
    InProgress = 0,
    Complete = 1,
    Canceled = 2,
}

/// Active or completed browser download record.
pub struct DownloadRecord {
    pub guid: string = "";
    pub contextId: string = "";
    pub navigationId: string = "";
    pub url: string = "";
    pub suggestedFilename: string = "";
    pub filepath: string = "";
    pub status: DownloadStatus = DownloadStatus.InProgress;
    pub timestampMs: u64 = 0;

    pub fn formatEndEventJson(alloc: std.mem.Allocator): []u8! {
        if (_.status == DownloadStatus.Complete) {
            return std.fmt.allocPrint(
                alloc,
                "{{\"status\":\"complete\",\"context\":\"{s}\",\"navigation\":\"{s}\",\"url\":\"{s}\",\"filepath\":\"{s}\",\"timestamp\":{d}}}",
                .{ _.contextId, _.navigationId, _.url, _.filepath, _.timestampMs },
            );
        }
        return std.fmt.allocPrint(
            alloc,
            "{{\"status\":\"canceled\",\"context\":\"{s}\",\"navigation\":\"{s}\",\"url\":\"{s}\",\"timestamp\":{d}}}",
            .{ _.contextId, _.navigationId, _.url, _.timestampMs },
        );
    }
}

/// Manages active downloads across all browsing contexts.
pub struct DownloadTracker {
    pub downloads: std.ArrayListUnmanaged(DownloadRecord);

    pub static fn init(): DownloadTracker {
        return DownloadTracker{ downloads: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.downloads.deinit(alloc);
    }

    pub fn onDownloadWillBegin(
        *_,
        alloc: std.mem.Allocator,
        guid: string,
        contextId: string,
        navId: string,
        url: string,
        suggestedFilename: string,
        nowMs: u64,
    ): void! {
        try _.downloads.append(alloc, DownloadRecord{
            guid: guid,
            contextId: contextId,
            navigationId: navId,
            url: url,
            suggestedFilename: suggestedFilename,
            status: DownloadStatus.InProgress,
            timestampMs: nowMs,
        });
    }

    pub fn onDownloadEnd(*_, guid: string, completed: bool, filepath: string, nowMs: u64): DownloadRecord? {
        let i: usize = 0;
        while (i < _.downloads.items.len) {
            if (std.mem.eql(u8, _.downloads.items[i].guid, guid)) {
                _.downloads.items[i].status = if (completed) DownloadStatus.Complete else DownloadStatus.Canceled;
                _.downloads.items[i].filepath = filepath;
                _.downloads.items[i].timestampMs = nowMs;
                return _.downloads.items[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn activeDownloadCount(): usize {
        let cnt: usize = 0;
        let i: usize = 0;
        while (i < _.downloads.items.len) {
            if (_.downloads.items[i].status == DownloadStatus.InProgress) cnt += 1;
            i += 1;
        }
        return cnt;
    }
}

/// Per-context session history entry (`Page.NavigationEntry`).
pub struct SessionHistoryItem {
    pub entryId: i32 = 0;
    pub url: string = "";
    pub title: string = "";
}

/// Full session history stack for a browsing context (`traverseHistory` / `pushState`).
pub struct SessionHistoryStack {
    pub entries: std.ArrayListUnmanaged(SessionHistoryItem);
    pub currentIndex: isize;
    pub nextEntryId: i32;

    pub static fn init(alloc: std.mem.Allocator, initialUrl: string): SessionHistoryStack! {
        let out = SessionHistoryStack{
            entries: .empty,
            currentIndex: 0,
            nextEntryId: 2,
        };
        errdefer out.deinit(alloc);
        try out.entries.append(alloc, SessionHistoryItem{
            entryId: 1,
            url: if (initialUrl.len > 0) initialUrl else "about:blank",
            title: "",
        });
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    /// Push a new navigation entry, truncating any forward history beyond `currentIndex`.
    pub fn push(*_, alloc: std.mem.Allocator, url: string, title: string): i32! {
        const keepLen = usize(_.currentIndex + 1);
        if (keepLen < _.entries.items.len) {
            _.entries.items.len = keepLen;
        }
        const eid = _.nextEntryId;
        _.nextEntryId += 1;
        try _.entries.append(alloc, SessionHistoryItem{
            entryId: eid,
            url: url,
            title: title,
        });
        _.currentIndex = isize(_.entries.items.len) - 1;
        return eid;
    }

    /// Replace the current history entry (`history.replaceState`).
    pub fn replaceCurrent(*_, url: string, title: string) {
        if (_.currentIndex >= 0 && usize(_.currentIndex) < _.entries.items.len) {
            _.entries.items[usize(_.currentIndex)].url = url;
            _.entries.items[usize(_.currentIndex)].title = title;
        }
    }

    /// Traverse history by `delta` (`-1` = back, `+1` = forward). Returns destination item or `null` if out of bounds.
    pub fn traverse(*_, delta: i32): SessionHistoryItem? {
        const target = _.currentIndex + isize(delta);
        if (target < 0 || usize(target) >= _.entries.items.len) return null;
        _.currentIndex = target;
        return _.entries.items[usize(target)];
    }

    pub fn current(): SessionHistoryItem? {
        if (_.currentIndex < 0 || usize(_.currentIndex) >= _.entries.items.len) return null;
        return _.entries.items[usize(_.currentIndex)];
    }

    pub fn canGoBack(): bool {
        return _.currentIndex > 0;
    }

    pub fn canGoForward(): bool {
        return _.currentIndex >= 0 && usize(_.currentIndex) + 1 < _.entries.items.len;
    }
}

/// Serialize `BrowsingContextStorage` tree into W3C WebDriver BiDi `browsingContext.getTree` JSON
/// honoring `root` context filter and optional `maxDepth` (`BrowsingContextImpl.serializeToBidiValue`).
pub fn serializeBrowsingContextTree(
    alloc: std.mem.Allocator,
    storage: BrowsingContextStorage,
    rootId: string,
    maxDepth: u32?,
): []u8! {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, "{\"contexts\":[");

    if (rootId.len > 0) {
        if (node := storage.getContext(rootId)) {
            try appendContextNodeJson(alloc, &out, storage, node, 0, maxDepth);
        }
    } else {
        let roots = try storage.getChildren(alloc, "");
        defer roots.deinit(alloc);
        let i: usize = 0;
        while (i < roots.items.len) {
            if (i > 0) try out.append(alloc, ',');
            try appendContextNodeJson(alloc, &out, storage, roots.items[i], 0, maxDepth);
            i += 1;
        }
    }

    try out.appendSlice(alloc, "]}");
    return out.toOwnedSlice(alloc);
}

fn appendContextNodeJson(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    storage: BrowsingContextStorage,
    node: BrowsingContextNode,
    depth: u32,
    maxDepth: u32?,
): void! {
    const head = try std.fmt.allocPrint(
        alloc,
        "{{\"context\":\"{s}\",\"url\":\"{s}\",\"userContext\":\"{s}\",\"clientWindow\":\"{s}\"",
        .{ node.id, node.url, node.userContextId, node.clientWindowId },
    );
    defer { unsafe { alloc.free(head); } }
    try out.appendSlice(alloc, head);

    if (node.parentId.len > 0) {
        try out.appendSlice(alloc, ",\"parent\":\"");
        try out.appendSlice(alloc, node.parentId);
        try out.append(alloc, '"');
    } else {
        try out.appendSlice(alloc, ",\"parent\":null");
    }

    let canRecurse = true;
    if (md := maxDepth) {
        canRecurse = depth < md;
    }
    if (canRecurse) {
        try out.appendSlice(alloc, ",\"children\":[");
        let kids = try storage.getChildren(alloc, node.id);
        defer kids.deinit(alloc);
        let i: usize = 0;
        while (i < kids.items.len) {
            if (i > 0) try out.append(alloc, ',');
            try appendContextNodeJson(alloc, out, storage, kids.items[i], depth + 1, maxDepth);
            i += 1;
        }
        try out.append(alloc, ']');
    } else {
        try out.appendSlice(alloc, ",\"children\":null");
    }
    try out.append(alloc, '}');
}

/// Count all descendant contexts (recursively) under `rootId`.
pub fn countDescendants(alloc: std.mem.Allocator, storage: BrowsingContextStorage, rootId: string): usize! {
    let kids = try storage.getChildren(alloc, rootId);
    defer kids.deinit(alloc);
    let total = kids.items.len;
    let i: usize = 0;
    while (i < kids.items.len) {
        total += try countDescendants(alloc, storage, kids.items[i].id);
        i += 1;
    }
    return total;
}
