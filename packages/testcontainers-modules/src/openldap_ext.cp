// Extended OpenLDAP settings, accesslog overlay, and RFC 2849 LDIF builder (src/openldap/mod.rs).

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import {
    ContainerPort, WaitFor, ContainerRequest, CopyToContainer,
} from "../../testcontainers/src/index.cp";
import { OPENLDAP_IMAGE, OPENLDAP_TAG, OPENLDAP_PORT, OPENLDAP_LDAPS_PORT } from "./graph_identity.cp";

/// Accesslog overlay settings (mirrors `AccesslogSettings` in src/openldap/mod.rs).
pub struct AccesslogSettings {
    enabled: bool = false,
    log_ops: []const u8 = "writes",
    log_purge: []const u8 = "07+00:00 01+00:00",
    log_db_suffix: []const u8 = "cn=accesslog",

    pub static fn disabled(): AccesslogSettings { return AccesslogSettings{}; }
    pub static fn enabledWrites(): AccesslogSettings { return AccesslogSettings{ enabled: true }; }
    pub fn withLogOps(*_, ops: []const u8): *AccesslogSettings { _.log_ops = ops; return _; }
    pub fn withLogPurge(*_, purge: []const u8): *AccesslogSettings { _.log_purge = purge; return _; }
}

/// TLS configuration for OpenLDAP (`LDAPS`).
pub struct LdapTlsSettings {
    enabled: bool = false,
    cert_file: []const u8 = "/opt/bitnami/openldap/certs/openldap.crt",
    key_file: []const u8 = "/opt/bitnami/openldap/certs/openldap.key",
    ca_file: []const u8 = "/opt/bitnami/openldap/certs/ca.crt",

    pub static fn disabled(): LdapTlsSettings { return LdapTlsSettings{}; }
    pub static fn enabledDefault(): LdapTlsSettings { return LdapTlsSettings{ enabled: true }; }
}

/// Single LDAP organizational unit, user, or group entry rendered to LDIF.
pub struct LdapUserRecord {
    uid: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    cn: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    sn: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    mail: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    password: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    ou: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, uid: []const u8, cn: []const u8, sn: []const u8, mail: []const u8, password: []const u8, ou: []const u8): LdapUserRecord! {
        let r = LdapUserRecord{};
        errdefer r.deinit(alloc);
        r.uid = OwnedBytes.fromSlice(alloc, uid)?;
        r.cn = OwnedBytes.fromSlice(alloc, cn)?;
        r.sn = OwnedBytes.fromSlice(alloc, sn)?;
        r.mail = OwnedBytes.fromSlice(alloc, mail)?;
        r.password = OwnedBytes.fromSlice(alloc, password)?;
        r.ou = OwnedBytes.fromSlice(alloc, if (ou.len > 0) ou else "users")?;
        return r;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.uid.deinit();
        _.cn.deinit();
        _.sn.deinit();
        _.mail.deinit();
        _.password.deinit();
        _.ou.deinit();
    }

    pub fn dn(alloc: std.mem.Allocator, root_dn: []const u8): ([]u8)! {
        return std.fmt.allocPrint(alloc, "uid={s},ou={s},{s}", .{ _.uid.asSlice(), _.ou.asSlice(), root_dn });
    }
}

/// Builder generating valid RFC 2849 LDIF documents for seeding OpenLDAP test directories.
pub struct LdifBuilder {
    root_dn: OwnedBytes = OwnedBytes.init(std.heap.page_allocator),
    ous: ManagedVec<OwnedBytes> = ManagedVec<OwnedBytes>.init(std.heap.page_allocator),
    users: ManagedVec<LdapUserRecord> = ManagedVec<LdapUserRecord>.init(std.heap.page_allocator),

