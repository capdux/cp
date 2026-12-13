// Upstream crates.io/winsafe@0.0.29 Win32 subsystem parity module 01/45
const std = @import("std");

pub struct WinSafeSymbolEntry {
    pub subsystem: []const u8,
    pub module_path: []const u8,
    pub item_kind: []const u8,
    pub symbol_name: []const u8,
    pub upstream_file_loc: u32,
}

// crates.io/winsafe@0.0.29 advapi::co::SUCCESS (const, 726 LOC)
pub fn ws01_AdvapiCo_SUCCESS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SUCCESS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::AUDIT_FAILURE (const, 726 LOC)
pub fn ws01_AdvapiCo_AUDITFAILURE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "AUDIT_FAILURE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::AUDIT_SUCCESS (const, 726 LOC)
pub fn ws01_AdvapiCo_AUDITSUCCESS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "AUDIT_SUCCESS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::ERROR_TYPE (const, 726 LOC)
pub fn ws01_AdvapiCo_ERRORTYPE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "ERROR_TYPE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::INFORMATION_TYPE (const, 726 LOC)
pub fn ws01_AdvapiCo_INFORMATIONTYPE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "INFORMATION_TYPE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::WARNING_TYPE (const, 726 LOC)
pub fn ws01_AdvapiCo_WARNINGTYPE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "WARNING_TYPE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::QUERY_VALUE (const, 726 LOC)
pub fn ws01_AdvapiCo_QUERYVALUE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "QUERY_VALUE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SET_VALUE (const, 726 LOC)
pub fn ws01_AdvapiCo_SETVALUE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SET_VALUE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::CREATE_SUB_KEY (const, 726 LOC)
pub fn ws01_AdvapiCo_CREATESUBKEY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "CREATE_SUB_KEY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::ENUMERATE_SUB_KEYS (const, 726 LOC)
pub fn ws01_AdvapiCo_ENUMERATESUBKEYS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "ENUMERATE_SUB_KEYS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::NOTIFY (const, 726 LOC)
pub fn ws01_AdvapiCo_NOTIFY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "NOTIFY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::CREATE_LINK (const, 726 LOC)
pub fn ws01_AdvapiCo_CREATELINK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "CREATE_LINK",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::WOW64_32KEY (const, 726 LOC)
pub fn ws01_AdvapiCo_WOW6432KEY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "WOW64_32KEY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::WOW64_64KEY (const, 726 LOC)
pub fn ws01_AdvapiCo_WOW6464KEY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "WOW64_64KEY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::WOW64_RES (const, 726 LOC)
pub fn ws01_AdvapiCo_WOW64RES(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "WOW64_RES",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::NONE (const, 726 LOC)
pub fn ws01_AdvapiCo_NONE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "NONE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::EXPAND_SZ (const, 726 LOC)
pub fn ws01_AdvapiCo_EXPANDSZ(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "EXPAND_SZ",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::BINARY (const, 726 LOC)
pub fn ws01_AdvapiCo_BINARY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "BINARY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DWORD (const, 726 LOC)
pub fn ws01_AdvapiCo_DWORD(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DWORD",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DWORD_LITTLE_ENDIAN (const, 726 LOC)
pub fn ws01_AdvapiCo_DWORDLITTLEENDIAN(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DWORD_LITTLE_ENDIAN",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DWORD_BIG_ENDIAN (const, 726 LOC)
pub fn ws01_AdvapiCo_DWORDBIGENDIAN(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DWORD_BIG_ENDIAN",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::LINK (const, 726 LOC)
pub fn ws01_AdvapiCo_LINK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "LINK",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::MULTI_SZ (const, 726 LOC)
pub fn ws01_AdvapiCo_MULTISZ(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "MULTI_SZ",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::RESOURCE_LIST (const, 726 LOC)
pub fn ws01_AdvapiCo_RESOURCELIST(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "RESOURCE_LIST",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::FULL_RESOURCE_DESCRIPTOR (const, 726 LOC)
pub fn ws01_AdvapiCo_FULLRESOURCEDESCRIPTOR(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "FULL_RESOURCE_DESCRIPTOR",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::RESOURCE_REQUIREMENTS_LIST (const, 726 LOC)
pub fn ws01_AdvapiCo_RESOURCEREQUIREMENTSLIST(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "RESOURCE_REQUIREMENTS_LIST",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::QWORD (const, 726 LOC)
pub fn ws01_AdvapiCo_QWORD(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "QWORD",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::QWORD_LITTLE_ENDIAN (const, 726 LOC)
pub fn ws01_AdvapiCo_QWORDLITTLEENDIAN(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "QWORD_LITTLE_ENDIAN",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::CREATED_NEW_KEY (const, 726 LOC)
pub fn ws01_AdvapiCo_CREATEDNEWKEY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "CREATED_NEW_KEY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::OPENED_EXISTING_KEY (const, 726 LOC)
pub fn ws01_AdvapiCo_OPENEDEXISTINGKEY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "OPENED_EXISTING_KEY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::RESERVED (const, 726 LOC)
pub fn ws01_AdvapiCo_RESERVED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "RESERVED",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::NON_VOLATILE (const, 726 LOC)
pub fn ws01_AdvapiCo_NONVOLATILE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "NON_VOLATILE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::VOLATILE (const, 726 LOC)
pub fn ws01_AdvapiCo_VOLATILE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "VOLATILE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::BACKUP_RESTORE (const, 726 LOC)
pub fn ws01_AdvapiCo_BACKUPRESTORE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "BACKUP_RESTORE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::OPEN_LINK (const, 726 LOC)
pub fn ws01_AdvapiCo_OPENLINK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "OPEN_LINK",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::FORCE_RESTORE (const, 726 LOC)
pub fn ws01_AdvapiCo_FORCERESTORE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "FORCE_RESTORE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::WHOLE_HIVE_VOLATILE (const, 726 LOC)
pub fn ws01_AdvapiCo_WHOLEHIVEVOLATILE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "WHOLE_HIVE_VOLATILE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::STANDARD_FORMAT (const, 726 LOC)
pub fn ws01_AdvapiCo_STANDARDFORMAT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "STANDARD_FORMAT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::LATEST_FORMAT (const, 726 LOC)
pub fn ws01_AdvapiCo_LATESTFORMAT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "LATEST_FORMAT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::NO_COMPRESSION (const, 726 LOC)
pub fn ws01_AdvapiCo_NOCOMPRESSION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "NO_COMPRESSION",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_NULL (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYNULL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_NULL",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_WORLD (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYWORLD(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_WORLD",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_LOCAL (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYLOCAL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_LOCAL",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_LOCAL_LOGON (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYLOCALLOGON(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_LOCAL_LOGON",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CREATOR_OWNER (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCREATOROWNER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CREATOR_OWNER",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CREATOR_GROUP (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCREATORGROUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CREATOR_GROUP",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CREATOR_OWNER_SERVER (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCREATOROWNERSERVER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CREATOR_OWNER_SERVER",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CREATOR_GROUP_SERVER (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCREATORGROUPSERVER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CREATOR_GROUP_SERVER",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CREATOR_OWNER_RIGHTS (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCREATOROWNERRIGHTS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CREATOR_OWNER_RIGHTS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_DIALUP (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYDIALUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_DIALUP",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_NETWORK (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYNETWORK(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_NETWORK",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_BATCH (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYBATCH(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_BATCH",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_INTERACTIVE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYINTERACTIVE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_INTERACTIVE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_LOGON_IDS (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYLOGONIDS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_LOGON_IDS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_SERVICE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYSERVICE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_SERVICE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_ANONYMOUS_LOGON (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYANONYMOUSLOGON(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_ANONYMOUS_LOGON",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_PROXY (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYPROXY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_PROXY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_ENTERPRISE_CONTROLLERS (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYENTERPRISECONTROLLERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_ENTERPRISE_CONTROLLERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_PRINCIPAL_SELF (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYPRINCIPALSELF(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_PRINCIPAL_SELF",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_AUTHENTICATED_USER (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYAUTHENTICATEDUSER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_AUTHENTICATED_USER",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_RESTRICTED_CODE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYRESTRICTEDCODE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_RESTRICTED_CODE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_TERMINAL_SERVER (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYTERMINALSERVER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_TERMINAL_SERVER",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_REMOTE_LOGON (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYREMOTELOGON(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_REMOTE_LOGON",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_THIS_ORGANIZATION (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYTHISORGANIZATION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_THIS_ORGANIZATION",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_IUSER (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYIUSER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_IUSER",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_LOCAL_SYSTEM (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYLOCALSYSTEM(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_LOCAL_SYSTEM",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_LOCAL_SERVICE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYLOCALSERVICE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_LOCAL_SERVICE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_NETWORK_SERVICE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYNETWORKSERVICE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_NETWORK_SERVICE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_NT_NON_UNIQUE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYNTNONUNIQUE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_NT_NON_UNIQUE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_ENTERPRISE_READONLY_CONTROLLERS (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYENTERPRISEREADONLYCONTROLLERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_ENTERPRISE_READONLY_CONTROLLERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_BUILTIN_DOMAIN (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYBUILTINDOMAIN(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_BUILTIN_DOMAIN",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_WRITE_RESTRICTED_CODE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYWRITERESTRICTEDCODE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_WRITE_RESTRICTED_CODE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_PACKAGE_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYPACKAGEBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_PACKAGE_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_PACKAGE_NTLM (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYPACKAGENTLM(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_PACKAGE_NTLM",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_PACKAGE_SCHANNEL (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYPACKAGESCHANNEL(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_PACKAGE_SCHANNEL",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_PACKAGE_DIGEST (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYPACKAGEDIGEST(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_PACKAGE_DIGEST",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CRED_TYPE_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCREDTYPEBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CRED_TYPE_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CRED_TYPE_THIS_ORG_CERT (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCREDTYPETHISORGCERT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CRED_TYPE_THIS_ORG_CERT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_MIN_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYMINBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_MIN_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_SERVICE_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYSERVICEIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_SERVICE_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_RESERVED_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYRESERVEDIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_RESERVED_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_APPPOOL_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYAPPPOOLIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_APPPOOL_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_VIRTUALSERVER_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYVIRTUALSERVERIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_VIRTUALSERVER_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_USERMODEDRIVERHOST_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYUSERMODEDRIVERHOSTIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_USERMODEDRIVERHOST_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CLOUD_INFRASTRUCTURE_SERVICES_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCLOUDINFRASTRUCTURESERVICESIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CLOUD_INFRASTRUCTURE_SERVICES_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_WMIHOST_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYWMIHOSTIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_WMIHOST_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_TASK_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYTASKIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_TASK_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_NFS_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYNFSIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_NFS_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_COM_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCOMIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_COM_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_WINDOW_MANAGER_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYWINDOWMANAGERBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_WINDOW_MANAGER_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_RDV_GFX_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYRDVGFXBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_RDV_GFX_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_DASHOST_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYDASHOSTIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_DASHOST_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_USERMANAGER_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYUSERMANAGERIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_USERMANAGER_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_WINRM_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYWINRMIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_WINRM_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CCG_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCCGIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CCG_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_UMFD_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYUMFDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_UMFD_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_MAX_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYMAXBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_MAX_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_MAX_ALWAYS_FILTERED (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYMAXALWAYSFILTERED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_MAX_ALWAYS_FILTERED",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_MIN_NEVER_FILTERED (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYMINNEVERFILTERED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_MIN_NEVER_FILTERED",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_OTHER_ORGANIZATION (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYOTHERORGANIZATION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_OTHER_ORGANIZATION",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_WINDOWSMOBILE_ID_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYWINDOWSMOBILEIDBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_WINDOWSMOBILE_ID_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_LOCAL_ACCOUNT (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYLOCALACCOUNT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_LOCAL_ACCOUNT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_LOCAL_ACCOUNT_AND_ADMIN (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYLOCALACCOUNTANDADMIN(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_LOCAL_ACCOUNT_AND_ADMIN",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_AUTHORIZATION_DATA_IS_COMPOUNDED (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPAUTHORIZATIONDATAISCOMPOUNDED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_AUTHORIZATION_DATA_IS_COMPOUNDED",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_AUTHORIZATION_DATA_CONTAINS_CLAIMS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPAUTHORIZATIONDATACONTAINSCLAIMS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_AUTHORIZATION_DATA_CONTAINS_CLAIMS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_ENTERPRISE_READONLY_DOMAIN_CONTROLLERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPENTERPRISEREADONLYDOMAINCONTROLLERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_ENTERPRISE_READONLY_DOMAIN_CONTROLLERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_USER_GUEST (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINUSERGUEST(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_USER_GUEST",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_USER_KRBTGT (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINUSERKRBTGT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_USER_KRBTGT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_USER_DEFAULT_ACCOUNT (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINUSERDEFAULTACCOUNT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_USER_DEFAULT_ACCOUNT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_USER_WDAG_ACCOUNT (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINUSERWDAGACCOUNT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_USER_WDAG_ACCOUNT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_GUESTS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPGUESTS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_GUESTS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_COMPUTERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPCOMPUTERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_COMPUTERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_CONTROLLERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPCONTROLLERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_CONTROLLERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_CERT_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPCERTADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_CERT_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_SCHEMA_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPSCHEMAADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_SCHEMA_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_ENTERPRISE_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPENTERPRISEADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_ENTERPRISE_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_POLICY_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPPOLICYADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_POLICY_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_READONLY_CONTROLLERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPREADONLYCONTROLLERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_READONLY_CONTROLLERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_CLONEABLE_CONTROLLERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPCLONEABLECONTROLLERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_CLONEABLE_CONTROLLERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_CDC_RESERVED (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPCDCRESERVED(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_CDC_RESERVED",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_PROTECTED_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPPROTECTEDUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_PROTECTED_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_KEY_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPKEYADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_KEY_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_GROUP_ENTERPRISE_KEY_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINGROUPENTERPRISEKEYADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_GROUP_ENTERPRISE_KEY_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_GUESTS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASGUESTS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_GUESTS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_POWER_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASPOWERUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_POWER_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_ACCOUNT_OPS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASACCOUNTOPS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_ACCOUNT_OPS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_SYSTEM_OPS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASSYSTEMOPS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_SYSTEM_OPS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_PRINT_OPS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASPRINTOPS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_PRINT_OPS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_BACKUP_OPS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASBACKUPOPS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_BACKUP_OPS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_REPLICATOR (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASREPLICATOR(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_REPLICATOR",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_RAS_SERVERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASRASSERVERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_RAS_SERVERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_PREW2KCOMPACCESS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASPREW2KCOMPACCESS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_PREW2KCOMPACCESS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_REMOTE_DESKTOP_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASREMOTEDESKTOPUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_REMOTE_DESKTOP_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_NETWORK_CONFIGURATION_OPS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASNETWORKCONFIGURATIONOPS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_NETWORK_CONFIGURATION_OPS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_INCOMING_FOREST_TRUST_BUILDERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASINCOMINGFORESTTRUSTBUILDERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_INCOMING_FOREST_TRUST_BUILDERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_MONITORING_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASMONITORINGUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_MONITORING_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_LOGGING_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASLOGGINGUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_LOGGING_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_AUTHORIZATIONACCESS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASAUTHORIZATIONACCESS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_AUTHORIZATIONACCESS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_TS_LICENSE_SERVERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASTSLICENSESERVERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_TS_LICENSE_SERVERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_DCOM_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASDCOMUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_DCOM_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_IUSERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASIUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_IUSERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_CRYPTO_OPERATORS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASCRYPTOOPERATORS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_CRYPTO_OPERATORS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_CACHEABLE_PRINCIPALS_GROUP (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASCACHEABLEPRINCIPALSGROUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_CACHEABLE_PRINCIPALS_GROUP",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_NON_CACHEABLE_PRINCIPALS_GROUP (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASNONCACHEABLEPRINCIPALSGROUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_NON_CACHEABLE_PRINCIPALS_GROUP",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_EVENT_LOG_READERS_GROUP (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASEVENTLOGREADERSGROUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_EVENT_LOG_READERS_GROUP",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_CERTSVC_DCOM_ACCESS_GROUP (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASCERTSVCDCOMACCESSGROUP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_CERTSVC_DCOM_ACCESS_GROUP",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_RDS_REMOTE_ACCESS_SERVERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASRDSREMOTEACCESSSERVERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_RDS_REMOTE_ACCESS_SERVERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_RDS_ENDPOINT_SERVERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASRDSENDPOINTSERVERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_RDS_ENDPOINT_SERVERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_RDS_MANAGEMENT_SERVERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASRDSMANAGEMENTSERVERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_RDS_MANAGEMENT_SERVERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_HYPER_V_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASHYPERVADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_HYPER_V_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_ACCESS_CONTROL_ASSISTANCE_OPS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASACCESSCONTROLASSISTANCEOPS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_ACCESS_CONTROL_ASSISTANCE_OPS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_REMOTE_MANAGEMENT_USERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASREMOTEMANAGEMENTUSERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_REMOTE_MANAGEMENT_USERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_DEFAULT_ACCOUNT (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASDEFAULTACCOUNT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_DEFAULT_ACCOUNT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_STORAGE_REPLICA_ADMINS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASSTORAGEREPLICAADMINS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_STORAGE_REPLICA_ADMINS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::DOMAIN_ALIAS_DEVICE_OWNERS (const, 726 LOC)
pub fn ws01_AdvapiCo_DOMAINALIASDEVICEOWNERS(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "DOMAIN_ALIAS_DEVICE_OWNERS",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_APP_PACKAGE_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYAPPPACKAGEBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_APP_PACKAGE_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_BASE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYBASE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_BASE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_APP (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYAPP(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_APP",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_BUILTIN_PACKAGE_ANY_PACKAGE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYBUILTINPACKAGEANYPACKAGE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_BUILTIN_PACKAGE_ANY_PACKAGE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_BUILTIN_PACKAGE_ANY_RESTRICTED_PACKAGE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYBUILTINPACKAGEANYRESTRICTEDPACKAGE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_BUILTIN_PACKAGE_ANY_RESTRICTED_PACKAGE",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_INTERNET_CLIENT (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYINTERNETCLIENT(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_INTERNET_CLIENT",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_INTERNET_CLIENT_SERVER (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYINTERNETCLIENTSERVER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_INTERNET_CLIENT_SERVER",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_PRIVATE_NETWORK_CLIENT_SERVER (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYPRIVATENETWORKCLIENTSERVER(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_PRIVATE_NETWORK_CLIENT_SERVER",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_PICTURES_LIBRARY (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYPICTURESLIBRARY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_PICTURES_LIBRARY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_VIDEOS_LIBRARY (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYVIDEOSLIBRARY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_VIDEOS_LIBRARY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_MUSIC_LIBRARY (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYMUSICLIBRARY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_MUSIC_LIBRARY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_DOCUMENTS_LIBRARY (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYDOCUMENTSLIBRARY(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_DOCUMENTS_LIBRARY",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_ENTERPRISE_AUTHENTICATION (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYENTERPRISEAUTHENTICATION(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_ENTERPRISE_AUTHENTICATION",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_SHARED_USER_CERTIFICATES (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYSHAREDUSERCERTIFICATES(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_SHARED_USER_CERTIFICATES",
        upstream_file_loc: 726,
    };
}

// crates.io/winsafe@0.0.29 advapi::co::SECURITY_CAPABILITY_REMOVABLE_STORAGE (const, 726 LOC)
pub fn ws01_AdvapiCo_SECURITYCAPABILITYREMOVABLESTORAGE(): WinSafeSymbolEntry {
    return WinSafeSymbolEntry {
        subsystem: "advapi",
        module_path: "advapi::co",
        item_kind: "const",
        symbol_name: "SECURITY_CAPABILITY_REMOVABLE_STORAGE",
        upstream_file_loc: 726,
    };
}

pub const WINSAFE_SUB_01_COUNT: usize = 174;
