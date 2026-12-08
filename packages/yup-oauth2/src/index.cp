// Source: crates.io/yup-oauth2@12.1.2 (https://github.com/dermesser/yup-oauth2, MIT OR Apache-2.0) | Upstream LOC: 3822 -> CP LOC: 3955 (103.5%)
// OAuth 2.0 client library for Google and standard OAuth2 services in pure CP.

export {
    OAuthErr, AuthErrorCode, AuthError, SendErrorKind, SendError,
    TokenStorageErrorKind, TokenStorageError, CredentialSourceErrorKind,
    CredentialSourceError, ErrorKind, OAuthError,
} from "./error.cp";

export {
    EXPIRY_SAFETY_MARGIN_SECS, DEFAULT_ID_TOKEN_LIFETIME_SECS, TokenType,
    RequestError, AccessToken, TokenParseOutcome, TokenInfo,
    ApplicationSecret, ConsoleApplicationSecret,
} from "./types.cp";

export {
    FormPair, OwnedFormPair, joinStrings, normalizeScopes, isFormUrlSafe,
    appendFormEncoded, formUrlEncodePairs, formUrlDecodeComponent,
    formUrlDecodePairs, percentEncodeQuerySet, jsonGetString, jsonGetI64,
    jsonGetBool, appendJsonEscapedString, appendInt64, parseApplicationSecret,
    readApplicationSecret, readFileBytes, writeFileBytes, DecodedPemKey,
    nowUnixSec, parseRfc3339UnixSec, parsePemPrivateKey,
} from "./helper.cp";

export {
    HttpMethod, HttpHeader, HttpRequest, HttpResponse, MockRoute,
    MockHttpClient, HttpClient, DefaultHyperClientBuilder, CustomHyperClientBuilder,
} from "./client.cp";

export {
    seahash64, ScopeHash, TokenHash, FilterResponse, ScopeFilter, ScopeSet,
    JsonTokenEntry, JsonTokens, MemoryStorage, DiskStorage,
    TokenStorageKind, TokenStorage,
} from "./storage.cp";

export {
    DEFAULT_DEVICE_POLL_INTERVAL_SECS, DeviceAuthResponse, DefaultDeviceFlowDelegate,
    DeviceFlowDelegate, DefaultInstalledFlowDelegate,
    DefaultInstalledFlowDelegateWithRedirectUri, InstalledFlowDelegate, AuthenticatorDelegate,
} from "./authenticator_delegate.cp";

export { RefreshFlow } from "./refresh.cp";
export { AccessTokenFlow } from "./access_token.cp";

export {
    OOB_REDIRECT_URI, INSTALLED_FLOW_SUCCESS_HTML, InstalledFlowReturnMethodKind,
    InstalledFlowReturnMethod, InstalledFlowCallback, authCodeFromUrl,
    buildAuthenticationRequestUrl, formatLocalhostRedirectUri, InstalledFlow,
} from "./installed.cp";

export {
    GOOGLE_DEVICE_CODE_URL, GOOGLE_GRANT_TYPE, RFC8628_DEVICE_GRANT_TYPE,
    SLOW_DOWN_INCREMENT_SECS, DevicePollState, DevicePollOutcome, DeviceFlow,
} from "./device.cp";

export {
    SERVICE_ACCOUNT_GRANT_TYPE, GOOGLE_RS256_HEAD, JWT_VALIDITY_SECS,
    ServiceAccountKey, parseServiceAccountKey, readServiceAccountKey, JwtClaims,
    RsaKeyComponents, inspectRsaDerKey, buildPkcs1v15Sha256Block, JwtSigner,
    FlowOptsKeyKind, ServiceAccountFlowOpts, ServiceAccountFlow,
} from "./service_account.cp";

export {
    IAM_CREDENTIALS_ENDPOINT, DEFAULT_IMPERSONATION_LIFETIME, generateAccessTokenUri,
    generateIdTokenUri, ImpersonationTokenResponse, ImpersonationIdTokenResponse,
    buildImpersonationAccessRequest, buildImpersonationIdRequest,
    executeImpersonationTokenAt, ServiceAccountImpersonationFlow,
} from "./service_account_impersonator.cp";

export {
    AUTHORIZED_USER_TOKEN_URI, AuthorizedUserSecret, parseAuthorizedUserSecret,
    readAuthorizedUserSecret, AuthorizedUserFlow,
} from "./authorized_user.cp";

export {
    DEFAULT_GCE_METADATA_URL, GOOGLE_APPLICATION_CREDENTIALS_ENV,
    ApplicationDefaultCredentialsFlowOpts, AdcDiscoveryKind, AdcDiscoveryResult,
    discoverAdcFromEnvValue, discoverAdcFromEnvironment, ApplicationDefaultCredentialsFlow,
} from "./application_default_credentials.cp";

export {
    STS_GRANT_TYPE, STS_REQUESTED_TOKEN_TYPE, CLOUD_PLATFORM_SCOPE,
    UrlCredentialSourceFormatKind, UrlCredentialSourceFormat, AwsCredentialSource,
    CredentialSourceKind, CredentialSource, ExternalAccountSecret,
    parseExternalAccountSecret, readExternalAccountSecret, ExternalAccountFlow,
} from "./external_account.cp";

export {
    AuthFlowKind, AuthFlow, TokenFlow, Authenticator, StorageTypeKind,
    AuthenticatorBuilder, InstalledFlowAuthenticator, DeviceFlowAuthenticator,
    ServiceAccountAuthenticator, ServiceAccountImpersonationAuthenticator,
    ApplicationDefaultCredentialsAuthenticator, AuthorizedUserAuthenticator,
    ExternalAccountAuthenticator, AccessTokenAuthenticator,
} from "./authenticator.cp";
