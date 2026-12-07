// Type definitions for CP

import { MaxMindDbError, ErrorKind, ErrorDetail, errorDescription } from "./error.cp";
import { Ipv4Addr, Ipv6Addr, IpAddr, Ipv4Net, Ipv6Net, IpNet } from "./ip.cp";
import { DataType, MapEntry, PathSegment, Value } from "./value.cp";
import { MAX_DECODE_DEPTH, MAX_POINTER_DEPTH, VerificationState, FieldHeader, DecodedValue, Decoder } from "./decoder.cp";
import { METADATA_START_MARKER, MAX_METADATA_SEARCH_BYTES, DATA_SECTION_SEPARATOR_SIZE, DescriptionEntry, Metadata, findMetadataStart, decodeMetadata } from "./metadata.cp";
import { NodeRecord, LookupResult, Reader } from "./reader.cp";
import { WithinOptions, WithinItem, WithinIter } from "./within.cp";
import { Names, Continent, CountryRecord, RepresentedCountry, CityRecord, Location, Postal, Subdivision, Traits, Country, City, Isp, ConnectionType, AnonymousIp, Asn, Domain, DensityIncome } from "./geoip2.cp";
import { MmdbBuilder } from "./builder.cp";
import { EnterpriseCity, EnterpriseCountry, EnterprisePostal, EnterpriseSubdivision, EnterpriseTraits, Enterprise, OwnedCity, OwnedEnterprise, OwnedCountry, OwnedIsp, OwnedAsn, OwnedAnonymousIp, OwnedConnectionType, OwnedDomain, OwnedDensityIncome, GeoIpLookup } from "./enterprise.cp";
import { JsonFormatOptions, formatValueJson, writeValueJson, formatMetadataJson, TreeStats, collectTreeStats } from "./inspect.cp";
