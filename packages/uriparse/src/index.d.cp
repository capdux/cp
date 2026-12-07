// Type definitions for CP

import { UtilityError, isUnreserved, isSubDelim, isGenDelim, isReserved, isPcharUnencoded, isQueryOrFragmentChar, isUserinfoChar, isRegNameChar, isSchemeChar, isHexDigit, hexVal, HEX_UPPER, PercentDecoded, getPercentEncodedValue, percentEncodedEquality, percentEncodedHash, isPercentEncodedNormalized, normalizePercentEncoded, percentEncodeUnreserved, percentDecode, validatePercentEncodedSlice } from "./utility.cp";
import { UNRESERVED_CHAR_MAP, SUB_DELIM_CHAR_MAP, GEN_DELIM_CHAR_MAP, PCHAR_CHAR_MAP, QUERY_CHAR_MAP, FRAGMENT_CHAR_MAP, USERINFO_CHAR_MAP, REG_NAME_CHAR_MAP, SCHEME_CHAR_MAP, HEX_CHAR_MAP, mapIsUnreserved, mapIsSubDelim, mapIsGenDelim, mapIsPchar, mapIsQueryChar, mapIsFragmentChar, mapIsUserinfoChar, mapIsRegNameChar, mapIsSchemeChar, mapHexValue } from "./char_maps.cp";
import { SchemeStatus, RegisteredSchemeEntry, NUMBER_OF_SCHEMES, MAX_REGISTERED_SCHEME_LENGTH, REGISTERED_SCHEMES, lookupRegisteredScheme, defaultPortForScheme } from "./scheme_table.cp";
import { RegisteredScheme, registeredSchemeFromName } from "./registered_scheme.cp";
import { SchemeError, ParsedScheme, Scheme } from "./scheme.cp";
import { IpAddrError, Ipv4Addr, Ipv6Addr, validateIpFuture } from "./ip_addr.cp";
import { AuthorityError, Username, Password, RegisteredName, HostKind, Host, parsePort, Authority } from "./authority.cp";
import { PathError, Segment, Path, mergePaths } from "./path.cp";
import { QueryError, Query, QueryPair, QueryPairIter, QueryBuilder } from "./query.cp";
import { FragmentError, Fragment } from "./fragment.cp";
import { URIReferenceError, URIReference, URIReferenceBuilder } from "./uri_reference.cp";
import { URIError, URI, URIBuilder } from "./uri.cp";
import { RelativeReferenceError, RelativeReference, RelativeReferenceBuilder } from "./relative_reference.cp";
import { TemplateError, TemplateOp, TemplateVarKind, TemplateVar, TemplateContext, expandUriTemplate, extractTemplateVariables } from "./template.cp";
import { formUrlDecode, formUrlEncode, FormEntry, FormQuery } from "./form_query.cp";
import { DataUriError, MediaParam, DataUri } from "./data_uri.cp";
import { UrnError, validateNid, Urn } from "./urn.cp";
import { FileUriError, isWindowsDrivePath, posixPathToFileUri, windowsPathToFileUri, fileUriToPosixPath, fileUriToWindowsPath } from "./file_uri.cp";
import { MailtoError, MailtoHeader, isValidEmailAddr, MailtoUri } from "./mailto_uri.cp";
import { IriError, isIriUcschar, isIriPrivate, iriToUri, uriToIri, punycodeEncodeLabel, idnaHostToAscii } from "./iri.cp";
import { RouteParam, RouteMatch, matchPathPattern, diffRelativeUri, matchHostPattern, isOriginAllowed } from "./router_match.cp";
import { canonicalizeUriString, urisEquivalent, isSameDocument, redactCredentials, joinPathSegment, withQueryParam, withoutQueryParam, isLocalhostUri, isSubpathOf, DomainParts, splitDomainParts, pathExtension } from "./uri_ops.cp";
import { PercentEncodeSet, encodeUriComponent, encodeUriPath, encodeUriQuery } from "./percent_sets.cp";
import { LinkHeaderError, LinkParam, LinkEntry, LinkHeader } from "./link_header.cp";
import { MagnetError, MagnetUri } from "./magnet_uri.cp";
import { DsnError, DsnEndpoint, ConnectionDsn } from "./jdbc_dsn.cp";
import { PolicyViolation, UriPolicy, PolicyResult, isLinkLocalOrSpecialIpv4, isPrivateOrLinkLocalIpv6, validateUriPolicy, checkUriStringPolicy } from "./uri_validator.cp";
