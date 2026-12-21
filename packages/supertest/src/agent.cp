// Supertest factory and stateful TestAgent with persistent cookies, host, and default headers.
import { eqIgnoreCase } from "cap:ascii";
const std = @import("std");
import { HttpMethod, AppHandler, HeaderEntry } from "./types.cp";
import { CookieJar } from "./cookies.cp";
import { Test } from "./test_builder.cp";

pub struct SupertestOptions {
    http2: bool = false,
}

/// Stateless request factory bound to an AppHandler (equivalent to `request(app)`).
pub struct Supertest {
    allocator: std.mem.Allocator,
    handler: AppHandler,
    handler_ctx: usize = 0,
    options: SupertestOptions = SupertestOptions{},

    pub static fn init(allocator: std.mem.Allocator, handler: AppHandler, ctx: usize): Supertest {
        return Supertest{
            .allocator = allocator,
            .handler = handler,
            .handler_ctx = ctx,
            .options = SupertestOptions{},
        };
    }

    pub static fn initWithOptions(
        allocator: std.mem.Allocator,
        handler: AppHandler,
        ctx: usize,
        opts: SupertestOptions,
    ): Supertest {
        return Supertest{
            .allocator = allocator,
            .handler = handler,
            .handler_ctx = ctx,
            .options = opts,
        };
    }

    fn makeTest(method: HttpMethod, url: []const u8): !Test {
        let t = try Test.init(_.allocator, _.handler, _.handler_ctx, method, url);
        if (_.options.http2) {
            * = t.http2();
        }
        return t;
    }

    pub fn get(url: []const u8): !Test {
        return _.makeTest(HttpMethod.GET, url);
    }

    pub fn post(url: []const u8): !Test {
        return _.makeTest(HttpMethod.POST, url);
    }

    pub fn put(url: []const u8): !Test {
        return _.makeTest(HttpMethod.PUT, url);
    }

    pub fn patch(url: []const u8): !Test {
        return _.makeTest(HttpMethod.PATCH, url);
    }

    pub fn del(url: []const u8): !Test {
        return _.makeTest(HttpMethod.DELETE, url);
    }

    pub fn delete(url: []const u8): !Test {
        return _.makeTest(HttpMethod.DELETE, url);
    }

    pub fn head(url: []const u8): !Test {
        return _.makeTest(HttpMethod.HEAD, url);
    }

    pub fn optionsReq(url: []const u8): !Test {
        return _.makeTest(HttpMethod.OPTIONS, url);
    }

    pub fn trace(url: []const u8): !Test {
        return _.makeTest(HttpMethod.TRACE, url);
    }
}

/// Stateful TestAgent that persists cookies, host header, and default headers across requests.
pub struct TestAgent {
    allocator: std.mem.Allocator,
    handler: AppHandler,
    handler_ctx: usize = 0,
    options: SupertestOptions = SupertestOptions{},
    jar: CookieJar,
    host_header: ([]u8)? = null,
    default_headers: std.ArrayListUnmanaged(HeaderEntry) = .empty,

    pub static fn init(allocator: std.mem.Allocator, handler: AppHandler, ctx: usize): TestAgent {
        return TestAgent{
            .allocator = allocator,
            .handler = handler,
            .handler_ctx = ctx,
            .options = SupertestOptions{},
            .jar = CookieJar.init(allocator),
            .host_header = null,
            .default_headers = .empty,
        };
    }

    pub fn deinit(*_) {
        _.jar.deinit();
        if (h := _.host_header) unsafe { _.allocator.free(h); }
        for (hdr of _.default_headers.items) {
            unsafe { _.allocator.free(hdr.name); }
            unsafe { _.allocator.free(hdr.value); }
        }
        _.default_headers.deinit(_.allocator);
    }

    pub fn host(*_, h: []const u8): !*TestAgent {
        if (old := _.host_header) unsafe { _.allocator.free(old); }
        _.host_header = try unsafe { _.allocator.dupe(u8, h) };
        return _;
    }

    pub fn setDefaultHeader(*_, name: []const u8, value: []const u8): !*TestAgent {
        for (i of 0.._.default_headers.items.len) {
            if (eqIgnoreCase(_.default_headers.items[i].name, name)) {
                unsafe { _.allocator.free(_.default_headers.items[i].value); }
                _.default_headers.items[i].value = try unsafe { _.allocator.dupe(u8, value) };
                return _;
            }
        }
        try _.default_headers.append(_.allocator, HeaderEntry{
            .name = try unsafe { _.allocator.dupe(u8, name) },
            .value = try unsafe { _.allocator.dupe(u8, value) },
        });
        return _;
    }

    fn build(*_, method: HttpMethod, url: []const u8): !Test {
        let t = try Test.init(_.allocator, _.handler, _.handler_ctx, method, url);
        errdefer t.deinit();
        if (_.options.http2) {
            * = t.http2();
        }
        if (h := _.host_header) {
            * = try t.set("Host", h);
        }
        for (hdr of _.default_headers.items) {
            * = try t.set(hdr.name, hdr.value);
        }
        t.attachCookieJar(&_.jar);
        return t;
    }

    pub fn get(*_, url: []const u8): !Test {
        return _.build(HttpMethod.GET, url);
    }

    pub fn post(*_, url: []const u8): !Test {
        return _.build(HttpMethod.POST, url);
    }

    pub fn put(*_, url: []const u8): !Test {
        return _.build(HttpMethod.PUT, url);
    }

    pub fn patch(*_, url: []const u8): !Test {
        return _.build(HttpMethod.PATCH, url);
    }

    pub fn del(*_, url: []const u8): !Test {
        return _.build(HttpMethod.DELETE, url);
    }

    pub fn delete(*_, url: []const u8): !Test {
        return _.build(HttpMethod.DELETE, url);
    }

    pub fn head(*_, url: []const u8): !Test {
        return _.build(HttpMethod.HEAD, url);
    }

    pub fn optionsReq(*_, url: []const u8): !Test {
        return _.build(HttpMethod.OPTIONS, url);
    }
}

pub fn request(allocator: std.mem.Allocator, handler: AppHandler, ctx: usize): Supertest {
    return Supertest.init(allocator, handler, ctx);
}

pub fn agent(allocator: std.mem.Allocator, handler: AppHandler, ctx: usize): TestAgent {
    return TestAgent.init(allocator, handler, ctx);
}
