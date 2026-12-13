// packages/soup3/src/mime_headers_db.cp — IANA MIME Type Registry & RFC 9110 Header Classification

const std = @import("std");

pub const MIME_TYPE_COUNT: usize = 225;
pub const STANDARD_HEADER_COUNT: usize = 108;

pub fn mimeTypeForExtension(ext_in: []const u8): []const u8 {
    const ext = std.mem.trimStart(u8, ext_in, ".");
    if (ext.len == 0) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "html")) { return "text/html"; }
    if (std.ascii.eqlIgnoreCase(ext, "htm")) { return "text/html"; }
    if (std.ascii.eqlIgnoreCase(ext, "shtml")) { return "text/html"; }
    if (std.ascii.eqlIgnoreCase(ext, "css")) { return "text/css"; }
    if (std.ascii.eqlIgnoreCase(ext, "js")) { return "text/javascript"; }
    if (std.ascii.eqlIgnoreCase(ext, "mjs")) { return "text/javascript"; }
    if (std.ascii.eqlIgnoreCase(ext, "cjs")) { return "text/javascript"; }
    if (std.ascii.eqlIgnoreCase(ext, "ts")) { return "text/typescript"; }
    if (std.ascii.eqlIgnoreCase(ext, "jsx")) { return "text/jsx"; }
    if (std.ascii.eqlIgnoreCase(ext, "tsx")) { return "text/tsx"; }
    if (std.ascii.eqlIgnoreCase(ext, "json")) { return "application/json"; }
    if (std.ascii.eqlIgnoreCase(ext, "jsonld")) { return "application/ld+json"; }
    if (std.ascii.eqlIgnoreCase(ext, "json5")) { return "application/json5"; }
    if (std.ascii.eqlIgnoreCase(ext, "geojson")) { return "application/geo+json"; }
    if (std.ascii.eqlIgnoreCase(ext, "xml")) { return "application/xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "xsl")) { return "application/xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "xsd")) { return "application/xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "xhtml")) { return "application/xhtml+xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "rss")) { return "application/rss+xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "atom")) { return "application/atom+xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "svg")) { return "image/svg+xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "svgz")) { return "image/svg+xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "txt")) { return "text/plain"; }
    if (std.ascii.eqlIgnoreCase(ext, "text")) { return "text/plain"; }
    if (std.ascii.eqlIgnoreCase(ext, "log")) { return "text/plain"; }
    if (std.ascii.eqlIgnoreCase(ext, "conf")) { return "text/plain"; }
    if (std.ascii.eqlIgnoreCase(ext, "ini")) { return "text/plain"; }
    if (std.ascii.eqlIgnoreCase(ext, "cfg")) { return "text/plain"; }
    if (std.ascii.eqlIgnoreCase(ext, "md")) { return "text/markdown"; }
    if (std.ascii.eqlIgnoreCase(ext, "markdown")) { return "text/markdown"; }
    if (std.ascii.eqlIgnoreCase(ext, "rst")) { return "text/x-rst"; }
    if (std.ascii.eqlIgnoreCase(ext, "csv")) { return "text/csv"; }
    if (std.ascii.eqlIgnoreCase(ext, "tsv")) { return "text/tab-separated-values"; }
    if (std.ascii.eqlIgnoreCase(ext, "ics")) { return "text/calendar"; }
    if (std.ascii.eqlIgnoreCase(ext, "vcf")) { return "text/vcard"; }
    if (std.ascii.eqlIgnoreCase(ext, "vtt")) { return "text/vtt"; }
    if (std.ascii.eqlIgnoreCase(ext, "srt")) { return "application/x-subrip"; }
    if (std.ascii.eqlIgnoreCase(ext, "yaml")) { return "application/yaml"; }
    if (std.ascii.eqlIgnoreCase(ext, "yml")) { return "application/yaml"; }
    if (std.ascii.eqlIgnoreCase(ext, "toml")) { return "application/toml"; }
    if (std.ascii.eqlIgnoreCase(ext, "png")) { return "image/png"; }
    if (std.ascii.eqlIgnoreCase(ext, "jpg")) { return "image/jpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "jpeg")) { return "image/jpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "jpe")) { return "image/jpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "jfif")) { return "image/jpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "gif")) { return "image/gif"; }
    if (std.ascii.eqlIgnoreCase(ext, "webp")) { return "image/webp"; }
    if (std.ascii.eqlIgnoreCase(ext, "avif")) { return "image/avif"; }
    if (std.ascii.eqlIgnoreCase(ext, "heic")) { return "image/heic"; }
    if (std.ascii.eqlIgnoreCase(ext, "heif")) { return "image/heif"; }
    if (std.ascii.eqlIgnoreCase(ext, "bmp")) { return "image/bmp"; }
    if (std.ascii.eqlIgnoreCase(ext, "ico")) { return "image/x-icon"; }
    if (std.ascii.eqlIgnoreCase(ext, "cur")) { return "image/x-icon"; }
    if (std.ascii.eqlIgnoreCase(ext, "tif")) { return "image/tiff"; }
    if (std.ascii.eqlIgnoreCase(ext, "tiff")) { return "image/tiff"; }
    if (std.ascii.eqlIgnoreCase(ext, "psd")) { return "image/vnd.adobe.photoshop"; }
    if (std.ascii.eqlIgnoreCase(ext, "jxl")) { return "image/jxl"; }
    if (std.ascii.eqlIgnoreCase(ext, "jp2")) { return "image/jp2"; }
    if (std.ascii.eqlIgnoreCase(ext, "apng")) { return "image/apng"; }
    if (std.ascii.eqlIgnoreCase(ext, "dds")) { return "image/vnd-ms.dds"; }
    if (std.ascii.eqlIgnoreCase(ext, "mp3")) { return "audio/mpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "mpga")) { return "audio/mpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "m4a")) { return "audio/mp4"; }
    if (std.ascii.eqlIgnoreCase(ext, "aac")) { return "audio/aac"; }
    if (std.ascii.eqlIgnoreCase(ext, "ogg")) { return "audio/ogg"; }
    if (std.ascii.eqlIgnoreCase(ext, "oga")) { return "audio/ogg"; }
    if (std.ascii.eqlIgnoreCase(ext, "opus")) { return "audio/opus"; }
    if (std.ascii.eqlIgnoreCase(ext, "flac")) { return "audio/flac"; }
    if (std.ascii.eqlIgnoreCase(ext, "wav")) { return "audio/wav"; }
    if (std.ascii.eqlIgnoreCase(ext, "weba")) { return "audio/webm"; }
    if (std.ascii.eqlIgnoreCase(ext, "mid")) { return "audio/midi"; }
    if (std.ascii.eqlIgnoreCase(ext, "midi")) { return "audio/midi"; }
    if (std.ascii.eqlIgnoreCase(ext, "aif")) { return "audio/aiff"; }
    if (std.ascii.eqlIgnoreCase(ext, "aiff")) { return "audio/aiff"; }
    if (std.ascii.eqlIgnoreCase(ext, "m3u")) { return "audio/x-mpegurl"; }
    if (std.ascii.eqlIgnoreCase(ext, "m3u8")) { return "application/vnd.apple.mpegurl"; }
    if (std.ascii.eqlIgnoreCase(ext, "mp4")) { return "video/mp4"; }
    if (std.ascii.eqlIgnoreCase(ext, "m4v")) { return "video/mp4"; }
    if (std.ascii.eqlIgnoreCase(ext, "webm")) { return "video/webm"; }
    if (std.ascii.eqlIgnoreCase(ext, "ogv")) { return "video/ogg"; }
    if (std.ascii.eqlIgnoreCase(ext, "mov")) { return "video/quicktime"; }
    if (std.ascii.eqlIgnoreCase(ext, "qt")) { return "video/quicktime"; }
    if (std.ascii.eqlIgnoreCase(ext, "avi")) { return "video/x-msvideo"; }
    if (std.ascii.eqlIgnoreCase(ext, "wmv")) { return "video/x-ms-wmv"; }
    if (std.ascii.eqlIgnoreCase(ext, "mkv")) { return "video/x-matroska"; }
    if (std.ascii.eqlIgnoreCase(ext, "flv")) { return "video/x-flv"; }
    if (std.ascii.eqlIgnoreCase(ext, "mpeg")) { return "video/mpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "mpg")) { return "video/mpeg"; }
    if (std.ascii.eqlIgnoreCase(ext, "3gp")) { return "video/3gpp"; }
    if (std.ascii.eqlIgnoreCase(ext, "3g2")) { return "video/3gpp2"; }
    if (std.ascii.eqlIgnoreCase(ext, "ts_vid")) { return "video/mp2t"; }
    if (std.ascii.eqlIgnoreCase(ext, "m2ts")) { return "video/mp2t"; }
    if (std.ascii.eqlIgnoreCase(ext, "woff")) { return "font/woff"; }
    if (std.ascii.eqlIgnoreCase(ext, "woff2")) { return "font/woff2"; }
    if (std.ascii.eqlIgnoreCase(ext, "ttf")) { return "font/ttf"; }
    if (std.ascii.eqlIgnoreCase(ext, "otf")) { return "font/otf"; }
    if (std.ascii.eqlIgnoreCase(ext, "eot")) { return "application/vnd.ms-fontobject"; }
    if (std.ascii.eqlIgnoreCase(ext, "sfnt")) { return "font/sfnt"; }
    if (std.ascii.eqlIgnoreCase(ext, "pdf")) { return "application/pdf"; }
    if (std.ascii.eqlIgnoreCase(ext, "ps")) { return "application/postscript"; }
    if (std.ascii.eqlIgnoreCase(ext, "eps")) { return "application/postscript"; }
    if (std.ascii.eqlIgnoreCase(ext, "rtf")) { return "application/rtf"; }
    if (std.ascii.eqlIgnoreCase(ext, "doc")) { return "application/msword"; }
    if (std.ascii.eqlIgnoreCase(ext, "docx")) { return "application/vnd.openxmlformats-officedocument.wordprocessingml.document"; }
    if (std.ascii.eqlIgnoreCase(ext, "xls")) { return "application/vnd.ms-excel"; }
    if (std.ascii.eqlIgnoreCase(ext, "xlsx")) { return "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"; }
    if (std.ascii.eqlIgnoreCase(ext, "ppt")) { return "application/vnd.ms-powerpoint"; }
    if (std.ascii.eqlIgnoreCase(ext, "pptx")) { return "application/vnd.openxmlformats-officedocument.presentationml.presentation"; }
    if (std.ascii.eqlIgnoreCase(ext, "odt")) { return "application/vnd.oasis.opendocument.text"; }
    if (std.ascii.eqlIgnoreCase(ext, "ods")) { return "application/vnd.oasis.opendocument.spreadsheet"; }
    if (std.ascii.eqlIgnoreCase(ext, "odp")) { return "application/vnd.oasis.opendocument.presentation"; }
    if (std.ascii.eqlIgnoreCase(ext, "epub")) { return "application/epub+zip"; }
    if (std.ascii.eqlIgnoreCase(ext, "mobi")) { return "application/x-mobipocket-ebook"; }
    if (std.ascii.eqlIgnoreCase(ext, "zip")) { return "application/zip"; }
    if (std.ascii.eqlIgnoreCase(ext, "gz")) { return "application/gzip"; }
    if (std.ascii.eqlIgnoreCase(ext, "tgz")) { return "application/gzip"; }
    if (std.ascii.eqlIgnoreCase(ext, "tar")) { return "application/x-tar"; }
    if (std.ascii.eqlIgnoreCase(ext, "bz2")) { return "application/x-bzip2"; }
    if (std.ascii.eqlIgnoreCase(ext, "xz")) { return "application/x-xz"; }
    if (std.ascii.eqlIgnoreCase(ext, "zst")) { return "application/zstd"; }
    if (std.ascii.eqlIgnoreCase(ext, "lz4")) { return "application/x-lz4"; }
    if (std.ascii.eqlIgnoreCase(ext, "br")) { return "application/x-brotli"; }
    if (std.ascii.eqlIgnoreCase(ext, "7z")) { return "application/x-7z-compressed"; }
    if (std.ascii.eqlIgnoreCase(ext, "rar")) { return "application/vnd.rar"; }
    if (std.ascii.eqlIgnoreCase(ext, "cab")) { return "application/vnd.ms-cab-compressed"; }
    if (std.ascii.eqlIgnoreCase(ext, "deb")) { return "application/vnd.debian.binary-package"; }
    if (std.ascii.eqlIgnoreCase(ext, "rpm")) { return "application/x-rpm"; }
    if (std.ascii.eqlIgnoreCase(ext, "dmg")) { return "application/x-apple-diskimage"; }
    if (std.ascii.eqlIgnoreCase(ext, "iso")) { return "application/x-iso9660-image"; }
    if (std.ascii.eqlIgnoreCase(ext, "apk")) { return "application/vnd.android.package-archive"; }
    if (std.ascii.eqlIgnoreCase(ext, "jar")) { return "application/java-archive"; }
    if (std.ascii.eqlIgnoreCase(ext, "war")) { return "application/java-archive"; }
    if (std.ascii.eqlIgnoreCase(ext, "ear")) { return "application/java-archive"; }
    if (std.ascii.eqlIgnoreCase(ext, "wasm")) { return "application/wasm"; }
    if (std.ascii.eqlIgnoreCase(ext, "bin")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "exe")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "dll")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "so")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "dylib")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "o")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "a")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "img")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "sqlite")) { return "application/vnd.sqlite3"; }
    if (std.ascii.eqlIgnoreCase(ext, "db")) { return "application/vnd.sqlite3"; }
    if (std.ascii.eqlIgnoreCase(ext, "parquet")) { return "application/vnd.apache.parquet"; }
    if (std.ascii.eqlIgnoreCase(ext, "arrow")) { return "application/vnd.apache.arrow.stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "protobuf")) { return "application/protobuf"; }
    if (std.ascii.eqlIgnoreCase(ext, "pb")) { return "application/protobuf"; }
    if (std.ascii.eqlIgnoreCase(ext, "msgpack")) { return "application/msgpack"; }
    if (std.ascii.eqlIgnoreCase(ext, "cbor")) { return "application/cbor"; }
    if (std.ascii.eqlIgnoreCase(ext, "bson")) { return "application/bson"; }
    if (std.ascii.eqlIgnoreCase(ext, "avro")) { return "application/avro"; }
    if (std.ascii.eqlIgnoreCase(ext, "graphql")) { return "application/graphql"; }
    if (std.ascii.eqlIgnoreCase(ext, "gql")) { return "application/graphql"; }
    if (std.ascii.eqlIgnoreCase(ext, "pem")) { return "application/x-pem-file"; }
    if (std.ascii.eqlIgnoreCase(ext, "crt")) { return "application/x-x509-ca-cert"; }
    if (std.ascii.eqlIgnoreCase(ext, "cer")) { return "application/pkix-cert"; }
    if (std.ascii.eqlIgnoreCase(ext, "der")) { return "application/x-x509-ca-cert"; }
    if (std.ascii.eqlIgnoreCase(ext, "p12")) { return "application/x-pkcs12"; }
    if (std.ascii.eqlIgnoreCase(ext, "pfx")) { return "application/x-pkcs12"; }
    if (std.ascii.eqlIgnoreCase(ext, "csr")) { return "application/pkcs10"; }
    if (std.ascii.eqlIgnoreCase(ext, "crl")) { return "application/pkix-crl"; }
    if (std.ascii.eqlIgnoreCase(ext, "jwk")) { return "application/jwk+json"; }
    if (std.ascii.eqlIgnoreCase(ext, "jwt")) { return "application/jwt"; }
    if (std.ascii.eqlIgnoreCase(ext, "pgp")) { return "application/pgp-encrypted"; }
    if (std.ascii.eqlIgnoreCase(ext, "asc")) { return "application/pgp-signature"; }
    if (std.ascii.eqlIgnoreCase(ext, "c")) { return "text/x-c"; }
    if (std.ascii.eqlIgnoreCase(ext, "h")) { return "text/x-c"; }
    if (std.ascii.eqlIgnoreCase(ext, "cpp")) { return "text/x-c++"; }
    if (std.ascii.eqlIgnoreCase(ext, "hpp")) { return "text/x-c++"; }
    if (std.ascii.eqlIgnoreCase(ext, "cc")) { return "text/x-c++"; }
    if (std.ascii.eqlIgnoreCase(ext, "cxx")) { return "text/x-c++"; }
    if (std.ascii.eqlIgnoreCase(ext, "rs")) { return "text/x-rust"; }
    if (std.ascii.eqlIgnoreCase(ext, "zig")) { return "text/x-zig"; }
    if (std.ascii.eqlIgnoreCase(ext, "cp")) { return "text/x-cp"; }
    if (std.ascii.eqlIgnoreCase(ext, "go")) { return "text/x-go"; }
    if (std.ascii.eqlIgnoreCase(ext, "py")) { return "text/x-python"; }
    if (std.ascii.eqlIgnoreCase(ext, "rb")) { return "text/x-ruby"; }
    if (std.ascii.eqlIgnoreCase(ext, "java")) { return "text/x-java-source"; }
    if (std.ascii.eqlIgnoreCase(ext, "kt")) { return "text/x-kotlin"; }
    if (std.ascii.eqlIgnoreCase(ext, "swift")) { return "text/x-swift"; }
    if (std.ascii.eqlIgnoreCase(ext, "sh")) { return "application/x-sh"; }
    if (std.ascii.eqlIgnoreCase(ext, "bash")) { return "application/x-sh"; }
    if (std.ascii.eqlIgnoreCase(ext, "zsh")) { return "application/x-sh"; }
    if (std.ascii.eqlIgnoreCase(ext, "ps1")) { return "application/x-powershell"; }
    if (std.ascii.eqlIgnoreCase(ext, "bat")) { return "application/x-msdos-program"; }
    if (std.ascii.eqlIgnoreCase(ext, "sql")) { return "application/sql"; }
    if (std.ascii.eqlIgnoreCase(ext, "lua")) { return "text/x-lua"; }
    if (std.ascii.eqlIgnoreCase(ext, "php")) { return "application/x-httpd-php"; }
    if (std.ascii.eqlIgnoreCase(ext, "pl")) { return "text/x-perl"; }
    if (std.ascii.eqlIgnoreCase(ext, "r")) { return "text/x-r"; }
    if (std.ascii.eqlIgnoreCase(ext, "jl")) { return "text/x-julia"; }
    if (std.ascii.eqlIgnoreCase(ext, "ex")) { return "text/x-elixir"; }
    if (std.ascii.eqlIgnoreCase(ext, "erl")) { return "text/x-erlang"; }
    if (std.ascii.eqlIgnoreCase(ext, "hs")) { return "text/x-haskell"; }
    if (std.ascii.eqlIgnoreCase(ext, "ml")) { return "text/x-ocaml"; }
    if (std.ascii.eqlIgnoreCase(ext, "scala")) { return "text/x-scala"; }
    if (std.ascii.eqlIgnoreCase(ext, "dart")) { return "text/x-dart"; }
    if (std.ascii.eqlIgnoreCase(ext, "cs")) { return "text/x-csharp"; }
    if (std.ascii.eqlIgnoreCase(ext, "fs")) { return "text/x-fsharp"; }
    if (std.ascii.eqlIgnoreCase(ext, "vb")) { return "text/x-vb"; }
    if (std.ascii.eqlIgnoreCase(ext, "dockerfile")) { return "text/x-dockerfile"; }
    if (std.ascii.eqlIgnoreCase(ext, "makefile")) { return "text/x-makefile"; }
    if (std.ascii.eqlIgnoreCase(ext, "cmake")) { return "text/x-cmake"; }
    if (std.ascii.eqlIgnoreCase(ext, "tex")) { return "application/x-tex"; }
    if (std.ascii.eqlIgnoreCase(ext, "latex")) { return "application/x-latex"; }
    if (std.ascii.eqlIgnoreCase(ext, "bib")) { return "application/x-bibtex"; }
    if (std.ascii.eqlIgnoreCase(ext, "gltf")) { return "model/gltf+json"; }
    if (std.ascii.eqlIgnoreCase(ext, "glb")) { return "model/gltf-binary"; }
    if (std.ascii.eqlIgnoreCase(ext, "obj")) { return "model/obj"; }
    if (std.ascii.eqlIgnoreCase(ext, "stl")) { return "model/stl"; }
    if (std.ascii.eqlIgnoreCase(ext, "usdz")) { return "model/vnd.usdz+zip"; }
    if (std.ascii.eqlIgnoreCase(ext, "fbx")) { return "application/octet-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "kml")) { return "application/vnd.google-earth.kml+xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "kmz")) { return "application/vnd.google-earth.kmz"; }
    if (std.ascii.eqlIgnoreCase(ext, "gpx")) { return "application/gpx+xml"; }
    if (std.ascii.eqlIgnoreCase(ext, "torrent")) { return "application/x-bittorrent"; }
    if (std.ascii.eqlIgnoreCase(ext, "har")) { return "application/json"; }
    if (std.ascii.eqlIgnoreCase(ext, "map")) { return "application/json"; }
    if (std.ascii.eqlIgnoreCase(ext, "webmanifest")) { return "application/manifest+json"; }
    if (std.ascii.eqlIgnoreCase(ext, "ndjson")) { return "application/x-ndjson"; }
    if (std.ascii.eqlIgnoreCase(ext, "jsonl")) { return "application/x-ndjson"; }
    if (std.ascii.eqlIgnoreCase(ext, "sse")) { return "text/event-stream"; }
    if (std.ascii.eqlIgnoreCase(ext, "diff")) { return "text/x-diff"; }
    if (std.ascii.eqlIgnoreCase(ext, "patch")) { return "text/x-diff"; }
    return "application/octet-stream";
}

