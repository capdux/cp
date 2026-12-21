// Source: crates.io/jsonwebtoken (https://github.com/Keats/jsonwebtoken)
// JWT claim validation configuration, UTC timestamp helper, and RFC 7519 claim verification.

import { JsonParser, JsonValue, JsonTag } from "cap:json";
import { JwtError, ErrorKind, JwtResult, JwtUnitResult, new_error, strEql } from "./errors.cp";
import { Algorithm, AlgorithmFamily } from "./algorithms.cp";

/// Contains the various validations that are applied after decoding a JWT.
///
/// All time validations happen on UTC timestamps as seconds.
/// Mirrors `jsonwebtoken::Validation`.
@[Clone, Debug]
pub struct Validation {
    /// Which claims are required to be present before starting validation.
    /// The only values considered are `"exp"`, `"nbf"`, `"aud"`, `"iss"`, `"sub"`.
    /// Defaults to `["exp"]`.
    pub required_spec_claims: []const string,
    /// Add some leeway (in seconds) to the `exp` and `nbf` validation to
    /// account for clock skew. Defaults to `60`.
    pub leeway: u64,
    /// Reject a token some time (in seconds) before `exp` to prevent
    /// expiration in transit over the network. Defaults to `0`.
    pub reject_tokens_expiring_in_less_than: u64,
    /// Whether to validate the `exp` field. Defaults to `true`.
    pub validate_exp: bool,
    /// Whether to validate the `nbf` field. Defaults to `false`.
    pub validate_nbf: bool,
    /// Whether to validate the `aud` field. Defaults to `true`.
    pub validate_aud: bool,
    /// If present, checks that the token's `aud` claim intersects this set.
    /// Defaults to `null`.
    pub aud: ([]const string)?,
    /// If present, checks that the token's `iss` claim intersects this set.
    /// Defaults to `null`.
    pub iss: ([]const string)?,
    /// If present, checks that the token's `sub` claim equals this value.
    /// Defaults to `null`.
    pub sub: string?,
    /// Checks that the header's `alg` is contained in this slice. Errors if empty.
    /// Defaults to `[Algorithm.HS256]`.
    pub algorithms: []const Algorithm,

    /// Create a default validation setup allowing the given `alg`.
    pub static fn new(alg: Algorithm): Validation {
        return Validation {
            required_spec_claims: DEFAULT_REQUIRED_CLAIMS[0..],
            leeway: 60,
            reject_tokens_expiring_in_less_than: 0,
            validate_exp: true,
            validate_nbf: false,
            validate_aud: true,
            aud: null,
            iss: null,
            sub: null,
            algorithms: singleAlgSlice(alg),
        };
    }

    /// Create a default validation setup allowing any algorithm in `family`.
    pub static fn new_for_family(family: AlgorithmFamily): Validation {
        return Validation {
            required_spec_claims: DEFAULT_REQUIRED_CLAIMS[0..],
            leeway: 60,
            reject_tokens_expiring_in_less_than: 0,
            validate_exp: true,
            validate_nbf: false,
            validate_aud: true,
            aud: null,
            iss: null,
            sub: null,
            algorithms: family.algorithms(),
        };
    }

    /// Create a default validation setup (`Algorithm.HS256`).
    pub static fn default(): Validation {
        return Validation.new(Algorithm.HS256);
    }

    /// Sets the acceptable audience members (`aud`).
    pub fn set_audience(*_, items: []const string) {
        _.aud = items;
    }

    /// Sets the acceptable issuer members (`iss`).
    pub fn set_issuer(*_, items: []const string) {
        _.iss = items;
    }

    /// Sets the required spec claims (`"exp"`, `"nbf"`, `"aud"`, `"iss"`, `"sub"`).
    pub fn set_required_spec_claims(*_, items: []const string) {
        _.required_spec_claims = items;
    }

    /// Sets the expected subject (`sub`).
    pub fn set_subject(*_, expected_sub: string) {
        _.sub = expected_sub;
    }

    /// Clears `required_spec_claims` to an empty slice.
    pub fn clear_required_spec_claims(*_) {
        _.required_spec_claims = EMPTY_STRING_SLICE[0..];
    }

