// Source: crates.io/gix-url@0.41.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1947 -> CP LOC: 2031 (104.3%)
//
// Parsing and serialization of Git URLs.
//
// Ported 1:1 from `crates.io/gix-url@0.41.0` into pure CP:
// - `scheme.cp`:      `Scheme`, `SchemeKind`, `UrlError`
// - `expand_path.cp`: `ForUser`, `ForUserKind`, `ParsedExpandPath`, `expandPathParse`, `expandPathForShell`, `expandPathWith`, `expandPath`
// - `simple_url.cp`:  `ParsedUrl`, `HostPort`, IPv4/IPv6 validation, percent-encoding/decoding
// - `url.cp`:         `Url`, `ArgumentSafety`, `ArgumentSafetyKind`, `QueryPair`, `PathComponents`, serialization
// - `parse.cp`:       `UrlKind`, `InputScheme`, `InputSchemeKind`, `findScheme`, `parse`, `fromParts`

export {
    UrlError,
    SchemeKind,
    Scheme,
} from "./scheme.cp";

export {
    ForUserKind,
    ForUser,
    ParsedExpandPath,
    expandPathParse,
    expandPathForShell,
    expandPathWith,
    expandPath,
} from "./expand_path.cp";

export {
    ParsedUrl,
    HostPort,
    isValidSchemeChar,
    containsWhitespace,
    hasValidPercentEncoding,
    percentDecodeBytes,
    percentDecodedLen,
    percentDecodeUtf8,
    needsHttpPathEncode,
    needsUserinfoEncode,
    percentEncodeHttpPath,
    percentEncodeUserinfo,
    toAsciiLower,
    isValidIpv4,
    isValidIpv6,
    normalizeIpv6Literal,
    isNormalizableHostname,
    normalizeHttpHostname,
    normalizeGitHostname,
    parseHostPort,
} from "./simple_url.cp";

export {
    ArgumentSafetyKind,
    ArgumentSafety,
    QueryPair,
    PathComponents,
    looksLikeCommandLineOption,
    isValidRemoteHelperName,
    Url,
} from "./url.cp";

export {
    UrlKind,
    InputSchemeKind,
    InputScheme,
    findRemoteHelperEnd,
    findScheme,
    parseRemoteHelper,
    parseUrl,
    parseScp,
    parseFileUrl,
    parseLocal,
    parse,
    fromParts,
} from "./parse.cp";
