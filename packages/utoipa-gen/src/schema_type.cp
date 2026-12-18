// packages/utoipa-gen/src/schema_type.cp — OpenAPI SchemaType, KnownFormat, PrimitiveType, and TypeTree parser
// Ported 1:1 from crates.io/utoipa-gen@6.0.1 (src/schema_type.rs & src/type_tree.rs)

import { CpVec } from "cap:col";
import { TextBuf, trimAscii, strEq, strStartsWith, strEndsWith, splitTopLevel } from "./text_buf.cp";

/// Fundamental JSON Schema / OpenAPI 3.1 primitive types.
pub enum SchemaTypeKind {
    Object,
    String,
    Integer,
    Number,
    Boolean,
    Array,
    Null,
}

/// Returns the JSON Schema `"type"` keyword string for a `SchemaTypeKind`.
pub fn schemaTypeKindName(kind: SchemaTypeKind): string {
    match (kind) {
        SchemaTypeKind.Object => return "object",
        SchemaTypeKind.String => return "string",
        SchemaTypeKind.Integer => return "integer",
        SchemaTypeKind.Number => return "number",
        SchemaTypeKind.Boolean => return "boolean",
        SchemaTypeKind.Array => return "array",
        SchemaTypeKind.Null => return "null",
    }
}

/// Parses a JSON Schema type name string into `SchemaTypeKind`.
pub fn parseSchemaTypeKind(name: string): SchemaTypeKind? {
    if (strEq(name, "object")) { return SchemaTypeKind.Object; }
    if (strEq(name, "string")) { return SchemaTypeKind.String; }
    if (strEq(name, "integer")) { return SchemaTypeKind.Integer; }
    if (strEq(name, "number")) { return SchemaTypeKind.Number; }
    if (strEq(name, "boolean")) { return SchemaTypeKind.Boolean; }
    if (strEq(name, "array")) { return SchemaTypeKind.Array; }
    if (strEq(name, "null")) { return SchemaTypeKind.Null; }
    return null;
}

/// Complete catalog of OpenAPI 3.0 / 3.1 `KnownFormat` values matching `src/schema_type.rs::KnownFormat`.
pub enum KnownFormat {
    None,
    Int8,
    Int16,
    Int32,
    Int64,
    UInt8,
    UInt16,
    UInt32,
    UInt64,
    Float,
    Double,
    Byte,
    Binary,
    Time,
    Date,
    DateTime,
    Duration,
    Password,
    Uuid,
    Ulid,
    Uri,
    UriReference,
    Iri,
    IriReference,
    Email,
    IdnEmail,
    Hostname,
    IdnHostname,
    Ipv4,
    Ipv6,
    UriTemplate,
    JsonPointer,
    RelativeJsonPointer,
    Regex,
    Decimal,
    DecimalFloat,
}

/// Returns the OpenAPI `"format"` string for a `KnownFormat`, or `""` for `None`.
pub fn knownFormatName(fmt: KnownFormat): string {
    match (fmt) {
        KnownFormat.None => return "",
        KnownFormat.Int8 => return "int8",
        KnownFormat.Int16 => return "int16",
        KnownFormat.Int32 => return "int32",
        KnownFormat.Int64 => return "int64",
        KnownFormat.UInt8 => return "uint8",
        KnownFormat.UInt16 => return "uint16",
        KnownFormat.UInt32 => return "uint32",
        KnownFormat.UInt64 => return "uint64",
        KnownFormat.Float => return "float",
        KnownFormat.Double => return "double",
        KnownFormat.Byte => return "byte",
        KnownFormat.Binary => return "binary",
        KnownFormat.Time => return "time",
        KnownFormat.Date => return "date",
        KnownFormat.DateTime => return "date-time",
        KnownFormat.Duration => return "duration",
        KnownFormat.Password => return "password",
        KnownFormat.Uuid => return "uuid",
        KnownFormat.Ulid => return "ulid",
        KnownFormat.Uri => return "uri",
        KnownFormat.UriReference => return "uri-reference",
        KnownFormat.Iri => return "iri",
        KnownFormat.IriReference => return "iri-reference",
        KnownFormat.Email => return "email",
        KnownFormat.IdnEmail => return "idn-email",
        KnownFormat.Hostname => return "hostname",
        KnownFormat.IdnHostname => return "idn-hostname",
        KnownFormat.Ipv4 => return "ipv4",
        KnownFormat.Ipv6 => return "ipv6",
        KnownFormat.UriTemplate => return "uri-template",
        KnownFormat.JsonPointer => return "json-pointer",
        KnownFormat.RelativeJsonPointer => return "relative-json-pointer",
        KnownFormat.Regex => return "regex",
        KnownFormat.Decimal => return "decimal",
        KnownFormat.DecimalFloat => return "decimal-float",
    }
}