pub fn mimeTypeForPath(path: []const u8): []const u8 {
    const dot = std.mem.lastIndexOfScalar(u8, path, '.') orelse return "application/octet-stream";
    if (slash := std.mem.lastIndexOfScalar(u8, path, '/')) {
        if (dot < slash) { return "application/octet-stream"; }
    }
    return mimeTypeForExtension(path[(dot + 1)..]);
}

pub fn extensionForMimeType(mime_in: []const u8): ([]const u8)? {
    const semi = std.mem.indexOfScalar(u8, mime_in, ';') orelse mime_in.len;
    const mime = std.mem.trim(u8, mime_in[0..semi], " \t");
    if (std.ascii.eqlIgnoreCase(mime, "text/html")) { return "html"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/css")) { return "css"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/javascript")) { return "js"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/typescript")) { return "ts"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/jsx")) { return "jsx"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/tsx")) { return "tsx"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/json")) { return "json"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/ld+json")) { return "jsonld"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/json5")) { return "json5"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/geo+json")) { return "geojson"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/xml")) { return "xml"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/xhtml+xml")) { return "xhtml"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/rss+xml")) { return "rss"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/atom+xml")) { return "atom"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/svg+xml")) { return "svg"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/plain")) { return "txt"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/markdown")) { return "md"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-rst")) { return "rst"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/csv")) { return "csv"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/tab-separated-values")) { return "tsv"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/calendar")) { return "ics"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/vcard")) { return "vcf"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/vtt")) { return "vtt"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-subrip")) { return "srt"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/yaml")) { return "yaml"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/toml")) { return "toml"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/png")) { return "png"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/jpeg")) { return "jpg"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/gif")) { return "gif"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/webp")) { return "webp"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/avif")) { return "avif"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/heic")) { return "heic"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/heif")) { return "heif"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/bmp")) { return "bmp"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/x-icon")) { return "ico"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/tiff")) { return "tif"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/vnd.adobe.photoshop")) { return "psd"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/jxl")) { return "jxl"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/jp2")) { return "jp2"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/apng")) { return "apng"; }
    if (std.ascii.eqlIgnoreCase(mime, "image/vnd-ms.dds")) { return "dds"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/mpeg")) { return "mp3"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/mp4")) { return "m4a"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/aac")) { return "aac"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/ogg")) { return "ogg"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/opus")) { return "opus"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/flac")) { return "flac"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/wav")) { return "wav"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/webm")) { return "weba"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/midi")) { return "mid"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/aiff")) { return "aif"; }
    if (std.ascii.eqlIgnoreCase(mime, "audio/x-mpegurl")) { return "m3u"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.apple.mpegurl")) { return "m3u8"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/mp4")) { return "mp4"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/webm")) { return "webm"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/ogg")) { return "ogv"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/quicktime")) { return "mov"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/x-msvideo")) { return "avi"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/x-ms-wmv")) { return "wmv"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/x-matroska")) { return "mkv"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/x-flv")) { return "flv"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/mpeg")) { return "mpeg"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/3gpp")) { return "3gp"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/3gpp2")) { return "3g2"; }
    if (std.ascii.eqlIgnoreCase(mime, "video/mp2t")) { return "ts_vid"; }
    if (std.ascii.eqlIgnoreCase(mime, "font/woff")) { return "woff"; }
    if (std.ascii.eqlIgnoreCase(mime, "font/woff2")) { return "woff2"; }
    if (std.ascii.eqlIgnoreCase(mime, "font/ttf")) { return "ttf"; }
    if (std.ascii.eqlIgnoreCase(mime, "font/otf")) { return "otf"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.ms-fontobject")) { return "eot"; }
    if (std.ascii.eqlIgnoreCase(mime, "font/sfnt")) { return "sfnt"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/pdf")) { return "pdf"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/postscript")) { return "ps"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/rtf")) { return "rtf"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/msword")) { return "doc"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.openxmlformats-officedocument.wordprocessingml.document")) { return "docx"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.ms-excel")) { return "xls"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.openxmlformats-officedocument.spreadsheetml.sheet")) { return "xlsx"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.ms-powerpoint")) { return "ppt"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.openxmlformats-officedocument.presentationml.presentation")) { return "pptx"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.oasis.opendocument.text")) { return "odt"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.oasis.opendocument.spreadsheet")) { return "ods"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.oasis.opendocument.presentation")) { return "odp"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/epub+zip")) { return "epub"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-mobipocket-ebook")) { return "mobi"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/zip")) { return "zip"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/gzip")) { return "gz"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-tar")) { return "tar"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-bzip2")) { return "bz2"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-xz")) { return "xz"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/zstd")) { return "zst"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-lz4")) { return "lz4"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-brotli")) { return "br"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-7z-compressed")) { return "7z"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.rar")) { return "rar"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.ms-cab-compressed")) { return "cab"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.debian.binary-package")) { return "deb"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-rpm")) { return "rpm"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-apple-diskimage")) { return "dmg"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-iso9660-image")) { return "iso"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.android.package-archive")) { return "apk"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/java-archive")) { return "jar"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/wasm")) { return "wasm"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/octet-stream")) { return "bin"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.sqlite3")) { return "sqlite"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.apache.parquet")) { return "parquet"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.apache.arrow.stream")) { return "arrow"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/protobuf")) { return "protobuf"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/msgpack")) { return "msgpack"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/cbor")) { return "cbor"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/bson")) { return "bson"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/avro")) { return "avro"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/graphql")) { return "graphql"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-pem-file")) { return "pem"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-x509-ca-cert")) { return "crt"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/pkix-cert")) { return "cer"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-pkcs12")) { return "p12"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/pkcs10")) { return "csr"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/pkix-crl")) { return "crl"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/jwk+json")) { return "jwk"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/jwt")) { return "jwt"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/pgp-encrypted")) { return "pgp"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/pgp-signature")) { return "asc"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-c")) { return "c"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-c++")) { return "cpp"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-rust")) { return "rs"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-zig")) { return "zig"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-cp")) { return "cp"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-go")) { return "go"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-python")) { return "py"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-ruby")) { return "rb"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-java-source")) { return "java"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-kotlin")) { return "kt"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-swift")) { return "swift"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-sh")) { return "sh"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-powershell")) { return "ps1"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-msdos-program")) { return "bat"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/sql")) { return "sql"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-lua")) { return "lua"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-httpd-php")) { return "php"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-perl")) { return "pl"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-r")) { return "r"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-julia")) { return "jl"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-elixir")) { return "ex"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-erlang")) { return "erl"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-haskell")) { return "hs"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-ocaml")) { return "ml"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-scala")) { return "scala"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-dart")) { return "dart"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-csharp")) { return "cs"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-fsharp")) { return "fs"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-vb")) { return "vb"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-dockerfile")) { return "dockerfile"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-makefile")) { return "makefile"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-cmake")) { return "cmake"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-tex")) { return "tex"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-latex")) { return "latex"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-bibtex")) { return "bib"; }
    if (std.ascii.eqlIgnoreCase(mime, "model/gltf+json")) { return "gltf"; }
    if (std.ascii.eqlIgnoreCase(mime, "model/gltf-binary")) { return "glb"; }
    if (std.ascii.eqlIgnoreCase(mime, "model/obj")) { return "obj"; }
    if (std.ascii.eqlIgnoreCase(mime, "model/stl")) { return "stl"; }
    if (std.ascii.eqlIgnoreCase(mime, "model/vnd.usdz+zip")) { return "usdz"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.google-earth.kml+xml")) { return "kml"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/vnd.google-earth.kmz")) { return "kmz"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/gpx+xml")) { return "gpx"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-bittorrent")) { return "torrent"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/manifest+json")) { return "webmanifest"; }
    if (std.ascii.eqlIgnoreCase(mime, "application/x-ndjson")) { return "ndjson"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/event-stream")) { return "sse"; }
    if (std.ascii.eqlIgnoreCase(mime, "text/x-diff")) { return "diff"; }
    return null;
}

pub fn isCompressibleMimeType(mime_in: []const u8): bool {
    const semi = std.mem.indexOfScalar(u8, mime_in, ';') orelse mime_in.len;
    const mime = std.mem.trim(u8, mime_in[0..semi], " \t");
    if (std.ascii.startsWithIgnoreCase(mime, "text/")) { return true; }
    if (std.ascii.eqlIgnoreCase(mime, "application/json")) { return true; }
    if (std.ascii.eqlIgnoreCase(mime, "application/xml")) { return true; }
    if (std.ascii.eqlIgnoreCase(mime, "application/javascript")) { return true; }
    if (std.ascii.eqlIgnoreCase(mime, "image/svg+xml")) { return true; }
    if (std.ascii.eqlIgnoreCase(mime, "application/wasm")) { return true; }
    if (std.mem.endsWith(u8, mime, "+json") || std.mem.endsWith(u8, mime, "+xml")) { return true; }
    return false;
}

pub fn isHopByHopHeader(name: []const u8): bool {
    if (std.ascii.eqlIgnoreCase(name, "Connection")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Keep-Alive")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Proxy-Authenticate")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Proxy-Authorization")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "TE")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Trailer")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Transfer-Encoding")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Upgrade")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Proxy-Connection")) { return true; }
    return false;
}

