// packages/utoipa-gen/src/cargo_spdx_info.cp — Cargo package metadata & SPDX license resolver for OpenAPI Info
// Ported from crates.io/utoipa-gen@6.0.1 (src/openapi/info.rs)

import { TextBuf, trimAscii, strEq } from "./text_buf.cp";
import { InfoSpec, ContactSpec, LicenseSpec } from "./openapi_info_server.cp";

/// SPDX license registry entry used to populate OpenAPI 3.1 `info.license`.
pub struct SpdxLicenseEntry {
    pub id: string;
    pub full_name: string;
    pub url: string;
    pub osi_approved: bool;
    pub permissive: bool;
}

/// Looks up an SPDX license identifier (or dual-license expression) in the registry.
pub fn lookupSpdxLicense(id: string): SpdxLicenseEntry? {
    if (strEq(id, "MIT")) {
        return SpdxLicenseEntry {
            id: "MIT",
            full_name: "MIT License",
            url: "https://opensource.org/licenses/MIT",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "Apache-2.0")) {
        return SpdxLicenseEntry {
            id: "Apache-2.0",
            full_name: "Apache License 2.0",
            url: "https://www.apache.org/licenses/LICENSE-2.0",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "BSD-2-Clause")) {
        return SpdxLicenseEntry {
            id: "BSD-2-Clause",
            full_name: "BSD 2-Clause Simplified License",
            url: "https://opensource.org/licenses/BSD-2-Clause",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "BSD-3-Clause")) {
        return SpdxLicenseEntry {
            id: "BSD-3-Clause",
            full_name: "BSD 3-Clause New or Revised License",
            url: "https://opensource.org/licenses/BSD-3-Clause",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "ISC")) {
        return SpdxLicenseEntry {
            id: "ISC",
            full_name: "ISC License",
            url: "https://opensource.org/licenses/ISC",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "MPL-2.0")) {
        return SpdxLicenseEntry {
            id: "MPL-2.0",
            full_name: "Mozilla Public License 2.0",
            url: "https://www.mozilla.org/en-US/MPL/2.0/",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "GPL-2.0-only")) {
        return SpdxLicenseEntry {
            id: "GPL-2.0-only",
            full_name: "GNU General Public License v2.0 only",
            url: "https://www.gnu.org/licenses/old-licenses/gpl-2.0.html",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "GPL-2.0-or-later")) {
        return SpdxLicenseEntry {
            id: "GPL-2.0-or-later",
            full_name: "GNU General Public License v2.0 or later",
            url: "https://www.gnu.org/licenses/old-licenses/gpl-2.0.html",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "GPL-3.0-only")) {
        return SpdxLicenseEntry {
            id: "GPL-3.0-only",
            full_name: "GNU General Public License v3.0 only",
            url: "https://www.gnu.org/licenses/gpl-3.0.html",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "GPL-3.0-or-later")) {
        return SpdxLicenseEntry {
            id: "GPL-3.0-or-later",
            full_name: "GNU General Public License v3.0 or later",
            url: "https://www.gnu.org/licenses/gpl-3.0.html",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "LGPL-2.1-only")) {
        return SpdxLicenseEntry {
            id: "LGPL-2.1-only",
            full_name: "GNU Lesser General Public License v2.1 only",
            url: "https://www.gnu.org/licenses/old-licenses/lgpl-2.1.html",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "LGPL-3.0-only")) {
        return SpdxLicenseEntry {
            id: "LGPL-3.0-only",
            full_name: "GNU Lesser General Public License v3.0 only",
            url: "https://www.gnu.org/licenses/lgpl-3.0.html",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "AGPL-3.0-only")) {
        return SpdxLicenseEntry {
            id: "AGPL-3.0-only",
            full_name: "GNU Affero General Public License v3.0 only",
            url: "https://www.gnu.org/licenses/agpl-3.0.html",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "Unlicense")) {
        return SpdxLicenseEntry {
            id: "Unlicense",
            full_name: "The Unlicense",
            url: "https://unlicense.org/",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "CC0-1.0")) {
        return SpdxLicenseEntry {
            id: "CC0-1.0",
            full_name: "Creative Commons Zero v1.0 Universal",
            url: "https://creativecommons.org/publicdomain/zero/1.0/",
            osi_approved: false,
            permissive: true,
        };
    }
    if (strEq(id, "Zlib")) {
        return SpdxLicenseEntry {
            id: "Zlib",
            full_name: "zlib License",
            url: "https://opensource.org/licenses/Zlib",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "BSL-1.0")) {
        return SpdxLicenseEntry {
            id: "BSL-1.0",
            full_name: "Boost Software License 1.0",
            url: "https://www.boost.org/LICENSE_1_0.txt",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "0BSD")) {
        return SpdxLicenseEntry {
            id: "0BSD",
            full_name: "BSD Zero Clause License",
            url: "https://opensource.org/licenses/0BSD",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "BlueOak-1.0.0")) {
        return SpdxLicenseEntry {
            id: "BlueOak-1.0.0",
            full_name: "Blue Oak Model License 1.0.0",
            url: "https://blueoakcouncil.org/license/1.0.0",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "EPL-2.0")) {
        return SpdxLicenseEntry {
            id: "EPL-2.0",
            full_name: "Eclipse Public License 2.0",
            url: "https://www.eclipse.org/legal/epl-2.0/",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "EUPL-1.2")) {
        return SpdxLicenseEntry {
            id: "EUPL-1.2",
            full_name: "European Union Public License 1.2",
            url: "https://joinup.ec.europa.eu/collection/eupl/eupl-text-eupl-12",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "CDDL-1.0")) {
        return SpdxLicenseEntry {
            id: "CDDL-1.0",
            full_name: "Common Development and Distribution License 1.0",
            url: "https://opensource.org/licenses/CDDL-1.0",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "Artistic-2.0")) {
        return SpdxLicenseEntry {
            id: "Artistic-2.0",
            full_name: "Artistic License 2.0",
            url: "https://opensource.org/licenses/Artistic-2.0",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "PostgreSQL")) {
        return SpdxLicenseEntry {
            id: "PostgreSQL",
            full_name: "PostgreSQL License",
            url: "https://opensource.org/licenses/PostgreSQL",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "Python-2.0")) {
        return SpdxLicenseEntry {
            id: "Python-2.0",
            full_name: "Python License 2.0",
            url: "https://opensource.org/licenses/Python-2.0",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "Ruby")) {
        return SpdxLicenseEntry {
            id: "Ruby",
            full_name: "Ruby License",
            url: "https://www.ruby-lang.org/en/about/license.txt",
            osi_approved: false,
            permissive: true,
        };
    }
    if (strEq(id, "WTFPL")) {
        return SpdxLicenseEntry {
            id: "WTFPL",
            full_name: "Do What The F*ck You Want To Public License",
            url: "http://www.wtfpl.net/",
            osi_approved: false,
            permissive: true,
        };
    }
    if (strEq(id, "UPL-1.0")) {
        return SpdxLicenseEntry {
            id: "UPL-1.0",
            full_name: "Universal Permissive License v1.0",
            url: "https://opensource.org/licenses/UPL",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "NCSA")) {
        return SpdxLicenseEntry {
            id: "NCSA",
            full_name: "University of Illinois/NCSA Open Source License",
            url: "https://opensource.org/licenses/NCSA",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "AFL-3.0")) {
        return SpdxLicenseEntry {
            id: "AFL-3.0",
            full_name: "Academic Free License v3.0",
            url: "https://opensource.org/licenses/AFL-3.0",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "MS-PL")) {
        return SpdxLicenseEntry {
            id: "MS-PL",
            full_name: "Microsoft Public License",
            url: "https://opensource.org/licenses/MS-PL",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "MS-RL")) {
        return SpdxLicenseEntry {
            id: "MS-RL",
            full_name: "Microsoft Reciprocal License",
            url: "https://opensource.org/licenses/MS-RL",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "OFL-1.1")) {
        return SpdxLicenseEntry {
            id: "OFL-1.1",
            full_name: "SIL Open Font License 1.1",
            url: "https://opensource.org/licenses/OFL-1.1",
            osi_approved: true,
            permissive: false,
        };
    }
    if (strEq(id, "CC-BY-4.0")) {
        return SpdxLicenseEntry {
            id: "CC-BY-4.0",
            full_name: "Creative Commons Attribution 4.0 International",
            url: "https://creativecommons.org/licenses/by/4.0/",
            osi_approved: false,
            permissive: true,
        };
    }
    if (strEq(id, "CC-BY-SA-4.0")) {
        return SpdxLicenseEntry {
            id: "CC-BY-SA-4.0",
            full_name: "Creative Commons Attribution Share Alike 4.0",
            url: "https://creativecommons.org/licenses/by-sa/4.0/",
            osi_approved: false,
            permissive: false,
        };
    }
    if (strEq(id, "MIT-0")) {
        return SpdxLicenseEntry {
            id: "MIT-0",
            full_name: "MIT No Attribution",
            url: "https://opensource.org/licenses/MIT-0",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "MIT OR Apache-2.0")) {
        return SpdxLicenseEntry {
            id: "MIT OR Apache-2.0",
            full_name: "Dual MIT or Apache-2.0 License",
            url: "https://opensource.org/licenses/MIT",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "Apache-2.0 OR MIT")) {
        return SpdxLicenseEntry {
            id: "Apache-2.0 OR MIT",
            full_name: "Dual Apache-2.0 or MIT License",
            url: "https://www.apache.org/licenses/LICENSE-2.0",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "Apache-2.0 WITH LLVM-exception")) {
        return SpdxLicenseEntry {
            id: "Apache-2.0 WITH LLVM-exception",
            full_name: "Apache 2.0 with LLVM Exception",
            url: "https://llvm.org/foundation/relicensing/LICENSE.txt",
            osi_approved: true,
            permissive: true,
        };
    }
    if (strEq(id, "Unicode-3.0")) {
        return SpdxLicenseEntry {
            id: "Unicode-3.0",
            full_name: "Unicode License v3",
            url: "https://www.unicode.org/license.txt",
            osi_approved: true,
            permissive: true,
        };
    }
    return null;
}