/// Parses an OpenAPI format string (or Rust variant name) into `KnownFormat`.
pub fn parseKnownFormat(name: string): KnownFormat? {
    if (strEq(name, "int8") || strEq(name, "Int8")) { return KnownFormat.Int8; }
    if (strEq(name, "int16") || strEq(name, "Int16")) { return KnownFormat.Int16; }
    if (strEq(name, "int32") || strEq(name, "Int32")) { return KnownFormat.Int32; }
    if (strEq(name, "int64") || strEq(name, "Int64")) { return KnownFormat.Int64; }
    if (strEq(name, "uint8") || strEq(name, "UInt8")) { return KnownFormat.UInt8; }
    if (strEq(name, "uint16") || strEq(name, "UInt16")) { return KnownFormat.UInt16; }
    if (strEq(name, "uint32") || strEq(name, "UInt32")) { return KnownFormat.UInt32; }
    if (strEq(name, "uint64") || strEq(name, "UInt64")) { return KnownFormat.UInt64; }
    if (strEq(name, "float") || strEq(name, "Float")) { return KnownFormat.Float; }
    if (strEq(name, "double") || strEq(name, "Double")) { return KnownFormat.Double; }
    if (strEq(name, "byte") || strEq(name, "Byte")) { return KnownFormat.Byte; }
    if (strEq(name, "binary") || strEq(name, "Binary")) { return KnownFormat.Binary; }
    if (strEq(name, "time") || strEq(name, "Time")) { return KnownFormat.Time; }
    if (strEq(name, "date") || strEq(name, "Date")) { return KnownFormat.Date; }
    if (strEq(name, "date-time") || strEq(name, "DateTime")) { return KnownFormat.DateTime; }
    if (strEq(name, "duration") || strEq(name, "Duration")) { return KnownFormat.Duration; }
    if (strEq(name, "password") || strEq(name, "Password")) { return KnownFormat.Password; }
    if (strEq(name, "uuid") || strEq(name, "Uuid")) { return KnownFormat.Uuid; }
    if (strEq(name, "ulid") || strEq(name, "Ulid")) { return KnownFormat.Ulid; }
    if (strEq(name, "uri") || strEq(name, "Uri")) { return KnownFormat.Uri; }
    if (strEq(name, "uri-reference") || strEq(name, "UriReference")) { return KnownFormat.UriReference; }
    if (strEq(name, "iri") || strEq(name, "Iri")) { return KnownFormat.Iri; }
    if (strEq(name, "iri-reference") || strEq(name, "IriReference")) { return KnownFormat.IriReference; }
    if (strEq(name, "email") || strEq(name, "Email")) { return KnownFormat.Email; }
    if (strEq(name, "idn-email") || strEq(name, "IdnEmail")) { return KnownFormat.IdnEmail; }
    if (strEq(name, "hostname") || strEq(name, "Hostname")) { return KnownFormat.Hostname; }
    if (strEq(name, "idn-hostname") || strEq(name, "IdnHostname")) { return KnownFormat.IdnHostname; }
    if (strEq(name, "ipv4") || strEq(name, "Ipv4")) { return KnownFormat.Ipv4; }
    if (strEq(name, "ipv6") || strEq(name, "Ipv6")) { return KnownFormat.Ipv6; }
    if (strEq(name, "uri-template") || strEq(name, "UriTemplate")) { return KnownFormat.UriTemplate; }
    if (strEq(name, "json-pointer") || strEq(name, "JsonPointer")) { return KnownFormat.JsonPointer; }
    if (strEq(name, "relative-json-pointer") || strEq(name, "RelativeJsonPointer")) { return KnownFormat.RelativeJsonPointer; }
    if (strEq(name, "regex") || strEq(name, "Regex")) { return KnownFormat.Regex; }
    if (strEq(name, "decimal") || strEq(name, "Decimal")) { return KnownFormat.Decimal; }
    if (strEq(name, "decimal-float") || strEq(name, "DecimalFloat")) { return KnownFormat.DecimalFloat; }
    return null;
}

