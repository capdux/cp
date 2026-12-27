// Origin: https://github.com/a2ui-project/a2ui (Apache-2.0, commit dcc9f18) — specification/proposals/url_security_policy.md & specification/v1_0/json/agent_to_renderer.json
// @agent/a2ui/validator — Pure-CP, Zero-FFI, Strict-RAII A2UI v1.0 payload validator & URL security policy enforcer.

const std = @import("std");
import { OwnedStr, ManagedVec, ManagedStringMap } from "cap:col";
import {
    ComponentNode,
    AgentToRendererMessage,
} from "./protocol.cp";
import {
    UrlContext,
    CatalogRegistry,
} from "./catalog.cp";

pub err ValidatorError {
    OutOfMemory,
}

// ============================================================================
// 1. Validation Error Codes & Report
// ============================================================================

pub enum ValidationErrorCode: u8 {
    ValidationFailed = 0,
    UnallowedParent = 1,
    UnallowedChild = 2,
    CycleDetected = 3,
    UnknownComponent = 4,
    MissingRoot = 5,
    UnsafeUrl = 6,
    ReservedKey = 7,
    DuplicateSurface = 8,
    UnknownSurface = 9,

    fn asWireCode(): []const u8 {
        return switch (_) {
            .ValidationFailed => "VALIDATION_FAILED",
            .UnallowedParent => "UNALLOWED_PARENT",
            .UnallowedChild => "UNALLOWED_CHILD",
            .CycleDetected => "CYCLE_DETECTED",
            .UnknownComponent => "UNKNOWN_COMPONENT",
            .MissingRoot => "MISSING_ROOT",
            .UnsafeUrl => "UNSAFE_URL",
            .ReservedKey => "RESERVED_KEY",
            .DuplicateSurface => "DUPLICATE_SURFACE",
            .UnknownSurface => "UNKNOWN_SURFACE",
        };
    }
}

pub struct ValidationIssue {
    pub code: ValidationErrorCode = .ValidationFailed,
    pub path: OwnedStr,
    pub message: OwnedStr,

    pub static fn init(alloc: std.mem.Allocator, code: ValidationErrorCode, path: []const u8, message: []const u8): ValidatorError!ValidationIssue {
        let p = OwnedStr.fromSlice(alloc, path) catch return ValidatorError.OutOfMemory;
        let m = OwnedStr.fromSlice(alloc, message) catch return ValidatorError.OutOfMemory;
        return ValidationIssue{
            code: code,
            path: move p,
            message: move m,
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.path.~init();
        _.message.~init();
    }
}

pub struct ValidationReport {
    pub alloc: std.mem.Allocator,
    pub issues: ManagedVec<ValidationIssue>,

    pub static fn init(alloc: std.mem.Allocator): ValidationReport {
        return ValidationReport{
            alloc: alloc,
            issues: ManagedVec<ValidationIssue>.init(alloc),
        };
    }

    pub fn isValid(): bool {
        return _.issues.len == 0;
    }

    pub fn count(): usize {
        return _.issues.len;
    }

    pub fn addIssue(*_, code: ValidationErrorCode, path: []const u8, message: []const u8): ValidatorError!void {
        let issue = ValidationIssue.init(_.alloc, code, path, message)?;
        _.issues.push(move issue) catch return ValidatorError.OutOfMemory;
    }

    pub fn hasCode(code: ValidationErrorCode): bool {
        let i: usize = 0;
        while (i < _.issues.len) : (i += 1) {
            if (_.issues.items[i].code == code) return true;
        }
        return false;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.issues.len) : (i += 1) {
            _.issues.items[i].~init();
        }
        _.issues.~init();
    }
}

// ============================================================================
// 2. URL Security Policy (Baseline + Optional Allowlist)
// ============================================================================

pub struct UrlSecurityPolicy {
    pub alloc: std.mem.Allocator,
    pub allow_http: bool = true,
    pub allow_https: bool = true,
    pub allow_mailto: bool = true,
    pub allow_tel: bool = true,
    pub allow_relative_media: bool = true,
    pub allow_relative_navigation: bool = false,
    pub allow_safe_media_data: bool = false,
    pub allowed_domains: ManagedVec<OwnedStr>,

