// Complete 304-variant IANA RegisteredScheme enum (1:1 parity with uriparse/src/scheme.rs).
const std = @import("std");
import { SchemeStatus, defaultPortForScheme } from "./scheme_table.cp";

/// Strongly-typed enum of all 304 IANA-registered URI schemes in uriparse@0.6.4.
pub enum RegisteredScheme {
    AAA,
    AAAS,
    About,
    ACAP,
    ACCT,
    ACR,
    AdiumXtra,
    AFP,
    AFS,
    AIM,
    AMSS,
    Android,
    AppData,
    APT,
    Attachment,
    AW,
    Barion,
    BeShare,
    Bitcoin,
    BitcoinCash,
    Blob,
    Bolo,
    BrowserExt,
    Calculator,
    CallTo,
    CAP,
    Cast,
    Casts,
    Chrome,
    ChromeExtension,
    CID,
    CoAP,
    CoAPTCP,
    CoAPWS,
    CoAPS,
    CoAPSTCP,
    CoAPSWS,
    ComEventBriteAttendee,
    Content,
    Conti,
    CRID,
    CVS,
    DAB,
    Data,
    DAV,
    Diaspora,
    DICT,
    DID,
    DIS,
    DLNAPlayContainer,
    DLNAPlaySingle,
    DNS,
    DNTP,
    DPP,
    DRM,
    Drop,
    DTN,
    DVB,
    ED2K,
    ELSI,
    Example,
    FaceTime,
    Fax,
    Feed,
    FeedReady,
    File,
    FileSystem,
    Finger,
    Fish,
    FM,
    FTP,
    FuchsiaPkg,
    Geo,
    GG,
    Git,
    GizmoProject,
    Go,
    Gopher,
    Graph,
    GTalk,
    H323,
    HAM,
    HCAP,
    HCP,
    HTTP,
    HTTPS,
    HXXP,
    HXXPS,
    HydraZone,
    IAX,
    ICAP,
    Icon,
    IM,
    IMAP,
    Info,
    IoTDisc,
    IPN,
    IPP,
    IPPS,
    IRC,
    IRC6,
    IRCS,
    IRIS,
    IRISBEEP,
    IRISLWZ,
    IRISXPC,
    IRISXPCS,
    IsoStore,
    ITMS,
    Jabber,
    JAR,
    JMS,
    KeyParc,
    LastFM,
    LDAP,
    LDAPS,
    LoRaWAN,
    LVLT,
    Magnet,
    MailServer,
    MailTo,
    Maps,
    Market,
    Message,
    MicrosoftWindowsCamera,
    MicrosoftWindowsCameraMultiPicker,
    MicrosoftWindowsCameraPicker,
    MID,
    MMS,
    Modem,
    MongoDB,
    Moz,
    MSAccess,
    MSBrowserExtension,
    MSCalculator,
    MSDriveTo,
    MSEnrollment,
    MSExcel,
    MSEyeControlSpeech,
    MSGameBarServices,
    MSGamingOverlay,
    MSGetOffice,
    MSHelp,
    MSInfoPath,
    MSInputApp,
    MSLockScreenComponentConfig,
    MSMediaStreamID,
    MSMixedRealityCapture,
    MSOfficeApp,
    MSPeople,
    MSProject,
    MSPowerPoint,
    MSPublisher,
    MSRestoreTabCompanion,
    MSS,
    MSScreenClip,
    MSScreenSketch,
    MSSearch,
    MSSearchRepair,
    MSSecondaryScreenController,
    MSSeocndaryScreenSetup,
    MSSettings,
    MSSettingsAirplaneMode,
    MSSettingsBluetooth,
    MSSettingsCamera,
    MSSettingsCellular,
    MSSettingsCloudStorage,
    MSSettingsConnectableDevices,
    MSSettingsDisplaysTopology,
    MSSettingsEmailAndAccounts,
    MSSettingsLanguage,
    MSSettingsLocation,
    MSSettingsLock,
    MSSettingsNFCTransactions,
    MSSettingsNotifications,
    MSSettingsPower,
    MSSettingsPrivacy,
    MSSettingsProximity,
    MSSettingsScreenRotation,
    MSSettingsWiFi,
    MSSettingsWorkplace,
    MSSPD,
    MSSTTOverlay,
    MSTransitTo,
    MSUserActivitySet,
    MSVirtualTouchPad,
    MSVisio,
    MSWalkTo,
    MSWhiteboard,
    MSWhiteboardCMD,
    MSWord,
    MSNIM,
    MSRP,
    MSRPS,
    MTQP,
    Mumble,
    MUpdate,
    MVN,
    News,
    NFS,
    NI,
    NIH,
    NNTP,
    Notes,
    OCF,
    OID,
    OneNote,
    OneNoteCMD,
    OpaqueLockToken,
    OpenPGP4FPR,
    Pack,
    Palm,
    Paparazzi,
    PKCS11,
    Platform,
    POP,
    Pres,
    Prospero,
    Proxy,
    PWID,
    PSYC,
    QB,
    Query,
    Redis,
    RedisS,
    Reload,
    Res,
    Resource,
    RMI,
    RSync,
    RTMFP,
    RTMP,
    RTSP,
    RTSPS,
    RTSPU,
    SecondLife,
    Service,
    Session,
    SFTP,
    SGN,
    SHTTP,
    Sieve,
    SIP,
    SIPS,
    SimpleLedger,
    Skype,
    SMB,
    SMS,
    SMTP,
    SNews,
    SNMP,
    SOAPBEEP,
    SOAPBEEPS,
    Soldat,
    SPIFFE,
    Spotify,
    SSH,
    Steam,
    STUN,
    STUNS,
    Submit,
    SVN,
    Tag,
    TeamSpeak,
    Tel,
    TeliaEID,
    Telnet,
    TFTP,
    Things,
    ThisMessage,
    TIP,
    TN3270,
    Tool,
    TURN,
    TURNS,
    TV,
    UDP,
    Unreal,
    URN,
    UT2004,
    VEvent,
    VEMMI,
    Ventrilo,
    Videotex,
    VNC,
    ViewSource,
    WAIS,
    Webcal,
    WPID,
    WS,
    WSS,
    WTAI,
    WYCIWYG,
    XCON,
    XCONUserID,
    Xfire,
    XMLRPCBEEP,
    XMLRPCBEEPS,
    XMPP,
    XRI,
    YMSGR,
    Z3950,
    Z3950R,
    Z3950S,