/// Resolved OpenAPI primitive type mapping for a Rust/CP type name.
pub struct ResolvedSchemaType {
    pub kind: SchemaTypeKind;
    pub format: KnownFormat;
    pub is_primitive: bool;
    pub is_unsigned: bool;
    pub is_nullable: bool;
    pub ref_name: string;

    pub static fn primitive(kind: SchemaTypeKind, format: KnownFormat, is_unsigned: bool): ResolvedSchemaType {
        return ResolvedSchemaType {
            kind: kind,
            format: format,
            is_primitive: true,
            is_unsigned: is_unsigned,
            is_nullable: false,
            ref_name: "",
        };
    }

    pub static fn componentRef(name: string): ResolvedSchemaType {
        return ResolvedSchemaType {
            kind: SchemaTypeKind.Object,
            format: KnownFormat.None,
            is_primitive: false,
            is_unsigned: false,
            is_nullable: false,
            ref_name: name,
        };
    }
}

/// Strips leading module path segments (`std::string::String` -> `String`, `&str` -> `str`).
pub fn stripTypePathPrefix(raw_type: string): string {
    let t = trimAscii(raw_type);
    while (t.len > 0 && (t[0] == 38 || t[0] == 42)) {
        t = trimAscii(t[1..t.len]);
    }
    if (strStartsWith(t, "mut ")) {
        t = trimAscii(t[4..t.len]);
    }
    if (strStartsWith(t, "const ")) {
        t = trimAscii(t[6..t.len]);
    }
    // Strip lifetime like `'a `
    if (t.len > 2 && t[0] == 39) {
        let sp: usize = 1;
        while (sp < t.len && t[sp] != 32) {
            sp += 1;
        }
        if (sp < t.len) {
            t = trimAscii(t[sp + 1..t.len]);
        }
    }
    // Find last `::` outside `<...>`
    let angle: usize = 0;
    let last_sep: usize = 0;
    let found_sep = false;
    let i: usize = 0;
    while (i + 1 < t.len) {
        if (t[i] == 60) { angle += 1; }
        else if (t[i] == 62 && angle > 0) { angle -= 1; }
        else if (angle == 0 && t[i] == 58 && t[i + 1] == 58) {
            last_sep = i + 2;
            found_sep = true;
        }
        i += 1;
    }
    if (found_sep && last_sep < t.len) {
        return t[last_sep..t.len];
    }
    return t;
}

/// Returns true if the base type name is a known Rust/CP/ecosystem primitive (including chrono, uuid, url, decimal).
pub fn isKnownPrimitiveName(base_name: string): bool {
    if (strEq(base_name, "String") || strEq(base_name, "str") || strEq(base_name, "string") || strEq(base_name, "char")) {
        return true;
    }
    if (strEq(base_name, "bool")) { return true; }
    if (strEq(base_name, "i8") || strEq(base_name, "i16") || strEq(base_name, "i32") || strEq(base_name, "i64") || strEq(base_name, "i128") || strEq(base_name, "isize")) {
        return true;
    }
    if (strEq(base_name, "u8") || strEq(base_name, "u16") || strEq(base_name, "u32") || strEq(base_name, "u64") || strEq(base_name, "u128") || strEq(base_name, "usize")) {
        return true;
    }
    if (strEq(base_name, "f32") || strEq(base_name, "f64")) { return true; }
    // Ecosystem primitives (chrono, time, uuid, ulid, url, decimal, ip)
    if (strEq(base_name, "DateTime") || strEq(base_name, "NaiveDateTime") || strEq(base_name, "OffsetDateTime") || strEq(base_name, "PrimitiveDateTime")) {
        return true;
    }
    if (strEq(base_name, "NaiveDate") || strEq(base_name, "Date")) { return true; }
    if (strEq(base_name, "NaiveTime") || strEq(base_name, "Time")) { return true; }
    if (strEq(base_name, "Duration")) { return true; }
    if (strEq(base_name, "Uuid") || strEq(base_name, "Ulid") || strEq(base_name, "Url") || strEq(base_name, "Uri")) {
        return true;
    }
    if (strEq(base_name, "Decimal") || strEq(base_name, "IpAddr") || strEq(base_name, "Ipv4Addr") || strEq(base_name, "Ipv6Addr")) {
        return true;
    }
    return false;
}

