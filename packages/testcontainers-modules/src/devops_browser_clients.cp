// DevOps, Registry, Service Discovery, and WebDriver API helpers (Consul, Registry v2, Selenium, Gitea).

const std = @import("std");
import { SeleniumBrowser } from "./devops_git.cp";

/// HashiCorp Consul KV and Service Registration HTTP API helpers.
pub struct ConsulAdmin {
    pub static fn kvUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, key: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/v1/kv/{s}", .{ host, port, key });
    }

    pub static fn registerServiceJson(alloc: std.mem.Allocator, id: []const u8, name: []const u8, address: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"ID\":\"{s}\",\"Name\":\"{s}\",\"Address\":\"{s}\",\"Port\":{d}}}",
            .{ id, name, address, port },
        );
    }
}

/// CNCF Distribution Docker Registry v2 HTTP API URL builders.
pub struct RegistryV2Admin {
    pub static fn catalogUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/v2/_catalog", .{ host, port });
    }

    pub static fn tagsListUrl(alloc: std.mem.Allocator, host: []const u8, port: u16, repo: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/v2/{s}/tags/list", .{ host, port, repo });
    }

    pub static fn imageRef(alloc: std.mem.Allocator, host: []const u8, port: u16, repo: []const u8, tag: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s}:{d}/{s}:{s}", .{ host, port, repo, tag });
    }
}

/// Selenium W3C WebDriver session request JSON builders.
pub struct SeleniumAdmin {
    pub static fn webdriverUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}/wd/hub", .{ host, port });
    }

    pub static fn newSessionCapabilitiesJson(alloc: std.mem.Allocator, browser: SeleniumBrowser, headless: bool): ([]u8)! {
        const bname: []const u8 = switch (browser) {
            .Chrome => "chrome",
            .Firefox => "firefox",
            .Edge => "MicrosoftEdge",
        };
        if (browser == .Chrome && headless) {
            return std.fmt.allocPrint(
                alloc,
                "{{\"capabilities\":{{\"alwaysMatch\":{{\"browserName\":\"{s}\",\"goog:chromeOptions\":{{\"args\":[\"--headless=new\",\"--no-sandbox\"]}}}}}}}}",
                .{bname},
            );
        }
        return std.fmt.allocPrint(
            alloc,
            "{{\"capabilities\":{{\"alwaysMatch\":{{\"browserName\":\"{s}\"}}}}}}",
            .{bname},
        );
    }
}

/// Gitea Organization & Webhook REST API JSON payload helpers.
pub struct GiteaApiHelper {
    pub static fn createOrgJson(alloc: std.mem.Allocator, username: []const u8, full_name: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{{\"username\":\"{s}\",\"full_name\":\"{s}\"}}", .{ username, full_name });
    }

    pub static fn createWebhookJson(alloc: std.mem.Allocator, target_url: []const u8, secret: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"type\":\"gitea\",\"active\":true,\"events\":[\"push\"],\"config\":{{\"url\":\"{s}\",\"content_type\":\"json\",\"secret\":\"{s}\"}}}}",
            .{ target_url, secret },
        );
    }
}
