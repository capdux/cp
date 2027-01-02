// Graph, Identity, Directory, and Secrets modules: Neo4j, OpenLDAP, Dex, Zitadel, HashiCorp Vault.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest, CopyToContainer,
} from "../../testcontainers/src/index.cp";

// === Neo4j (src/neo4j/mod.rs) ===
pub const NEO4J_IMAGE: []const u8 = "neo4j";
pub const NEO4J_TAG: []const u8 = "5.23-community";
pub const NEO4J_HTTP_PORT: u16 = 7474;
pub const NEO4J_BOLT_PORT: u16 = 7687;

pub struct Neo4j {
    tag: []const u8 = NEO4J_TAG,
    user: []const u8 = "neo4j",
    password: []const u8 = "neo4j_test_password",
    enterprise: bool = false,
    apoc_enabled: bool = false,

    pub static fn init(): Neo4j { return Neo4j{}; }
    pub fn withTag(*_, tag: []const u8): *Neo4j { _.tag = tag; return _; }
    pub fn withAuth(*_, user: []const u8, pass: []const u8): *Neo4j { _.user = user; _.password = pass; return _; }
    pub fn withEnterprise(*_, enabled: bool): *Neo4j { _.enterprise = enabled; return _; }
    pub fn withApoc(*_, enabled: bool): *Neo4j { _.apoc_enabled = enabled; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, NEO4J_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(NEO4J_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(NEO4J_BOLT_PORT))?;
        let auth_val = OwnedBytes.init(alloc);
        auth_val.appendFmt("{s}/{s}", .{ _.user, _.password })?;
        req.addEnvVar(alloc, "NEO4J_AUTH", auth_val.asSlice())?;
        if (_.enterprise) req.addEnvVar(alloc, "NEO4J_ACCEPT_LICENSE_AGREEMENT", "yes")?;
        if (_.apoc_enabled) req.addEnvVar(alloc, "NEO4J_PLUGINS", "[\"apoc\"]")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Bolt enabled on")?)?;
        return req;
    }

    pub fn boltUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "bolt://{s}:{d}", .{ host, mapped_port });
    }
}

// === OpenLDAP (src/openldap/mod.rs) ===
pub const OPENLDAP_IMAGE: []const u8 = "bitnamilegacy/openldap";
pub const OPENLDAP_TAG: []const u8 = "2.6.10";
pub const OPENLDAP_PORT: u16 = 1389;
pub const OPENLDAP_LDAPS_PORT: u16 = 1636;

pub struct OpenLDAP {
    tag: []const u8 = OPENLDAP_TAG,
    root_dn: []const u8 = "dc=example,dc=org",
    admin_username: []const u8 = "admin",
    admin_password: []const u8 = "adminpassword",
    users: ([]const u8)? = null,
    passwords: ([]const u8)? = null,
    custom_ldif: ([]const u8)? = null,

    pub static fn init(): OpenLDAP { return OpenLDAP{}; }
    pub fn withTag(*_, tag: []const u8): *OpenLDAP { _.tag = tag; return _; }
    pub fn withRootDn(*_, dn: []const u8): *OpenLDAP { _.root_dn = dn; return _; }
    pub fn withAdminCredentials(*_, user: []const u8, pass: []const u8): *OpenLDAP {
        _.admin_username = user;
        _.admin_password = pass;
        return _;
    }
    pub fn withUsers(*_, users: []const u8, passwords: []const u8): *OpenLDAP {
        _.users = users;
        _.passwords = passwords;
        return _;
    }
    pub fn withCustomLdif(*_, ldif: []const u8): *OpenLDAP { _.custom_ldif = ldif; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, OPENLDAP_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(OPENLDAP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(OPENLDAP_LDAPS_PORT))?;
        req.addEnvVar(alloc, "LDAP_ROOT", _.root_dn)?;
        req.addEnvVar(alloc, "LDAP_ADMIN_USERNAME", _.admin_username)?;
        req.addEnvVar(alloc, "LDAP_ADMIN_PASSWORD", _.admin_password)?;
        if (u := _.users) req.addEnvVar(alloc, "LDAP_USERS", u)?;
        if (p := _.passwords) req.addEnvVar(alloc, "LDAP_PASSWORDS", p)?;
        if (ldif := _.custom_ldif) {
            req.addCopyTo(alloc, CopyToContainer.fromData(alloc, ldif, "/ldifs/custom.ldif")?)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "slapd starting")?)?;
        return req;
    }
}