/// Snapshot of Cargo build-time environment variables (`CARGO_PKG_*`) used by `#[derive(OpenApi)]`
/// when explicit `info(...)` fields are omitted (matches `src/openapi/info.rs`).
pub struct CargoPkgMetadata {
    pub pkg_name: string;
    pub pkg_version: string;
    pub pkg_description: string;
    pub pkg_authors: string;
    pub pkg_license: string;
    pub pkg_repository: string;
    pub pkg_homepage: string;

    pub static fn new(name: string, version: string): CargoPkgMetadata {
        return CargoPkgMetadata {
            pkg_name: name,
            pkg_version: version,
            pkg_description: "",
            pkg_authors: "",
            pkg_license: "",
            pkg_repository: "",
            pkg_homepage: "",
        };
    }

    /// Populates an OpenAPI `InfoSpec` from Cargo metadata, resolving the first author
    /// into `ContactSpec` and SPDX license identifier into `LicenseSpec`.
    pub fn toInfoSpec(): InfoSpec {
        let info = InfoSpec.new(_.pkg_name, _.pkg_version);
        info.description = _.pkg_description;
        if (_.pkg_authors.len > 0) {
            // Take first author before ':' separator
            let end = _.pkg_authors.len;
            let i: usize = 0;
            while (i < _.pkg_authors.len) {
                if (_.pkg_authors[i] == 58) {
                    end = i;
                    break;
                }
                i += 1;
            }
            let first_author = trimAscii(_.pkg_authors[0..end]);
            info.contact = ContactSpec.parseAuthor(first_author);
            if (info.contact.url.len == 0 && _.pkg_homepage.len > 0) {
                info.contact.url = _.pkg_homepage;
            } else if (info.contact.url.len == 0 && _.pkg_repository.len > 0) {
                info.contact.url = _.pkg_repository;
            }
        }
        if (_.pkg_license.len > 0) {
            if (entry := lookupSpdxLicense(_.pkg_license)) {
                info.license = LicenseSpec {
                    name: entry.full_name,
                    identifier: entry.id,
                    url: entry.url,
                };
            } else {
                info.license = LicenseSpec.spdx(_.pkg_license, _.pkg_license);
            }
        }
        return info;
    }
}