pub fn isCorsSafelistedRequestHeader(name: []const u8): bool {
    if (std.ascii.eqlIgnoreCase(name, "Accept")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Language")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Language")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Type")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Range")) { return true; }
    return false;
}

pub fn isCorsSafelistedResponseHeader(name: []const u8): bool {
    if (std.ascii.eqlIgnoreCase(name, "Cache-Control")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Language")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Length")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Type")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Expires")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Last-Modified")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Pragma")) { return true; }
    return false;
}

pub fn isForbiddenRequestHeader(name: []const u8): bool {
    if (std.ascii.startsWithIgnoreCase(name, "Proxy-") || std.ascii.startsWithIgnoreCase(name, "Sec-")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Charset")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Encoding")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Request-Headers")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Request-Method")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Connection")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Length")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Cookie")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Cookie2")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Date")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "DNT")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Expect")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Host")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Keep-Alive")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Origin")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Referer")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Set-Cookie")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "TE")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Trailer")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Transfer-Encoding")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Upgrade")) { return true; }
    if (std.ascii.eqlIgnoreCase(name, "Via")) { return true; }
    return false;
}

pub struct HeaderMeta {
    pub canonical_name: []const u8;
    pub direction: []const u8;
    pub comma_joinable: bool;
}

pub fn lookupStandardHeader(name: []const u8): (HeaderMeta)? {
    if (std.ascii.eqlIgnoreCase(name, "Accept")) { return HeaderMeta { canonical_name: "Accept", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-CH")) { return HeaderMeta { canonical_name: "Accept-CH", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Charset")) { return HeaderMeta { canonical_name: "Accept-Charset", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Encoding")) { return HeaderMeta { canonical_name: "Accept-Encoding", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Language")) { return HeaderMeta { canonical_name: "Accept-Language", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Patch")) { return HeaderMeta { canonical_name: "Accept-Patch", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Post")) { return HeaderMeta { canonical_name: "Accept-Post", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Accept-Ranges")) { return HeaderMeta { canonical_name: "Accept-Ranges", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Allow-Credentials")) { return HeaderMeta { canonical_name: "Access-Control-Allow-Credentials", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Allow-Headers")) { return HeaderMeta { canonical_name: "Access-Control-Allow-Headers", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Allow-Methods")) { return HeaderMeta { canonical_name: "Access-Control-Allow-Methods", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Allow-Origin")) { return HeaderMeta { canonical_name: "Access-Control-Allow-Origin", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Expose-Headers")) { return HeaderMeta { canonical_name: "Access-Control-Expose-Headers", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Max-Age")) { return HeaderMeta { canonical_name: "Access-Control-Max-Age", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Request-Headers")) { return HeaderMeta { canonical_name: "Access-Control-Request-Headers", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Access-Control-Request-Method")) { return HeaderMeta { canonical_name: "Access-Control-Request-Method", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Age")) { return HeaderMeta { canonical_name: "Age", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Allow")) { return HeaderMeta { canonical_name: "Allow", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Alt-Svc")) { return HeaderMeta { canonical_name: "Alt-Svc", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Alt-Used")) { return HeaderMeta { canonical_name: "Alt-Used", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Authorization")) { return HeaderMeta { canonical_name: "Authorization", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Cache-Control")) { return HeaderMeta { canonical_name: "Cache-Control", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Clear-Site-Data")) { return HeaderMeta { canonical_name: "Clear-Site-Data", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Connection")) { return HeaderMeta { canonical_name: "Connection", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Disposition")) { return HeaderMeta { canonical_name: "Content-Disposition", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Encoding")) { return HeaderMeta { canonical_name: "Content-Encoding", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Language")) { return HeaderMeta { canonical_name: "Content-Language", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Length")) { return HeaderMeta { canonical_name: "Content-Length", direction: "both", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Location")) { return HeaderMeta { canonical_name: "Content-Location", direction: "both", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Range")) { return HeaderMeta { canonical_name: "Content-Range", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Security-Policy")) { return HeaderMeta { canonical_name: "Content-Security-Policy", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Security-Policy-Report-Only")) { return HeaderMeta { canonical_name: "Content-Security-Policy-Report-Only", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Content-Type")) { return HeaderMeta { canonical_name: "Content-Type", direction: "both", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Cookie")) { return HeaderMeta { canonical_name: "Cookie", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Cross-Origin-Embedder-Policy")) { return HeaderMeta { canonical_name: "Cross-Origin-Embedder-Policy", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Cross-Origin-Opener-Policy")) { return HeaderMeta { canonical_name: "Cross-Origin-Opener-Policy", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Cross-Origin-Resource-Policy")) { return HeaderMeta { canonical_name: "Cross-Origin-Resource-Policy", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Date")) { return HeaderMeta { canonical_name: "Date", direction: "both", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Digest")) { return HeaderMeta { canonical_name: "Digest", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "DNT")) { return HeaderMeta { canonical_name: "DNT", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Early-Data")) { return HeaderMeta { canonical_name: "Early-Data", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "ETag")) { return HeaderMeta { canonical_name: "ETag", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Expect")) { return HeaderMeta { canonical_name: "Expect", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Expect-CT")) { return HeaderMeta { canonical_name: "Expect-CT", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Expires")) { return HeaderMeta { canonical_name: "Expires", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Forwarded")) { return HeaderMeta { canonical_name: "Forwarded", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "From")) { return HeaderMeta { canonical_name: "From", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Host")) { return HeaderMeta { canonical_name: "Host", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "If-Match")) { return HeaderMeta { canonical_name: "If-Match", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "If-Modified-Since")) { return HeaderMeta { canonical_name: "If-Modified-Since", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "If-None-Match")) { return HeaderMeta { canonical_name: "If-None-Match", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "If-Range")) { return HeaderMeta { canonical_name: "If-Range", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "If-Unmodified-Since")) { return HeaderMeta { canonical_name: "If-Unmodified-Since", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Keep-Alive")) { return HeaderMeta { canonical_name: "Keep-Alive", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Last-Modified")) { return HeaderMeta { canonical_name: "Last-Modified", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Link")) { return HeaderMeta { canonical_name: "Link", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Location")) { return HeaderMeta { canonical_name: "Location", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Max-Forwards")) { return HeaderMeta { canonical_name: "Max-Forwards", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "NEL")) { return HeaderMeta { canonical_name: "NEL", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Origin")) { return HeaderMeta { canonical_name: "Origin", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Permissions-Policy")) { return HeaderMeta { canonical_name: "Permissions-Policy", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Pragma")) { return HeaderMeta { canonical_name: "Pragma", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Prefer")) { return HeaderMeta { canonical_name: "Prefer", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Preference-Applied")) { return HeaderMeta { canonical_name: "Preference-Applied", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Proxy-Authenticate")) { return HeaderMeta { canonical_name: "Proxy-Authenticate", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Proxy-Authorization")) { return HeaderMeta { canonical_name: "Proxy-Authorization", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Range")) { return HeaderMeta { canonical_name: "Range", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Referer")) { return HeaderMeta { canonical_name: "Referer", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Referrer-Policy")) { return HeaderMeta { canonical_name: "Referrer-Policy", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Refresh")) { return HeaderMeta { canonical_name: "Refresh", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Report-To")) { return HeaderMeta { canonical_name: "Report-To", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Retry-After")) { return HeaderMeta { canonical_name: "Retry-After", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Save-Data")) { return HeaderMeta { canonical_name: "Save-Data", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-Fetch-Dest")) { return HeaderMeta { canonical_name: "Sec-Fetch-Dest", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-Fetch-Mode")) { return HeaderMeta { canonical_name: "Sec-Fetch-Mode", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-Fetch-Site")) { return HeaderMeta { canonical_name: "Sec-Fetch-Site", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-Fetch-User")) { return HeaderMeta { canonical_name: "Sec-Fetch-User", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-WebSocket-Accept")) { return HeaderMeta { canonical_name: "Sec-WebSocket-Accept", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-WebSocket-Extensions")) { return HeaderMeta { canonical_name: "Sec-WebSocket-Extensions", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-WebSocket-Key")) { return HeaderMeta { canonical_name: "Sec-WebSocket-Key", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-WebSocket-Protocol")) { return HeaderMeta { canonical_name: "Sec-WebSocket-Protocol", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Sec-WebSocket-Version")) { return HeaderMeta { canonical_name: "Sec-WebSocket-Version", direction: "both", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Server")) { return HeaderMeta { canonical_name: "Server", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Server-Timing")) { return HeaderMeta { canonical_name: "Server-Timing", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Service-Worker-Allowed")) { return HeaderMeta { canonical_name: "Service-Worker-Allowed", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Set-Cookie")) { return HeaderMeta { canonical_name: "Set-Cookie", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "SourceMap")) { return HeaderMeta { canonical_name: "SourceMap", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Strict-Transport-Security")) { return HeaderMeta { canonical_name: "Strict-Transport-Security", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "TE")) { return HeaderMeta { canonical_name: "TE", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Timing-Allow-Origin")) { return HeaderMeta { canonical_name: "Timing-Allow-Origin", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Trailer")) { return HeaderMeta { canonical_name: "Trailer", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Transfer-Encoding")) { return HeaderMeta { canonical_name: "Transfer-Encoding", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Upgrade")) { return HeaderMeta { canonical_name: "Upgrade", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Upgrade-Insecure-Requests")) { return HeaderMeta { canonical_name: "Upgrade-Insecure-Requests", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "User-Agent")) { return HeaderMeta { canonical_name: "User-Agent", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "Vary")) { return HeaderMeta { canonical_name: "Vary", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Via")) { return HeaderMeta { canonical_name: "Via", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "Warning")) { return HeaderMeta { canonical_name: "Warning", direction: "both", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "WWW-Authenticate")) { return HeaderMeta { canonical_name: "WWW-Authenticate", direction: "response", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "X-Content-Type-Options")) { return HeaderMeta { canonical_name: "X-Content-Type-Options", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "X-DNS-Prefetch-Control")) { return HeaderMeta { canonical_name: "X-DNS-Prefetch-Control", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "X-Forwarded-For")) { return HeaderMeta { canonical_name: "X-Forwarded-For", direction: "request", comma_joinable: true }; }
    if (std.ascii.eqlIgnoreCase(name, "X-Forwarded-Host")) { return HeaderMeta { canonical_name: "X-Forwarded-Host", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "X-Forwarded-Proto")) { return HeaderMeta { canonical_name: "X-Forwarded-Proto", direction: "request", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "X-Frame-Options")) { return HeaderMeta { canonical_name: "X-Frame-Options", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "X-Powered-By")) { return HeaderMeta { canonical_name: "X-Powered-By", direction: "response", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "X-Request-ID")) { return HeaderMeta { canonical_name: "X-Request-ID", direction: "both", comma_joinable: false }; }
    if (std.ascii.eqlIgnoreCase(name, "X-XSS-Protection")) { return HeaderMeta { canonical_name: "X-XSS-Protection", direction: "response", comma_joinable: false }; }
    return null;
}
