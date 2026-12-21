// Typed GeoIP2 & GeoLite2 database models (City, Country, Enterprise, ISP,
// ConnectionType, AnonymousIp, Asn, Domain, DensityIncome) and decoders
// from `Value`, ported from maxminddb-rust (src/geoip2.rs).

const std = @import("std");
import { MaxMindDbError } from "./error.cp";
import { Value, MapEntry } from "./value.cp";

/// Localized names map (`lang -> name`) commonly present on GeoIP2 entities.
pub struct Names {
    pub english: ([]const u8)? = null,
    pub german: ([]const u8)? = null,
    pub spanish: ([]const u8)? = null,
    pub french: ([]const u8)? = null,
    pub japanese: ([]const u8)? = null,
    pub brazilian_portuguese: ([]const u8)? = null,
    pub russian: ([]const u8)? = null,
    pub simplified_chinese: ([]const u8)? = null,

    pub static fn fromValue(val: *const Value): Names {
        let out = Names {};
        if (v := val.getKey("en")) out.english = v.asStr();
        if (v := val.getKey("de")) out.german = v.asStr();
        if (v := val.getKey("es")) out.spanish = v.asStr();
        if (v := val.getKey("fr")) out.french = v.asStr();
        if (v := val.getKey("ja")) out.japanese = v.asStr();
        if (v := val.getKey("pt-BR")) out.brazilian_portuguese = v.asStr();
        if (v := val.getKey("ru")) out.russian = v.asStr();
        if (v := val.getKey("zh-CN")) out.simplified_chinese = v.asStr();
        return out;
    }
}

/// GeoIP2 Continent record.
pub struct Continent {
    pub code: ([]const u8)? = null,
    pub geoname_id: u32? = null,
    pub names: Names = Names {},

    pub static fn fromValue(val: *const Value): Continent {
        let out = Continent {};
        if (v := val.getKey("code")) out.code = v.asStr();
        if (v := val.getKey("geoname_id")) out.geoname_id = v.asU32();
        if (v := val.getKey("names")) out.names = Names.fromValue(v);
        return out;
    }
}

/// GeoIP2 Country / RegisteredCountry record.
pub struct CountryRecord {
    pub geoname_id: u32? = null,
    pub is_in_european_union: bool? = null,
    pub iso_code: ([]const u8)? = null,
    pub confidence: u16? = null,
    pub names: Names = Names {},

    pub static fn fromValue(val: *const Value): CountryRecord {
        let out = CountryRecord {};
        if (v := val.getKey("geoname_id")) out.geoname_id = v.asU32();
        if (v := val.getKey("is_in_european_union")) out.is_in_european_union = v.asBool();
        if (v := val.getKey("iso_code")) out.iso_code = v.asStr();
        if (v := val.getKey("confidence")) out.confidence = v.asU16();
        if (v := val.getKey("names")) out.names = Names.fromValue(v);
        return out;
    }
}

/// GeoIP2 RepresentedCountry record.
pub struct RepresentedCountry {
    pub geoname_id: u32? = null,
    pub is_in_european_union: bool? = null,
    pub iso_code: ([]const u8)? = null,
    pub kind: ([]const u8)? = null,
    pub names: Names = Names {},

    pub static fn fromValue(val: *const Value): RepresentedCountry {
        let out = RepresentedCountry {};
        if (v := val.getKey("geoname_id")) out.geoname_id = v.asU32();
        if (v := val.getKey("is_in_european_union")) out.is_in_european_union = v.asBool();
        if (v := val.getKey("iso_code")) out.iso_code = v.asStr();
        if (v := val.getKey("type")) out.kind = v.asStr();
        if (v := val.getKey("names")) out.names = Names.fromValue(v);
        return out;
    }
}

/// GeoIP2 City sub-record.
pub struct CityRecord {
    pub geoname_id: u32? = null,
    pub confidence: u16? = null,
    pub names: Names = Names {},

    pub static fn fromValue(val: *const Value): CityRecord {
        let out = CityRecord {};
        if (v := val.getKey("geoname_id")) out.geoname_id = v.asU32();
        if (v := val.getKey("confidence")) out.confidence = v.asU16();
        if (v := val.getKey("names")) out.names = Names.fromValue(v);
        return out;
    }
}

