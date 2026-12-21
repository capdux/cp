// GeoIP2 Enterprise database models (`Enterprise`, `EnterpriseCity`,
// `EnterpriseCountry`, `EnterprisePostal`, `EnterpriseSubdivision`,
// `EnterpriseTraits`) and typed `GeoIpReader` lookup helpers.
// Ported from maxminddb-rust (src/geoip2.rs & src/result.rs).

const std = @import("std");
import { MaxMindDbError } from "./error.cp";
import { IpAddr } from "./ip.cp";
import { Value } from "./value.cp";
import { Reader } from "./reader.cp";
import {
    Names,
    Continent,
    CountryRecord,
    RepresentedCountry,
    Location,
    City,
    Country,
    Isp,
    ConnectionType,
    AnonymousIp,
    Asn,
    Domain,
    DensityIncome,
} from "./geoip2.cp";

/// GeoIP2 Enterprise City sub-record with confidence score.
pub struct EnterpriseCity {
    pub confidence: u8? = null,
    pub geoname_id: u32? = null,
    pub names: Names = Names {},

    pub static fn fromValue(val: *const Value): EnterpriseCity {
        let out = EnterpriseCity {};
        if (v := val.getKey("confidence")) {
            if (c := v.asU16()) {
                out.confidence = if (c > 255) 255 else @intCast(c);
            }
        }
        if (v := val.getKey("geoname_id")) out.geoname_id = v.asU32();
        if (v := val.getKey("names")) out.names = Names.fromValue(v);
        return out;
    }
}

/// GeoIP2 Enterprise Country sub-record with confidence score.
pub struct EnterpriseCountry {
    pub confidence: u8? = null,
    pub geoname_id: u32? = null,
    pub is_in_european_union: bool? = null,
    pub iso_code: ([]const u8)? = null,
    pub names: Names = Names {},

    pub static fn fromValue(val: *const Value): EnterpriseCountry {
        let out = EnterpriseCountry {};
        if (v := val.getKey("confidence")) {
            if (c := v.asU16()) {
                out.confidence = if (c > 255) 255 else @intCast(c);
            }
        }
        if (v := val.getKey("geoname_id")) out.geoname_id = v.asU32();
        if (v := val.getKey("is_in_european_union")) out.is_in_european_union = v.asBool();
        if (v := val.getKey("iso_code")) out.iso_code = v.asStr();
        if (v := val.getKey("names")) out.names = Names.fromValue(v);
        return out;
    }
}

/// GeoIP2 Enterprise Postal sub-record with confidence score.
pub struct EnterprisePostal {
    pub code: ([]const u8)? = null,
    pub confidence: u8? = null,

    pub static fn fromValue(val: *const Value): EnterprisePostal {
        let out = EnterprisePostal {};
        if (v := val.getKey("code")) out.code = v.asStr();
        if (v := val.getKey("confidence")) {
            if (c := v.asU16()) {
                out.confidence = if (c > 255) 255 else @intCast(c);
            }
        }
        return out;
    }
}

/// GeoIP2 Enterprise Subdivision sub-record with confidence score.
pub struct EnterpriseSubdivision {
    pub confidence: u8? = null,
    pub geoname_id: u32? = null,
    pub iso_code: ([]const u8)? = null,
    pub names: Names = Names {},

    pub static fn fromValue(val: *const Value): EnterpriseSubdivision {
        let out = EnterpriseSubdivision {};
        if (v := val.getKey("confidence")) {
            if (c := v.asU16()) {
                out.confidence = if (c > 255) 255 else @intCast(c);
            }
        }
        if (v := val.getKey("geoname_id")) out.geoname_id = v.asU32();
        if (v := val.getKey("iso_code")) out.iso_code = v.asStr();
        if (v := val.getKey("names")) out.names = Names.fromValue(v);
        return out;
    }
}

/// GeoIP2 Enterprise Traits sub-record.
pub struct EnterpriseTraits {
    pub autonomous_system_number: u32? = null,
    pub autonomous_system_organization: ([]const u8)? = null,
    pub connection_type: ([]const u8)? = null,
    pub domain: ([]const u8)? = null,
    pub is_anonymous: bool? = null,
    pub is_anonymous_proxy: bool? = null,
    pub is_anonymous_vpn: bool? = null,
    pub is_anycast: bool? = null,
    pub is_hosting_provider: bool? = null,
    pub is_legitimate_proxy: bool? = null,
    pub is_public_proxy: bool? = null,
    pub is_residential_proxy: bool? = null,
    pub is_satellite_provider: bool? = null,
    pub is_tor_exit_node: bool? = null,
    pub isp: ([]const u8)? = null,
    pub mobile_country_code: ([]const u8)? = null,
    pub mobile_network_code: ([]const u8)? = null,
    pub organization: ([]const u8)? = null,
    pub static_ip_score: f64? = null,
    pub user_type: ([]const u8)? = null,