    pub static fn permissive(alloc: std.mem.Allocator): UrlSecurityPolicy {
        return UrlSecurityPolicy{
            alloc: alloc,
            allow_http: true,
            allow_https: true,
            allow_mailto: true,
            allow_tel: true,
            allow_relative_media: true,
            allow_relative_navigation: false,
            allow_safe_media_data: false,
            allowed_domains: ManagedVec<OwnedStr>.init(alloc),
        };
    }

    pub static fn strictAllowlist(alloc: std.mem.Allocator): UrlSecurityPolicy {
        return UrlSecurityPolicy{
            alloc: alloc,
            allow_http: false,
            allow_https: true,
            allow_mailto: true,
            allow_tel: true,
            allow_relative_media: false,
            allow_relative_navigation: false,
            allow_safe_media_data: false,
            allowed_domains: ManagedVec<OwnedStr>.init(alloc),
        };
    }

    pub fn addAllowedDomain(*_, domain: []const u8): ValidatorError!void {
        let d = OwnedStr.fromSlice(_.alloc, domain) catch return ValidatorError.OutOfMemory;
        _.allowed_domains.push(move d) catch return ValidatorError.OutOfMemory;
    }

    pub fn setAllowRelative(*_, ctx: UrlContext, allowed: bool) {
        if (ctx == .Media) {
            _.allow_relative_media = allowed;
        } else if (ctx == .Navigation) {
            _.allow_relative_navigation = allowed;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.allowed_domains.len) : (i += 1) {
            _.allowed_domains.items[i].~init();
        }
        _.allowed_domains.~init();
    }
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
    }
    return true;
}

fn startsWithIgnoreCase(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return eqIgnoreCase(s[0..prefix.len], prefix);
}

