// SPDX license expression parser, validator, and OSI/FSF/copyleft license database.
// Ported from npm@12.2.3 (spdx-expression-parse, spdx-correct, validate-npm-package-license).
const std = @import("std");
import {
    TinyStr,
    SmallStr,
    MedStr,
    LongStr,
    trimAscii,
    eqlIgnoreCase,
    startsWithIgnoreCase,
} from "./types.cp";

pub enum LicenseCategory {
    permissive,
    weak_copyleft,
    strong_copyleft,
    public_domain,
    proprietary,
    unknown,
}

pub fn licenseCategoryName(c: LicenseCategory): []const u8 {
    return switch (c) {
        .permissive => "permissive",
        .weak_copyleft => "weak-copyleft",
        .strong_copyleft => "strong-copyleft",
        .public_domain => "public-domain",
        .proprietary => "proprietary",
        .unknown => "unknown",
    };
}

pub struct SpdxLicenseEntry {
    pub id: []const u8,
    pub name: []const u8,
    pub osi_approved: bool,
    pub fsf_libre: bool,
    pub category: LicenseCategory,
}

pub const SPDX_LICENSES: [56]SpdxLicenseEntry = .{
    .{ .id = "0BSD", .name = "BSD Zero Clause License", .osi_approved = true, .fsf_libre = false, .category = .permissive },
    .{ .id = "AFL-2.1", .name = "Academic Free License v2.1", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "AFL-3.0", .name = "Academic Free License v3.0", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "AGPL-3.0-only", .name = "GNU Affero General Public License v3.0 only", .osi_approved = true, .fsf_libre = true, .category = .strong_copyleft },
    .{ .id = "AGPL-3.0-or-later", .name = "GNU Affero General Public License v3.0 or later", .osi_approved = true, .fsf_libre = true, .category = .strong_copyleft },
    .{ .id = "Apache-1.1", .name = "Apache License 1.1", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "Apache-2.0", .name = "Apache License 2.0", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "Artistic-1.0", .name = "Artistic License 1.0", .osi_approved = true, .fsf_libre = false, .category = .permissive },
    .{ .id = "Artistic-2.0", .name = "Artistic License 2.0", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "BlueOak-1.0.0", .name = "Blue Oak Model License 1.0.0", .osi_approved = true, .fsf_libre = false, .category = .permissive },
    .{ .id = "BSD-1-Clause", .name = "BSD 1-Clause License", .osi_approved = true, .fsf_libre = false, .category = .permissive },
    .{ .id = "BSD-2-Clause", .name = "BSD 2-Clause Simplified License", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "BSD-2-Clause-Patent", .name = "BSD-2-Clause Plus Patent License", .osi_approved = true, .fsf_libre = false, .category = .permissive },
    .{ .id = "BSD-3-Clause", .name = "BSD 3-Clause New or Revised License", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "BSD-3-Clause-Clear", .name = "BSD 3-Clause Clear License", .osi_approved = false, .fsf_libre = true, .category = .permissive },
    .{ .id = "BSD-4-Clause", .name = "BSD 4-Clause Original License", .osi_approved = false, .fsf_libre = true, .category = .permissive },
    .{ .id = "BSL-1.0", .name = "Boost Software License 1.0", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "CC0-1.0", .name = "Creative Commons Zero v1.0 Universal", .osi_approved = false, .fsf_libre = true, .category = .public_domain },
    .{ .id = "CC-BY-3.0", .name = "Creative Commons Attribution 3.0", .osi_approved = false, .fsf_libre = false, .category = .permissive },
    .{ .id = "CC-BY-4.0", .name = "Creative Commons Attribution 4.0", .osi_approved = false, .fsf_libre = false, .category = .permissive },
    .{ .id = "CC-BY-SA-4.0", .name = "Creative Commons Attribution Share Alike 4.0", .osi_approved = false, .fsf_libre = false, .category = .strong_copyleft },
    .{ .id = "CDDL-1.0", .name = "Common Development and Distribution License 1.0", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "CDDL-1.1", .name = "Common Development and Distribution License 1.1", .osi_approved = false, .fsf_libre = false, .category = .weak_copyleft },
    .{ .id = "CPL-1.0", .name = "Common Public License 1.0", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "EPL-1.0", .name = "Eclipse Public License 1.0", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "EPL-2.0", .name = "Eclipse Public License 2.0", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "EUPL-1.2", .name = "European Union Public License 1.2", .osi_approved = true, .fsf_libre = false, .category = .strong_copyleft },
    .{ .id = "GPL-2.0-only", .name = "GNU General Public License v2.0 only", .osi_approved = true, .fsf_libre = true, .category = .strong_copyleft },
    .{ .id = "GPL-2.0-or-later", .name = "GNU General Public License v2.0 or later", .osi_approved = true, .fsf_libre = true, .category = .strong_copyleft },
    .{ .id = "GPL-3.0-only", .name = "GNU General Public License v3.0 only", .osi_approved = true, .fsf_libre = true, .category = .strong_copyleft },
    .{ .id = "GPL-3.0-or-later", .name = "GNU General Public License v3.0 or later", .osi_approved = true, .fsf_libre = true, .category = .strong_copyleft },
    .{ .id = "ISC", .name = "ISC License", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "LGPL-2.1-only", .name = "GNU Lesser General Public License v2.1 only", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "LGPL-2.1-or-later", .name = "GNU Lesser General Public License v2.1 or later", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "LGPL-3.0-only", .name = "GNU Lesser General Public License v3.0 only", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "LGPL-3.0-or-later", .name = "GNU Lesser General Public License v3.0 or later", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "MIT", .name = "MIT License", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "MIT-0", .name = "MIT No Attribution", .osi_approved = true, .fsf_libre = false, .category = .permissive },
    .{ .id = "MPL-1.1", .name = "Mozilla Public License 1.1", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "MPL-2.0", .name = "Mozilla Public License 2.0", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "MS-PL", .name = "Microsoft Public License", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "NCSA", .name = "University of Illinois/NCSA Open Source License", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "OFL-1.1", .name = "SIL Open Font License 1.1", .osi_approved = true, .fsf_libre = true, .category = .weak_copyleft },
    .{ .id = "OSL-3.0", .name = "Open Software License 3.0", .osi_approved = true, .fsf_libre = true, .category = .strong_copyleft },
    .{ .id = "PostgreSQL", .name = "PostgreSQL License", .osi_approved = true, .fsf_libre = false, .category = .permissive },
    .{ .id = "PSF-2.0", .name = "Python Software Foundation License 2.0", .osi_approved = false, .fsf_libre = false, .category = .permissive },
    .{ .id = "Python-2.0", .name = "Python License 2.0", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "Ruby", .name = "Ruby License", .osi_approved = false, .fsf_libre = true, .category = .permissive },
    .{ .id = "UPL-1.0", .name = "Universal Permissive License v1.0", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "Unlicense", .name = "The Unlicense", .osi_approved = true, .fsf_libre = true, .category = .public_domain },
    .{ .id = "W3C", .name = "W3C Software Notice and License", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "WTFPL", .name = "Do What The F*ck You Want To Public License", .osi_approved = false, .fsf_libre = true, .category = .public_domain },
    .{ .id = "X11", .name = "X11 License", .osi_approved = false, .fsf_libre = true, .category = .permissive },
    .{ .id = "Zlib", .name = "zlib License", .osi_approved = true, .fsf_libre = true, .category = .permissive },
    .{ .id = "ZPL-2.1", .name = "Zope Public License 2.1", .osi_approved = false, .fsf_libre = true, .category = .permissive },
    .{ .id = "UNLICENSED", .name = "Unlicensed Proprietary Software", .osi_approved = false, .fsf_libre = false, .category = .proprietary },
};

