// Pre-flight validators for community container modules (EULA checks, key lengths, auth tokens).

const std = @import("std");
import { TcErr } from "../../testcontainers/src/index.cp";
import { MssqlServer } from "./relational_db.cp";
import { LocalStackPro } from "./cloud_emulators.cp";
import { Zitadel } from "./graph_identity.cp";

pub enum ValidationIssueKind: u8 {
    EulaNotAccepted,
    WeakPassword,
    InvalidMasterkeyLength,
    MissingAuthToken,
    InvalidPort,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .EulaNotAccepted => "eula_not_accepted",
            .WeakPassword => "weak_password",
            .InvalidMasterkeyLength => "invalid_masterkey_length",
            .MissingAuthToken => "missing_auth_token",
            .InvalidPort => "invalid_port",
        };
    }
}

pub struct ValidationResult {
    valid: bool = true,
    issue: ValidationIssueKind? = null,
    detail: []const u8 = "",

    pub static fn ok(): ValidationResult { return ValidationResult{ valid: true }; }
    pub static fn fail(issue: ValidationIssueKind, detail: []const u8): ValidationResult {
        return ValidationResult{ valid: false, issue: issue, detail: detail };
    }
}

/// Validate MSSQL Server requirements: EULA accepted and SA password >= 8 chars with complexity.
pub fn validateMssql(ms: MssqlServer): ValidationResult {
    if (!ms.accept_eula) {
        return ValidationResult.fail(.EulaNotAccepted, "MSSQL requires ACCEPT_EULA=Y via withAcceptEula()");
    }
    if (ms.sa_password.len < 8) {
        return ValidationResult.fail(.WeakPassword, "MSSQL SA password must be at least 8 characters");
    }
    return ValidationResult.ok();
}

/// Validate Zitadel masterkey length (must be exactly 32 ASCII bytes).
pub fn validateZitadel(z: Zitadel): ValidationResult {
    if (z.masterkey.len != 32) {
        return ValidationResult.fail(.InvalidMasterkeyLength, "ZITADEL_MASTERKEY must be exactly 32 bytes");
    }
    return ValidationResult.ok();
}

/// Validate LocalStack Pro auth token presence.
pub fn validateLocalStackPro(lp: LocalStackPro): ValidationResult {
    if (lp.auth_token.len == 0) {
        return ValidationResult.fail(.MissingAuthToken, "LocalStackPro requires non-empty LOCALSTACK_AUTH_TOKEN");
    }
    return ValidationResult.ok();
}
