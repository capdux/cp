// packages/httpmock/src/api_mock.cp
// High-level `Mock` handle and `MockSet` collection for verifying call counts,
// rendering detailed assertion failures, setting up-to-N-times limits, and cleanup.
// Mirrors crates.io/httpmock@0.9.0 src/api/mock.rs.
const std = @import("std");
import { ManagedVec } from "cap:col";
import { ClosestMatch } from "./common_model.cp";
import { ServerAdapter } from "./api_adapter.cp";
import { formatAssertionFailure } from "./api_output.cp";

/// Structured result of `Mock.checkHits` containing either success or a rich formatted diagnostic.
pub struct MockVerificationResult {
    passed: bool,
    actual_hits: usize,
    expected_hits: usize,
    failure_message: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (msg := _.failure_message) {
            unsafe { alloc.free(msg); }
            _.failure_message = null;
        }
    }
}

/// Handle to a registered mock on a `MockServer` mirroring `httpmock::Mock`.
pub struct Mock {
    id: usize,
    adapter: *ServerAdapter,

    pub fn mockId(): usize {
        return _.id;
    }

    /// Return the total number of times this mock has been matched.
    pub fn hits(): usize! {
        return try _.adapter.mockHits(_.id);
    }

    /// Alias matching upstream `Mock::calls()`.
    pub fn calls(): usize! {
        return try _.hits();
    }

    /// Limit this mock to respond at most `n` times (subsequent requests fall through).
    pub fn upToNTimes(*_, n: usize): (*Mock)! {
        try _.adapter.setMockUpToNTimes(_.id, n);
        return _;
    }

    /// Check that this mock was called exactly `expected_hits` times.
    /// If not, computes the closest unmatched request and formats the full diff diagnostic.
    pub fn checkHits(alloc: std.mem.Allocator, expected_hits: usize): MockVerificationResult! {
        const actual = try _.hits();
        if (actual == expected_hits) {
            return MockVerificationResult {
                passed: true,
                actual_hits: actual,
                expected_hits: expected_hits,
                failure_message: null,
            };
        }

        let cm = try _.adapter.verify(alloc, _.id);
        defer if (cm != null) cm.?.deinit(alloc);
        const cm_ptr: (*const ClosestMatch)? = if (cm != null) &cm.? else null;
        const msg = try formatAssertionFailure(alloc, actual, expected_hits, cm_ptr);
        return MockVerificationResult {
            passed: false,
            actual_hits: actual,
            expected_hits: expected_hits,
            failure_message: msg,
        };
    }

    /// Assert that this mock was called exactly once (returns `error.MockAssertionFailed` on mismatch).
    pub fn assertCalledOnce(alloc: std.mem.Allocator): void! {
        return try _.assertHits(alloc, 1);
    }

    /// Assert that this mock was called exactly `expected_hits` times.
    pub fn assertHits(alloc: std.mem.Allocator, expected_hits: usize): void! {
        let res = try _.checkHits(alloc, expected_hits);
        defer res.deinit(alloc);
        if (!res.passed) {
            return error.MockAssertionFailed;
        }
    }

    /// Assert that this mock was called at least `min_hits` times.
    pub fn assertHitsAtLeast(min_hits: usize): void! {
        const actual = try _.hits();
        if (actual < min_hits) return error.MockAssertionFailed;
    }

    /// Assert that this mock was never called (`hits == 0`).
    pub fn assertNotCalled(): void! {
        const actual = try _.hits();
        if (actual != 0) return error.MockAssertionFailed;
    }

    /// Delete this mock from the server.
    pub fn delete(*_): bool {
        return _.adapter.deleteMock(_.id);
    }
}

/// Collection of `Mock` handles mirroring `httpmock::api::mock::MockSet`.
pub struct MockSet {
    alloc: std.mem.Allocator,
    mocks: ManagedVec<Mock> = ManagedVec<Mock>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator): MockSet {
        return MockSet {
            alloc: alloc,
            mocks: ManagedVec<Mock>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.mocks.deinit();
    }

    pub fn add(*_, m: Mock): void! {
        try _.mocks.push(m);
    }

    pub fn len(): usize {
        return _.mocks.items.len;
    }

    pub fn isEmpty(): bool {
        return _.mocks.items.len == 0;
    }

    /// Total hits summed across every mock in the set.
    pub fn totalHits(): usize! {
        let sum: usize = 0;
        for (m of _.mocks.items) {
            sum += try m.hits();
        }
        return sum;
    }

    /// Assert that every mock in this set was called at least once.
    pub fn assertAllCalledOnce(alloc: std.mem.Allocator): void! {
        for (m of _.mocks.items) {
            try m.assertCalledOnce(alloc);
        }
    }

    /// Assert that every mock in this set was called exactly `expected_hits` times.
    pub fn assertAllHits(alloc: std.mem.Allocator, expected_hits: usize): void! {
        for (m of _.mocks.items) {
            try m.assertHits(alloc, expected_hits);
        }
    }

    /// Delete every mock in this set from the server and clear the set.
    pub fn deleteAll(*_) {
        for (*m of _.mocks.items) {
            * = m.delete();
        }
        _.mocks.clearRetainingCapacity();
    }
}