pub fn lookupSpdxLicense(id: []const u8): SpdxLicenseEntry? {
    let i: usize = 0;
    while (i < SPDX_LICENSES.len) {
        if (std.mem.eql(u8, SPDX_LICENSES[i].id, id)) return SPDX_LICENSES[i];
        i += 1;
    }
    return null;
}

/// Case-insensitive SPDX license ID correction (mirrors `spdx-correct`).
pub fn correctSpdxLicenseId(raw: []const u8): ([]const u8)? {
    const s = trimAscii(raw);
    if (s.len == 0) return null;
    let i: usize = 0;
    while (i < SPDX_LICENSES.len) {
        if (eqlIgnoreCase(SPDX_LICENSES[i].id, s)) return SPDX_LICENSES[i].id;
        i += 1;
    }
    if (eqlIgnoreCase(s, "Apache 2.0") or eqlIgnoreCase(s, "Apache2")) return "Apache-2.0";
    if (eqlIgnoreCase(s, "BSD") or eqlIgnoreCase(s, "BSD-3")) return "BSD-3-Clause";
    if (eqlIgnoreCase(s, "BSD-2")) return "BSD-2-Clause";
    if (eqlIgnoreCase(s, "GPLv3") or eqlIgnoreCase(s, "GPL-3.0")) return "GPL-3.0-only";
    if (eqlIgnoreCase(s, "GPLv2") or eqlIgnoreCase(s, "GPL-2.0")) return "GPL-2.0-only";
    if (eqlIgnoreCase(s, "LGPL-3.0")) return "LGPL-3.0-only";
    if (eqlIgnoreCase(s, "LGPL-2.1")) return "LGPL-2.1-only";
    return null;
}

