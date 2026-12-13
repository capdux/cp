// packages/utoipa-gen/src/mime_registry.cp — IANA MIME media type registry for OpenAPI content negotiation
// Ported for crates.io/utoipa-gen@6.0.1 media type inference and validation

import { strEq } from "./text_buf.cp";

/// Metadata for a registered MIME media type.
pub struct MimeMeta {
    pub essence: string;
    pub extension: string;
    pub description: string;
    pub is_textual: bool;
    pub is_binary: bool;
}

/// Looks up metadata for a standard IANA MIME media type string.
pub fn lookupMimeMeta(essence: string): MimeMeta? {
    if (strEq(essence, "application/json")) {
        return MimeMeta { essence: "application/json", extension: "json", description: "JavaScript Object Notation", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/problem+json")) {
        return MimeMeta { essence: "application/problem+json", extension: "json", description: "RFC 9457 Problem Details JSON", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/merge-patch+json")) {
        return MimeMeta { essence: "application/merge-patch+json", extension: "json", description: "RFC 7396 JSON Merge Patch", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/json-patch+json")) {
        return MimeMeta { essence: "application/json-patch+json", extension: "json", description: "RFC 6902 JSON Patch", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/ld+json")) {
        return MimeMeta { essence: "application/ld+json", extension: "jsonld", description: "JSON-LD Linked Data", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/vnd.api+json")) {
        return MimeMeta { essence: "application/vnd.api+json", extension: "json", description: "JSON:API specification", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/hal+json")) {
        return MimeMeta { essence: "application/hal+json", extension: "json", description: "HAL Hypertext Application Language", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/x-ndjson")) {
        return MimeMeta { essence: "application/x-ndjson", extension: "ndjson", description: "Newline Delimited JSON", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/xml")) {
        return MimeMeta { essence: "application/xml", extension: "xml", description: "Extensible Markup Language", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/problem+xml")) {
        return MimeMeta { essence: "application/problem+xml", extension: "xml", description: "RFC 9457 Problem Details XML", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/yaml")) {
        return MimeMeta { essence: "application/yaml", extension: "yaml", description: "YAML Ain't Markup Language", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/x-www-form-urlencoded")) {
        return MimeMeta { essence: "application/x-www-form-urlencoded", extension: "form", description: "URL-encoded HTML form data", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/octet-stream")) {
        return MimeMeta { essence: "application/octet-stream", extension: "bin", description: "Arbitrary binary data", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/pdf")) {
        return MimeMeta { essence: "application/pdf", extension: "pdf", description: "Portable Document Format", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/zip")) {
        return MimeMeta { essence: "application/zip", extension: "zip", description: "ZIP archive", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/gzip")) {
        return MimeMeta { essence: "application/gzip", extension: "gz", description: "GZIP compressed archive", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/wasm")) {
        return MimeMeta { essence: "application/wasm", extension: "wasm", description: "WebAssembly binary module", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/cbor")) {
        return MimeMeta { essence: "application/cbor", extension: "cbor", description: "Concise Binary Object Representation", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/msgpack")) {
        return MimeMeta { essence: "application/msgpack", extension: "msgpack", description: "MessagePack binary serialization", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/protobuf")) {
        return MimeMeta { essence: "application/protobuf", extension: "pb", description: "Protocol Buffers binary wire format", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/grpc")) {
        return MimeMeta { essence: "application/grpc", extension: "grpc", description: "gRPC HTTP/2 binary framing", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "application/graphql")) {
        return MimeMeta { essence: "application/graphql", extension: "graphql", description: "GraphQL query payload", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/javascript")) {
        return MimeMeta { essence: "application/javascript", extension: "js", description: "JavaScript source", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/jwt")) {
        return MimeMeta { essence: "application/jwt", extension: "jwt", description: "JSON Web Token", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "application/jose")) {
        return MimeMeta { essence: "application/jose", extension: "jose", description: "JSON Object Signing and Encryption", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "multipart/form-data")) {
        return MimeMeta { essence: "multipart/form-data", extension: "multipart", description: "Multipart HTML form upload", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "multipart/mixed")) {
        return MimeMeta { essence: "multipart/mixed", extension: "multipart", description: "Multipart mixed MIME body", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "multipart/related")) {
        return MimeMeta { essence: "multipart/related", extension: "multipart", description: "Multipart related MIME body", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "text/plain")) {
        return MimeMeta { essence: "text/plain", extension: "txt", description: "Plain UTF-8 text", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "text/html")) {
        return MimeMeta { essence: "text/html", extension: "html", description: "HyperText Markup Language", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "text/css")) {
        return MimeMeta { essence: "text/css", extension: "css", description: "Cascading Style Sheets", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "text/csv")) {
        return MimeMeta { essence: "text/csv", extension: "csv", description: "Comma-Separated Values", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "text/tsv")) {
        return MimeMeta { essence: "text/tsv", extension: "tsv", description: "Tab-Separated Values", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "text/markdown")) {
        return MimeMeta { essence: "text/markdown", extension: "md", description: "Markdown formatted text", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "text/xml")) {
        return MimeMeta { essence: "text/xml", extension: "xml", description: "Textual XML document", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "text/yaml")) {
        return MimeMeta { essence: "text/yaml", extension: "yaml", description: "Textual YAML document", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "text/event-stream")) {
        return MimeMeta { essence: "text/event-stream", extension: "sse", description: "Server-Sent Events stream", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "image/png")) {
        return MimeMeta { essence: "image/png", extension: "png", description: "Portable Network Graphics", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "image/jpeg")) {
        return MimeMeta { essence: "image/jpeg", extension: "jpg", description: "JPEG image", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "image/gif")) {
        return MimeMeta { essence: "image/gif", extension: "gif", description: "Graphics Interchange Format", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "image/webp")) {
        return MimeMeta { essence: "image/webp", extension: "webp", description: "WebP image", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "image/svg+xml")) {
        return MimeMeta { essence: "image/svg+xml", extension: "svg", description: "Scalable Vector Graphics", is_textual: true, is_binary: false };
    }
    if (strEq(essence, "image/avif")) {
        return MimeMeta { essence: "image/avif", extension: "avif", description: "AV1 Image File Format", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "audio/mpeg")) {
        return MimeMeta { essence: "audio/mpeg", extension: "mp3", description: "MP3 audio", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "audio/ogg")) {
        return MimeMeta { essence: "audio/ogg", extension: "ogg", description: "Ogg Vorbis/Opus audio", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "audio/wav")) {
        return MimeMeta { essence: "audio/wav", extension: "wav", description: "Waveform Audio File Format", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "video/mp4")) {
        return MimeMeta { essence: "video/mp4", extension: "mp4", description: "MPEG-4 video", is_textual: false, is_binary: true };
    }
    if (strEq(essence, "video/webm")) {
        return MimeMeta { essence: "video/webm", extension: "webm", description: "WebM video", is_textual: false, is_binary: true };
    }
    return null;
}

/// Resolves a file extension (without leading dot) to its default MIME media type.
pub fn mimeForExtension(ext: string): string {
    if (strEq(ext, "json")) { return "application/json"; }
    if (strEq(ext, "jsonld")) { return "application/ld+json"; }
    if (strEq(ext, "ndjson")) { return "application/x-ndjson"; }
    if (strEq(ext, "xml")) { return "application/xml"; }
    if (strEq(ext, "yaml")) { return "application/yaml"; }
    if (strEq(ext, "form")) { return "application/x-www-form-urlencoded"; }
    if (strEq(ext, "bin")) { return "application/octet-stream"; }
    if (strEq(ext, "pdf")) { return "application/pdf"; }
    if (strEq(ext, "zip")) { return "application/zip"; }
    if (strEq(ext, "gz")) { return "application/gzip"; }
    if (strEq(ext, "wasm")) { return "application/wasm"; }
    if (strEq(ext, "cbor")) { return "application/cbor"; }
    if (strEq(ext, "msgpack")) { return "application/msgpack"; }
    if (strEq(ext, "pb")) { return "application/protobuf"; }
    if (strEq(ext, "grpc")) { return "application/grpc"; }
    if (strEq(ext, "graphql")) { return "application/graphql"; }
    if (strEq(ext, "js")) { return "application/javascript"; }
    if (strEq(ext, "jwt")) { return "application/jwt"; }
    if (strEq(ext, "jose")) { return "application/jose"; }
    if (strEq(ext, "multipart")) { return "multipart/form-data"; }
    if (strEq(ext, "txt")) { return "text/plain"; }
    if (strEq(ext, "html")) { return "text/html"; }
    if (strEq(ext, "css")) { return "text/css"; }
    if (strEq(ext, "csv")) { return "text/csv"; }
    if (strEq(ext, "tsv")) { return "text/tsv"; }
    if (strEq(ext, "md")) { return "text/markdown"; }
    if (strEq(ext, "sse")) { return "text/event-stream"; }
    if (strEq(ext, "png")) { return "image/png"; }
    if (strEq(ext, "jpg")) { return "image/jpeg"; }
    if (strEq(ext, "gif")) { return "image/gif"; }
    if (strEq(ext, "webp")) { return "image/webp"; }
    if (strEq(ext, "svg")) { return "image/svg+xml"; }
    if (strEq(ext, "avif")) { return "image/avif"; }
    if (strEq(ext, "mp3")) { return "audio/mpeg"; }
    if (strEq(ext, "ogg")) { return "audio/ogg"; }
    if (strEq(ext, "wav")) { return "audio/wav"; }
    if (strEq(ext, "mp4")) { return "video/mp4"; }
    if (strEq(ext, "webm")) { return "video/webm"; }
    return "application/octet-stream";
}