/// Resolves a Rust/CP primitive or ecosystem type name to its OpenAPI `SchemaTypeKind` and `KnownFormat`.
pub fn resolveTypeName(raw_type: string): ResolvedSchemaType {
    let name = stripTypePathPrefix(raw_type);
    // Strip generic arguments for base-name check
    let base = name;
    let i: usize = 0;
    while (i < name.len) {
        if (name[i] == 60) {
            base = name[0..i];
            break;
        }
        i += 1;
    }

    if (strEq(base, "String") || strEq(base, "str") || strEq(base, "string") || strEq(base, "char")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.None, false);
    }
    if (strEq(base, "bool")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.Boolean, KnownFormat.None, false);
    }
    if (strEq(base, "i8")) { return ResolvedSchemaType.primitive(SchemaTypeKind.Integer, KnownFormat.Int8, false); }
    if (strEq(base, "i16")) { return ResolvedSchemaType.primitive(SchemaTypeKind.Integer, KnownFormat.Int16, false); }
    if (strEq(base, "i32")) { return ResolvedSchemaType.primitive(SchemaTypeKind.Integer, KnownFormat.Int32, false); }
    if (strEq(base, "i64") || strEq(base, "isize") || strEq(base, "i128")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.Integer, KnownFormat.Int64, false);
    }
    if (strEq(base, "u8")) { return ResolvedSchemaType.primitive(SchemaTypeKind.Integer, KnownFormat.UInt8, true); }
    if (strEq(base, "u16")) { return ResolvedSchemaType.primitive(SchemaTypeKind.Integer, KnownFormat.UInt16, true); }
    if (strEq(base, "u32")) { return ResolvedSchemaType.primitive(SchemaTypeKind.Integer, KnownFormat.UInt32, true); }
    if (strEq(base, "u64") || strEq(base, "usize") || strEq(base, "u128")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.Integer, KnownFormat.UInt64, true);
    }
    if (strEq(base, "f32")) { return ResolvedSchemaType.primitive(SchemaTypeKind.Number, KnownFormat.Float, false); }
    if (strEq(base, "f64")) { return ResolvedSchemaType.primitive(SchemaTypeKind.Number, KnownFormat.Double, false); }
    if (strEq(base, "DateTime") || strEq(base, "NaiveDateTime") || strEq(base, "OffsetDateTime") || strEq(base, "PrimitiveDateTime")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.DateTime, false);
    }
    if (strEq(base, "NaiveDate") || strEq(base, "Date")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Date, false);
    }
    if (strEq(base, "NaiveTime") || strEq(base, "Time")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Time, false);
    }
    if (strEq(base, "Duration")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Duration, false);
    }
    if (strEq(base, "Uuid")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Uuid, false);
    }
    if (strEq(base, "Ulid")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Ulid, false);
    }
    if (strEq(base, "Url") || strEq(base, "Uri")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Uri, false);
    }
    if (strEq(base, "Decimal")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Decimal, false);
    }
    if (strEq(base, "Ipv4Addr")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Ipv4, false);
    }
    if (strEq(base, "Ipv6Addr") || strEq(base, "IpAddr")) {
        return ResolvedSchemaType.primitive(SchemaTypeKind.String, KnownFormat.Ipv6, false);
    }
    return ResolvedSchemaType.componentRef(base);
}

/// Generic wrapper classification matching `utoipa-gen/src/type_tree.rs::GenericType`.
pub enum GenericWrapperKind {
    None,
    Option,
    CpVec,
    LinkedList,
    Set,
    Map,
    Box,
    Cow,
    RefCell,
    Arc,
    Rc,
    Result,
}

/// Parsed type tree node representing a field or parameter type (e.g. `Option<CpVec<User>>`).
pub struct ParsedTypeTree {
    pub raw: string;
    pub base_name: string;
    pub wrapper: GenericWrapperKind;
    pub inner_type: string;
    pub map_key_type: string;
    pub map_val_type: string;
    pub is_option: bool;
    pub is_array: bool;
    pub is_map: bool;
    pub is_binary_vec: bool;