/// GeoIP2 Geographic Location record.
pub struct Location {
    pub accuracy_radius: u16? = null,
    pub average_income: u32? = null,
    pub latitude: f64? = null,
    pub longitude: f64? = null,
    pub metro_code: u16? = null,
    pub population_density: u32? = null,
    pub time_zone: ([]const u8)? = null,

    pub static fn fromValue(val: *const Value): Location {
        let out = Location {};
        if (v := val.getKey("accuracy_radius")) out.accuracy_radius = v.asU16();
        if (v := val.getKey("average_income")) out.average_income = v.asU32();
        if (v := val.getKey("latitude")) out.latitude = v.asF64();
        if (v := val.getKey("longitude")) out.longitude = v.asF64();
        if (v := val.getKey("metro_code")) out.metro_code = v.asU16();
        if (v := val.getKey("population_density")) out.population_density = v.asU32();
        if (v := val.getKey("time_zone")) out.time_zone = v.asStr();
        return out;
    }
}

/// GeoIP2 Postal code record.
pub struct Postal {
    pub code: ([]const u8)? = null,
    pub confidence: u16? = null,

    pub static fn fromValue(val: *const Value): Postal {
        let out = Postal {};
        if (v := val.getKey("code")) out.code = v.asStr();
        if (v := val.getKey("confidence")) out.confidence = v.asU16();
        return out;
    }
}

/// GeoIP2 Subdivision record (state / province / region).
pub struct Subdivision {
    pub geoname_id: u32? = null,
    pub iso_code: ([]const u8)? = null,
    pub confidence: u16? = null,
    pub names: Names = Names {},

    pub static fn fromValue(val: *const Value): Subdivision {
        let out = Subdivision {};
        if (v := val.getKey("geoname_id")) out.geoname_id = v.asU32();
        if (v := val.getKey("iso_code")) out.iso_code = v.asStr();
        if (v := val.getKey("confidence")) out.confidence = v.asU16();
        if (v := val.getKey("names")) out.names = Names.fromValue(v);
        return out;
    }
}

/// GeoIP2 Traits record.
pub struct Traits {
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

