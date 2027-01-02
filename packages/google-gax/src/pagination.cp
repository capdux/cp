// packages/google-gax/src/pagination.cp
// Pure-CP port of `google-gax@6.18.0` `paginationCalls/pageDescriptor.js`,
// `pagedApiCaller.js`, and `resourceCollector.js`.

const std = @import("std");
import { ManagedVec } from "cap:col";

/// Describes request/response pagination fields (`PageDescriptor`).
pub struct PageDescriptor {
    pub requestPageTokenField: string = "pageToken";
    pub responsePageTokenField: string = "nextPageToken";
    pub resourceField: string = "items";
    pub requestPageSizeField: string = "pageSize";
}

/// Single page response payload received from a paginated RPC.
pub struct PageResponse {
    pub items: ManagedVec<string>? = null;
    pub nextPageToken: string = "";

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.items != null) {
            const v = &_.items.?;
            v.deinit();
            _.items = null;
        }
    }
}

/// Next-page request state computed by `PagedApiCaller`.
pub struct PageRequestState {
    pub pageToken: string = "";
    pub pageSize: u32 = 0;
    pub pageIndex: usize = 0;
    pub done: bool = false;
}

/// Accumulates resources across multiple pages up to `maxResults` (`ResourceCollector`).
pub struct ResourceCollector {
    pub maxResults: usize;
    pub resources: ManagedVec<string>;
    pub pagesCollected: usize;
    pub lastNextPageToken: string;
    pub exhausted: bool;

    pub static fn init(maxResults: usize): ResourceCollector {
        return ResourceCollector{
            maxResults: maxResults,
            resources: ManagedVec<string>.init(std.heap.page_allocator),
            pagesCollected: 0,
            lastNextPageToken: "",
            exhausted: false,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.resources.deinit();
    }

    /// Push one page of items into the collector; returns `true` if pagination should continue.
    pub fn pushPage(*_, alloc: std.mem.Allocator, pageItems: []const string, nextToken: string): bool! {
        if (_.resources.buf.len == 0) {
            _.resources.alloc = alloc;
        }
        _.pagesCollected += 1;
        _.lastNextPageToken = nextToken;

        let i: usize = 0;
        while (i < pageItems.len) {
            if (_.maxResults > 0 && _.resources.length() >= _.maxResults) {
                _.exhausted = true;
                return false;
            }
            try _.resources.push(pageItems[i]);
            i += 1;
        }

        if (nextToken.len == 0) {
            _.exhausted = true;
            return false;
        }
        if (_.maxResults > 0 && _.resources.length() >= _.maxResults) {
            _.exhausted = true;
            return false;
        }
        return true;
    }

    pub fn remainingCapacity(): usize {
        if (_.maxResults == 0) return 0;
        if (_.resources.length() >= _.maxResults) return 0;
        return _.maxResults - _.resources.length();
    }
}

/// Paged RPC driver managing auto-pagination, page size clamping, and page token progression (`PagedApiCaller`).
pub struct PagedApiCaller {
    pub descriptor: PageDescriptor;
    pub state: PageRequestState;
    pub autoPaginate: bool;
    pub maxResults: usize;
    pub totalYielded: usize;

    pub static fn init(desc: PageDescriptor, pageSize: u32, maxResults: usize, autoPaginate: bool): PagedApiCaller {
        return PagedApiCaller{
            descriptor: desc,
            state: PageRequestState{
                pageToken: "",
                pageSize: pageSize,
                pageIndex: 0,
                done: false,
            },
            autoPaginate: autoPaginate,
            maxResults: maxResults,
            totalYielded: 0,
        };
    }

    /// Compute the effective `pageSize` to request for the next RPC call, respecting `maxResults`.
    pub fn effectivePageSize(): u32 {
        if (_.maxResults == 0) return _.state.pageSize;
        if (_.totalYielded >= _.maxResults) return 0;
        const rem = _.maxResults - _.totalYielded;
        if (_.state.pageSize == 0 || rem < usize(_.state.pageSize)) {
            return u32(rem);
        }
        return _.state.pageSize;
    }

    /// Advance pagination state after receiving a page response.
    pub fn onPageReceived(*_, itemCount: usize, nextPageToken: string): bool {
        _.totalYielded += itemCount;
        _.state.pageIndex += 1;
        _.state.pageToken = nextPageToken;

        if (!_.autoPaginate) {
            _.state.done = true;
            return false;
        }
        if (nextPageToken.len == 0) {
            _.state.done = true;
            return false;
        }
        if (_.maxResults > 0 && _.totalYielded >= _.maxResults) {
            _.state.done = true;
            return false;
        }
        return true;
    }

    pub fn hasNextPage(): bool {
        return !_.state.done;
    }
}
