// Built-in test & utility container image presets (HelloWorld, Alpine, Busybox, Nginx, HttpBin).

const std = @import("std");
import { ContainerPort } from "./ports.cp";
import { WaitFor, HttpWaitStrategy } from "./wait.cp";
import { ContainerRequest } from "./image.cp";

/// Preset for `testcontainers/helloworld:1.3.0` (mirrors `HelloWorld` in src/core/containers/async_container.rs).
pub struct HelloWorldImage {
    tag: []const u8 = "1.3.0",

    pub static fn init(): HelloWorldImage { return HelloWorldImage{}; }
    pub static fn withTag(tag: []const u8): HelloWorldImage { return HelloWorldImage{ tag: tag }; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "testcontainers/helloworld", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(8080))?;
        req.addExposedPort(alloc, ContainerPort.tcp(8081))?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Ready, listening on 8080 and 8081")?)?;
        return req;
    }
}

/// Minimal `alpine:3.20` utility container preset with custom shell command.
pub struct AlpineImage {
    tag: []const u8 = "3.20",
    shell_cmd: []const u8 = "sleep infinity",

    pub static fn init(): AlpineImage { return AlpineImage{}; }
    pub static fn withCommand(cmd: []const u8): AlpineImage {
        return AlpineImage{ shell_cmd: cmd };
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "alpine", _.tag)?;
        errdefer req.deinit(alloc);
        req.addCmdArg(alloc, "sh")?;
        req.addCmdArg(alloc, "-c")?;
        req.addCmdArg(alloc, _.shell_cmd)?;
        return req;
    }
}

/// Minimal `busybox:1.36` utility container preset.
pub struct BusyboxImage {
    tag: []const u8 = "1.36",
    args: []const []const u8 = [],

    pub static fn init(): BusyboxImage { return BusyboxImage{}; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "busybox", _.tag)?;
        errdefer req.deinit(alloc);
        if (_.args.len == 0) {
            req.addCmdArg(alloc, "sleep")?;
            req.addCmdArg(alloc, "3600")?;
        } else {
            req.setCmd(alloc, _.args)?;
        }
        return req;
    }
}

/// Lightweight `nginx:1.27-alpine` HTTP test server preset with HTTP 200 readiness wait.
pub struct NginxImage {
    tag: []const u8 = "1.27-alpine",
    port: u16 = 80,

    pub static fn init(): NginxImage { return NginxImage{}; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "nginx", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(_.port))?;
        let http_wait = HttpWaitStrategy.init(alloc, "/")?;
        * = http_wait.withPort(ContainerPort.tcp(_.port)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(http_wait))?;
        return req;
    }
}

/// `kennethreitz/httpbin` HTTP echo/inspection server preset.
pub struct HttpBinImage {
    tag: []const u8 = "latest",

    pub static fn init(): HttpBinImage { return HttpBinImage{}; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, "kennethreitz/httpbin", _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(80))?;
        let http_wait = HttpWaitStrategy.init(alloc, "/status/200")?;
        * = http_wait.withPort(ContainerPort.tcp(80)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(http_wait))?;
        return req;
    }
}
