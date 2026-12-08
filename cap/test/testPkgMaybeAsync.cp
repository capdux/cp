const std = @import("std");
import * as ma from "../../packages/maybe-async/src/index.cp";

pub fn main(): !void {
    const allocator = std.heap.page_allocator;

    // 1. Strip async / async move / .await while preserving strings & comments
    const async_fn = "pub async fn fetch(url: &str) -> Result<String> {\n    // async comment .await\n    let label = \"async .await\";\n    let body = async move { get(url).await? }.await;\n    Ok(body)\n}";
    const sync_fn = try ma.convertAndVerifySync(allocator, async_fn);
    defer allocator.free(sync_fn);
    if (std.mem.indexOf(u8, sync_fn, "pub fn fetch") == null) return error.MissingSyncFn;
    if (std.mem.indexOf(u8, sync_fn, "\"async .await\"") == null) return error.CorruptedStringLit;
    if (std.mem.indexOf(u8, sync_fn, "// async comment .await") == null) return error.CorruptedComment;
    if (std.mem.indexOf(u8, sync_fn, "get(url)?") == null) return error.AwaitNotStripped;

    // 2. AFIT `-> impl Future<Output = T> + Send + '_` unwrapping
    const afit_src = "trait Client { fn call(&self) -> impl Future<Output = Result<u32>> + Send + '_; }";
    const afit_sync = try ma.mustBeSync(allocator, afit_src);
    defer allocator.free(afit_sync);
    if (std.mem.indexOf(u8, afit_sync, "-> Result<u32>;") == null) return error.BadAfitUnwrap;

    // 3. mustBeAsync trait annotation modes (Send, ?Send, AFIT)
    const trait_src = "pub trait Service { async fn run(&self); }";
    const t_send = try ma.mustBeAsync(allocator, "Send", trait_src);
    defer allocator.free(t_send);
    if (!std.mem.startsWith(u8, t_send, "#[async_trait::async_trait]\n")) return error.BadSendTrait;

    const t_notsend = try ma.mustBeAsync(allocator, "?Send", trait_src);
    defer allocator.free(t_notsend);
    if (!std.mem.startsWith(u8, t_notsend, "#[async_trait::async_trait(?Send)]\n")) return error.BadNotSendTrait;

    const t_afit = try ma.mustBeAsync(allocator, "AFIT", trait_src);
    defer allocator.free(t_afit);
    if (std.mem.indexOf(u8, t_afit, "async_trait") != null) return error.UnexpectedAsyncTraitInAfit;

    // 4. syncImpl / asyncImpl feature gating
    const s_on = try ma.syncImpl(allocator, ma.BuildMode.syncMode(), "fn block() {}");
    defer allocator.free(s_on);
    if (s_on.len == 0) return error.SyncImplShouldKeep;

    const s_off = try ma.syncImpl(allocator, ma.BuildMode.asyncMode(), "fn block() {}");
    defer allocator.free(s_off);
    if (s_off.len != 0) return error.SyncImplShouldDrop;

    // 5. expandTest for dual sync + tokio/async_std tests
    const async_cases: [2]ma.AsyncTestCase = .{
        ma.AsyncTestCase.init("feature = \"tokio\"", "tokio::test"),
        ma.AsyncTestCase.init("feature = \"async_std\"", "async_std::test"),
    };
    const tcfg = ma.TestConfig.init("feature = \"is_sync\"", &async_cases);
    const expanded_test = try ma.expandTest(allocator, tcfg, "async fn test_it() { work().await; }");
    defer allocator.free(expanded_test);
    if (std.mem.indexOf(u8, expanded_test, "#[cfg(feature = \"is_sync\")]\n#[test]\nfn test_it() { work(); }") == null) return error.BadSyncTest;
    if (std.mem.indexOf(u8, expanded_test, "#[cfg_attr(feature = \"tokio\", tokio::test)]") == null) return error.BadAsyncTest;
}
