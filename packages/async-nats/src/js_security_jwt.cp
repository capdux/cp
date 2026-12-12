// NATS 2.0 Decentralized Security JWT Claims (Operator, Account, User, Permissions, Export, Import)
const std = @import("std");
import { NatsErr } from "./errors.cp";

fn pushJsonStr(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    out.append(alloc, '"')?;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '"') { out.appendSlice(alloc, "\\\"")?; }
        else if (c == '\\') { out.appendSlice(alloc, "\\\\")?; }
        else if (c == '\n') { out.appendSlice(alloc, "\\n")?; }
        else if (c == '\r') { out.appendSlice(alloc, "\\r")?; }
        else { out.append(alloc, c)?; }
        i += 1;
    }
    out.append(alloc, '"')?;
}

fn pushJsonU64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: u64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

fn pushJsonI64(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), v: i64): !void {
    let buf: [32]u8 = [0; 32];
    const s = std.fmt.bufPrint(&buf, "{d}", .{v}) catch return NatsErr.OutOfMemory;
    out.appendSlice(alloc, s)?;
}

pub struct OperatorClaimsDto {
    pub iss: string = "";
    pub sub: string = "";
    pub name: string = "";
    pub iat: i64 = 0;
    pub exp: i64 = 0;
    pub system_account: string = "";
    pub strict_signing_key_usage: bool = true;
    pub version: u8 = 2;

    pub static fn init(): OperatorClaimsDto { return OperatorClaimsDto{}; }

    pub fn setIss(*_, val: string): *OperatorClaimsDto {
        _.iss = val;
        return _;
    }

    pub fn getIss(): string {
        return _.iss;
    }

    pub fn setSub(*_, val: string): *OperatorClaimsDto {
        _.sub = val;
        return _;
    }

    pub fn getSub(): string {
        return _.sub;
    }