    /// Returns the canonical lowercase IANA scheme name.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .AAA => "aaa",
            .AAAS => "aaas",
            .About => "about",
            .ACAP => "acap",
            .ACCT => "acat",
            .ACR => "acr",
            .AdiumXtra => "adiumxtra",
            .AFP => "afp",
            .AFS => "afs",
            .AIM => "aim",
            .AMSS => "amss",
            .Android => "android",
            .AppData => "appdata",
            .APT => "apt",
            .Attachment => "attachment",
            .AW => "aw",
            .Barion => "barion",
            .BeShare => "beshare",
            .Bitcoin => "bitcoin",
            .BitcoinCash => "bitcoincash",
            .Blob => "blob",
            .Bolo => "bolo",
            .BrowserExt => "browserext",
            .Calculator => "calculator",
            .CallTo => "callto",
            .CAP => "cap",
            .Cast => "cast",
            .Casts => "casts",
            .Chrome => "chrome",
            .ChromeExtension => "chrome-extension",
            .CID => "cid",
            .CoAP => "coap",
            .CoAPTCP => "coap+tcp",
            .CoAPWS => "coap+ws",
            .CoAPS => "coaps",
            .CoAPSTCP => "coaps+tcp",
            .CoAPSWS => "coaps+ws",
            .ComEventBriteAttendee => "com-eventbrite-attendee",
            .Content => "content",
            .Conti => "conti",
            .CRID => "crid",
            .CVS => "cvs",
            .DAB => "dab",
            .Data => "data",
            .DAV => "dav",
            .Diaspora => "diaspora",
            .DICT => "dict",
            .DID => "did",
            .DIS => "dis",
            .DLNAPlayContainer => "dlna-playcontainer",
            .DLNAPlaySingle => "dlna-playsingle",
            .DNS => "dns",
            .DNTP => "dntp",
            .DPP => "dpp",
            .DRM => "drm",
            .Drop => "drop",
            .DTN => "dtn",
            .DVB => "dvb",
            .ED2K => "ed2k",
            .ELSI => "elsi",
            .Example => "example",
            .FaceTime => "facetime",
            .Fax => "fax",
            .Feed => "feed",
            .FeedReady => "feedready",
            .File => "file",
            .FileSystem => "filesystem",
            .Finger => "finger",
            .Fish => "fish",
            .FM => "fm",
            .FTP => "ftp",
            .FuchsiaPkg => "fuchsia-pkg",
            .Geo => "geo",
            .GG => "gg",
            .Git => "git",
            .GizmoProject => "gizmoproject",
            .Go => "go",
            .Gopher => "gopher",
            .Graph => "graph",
            .GTalk => "gtalk",
            .H323 => "h323",
            .HAM => "ham",
            .HCAP => "hcap",
            .HCP => "hcp",
            .HTTP => "http",
            .HTTPS => "https",
            .HXXP => "hxxp",
            .HXXPS => "hxxps",
            .HydraZone => "hydrazone",
            .IAX => "iax",
            .ICAP => "icap",
            .Icon => "icon",
            .IM => "im",
            .IMAP => "imap",
            .Info => "info",
            .IoTDisc => "iotdisc",
            .IPN => "ipn",
            .IPP => "ipp",
            .IPPS => "ipps",
            .IRC => "irc",
            .IRC6 => "irc6",
            .IRCS => "ircs",
            .IRIS => "iris",
            .IRISBEEP => "iris.beep",
            .IRISLWZ => "iris.lwz",
            .IRISXPC => "iris.xpc",
            .IRISXPCS => "iris.xpcs",
            .IsoStore => "isostore",
            .ITMS => "itms",
            .Jabber => "jabber",
            .JAR => "jar",
            .JMS => "jms",
            .KeyParc => "keyparc",
            .LastFM => "lastfm",
            .LDAP => "ldap",
            .LDAPS => "ldaps",
            .LoRaWAN => "lorawan",
            .LVLT => "lvlt",
            .Magnet => "magnet",
            .MailServer => "mailserver",
            .MailTo => "mailto",
            .Maps => "maps",
            .Market => "market",
            .Message => "message",
            .MicrosoftWindowsCamera => "microsoft.windows.camera",
            .MicrosoftWindowsCameraMultiPicker => "microsoft.windows.camera.multipicker",
            .MicrosoftWindowsCameraPicker => "microsoft.windows.camera.picker",
            .MID => "mid",
            .MMS => "mms",
            .Modem => "modem",
            .MongoDB => "mongodb",
            .Moz => "moz",
            .MSAccess => "ms-access",
            .MSBrowserExtension => "ms-browser-extension",
            .MSCalculator => "ms-calculator",
            .MSDriveTo => "ms-drive-to",
            .MSEnrollment => "ms-enrollment",
            .MSExcel => "ms-excel",
            .MSEyeControlSpeech => "ms-eyecontrolspeech",
            .MSGameBarServices => "ms-gamebaresrvices",
            .MSGamingOverlay => "ms-gamingoverlay",
            .MSGetOffice => "ms-getoffice",
            .MSHelp => "ms-help",
            .MSInfoPath => "ms-infopath",
            .MSInputApp => "ms-inputapp",
            .MSLockScreenComponentConfig => "ms-lockscreencomponent-config",
            .MSMediaStreamID => "ms-media-stream-id",
            .MSMixedRealityCapture => "ms-mixedrealitycapture",
            .MSOfficeApp => "ms-officeapp",
            .MSPeople => "ms-people",
            .MSProject => "ms-project",
            .MSPowerPoint => "ms-powerpoint",
            .MSPublisher => "ms-publisher",
            .MSRestoreTabCompanion => "ms-restoretabcompanion",
            .MSS => "mss",
            .MSScreenClip => "ms-screenclip",
            .MSScreenSketch => "ms-screensketch",
            .MSSearch => "ms-search",
            .MSSearchRepair => "ms-search-repair",
            .MSSecondaryScreenController => "ms-secondary-screen-controller",
            .MSSeocndaryScreenSetup => "ms-secondary-screen-setup",
            .MSSettings => "ms-settings",
            .MSSettingsAirplaneMode => "ms-settings-airplanemode",
            .MSSettingsBluetooth => "ms-settings-bluetooth",
            .MSSettingsCamera => "ms-settings-camera",
            .MSSettingsCellular => "ms-settings-cellular",
            .MSSettingsCloudStorage => "ms-settings-cloudstorage",
            .MSSettingsConnectableDevices => "ms-settings-connectabledevices",
            .MSSettingsDisplaysTopology => "ms-settings-displays-topology",
            .MSSettingsEmailAndAccounts => "ms-settings-emailandaccounts",
            .MSSettingsLanguage => "ms-settings-language",
            .MSSettingsLocation => "ms-settings-location",
            .MSSettingsLock => "ms-settings-lock",
            .MSSettingsNFCTransactions => "ms-settings-nfctransactions",
            .MSSettingsNotifications => "ms-settings-notifications",
            .MSSettingsPower => "ms-settings-power",
            .MSSettingsPrivacy => "ms-settings-privacy",
            .MSSettingsProximity => "ms-settings-proximity",
            .MSSettingsScreenRotation => "ms-settings-screenrotation",
            .MSSettingsWiFi => "ms-settings-wifi",
            .MSSettingsWorkplace => "ms-settings-workplace",
            .MSSPD => "ms-spd",
            .MSSTTOverlay => "ms-sttoverlay",
            .MSTransitTo => "ms-transit-to",
            .MSUserActivitySet => "ms-useractivityset",
            .MSVirtualTouchPad => "ms-virtualtouchpad",
            .MSVisio => "ms-visio",
            .MSWalkTo => "ms-walk-to",
            .MSWhiteboard => "ms-whiteboard",
            .MSWhiteboardCMD => "ms-whiteboard-cmd",
            .MSWord => "ms-word",
            .MSNIM => "msnim",
            .MSRP => "msrp",
            .MSRPS => "msrps",
            .MTQP => "mtqp",
            .Mumble => "mumble",
            .MUpdate => "mupdate",
            .MVN => "mvn",
            .News => "news",
            .NFS => "nfs",
            .NI => "ni",
            .NIH => "nih",
            .NNTP => "nntp",
            .Notes => "notes",
            .OCF => "ocf",
            .OID => "oid",
            .OneNote => "onenote",
            .OneNoteCMD => "onenote-cmd",
            .OpaqueLockToken => "opaquelocktoken",
            .OpenPGP4FPR => "openpgp4fpr",
            .Pack => "pack",
            .Palm => "palm",
            .Paparazzi => "paparazzi",
            .PKCS11 => "pkcs11",
            .Platform => "platform",
            .POP => "pop",
            .Pres => "pres",
            .Prospero => "prospero",
            .Proxy => "proxy",
            .PWID => "pwid",
            .PSYC => "psyc",
            .QB => "qb",
            .Query => "query",
            .Redis => "redis",
            .RedisS => "rediss",
            .Reload => "reload",
            .Res => "res",
            .Resource => "resource",
            .RMI => "rmi",
            .RSync => "rsync",
            .RTMFP => "rtmfp",
            .RTMP => "rtmp",
            .RTSP => "rtsp",
            .RTSPS => "rtsps",
            .RTSPU => "rtspu",
            .SecondLife => "secondlife",
            .Service => "service",
            .Session => "session",
            .SFTP => "sftp",
            .SGN => "sgn",
            .SHTTP => "shttp",
            .Sieve => "sieve",
            .SIP => "sip",
            .SIPS => "sips",
            .SimpleLedger => "simpleledger",
            .Skype => "skype",
            .SMB => "smb",
            .SMS => "sms",
            .SMTP => "smtp",
            .SNews => "snews",
            .SNMP => "snmp",
            .SOAPBEEP => "soap.beep",
            .SOAPBEEPS => "soap.beeps",
            .Soldat => "soldat",
            .SPIFFE => "spiffe",
            .Spotify => "spotify",
            .SSH => "ssh",
            .Steam => "steam",
            .STUN => "stun",
            .STUNS => "stuns",
            .Submit => "submit",
            .SVN => "svn",
            .Tag => "tag",
            .TeamSpeak => "teamspeak",
            .Tel => "tel",
            .TeliaEID => "teliaeid",
            .Telnet => "telnet",
            .TFTP => "tftp",
            .Things => "things",
            .ThisMessage => "thismessage",
            .TIP => "tip",
            .TN3270 => "tn3270",
            .Tool => "tool",
            .TURN => "turn",
            .TURNS => "turns",
            .TV => "tv",
            .UDP => "udp",
            .Unreal => "unreal",
            .URN => "urn",
            .UT2004 => "ut2004",
            .VEvent => "v-event",
            .VEMMI => "vemmi",
            .Ventrilo => "ventrilo",
            .Videotex => "videotex",
            .VNC => "vnc",
            .ViewSource => "view-source",
            .WAIS => "wais",
            .Webcal => "webcal",
            .WPID => "wpid",
            .WS => "ws",
            .WSS => "wss",
            .WTAI => "wtai",
            .WYCIWYG => "wyciwyg",
            .XCON => "xcon",
            .XCONUserID => "xcon-userid",
            .Xfire => "xfire",
            .XMLRPCBEEP => "xmlrpc.beep",
            .XMLRPCBEEPS => "xmlrpc.beeps",
            .XMPP => "xmpp",
            .XRI => "xri",
            .YMSGR => "ymsgr",
            .Z3950 => "z39.50",
            .Z3950R => "z39.50r",
            .Z3950S => "z39.50s",
        };
    }

    /// Returns the IANA registration status for this scheme.
    pub fn status(): SchemeStatus {
        return switch (_) {
            .AAA => .Permanent,
            .AAAS => .Permanent,
            .About => .Permanent,
            .ACAP => .Permanent,
            .ACCT => .Permanent,
            .ACR => .Provisional,
            .AdiumXtra => .Provisional,
            .AFP => .Provisional,
            .AFS => .Provisional,
            .AIM => .Provisional,
            .AMSS => .Provisional,
            .Android => .Provisional,
            .AppData => .Provisional,
            .APT => .Provisional,
            .Attachment => .Provisional,
            .AW => .Provisional,
            .Barion => .Provisional,
            .BeShare => .Provisional,
            .Bitcoin => .Provisional,
            .BitcoinCash => .Provisional,
            .Blob => .Provisional,
            .Bolo => .Provisional,
            .BrowserExt => .Provisional,
            .Calculator => .Provisional,
            .CallTo => .Provisional,
            .CAP => .Permanent,
            .Cast => .Provisional,
            .Casts => .Provisional,
            .Chrome => .Provisional,
            .ChromeExtension => .Provisional,
            .CID => .Permanent,
            .CoAP => .Permanent,
            .CoAPTCP => .Permanent,
            .CoAPWS => .Permanent,
            .CoAPS => .Permanent,
            .CoAPSTCP => .Permanent,
            .CoAPSWS => .Permanent,
            .ComEventBriteAttendee => .Provisional,
            .Content => .Provisional,
            .Conti => .Provisional,
            .CRID => .Permanent,
            .CVS => .Provisional,
            .DAB => .Provisional,
            .Data => .Permanent,
            .DAV => .Permanent,
            .Diaspora => .Provisional,
            .DICT => .Permanent,
            .DID => .Provisional,
            .DIS => .Provisional,
            .DLNAPlayContainer => .Provisional,
            .DLNAPlaySingle => .Provisional,
            .DNS => .Permanent,
            .DNTP => .Provisional,
            .DPP => .Provisional,
            .DRM => .Provisional,
            .Drop => .Provisional,
            .DTN => .Provisional,
            .DVB => .Provisional,
            .ED2K => .Provisional,
            .ELSI => .Provisional,
            .Example => .Permanent,
            .FaceTime => .Provisional,
            .Fax => .Historical,
            .Feed => .Provisional,
            .FeedReady => .Provisional,
            .File => .Permanent,
            .FileSystem => .Historical,
            .Finger => .Provisional,
            .Fish => .Provisional,
            .FM => .Provisional,
            .FTP => .Permanent,
            .FuchsiaPkg => .Provisional,
            .Geo => .Permanent,
            .GG => .Provisional,
            .Git => .Provisional,
            .GizmoProject => .Provisional,
            .Go => .Permanent,
            .Gopher => .Permanent,
            .Graph => .Provisional,
            .GTalk => .Provisional,
            .H323 => .Permanent,
            .HAM => .Provisional,
            .HCAP => .Provisional,
            .HCP => .Provisional,
            .HTTP => .Permanent,
            .HTTPS => .Permanent,
            .HXXP => .Provisional,
            .HXXPS => .Provisional,
            .HydraZone => .Provisional,
            .IAX => .Permanent,
            .ICAP => .Permanent,
            .Icon => .Provisional,
            .IM => .Permanent,
            .IMAP => .Permanent,
            .Info => .Permanent,
            .IoTDisc => .Provisional,
            .IPN => .Provisional,
            .IPP => .Permanent,
            .IPPS => .Permanent,
            .IRC => .Provisional,
            .IRC6 => .Provisional,
            .IRCS => .Provisional,
            .IRIS => .Permanent,
            .IRISBEEP => .Permanent,
            .IRISLWZ => .Permanent,
            .IRISXPC => .Permanent,
            .IRISXPCS => .Permanent,
            .IsoStore => .Provisional,
            .ITMS => .Provisional,
            .Jabber => .Permanent,
            .JAR => .Provisional,
            .JMS => .Provisional,
            .KeyParc => .Provisional,
            .LastFM => .Provisional,
            .LDAP => .Permanent,
            .LDAPS => .Provisional,
            .LoRaWAN => .Provisional,
            .LVLT => .Provisional,
            .Magnet => .Provisional,
            .MailServer => .Historical,
            .MailTo => .Permanent,
            .Maps => .Provisional,
            .Market => .Provisional,
            .Message => .Provisional,
            .MicrosoftWindowsCamera => .Provisional,
            .MicrosoftWindowsCameraMultiPicker => .Provisional,
            .MicrosoftWindowsCameraPicker => .Provisional,
            .MID => .Permanent,
            .MMS => .Provisional,
            .Modem => .Historical,
            .MongoDB => .Provisional,
            .Moz => .Provisional,
            .MSAccess => .Provisional,
            .MSBrowserExtension => .Provisional,
            .MSCalculator => .Provisional,
            .MSDriveTo => .Provisional,
            .MSEnrollment => .Provisional,
            .MSExcel => .Provisional,
            .MSEyeControlSpeech => .Provisional,
            .MSGameBarServices => .Provisional,
            .MSGamingOverlay => .Provisional,
            .MSGetOffice => .Provisional,
            .MSHelp => .Provisional,
            .MSInfoPath => .Provisional,
            .MSInputApp => .Provisional,
            .MSLockScreenComponentConfig => .Provisional,
            .MSMediaStreamID => .Provisional,
            .MSMixedRealityCapture => .Provisional,
            .MSOfficeApp => .Provisional,
            .MSPeople => .Provisional,
            .MSProject => .Provisional,
            .MSPowerPoint => .Provisional,
            .MSPublisher => .Provisional,
            .MSRestoreTabCompanion => .Provisional,
            .MSS => .Provisional,
            .MSScreenClip => .Provisional,
            .MSScreenSketch => .Provisional,
            .MSSearch => .Provisional,
            .MSSearchRepair => .Provisional,
            .MSSecondaryScreenController => .Provisional,
            .MSSeocndaryScreenSetup => .Provisional,
            .MSSettings => .Provisional,
            .MSSettingsAirplaneMode => .Provisional,
            .MSSettingsBluetooth => .Provisional,
            .MSSettingsCamera => .Provisional,
            .MSSettingsCellular => .Provisional,
            .MSSettingsCloudStorage => .Provisional,
            .MSSettingsConnectableDevices => .Provisional,
            .MSSettingsDisplaysTopology => .Provisional,
            .MSSettingsEmailAndAccounts => .Provisional,
            .MSSettingsLanguage => .Provisional,
            .MSSettingsLocation => .Provisional,
            .MSSettingsLock => .Provisional,
            .MSSettingsNFCTransactions => .Provisional,
            .MSSettingsNotifications => .Provisional,
            .MSSettingsPower => .Provisional,
            .MSSettingsPrivacy => .Provisional,
            .MSSettingsProximity => .Provisional,
            .MSSettingsScreenRotation => .Provisional,
            .MSSettingsWiFi => .Provisional,
            .MSSettingsWorkplace => .Provisional,
            .MSSPD => .Provisional,
            .MSSTTOverlay => .Provisional,
            .MSTransitTo => .Provisional,
            .MSUserActivitySet => .Provisional,
            .MSVirtualTouchPad => .Provisional,
            .MSVisio => .Provisional,
            .MSWalkTo => .Provisional,
            .MSWhiteboard => .Provisional,
            .MSWhiteboardCMD => .Provisional,
            .MSWord => .Provisional,
            .MSNIM => .Provisional,
            .MSRP => .Permanent,
            .MSRPS => .Permanent,
            .MTQP => .Permanent,
            .Mumble => .Provisional,
            .MUpdate => .Permanent,
            .MVN => .Provisional,
            .News => .Permanent,
            .NFS => .Permanent,
            .NI => .Permanent,
            .NIH => .Permanent,
            .NNTP => .Permanent,
            .Notes => .Provisional,
            .OCF => .Provisional,
            .OID => .Provisional,
            .OneNote => .Provisional,
            .OneNoteCMD => .Provisional,
            .OpaqueLockToken => .Permanent,
            .OpenPGP4FPR => .Provisional,
            .Pack => .Historical,
            .Palm => .Provisional,
            .Paparazzi => .Provisional,
            .PKCS11 => .Permanent,
            .Platform => .Provisional,
            .POP => .Permanent,
            .Pres => .Permanent,
            .Prospero => .Historical,
            .Proxy => .Provisional,
            .PWID => .Provisional,
            .PSYC => .Provisional,
            .QB => .Provisional,
            .Query => .Provisional,
            .Redis => .Provisional,
            .RedisS => .Provisional,
            .Reload => .Permanent,
            .Res => .Provisional,
            .Resource => .Provisional,
            .RMI => .Provisional,
            .RSync => .Provisional,
            .RTMFP => .Provisional,
            .RTMP => .Provisional,
            .RTSP => .Permanent,
            .RTSPS => .Permanent,
            .RTSPU => .Permanent,
            .SecondLife => .Provisional,
            .Service => .Permanent,
            .Session => .Permanent,
            .SFTP => .Provisional,
            .SGN => .Provisional,
            .SHTTP => .Permanent,
            .Sieve => .Permanent,
            .SIP => .Permanent,
            .SIPS => .Permanent,
            .SimpleLedger => .Provisional,
            .Skype => .Provisional,
            .SMB => .Provisional,
            .SMS => .Permanent,
            .SMTP => .Provisional,
            .SNews => .Historical,
            .SNMP => .Permanent,
            .SOAPBEEP => .Permanent,
            .SOAPBEEPS => .Permanent,
            .Soldat => .Provisional,
            .SPIFFE => .Provisional,
            .Spotify => .Provisional,
            .SSH => .Provisional,
            .Steam => .Provisional,
            .STUN => .Permanent,
            .STUNS => .Permanent,
            .Submit => .Provisional,
            .SVN => .Provisional,
            .Tag => .Permanent,
            .TeamSpeak => .Provisional,
            .Tel => .Permanent,
            .TeliaEID => .Provisional,
            .Telnet => .Permanent,
            .TFTP => .Permanent,
            .Things => .Provisional,
            .ThisMessage => .Permanent,
            .TIP => .Permanent,
            .TN3270 => .Permanent,
            .Tool => .Provisional,
            .TURN => .Permanent,
            .TURNS => .Permanent,
            .TV => .Permanent,
            .UDP => .Provisional,
            .Unreal => .Provisional,
            .URN => .Permanent,
            .UT2004 => .Provisional,
            .VEvent => .Provisional,
            .VEMMI => .Permanent,
            .Ventrilo => .Provisional,
            .Videotex => .Historical,
            .VNC => .Permanent,
            .ViewSource => .Provisional,
            .WAIS => .Historical,
            .Webcal => .Provisional,
            .WPID => .Historical,
            .WS => .Permanent,
            .WSS => .Permanent,
            .WTAI => .Provisional,
            .WYCIWYG => .Provisional,
            .XCON => .Permanent,
            .XCONUserID => .Permanent,
            .Xfire => .Provisional,
            .XMLRPCBEEP => .Permanent,
            .XMLRPCBEEPS => .Permanent,
            .XMPP => .Permanent,
            .XRI => .Provisional,
            .YMSGR => .Provisional,
            .Z3950 => .Historical,
            .Z3950R => .Permanent,
            .Z3950S => .Permanent,
        };
    }

    /// Returns the well-known default port for this scheme, if any.
    pub fn defaultPort(): u16? {
        return defaultPortForScheme(_.asStr());
    }

    /// Returns true if this scheme is a standard TLS/encrypted transport scheme.
    pub fn isSecure(): bool {
        return _ == .HTTPS || _ == .WSS || _ == .SFTP || _ == .FTPS || _ == .LDAPS || _ == .IMAPS || _ == .IRCS || _ == .SIPS || _ == .COAPS || _ == .RTSPS || _ == .REDISS;
    }
}

