// DevOps, Git, Registry, Service Discovery, and Browser modules: Gitea, CncfDistribution, Consul, Selenium.

const std = @import("std");
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest,
} from "../../testcontainers/src/index.cp";

// === Gitea (src/gitea/mod.rs) ===
pub const GITEA_IMAGE: []const u8 = "gitea/gitea";
pub const GITEA_TAG: []const u8 = "1.22.6";
pub const GITEA_HTTP_PORT: u16 = 3000;
pub const GITEA_SSH_PORT: u16 = 22;

pub struct Gitea {
    tag: []const u8 = GITEA_TAG,
    admin_user: []const u8 = "gitea_admin",
    admin_password: []const u8 = "gitea_password",
    admin_email: []const u8 = "admin@example.com",
    disable_registration: bool = false,

    pub static fn init(): Gitea { return Gitea{}; }
    pub fn withTag(*_, tag: []const u8): *Gitea { _.tag = tag; return _; }
    pub fn withAdminAccount(*_, user: []const u8, pass: []const u8, email: []const u8): *Gitea {
        _.admin_user = user;
        _.admin_password = pass;
        _.admin_email = email;
        return _;
    }
    pub fn withDisableRegistration(*_, disable: bool): *Gitea { _.disable_registration = disable; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, GITEA_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(GITEA_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(GITEA_SSH_PORT))?;
        req.addEnvVar(alloc, "GITEA__security__INSTALL_LOCK", "true")?;
        req.addEnvVar(alloc, "GITEA__service__DISABLE_REGISTRATION", if (_.disable_registration) "true" else "false")?;
        let hw = HttpWaitStrategy.init(alloc, "/api/healthz")?;
        * = hw.withPort(ContainerPort.tcp(GITEA_HTTP_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

// === CNCF Distribution / Docker Registry (src/cncf_distribution/mod.rs) ===
pub const REGISTRY_IMAGE: []const u8 = "registry";
pub const REGISTRY_TAG: []const u8 = "2";
pub const REGISTRY_PORT: u16 = 5000;

pub struct CncfDistribution {
    tag: []const u8 = REGISTRY_TAG,
    enable_delete: bool = true,

    pub static fn init(): CncfDistribution { return CncfDistribution{}; }
    pub fn withTag(*_, tag: []const u8): *CncfDistribution { _.tag = tag; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, REGISTRY_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(REGISTRY_PORT))?;
        req.addEnvVar(alloc, "REGISTRY_STORAGE_DELETE_ENABLED", if (_.enable_delete) "true" else "false")?;
        let hw = HttpWaitStrategy.init(alloc, "/v2/")?;
        * = hw.withPort(ContainerPort.tcp(REGISTRY_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

// === HashiCorp Consul (src/consul/mod.rs) ===
pub const CONSUL_IMAGE: []const u8 = "hashicorp/consul";
pub const CONSUL_TAG: []const u8 = "1.19";
pub const CONSUL_HTTP_PORT: u16 = 8500;
pub const CONSUL_DNS_PORT: u16 = 8600;

pub struct Consul {
    tag: []const u8 = CONSUL_TAG,
    local_config: ([]const u8)? = null,

    pub static fn init(): Consul { return Consul{}; }
    pub fn withTag(*_, tag: []const u8): *Consul { _.tag = tag; return _; }
    pub fn withLocalConfig(*_, json: []const u8): *Consul { _.local_config = json; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, CONSUL_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(CONSUL_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.udp(CONSUL_DNS_PORT))?;
        if (cfg := _.local_config) req.addEnvVar(alloc, "CONSUL_LOCAL_CONFIG", cfg)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "agent: Synced node info")?)?;
        return req;
    }
}

// === Selenium Standalone Browser (src/selenium/mod.rs) ===
pub const SELENIUM_WEBDRIVER_PORT: u16 = 4444;
pub const SELENIUM_VNC_PORT: u16 = 7900;

pub enum SeleniumBrowser: u8 {
    Chrome,
    Firefox,
    Edge,

    pub fn imageName(): []const u8 {
        return switch (_) {
            .Chrome => "selenium/standalone-chrome",
            .Firefox => "selenium/standalone-firefox",
            .Edge => "selenium/standalone-edge",
        };
    }
}

pub struct Selenium {
    browser: SeleniumBrowser = .Chrome,
    tag: []const u8 = "4.27.0",
    shm_size: u64 = 2 * 1024 * 1024 * 1024,

    pub static fn chrome(): Selenium { return Selenium{ browser: .Chrome }; }
    pub static fn firefox(): Selenium { return Selenium{ browser: .Firefox }; }
    pub static fn edge(): Selenium { return Selenium{ browser: .Edge }; }
    pub fn withTag(*_, tag: []const u8): *Selenium { _.tag = tag; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, _.browser.imageName(), _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(SELENIUM_WEBDRIVER_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(SELENIUM_VNC_PORT))?;
        * = req.withShmSize(_.shm_size);
        let hw = HttpWaitStrategy.init(alloc, "/wd/hub/status")?;
        * = hw.withPort(ContainerPort.tcp(SELENIUM_WEBDRIVER_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}
