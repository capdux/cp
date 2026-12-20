// Source: cp-lang/cp packages/acme | Created: 2026-12-20
// Pure-CP zero-FFI RFC 8555 ACME v2 automated HTTPS/TLS certificate issuance and renewal library.
// Shared across CapTun, CapGate, Capdux, and CapGit.

export {
    JwsError,
    base64UrlEncodeAlloc,
    buildP256JwkJson,
    computeJwkThumbprint,
    computeKeyAuthorization,
    computeDns01TxtValue,
    signFlattenedJwsWithJwk,
    signFlattenedJwsWithKid,
    verifyEs256JwsSignature,
} from "./jws.cp";

export {
    CsrError,
    isValidAcmeDomain,
    buildP256CsrDer,
    encodePem,
    buildP256PrivateKeyPem,
} from "./csr.cp";

export {
    LETS_ENCRYPT_PROD_DIRECTORY,
    LETS_ENCRYPT_STAGING_DIRECTORY,
    ZEROSSL_PROD_DIRECTORY,
    AcmeError,
    AcmeOrderStatus,
    parseOrderStatus,
    orderStatusName,
    AcmeAuthzStatus,
    parseAuthzStatus,
    authzStatusName,
    AcmeChallengeType,
    challengeTypeName,
    parseChallengeType,
    AcmeDirectory,
    parseDirectoryJson,
    AcmeChallengeSpec,
    AcmeOrderResponse,
    parseOrderResponseJson,
    CertBundle,
    RenewalPolicy,
    extractJsonStringAlloc,
    extractJsonStringArrayAlloc,
    extractAuthzStatusFromJson,
    extractChallengeFromAuthzJson,
    isBadNonceErrorJson,
} from "./types.cp";

export {
    HTTP01_WELL_KNOWN_PREFIX,
    DNS01_RECORD_PREFIX,
    MAX_CHALLENGE_TOKEN_LEN,
    isSafeChallengeToken,
    extractHttp01TokenFromPath,
    formatDns01RecordName,
    Http01ChallengeStore,
} from "./challenge.cp";

export {
    AcmeHttpResponse,
    AcmeHeadFn,
    AcmeGetFn,
    AcmePostFn,
    AcmeTransport,
    AcmeClient,
    RenewalDecision,
    evaluateRenewal,
} from "./renewal.cp";