    /// Returns true if `alg` is allowed by `_.algorithms`.
    pub fn allows_algorithm(alg: Algorithm): bool {
        let i: usize = 0;
        while (i < _.algorithms.len) {
            if (_.algorithms[i] == alg) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

const DEFAULT_REQUIRED_CLAIMS: [1]string = ["exp"];
const EMPTY_STRING_SLICE: [0]string = [];

const ALG_SINGLE_HS256: [1]Algorithm = [.HS256];
const ALG_SINGLE_HS384: [1]Algorithm = [.HS384];
const ALG_SINGLE_HS512: [1]Algorithm = [.HS512];
const ALG_SINGLE_ES256: [1]Algorithm = [.ES256];
const ALG_SINGLE_ES384: [1]Algorithm = [.ES384];
const ALG_SINGLE_RS256: [1]Algorithm = [.RS256];
const ALG_SINGLE_RS384: [1]Algorithm = [.RS384];
const ALG_SINGLE_RS512: [1]Algorithm = [.RS512];
const ALG_SINGLE_PS256: [1]Algorithm = [.PS256];
const ALG_SINGLE_PS384: [1]Algorithm = [.PS384];
const ALG_SINGLE_PS512: [1]Algorithm = [.PS512];
const ALG_SINGLE_EDDSA: [1]Algorithm = [.EdDSA];

fn singleAlgSlice(alg: Algorithm): []const Algorithm {
    return match (alg) {
        .HS256 => ALG_SINGLE_HS256[0..],
        .HS384 => ALG_SINGLE_HS384[0..],
        .HS512 => ALG_SINGLE_HS512[0..],
        .ES256 => ALG_SINGLE_ES256[0..],
        .ES384 => ALG_SINGLE_ES384[0..],
        .RS256 => ALG_SINGLE_RS256[0..],
        .RS384 => ALG_SINGLE_RS384[0..],
        .RS512 => ALG_SINGLE_RS512[0..],
        .PS256 => ALG_SINGLE_PS256[0..],
        .PS384 => ALG_SINGLE_PS384[0..],
        .PS512 => ALG_SINGLE_PS512[0..],
        .EdDSA => ALG_SINGLE_EDDSA[0..],
    };
}

/// Gets the current UTC Unix timestamp in seconds, in the format expected by JWTs.
///
/// Mirrors `jsonwebtoken::get_current_timestamp`.
pub fn get_current_timestamp(): u64 {
    const ts = std.time.timestamp();
    if (ts < 0) {
        return 0;
    }
    return ts as u64;
}

/// Discriminant state for `TryParse<T>`.
@[Copy, Clone, Debug, PartialEq, Eq, Hash]
pub enum TryParseState {
    /// Claim was present and parsed cleanly.
    Parsed,
    /// Claim was present but had an invalid JSON type or range.
    FailedToParse,
    /// Claim was absent (or `null`).
    NotPresent,
}

/// Three-state parse outcome distinguishing absent, valid, and malformed claims
/// so that malformed claims are never silently skipped during validation.
///
/// Mirrors `jsonwebtoken::validation::TryParse<T>`.
@[Clone, Debug]
pub struct TryParse<T> {
    /// Parse state discriminant.
    pub state: TryParseState,
    /// Parsed value when `state == .Parsed`.
    pub value: T?,

    /// Constructs a `Parsed` outcome.
    pub static fn parsed(v: T): TryParse<T> {
        return TryParse<T> { state: .Parsed, value: v };
    }

    /// Constructs a `FailedToParse` outcome.
    pub static fn failed(): TryParse<T> {
        return TryParse<T> { state: .FailedToParse, value: null };
    }

    /// Constructs a `NotPresent` outcome.
    pub static fn not_present(): TryParse<T> {
        return TryParse<T> { state: .NotPresent, value: null };
    }

    /// Returns true if the claim parsed successfully.
    pub fn is_parsed(): bool {
        return _.state == .Parsed;
    }

    /// Returns true if the claim failed to parse.
    pub fn is_failed(): bool {
        return _.state == .FailedToParse;
    }

    /// Returns true if the claim was absent.
    pub fn is_not_present(): bool {
        return _.state == .NotPresent;
    }
}

/// Audience claim representation (either a single string or an array of strings per RFC 7519 §4.1.3).
@[Clone, Debug]
pub enum Audience {
    /// Single audience string.
    Single(string),
    /// Array of audience strings.
    Multiple([]const string),
}

/// Issuer claim representation (single string or array of strings).
@[Clone, Debug]
pub enum Issuer {
    /// Single issuer string.
    Single(string),
    /// Array of issuer strings.
    Multiple([]const string),
}

/// Standard RFC 7519 registered claims extracted for validation.
///
/// Mirrors `jsonwebtoken::validation::ClaimsForValidation`.
@[Clone, Debug]
pub struct ClaimsForValidation {
    /// Expiration Time (`exp`) as UTC Unix seconds.
    pub exp: TryParse<u64>,
    /// Not Before (`nbf`) as UTC Unix seconds.
    pub nbf: TryParse<u64>,
    /// Subject (`sub`).
    pub sub: TryParse<string>,
    /// Issuer (`iss`).
    pub iss: TryParse<Issuer>,
    /// Audience (`aud`).
    pub aud: TryParse<Audience>,

    /// Constructs an empty `ClaimsForValidation` with all claims `NotPresent`.
    pub static fn empty(): ClaimsForValidation {
        return ClaimsForValidation {
            exp: TryParse<u64>.not_present(),
            nbf: TryParse<u64>.not_present(),
            sub: TryParse<string>.not_present(),
            iss: TryParse<Issuer>.not_present(),
            aud: TryParse<Audience>.not_present(),
        };
    }
}

/// Coerces a JSON numeric value (unsigned integer or finite non-negative float) into `TryParse<u64>`.
///
/// Mirrors `jsonwebtoken::validation::numeric_type`.
pub fn parse_numeric_claim(val: JsonValue): TryParse<u64> {
    if (val.tag == .null) {
        return TryParse<u64>.not_present();
    }
    if (val.tag == .int) {
        if (val.int_val < 0) {
            return TryParse<u64>.failed();
        }
        return TryParse<u64>.parsed(val.int_val as u64);
    }
    if (val.tag == .float) {
        const f = val.float_val;
        if (std.math.isNan(f) || std.math.isInf(f) || f < 0.0 || f >= 18446744073709551616.0) {
            return TryParse<u64>.failed();
        }
        return TryParse<u64>.parsed(@round(f) as u64);
    }
    return TryParse<u64>.failed();
}

fn parse_string_array(alloc: std.mem.Allocator, arr: []const JsonValue): ([]const string)? {
    let out = unsafe { alloc.alloc(string, arr.len) } catch return null;
    let i: usize = 0;
    while (i < arr.len) {
        if (arr[i].tag != .string) {
            unsafe { alloc.free(out); }
            return null;
        }
        out[i] = arr[i].string_val;
        i += 1;
    }
    return out;
}

/// Extracts `ClaimsForValidation` from a parsed `JsonValue` payload object.
pub fn extract_claims_for_validation(alloc: std.mem.Allocator, val: JsonValue): JwtResult<ClaimsForValidation> {
    if (val.tag != .object) {
        return JwtResult<ClaimsForValidation>.fail(JwtError.from_json("JWT claims payload must be a JSON object"));
    }
    let claims = ClaimsForValidation.empty();
    let i: usize = 0;
    while (i < val.object_val.len) {
        const field = val.object_val[i];
        if (strEql(field.key, "exp")) {
            claims.exp = parse_numeric_claim(field.value);
        } else if (strEql(field.key, "nbf")) {
            claims.nbf = parse_numeric_claim(field.value);
        } else if (strEql(field.key, "sub")) {
            if (field.value.tag == .null) {
                claims.sub = TryParse<string>.not_present();
            } else if (field.value.tag == .string) {
                claims.sub = TryParse<string>.parsed(field.value.string_val);
            } else {
                claims.sub = TryParse<string>.failed();
            }
        } else if (strEql(field.key, "iss")) {
            if (field.value.tag == .null) {
                claims.iss = TryParse<Issuer>.not_present();
            } else if (field.value.tag == .string) {
                claims.iss = TryParse<Issuer>.parsed(.Single(field.value.string_val));
            } else if (field.value.tag == .array) {
                if (items := parse_string_array(alloc, field.value.array_val)) {
                    claims.iss = TryParse<Issuer>.parsed(.Multiple(items));
                } else {
                    claims.iss = TryParse<Issuer>.failed();
                }
            } else {
                claims.iss = TryParse<Issuer>.failed();
            }
        } else if (strEql(field.key, "aud")) {
            if (field.value.tag == .null) {
                claims.aud = TryParse<Audience>.not_present();
            } else if (field.value.tag == .string) {
                claims.aud = TryParse<Audience>.parsed(.Single(field.value.string_val));
            } else if (field.value.tag == .array) {
                if (items := parse_string_array(alloc, field.value.array_val)) {
                    claims.aud = TryParse<Audience>.parsed(.Multiple(items));
                } else {
                    claims.aud = TryParse<Audience>.failed();
                }
            } else {
                claims.aud = TryParse<Audience>.failed();
            }
        }
        i += 1;
    }
    return JwtResult<ClaimsForValidation>.ok(claims);
}

/// Parses `ClaimsForValidation` directly from a UTF-8 JSON payload byte slice.
pub fn parse_claims_for_validation(alloc: std.mem.Allocator, json_bytes: []const u8): JwtResult<ClaimsForValidation> {
    const val = JsonParser.parse(alloc, json_bytes) catch {
        return JwtResult<ClaimsForValidation>.fail(JwtError.from_json("invalid claims JSON"));
    };
    return extract_claims_for_validation(alloc, val);
}

fn containsStr(set: []const string, target: string): bool {
    let i: usize = 0;
    while (i < set.len) {
        if (strEql(set[i], target)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn intersectsStr(reference: []const string, given: []const string): bool {
    let i: usize = 0;
    while (i < given.len) {
        if (containsStr(reference, given[i])) {
            return true;
        }
        i += 1;
    }
    return false;
}

/// Validates extracted JWT claims against `options` using the current wall-clock timestamp.
///
/// Mirrors `jsonwebtoken::validation::validate`.
pub fn validate(claims: ClaimsForValidation, options: Validation): JwtUnitResult {
    return validate_with_timestamp(claims, options, get_current_timestamp());
}

/// Validates extracted JWT claims against `options` at an explicit UTC timestamp `now`.
pub fn validate_with_timestamp(claims: ClaimsForValidation, options: Validation, now: u64): JwtUnitResult {
    // 1. Check required spec claims first (matching jsonwebtoken issue #51 order).
    let i: usize = 0;
    while (i < options.required_spec_claims.len) {
        const req = options.required_spec_claims[i];
        let present = true;
        if (strEql(req, "exp")) {
            present = claims.exp.is_parsed();
        } else if (strEql(req, "sub")) {
            present = claims.sub.is_parsed();
        } else if (strEql(req, "iss")) {
            present = claims.iss.is_parsed();
        } else if (strEql(req, "aud")) {
            present = claims.aud.is_parsed();
        } else if (strEql(req, "nbf")) {
            present = claims.nbf.is_parsed();
        } else {
            i += 1;
            continue;
        }
        if (!present) {
            return JwtUnitResult.fail_kind(.MissingRequiredClaim(req));
        }
        i += 1;
    }

    // 2. Validate exp / nbf timestamps with overflow-safe subtraction.
    if (options.validate_exp || options.validate_nbf) {
        if (options.validate_exp && claims.exp.is_failed()) {
            return JwtUnitResult.fail_kind(.InvalidClaimFormat("exp"));
        }
        if (options.validate_nbf && claims.nbf.is_failed()) {
            return JwtUnitResult.fail_kind(.InvalidClaimFormat("nbf"));
        }

        if (claims.exp.is_parsed()) {
            const exp = claims.exp.value.?;
            if (exp < options.reject_tokens_expiring_in_less_than) {
                return JwtUnitResult.fail_kind(.InvalidToken);
            }
            const effective_exp = exp - options.reject_tokens_expiring_in_less_than;
            const effective_now = if (now > options.leeway) { now - options.leeway } else { 0 };
            if (options.validate_exp && effective_exp < effective_now) {
                return JwtUnitResult.fail_kind(.ExpiredSignature);
            }
        }

        if (claims.nbf.is_parsed()) {
            const nbf = claims.nbf.value.?;
            if (options.validate_nbf && nbf > now + options.leeway) {
                return JwtUnitResult.fail_kind(.ImmatureSignature);
            }
        }
    }

    // 3. Validate subject (`sub`).
    if (expected_sub := options.sub) {
        if (claims.sub.is_failed()) {
            return JwtUnitResult.fail_kind(.InvalidClaimFormat("sub"));
        }
        if (claims.sub.is_parsed()) {
            const sub_val = claims.sub.value.?;
            if (!strEql(sub_val, expected_sub)) {
                return JwtUnitResult.fail_kind(.InvalidSubject);
            }
        }
    }

    // 4. Validate issuer (`iss`).
    if (expected_iss := options.iss) {
        if (claims.iss.is_failed()) {
            return JwtUnitResult.fail_kind(.InvalidClaimFormat("iss"));
        }
        if (claims.iss.is_parsed()) {
            const iss_val = claims.iss.value.?;
            match (iss_val) {
                .Single(s) => {
                    if (!containsStr(expected_iss, s)) {
                        return JwtUnitResult.fail_kind(.InvalidIssuer);
                    }
                },
                .Multiple(arr) => {
                    if (!intersectsStr(expected_iss, arr)) {
                        return JwtUnitResult.fail_kind(.InvalidIssuer);
                    }
                },
            }
        }
    }

    // 5. Validate audience (`aud`).
    if (!options.validate_aud) {
        return JwtUnitResult.ok();
    }
    if (claims.aud.is_failed()) {
        return JwtUnitResult.fail_kind(.InvalidClaimFormat("aud"));
    }
    if (claims.aud.is_parsed()) {
        const aud_val = claims.aud.value.?;
        if (expected_aud := options.aud) {
            match (aud_val) {
                .Single(s) => {
                    if (!containsStr(expected_aud, s)) {
                        return JwtUnitResult.fail_kind(.InvalidAudience);
                    }
                },
                .Multiple(arr) => {
                    if (!intersectsStr(expected_aud, arr)) {
                        return JwtUnitResult.fail_kind(.InvalidAudience);
                    }
                },
            }
        } else {
            // RFC 7519 §4.1.3: if `aud` is present in token but no expected audience is configured, reject.
            return JwtUnitResult.fail_kind(.InvalidAudience);
        }
    }

    return JwtUnitResult.ok();
}