    pub static fn fromValue(val: *const Value): EnterpriseTraits {
        let out = EnterpriseTraits {};
        if (v := val.getKey("autonomous_system_number")) out.autonomous_system_number = v.asU32();
        if (v := val.getKey("autonomous_system_organization")) out.autonomous_system_organization = v.asStr();
        if (v := val.getKey("connection_type")) out.connection_type = v.asStr();
        if (v := val.getKey("domain")) out.domain = v.asStr();
        if (v := val.getKey("is_anonymous")) out.is_anonymous = v.asBool();
        if (v := val.getKey("is_anonymous_proxy")) out.is_anonymous_proxy = v.asBool();
        if (v := val.getKey("is_anonymous_vpn")) out.is_anonymous_vpn = v.asBool();
        if (v := val.getKey("is_anycast")) out.is_anycast = v.asBool();
        if (v := val.getKey("is_hosting_provider")) out.is_hosting_provider = v.asBool();
        if (v := val.getKey("is_legitimate_proxy")) out.is_legitimate_proxy = v.asBool();
        if (v := val.getKey("is_public_proxy")) out.is_public_proxy = v.asBool();
        if (v := val.getKey("is_residential_proxy")) out.is_residential_proxy = v.asBool();
        if (v := val.getKey("is_satellite_provider")) out.is_satellite_provider = v.asBool();
        if (v := val.getKey("is_tor_exit_node")) out.is_tor_exit_node = v.asBool();
        if (v := val.getKey("isp")) out.isp = v.asStr();
        if (v := val.getKey("mobile_country_code")) out.mobile_country_code = v.asStr();
        if (v := val.getKey("mobile_network_code")) out.mobile_network_code = v.asStr();
        if (v := val.getKey("organization")) out.organization = v.asStr();
        if (v := val.getKey("static_ip_score")) out.static_ip_score = v.asF64();
        if (v := val.getKey("user_type")) out.user_type = v.asStr();
        return out;
    }
}

/// Top-level GeoIP2 Enterprise database response.
pub struct Enterprise {
    pub city: EnterpriseCity? = null,
    pub continent: Continent? = null,
    pub country: EnterpriseCountry? = null,
    pub location: Location? = null,
    pub postal: EnterprisePostal? = null,
    pub registered_country: CountryRecord? = null,
    pub represented_country: RepresentedCountry? = null,
    pub subdivisions: []const EnterpriseSubdivision = [],
    pub traits: EnterpriseTraits? = null,

    pub static fn fromValue(alloc: std.mem.Allocator, val: *const Value): MaxMindDbError!Enterprise {
        let out = Enterprise {};
        if (v := val.getKey("city")) out.city = EnterpriseCity.fromValue(v);
        if (v := val.getKey("continent")) out.continent = Continent.fromValue(v);
        if (v := val.getKey("country")) out.country = EnterpriseCountry.fromValue(v);
        if (v := val.getKey("location")) out.location = Location.fromValue(v);
        if (v := val.getKey("postal")) out.postal = EnterprisePostal.fromValue(v);
        if (v := val.getKey("registered_country")) out.registered_country = CountryRecord.fromValue(v);
        if (v := val.getKey("represented_country")) out.represented_country = RepresentedCountry.fromValue(v);
        if (v := val.getKey("traits")) out.traits = EnterpriseTraits.fromValue(v);
        if (v := val.getKey("subdivisions")) {
            if (arr := v.asArray()) {
                let subs = try unsafe { alloc.alloc(EnterpriseSubdivision, arr.len) };
                for (i of 0..arr.len) {
                    subs[i] = EnterpriseSubdivision.fromValue(&arr[i]);
                }
                out.subdivisions = subs;
            }
        }
        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.subdivisions.len > 0) {
            unsafe { alloc.free(_.subdivisions); }
            _.subdivisions = [];
        }
    }
}

/// Owned result pairing a decoded GeoIP2 `City` with its backing `Value` so
/// borrowed string slices remain valid until `deinit(alloc)`.
pub struct OwnedCity {
    pub value: Value,
    pub record: City,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.record.deinit(alloc);
        _.value.deinit(alloc);
    }
}

