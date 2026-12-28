// Origin: Promoted from /data/dev/capflow/src/reach/reachEngine.cp (MIT, Agent-Reach pure CP Strict-RAII)
// Comprehensive offline unit + SSRF + proxy + 24h cache + 15-channel media/social dispatch test
// for @agent/reach v0.1.0. Zero network calls, zero flakiness, std.heap.DebugAllocator 0 leaks.

const std = @import("std");
import { test, expect_eq } from "cap:test";
import reach from "../../packages/@agent/reach/src/index.cp";

@c extern fn setenv(name: cstr, value: cstr, overwrite: i32): i32;
@c extern fn unsetenv(name: cstr): i32;

fn containsStr(haystack: string, needle: string): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) return true;
    }
    return false;
}

fn main() {
    test("1. @agent/reach: SSRF guardrails, target validation, and auto channel detection", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        const alloc = gpa.allocator();
        {
            // Blocked unsafe URLs
            expect_eq(reach.isSafePublicHttpsUrl("http://127.0.0.1"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://127.0.0.1/admin"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://169.254.169.254/latest/meta-data/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("file:///etc/passwd"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://localhost:9860"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://sub.localhost/api"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://host.local/api"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://svc.internal/api"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://10.0.0.1/internal"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://192.168.1.1/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://172.16.0.1/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://172.31.255.254/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://100.64.0.1/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://100.127.255.1/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://0.0.0.0/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://0177.0.0.1/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://[::1]/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://user@example.com/path"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://example.com/bad path"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://example.com\\evil"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://example.com:0/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("https://example.com:70000/"), false);
            expect_eq(reach.isSafePublicHttpsUrl("http://example.com/plain"), false);

            // Allowed public HTTPS URLs
            expect_eq(reach.isSafePublicHttpsUrl("https://example.com"), true);
            expect_eq(reach.isSafePublicHttpsUrl("https://example.com:8443/v1"), true);
            expect_eq(reach.isSafePublicHttpsUrl("https://api.github.com/repos/google-research/harness2"), true);
            expect_eq(reach.isSafePublicHttpsUrl("https://www.v2ex.com/api/topics/hot.json"), true);
            expect_eq(reach.isSafePublicHttpsUrl("https://172.32.0.1/public"), true);
            expect_eq(reach.isSafePublicHttpsUrl("https://100.128.0.1/public"), true);

            // Auto channel detection
            expect_eq(std.mem.eql(u8, reach.detectChannel("auto", "google-research/harness2"), "github"), true);
            expect_eq(std.mem.eql(u8, reach.detectChannel("", "https://github.com/google-research/harness2"), "github"), true);
            expect_eq(std.mem.eql(u8, reach.detectChannel("gh", "owner/repo"), "github"), true);
            expect_eq(std.mem.eql(u8, reach.detectChannel("auto", "v2ex hot"), "v2ex"), true);
            expect_eq(std.mem.eql(u8, reach.detectChannel("auto", "https://www.v2ex.com/t/100000"), "v2ex"), true);
            expect_eq(std.mem.eql(u8, reach.detectChannel("auto", "hn top"), "hackernews"), true);
            expect_eq(std.mem.eql(u8, reach.detectChannel("hn", "top"), "hackernews"), true);
            expect_eq(std.mem.eql(u8, reach.detectChannel("auto", "https://news.ycombinator.com/"), "hackernews"), true);
            expect_eq(std.mem.eql(u8, reach.detectChannel("auto", "https://example.com"), "web"), true);

            // Offline error handling inside ReachEngine (SSRF + invalid targets + unsupported channel)
            let engine = reach.ReachEngine.init(alloc);
            defer engine.deinit();

            let blocked = engine.queryJson(alloc, "web", "https://169.254.169.254/latest/meta-data/", 1700000000) catch unreachable;
            defer blocked.deinit();
            expect_eq(containsStr(blocked.asSlice(), "\"ok\":false"), true);
            expect_eq(containsStr(blocked.asSlice(), "\"error\":\"blocked_unsafe_url\""), true);
            expect_eq(engine.blocked_queries, 1);
            expect_eq(engine.live_fetches, 0);

            let bad_gh = engine.queryJson(alloc, "github", "../etc/passwd", 1700000001) catch unreachable;
            defer bad_gh.deinit();
            expect_eq(containsStr(bad_gh.asSlice(), "\"error\":\"invalid_github_repo_target\""), true);

            let bad_v2ex = engine.queryJson(alloc, "v2ex", "invalid-topic", 1700000002) catch unreachable;
            defer bad_v2ex.deinit();
            expect_eq(containsStr(bad_v2ex.asSlice(), "\"error\":\"invalid_v2ex_target\""), true);

            let bad_ch = engine.queryJson(alloc, "unknown_ch", "foo", 1700000003) catch unreachable;
            defer bad_ch.deinit();
            expect_eq(containsStr(bad_ch.asSlice(), "\"error\":\"unsupported_channel\""), true);
            expect_eq(engine.live_fetches, 0);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. @agent/reach: CAP_REACH_PROXY_URL and CAPFLOW_PROXY_URL proxy precedence and validation", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        const alloc = gpa.allocator();
        {
            unsafe {
                * = unsetenv("CAP_REACH_PROXY_URL");
                * = unsetenv("CAPFLOW_PROXY_URL");
            }
            let buf: [512]u8 = [0; 512];
            expect_eq(reach.isProxyConfigured(), false);
            expect_eq(reach.readProxyEnv(&buf), 0);

            let engine = reach.ReachEngine.init(alloc);
            defer engine.deinit();

            let c0 = engine.channelsJson(alloc) catch unreachable;
            defer c0.deinit();
            expect_eq(containsStr(c0.asSlice(), "\"proxy_configured\":false"), true);

            // Fallback to CAPFLOW_PROXY_URL
            unsafe {
                * = setenv("CAPFLOW_PROXY_URL", "http://127.0.0.1:7890", 1);
            }
            expect_eq(reach.isProxyConfigured(), true);
            const n1 = reach.readProxyEnv(&buf);
            expect_eq(std.mem.eql(u8, buf[0..n1], "http://127.0.0.1:7890"), true);

            let c1 = engine.channelsJson(alloc) catch unreachable;
            defer c1.deinit();
            expect_eq(containsStr(c1.asSlice(), "\"proxy_configured\":true"), true);

            // CAP_REACH_PROXY_URL takes precedence over CAPFLOW_PROXY_URL
            unsafe {
                * = setenv("CAP_REACH_PROXY_URL", "socks5h://127.0.0.1:1080", 1);
            }
            const n2 = reach.readProxyEnv(&buf);
            expect_eq(std.mem.eql(u8, buf[0..n2], "socks5h://127.0.0.1:1080"), true);

            // Whitespace / control char in CAP_REACH_PROXY_URL rejected -> falls back to CAPFLOW_PROXY_URL
            unsafe {
                * = setenv("CAP_REACH_PROXY_URL", "http://bad proxy:8080", 1);
            }
            const n3 = reach.readProxyEnv(&buf);
            expect_eq(std.mem.eql(u8, buf[0..n3], "http://127.0.0.1:7890"), true);

            // Cleanup env vars
            unsafe {
                * = unsetenv("CAP_REACH_PROXY_URL");
                * = unsetenv("CAPFLOW_PROXY_URL");
            }
            expect_eq(reach.isProxyConfigured(), false);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. @agent/reach: SHA-256 hex, 24h bounded shared cache, TTL expiry, eviction & 15-channel catalog", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        const alloc = gpa.allocator();
        {
            // Verify RFC SHA-256 test vectors
            let h_empty = reach.sha256Hex(alloc, "") catch unreachable;
            defer h_empty.deinit();
            expect_eq(
                std.mem.eql(u8, h_empty.asSlice(), "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855"),
                true,
            );
            let h_abc = reach.sha256Hex(alloc, "abc") catch unreachable;
            defer h_abc.deinit();
            expect_eq(
                std.mem.eql(u8, h_abc.asSlice(), "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"),
                true,
            );

            let engine = reach.ReachEngine.init(alloc);
            defer engine.deinit();

            const t0: i64 = 1770000000;
            const v2ex_cached_payload =
                "{\"ok\":true,\"channel\":\"v2ex\",\"target\":\"hot\",\"cached\":true,\"elapsed_ms\":0,\"items\":[{\"title\":\"CP Engine\"}]}";
            const gh_cached_payload =
                "{\"ok\":true,\"channel\":\"github\",\"target\":\"google-research/harness2\",\"cached\":true,\"elapsed_ms\":0,\"items\":[]}";

            engine.putCache("v2ex:hot", v2ex_cached_payload, t0) catch unreachable;
            engine.putCache("github:google-research/harness2", gh_cached_payload, t0 + 10) catch unreachable;
            expect_eq(engine.cacheCount(), 2);

            // Offline cache hits via queryJson (zero network I/O)
            let v2ex_hit = engine.queryJson(alloc, "auto", "v2ex hot", t0 + 3600) catch unreachable;
            defer v2ex_hit.deinit();
            expect_eq(containsStr(v2ex_hit.asSlice(), "\"cached\":true"), true);
            expect_eq(containsStr(v2ex_hit.asSlice(), "CP Engine"), true);

            let gh_hit = engine.queryJson(alloc, "github", "https://github.com/google-research/harness2", t0 + reach.CACHE_TTL_SEC - 100) catch unreachable;
            defer gh_hit.deinit();
            expect_eq(containsStr(gh_hit.asSlice(), "\"cached\":true"), true);
            expect_eq(containsStr(gh_hit.asSlice(), "google-research/harness2"), true);
            expect_eq(engine.cache_hits, 2);
            expect_eq(engine.live_fetches, 0);

            // TTL expiry check at t0 + CACHE_TTL_SEC
            const expired = engine.getCachedJson(alloc, "v2ex:hot", t0 + reach.CACHE_TTL_SEC) catch unreachable;
            expect_eq(expired == null, true);

            // Bounded eviction check at MAX_CACHE_ENTRIES (64)
            let idx: usize = 0;
            while (idx < reach.MAX_CACHE_ENTRIES) : (idx += 1) {
                let kbuf: [32]u8 = [0; 32];
                const kstr = std.fmt.bufPrint(&kbuf, "web:https://ex{d}.com", .{idx}) catch unreachable;
                engine.putCache(kstr, "{\"ok\":true,\"cached\":true}", t0 + 100 + (idx as i64)) catch unreachable;
            }
            expect_eq(engine.cacheCount(), reach.MAX_CACHE_ENTRIES);
            // Oldest entry ("v2ex:hot" at t0) was evicted
            const evicted = engine.getCachedJson(alloc, "v2ex:hot", t0 + 200) catch unreachable;
            expect_eq(evicted == null, true);
            // Newest entry is still present
            let newest = (engine.getCachedJson(alloc, "web:https://ex63.com", t0 + 200) catch unreachable).?;
            defer newest.deinit();
            expect_eq(containsStr(newest.asSlice(), "\"cached\":true"), true);

            // 15-channel catalog & telemetry JSON verification
            let ch_json = engine.channelsJson(alloc) catch unreachable;
            defer ch_json.deinit();
            const ch_s = ch_json.asSlice();
            expect_eq(containsStr(ch_s, "\"cache_ttl_sec\":86400"), true);
            expect_eq(containsStr(ch_s, "\"cache_entries\":64"), true);
            expect_eq(containsStr(ch_s, "\"id\":\"github\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"v2ex\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"hackernews\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"web\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"bilibili\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"youtube\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"xiaoyuzhou\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"xueqiu\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"reddit\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"xiaohongshu\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"boss\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"twitter\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"linkedin\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"instagram\""), true);
            expect_eq(containsStr(ch_s, "\"id\":\"facebook\""), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. @agent/reach: 4 media & finance channels (Bilibili, YouTube, Xiaoyuzhou, Xueqiu)", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        const alloc = gpa.allocator();
        {
            // Classification & auto-detection
            expect_eq(reach.isMediaChannel("bilibili"), true);
            expect_eq(reach.isMediaChannel("youtube"), true);
            expect_eq(reach.isMediaChannel("xiaoyuzhou"), true);
            expect_eq(reach.isMediaChannel("xueqiu"), true);
            expect_eq(reach.isMediaChannel("github"), false);
            expect_eq(std.mem.eql(u8, reach.detectMediaChannelFromTarget("https://www.bilibili.com/video/BV1GJ411x7h7"), "bilibili"), true);
            expect_eq(std.mem.eql(u8, reach.detectMediaChannelFromTarget("https://youtu.be/dQw4w9WgXcQ"), "youtube"), true);
            expect_eq(std.mem.eql(u8, reach.detectMediaChannelFromTarget("https://www.xiaoyuzhoufm.com/episode/65e1a2b3c4d5e6f7a8b9c0d1"), "xiaoyuzhou"), true);
            expect_eq(std.mem.eql(u8, reach.detectMediaChannelFromTarget("https://xueqiu.com/S/NVDA"), "xueqiu"), true);

            // Target normalizers
            expect_eq(std.mem.eql(u8, reach.extractBvid("BV1xx411c7mD"), "BV1xx411c7mD"), true);
            expect_eq(std.mem.eql(u8, reach.extractBvid("https://www.bilibili.com/video/BV1GJ411x7h7/?p=1"), "BV1GJ411x7h7"), true);
            expect_eq(reach.extractBvid("hot").len, 0);

            expect_eq(std.mem.eql(u8, reach.extractYoutubeId("dQw4w9WgXcQ"), "dQw4w9WgXcQ"), true);
            expect_eq(std.mem.eql(u8, reach.extractYoutubeId("https://www.youtube.com/watch?v=dQw4w9WgXcQ&t=42s"), "dQw4w9WgXcQ"), true);
            expect_eq(std.mem.eql(u8, reach.extractYoutubeId("https://www.youtube.com/shorts/abcDEF12_-9"), "abcDEF12_-9"), true);
            expect_eq(reach.extractYoutubeId("dQw4w9WgXc;rm").len, 0);

            expect_eq(std.mem.eql(u8, reach.extractXiaoyuzhouId("65e1a2b3c4d5e6f7a8b9c0d1"), "65e1a2b3c4d5e6f7a8b9c0d1"), true);
            expect_eq(reach.extractXiaoyuzhouId("https://www.xiaoyuzhoufm.com/episode/bad;id").len, 0);

            let s1 = reach.normalizeXueqiuSymbol(alloc, "nvda") catch unreachable;
            defer s1.deinit();
            expect_eq(std.mem.eql(u8, s1.asSlice(), "NVDA"), true);
            let s2 = reach.normalizeXueqiuSymbol(alloc, "https://xueqiu.com/S/SZ000001?from=web") catch unreachable;
            defer s2.deinit();
            expect_eq(std.mem.eql(u8, s2.asSlice(), "SZ000001"), true);
            let s_bad = reach.normalizeXueqiuSymbol(alloc, "NVDA;cat /etc/passwd") catch unreachable;
            defer s_bad.deinit();
            expect_eq(s_bad.length(), 0);

            // Fixture parsers
            const bili_pop_fix =
                "{\"code\":0,\"data\":{\"list\":[" ++
                "{\"title\":\"CapFlow Demo Video\",\"bvid\":\"BV1xx411c7mD\",\"desc\":\"Fast native runtime\",\"owner\":{\"name\":\"CapDuxLab\"},\"stat\":{\"view\":123456}}" ++
                "]}}";
            let bp = reach.parseBilibiliPopularJson(alloc, "hot", "https://api.bilibili.com/x/web-interface/popular?ps=8&pn=1", bili_pop_fix, 15) catch unreachable;
            defer bp.deinit();
            expect_eq(containsStr(bp.asSlice(), "\"ok\":true"), true);
            expect_eq(containsStr(bp.asSlice(), "BV1xx411c7mD"), true);
            expect_eq(containsStr(bp.asSlice(), "CapDuxLab"), true);

            const bili_view_fix =
                "{\"code\":0,\"data\":{\"title\":\"Single Video Title\",\"bvid\":\"BV1xx411c7mD\",\"desc\":\"Detailed summary\",\"owner\":{\"name\":\"AuthorA\"},\"stat\":{\"view\":5555,\"like\":321}}}";
            let bv = reach.parseBilibiliViewJson(alloc, "BV1xx411c7mD", "https://api.bilibili.com/x/web-interface/view?bvid=BV1xx411c7mD", bili_view_fix, 12) catch unreachable;
            defer bv.deinit();
            expect_eq(containsStr(bv.asSlice(), "\"ok\":true"), true);
            expect_eq(containsStr(bv.asSlice(), "Likes: 321"), true);

            const yt_fix =
                "{\"title\":\"Rick Astley - Never Gonna Give You Up\",\"author_name\":\"Rick Astley\",\"author_url\":\"https://www.youtube.com/@RickAstleyYT\",\"thumbnail_url\":\"https://i.ytimg.com/vi/dQw4w9WgXcQ/hqdefault.jpg\"}";
            let yt = reach.parseYoutubeOembedJson(alloc, "dQw4w9WgXcQ", "dQw4w9WgXcQ", "https://www.youtube.com/oembed?url=https://www.youtube.com/watch?v=dQw4w9WgXcQ&format=json", yt_fix, 20) catch unreachable;
            defer yt.deinit();
            expect_eq(containsStr(yt.asSlice(), "\"ok\":true"), true);
            expect_eq(containsStr(yt.asSlice(), "Rick Astley"), true);

            const xyz_fix =
                "<html><head><title>AI Systems Podcast &amp; Notes</title>" ++
                "<meta property=\"og:description\" content=\"Deep dive into native agents\"/>" ++
                "<meta property=\"og:audio\" content=\"https://media.xyzcdn.net/ep123.m4a\"/>" ++
                "</head><body></body></html>";
            let xyz = reach.parseXiaoyuzhouHtml(alloc, "65e1a2b3c4d5e6f7a8b9c0d1", "65e1a2b3c4d5e6f7a8b9c0d1", "https://www.xiaoyuzhoufm.com/episode/65e1a2b3c4d5e6f7a8b9c0d1", xyz_fix, 18) catch unreachable;
            defer xyz.deinit();
            expect_eq(containsStr(xyz.asSlice(), "\"ok\":true"), true);
            expect_eq(containsStr(xyz.asSlice(), "AI Systems Podcast & Notes"), true);
            expect_eq(containsStr(xyz.asSlice(), "https://media.xyzcdn.net/ep123.m4a"), true);

            const xq_pub_fix =
                "<html><head><title>NVDA Quote</title><meta name=\"description\" content=\"NVDA summary\"/></head><body>Body</body></html>";
            let xq_pub = reach.parseXueqiuHtml(alloc, "NVDA", "NVDA", "https://xueqiu.com/S/NVDA", xq_pub_fix, 22) catch unreachable;
            defer xq_pub.deinit();
            expect_eq(containsStr(xq_pub.asSlice(), "\"ok\":true"), true);
            expect_eq(containsStr(xq_pub.asSlice(), "Symbol: NVDA"), true);

            const xq_gate_fix =
                "<html><head><title>安全验证</title></head><body><script>var acw_sc__v2='challenge';</script></body></html>";
            let xq_gate = reach.parseXueqiuHtml(alloc, "NVDA", "NVDA", "https://xueqiu.com/S/NVDA", xq_gate_fix, 10) catch unreachable;
            defer xq_gate.deinit();
            expect_eq(containsStr(xq_gate.asSlice(), "\"ok\":false"), true);
            expect_eq(containsStr(xq_gate.asSlice(), "\"requires_human_login\":true"), true);

            // Offline dispatch validation (zero network)
            let bad_ch = reach.dispatchMediaChannelJson(alloc, "unknown_media", "test") catch unreachable;
            defer bad_ch.deinit();
            expect_eq(containsStr(bad_ch.asSlice(), "\"error\":\"unsupported_media_channel\""), true);

            let bad_bili = reach.dispatchMediaChannelJson(alloc, "bilibili", "not-a-bv") catch unreachable;
            defer bad_bili.deinit();
            expect_eq(containsStr(bad_bili.asSlice(), "\"error\":\"invalid_bilibili_target\""), true);

            let bad_yt = reach.dispatchMediaChannelJson(alloc, "youtube", "bad;id") catch unreachable;
            defer bad_yt.deinit();
            expect_eq(containsStr(bad_yt.asSlice(), "\"error\":\"invalid_youtube_target\""), true);

            let bad_xyz = reach.dispatchMediaChannelJson(alloc, "xiaoyuzhou", "tiny") catch unreachable;
            defer bad_xyz.deinit();
            expect_eq(containsStr(bad_xyz.asSlice(), "\"error\":\"invalid_xiaoyuzhou_target\""), true);

            let bad_xq = reach.dispatchMediaChannelJson(alloc, "xueqiu", "BAD;SYM") catch unreachable;
            defer bad_xq.deinit();
            expect_eq(containsStr(bad_xq.asSlice(), "\"error\":\"invalid_xueqiu_symbol\""), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("5. @agent/reach: 7 social & job channels (canonical URLs, Reddit parser, compliance-first zero-bypass)", () => {
        let gpa: std.heap.DebugAllocator(.{}) = .init;
        const alloc = gpa.allocator();
        {
            // Platform classification & domain boundary safety
            expect_eq(reach.isSocialChannel("xiaohongshu"), true);
            expect_eq(reach.isSocialChannel("boss"), true);
            expect_eq(reach.isSocialChannel("reddit"), true);
            expect_eq(reach.isSocialChannel("twitter"), true);
            expect_eq(reach.isSocialChannel("linkedin"), true);
            expect_eq(reach.isSocialChannel("instagram"), true);
            expect_eq(reach.isSocialChannel("facebook"), true);
            expect_eq(reach.isSocialChannel("github"), false);

            expect_eq(std.mem.eql(u8, reach.detectSocialChannelFromTarget("https://www.xiaohongshu.com/explore/123"), "xiaohongshu"), true);
            expect_eq(std.mem.eql(u8, reach.detectSocialChannelFromTarget("https://www.zhipin.com/web/geek/job?query=AI"), "boss"), true);
            expect_eq(std.mem.eql(u8, reach.detectSocialChannelFromTarget("r/LocalLLaMA"), "reddit"), true);
            expect_eq(std.mem.eql(u8, reach.detectSocialChannelFromTarget("https://x.com/deepseek_ai"), "twitter"), true);
            expect_eq(std.mem.eql(u8, reach.detectSocialChannelFromTarget("https://www.linkedin.com/in/satyanadella"), "linkedin"), true);
            expect_eq(std.mem.eql(u8, reach.detectSocialChannelFromTarget("https://www.instagram.com/natgeo/"), "instagram"), true);
            expect_eq(std.mem.eql(u8, reach.detectSocialChannelFromTarget("https://fb.com/Meta"), "facebook"), true);
            expect_eq(reach.detectSocialChannelFromTarget("https://www.v2ex.com/t/100000").len, 0);

            // Canonical URL builders
            let u_r = reach.buildCanonicalSocialUrl(alloc, "reddit", "r/LocalLLaMA") catch unreachable;
            defer u_r.deinit();
            expect_eq(std.mem.eql(u8, u_r.asSlice(), "https://www.reddit.com/r/LocalLLaMA"), true);

            let u_x = reach.buildCanonicalSocialUrl(alloc, "twitter", "@deepseek_ai") catch unreachable;
            defer u_x.deinit();
            expect_eq(std.mem.eql(u8, u_x.asSlice(), "https://x.com/deepseek_ai"), true);

            let u_xhs = reach.buildCanonicalSocialUrl(alloc, "xiaohongshu", "AI智能体") catch unreachable;
            defer u_xhs.deinit();
            expect_eq(containsStr(u_xhs.asSlice(), "https://www.xiaohongshu.com/search_result?keyword=AI%"), true);

            let u_boss = reach.buildCanonicalSocialUrl(alloc, "boss", "Rust 架构师") catch unreachable;
            defer u_boss.deinit();
            expect_eq(containsStr(u_boss.asSlice(), "https://www.zhipin.com/web/geek/job?query=Rust%20%"), true);

            // Reddit listing fixture parser
            const reddit_fix =
                "{\"kind\":\"Listing\",\"data\":{\"children\":[" ++
                "{\"kind\":\"t3\",\"data\":{\"title\":\"Local 70B quantization benchmark\",\"score\":1428,\"num_comments\":219,\"permalink\":\"/r/LocalLLaMA/comments/abc123/local_70b/\",\"selftext\":\"Measured 42 tok/s on dual GPU.\"}}" ++
                "]}}";
            let rout = reach.parseRedditListingJson(alloc, "r/LocalLLaMA", "https://www.reddit.com/r/LocalLLaMA/hot.json?limit=6", reddit_fix, 17) catch unreachable;
            defer rout.deinit();
            expect_eq(containsStr(rout.asSlice(), "\"ok\":true"), true);
            expect_eq(containsStr(rout.asSlice(), "score=1428 comments=219"), true);
            expect_eq(containsStr(rout.asSlice(), "Local 70B quantization benchmark"), true);

            // Compliance-first requires_human_login across all 6 login-walled platforms + Reddit search (zero network)
            const cases: [7][2]string = [
                ["xiaohongshu", "大模型工作流"],
                ["boss", "系统架构师"],
                ["twitter", "@deepseek_ai"],
                ["linkedin", "@satyanadella"],
                ["instagram", "@natgeo"],
                ["facebook", "@Meta"],
                ["reddit", "multi word search"],
            ];
            let i: usize = 0;
            while (i < cases.len) : (i += 1) {
                let resp = reach.dispatchSocialChannelJson(alloc, cases[i][0], cases[i][1], "") catch unreachable;
                defer resp.deinit();
                expect_eq(containsStr(resp.asSlice(), "\"ok\":false"), true);
                expect_eq(containsStr(resp.asSlice(), "\"requires_human_login\":true"), true);
                expect_eq(containsStr(resp.asSlice(), "\"error\":\"requires_human_login\""), true);
                expect_eq(containsStr(resp.asSlice(), reach.HUMAN_LOGIN_HINT), true);
            }

            // SSRF block & cookie non-echoing hygiene
            let blocked = reach.dispatchSocialChannelJson(alloc, "twitter", "https://127.0.0.1/secret", "sid=supersecret") catch unreachable;
            defer blocked.deinit();
            expect_eq(containsStr(blocked.asSlice(), "\"error\":\"blocked_unsafe_url\""), true);
            expect_eq(containsStr(blocked.asSlice(), "supersecret"), false);

            let bad_ck = reach.dispatchSocialChannelJson(alloc, "twitter", "@deepseek_ai", "sid=bad\r\nX-Inject: 1") catch unreachable;
            defer bad_ck.deinit();
            expect_eq(containsStr(bad_ck.asSlice(), "\"error\":\"invalid_cookie_header\""), true);
            expect_eq(containsStr(bad_ck.asSlice(), "X-Inject"), false);

            let bad_soc = reach.dispatchSocialChannelJson(alloc, "unknown_social", "foo", "") catch unreachable;
            defer bad_soc.deinit();
            expect_eq(containsStr(bad_soc.asSlice(), "\"error\":\"unsupported_social_channel\""), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    std.debug.print("ALL @agent/reach TESTS PASSED (0 LEAKS)\n", .{});
}
