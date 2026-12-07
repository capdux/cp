// Source: npm/bare-url@2.7.0 (https://github.com/holepunchto/bare-url, Apache-2.0) | Upstream LOC: 1084 -> CP LOC: 1039 (95.8%)
const std = @import("std");

export {
    URLErrorCode,
    BareUrlError,
    URLErrorInfo,
} from "./errors";

export {
    SearchParamEntry,
    SearchParamInput,
    encodeFormComponent,
    decodeFormComponent,
    BareURLSearchParams,
} from "./searchParams";

export {
    BARE_URL_KIND_VERSION,
    isValidSchemeName,
    stripAsciiTabNewline,
    trimC0AndSpace,
    encodeUserinfoComponent,
    BareURL,
} from "./url";

export {
    decodePercentPath,
    encodeFilePath,
    fileURLToPathWithPlatform,
    fileURLToPath,
    pathToFileURLWithPlatform,
    pathToFileURL,
    domainToASCII,
    domainToUnicode,
    UrlFormatParts,
    formatUrl,
} from "./fileUrl";

import { BareURL } from "./url";
import { BareURLSearchParams } from "./searchParams";
import { UrlFormatParts, formatUrl } from "./fileUrl";

pub const URL = BareURL;
pub const URLSearchParams = BareURLSearchParams;

pub fn parse(allocator: std.mem.Allocator, input: []const u8, base: ([]const u8)?): BareURL? {
    return BareURL.parseOrNull(allocator, input, base);
}

pub fn canParse(allocator: std.mem.Allocator, input: []const u8, base: ([]const u8)?): bool {
    return BareURL.canParse(allocator, input, base);
}

pub fn format(allocator: std.mem.Allocator, parts: UrlFormatParts): ![]u8 {
    return formatUrl(allocator, parts);
}