    pub static fn fromValue(val: *const Value): Traits {
        let out = Traits {};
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

/// Top-level GeoIP2 Country response.
pub struct Country {
    pub continent: Continent? = null,
    pub country: CountryRecord? = null,
    pub registered_country: CountryRecord? = null,
    pub represented_country: RepresentedCountry? = null,
    pub traits: Traits? = null,

    pub static fn fromValue(val: *const Value): Country {
        let out = Country {};
        if (v := val.getKey("continent")) out.continent = Continent.fromValue(v);
        if (v := val.getKey("country")) out.country = CountryRecord.fromValue(v);
        if (v := val.getKey("registered_country")) out.registered_country = CountryRecord.fromValue(v);
        if (v := val.getKey("represented_country")) out.represented_country = RepresentedCountry.fromValue(v);
        if (v := val.getKey("traits")) out.traits = Traits.fromValue(v);
        return out;
    }
}

/// Top-level GeoIP2 City response.
pub struct City {
    pub city: CityRecord? = null,
    pub continent: Continent? = null,
    pub country: CountryRecord? = null,
    pub location: Location? = null,
    pub postal: Postal? = null,
    pub registered_country: CountryRecord? = null,
    pub represented_country: RepresentedCountry? = null,
    pub subdivisions: []const Subdivision = [],
    pub traits: Traits? = null,

    pub static fn fromValue(alloc: std.mem.Allocator, val: *const Value): MaxMindDbError!City {
        let out = City {};
        if (v := val.getKey("city")) out.city = CityRecord.fromValue(v);
        if (v := val.getKey("continent")) out.continent = Continent.fromValue(v);
        if (v := val.getKey("country")) out.country = CountryRecord.fromValue(v);
        if (v := val.getKey("location")) out.location = Location.fromValue(v);
        if (v := val.getKey("postal")) out.postal = Postal.fromValue(v);
        if (v := val.getKey("registered_country")) out.registered_country = CountryRecord.fromValue(v);
        if (v := val.getKey("represented_country")) out.represented_country = RepresentedCountry.fromValue(v);
        if (v := val.getKey("traits")) out.traits = Traits.fromValue(v);
        if (v := val.getKey("subdivisions")) {
            if (arr := v.asArray()) {
                let subs = try unsafe { alloc.alloc(Subdivision, arr.len) };
                for (i of 0..arr.len) {
                    subs[i] = Subdivision.fromValue(&arr[i]);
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

/// Top-level GeoIP2 ISP response.
pub struct Isp {
    pub autonomous_system_number: u32? = null,
    pub autonomous_system_organization: ([]const u8)? = null,
    pub isp: ([]const u8)? = null,
    pub mobile_country_code: ([]const u8)? = null,
    pub mobile_network_code: ([]const u8)? = null,
    pub organization: ([]const u8)? = null,

    pub static fn fromValue(val: *const Value): Isp {
        let out = Isp {};
        if (v := val.getKey("autonomous_system_number")) out.autonomous_system_number = v.asU32();
        if (v := val.getKey("autonomous_system_organization")) out.autonomous_system_organization = v.asStr();
        if (v := val.getKey("isp")) out.isp = v.asStr();
        if (v := val.getKey("mobile_country_code")) out.mobile_country_code = v.asStr();
        if (v := val.getKey("mobile_network_code")) out.mobile_network_code = v.asStr();
        if (v := val.getKey("organization")) out.organization = v.asStr();
        return out;
    }
}

/// Top-level GeoIP2 Connection-Type response.
pub struct ConnectionType {
    pub connection_type: ([]const u8)? = null,

    pub static fn fromValue(val: *const Value): ConnectionType {
        let out = ConnectionType {};
        if (v := val.getKey("connection_type")) out.connection_type = v.asStr();
        return out;
    }
}

/// Top-level GeoIP2 Anonymous-IP response.
pub struct AnonymousIp {
    pub is_anonymous: bool? = null,
    pub is_anonymous_vpn: bool? = null,
    pub is_hosting_provider: bool? = null,
    pub is_public_proxy: bool? = null,
    pub is_residential_proxy: bool? = null,
    pub is_tor_exit_node: bool? = null,

    pub static fn fromValue(val: *const Value): AnonymousIp {
        let out = AnonymousIp {};
        if (v := val.getKey("is_anonymous")) out.is_anonymous = v.asBool();
        if (v := val.getKey("is_anonymous_vpn")) out.is_anonymous_vpn = v.asBool();
        if (v := val.getKey("is_hosting_provider")) out.is_hosting_provider = v.asBool();
        if (v := val.getKey("is_public_proxy")) out.is_public_proxy = v.asBool();
        if (v := val.getKey("is_residential_proxy")) out.is_residential_proxy = v.asBool();
        if (v := val.getKey("is_tor_exit_node")) out.is_tor_exit_node = v.asBool();
        return out;
    }
}

/// Top-level GeoLite2 ASN response.
pub struct Asn {
    pub autonomous_system_number: u32? = null,
    pub autonomous_system_organization: ([]const u8)? = null,

    pub static fn fromValue(val: *const Value): Asn {
        let out = Asn {};
        if (v := val.getKey("autonomous_system_number")) out.autonomous_system_number = v.asU32();
        if (v := val.getKey("autonomous_system_organization")) out.autonomous_system_organization = v.asStr();
        return out;
    }
}

/// Top-level GeoIP2 Domain response.
pub struct Domain {
    pub domain: ([]const u8)? = null,

    pub static fn fromValue(val: *const Value): Domain {
        let out = Domain {};
        if (v := val.getKey("domain")) out.domain = v.asStr();
        return out;
    }
}

/// Top-level GeoIP2 DensityIncome response.
pub struct DensityIncome {
    pub average_income: u32? = null,
    pub population_density: u32? = null,

    pub static fn fromValue(val: *const Value): DensityIncome {
        let out = DensityIncome {};
        if (v := val.getKey("average_income")) out.average_income = v.asU32();
        if (v := val.getKey("population_density")) out.population_density = v.asU32();
        return out;
    }
}