// === Dex OIDC Identity Provider (src/dex/mod.rs & config.rs) ===
pub const DEX_IMAGE: []const u8 = "dexidp/dex";
pub const DEX_TAG: []const u8 = "v2.41.1";
pub const DEX_HTTP_PORT: u16 = 5556;
pub const DEX_GRPC_PORT: u16 = 5557;

pub struct Dex {
    tag: []const u8 = DEX_TAG,
    issuer: []const u8 = "http://127.0.0.1:5556/dex",
    enable_password_db: bool = true,
    config_yaml: ([]const u8)? = null,

    pub static fn init(): Dex { return Dex{}; }
    pub fn withTag(*_, tag: []const u8): *Dex { _.tag = tag; return _; }
    pub fn withIssuer(*_, issuer: []const u8): *Dex { _.issuer = issuer; return _; }
    pub fn withConfigYaml(*_, yaml: []const u8): *Dex { _.config_yaml = yaml; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, DEX_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(DEX_HTTP_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(DEX_GRPC_PORT))?;
        if (cfg := _.config_yaml) {
            req.addCopyTo(alloc, CopyToContainer.fromData(alloc, cfg, "/etc/dex/config.yaml")?)?;
        }
        req.addCmdArg(alloc, "dex")?;
        req.addCmdArg(alloc, "serve")?;
        req.addCmdArg(alloc, "/etc/dex/config.yaml")?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "listening (http)")?)?;
        return req;
    }
}

// === Zitadel IAM (src/zitadel/mod.rs) ===
pub const ZITADEL_IMAGE: []const u8 = "ghcr.io/zitadel/zitadel";
pub const ZITADEL_TAG: []const u8 = "v3.0.0-rc.2";
pub const ZITADEL_PORT: u16 = 8080;

pub struct Zitadel {
    tag: []const u8 = ZITADEL_TAG,
    masterkey: []const u8 = "MasterkeyNeedsToHave32Characters",
    db_host: []const u8 = "postgres",

    pub static fn init(): Zitadel { return Zitadel{}; }
    pub fn withMasterkey(*_, key: []const u8): *Zitadel { _.masterkey = key; return _; }
    pub fn withDbHost(*_, host: []const u8): *Zitadel { _.db_host = host; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, ZITADEL_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(ZITADEL_PORT))?;
        req.addEnvVar(alloc, "ZITADEL_MASTERKEY", _.masterkey)?;
        req.addEnvVar(alloc, "ZITADEL_DATABASE_POSTGRES_HOST", _.db_host)?;
        req.addCmdArg(alloc, "start-from-init")?;
        let hw = HttpWaitStrategy.init(alloc, "/debug/ready")?;
        * = hw.withPort(ContainerPort.tcp(ZITADEL_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

// === HashiCorp Vault (src/hashicorp_vault/mod.rs) ===
pub const VAULT_IMAGE: []const u8 = "hashicorp/vault";
pub const VAULT_TAG: []const u8 = "1.18";
pub const VAULT_PORT: u16 = 8200;

pub struct HashicorpVault {
    tag: []const u8 = VAULT_TAG,
    root_token: []const u8 = "myroot",
    listen_addr: []const u8 = "0.0.0.0:8200",

    pub static fn init(): HashicorpVault { return HashicorpVault{}; }
    pub fn withTag(*_, tag: []const u8): *HashicorpVault { _.tag = tag; return _; }
    pub fn withRootToken(*_, token: []const u8): *HashicorpVault { _.root_token = token; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, VAULT_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(VAULT_PORT))?;
        req.addEnvVar(alloc, "VAULT_DEV_ROOT_TOKEN_ID", _.root_token)?;
        req.addEnvVar(alloc, "VAULT_DEV_LISTEN_ADDRESS", _.listen_addr)?;
        req.addCapAdd(alloc, "IPC_LOCK")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Vault server started!")?)?;
        return req;
    }
}