/// Owned result pairing a decoded GeoIP2 `Enterprise` with its backing `Value`.
pub struct OwnedEnterprise {
    pub value: Value,
    pub record: Enterprise,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.record.deinit(alloc);
        _.value.deinit(alloc);
    }
}

/// Owned result pairing a decoded GeoIP2 `Country` with its backing `Value`.
pub struct OwnedCountry {
    pub value: Value,
    pub record: Country,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }
}

/// Owned result pairing a decoded GeoIP2 `Isp` with its backing `Value`.
pub struct OwnedIsp {
    pub value: Value,
    pub record: Isp,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }
}

/// Owned result pairing a decoded GeoLite2 `Asn` with its backing `Value`.
pub struct OwnedAsn {
    pub value: Value,
    pub record: Asn,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }
}

/// Owned result pairing a decoded GeoIP2 `AnonymousIp` with its backing `Value`.
pub struct OwnedAnonymousIp {
    pub value: Value,
    pub record: AnonymousIp,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }
}

/// Owned result pairing a decoded GeoIP2 `ConnectionType` with its backing `Value`.
pub struct OwnedConnectionType {
    pub value: Value,
    pub record: ConnectionType,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }
}

/// Owned result pairing a decoded GeoIP2 `Domain` with its backing `Value`.
pub struct OwnedDomain {
    pub value: Value,
    pub record: Domain,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }
}

/// Owned result pairing a decoded GeoIP2 `DensityIncome` with its backing `Value`.
pub struct OwnedDensityIncome {
    pub value: Value,
    pub record: DensityIncome,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.value.deinit(alloc);
    }
}

/// High-level typed GeoIP2 lookup facade over a `Reader`.
pub struct GeoIpLookup {
    reader: *Reader,

    pub static fn init(reader: *Reader): GeoIpLookup {
        return GeoIpLookup { reader: reader };
    }

    pub fn city(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedCity?) {
        const res = try _.reader.lookup(ip);
        let val = (try res.decode(alloc)) orelse return null;
        errdefer val.deinit(alloc);
        const rec = try City.fromValue(alloc, &val);
        return OwnedCity { value: val, record: rec };
    }

    pub fn enterprise(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedEnterprise?) {
        const res = try _.reader.lookup(ip);
        let val = (try res.decode(alloc)) orelse return null;
        errdefer val.deinit(alloc);
        const rec = try Enterprise.fromValue(alloc, &val);
        return OwnedEnterprise { value: val, record: rec };
    }

    pub fn country(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedCountry?) {
        const res = try _.reader.lookup(ip);
        const val = (try res.decode(alloc)) orelse return null;
        const rec = Country.fromValue(&val);
        return OwnedCountry { value: val, record: rec };
    }

    pub fn isp(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedIsp?) {
        const res = try _.reader.lookup(ip);
        const val = (try res.decode(alloc)) orelse return null;
        const rec = Isp.fromValue(&val);
        return OwnedIsp { value: val, record: rec };
    }

    pub fn asn(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedAsn?) {
        const res = try _.reader.lookup(ip);
        const val = (try res.decode(alloc)) orelse return null;
        const rec = Asn.fromValue(&val);
        return OwnedAsn { value: val, record: rec };
    }

    pub fn anonymousIp(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedAnonymousIp?) {
        const res = try _.reader.lookup(ip);
        const val = (try res.decode(alloc)) orelse return null;
        const rec = AnonymousIp.fromValue(&val);
        return OwnedAnonymousIp { value: val, record: rec };
    }

    pub fn connectionType(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedConnectionType?) {
        const res = try _.reader.lookup(ip);
        const val = (try res.decode(alloc)) orelse return null;
        const rec = ConnectionType.fromValue(&val);
        return OwnedConnectionType { value: val, record: rec };
    }

    pub fn domain(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedDomain?) {
        const res = try _.reader.lookup(ip);
        const val = (try res.decode(alloc)) orelse return null;
        const rec = Domain.fromValue(&val);
        return OwnedDomain { value: val, record: rec };
    }

    pub fn densityIncome(alloc: std.mem.Allocator, ip: IpAddr): MaxMindDbError!(OwnedDensityIncome?) {
        const res = try _.reader.lookup(ip);
        const val = (try res.decode(alloc)) orelse return null;
        const rec = DensityIncome.fromValue(&val);
        return OwnedDensityIncome { value: val, record: rec };
    }
}