pub struct SpdxValidationResult {
    pub valid: bool = false,
    pub valid_for_new_packages: bool = false,
    pub is_spdx: bool = false,
    pub is_unlicensed: bool = false,
    pub is_file_ref: bool = false,
    pub license_count: usize = 0,
    pub has_copyleft: bool = false,
    pub error_msg: MedStr = MedStr{},
}

/// Validates an npm `package.json` `license` field (SPDX expression, `UNLICENSED`, or `SEE LICENSE IN <file>`).
pub fn validatePackageLicense(raw: []const u8): SpdxValidationResult {
    const s = trimAscii(raw);
    let res = SpdxValidationResult{};
    if (s.len == 0) {
        res.error_msg.set("License field is empty");
        return res;
    }
    if (std.mem.eql(u8, s, "UNLICENSED")) {
        res.valid = true;
        res.valid_for_new_packages = true;
        res.is_unlicensed = true;
        return res;
    }
    if (std.mem.startsWith(u8, s, "SEE LICENSE IN ") and s.len > 15) {
        res.valid = true;
        res.valid_for_new_packages = true;
        res.is_file_ref = true;
        return res;
    }

    // Tokenize and validate SPDX expression: balanced parens, known IDs, AND/OR/WITH operators
    let paren_depth: i32 = 0;
    let expect_operand = true;
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len and (s[i] == ' ' or s[i] == '\t')) i += 1;
        if (i >= s.len) break;
        if (s[i] == '(') {
            if (!expect_operand) {
                res.error_msg.set("Unexpected '(' in SPDX expression");
                return res;
            }
            paren_depth += 1;
            i += 1;
            continue;
        }
        if (s[i] == ')') {
            if (expect_operand or paren_depth <= 0) {
                res.error_msg.set("Unmatched ')' in SPDX expression");
                return res;
            }
            paren_depth -= 1;
            i += 1;
            continue;
        }
        const start = i;
        while (i < s.len and s[i] != ' ' and s[i] != '\t' and s[i] != '(' and s[i] != ')') i += 1;
        const tok = s[start..i];

        if (std.mem.eql(u8, tok, "AND") or std.mem.eql(u8, tok, "OR") or std.mem.eql(u8, tok, "WITH")) {
            if (expect_operand) {
                res.error_msg.set("Unexpected operator in SPDX expression");
                return res;
            }
            expect_operand = true;
        } else {
            if (!expect_operand) {
                res.error_msg.set("Missing AND/OR operator between licenses");
                return res;
            }
            const clean_tok = if (tok.len > 1 and tok[tok.len - 1] == '+') tok[0 .. tok.len - 1] else tok;
            if (entry := lookupSpdxLicense(clean_tok)) {
                res.license_count += 1;
                if (entry.category == .strong_copyleft or entry.category == .weak_copyleft) {
                    res.has_copyleft = true;
                }
            } else if (std.mem.startsWith(u8, clean_tok, "LicenseRef-")) {
                res.license_count += 1;
            } else {
                res.error_msg.set("Unknown SPDX license identifier");
                return res;
            }
            expect_operand = false;
        }
    }

    if (paren_depth != 0) {
        res.error_msg.set("Unclosed parenthesis in SPDX expression");
        return res;
    }
    if (expect_operand or res.license_count == 0) {
        res.error_msg.set("Incomplete SPDX expression");
        return res;
    }

    res.valid = true;
    res.valid_for_new_packages = true;
    res.is_spdx = true;
    return res;
}
