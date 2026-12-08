// Type definitions for CP

import {  } from "./visit.cp";
import {  } from "./parse.cp";
export class BuildMode {
    is_sync: bool,
    fn asyncMode(): BuildMode;
    fn syncMode(): BuildMode;
}

export enum ItemTarget {
    Fn,
    Trait,
    Impl,
    Struct
}

export fn detectItemTarget(src: &[]u8): ItemTarget;
export fn maybeAsync(allocator: std.mem.Allocator, mode: BuildMode, raw_arg: &[]u8, item_src: &[]u8): ![]u8;
export fn mustBeSync(allocator: std.mem.Allocator, item_src: &[]u8): ![]u8;
export fn mustBeAsync(allocator: std.mem.Allocator, raw_arg: &[]u8, item_src: &[]u8): ![]u8;
export fn syncImpl(allocator: std.mem.Allocator, mode: BuildMode, item_src: &[]u8): ![]u8;
export fn asyncImpl(allocator: std.mem.Allocator, mode: BuildMode, raw_arg: &[]u8, item_src: &[]u8): ![]u8;
export class AsyncTestCase {
    condition: &[]u8,
    test_attr: &[]u8,
    fn init(condition: &[]u8, test_attr: &[]u8): AsyncTestCase;
}

export class TestConfig {
    sync_condition: &[]u8,
    async_cases: &[]AsyncTestCase,
    sync_test_attr: &[]u8,
    fn init(sync_condition: &[]u8, async_cases: &[]AsyncTestCase): TestConfig;
    fn withSyncTestAttr(attr: &[]u8): TestConfig;
}

export fn expandTest(allocator: std.mem.Allocator, cfg: TestConfig, test_fn_src: &[]u8): ![]u8;
export fn transformModule(allocator: std.mem.Allocator, mode: BuildMode, items: &[]ModuleItem): ![]u8;
export enum AttrKind {
    MaybeAsync,
    MustBeSync,
    MustBeAsync,
    SyncImpl,
    AsyncImpl
}

export class ModuleItem {
    attr: AttrKind,
    arg: &[]u8,
    source: &[]u8,
    fn init(attr: AttrKind, arg: &[]u8, source: &[]u8): ModuleItem;
}

export fn verifySyncClean(allocator: std.mem.Allocator, sync_code: &[]u8): !bool;
export fn describeMode(mode: BuildMode): &[]u8;
export fn convertAndVerifySync(allocator: std.mem.Allocator, async_src: &[]u8): ![]u8;
export fn countAwaits(allocator: std.mem.Allocator, src: &[]u8): !usize;
export fn countAsyncBlocks(allocator: std.mem.Allocator, src: &[]u8): !usize;