    pub static fn parse(raw_type: string): ParsedTypeTree {
        let cleaned = stripTypePathPrefix(raw_type);
        let res = ParsedTypeTree {
            raw: raw_type,
            base_name: cleaned,
            wrapper: GenericWrapperKind.None,
            inner_type: "",
            map_key_type: "",
            map_val_type: "",
            is_option: false,
            is_array: false,
            is_map: false,
            is_binary_vec: false,
        };

        // Handle CP optional shorthand `T?`
        if (cleaned.len > 1 && cleaned[cleaned.len - 1] == 63) {
            res.wrapper = GenericWrapperKind.Option;
            res.is_option = true;
            res.base_name = "Option";
            res.inner_type = trimAscii(cleaned[0..cleaned.len - 1]);
            return res;
        }

        // Handle slice `[]u8` or `[u8]`
        if (strStartsWith(cleaned, "[]")) {
            let elem = trimAscii(cleaned[2..cleaned.len]);
            res.wrapper = GenericWrapperKind.CpVec;
            res.is_array = true;
            res.base_name = "CpVec";
            res.inner_type = elem;
            if (strEq(elem, "u8")) {
                res.is_binary_vec = true;
            }
            return res;
        }

        // Check for generic `<...>`
        let lt_pos: usize? = null;
        let i: usize = 0;
        while (i < cleaned.len) {
            if (cleaned[i] == 60) {
                lt_pos = i;
                break;
            }
            i += 1;
        }

        if (lt := lt_pos) {
            if (cleaned[cleaned.len - 1] == 62 && lt + 1 < cleaned.len - 1) {
                let head = trimAscii(cleaned[0..lt]);
                let args_str = trimAscii(cleaned[lt + 1..cleaned.len - 1]);
                let args = splitTopLevel(args_str, 44);
                defer args.deinit();

                res.base_name = head;
                if (strEq(head, "Option") && args.len >= 1) {
                    res.wrapper = GenericWrapperKind.Option;
                    res.is_option = true;
                    res.inner_type = args.data[0];
                } else if ((strEq(head, "CpVec") || strEq(head, "VecDeque") || strEq(head, "SmallVec")) && args.len >= 1) {
                    res.wrapper = GenericWrapperKind.CpVec;
                    res.is_array = true;
                    res.inner_type = args.data[0];
                    if (strEq(args.data[0], "u8")) {
                        res.is_binary_vec = true;
                    }
                } else if ((strEq(head, "HashSet") || strEq(head, "BTreeSet") || strEq(head, "IndexSet")) && args.len >= 1) {
                    res.wrapper = GenericWrapperKind.Set;
                    res.is_array = true;
                    res.inner_type = args.data[0];
                } else if ((strEq(head, "HashMap") || strEq(head, "BTreeMap") || strEq(head, "IndexMap")) && args.len >= 2) {
                    res.wrapper = GenericWrapperKind.Map;
                    res.is_map = true;
                    res.map_key_type = args.data[0];
                    res.map_val_type = args.data[1];
                } else if (strEq(head, "Box") && args.len >= 1) {
                    res.wrapper = GenericWrapperKind.Box;
                    res.inner_type = args.data[0];
                } else if (strEq(head, "Arc") && args.len >= 1) {
                    res.wrapper = GenericWrapperKind.Arc;
                    res.inner_type = args.data[0];
                } else if (strEq(head, "Rc") && args.len >= 1) {
                    res.wrapper = GenericWrapperKind.Rc;
                    res.inner_type = args.data[0];
                } else if (strEq(head, "Cow") && args.len >= 1) {
                    res.wrapper = GenericWrapperKind.Cow;
                    res.inner_type = args.data[args.len - 1];
                } else if (strEq(head, "Result") && args.len >= 1) {
                    res.wrapper = GenericWrapperKind.Result;
                    res.inner_type = args.data[0];
                }
            }
        }
        return res;
    }

    /// Unwraps transparent smart-pointer wrappers (`Box<T>`, `Arc<T>`, `Rc<T>`, `Cow<T>`).
    pub fn unwrapTransparent(): ParsedTypeTree {
        if (_.wrapper == GenericWrapperKind.Box
            || _.wrapper == GenericWrapperKind.Arc
            || _.wrapper == GenericWrapperKind.Rc
            || _.wrapper == GenericWrapperKind.Cow) {
            return ParsedTypeTree.parse(_.inner_type);
        }
        return _;
    }
}