    pub fn setName(*_, val: string): *OperatorClaimsDto {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setIat(*_, val: i64): *OperatorClaimsDto {
        _.iat = val;
        return _;
    }

    pub fn getIat(): i64 {
        return _.iat;
    }

    pub fn setExp(*_, val: i64): *OperatorClaimsDto {
        _.exp = val;
        return _;
    }

    pub fn getExp(): i64 {
        return _.exp;
    }

    pub fn setSystemAccount(*_, val: string): *OperatorClaimsDto {
        _.system_account = val;
        return _;
    }

    pub fn getSystemAccount(): string {
        return _.system_account;
    }

    pub fn setStrictSigningKeyUsage(*_, val: bool): *OperatorClaimsDto {
        _.strict_signing_key_usage = val;
        return _;
    }

    pub fn getStrictSigningKeyUsage(): bool {
        return _.strict_signing_key_usage;
    }

    pub fn setVersion(*_, val: u8): *OperatorClaimsDto {
        _.version = val;
        return _;
    }

    pub fn getVersion(): u8 {
        return _.version;
    }

    pub fn reset(*_) {
        _.iss = "";
        _.sub = "";
        _.name = "";
        _.iat = 0;
        _.exp = 0;
        _.system_account = "";
        _.strict_signing_key_usage = true;
        _.version = 2;
    }

    pub fn eql(other: OperatorClaimsDto): bool {
        if (!std.mem.eql(u8, _.iss, other.iss)) { return false; }
        if (!std.mem.eql(u8, _.sub, other.sub)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.iat != other.iat) { return false; }
        if (_.exp != other.exp) { return false; }
        if (!std.mem.eql(u8, _.system_account, other.system_account)) { return false; }
        if (_.strict_signing_key_usage != other.strict_signing_key_usage) { return false; }
        if (_.version != other.version) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"iss\":")?;
        pushJsonStr(alloc, &out, _.iss)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sub\":")?;
        pushJsonStr(alloc, &out, _.sub)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"iat\":")?;
        pushJsonI64(alloc, &out, _.iat as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exp\":")?;
        pushJsonI64(alloc, &out, _.exp as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"system_account\":")?;
        pushJsonStr(alloc, &out, _.system_account)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"strict_signing_key_usage\":")?;
        out.appendSlice(alloc, if (_.strict_signing_key_usage) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"version\":")?;
        pushJsonU64(alloc, &out, _.version as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AccountClaimsDto {
    pub iss: string = "";
    pub sub: string = "";
    pub name: string = "";
    pub iat: i64 = 0;
    pub exp: i64 = 0;
    pub max_connections: i64 = -1;
    pub max_leaf_nodes: i64 = -1;
    pub max_data: i64 = -1;
    pub max_payload: i64 = -1;
    pub max_subscriptions: i64 = -1;
    pub max_imports: i64 = -1;
    pub max_exports: i64 = -1;
    pub allow_wildcard_exports: bool = true;
    pub disallow_bearer: bool = false;

    pub static fn init(): AccountClaimsDto { return AccountClaimsDto{}; }

    pub fn setIss(*_, val: string): *AccountClaimsDto {
        _.iss = val;
        return _;
    }

    pub fn getIss(): string {
        return _.iss;
    }

    pub fn setSub(*_, val: string): *AccountClaimsDto {
        _.sub = val;
        return _;
    }

    pub fn getSub(): string {
        return _.sub;
    }

    pub fn setName(*_, val: string): *AccountClaimsDto {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setIat(*_, val: i64): *AccountClaimsDto {
        _.iat = val;
        return _;
    }

    pub fn getIat(): i64 {
        return _.iat;
    }

    pub fn setExp(*_, val: i64): *AccountClaimsDto {
        _.exp = val;
        return _;
    }

    pub fn getExp(): i64 {
        return _.exp;
    }

    pub fn setMaxConnections(*_, val: i64): *AccountClaimsDto {
        _.max_connections = val;
        return _;
    }

    pub fn getMaxConnections(): i64 {
        return _.max_connections;
    }

    pub fn setMaxLeafNodes(*_, val: i64): *AccountClaimsDto {
        _.max_leaf_nodes = val;
        return _;
    }

    pub fn getMaxLeafNodes(): i64 {
        return _.max_leaf_nodes;
    }

    pub fn setMaxData(*_, val: i64): *AccountClaimsDto {
        _.max_data = val;
        return _;
    }

    pub fn getMaxData(): i64 {
        return _.max_data;
    }

    pub fn setMaxPayload(*_, val: i64): *AccountClaimsDto {
        _.max_payload = val;
        return _;
    }

    pub fn getMaxPayload(): i64 {
        return _.max_payload;
    }

    pub fn setMaxSubscriptions(*_, val: i64): *AccountClaimsDto {
        _.max_subscriptions = val;
        return _;
    }

    pub fn getMaxSubscriptions(): i64 {
        return _.max_subscriptions;
    }

    pub fn setMaxImports(*_, val: i64): *AccountClaimsDto {
        _.max_imports = val;
        return _;
    }

    pub fn getMaxImports(): i64 {
        return _.max_imports;
    }

    pub fn setMaxExports(*_, val: i64): *AccountClaimsDto {
        _.max_exports = val;
        return _;
    }

    pub fn getMaxExports(): i64 {
        return _.max_exports;
    }

    pub fn setAllowWildcardExports(*_, val: bool): *AccountClaimsDto {
        _.allow_wildcard_exports = val;
        return _;
    }

    pub fn getAllowWildcardExports(): bool {
        return _.allow_wildcard_exports;
    }

    pub fn setDisallowBearer(*_, val: bool): *AccountClaimsDto {
        _.disallow_bearer = val;
        return _;
    }

    pub fn getDisallowBearer(): bool {
        return _.disallow_bearer;
    }

    pub fn reset(*_) {
        _.iss = "";
        _.sub = "";
        _.name = "";
        _.iat = 0;
        _.exp = 0;
        _.max_connections = -1;
        _.max_leaf_nodes = -1;
        _.max_data = -1;
        _.max_payload = -1;
        _.max_subscriptions = -1;
        _.max_imports = -1;
        _.max_exports = -1;
        _.allow_wildcard_exports = true;
        _.disallow_bearer = false;
    }

    pub fn eql(other: AccountClaimsDto): bool {
        if (!std.mem.eql(u8, _.iss, other.iss)) { return false; }
        if (!std.mem.eql(u8, _.sub, other.sub)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.iat != other.iat) { return false; }
        if (_.exp != other.exp) { return false; }
        if (_.max_connections != other.max_connections) { return false; }
        if (_.max_leaf_nodes != other.max_leaf_nodes) { return false; }
        if (_.max_data != other.max_data) { return false; }
        if (_.max_payload != other.max_payload) { return false; }
        if (_.max_subscriptions != other.max_subscriptions) { return false; }
        if (_.max_imports != other.max_imports) { return false; }
        if (_.max_exports != other.max_exports) { return false; }
        if (_.allow_wildcard_exports != other.allow_wildcard_exports) { return false; }
        if (_.disallow_bearer != other.disallow_bearer) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"iss\":")?;
        pushJsonStr(alloc, &out, _.iss)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sub\":")?;
        pushJsonStr(alloc, &out, _.sub)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"iat\":")?;
        pushJsonI64(alloc, &out, _.iat as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exp\":")?;
        pushJsonI64(alloc, &out, _.exp as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_connections\":")?;
        pushJsonI64(alloc, &out, _.max_connections as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_leaf_nodes\":")?;
        pushJsonI64(alloc, &out, _.max_leaf_nodes as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_data\":")?;
        pushJsonI64(alloc, &out, _.max_data as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_payload\":")?;
        pushJsonI64(alloc, &out, _.max_payload as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_subscriptions\":")?;
        pushJsonI64(alloc, &out, _.max_subscriptions as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_imports\":")?;
        pushJsonI64(alloc, &out, _.max_imports as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_exports\":")?;
        pushJsonI64(alloc, &out, _.max_exports as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"allow_wildcard_exports\":")?;
        out.appendSlice(alloc, if (_.allow_wildcard_exports) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"disallow_bearer\":")?;
        out.appendSlice(alloc, if (_.disallow_bearer) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UserClaimsDto {
    pub iss: string = "";
    pub sub: string = "";
    pub name: string = "";
    pub iat: i64 = 0;
    pub exp: i64 = 0;
    pub issuer_account: string = "";
    pub max_subs: i64 = -1;
    pub max_data: i64 = -1;
    pub max_payload: i64 = -1;
    pub bearer_token: bool = false;
    pub proxy_required: bool = false;

    pub static fn init(): UserClaimsDto { return UserClaimsDto{}; }

    pub fn setIss(*_, val: string): *UserClaimsDto {
        _.iss = val;
        return _;
    }

    pub fn getIss(): string {
        return _.iss;
    }

    pub fn setSub(*_, val: string): *UserClaimsDto {
        _.sub = val;
        return _;
    }

    pub fn getSub(): string {
        return _.sub;
    }

    pub fn setName(*_, val: string): *UserClaimsDto {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setIat(*_, val: i64): *UserClaimsDto {
        _.iat = val;
        return _;
    }

    pub fn getIat(): i64 {
        return _.iat;
    }

    pub fn setExp(*_, val: i64): *UserClaimsDto {
        _.exp = val;
        return _;
    }

    pub fn getExp(): i64 {
        return _.exp;
    }

    pub fn setIssuerAccount(*_, val: string): *UserClaimsDto {
        _.issuer_account = val;
        return _;
    }

    pub fn getIssuerAccount(): string {
        return _.issuer_account;
    }

    pub fn setMaxSubs(*_, val: i64): *UserClaimsDto {
        _.max_subs = val;
        return _;
    }

    pub fn getMaxSubs(): i64 {
        return _.max_subs;
    }

    pub fn setMaxData(*_, val: i64): *UserClaimsDto {
        _.max_data = val;
        return _;
    }

    pub fn getMaxData(): i64 {
        return _.max_data;
    }

    pub fn setMaxPayload(*_, val: i64): *UserClaimsDto {
        _.max_payload = val;
        return _;
    }

    pub fn getMaxPayload(): i64 {
        return _.max_payload;
    }

    pub fn setBearerToken(*_, val: bool): *UserClaimsDto {
        _.bearer_token = val;
        return _;
    }

    pub fn getBearerToken(): bool {
        return _.bearer_token;
    }

    pub fn setProxyRequired(*_, val: bool): *UserClaimsDto {
        _.proxy_required = val;
        return _;
    }

    pub fn getProxyRequired(): bool {
        return _.proxy_required;
    }

    pub fn reset(*_) {
        _.iss = "";
        _.sub = "";
        _.name = "";
        _.iat = 0;
        _.exp = 0;
        _.issuer_account = "";
        _.max_subs = -1;
        _.max_data = -1;
        _.max_payload = -1;
        _.bearer_token = false;
        _.proxy_required = false;
    }

    pub fn eql(other: UserClaimsDto): bool {
        if (!std.mem.eql(u8, _.iss, other.iss)) { return false; }
        if (!std.mem.eql(u8, _.sub, other.sub)) { return false; }
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (_.iat != other.iat) { return false; }
        if (_.exp != other.exp) { return false; }
        if (!std.mem.eql(u8, _.issuer_account, other.issuer_account)) { return false; }
        if (_.max_subs != other.max_subs) { return false; }
        if (_.max_data != other.max_data) { return false; }
        if (_.max_payload != other.max_payload) { return false; }
        if (_.bearer_token != other.bearer_token) { return false; }
        if (_.proxy_required != other.proxy_required) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"iss\":")?;
        pushJsonStr(alloc, &out, _.iss)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sub\":")?;
        pushJsonStr(alloc, &out, _.sub)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"iat\":")?;
        pushJsonI64(alloc, &out, _.iat as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"exp\":")?;
        pushJsonI64(alloc, &out, _.exp as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"issuer_account\":")?;
        pushJsonStr(alloc, &out, _.issuer_account)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_subs\":")?;
        pushJsonI64(alloc, &out, _.max_subs as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_data\":")?;
        pushJsonI64(alloc, &out, _.max_data as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_payload\":")?;
        pushJsonI64(alloc, &out, _.max_payload as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bearer_token\":")?;
        out.appendSlice(alloc, if (_.bearer_token) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"proxy_required\":")?;
        out.appendSlice(alloc, if (_.proxy_required) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct UserPermissionsDto {
    pub pub_allow: string = ">";
    pub pub_deny: string = "";
    pub sub_allow: string = ">";
    pub sub_deny: string = "";
    pub resp_max_msgs: i64 = 0;
    pub resp_ttl_ns: u64 = 0;

    pub static fn init(): UserPermissionsDto { return UserPermissionsDto{}; }

    pub fn setPubAllow(*_, val: string): *UserPermissionsDto {
        _.pub_allow = val;
        return _;
    }

    pub fn getPubAllow(): string {
        return _.pub_allow;
    }

    pub fn setPubDeny(*_, val: string): *UserPermissionsDto {
        _.pub_deny = val;
        return _;
    }

    pub fn getPubDeny(): string {
        return _.pub_deny;
    }

    pub fn setSubAllow(*_, val: string): *UserPermissionsDto {
        _.sub_allow = val;
        return _;
    }

    pub fn getSubAllow(): string {
        return _.sub_allow;
    }

    pub fn setSubDeny(*_, val: string): *UserPermissionsDto {
        _.sub_deny = val;
        return _;
    }

    pub fn getSubDeny(): string {
        return _.sub_deny;
    }

    pub fn setRespMaxMsgs(*_, val: i64): *UserPermissionsDto {
        _.resp_max_msgs = val;
        return _;
    }

    pub fn getRespMaxMsgs(): i64 {
        return _.resp_max_msgs;
    }

    pub fn setRespTtlNs(*_, val: u64): *UserPermissionsDto {
        _.resp_ttl_ns = val;
        return _;
    }

    pub fn getRespTtlNs(): u64 {
        return _.resp_ttl_ns;
    }

    pub fn reset(*_) {
        _.pub_allow = ">";
        _.pub_deny = "";
        _.sub_allow = ">";
        _.sub_deny = "";
        _.resp_max_msgs = 0;
        _.resp_ttl_ns = 0;
    }

    pub fn eql(other: UserPermissionsDto): bool {
        if (!std.mem.eql(u8, _.pub_allow, other.pub_allow)) { return false; }
        if (!std.mem.eql(u8, _.pub_deny, other.pub_deny)) { return false; }
        if (!std.mem.eql(u8, _.sub_allow, other.sub_allow)) { return false; }
        if (!std.mem.eql(u8, _.sub_deny, other.sub_deny)) { return false; }
        if (_.resp_max_msgs != other.resp_max_msgs) { return false; }
        if (_.resp_ttl_ns != other.resp_ttl_ns) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"pub_allow\":")?;
        pushJsonStr(alloc, &out, _.pub_allow)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"pub_deny\":")?;
        pushJsonStr(alloc, &out, _.pub_deny)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sub_allow\":")?;
        pushJsonStr(alloc, &out, _.sub_allow)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"sub_deny\":")?;
        pushJsonStr(alloc, &out, _.sub_deny)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resp_max_msgs\":")?;
        pushJsonI64(alloc, &out, _.resp_max_msgs as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"resp_ttl_ns\":")?;
        pushJsonU64(alloc, &out, _.resp_ttl_ns as u64)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AccountExportDto {
    pub name: string = "";
    pub subject: string = "";
    pub kind: string = "stream";
    pub token_req: bool = false;
    pub response_type: string = "Singleton";
    pub account_token_position: u32 = 0;
    pub advertise: bool = false;

    pub static fn init(): AccountExportDto { return AccountExportDto{}; }

    pub fn setName(*_, val: string): *AccountExportDto {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setSubject(*_, val: string): *AccountExportDto {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setKind(*_, val: string): *AccountExportDto {
        _.kind = val;
        return _;
    }

    pub fn getKind(): string {
        return _.kind;
    }

    pub fn setTokenReq(*_, val: bool): *AccountExportDto {
        _.token_req = val;
        return _;
    }

    pub fn getTokenReq(): bool {
        return _.token_req;
    }

    pub fn setResponseType(*_, val: string): *AccountExportDto {
        _.response_type = val;
        return _;
    }

    pub fn getResponseType(): string {
        return _.response_type;
    }

    pub fn setAccountTokenPosition(*_, val: u32): *AccountExportDto {
        _.account_token_position = val;
        return _;
    }

    pub fn getAccountTokenPosition(): u32 {
        return _.account_token_position;
    }

    pub fn setAdvertise(*_, val: bool): *AccountExportDto {
        _.advertise = val;
        return _;
    }

    pub fn getAdvertise(): bool {
        return _.advertise;
    }

    pub fn reset(*_) {
        _.name = "";
        _.subject = "";
        _.kind = "stream";
        _.token_req = false;
        _.response_type = "Singleton";
        _.account_token_position = 0;
        _.advertise = false;
    }

    pub fn eql(other: AccountExportDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.kind, other.kind)) { return false; }
        if (_.token_req != other.token_req) { return false; }
        if (!std.mem.eql(u8, _.response_type, other.response_type)) { return false; }
        if (_.account_token_position != other.account_token_position) { return false; }
        if (_.advertise != other.advertise) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject\":")?;
        pushJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"kind\":")?;
        pushJsonStr(alloc, &out, _.kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"token_req\":")?;
        out.appendSlice(alloc, if (_.token_req) "true" else "false")?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"response_type\":")?;
        pushJsonStr(alloc, &out, _.response_type)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"account_token_position\":")?;
        pushJsonU64(alloc, &out, _.account_token_position as u64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"advertise\":")?;
        out.appendSlice(alloc, if (_.advertise) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct AccountImportDto {
    pub name: string = "";
    pub subject: string = "";
    pub account: string = "";
    pub local_subject: string = "";
    pub kind: string = "stream";
    pub share: bool = false;

    pub static fn init(): AccountImportDto { return AccountImportDto{}; }

    pub fn setName(*_, val: string): *AccountImportDto {
        _.name = val;
        return _;
    }

    pub fn getName(): string {
        return _.name;
    }

    pub fn setSubject(*_, val: string): *AccountImportDto {
        _.subject = val;
        return _;
    }

    pub fn getSubject(): string {
        return _.subject;
    }

    pub fn setAccount(*_, val: string): *AccountImportDto {
        _.account = val;
        return _;
    }

    pub fn getAccount(): string {
        return _.account;
    }

    pub fn setLocalSubject(*_, val: string): *AccountImportDto {
        _.local_subject = val;
        return _;
    }

    pub fn getLocalSubject(): string {
        return _.local_subject;
    }

    pub fn setKind(*_, val: string): *AccountImportDto {
        _.kind = val;
        return _;
    }

    pub fn getKind(): string {
        return _.kind;
    }

    pub fn setShare(*_, val: bool): *AccountImportDto {
        _.share = val;
        return _;
    }

    pub fn getShare(): bool {
        return _.share;
    }

    pub fn reset(*_) {
        _.name = "";
        _.subject = "";
        _.account = "";
        _.local_subject = "";
        _.kind = "stream";
        _.share = false;
    }

    pub fn eql(other: AccountImportDto): bool {
        if (!std.mem.eql(u8, _.name, other.name)) { return false; }
        if (!std.mem.eql(u8, _.subject, other.subject)) { return false; }
        if (!std.mem.eql(u8, _.account, other.account)) { return false; }
        if (!std.mem.eql(u8, _.local_subject, other.local_subject)) { return false; }
        if (!std.mem.eql(u8, _.kind, other.kind)) { return false; }
        if (_.share != other.share) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"name\":")?;
        pushJsonStr(alloc, &out, _.name)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"subject\":")?;
        pushJsonStr(alloc, &out, _.subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"account\":")?;
        pushJsonStr(alloc, &out, _.account)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"local_subject\":")?;
        pushJsonStr(alloc, &out, _.local_subject)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"kind\":")?;
        pushJsonStr(alloc, &out, _.kind)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"share\":")?;
        out.appendSlice(alloc, if (_.share) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct JwtRevocationEntry {
    pub public_key: string = "";
    pub revoked_at_unix: i64 = 0;
    pub reason: string = "";

    pub static fn init(): JwtRevocationEntry { return JwtRevocationEntry{}; }

    pub fn setPublicKey(*_, val: string): *JwtRevocationEntry {
        _.public_key = val;
        return _;
    }

    pub fn getPublicKey(): string {
        return _.public_key;
    }

    pub fn setRevokedAtUnix(*_, val: i64): *JwtRevocationEntry {
        _.revoked_at_unix = val;
        return _;
    }

    pub fn getRevokedAtUnix(): i64 {
        return _.revoked_at_unix;
    }

    pub fn setReason(*_, val: string): *JwtRevocationEntry {
        _.reason = val;
        return _;
    }

    pub fn getReason(): string {
        return _.reason;
    }

    pub fn reset(*_) {
        _.public_key = "";
        _.revoked_at_unix = 0;
        _.reason = "";
    }

    pub fn eql(other: JwtRevocationEntry): bool {
        if (!std.mem.eql(u8, _.public_key, other.public_key)) { return false; }
        if (_.revoked_at_unix != other.revoked_at_unix) { return false; }
        if (!std.mem.eql(u8, _.reason, other.reason)) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"public_key\":")?;
        pushJsonStr(alloc, &out, _.public_key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"revoked_at_unix\":")?;
        pushJsonI64(alloc, &out, _.revoked_at_unix as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"reason\":")?;
        pushJsonStr(alloc, &out, _.reason)?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

pub struct SigningKeyScopeDto {
    pub key: string = "";
    pub role: string = "";
    pub description: string = "";
    pub max_subs: i64 = -1;
    pub max_payload: i64 = -1;
    pub bearer_allowed: bool = false;

    pub static fn init(): SigningKeyScopeDto { return SigningKeyScopeDto{}; }

    pub fn setKey(*_, val: string): *SigningKeyScopeDto {
        _.key = val;
        return _;
    }

    pub fn getKey(): string {
        return _.key;
    }

    pub fn setRole(*_, val: string): *SigningKeyScopeDto {
        _.role = val;
        return _;
    }

    pub fn getRole(): string {
        return _.role;
    }

    pub fn setDescription(*_, val: string): *SigningKeyScopeDto {
        _.description = val;
        return _;
    }

    pub fn getDescription(): string {
        return _.description;
    }

    pub fn setMaxSubs(*_, val: i64): *SigningKeyScopeDto {
        _.max_subs = val;
        return _;
    }

    pub fn getMaxSubs(): i64 {
        return _.max_subs;
    }

    pub fn setMaxPayload(*_, val: i64): *SigningKeyScopeDto {
        _.max_payload = val;
        return _;
    }

    pub fn getMaxPayload(): i64 {
        return _.max_payload;
    }

    pub fn setBearerAllowed(*_, val: bool): *SigningKeyScopeDto {
        _.bearer_allowed = val;
        return _;
    }

    pub fn getBearerAllowed(): bool {
        return _.bearer_allowed;
    }

    pub fn reset(*_) {
        _.key = "";
        _.role = "";
        _.description = "";
        _.max_subs = -1;
        _.max_payload = -1;
        _.bearer_allowed = false;
    }

    pub fn eql(other: SigningKeyScopeDto): bool {
        if (!std.mem.eql(u8, _.key, other.key)) { return false; }
        if (!std.mem.eql(u8, _.role, other.role)) { return false; }
        if (!std.mem.eql(u8, _.description, other.description)) { return false; }
        if (_.max_subs != other.max_subs) { return false; }
        if (_.max_payload != other.max_payload) { return false; }
        if (_.bearer_allowed != other.bearer_allowed) { return false; }
        return true;
    }

    pub fn toJson(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        out.append(alloc, '{')?;
        out.appendSlice(alloc, "\"key\":")?;
        pushJsonStr(alloc, &out, _.key)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"role\":")?;
        pushJsonStr(alloc, &out, _.role)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"description\":")?;
        pushJsonStr(alloc, &out, _.description)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_subs\":")?;
        pushJsonI64(alloc, &out, _.max_subs as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"max_payload\":")?;
        pushJsonI64(alloc, &out, _.max_payload as i64)?;
        out.append(alloc, ',')?;
        out.appendSlice(alloc, "\"bearer_allowed\":")?;
        out.appendSlice(alloc, if (_.bearer_allowed) "true" else "false")?;
        out.append(alloc, '}')?;
        return out.toOwnedSlice(alloc);
    }
}