fn isSchemeStartChar(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

fn isSchemeChar(c: u8): bool {
    return isSchemeStartChar(c) || (c >= '0' && c <= '9') || c == '+' || c == '-' || c == '.';
}

fn hasForbiddenUrlChars(url: []const u8): bool {
    let i: usize = 0;
    while (i < url.len) : (i += 1) {
        const c = url[i];
        // ASCII controls (0x00..0x1F, 0x7F), space (0x20), backslash ('\\')
        if (c <= 0x20 || c == 0x7F || c == '\\') return true;
        // UTF-8 BOM (EF BB BF)
        if (c == 0xEF && i + 2 < url.len && url[i + 1] == 0xBB && url[i + 2] == 0xBF) return true;
        // C1 control characters U+0080..U+009F (UTF-8: C2 80..9F)
        if (c == 0xC2 && i + 1 < url.len && url[i + 1] >= 0x80 && url[i + 1] <= 0x9F) return true;
    }
    return false;
}

fn findSchemeColon(url: []const u8): usize? {
    if (url.len == 0 || !isSchemeStartChar(url[0])) return null;
    let i: usize = 1;
    while (i < url.len) : (i += 1) {
        const c = url[i];
        if (c == ':') return i;
        if (!isSchemeChar(c)) return null;
    }
    return null;
}

fn isValidPortStr(port_str: []const u8): bool {
    if (port_str.len == 0 || port_str.len > 5) return false;
    if (port_str.len > 1 && port_str[0] == '0') return false;
    let val: u32 = 0;
    let i: usize = 0;
    while (i < port_str.len) : (i += 1) {
        const c = port_str[i];
        if (c < '0' || c > '9') return false;
        val = val * 10 + ((c - '0') as u32);
    }
    return val <= 65535;
}

fn isForbiddenHostChar(c: u8): bool {
    if (c <= 0x20 || c >= 0x7F) return true;
    return c == '#' || c == '%' || c == '/' || c == ':' || c == '<' || c == '>' || c == '?' || c == '@' || c == '[' || c == '\\' || c == ']' || c == '^' || c == '|';
}

fn isValidAsciiHost(host_raw: []const u8): bool {
    if (host_raw.len == 0) return false;
    // IPv6 literal in brackets
    if (host_raw[0] == '[') {
        if (host_raw.len < 3 || host_raw[host_raw.len - 1] != ']') return false;
        let i: usize = 1;
        while (i + 1 < host_raw.len) : (i += 1) {
            const c = host_raw[i];
            const is_hex = (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
            if (!is_hex && c != ':' && c != '.') return false;
        }
        return true;
    }
    let host = host_raw;
    if (host[host.len - 1] == '.') {
        host = host[0 .. host.len - 1];
    }
    if (host.len == 0) return false;
    if (host[0] == '.' || host[host.len - 1] == '.') return false;

    let i: usize = 0;
    let prev_dot: bool = false;
    while (i < host.len) : (i += 1) {
        const c = host[i];
        if (isForbiddenHostChar(c)) return false;
        if (c == '.') {
            if (prev_dot) return false;
            prev_dot = true;
        } else {
            prev_dot = false;
        }
    }
    return true;
}

fn domainMatchesEntry(host_in: []const u8, entry: []const u8): bool {
    if (entry.len == 0 || host_in.len == 0) return false;
    let host = host_in;
    if (host[host.len - 1] == '.') {
        host = host[0 .. host.len - 1];
    }
    if (entry.len > 2 && entry[0] == '*' && entry[1] == '.') {
        const suffix = entry[2..];
        if (host.len <= suffix.len) return false;
        const tail = host[host.len - suffix.len ..];
        if (!eqIgnoreCase(tail, suffix)) return false;
        return host[host.len - suffix.len - 1] == '.';
    }
    return eqIgnoreCase(host, entry);
}

fn isSafeMediaDataUrl(rest: []const u8): bool {
    // Must contain ',' before any '#'
    let comma_idx: usize? = null;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        if (rest[i] == '#') break;
        if (rest[i] == ',') {
            comma_idx = i;
            break;
        }
    }
    const cidx = comma_idx orelse return false;
    const header = rest[0..cidx];
    let semi_idx: usize = header.len;
    let j: usize = 0;
    while (j < header.len) : (j += 1) {
        if (header[j] == ';') {
            semi_idx = j;
            break;
        }
    }
    const mime = header[0..semi_idx];
    if (eqIgnoreCase(mime, "image/svg+xml")) return false;
    if (startsWithIgnoreCase(mime, "image/")) return mime.len > 6;
    if (startsWithIgnoreCase(mime, "audio/")) return mime.len > 6;
    if (startsWithIgnoreCase(mime, "video/")) return mime.len > 6;
    return false;
}

pub fn validateUrl(url: []const u8, ctx: UrlContext, policy: *const UrlSecurityPolicy): bool {
    if (url.len == 0) return false;
    if (hasForbiddenUrlChars(url)) return false;
    // Block protocol-relative URLs
    if (url.len >= 2 && url[0] == '/' && url[1] == '/') return false;

    if (colon := findSchemeColon(url)) {
        const scheme = url[0..colon];
        const after_colon = url[colon + 1 ..];

        // Explicitly block dangerous schemes
        if (eqIgnoreCase(scheme, "javascript") || eqIgnoreCase(scheme, "vbscript") || eqIgnoreCase(scheme, "file") || eqIgnoreCase(scheme, "blob")) {
            return false;
        }

        if (eqIgnoreCase(scheme, "http") || eqIgnoreCase(scheme, "https")) {
            const is_http = eqIgnoreCase(scheme, "http");
            if (is_http && !policy.allow_http) return false;
            if (!is_http && !policy.allow_https) return false;
            if (after_colon.len < 3 || after_colon[0] != '/' || after_colon[1] != '/') return false;

            const auth_start = after_colon[2..];
            let auth_end: usize = auth_start.len;
            let k: usize = 0;
            while (k < auth_start.len) : (k += 1) {
                const ch = auth_start[k];
                if (ch == '/' || ch == '?' || ch == '#') {
                    auth_end = k;
                    break;
                }
                // Block userinfo ('@') in authority
                if (ch == '@') return false;
            }
            const authority = auth_start[0..auth_end];
            if (authority.len == 0) return false;

            let host_slice: []const u8 = authority;
            if (authority[0] == '[') {
                let close_idx: usize? = null;
                let b: usize = 1;
                while (b < authority.len) : (b += 1) {
                    if (authority[b] == ']') {
                        close_idx = b;
                        break;
                    }
                }
                const cpos = close_idx orelse return false;
                host_slice = authority[0 .. cpos + 1];
                if (cpos + 1 < authority.len) {
                    if (authority[cpos + 1] != ':') return false;
                    if (!isValidPortStr(authority[cpos + 2 ..])) return false;
                }
            } else {
                let port_colon: usize? = null;
                let b: usize = 0;
                while (b < authority.len) : (b += 1) {
                    if (authority[b] == ':') {
                        if (port_colon != null) return false;
                        port_colon = b;
                    }
                }
                if (pc := port_colon) {
                    host_slice = authority[0..pc];
                    if (!isValidPortStr(authority[pc + 1 ..])) return false;
                }
            }

            if (!isValidAsciiHost(host_slice)) return false;

            // Optional domain allowlist check
            if (policy.allowed_domains.len > 0) {
                let matched: bool = false;
                let d: usize = 0;
                while (d < policy.allowed_domains.len) : (d += 1) {
                    if (domainMatchesEntry(host_slice, policy.allowed_domains.items[d].asSlice())) {
                        matched = true;
                        break;
                    }
                }
                if (!matched) return false;
            }
            return true;
        }

        if (eqIgnoreCase(scheme, "mailto")) {
            if (!policy.allow_mailto) return false;
            return (ctx == .Navigation || ctx == .None) && after_colon.len > 0;
        }

        if (eqIgnoreCase(scheme, "tel")) {
            if (!policy.allow_tel) return false;
            return (ctx == .Navigation || ctx == .None) && after_colon.len > 0;
        }

        if (eqIgnoreCase(scheme, "data")) {
            if (ctx == .Media && policy.allow_safe_media_data) {
                return isSafeMediaDataUrl(after_colon);
            }
            return false;
        }

        // Unknown scheme: fail closed
        return false;
    }

    // Relative URL (no scheme)
    if (ctx == .Media) return policy.allow_relative_media;
    if (ctx == .Navigation) return policy.allow_relative_navigation;
    return false;
}

// ============================================================================
// 3. ComponentId, Reserved Keys & Component List Validator
// ============================================================================

pub fn isValidComponentId(id: []const u8): bool {
    if (id.len == 0) return false;
    const c0 = id[0];
    const valid_start = (c0 >= 'a' && c0 <= 'z') || (c0 >= 'A' && c0 <= 'Z') || c0 == '_' || c0 >= 0x80;
    if (!valid_start) return false;
    let i: usize = 1;
    while (i < id.len) : (i += 1) {
        const c = id[i];
        const valid_cont = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c >= 0x80;
        if (!valid_cont) return false;
    }
    return true;
}

pub fn isAllowedReservedKey(key: []const u8): bool {
    if (key.len == 0 || key[0] != '@') return true;
    // Escaped literal `@@...` is allowed
    if (key.len >= 2 && key[1] == '@') return true;
    if (std.mem.eql(u8, key, "@catalogId")) return true;
    if (std.mem.eql(u8, key, "@accessibility")) return true;
    if (std.mem.eql(u8, key, "@metadata")) return true;
    if (std.mem.eql(u8, key, "@checks")) return true;
    return false;
}

fn dfsDetectCycle(
    node_idx: usize,
    components: []const ComponentNode,
    id_to_idx: *const ManagedStringMap<usize>,
    colors: []u8,
): bool {
    colors[node_idx] = 1; // visiting
    const comp = &components[node_idx];
    let i: usize = 0;
    while (i < comp.child_refs.len) : (i += 1) {
        const child_id = comp.child_refs.items[i].asSlice();
        if (cidx := id_to_idx.get(child_id)) {
            if (colors[cidx] == 1) return true;
            if (colors[cidx] == 0) {
                if (dfsDetectCycle(cidx, components, id_to_idx, colors)) return true;
            }
        }
    }
    colors[node_idx] = 2; // visited
    return false;
}

pub fn validateComponentList(
    alloc: std.mem.Allocator,
    components: []const ComponentNode,
    surface_catalog_id: []const u8,
    registry: *const CatalogRegistry,
    policy: *const UrlSecurityPolicy,
    require_root: bool,
): ValidatorError!ValidationReport {
    let report = ValidationReport.init(alloc);
    if (components.len == 0) {
        report.addIssue(.ValidationFailed, "/components", "components list must not be empty")?;
        return report;
    }

    let id_to_idx = ManagedStringMap<usize>.init(alloc);
    let has_root: bool = false;

    let i: usize = 0;
    while (i < components.len) : (i += 1) {
        const comp = &components[i];
        const cid = comp.id.asSlice();
        const cname = comp.component.asSlice();

        if (!isValidComponentId(cid)) {
            report.addIssue(.ValidationFailed, cid, "invalid ComponentId identifier")?;
        }
        if (std.mem.eql(u8, cid, "root")) {
            has_root = true;
        }
        if (id_to_idx.contains(cid)) {
            report.addIssue(.ValidationFailed, cid, "duplicate component id in components list")?;
        } else {
            id_to_idx.put(cid, i) catch return ValidatorError.OutOfMemory;
        }

        // Reserved canonical Surface component cannot be declared explicitly
        if (std.mem.eql(u8, cname, "Surface")) {
            report.addIssue(.ValidationFailed, cid, "component name 'Surface' is reserved and cannot be declared")?;
            continue;
        }

        // Check reserved @-prefixed keys on component top-level properties
        let p: usize = 0;
        while (p < comp.props.len) : (p += 1) {
            const pk = comp.props.items[p].key.asSlice();
            if (pk.len > 0 && pk[0] == '@' && !isAllowedReservedKey(pk)) {
                report.addIssue(.ReservedKey, pk, "unknown or disallowed reserved '@' property key on component")?;
            }
        }

        // Resolve against catalog (mixed-catalog @catalogId override -> surface default -> registry default)
        if (resolved := registry.resolveComponent(cname, comp.catalog_id.asSlice(), surface_catalog_id)) {
            const api = resolved.api;

            // Required properties check
            let r: usize = 0;
            while (r < api.required_props.len) : (r += 1) {
                const req_key = api.required_props.items[r].asSlice();
                if (!comp.hasProp(req_key)) {
                    report.addIssue(.ValidationFailed, req_key, "missing required component property")?;
                }
            }

            // URL security checks for catalog-marked URL properties
            let u: usize = 0;
            while (u < api.url_props.len) : (u += 1) {
                const uprop = &api.url_props.items[u];
                if (uprop.context != .None) {
                    if (val_str := comp.getStringProp(uprop.prop_name.asSlice())) {
                        if (!validateUrl(val_str, uprop.context, policy)) {
                            report.addIssue(.UnsafeUrl, uprop.prop_name.asSlice(), "URL blocked by UrlSecurityPolicy")?;
                        }
                    }
                }
            }
        } else {
            report.addIssue(.UnknownComponent, cname, "component is not registered in resolved catalog")?;
        }
    }

    if (require_root && !has_root) {
        report.addIssue(.MissingRoot, "/components", "components list must include a component with id 'root'")?;
    }

    // Parent-child composition constraints check
    let j: usize = 0;
    while (j < components.len) : (j += 1) {
        const parent = &components[j];
        const parent_resolved = registry.resolveComponent(parent.component.asSlice(), parent.catalog_id.asSlice(), surface_catalog_id);
        let c: usize = 0;
        while (c < parent.child_refs.len) : (c += 1) {
            const child_id = parent.child_refs.items[c].asSlice();
            if (cidx := id_to_idx.get(child_id)) {
                const child = &components[cidx];
                const child_resolved = registry.resolveComponent(child.component.asSlice(), child.catalog_id.asSlice(), surface_catalog_id);
                if (pr := parent_resolved) {
                    if (!pr.api.isChildAllowed(child.component.asSlice())) {
                        report.addIssue(.UnallowedChild, child_id, "child component is not allowed by parent component")?;
                    }
                }
                if (cr := child_resolved) {
                    if (!cr.api.isParentAllowed(parent.component.asSlice())) {
                        report.addIssue(.UnallowedParent, child_id, "parent component is not allowed by child component")?;
                    }
                }
            }
        }
    }

    // DFS cycle detection across component references
    let colors = ManagedVec<u8>.init(alloc);
    let k: usize = 0;
    while (k < components.len) : (k += 1) {
        colors.push(0) catch return ValidatorError.OutOfMemory;
    }

    let n: usize = 0;
    while (n < components.len) : (n += 1) {
        if (colors.items[n] == 0) {
            if (dfsDetectCycle(n, components, &id_to_idx, colors.asMutSlice())) {
                report.addIssue(.CycleDetected, components[n].id.asSlice(), "cycle detected in component reference graph")?;
                break;
            }
        }
    }

    return report;
}

// ============================================================================
// 4. Stateful PayloadValidator (Surface Lifecycle & Message Validation)
// ============================================================================

pub struct PayloadValidator {
    pub alloc: std.mem.Allocator,
    pub active_surfaces: ManagedStringMap<OwnedStr>,

    pub static fn init(alloc: std.mem.Allocator): PayloadValidator {
        return PayloadValidator{
            alloc: alloc,
            active_surfaces: ManagedStringMap<OwnedStr>.init(alloc),
        };
    }

    pub fn isSurfaceActive(surface_id: []const u8): bool {
        return _.active_surfaces.contains(surface_id);
    }

    pub fn validateAgentMessage(
        *_,
        msg: *const AgentToRendererMessage,
        registry: *const CatalogRegistry,
        policy: *const UrlSecurityPolicy,
    ): ValidatorError!ValidationReport {
        if (msg.kind == .CreateSurface) {
            const cs = &msg.create_surface;
            const sid = cs.surface_id.asSlice();
            if (_.active_surfaces.contains(sid)) {
                let rep = ValidationReport.init(_.alloc);
                rep.addIssue(.DuplicateSurface, sid, "surfaceId is already active; deleteSurface before recreating")?;
                return rep;
            }
            if (cs.components.len > 0) {
                let rep = validateComponentList(_.alloc, cs.components.asSlice(), cs.catalog_id.asSlice(), registry, policy, true)?;
                if (!rep.isValid()) return rep;
            }
            let cat_copy = OwnedStr.fromSlice(_.alloc, cs.catalog_id.asSlice()) catch return ValidatorError.OutOfMemory;
            _.active_surfaces.put(sid, move cat_copy) catch return ValidatorError.OutOfMemory;
            return ValidationReport.init(_.alloc);
        }

        if (msg.kind == .UpdateComponents) {
            const uc = &msg.update_components;
            const sid = uc.surface_id.asSlice();
            if (cat_ptr := _.active_surfaces.getPtr(sid)) {
                return validateComponentList(_.alloc, uc.components.asSlice(), cat_ptr.asSlice(), registry, policy, false);
            }
            let rep = ValidationReport.init(_.alloc);
            rep.addIssue(.UnknownSurface, sid, "updateComponents references unknown or deleted surfaceId")?;
            return rep;
        }

        if (msg.kind == .UpdateDataModel) {
            const ud = &msg.update_data_model;
            const sid = ud.surface_id.asSlice();
            let rep = ValidationReport.init(_.alloc);
            if (!_.active_surfaces.contains(sid)) {
                rep.addIssue(.UnknownSurface, sid, "updateDataModel references unknown or deleted surfaceId")?;
            }
            return rep;
        }

        if (msg.kind == .DeleteSurface) {
            const sid = msg.delete_surface.surface_id.asSlice();
            if (removed := _.active_surfaces.fetchRemove(sid)) {
                let r = move removed;
                r.~init();
            }
            return ValidationReport.init(_.alloc);
        }

        if (msg.kind == .CallRendererFunction) {
            const cr = &msg.call_renderer_function;
            let rep = ValidationReport.init(_.alloc);
            const surface_cat = if (cat_ptr := _.active_surfaces.getPtr(cr.surface_id.asSlice())) cat_ptr.asSlice() else "";
            if (registry.resolveFunction(cr.call_function.call.asSlice(), cr.call_function.catalog_id.asSlice(), surface_cat) == null) {
                rep.addIssue(.ValidationFailed, cr.call_function.call.asSlice(), "unknown renderer function in resolved catalog")?;
            }
            return rep;
        }

        // AgentFunctionResponse
        let rep = ValidationReport.init(_.alloc);
        if (msg.agent_function_response.function_call_id.isEmpty()) {
            rep.addIssue(.ValidationFailed, "/agentFunctionResponse/functionCallId", "missing functionCallId")?;
        }
        return rep;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        const sc = _.active_surfaces.slotCount();
        while (i < sc) : (i += 1) {
            if (_.active_surfaces.isOccupied(i)) {
                _.active_surfaces.valuePtrAt(i).~init();
            }
        }
        _.active_surfaces.~init();
    }
}
