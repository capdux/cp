// packages/utoipa-gen/src/openapi_spec_tables.cp — OpenAPI 3.0.3 / 3.1.0 & JSON Schema Draft 2020-12 keyword specification table
// Used for spec compliance checks, 3.0 vs 3.1 compatibility auditing, and IDE/diagnostic help

import { strEq } from "./text_buf.cp";

/// Specification metadata for an OpenAPI 3.0/3.1 object field.
pub struct OpenApiFieldSpec {
    pub field_name: string;
    pub object_scope: string;
    pub value_type: string;
    pub required: bool;
    pub min_version: string;
    pub description: string;
}

/// Looks up OpenAPI 3.0/3.1 specification metadata for a field within a given object scope.
pub fn lookupOpenApiFieldSpec(object_scope: string, field_name: string): OpenApiFieldSpec? {
    if (strEq(object_scope, "Root") && strEq(field_name, "openapi")) {
        return OpenApiFieldSpec {
            field_name: "openapi",
            object_scope: "Root",
            value_type: "string",
            required: true,
            min_version: "3.0",
            description: "Semantic version number of the OpenAPI Specification",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "info")) {
        return OpenApiFieldSpec {
            field_name: "info",
            object_scope: "Root",
            value_type: "Info",
            required: true,
            min_version: "3.0",
            description: "Metadata about the API",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "jsonSchemaDialect")) {
        return OpenApiFieldSpec {
            field_name: "jsonSchemaDialect",
            object_scope: "Root",
            value_type: "string",
            required: false,
            min_version: "3.1",
            description: "Default $schema dialect for Schema Objects",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "servers")) {
        return OpenApiFieldSpec {
            field_name: "servers",
            object_scope: "Root",
            value_type: "Server[]",
            required: false,
            min_version: "3.0",
            description: "Connectivity information to target servers",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "paths")) {
        return OpenApiFieldSpec {
            field_name: "paths",
            object_scope: "Root",
            value_type: "Paths",
            required: false,
            min_version: "3.0",
            description: "Available paths and operations for the API",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "webhooks")) {
        return OpenApiFieldSpec {
            field_name: "webhooks",
            object_scope: "Root",
            value_type: "Map<PathItem>",
            required: false,
            min_version: "3.1",
            description: "Incoming webhooks that may be received",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "components")) {
        return OpenApiFieldSpec {
            field_name: "components",
            object_scope: "Root",
            value_type: "Components",
            required: false,
            min_version: "3.0",
            description: "Reusable objects for different aspects of the OAS",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "security")) {
        return OpenApiFieldSpec {
            field_name: "security",
            object_scope: "Root",
            value_type: "SecurityRequirement[]",
            required: false,
            min_version: "3.0",
            description: "Security mechanisms available across the API",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "tags")) {
        return OpenApiFieldSpec {
            field_name: "tags",
            object_scope: "Root",
            value_type: "Tag[]",
            required: false,
            min_version: "3.0",
            description: "List of tags used by the document with metadata",
        };
    }
    if (strEq(object_scope, "Root") && strEq(field_name, "externalDocs")) {
        return OpenApiFieldSpec {
            field_name: "externalDocs",
            object_scope: "Root",
            value_type: "ExternalDocumentation",
            required: false,
            min_version: "3.0",
            description: "Additional external documentation",
        };
    }
    if (strEq(object_scope, "Info") && strEq(field_name, "title")) {
        return OpenApiFieldSpec {
            field_name: "title",
            object_scope: "Info",
            value_type: "string",
            required: true,
            min_version: "3.0",
            description: "The title of the API",
        };
    }
    if (strEq(object_scope, "Info") && strEq(field_name, "summary")) {
        return OpenApiFieldSpec {
            field_name: "summary",
            object_scope: "Info",
            value_type: "string",
            required: false,
            min_version: "3.1",
            description: "A short summary of the API",
        };
    }
    if (strEq(object_scope, "Info") && strEq(field_name, "description")) {
        return OpenApiFieldSpec {
            field_name: "description",
            object_scope: "Info",
            value_type: "string",
            required: false,
            min_version: "3.0",
            description: "A CommonMark description of the API",
        };
    }
    if (strEq(object_scope, "Info") && strEq(field_name, "termsOfService")) {
        return OpenApiFieldSpec {
            field_name: "termsOfService",
            object_scope: "Info",
            value_type: "string",
            required: false,
            min_version: "3.0",
            description: "A URL to the Terms of Service for the API",
        };
    }
    if (strEq(object_scope, "Info") && strEq(field_name, "contact")) {
        return OpenApiFieldSpec {
            field_name: "contact",
            object_scope: "Info",
            value_type: "Contact",
            required: false,
            min_version: "3.0",
            description: "The contact information for the exposed API",
        };
    }
    if (strEq(object_scope, "Info") && strEq(field_name, "license")) {
        return OpenApiFieldSpec {
            field_name: "license",
            object_scope: "Info",
            value_type: "License",
            required: false,
            min_version: "3.0",
            description: "The license information for the exposed API",
        };
    }
    if (strEq(object_scope, "Info") && strEq(field_name, "version")) {
        return OpenApiFieldSpec {
            field_name: "version",
            object_scope: "Info",
            value_type: "string",
            required: true,
            min_version: "3.0",
            description: "The version of the OpenAPI document",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "schemas")) {
        return OpenApiFieldSpec {
            field_name: "schemas",
            object_scope: "Components",
            value_type: "Map<Schema>",
            required: false,
            min_version: "3.0",
            description: "Reusable Schema Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "responses")) {
        return OpenApiFieldSpec {
            field_name: "responses",
            object_scope: "Components",
            value_type: "Map<Response>",
            required: false,
            min_version: "3.0",
            description: "Reusable Response Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "parameters")) {
        return OpenApiFieldSpec {
            field_name: "parameters",
            object_scope: "Components",
            value_type: "Map<Parameter>",
            required: false,
            min_version: "3.0",
            description: "Reusable Parameter Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "examples")) {
        return OpenApiFieldSpec {
            field_name: "examples",
            object_scope: "Components",
            value_type: "Map<Example>",
            required: false,
            min_version: "3.0",
            description: "Reusable Example Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "requestBodies")) {
        return OpenApiFieldSpec {
            field_name: "requestBodies",
            object_scope: "Components",
            value_type: "Map<RequestBody>",
            required: false,
            min_version: "3.0",
            description: "Reusable Request Body Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "headers")) {
        return OpenApiFieldSpec {
            field_name: "headers",
            object_scope: "Components",
            value_type: "Map<Header>",
            required: false,
            min_version: "3.0",
            description: "Reusable Header Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "securitySchemes")) {
        return OpenApiFieldSpec {
            field_name: "securitySchemes",
            object_scope: "Components",
            value_type: "Map<SecurityScheme>",
            required: false,
            min_version: "3.0",
            description: "Reusable Security Scheme Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "links")) {
        return OpenApiFieldSpec {
            field_name: "links",
            object_scope: "Components",
            value_type: "Map<Link>",
            required: false,
            min_version: "3.0",
            description: "Reusable Link Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "callbacks")) {
        return OpenApiFieldSpec {
            field_name: "callbacks",
            object_scope: "Components",
            value_type: "Map<Callback>",
            required: false,
            min_version: "3.0",
            description: "Reusable Callback Objects",
        };
    }
    if (strEq(object_scope, "Components") && strEq(field_name, "pathItems")) {
        return OpenApiFieldSpec {
            field_name: "pathItems",
            object_scope: "Components",
            value_type: "Map<PathItem>",
            required: false,
            min_version: "3.1",
            description: "Reusable Path Item Objects",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "type")) {
        return OpenApiFieldSpec {
            field_name: "type",
            object_scope: "Schema",
            value_type: "string|string[]",
            required: false,
            min_version: "3.0",
            description: "JSON Schema instance type(s)",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "format")) {
        return OpenApiFieldSpec {
            field_name: "format",
            object_scope: "Schema",
            value_type: "string",
            required: false,
            min_version: "3.0",
            description: "Semantic format hint for string or numeric values",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "properties")) {
        return OpenApiFieldSpec {
            field_name: "properties",
            object_scope: "Schema",
            value_type: "Map<Schema>",
            required: false,
            min_version: "3.0",
            description: "Object property schemas",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "required")) {
        return OpenApiFieldSpec {
            field_name: "required",
            object_scope: "Schema",
            value_type: "string[]",
            required: false,
            min_version: "3.0",
            description: "List of required object property names",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "additionalProperties")) {
        return OpenApiFieldSpec {
            field_name: "additionalProperties",
            object_scope: "Schema",
            value_type: "bool|Schema",
            required: false,
            min_version: "3.0",
            description: "Schema or boolean governing extra object properties",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "items")) {
        return OpenApiFieldSpec {
            field_name: "items",
            object_scope: "Schema",
            value_type: "Schema",
            required: false,
            min_version: "3.0",
            description: "Schema for array items",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "prefixItems")) {
        return OpenApiFieldSpec {
            field_name: "prefixItems",
            object_scope: "Schema",
            value_type: "Schema[]",
            required: false,
            min_version: "3.1",
            description: "Tuple positional item schemas (Draft 2020-12)",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "oneOf")) {
        return OpenApiFieldSpec {
            field_name: "oneOf",
            object_scope: "Schema",
            value_type: "Schema[]",
            required: false,
            min_version: "3.0",
            description: "Must validate against exactly one subschema",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "anyOf")) {
        return OpenApiFieldSpec {
            field_name: "anyOf",
            object_scope: "Schema",
            value_type: "Schema[]",
            required: false,
            min_version: "3.0",
            description: "Must validate against at least one subschema",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "allOf")) {
        return OpenApiFieldSpec {
            field_name: "allOf",
            object_scope: "Schema",
            value_type: "Schema[]",
            required: false,
            min_version: "3.0",
            description: "Must validate against all subschemas",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "not")) {
        return OpenApiFieldSpec {
            field_name: "not",
            object_scope: "Schema",
            value_type: "Schema",
            required: false,
            min_version: "3.0",
            description: "Must not validate against the given subschema",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "enum")) {
        return OpenApiFieldSpec {
            field_name: "enum",
            object_scope: "Schema",
            value_type: "any[]",
            required: false,
            min_version: "3.0",
            description: "Fixed set of allowed instance values",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "const")) {
        return OpenApiFieldSpec {
            field_name: "const",
            object_scope: "Schema",
            value_type: "any",
            required: false,
            min_version: "3.1",
            description: "Single exact allowed instance value",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "discriminator")) {
        return OpenApiFieldSpec {
            field_name: "discriminator",
            object_scope: "Schema",
            value_type: "Discriminator",
            required: false,
            min_version: "3.0",
            description: "Polymorphic deserialization discriminator",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "xml")) {
        return OpenApiFieldSpec {
            field_name: "xml",
            object_scope: "Schema",
            value_type: "XML",
            required: false,
            min_version: "3.0",
            description: "XML serialization metadata",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "readOnly")) {
        return OpenApiFieldSpec {
            field_name: "readOnly",
            object_scope: "Schema",
            value_type: "bool",
            required: false,
            min_version: "3.0",
            description: "Property only present in responses",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "writeOnly")) {
        return OpenApiFieldSpec {
            field_name: "writeOnly",
            object_scope: "Schema",
            value_type: "bool",
            required: false,
            min_version: "3.0",
            description: "Property only accepted in requests",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "deprecated")) {
        return OpenApiFieldSpec {
            field_name: "deprecated",
            object_scope: "Schema",
            value_type: "bool",
            required: false,
            min_version: "3.0",
            description: "Marks schema as deprecated",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "minimum")) {
        return OpenApiFieldSpec {
            field_name: "minimum",
            object_scope: "Schema",
            value_type: "number",
            required: false,
            min_version: "3.0",
            description: "Inclusive lower numeric bound",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "maximum")) {
        return OpenApiFieldSpec {
            field_name: "maximum",
            object_scope: "Schema",
            value_type: "number",
            required: false,
            min_version: "3.0",
            description: "Inclusive upper numeric bound",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "exclusiveMinimum")) {
        return OpenApiFieldSpec {
            field_name: "exclusiveMinimum",
            object_scope: "Schema",
            value_type: "number",
            required: false,
            min_version: "3.1",
            description: "Exclusive lower numeric bound",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "exclusiveMaximum")) {
        return OpenApiFieldSpec {
            field_name: "exclusiveMaximum",
            object_scope: "Schema",
            value_type: "number",
            required: false,
            min_version: "3.1",
            description: "Exclusive upper numeric bound",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "multipleOf")) {
        return OpenApiFieldSpec {
            field_name: "multipleOf",
            object_scope: "Schema",
            value_type: "number",
            required: false,
            min_version: "3.0",
            description: "Numeric divisor constraint",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "minLength")) {
        return OpenApiFieldSpec {
            field_name: "minLength",
            object_scope: "Schema",
            value_type: "integer",
            required: false,
            min_version: "3.0",
            description: "Minimum string length",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "maxLength")) {
        return OpenApiFieldSpec {
            field_name: "maxLength",
            object_scope: "Schema",
            value_type: "integer",
            required: false,
            min_version: "3.0",
            description: "Maximum string length",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "pattern")) {
        return OpenApiFieldSpec {
            field_name: "pattern",
            object_scope: "Schema",
            value_type: "string",
            required: false,
            min_version: "3.0",
            description: "ECMA-262 regular expression",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "minItems")) {
        return OpenApiFieldSpec {
            field_name: "minItems",
            object_scope: "Schema",
            value_type: "integer",
            required: false,
            min_version: "3.0",
            description: "Minimum array item count",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "maxItems")) {
        return OpenApiFieldSpec {
            field_name: "maxItems",
            object_scope: "Schema",
            value_type: "integer",
            required: false,
            min_version: "3.0",
            description: "Maximum array item count",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "uniqueItems")) {
        return OpenApiFieldSpec {
            field_name: "uniqueItems",
            object_scope: "Schema",
            value_type: "bool",
            required: false,
            min_version: "3.0",
            description: "All array items must be unique",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "minProperties")) {
        return OpenApiFieldSpec {
            field_name: "minProperties",
            object_scope: "Schema",
            value_type: "integer",
            required: false,
            min_version: "3.0",
            description: "Minimum object property count",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "maxProperties")) {
        return OpenApiFieldSpec {
            field_name: "maxProperties",
            object_scope: "Schema",
            value_type: "integer",
            required: false,
            min_version: "3.0",
            description: "Maximum object property count",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "contentEncoding")) {
        return OpenApiFieldSpec {
            field_name: "contentEncoding",
            object_scope: "Schema",
            value_type: "string",
            required: false,
            min_version: "3.1",
            description: "Content encoding for binary data in strings",
        };
    }
    if (strEq(object_scope, "Schema") && strEq(field_name, "contentMediaType")) {
        return OpenApiFieldSpec {
            field_name: "contentMediaType",
            object_scope: "Schema",
            value_type: "string",
            required: false,
            min_version: "3.1",
            description: "MIME media type of string contents",
        };
    }
    if (strEq(object_scope, "Reference") && strEq(field_name, "$ref")) {
        return OpenApiFieldSpec {
            field_name: "$ref",
            object_scope: "Reference",
            value_type: "string",
            required: true,
            min_version: "3.0",
            description: "URI reference to a component definition",
        };
    }
    if (strEq(object_scope, "Operation") && strEq(field_name, "operationId")) {
        return OpenApiFieldSpec {
            field_name: "operationId",
            object_scope: "Operation",
            value_type: "string",
            required: false,
            min_version: "3.0",
            description: "Unique string used to identify the operation",
        };
    }
    if (strEq(object_scope, "Operation") && strEq(field_name, "requestBody")) {
        return OpenApiFieldSpec {
            field_name: "requestBody",
            object_scope: "Operation",
            value_type: "RequestBody",
            required: false,
            min_version: "3.0",
            description: "The request body applicable for this operation",
        };
    }
    if (strEq(object_scope, "Operation") && strEq(field_name, "parameters")) {
        return OpenApiFieldSpec {
            field_name: "parameters",
            object_scope: "Operation",
            value_type: "Parameter[]",
            required: false,
            min_version: "3.0",
            description: "List of parameters applicable for this operation",
        };
    }
    if (strEq(object_scope, "Operation") && strEq(field_name, "responses")) {
        return OpenApiFieldSpec {
            field_name: "responses",
            object_scope: "Operation",
            value_type: "Responses",
            required: true,
            min_version: "3.0",
            description: "List of possible responses returned from executing this operation",
        };
    }
    if (strEq(object_scope, "Operation") && strEq(field_name, "callbacks")) {
        return OpenApiFieldSpec {
            field_name: "callbacks",
            object_scope: "Operation",
            value_type: "Map<Callback>",
            required: false,
            min_version: "3.0",
            description: "Map of possible out-of-band callbacks",
        };
    }
    return null;
}

/// Returns true if the given OpenAPI field requires OpenAPI 3.1.0 (not valid in 3.0.3).
pub fn requiresOpenApi31(object_scope: string, field_name: string): bool {
    if (spec := lookupOpenApiFieldSpec(object_scope, field_name)) {
        return strEq(spec.min_version, "3.1");
    }
    return false;
}
