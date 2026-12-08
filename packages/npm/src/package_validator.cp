// Comprehensive `package.json` manifest & pre-publish validator.
// Ported from npm@12.2.3 (npm-package-arg, validate-npm-package-name, validate-npm-package-license, publish checks).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    HugeStr,
    PackageManifest,
    startsWithIgnoreCase,
} from "./types.cp";
import { parseSemVer, isValidRange } from "./semver_util.cp";
import { validatePackageName, parsePackageNameAndSpec } from "./spec.cp";
import { validatePackageLicense } from "./spdx_parser.cp";

pub const MAX_VALIDATION_ISSUES: usize = 32;

pub enum ValidationLevel {
    err,
    warn,
}

pub struct ValidationIssue {
    pub level: ValidationLevel = .warn,
    pub field: SmallStr = SmallStr{},
    pub message: LongStr = LongStr{},
}

pub struct PackageValidationReport {
    pub issues: [MAX_VALIDATION_ISSUES]ValidationIssue = std.mem.zeroes([MAX_VALIDATION_ISSUES]ValidationIssue),
    pub count: usize = 0,
    pub error_count: usize = 0,
    pub warning_count: usize = 0,

    pub fn addError(*_, field: []const u8, msg: []const u8) {
        _.error_count += 1;
        if (_.count < MAX_VALIDATION_ISSUES) {
            let iss = ValidationIssue{};
            iss.level = .err;
            iss.field.set(field);
            iss.message.set(msg);
            _.issues[_.count] = iss;
            _.count += 1;
        }
    }

    pub fn addWarning(*_, field: []const u8, msg: []const u8) {
        _.warning_count += 1;
        if (_.count < MAX_VALIDATION_ISSUES) {
            let iss = ValidationIssue{};
            iss.level = .warn;
            iss.field.set(field);
            iss.message.set(msg);
            _.issues[_.count] = iss;
            _.count += 1;
        }
    }

    pub fn isPublishable(): bool {
        return _.error_count == 0;
    }
}

/// Validates a `PackageManifest` for correctness and registry publishability.
pub fn validateManifestForPublish(m: PackageManifest): PackageValidationReport {
    let rep = PackageValidationReport{};

    // 1. Private package guard
    if (m.is_private) {
        rep.addError("private", "Package has \"private\": true and cannot be published");
    }

    // 2. Package name validation
    const nval = validatePackageName(m.name.slice());
    if (!nval.valid_for_old_packages) {
        const msg = if (nval.error_count > 0) nval.errors[0].slice() else "Invalid package name";
        rep.addError("name", msg);
    } else if (!nval.valid_for_new_packages) {
        const msg = if (nval.warning_count > 0) nval.warnings[0].slice() else "Package name has legacy warnings";
        rep.addWarning("name", msg);
    }

    // 3. Version validation
    if (m.version.isEmpty()) {
        rep.addError("version", "Missing required \"version\" field");
    } else if (parseSemVer(m.version.slice()) == null) {
        rep.addError("version", "Version is not valid SemVer 2.0");
    }

    // 4. License validation (SPDX)
    if (m.license.isEmpty()) {
        rep.addWarning("license", "Missing \"license\" field (recommended: SPDX identifier or UNLICENSED)");
    } else {
        const lval = validatePackageLicense(m.license.slice());
        if (!lval.valid) {
            rep.addWarning("license", if (!lval.error_msg.isEmpty()) lval.error_msg.slice() else "Invalid SPDX license expression");
        }
    }

    // 5. Description & repository recommendations
    if (m.description.isEmpty()) {
        rep.addWarning("description", "Missing \"description\" field");
    }
    if (m.repository.isEmpty()) {
        rep.addWarning("repository", "Missing \"repository\" field");
    } else {
        const rurl = m.repository.url.slice();
        if (!startsWithIgnoreCase(rurl, "https://") and !startsWithIgnoreCase(rurl, "git+") and !startsWithIgnoreCase(rurl, "git://")) {
            rep.addWarning("repository", "Repository URL should use https:// or git+https://");
        }
    }

    // 6. Module type check
    if (!m.module_type.isEmpty() and !m.module_type.eql("commonjs") and !m.module_type.eql("module")) {
        rep.addError("type", "Invalid \"type\" field (expected \"commonjs\" or \"module\")");
    }

    // 7. Dependencies & self-dependency check
    let i: usize = 0;
    while (i < m.dep_count) {
        const dep = m.deps[i];
        if (!m.name.isEmpty() and dep.name.eql(m.name.slice())) {
            rep.addError("dependencies", "Package cannot depend on itself");
        }
        const parsed = parsePackageNameAndSpec(dep.name.slice(), dep.spec.slice());
        if (!parsed.valid) {
            let msg = LongStr.from("Invalid dependency spec for ");
            msg.append(dep.name.slice());
            rep.addError("dependencies", msg.slice());
        }
        if (dep.dep_type == .prod and (parsed.spec_type == .file or parsed.spec_type == .directory)) {
            let msg = LongStr.from("Published production dependency uses local file: spec: ");
            msg.append(dep.name.slice());
            rep.addWarning("dependencies", msg.slice());
        }
        i += 1;
    }

    // 8. Bin path sanity check
    let b: usize = 0;
    while (b < m.bin_count) {
        const bp = m.bins[b].path.slice();
        if (bp.len == 0 or bp[0] == '/' or std.mem.indexOf(u8, bp, "..") != null) {
            rep.addError("bin", "Bin entry path must be a relative path inside the package");
        }
        b += 1;
    }

    // 9. Engines SemVer range validation
    let e: usize = 0;
    while (e < m.engine_count) {
        if (!isValidRange(m.engines[e].range.slice())) {
            rep.addWarning("engines", "Engine range is not a valid SemVer range");
        }
        e += 1;
    }

    return rep;
}

/// Renders a `PackageValidationReport` into human-readable lines.
pub fn formatValidationReport(rep: PackageValidationReport, out: *HugeStr) {
    out.clear();
    if (rep.count == 0) {
        out.set("package.json validation passed with 0 issues.");
        return;
    }
    let i: usize = 0;
    while (i < rep.count) {
        if (i > 0) out.appendByte('\n');
        const iss = rep.issues[i];
        out.append(if (iss.level == .err) "ERROR [" else "WARN  [");
        out.append(iss.field.slice());
        out.append("]: ");
        out.append(iss.message.slice());
        i += 1;
    }
}
