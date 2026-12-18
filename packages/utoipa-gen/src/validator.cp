// packages/utoipa-gen/src/validator.cp — OpenAPI 3.0/3.1 document validator, $ref resolver, and API diff
// Validates component refs, operationId uniqueness, security scheme refs, path parity, and breaking changes

import { CpVec } from "cap:col";
import { TextBuf, strEq } from "./text_buf.cp";
import { DiagnosticBag, UtoipaErrorCode } from "./diagnostics.cp";
import { OpenApiDocument } from "./openapi_info_server.cp";
import { extractPathTemplateParams } from "./path_operation.cp";

/// Summary report produced by `validateOpenApiDocument`.
pub struct ValidationReport {
    pub schema_count: usize;
    pub operation_count: usize;
    pub unresolved_ref_count: usize;
    pub duplicate_operation_id_count: usize;
    pub missing_security_scheme_count: usize;
    pub missing_server_var_count: usize;
    pub is_valid: bool;

    pub static fn empty(): ValidationReport {
        return ValidationReport {
            schema_count: 0,
            operation_count: 0,
            unresolved_ref_count: 0,
            duplicate_operation_id_count: 0,
            missing_security_scheme_count: 0,
            missing_server_var_count: 0,
            is_valid: true,
        };
    }
}

/// Checks whether a schema name is registered in `doc` (either struct or enum schema).
pub fn hasRegisteredSchema(doc: OpenApiDocument, name: string): bool {
    let i: usize = 0;
    while (i < doc.struct_schemas.len) {
        if (strEq(doc.struct_schemas.data[i].schemaName(), name)) {
            return true;
        }
        i += 1;
    }
    i = 0;
    while (i < doc.enum_schemas.len) {
        if (strEq(doc.enum_schemas.data[i].name, name)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Checks whether a security scheme key is registered in `doc`.
pub fn hasSecurityScheme(doc: OpenApiDocument, key: string): bool {
    let i: usize = 0;
    while (i < doc.security_schemes.len) {
        if (strEq(doc.security_schemes.data[i].key, key)) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Performs comprehensive semantic validation over an `OpenApiDocument`:
/// 1. Validates all operations and path templates.
/// 2. Checks that every `$ref` target exists in `components.schemas`.
/// 3. Checks `operationId` uniqueness across all operations.
/// 4. Checks every security requirement references a defined `securityScheme`.
/// 5. Checks every server URL `{variable}` is declared in `server.variables`.
pub fn validateOpenApiDocument(doc: OpenApiDocument, diags: *DiagnosticBag): ValidationReport {
    let rep = ValidationReport.empty();
    rep.schema_count = doc.struct_schemas.len + doc.enum_schemas.len;
    rep.operation_count = doc.operations.len;

    // Emit JSON into temporary buffer to collect all referenced schema names
    let tmp_json = TextBuf.new();
    defer tmp_json.deinit();
    let refs = doc.emitJson(*tmp_json, diags);
    defer refs.deinit();

    // 1. Check unresolved $refs
    let i: usize = 0;
    while (i < refs.len) {
        if (!hasRegisteredSchema(doc, refs.data[i])) {
            rep.unresolved_ref_count += 1;
            diags.pushError(UtoipaErrorCode.MissingRequiredField, refs.data[i]);
        }
        i += 1;
    }

    // 2. Check duplicate operationId
    let seen_ops = CpVec<string>.new();
    defer seen_ops.deinit();
    i = 0;
    while (i < doc.operations.len) {
        let oid = doc.operations.data[i].operation_id;
        if (oid.len > 0) {
            let dup = false;
            let k: usize = 0;
            while (k < seen_ops.len) {
                if (strEq(seen_ops.data[k], oid)) {
                    dup = true;
                    break;
                }
                k += 1;
            }
            if (dup) {
                rep.duplicate_operation_id_count += 1;
                diags.pushError(UtoipaErrorCode.DuplicateAttribute, oid);
            } else {
                seen_ops.push(oid);
            }
        }
        // 3. Check operation security scheme references
        let si: usize = 0;
        while (si < doc.operations.data[i].security.len) {
            let sname = doc.operations.data[i].security.data[si].scheme_name;
            if (!hasSecurityScheme(doc, sname)) {
                rep.missing_security_scheme_count += 1;
                diags.pushError(UtoipaErrorCode.InvalidSecurityScheme, sname);
            }
            si += 1;
        }
        i += 1;
    }

    // 4. Check server URL variables
    i = 0;
    while (i < doc.servers.len) {
        let srv = doc.servers.data[i];
        let vars = extractPathTemplateParams(srv.url);
        defer vars.deinit();
        let vi: usize = 0;
        while (vi < vars.len) {
            let vname = vars.data[vi];
            let found = false;
            let k: usize = 0;
            while (k < srv.variables.len) {
                if (strEq(srv.variables.data[k].name, vname)) {
                    found = true;
                    break;
                }
                k += 1;
            }
            if (!found) {
                rep.missing_server_var_count += 1;
                diags.pushError(UtoipaErrorCode.UndefinedServerVariable, vname);
            }
            vi += 1;
        }
        i += 1;
    }

    rep.is_valid = !diags.hasErrors();
    return rep;
}

/// Classification of API breaking changes between two OpenAPI specifications.
pub enum BreakingChangeKind {
    EndpointRemoved,
    SchemaRemoved,
    RequiredFieldAdded,
    FieldRemoved,
    FieldTypeChanged,
}

/// Single API compatibility issue detected by `diffOpenApiDocuments`.
pub struct ApiChangeItem {
    pub kind: BreakingChangeKind;
    pub subject: string;
    pub detail: string;
}

/// Compares `old_doc` and `new_doc` to detect removed endpoints and removed component schemas.
pub fn diffOpenApiDocuments(old_doc: OpenApiDocument, new_doc: OpenApiDocument): CpVec<ApiChangeItem> {
    let changes = CpVec<ApiChangeItem>.new();

    // Check removed operations
    let i: usize = 0;
    while (i < old_doc.operations.len) {
        let old_op = old_doc.operations.data[i];
        let found = false;
        let j: usize = 0;
        while (j < new_doc.operations.len) {
            let new_op = new_doc.operations.data[j];
            if (old_op.method == new_op.method && strEq(old_op.path_template, new_op.path_template)) {
                found = true;
                break;
            }
            j += 1;
        }
        if (!found) {
            changes.push(ApiChangeItem {
                kind: BreakingChangeKind.EndpointRemoved,
                subject: old_op.path_template,
                detail: old_op.operation_id,
            });
        }
        i += 1;
    }

    // Check removed struct schemas
    i = 0;
    while (i < old_doc.struct_schemas.len) {
        let sname = old_doc.struct_schemas.data[i].schemaName();
        if (!hasRegisteredSchema(new_doc, sname)) {
            changes.push(ApiChangeItem {
                kind: BreakingChangeKind.SchemaRemoved,
                subject: sname,
                detail: "component schema removed",
            });
        }
        i += 1;
    }

    return changes;
}