/// Looks up a `RegisteredScheme` by ASCII case-insensitive name.
pub fn registeredSchemeFromName(name: []const u8): RegisteredScheme? {
    if (std.ascii.eqlIgnoreCase(name, "aaa")) return .AAA;
    if (std.ascii.eqlIgnoreCase(name, "aaas")) return .AAAS;
    if (std.ascii.eqlIgnoreCase(name, "about")) return .About;
    if (std.ascii.eqlIgnoreCase(name, "acap")) return .ACAP;
    if (std.ascii.eqlIgnoreCase(name, "acat")) return .ACCT;
    if (std.ascii.eqlIgnoreCase(name, "acr")) return .ACR;
    if (std.ascii.eqlIgnoreCase(name, "adiumxtra")) return .AdiumXtra;
    if (std.ascii.eqlIgnoreCase(name, "afp")) return .AFP;
    if (std.ascii.eqlIgnoreCase(name, "afs")) return .AFS;
    if (std.ascii.eqlIgnoreCase(name, "aim")) return .AIM;
    if (std.ascii.eqlIgnoreCase(name, "amss")) return .AMSS;
    if (std.ascii.eqlIgnoreCase(name, "android")) return .Android;
    if (std.ascii.eqlIgnoreCase(name, "appdata")) return .AppData;
    if (std.ascii.eqlIgnoreCase(name, "apt")) return .APT;
    if (std.ascii.eqlIgnoreCase(name, "attachment")) return .Attachment;
    if (std.ascii.eqlIgnoreCase(name, "aw")) return .AW;
    if (std.ascii.eqlIgnoreCase(name, "barion")) return .Barion;
    if (std.ascii.eqlIgnoreCase(name, "beshare")) return .BeShare;
    if (std.ascii.eqlIgnoreCase(name, "bitcoin")) return .Bitcoin;
    if (std.ascii.eqlIgnoreCase(name, "bitcoincash")) return .BitcoinCash;
    if (std.ascii.eqlIgnoreCase(name, "blob")) return .Blob;
    if (std.ascii.eqlIgnoreCase(name, "bolo")) return .Bolo;
    if (std.ascii.eqlIgnoreCase(name, "browserext")) return .BrowserExt;
    if (std.ascii.eqlIgnoreCase(name, "calculator")) return .Calculator;
    if (std.ascii.eqlIgnoreCase(name, "callto")) return .CallTo;
    if (std.ascii.eqlIgnoreCase(name, "cap")) return .CAP;
    if (std.ascii.eqlIgnoreCase(name, "cast")) return .Cast;
    if (std.ascii.eqlIgnoreCase(name, "casts")) return .Casts;
    if (std.ascii.eqlIgnoreCase(name, "chrome")) return .Chrome;
    if (std.ascii.eqlIgnoreCase(name, "chrome-extension")) return .ChromeExtension;
    if (std.ascii.eqlIgnoreCase(name, "cid")) return .CID;
    if (std.ascii.eqlIgnoreCase(name, "coap")) return .CoAP;
    if (std.ascii.eqlIgnoreCase(name, "coap+tcp")) return .CoAPTCP;
    if (std.ascii.eqlIgnoreCase(name, "coap+ws")) return .CoAPWS;
    if (std.ascii.eqlIgnoreCase(name, "coaps")) return .CoAPS;
    if (std.ascii.eqlIgnoreCase(name, "coaps+tcp")) return .CoAPSTCP;
    if (std.ascii.eqlIgnoreCase(name, "coaps+ws")) return .CoAPSWS;
    if (std.ascii.eqlIgnoreCase(name, "com-eventbrite-attendee")) return .ComEventBriteAttendee;
    if (std.ascii.eqlIgnoreCase(name, "content")) return .Content;
    if (std.ascii.eqlIgnoreCase(name, "conti")) return .Conti;
    if (std.ascii.eqlIgnoreCase(name, "crid")) return .CRID;
    if (std.ascii.eqlIgnoreCase(name, "cvs")) return .CVS;
    if (std.ascii.eqlIgnoreCase(name, "dab")) return .DAB;
    if (std.ascii.eqlIgnoreCase(name, "data")) return .Data;
    if (std.ascii.eqlIgnoreCase(name, "dav")) return .DAV;
    if (std.ascii.eqlIgnoreCase(name, "diaspora")) return .Diaspora;
    if (std.ascii.eqlIgnoreCase(name, "dict")) return .DICT;
    if (std.ascii.eqlIgnoreCase(name, "did")) return .DID;
    if (std.ascii.eqlIgnoreCase(name, "dis")) return .DIS;
    if (std.ascii.eqlIgnoreCase(name, "dlna-playcontainer")) return .DLNAPlayContainer;
    if (std.ascii.eqlIgnoreCase(name, "dlna-playsingle")) return .DLNAPlaySingle;
    if (std.ascii.eqlIgnoreCase(name, "dns")) return .DNS;
    if (std.ascii.eqlIgnoreCase(name, "dntp")) return .DNTP;
    if (std.ascii.eqlIgnoreCase(name, "dpp")) return .DPP;
    if (std.ascii.eqlIgnoreCase(name, "drm")) return .DRM;
    if (std.ascii.eqlIgnoreCase(name, "drop")) return .Drop;
    if (std.ascii.eqlIgnoreCase(name, "dtn")) return .DTN;
    if (std.ascii.eqlIgnoreCase(name, "dvb")) return .DVB;
    if (std.ascii.eqlIgnoreCase(name, "ed2k")) return .ED2K;
    if (std.ascii.eqlIgnoreCase(name, "elsi")) return .ELSI;
    if (std.ascii.eqlIgnoreCase(name, "example")) return .Example;
    if (std.ascii.eqlIgnoreCase(name, "facetime")) return .FaceTime;
    if (std.ascii.eqlIgnoreCase(name, "fax")) return .Fax;
    if (std.ascii.eqlIgnoreCase(name, "feed")) return .Feed;
    if (std.ascii.eqlIgnoreCase(name, "feedready")) return .FeedReady;
    if (std.ascii.eqlIgnoreCase(name, "file")) return .File;
    if (std.ascii.eqlIgnoreCase(name, "filesystem")) return .FileSystem;
    if (std.ascii.eqlIgnoreCase(name, "finger")) return .Finger;
    if (std.ascii.eqlIgnoreCase(name, "fish")) return .Fish;
    if (std.ascii.eqlIgnoreCase(name, "fm")) return .FM;
    if (std.ascii.eqlIgnoreCase(name, "ftp")) return .FTP;
    if (std.ascii.eqlIgnoreCase(name, "fuchsia-pkg")) return .FuchsiaPkg;
    if (std.ascii.eqlIgnoreCase(name, "geo")) return .Geo;
    if (std.ascii.eqlIgnoreCase(name, "gg")) return .GG;
    if (std.ascii.eqlIgnoreCase(name, "git")) return .Git;
    if (std.ascii.eqlIgnoreCase(name, "gizmoproject")) return .GizmoProject;
    if (std.ascii.eqlIgnoreCase(name, "go")) return .Go;
    if (std.ascii.eqlIgnoreCase(name, "gopher")) return .Gopher;
    if (std.ascii.eqlIgnoreCase(name, "graph")) return .Graph;
    if (std.ascii.eqlIgnoreCase(name, "gtalk")) return .GTalk;
    if (std.ascii.eqlIgnoreCase(name, "h323")) return .H323;
    if (std.ascii.eqlIgnoreCase(name, "ham")) return .HAM;
    if (std.ascii.eqlIgnoreCase(name, "hcap")) return .HCAP;
    if (std.ascii.eqlIgnoreCase(name, "hcp")) return .HCP;
    if (std.ascii.eqlIgnoreCase(name, "http")) return .HTTP;
    if (std.ascii.eqlIgnoreCase(name, "https")) return .HTTPS;
    if (std.ascii.eqlIgnoreCase(name, "hxxp")) return .HXXP;
    if (std.ascii.eqlIgnoreCase(name, "hxxps")) return .HXXPS;
    if (std.ascii.eqlIgnoreCase(name, "hydrazone")) return .HydraZone;
    if (std.ascii.eqlIgnoreCase(name, "iax")) return .IAX;
    if (std.ascii.eqlIgnoreCase(name, "icap")) return .ICAP;
    if (std.ascii.eqlIgnoreCase(name, "icon")) return .Icon;
    if (std.ascii.eqlIgnoreCase(name, "im")) return .IM;
    if (std.ascii.eqlIgnoreCase(name, "imap")) return .IMAP;
    if (std.ascii.eqlIgnoreCase(name, "info")) return .Info;
    if (std.ascii.eqlIgnoreCase(name, "iotdisc")) return .IoTDisc;
    if (std.ascii.eqlIgnoreCase(name, "ipn")) return .IPN;
    if (std.ascii.eqlIgnoreCase(name, "ipp")) return .IPP;
    if (std.ascii.eqlIgnoreCase(name, "ipps")) return .IPPS;
    if (std.ascii.eqlIgnoreCase(name, "irc")) return .IRC;
    if (std.ascii.eqlIgnoreCase(name, "irc6")) return .IRC6;
    if (std.ascii.eqlIgnoreCase(name, "ircs")) return .IRCS;
    if (std.ascii.eqlIgnoreCase(name, "iris")) return .IRIS;
    if (std.ascii.eqlIgnoreCase(name, "iris.beep")) return .IRISBEEP;
    if (std.ascii.eqlIgnoreCase(name, "iris.lwz")) return .IRISLWZ;
    if (std.ascii.eqlIgnoreCase(name, "iris.xpc")) return .IRISXPC;
    if (std.ascii.eqlIgnoreCase(name, "iris.xpcs")) return .IRISXPCS;
    if (std.ascii.eqlIgnoreCase(name, "isostore")) return .IsoStore;
    if (std.ascii.eqlIgnoreCase(name, "itms")) return .ITMS;
    if (std.ascii.eqlIgnoreCase(name, "jabber")) return .Jabber;
    if (std.ascii.eqlIgnoreCase(name, "jar")) return .JAR;
    if (std.ascii.eqlIgnoreCase(name, "jms")) return .JMS;
    if (std.ascii.eqlIgnoreCase(name, "keyparc")) return .KeyParc;
    if (std.ascii.eqlIgnoreCase(name, "lastfm")) return .LastFM;
    if (std.ascii.eqlIgnoreCase(name, "ldap")) return .LDAP;
    if (std.ascii.eqlIgnoreCase(name, "ldaps")) return .LDAPS;
    if (std.ascii.eqlIgnoreCase(name, "lorawan")) return .LoRaWAN;
    if (std.ascii.eqlIgnoreCase(name, "lvlt")) return .LVLT;
    if (std.ascii.eqlIgnoreCase(name, "magnet")) return .Magnet;
    if (std.ascii.eqlIgnoreCase(name, "mailserver")) return .MailServer;
    if (std.ascii.eqlIgnoreCase(name, "mailto")) return .MailTo;
    if (std.ascii.eqlIgnoreCase(name, "maps")) return .Maps;
    if (std.ascii.eqlIgnoreCase(name, "market")) return .Market;
    if (std.ascii.eqlIgnoreCase(name, "message")) return .Message;
    if (std.ascii.eqlIgnoreCase(name, "microsoft.windows.camera")) return .MicrosoftWindowsCamera;
    if (std.ascii.eqlIgnoreCase(name, "microsoft.windows.camera.multipicker")) return .MicrosoftWindowsCameraMultiPicker;
    if (std.ascii.eqlIgnoreCase(name, "microsoft.windows.camera.picker")) return .MicrosoftWindowsCameraPicker;
    if (std.ascii.eqlIgnoreCase(name, "mid")) return .MID;
    if (std.ascii.eqlIgnoreCase(name, "mms")) return .MMS;
    if (std.ascii.eqlIgnoreCase(name, "modem")) return .Modem;
    if (std.ascii.eqlIgnoreCase(name, "mongodb")) return .MongoDB;
    if (std.ascii.eqlIgnoreCase(name, "moz")) return .Moz;
    if (std.ascii.eqlIgnoreCase(name, "ms-access")) return .MSAccess;
    if (std.ascii.eqlIgnoreCase(name, "ms-browser-extension")) return .MSBrowserExtension;
    if (std.ascii.eqlIgnoreCase(name, "ms-calculator")) return .MSCalculator;
    if (std.ascii.eqlIgnoreCase(name, "ms-drive-to")) return .MSDriveTo;
    if (std.ascii.eqlIgnoreCase(name, "ms-enrollment")) return .MSEnrollment;
    if (std.ascii.eqlIgnoreCase(name, "ms-excel")) return .MSExcel;
    if (std.ascii.eqlIgnoreCase(name, "ms-eyecontrolspeech")) return .MSEyeControlSpeech;
    if (std.ascii.eqlIgnoreCase(name, "ms-gamebaresrvices")) return .MSGameBarServices;
    if (std.ascii.eqlIgnoreCase(name, "ms-gamingoverlay")) return .MSGamingOverlay;
    if (std.ascii.eqlIgnoreCase(name, "ms-getoffice")) return .MSGetOffice;
    if (std.ascii.eqlIgnoreCase(name, "ms-help")) return .MSHelp;
    if (std.ascii.eqlIgnoreCase(name, "ms-infopath")) return .MSInfoPath;
    if (std.ascii.eqlIgnoreCase(name, "ms-inputapp")) return .MSInputApp;
    if (std.ascii.eqlIgnoreCase(name, "ms-lockscreencomponent-config")) return .MSLockScreenComponentConfig;
    if (std.ascii.eqlIgnoreCase(name, "ms-media-stream-id")) return .MSMediaStreamID;
    if (std.ascii.eqlIgnoreCase(name, "ms-mixedrealitycapture")) return .MSMixedRealityCapture;
    if (std.ascii.eqlIgnoreCase(name, "ms-officeapp")) return .MSOfficeApp;
    if (std.ascii.eqlIgnoreCase(name, "ms-people")) return .MSPeople;
    if (std.ascii.eqlIgnoreCase(name, "ms-project")) return .MSProject;
    if (std.ascii.eqlIgnoreCase(name, "ms-powerpoint")) return .MSPowerPoint;
    if (std.ascii.eqlIgnoreCase(name, "ms-publisher")) return .MSPublisher;
    if (std.ascii.eqlIgnoreCase(name, "ms-restoretabcompanion")) return .MSRestoreTabCompanion;
    if (std.ascii.eqlIgnoreCase(name, "mss")) return .MSS;
    if (std.ascii.eqlIgnoreCase(name, "ms-screenclip")) return .MSScreenClip;
    if (std.ascii.eqlIgnoreCase(name, "ms-screensketch")) return .MSScreenSketch;
    if (std.ascii.eqlIgnoreCase(name, "ms-search")) return .MSSearch;
    if (std.ascii.eqlIgnoreCase(name, "ms-search-repair")) return .MSSearchRepair;
    if (std.ascii.eqlIgnoreCase(name, "ms-secondary-screen-controller")) return .MSSecondaryScreenController;
    if (std.ascii.eqlIgnoreCase(name, "ms-secondary-screen-setup")) return .MSSeocndaryScreenSetup;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings")) return .MSSettings;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-airplanemode")) return .MSSettingsAirplaneMode;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-bluetooth")) return .MSSettingsBluetooth;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-camera")) return .MSSettingsCamera;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-cellular")) return .MSSettingsCellular;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-cloudstorage")) return .MSSettingsCloudStorage;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-connectabledevices")) return .MSSettingsConnectableDevices;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-displays-topology")) return .MSSettingsDisplaysTopology;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-emailandaccounts")) return .MSSettingsEmailAndAccounts;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-language")) return .MSSettingsLanguage;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-location")) return .MSSettingsLocation;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-lock")) return .MSSettingsLock;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-nfctransactions")) return .MSSettingsNFCTransactions;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-notifications")) return .MSSettingsNotifications;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-power")) return .MSSettingsPower;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-privacy")) return .MSSettingsPrivacy;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-proximity")) return .MSSettingsProximity;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-screenrotation")) return .MSSettingsScreenRotation;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-wifi")) return .MSSettingsWiFi;
    if (std.ascii.eqlIgnoreCase(name, "ms-settings-workplace")) return .MSSettingsWorkplace;
    if (std.ascii.eqlIgnoreCase(name, "ms-spd")) return .MSSPD;
    if (std.ascii.eqlIgnoreCase(name, "ms-sttoverlay")) return .MSSTTOverlay;
    if (std.ascii.eqlIgnoreCase(name, "ms-transit-to")) return .MSTransitTo;
    if (std.ascii.eqlIgnoreCase(name, "ms-useractivityset")) return .MSUserActivitySet;
    if (std.ascii.eqlIgnoreCase(name, "ms-virtualtouchpad")) return .MSVirtualTouchPad;
    if (std.ascii.eqlIgnoreCase(name, "ms-visio")) return .MSVisio;
    if (std.ascii.eqlIgnoreCase(name, "ms-walk-to")) return .MSWalkTo;
    if (std.ascii.eqlIgnoreCase(name, "ms-whiteboard")) return .MSWhiteboard;
    if (std.ascii.eqlIgnoreCase(name, "ms-whiteboard-cmd")) return .MSWhiteboardCMD;
    if (std.ascii.eqlIgnoreCase(name, "ms-word")) return .MSWord;
    if (std.ascii.eqlIgnoreCase(name, "msnim")) return .MSNIM;
    if (std.ascii.eqlIgnoreCase(name, "msrp")) return .MSRP;
    if (std.ascii.eqlIgnoreCase(name, "msrps")) return .MSRPS;
    if (std.ascii.eqlIgnoreCase(name, "mtqp")) return .MTQP;
    if (std.ascii.eqlIgnoreCase(name, "mumble")) return .Mumble;
    if (std.ascii.eqlIgnoreCase(name, "mupdate")) return .MUpdate;
    if (std.ascii.eqlIgnoreCase(name, "mvn")) return .MVN;
    if (std.ascii.eqlIgnoreCase(name, "news")) return .News;
    if (std.ascii.eqlIgnoreCase(name, "nfs")) return .NFS;
    if (std.ascii.eqlIgnoreCase(name, "ni")) return .NI;
    if (std.ascii.eqlIgnoreCase(name, "nih")) return .NIH;
    if (std.ascii.eqlIgnoreCase(name, "nntp")) return .NNTP;
    if (std.ascii.eqlIgnoreCase(name, "notes")) return .Notes;
    if (std.ascii.eqlIgnoreCase(name, "ocf")) return .OCF;
    if (std.ascii.eqlIgnoreCase(name, "oid")) return .OID;
    if (std.ascii.eqlIgnoreCase(name, "onenote")) return .OneNote;
    if (std.ascii.eqlIgnoreCase(name, "onenote-cmd")) return .OneNoteCMD;
    if (std.ascii.eqlIgnoreCase(name, "opaquelocktoken")) return .OpaqueLockToken;
    if (std.ascii.eqlIgnoreCase(name, "openpgp4fpr")) return .OpenPGP4FPR;
    if (std.ascii.eqlIgnoreCase(name, "pack")) return .Pack;
    if (std.ascii.eqlIgnoreCase(name, "palm")) return .Palm;
    if (std.ascii.eqlIgnoreCase(name, "paparazzi")) return .Paparazzi;
    if (std.ascii.eqlIgnoreCase(name, "pkcs11")) return .PKCS11;
    if (std.ascii.eqlIgnoreCase(name, "platform")) return .Platform;
    if (std.ascii.eqlIgnoreCase(name, "pop")) return .POP;
    if (std.ascii.eqlIgnoreCase(name, "pres")) return .Pres;
    if (std.ascii.eqlIgnoreCase(name, "prospero")) return .Prospero;
    if (std.ascii.eqlIgnoreCase(name, "proxy")) return .Proxy;
    if (std.ascii.eqlIgnoreCase(name, "pwid")) return .PWID;
    if (std.ascii.eqlIgnoreCase(name, "psyc")) return .PSYC;
    if (std.ascii.eqlIgnoreCase(name, "qb")) return .QB;
    if (std.ascii.eqlIgnoreCase(name, "query")) return .Query;
    if (std.ascii.eqlIgnoreCase(name, "redis")) return .Redis;
    if (std.ascii.eqlIgnoreCase(name, "rediss")) return .RedisS;
    if (std.ascii.eqlIgnoreCase(name, "reload")) return .Reload;
    if (std.ascii.eqlIgnoreCase(name, "res")) return .Res;
    if (std.ascii.eqlIgnoreCase(name, "resource")) return .Resource;
    if (std.ascii.eqlIgnoreCase(name, "rmi")) return .RMI;
    if (std.ascii.eqlIgnoreCase(name, "rsync")) return .RSync;
    if (std.ascii.eqlIgnoreCase(name, "rtmfp")) return .RTMFP;
    if (std.ascii.eqlIgnoreCase(name, "rtmp")) return .RTMP;
    if (std.ascii.eqlIgnoreCase(name, "rtsp")) return .RTSP;
    if (std.ascii.eqlIgnoreCase(name, "rtsps")) return .RTSPS;
    if (std.ascii.eqlIgnoreCase(name, "rtspu")) return .RTSPU;
    if (std.ascii.eqlIgnoreCase(name, "secondlife")) return .SecondLife;
    if (std.ascii.eqlIgnoreCase(name, "service")) return .Service;
    if (std.ascii.eqlIgnoreCase(name, "session")) return .Session;
    if (std.ascii.eqlIgnoreCase(name, "sftp")) return .SFTP;
    if (std.ascii.eqlIgnoreCase(name, "sgn")) return .SGN;
    if (std.ascii.eqlIgnoreCase(name, "shttp")) return .SHTTP;
    if (std.ascii.eqlIgnoreCase(name, "sieve")) return .Sieve;
    if (std.ascii.eqlIgnoreCase(name, "sip")) return .SIP;
    if (std.ascii.eqlIgnoreCase(name, "sips")) return .SIPS;
    if (std.ascii.eqlIgnoreCase(name, "simpleledger")) return .SimpleLedger;
    if (std.ascii.eqlIgnoreCase(name, "skype")) return .Skype;
    if (std.ascii.eqlIgnoreCase(name, "smb")) return .SMB;
    if (std.ascii.eqlIgnoreCase(name, "sms")) return .SMS;
    if (std.ascii.eqlIgnoreCase(name, "smtp")) return .SMTP;
    if (std.ascii.eqlIgnoreCase(name, "snews")) return .SNews;
    if (std.ascii.eqlIgnoreCase(name, "snmp")) return .SNMP;
    if (std.ascii.eqlIgnoreCase(name, "soap.beep")) return .SOAPBEEP;
    if (std.ascii.eqlIgnoreCase(name, "soap.beeps")) return .SOAPBEEPS;
    if (std.ascii.eqlIgnoreCase(name, "soldat")) return .Soldat;
    if (std.ascii.eqlIgnoreCase(name, "spiffe")) return .SPIFFE;
    if (std.ascii.eqlIgnoreCase(name, "spotify")) return .Spotify;
    if (std.ascii.eqlIgnoreCase(name, "ssh")) return .SSH;
    if (std.ascii.eqlIgnoreCase(name, "steam")) return .Steam;
    if (std.ascii.eqlIgnoreCase(name, "stun")) return .STUN;
    if (std.ascii.eqlIgnoreCase(name, "stuns")) return .STUNS;
    if (std.ascii.eqlIgnoreCase(name, "submit")) return .Submit;
    if (std.ascii.eqlIgnoreCase(name, "svn")) return .SVN;
    if (std.ascii.eqlIgnoreCase(name, "tag")) return .Tag;
    if (std.ascii.eqlIgnoreCase(name, "teamspeak")) return .TeamSpeak;
    if (std.ascii.eqlIgnoreCase(name, "tel")) return .Tel;
    if (std.ascii.eqlIgnoreCase(name, "teliaeid")) return .TeliaEID;
    if (std.ascii.eqlIgnoreCase(name, "telnet")) return .Telnet;
    if (std.ascii.eqlIgnoreCase(name, "tftp")) return .TFTP;
    if (std.ascii.eqlIgnoreCase(name, "things")) return .Things;
    if (std.ascii.eqlIgnoreCase(name, "thismessage")) return .ThisMessage;
    if (std.ascii.eqlIgnoreCase(name, "tip")) return .TIP;
    if (std.ascii.eqlIgnoreCase(name, "tn3270")) return .TN3270;
    if (std.ascii.eqlIgnoreCase(name, "tool")) return .Tool;
    if (std.ascii.eqlIgnoreCase(name, "turn")) return .TURN;
    if (std.ascii.eqlIgnoreCase(name, "turns")) return .TURNS;
    if (std.ascii.eqlIgnoreCase(name, "tv")) return .TV;
    if (std.ascii.eqlIgnoreCase(name, "udp")) return .UDP;
    if (std.ascii.eqlIgnoreCase(name, "unreal")) return .Unreal;
    if (std.ascii.eqlIgnoreCase(name, "urn")) return .URN;
    if (std.ascii.eqlIgnoreCase(name, "ut2004")) return .UT2004;
    if (std.ascii.eqlIgnoreCase(name, "v-event")) return .VEvent;
    if (std.ascii.eqlIgnoreCase(name, "vemmi")) return .VEMMI;
    if (std.ascii.eqlIgnoreCase(name, "ventrilo")) return .Ventrilo;
    if (std.ascii.eqlIgnoreCase(name, "videotex")) return .Videotex;
    if (std.ascii.eqlIgnoreCase(name, "vnc")) return .VNC;
    if (std.ascii.eqlIgnoreCase(name, "view-source")) return .ViewSource;
    if (std.ascii.eqlIgnoreCase(name, "wais")) return .WAIS;
    if (std.ascii.eqlIgnoreCase(name, "webcal")) return .Webcal;
    if (std.ascii.eqlIgnoreCase(name, "wpid")) return .WPID;
    if (std.ascii.eqlIgnoreCase(name, "ws")) return .WS;
    if (std.ascii.eqlIgnoreCase(name, "wss")) return .WSS;
    if (std.ascii.eqlIgnoreCase(name, "wtai")) return .WTAI;
    if (std.ascii.eqlIgnoreCase(name, "wyciwyg")) return .WYCIWYG;
    if (std.ascii.eqlIgnoreCase(name, "xcon")) return .XCON;
    if (std.ascii.eqlIgnoreCase(name, "xcon-userid")) return .XCONUserID;
    if (std.ascii.eqlIgnoreCase(name, "xfire")) return .Xfire;
    if (std.ascii.eqlIgnoreCase(name, "xmlrpc.beep")) return .XMLRPCBEEP;
    if (std.ascii.eqlIgnoreCase(name, "xmlrpc.beeps")) return .XMLRPCBEEPS;
    if (std.ascii.eqlIgnoreCase(name, "xmpp")) return .XMPP;
    if (std.ascii.eqlIgnoreCase(name, "xri")) return .XRI;
    if (std.ascii.eqlIgnoreCase(name, "ymsgr")) return .YMSGR;
    if (std.ascii.eqlIgnoreCase(name, "z39.50")) return .Z3950;
    if (std.ascii.eqlIgnoreCase(name, "z39.50r")) return .Z3950R;
    if (std.ascii.eqlIgnoreCase(name, "z39.50s")) return .Z3950S;
    return null;
}