    pub static fn init(alloc: std.mem.Allocator, root_dn: []const u8): LdifBuilder! {
        return LdifBuilder{
            root_dn: OwnedBytes.fromSlice(alloc, root_dn)?,
            ous: ManagedVec<OwnedBytes>.init(alloc),
            users: ManagedVec<LdapUserRecord>.init(alloc),
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.root_dn.deinit();
        for (*o of _.ous.items) o.deinit();
        _.ous.deinit();
        for (*u of _.users.items) u.deinit(alloc);
        _.users.deinit();
    }

    pub fn addOu(*_, alloc: std.mem.Allocator, ou_name: []const u8): !void {
        if (_.ous.buf.len == 0) _.ous.alloc = alloc;
        _.ous.push(OwnedBytes.fromSlice(alloc, ou_name)?)?;
    }

    pub fn addUser(*_, alloc: std.mem.Allocator, uid: []const u8, cn: []const u8, sn: []const u8, mail: []const u8, pass: []const u8, ou: []const u8): !void {
        if (_.users.buf.len == 0) _.users.alloc = alloc;
        _.users.push(LdapUserRecord.init(alloc, uid, cn, sn, mail, pass, ou)?)?;
    }

    pub fn renderLdif(alloc: std.mem.Allocator): ([]u8)! {
        let out = OwnedBytes.init(alloc);

        for (i of 0.._.ous.items.len) {
            const ou = _.ous.items[i].asSlice();
            out.appendFmt(
                "dn: ou={s},{s}\nobjectClass: organizationalUnit\nou: {s}\n\n",
                .{ ou, _.root_dn.asSlice(), ou },
            )?;
        }

        for (i of 0.._.users.items.len) {
            const u = &_.users.items[i];
            out.appendFmt(
                "dn: uid={s},ou={s},{s}\nobjectClass: inetOrgPerson\nobjectClass: posixAccount\nuid: {s}\ncn: {s}\nsn: {s}\nmail: {s}\nuserPassword: {s}\n\n",
                .{ u.uid.asSlice(), u.ou.asSlice(), _.root_dn.asSlice(), u.uid.asSlice(), u.cn.asSlice(), u.sn.asSlice(), u.mail.asSlice(), u.password.asSlice() },
            )?;
        }
        return out.toOwnedSlice();
    }

    pub fn userCount(): usize { return _.users.items.len; }
}

/// Full OpenLDAP container builder with accesslog, TLS, and seeded LDIF support.
pub struct OpenLdapBuilder {
    tag: []const u8 = OPENLDAP_TAG,
    root_dn: []const u8 = "dc=example,dc=org",
    admin_user: []const u8 = "admin",
    admin_pass: []const u8 = "adminpassword",
    config_admin_pass: []const u8 = "configpassword",
    accesslog: AccesslogSettings = AccesslogSettings.disabled(),
    tls: LdapTlsSettings = LdapTlsSettings.disabled(),
    enable_memberof: bool = true,
    allow_anon_binding: bool = false,

    pub static fn init(): OpenLdapBuilder { return OpenLdapBuilder{}; }
    pub fn withAccesslog(*_, al: AccesslogSettings): *OpenLdapBuilder { _.accesslog = al; return _; }
    pub fn withTls(*_, tls: LdapTlsSettings): *OpenLdapBuilder { _.tls = tls; return _; }
    pub fn withAllowAnonBinding(*_, allow: bool): *OpenLdapBuilder { _.allow_anon_binding = allow; return _; }

    pub fn toRequest(alloc: std.mem.Allocator, ldif: ([]const u8)?): ContainerRequest! {
        let req = ContainerRequest.init(alloc, OPENLDAP_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(OPENLDAP_PORT))?;
        if (_.tls.enabled) req.addExposedPort(alloc, ContainerPort.tcp(OPENLDAP_LDAPS_PORT))?;
        req.addEnvVar(alloc, "LDAP_ROOT", _.root_dn)?;
        req.addEnvVar(alloc, "LDAP_ADMIN_USERNAME", _.admin_user)?;
        req.addEnvVar(alloc, "LDAP_ADMIN_PASSWORD", _.admin_pass)?;
        req.addEnvVar(alloc, "LDAP_CONFIG_ADMIN_PASSWORD", _.config_admin_pass)?;
        req.addEnvVar(alloc, "LDAP_ALLOW_ANON_BINDING", if (_.allow_anon_binding) "yes" else "no")?;
        if (_.tls.enabled) {
            req.addEnvVar(alloc, "LDAP_ENABLE_TLS", "yes")?;
            req.addEnvVar(alloc, "LDAP_TLS_CERT_FILE", _.tls.cert_file)?;
            req.addEnvVar(alloc, "LDAP_TLS_KEY_FILE", _.tls.key_file)?;
            req.addEnvVar(alloc, "LDAP_TLS_CA_FILE", _.tls.ca_file)?;
        }
        if (data := ldif) {
            req.addCopyTo(alloc, CopyToContainer.fromData(alloc, data, "/ldifs/seed.ldif")?)?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "slapd starting")?)?;
        return req;
    }

    pub fn ldapUri(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        const scheme = if (_.tls.enabled) "ldaps" else "ldap";
        return std.fmt.allocPrint(alloc, "{s}://{s}:{d}", .{ scheme, host, mapped_port });
    }
}
