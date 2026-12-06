// All 542 CLDR locales ported 1:1 from `num-format/src/locale.rs`.
// Contains `Locale` enum, `AVAILABLE_NAMES`, `localeName`, and `localeGrouping`.

import { Grouping } from "./grouping.cp";

/// Total number of supported CLDR locales.
pub const LOCALE_COUNT: usize = 542;

/// Canonical BCP-47 names of all 542 supported CLDR locales.
pub const AVAILABLE_NAMES: [542]string = [
    "af",
    "af-NA",
    "agq",
    "ak",
    "am",
    "ar",
    "ar-AE",
    "ar-BH",
    "ar-DJ",
    "ar-DZ",
    "ar-EG",
    "ar-EH",
    "ar-ER",
    "ar-IL",
    "ar-IQ",
    "ar-JO",
    "ar-KM",
    "ar-KW",
    "ar-LB",
    "ar-LY",
    "ar-MA",
    "ar-MR",
    "ar-OM",
    "ar-PS",
    "ar-QA",
    "ar-SA",
    "ar-SD",
    "ar-SO",
    "ar-SS",
    "ar-SY",
    "ar-TD",
    "ar-TN",
    "ar-YE",
    "as",
    "asa",
    "ast",
    "az",
    "az-Cyrl",
    "az-Latn",
    "bas",
    "be",
    "bem",
    "bez",
    "bg",
    "bm",
    "bn",
    "bn-IN",
    "bo",
    "bo-IN",
    "br",
    "brx",
    "bs",
    "bs-Cyrl",
    "bs-Latn",
    "ca",
    "ca-AD",
    "ca-ES-VALENCIA",
    "ca-FR",
    "ca-IT",
    "ccp",
    "ccp-IN",
    "ce",
    "ceb",
    "cgg",
    "chr",
    "ckb",
    "ckb-IR",
    "cs",
    "cu",
    "cy",
    "da",
    "da-GL",
    "dav",
    "de",
    "de-AT",
    "de-BE",
    "de-CH",
    "de-IT",
    "de-LI",
    "de-LU",
    "dje",
    "dsb",
    "dua",
    "dyo",
    "dz",
    "ebu",
    "ee",
    "ee-TG",
    "el",
    "el-CY",
    "en",
    "en-001",
    "en-150",
    "en-AE",
    "en-AG",
    "en-AI",
    "en-AS",
    "en-AT",
    "en-AU",
    "en-BB",
    "en-BE",
    "en-BI",
    "en-BM",
    "en-BS",
    "en-BW",
    "en-BZ",
    "en-CA",
    "en-CC",
    "en-CH",
    "en-CK",
    "en-CM",
    "en-CX",
    "en-CY",
    "en-DE",
    "en-DG",
    "en-DK",
    "en-DM",
    "en-ER",
    "en-FI",
    "en-FJ",
    "en-FK",
    "en-FM",
    "en-GB",
    "en-GD",
    "en-GG",
    "en-GH",
    "en-GI",
    "en-GM",
    "en-GU",
    "en-GY",
    "en-HK",
    "en-IE",
    "en-IL",
    "en-IM",
    "en-IN",
    "en-IO",
    "en-JE",
    "en-JM",
    "en-KE",
    "en-KI",
    "en-KN",
    "en-KY",
    "en-LC",
    "en-LR",
    "en-LS",
    "en-MG",
    "en-MH",
    "en-MO",
    "en-MP",
    "en-MS",
    "en-MT",
    "en-MU",
    "en-MW",
    "en-MY",
    "en-NA",
    "en-NF",
    "en-NG",
    "en-NL",
    "en-NR",
    "en-NU",
    "en-NZ",
    "en-PG",
    "en-PH",
    "en-PK",
    "en-PN",
    "en-PR",
    "en-PW",
    "en-RW",
    "en-SB",
    "en-SC",
    "en-SD",
    "en-SE",
    "en-SG",
    "en-SH",
    "en-SI",
    "en-SL",
    "en-SS",
    "en-SX",
    "en-SZ",
    "en-TC",
    "en-TK",
    "en-TO",
    "en-TT",
    "en-TV",
    "en-TZ",
    "en-UG",
    "en-UM",
    "en-US-POSIX",
    "en-VC",
    "en-VG",
    "en-VI",
    "en-VU",
    "en-WS",
    "en-ZA",
    "en-ZM",
    "en-ZW",
    "eo",
    "es",
    "es-419",
    "es-AR",
    "es-BO",
    "es-BR",
    "es-BZ",
    "es-CL",
    "es-CO",
    "es-CR",
    "es-CU",
    "es-DO",
    "es-EA",
    "es-EC",
    "es-GQ",
    "es-GT",
    "es-HN",
    "es-IC",
    "es-MX",
    "es-NI",
    "es-PA",
    "es-PE",
    "es-PH",
    "es-PR",
    "es-PY",
    "es-SV",
    "es-US",
    "es-UY",
    "es-VE",
    "et",
    "eu",
    "ewo",
    "fa",
    "fa-AF",
    "ff",
    "ff-Latn",
    "ff-Latn-BF",
    "ff-Latn-CM",
    "ff-Latn-GH",
    "ff-Latn-GM",
    "ff-Latn-GN",
    "ff-Latn-GW",
    "ff-Latn-LR",
    "ff-Latn-MR",
    "ff-Latn-NE",
    "ff-Latn-NG",
    "ff-Latn-SL",
    "fi",
    "fil",
    "fo",
    "fo-DK",
    "fr",
    "fr-BE",
    "fr-BF",
    "fr-BI",
    "fr-BJ",
    "fr-BL",
    "fr-CA",
    "fr-CD",
    "fr-CF",
    "fr-CG",
    "fr-CH",
    "fr-CI",
    "fr-CM",
    "fr-DJ",
    "fr-DZ",
    "fr-GA",
    "fr-GF",
    "fr-GN",
    "fr-GP",
    "fr-GQ",
    "fr-HT",
    "fr-KM",
    "fr-LU",
    "fr-MA",
    "fr-MC",
    "fr-MF",
    "fr-MG",
    "fr-ML",
    "fr-MQ",
    "fr-MR",
    "fr-MU",
    "fr-NC",
    "fr-NE",
    "fr-PF",
    "fr-PM",
    "fr-RE",
    "fr-RW",
    "fr-SC",
    "fr-SN",
    "fr-SY",
    "fr-TD",
    "fr-TG",
    "fr-TN",
    "fr-VU",
    "fr-WF",
    "fr-YT",
    "fur",
    "fy",
    "ga",
    "ga-GB",
    "gd",
    "gl",
    "gsw",
    "gsw-FR",
    "gsw-LI",
    "gu",
    "guz",
    "gv",
    "ha",
    "ha-GH",
    "ha-NE",
    "haw",
    "he",
    "hi",
    "hr",
    "hr-BA",
    "hsb",
    "hu",
    "hy",
    "ia",
    "id",
    "ig",
    "ii",
    "is",
    "it",
    "it-CH",
    "it-SM",
    "it-VA",
    "ja",
    "jgo",
    "jmc",
    "jv",
    "ka",
    "kab",
    "kam",
    "kde",
    "kea",
    "khq",
    "ki",
    "kk",
    "kkj",
    "kl",
    "kln",
    "km",
    "kn",
    "ko",
    "ko-KP",
    "kok",
    "ks",
    "ksb",
    "ksf",
    "ksh",
    "ku",
    "kw",
    "ky",
    "lag",
    "lb",
    "lg",
    "lkt",
    "ln",
    "ln-AO",
    "ln-CF",
    "ln-CG",
    "lo",
    "lrc",
    "lrc-IQ",
    "lt",
    "lu",
    "luo",
    "luy",
    "lv",
    "mas",
    "mas-TZ",
    "mer",
    "mfe",
    "mg",
    "mgh",
    "mgo",
    "mi",
    "mk",
    "ml",
    "mn",
    "mr",
    "ms",
    "ms-BN",
    "ms-SG",
    "mt",
    "mua",
    "my",
    "mzn",
    "naq",
    "nb",
    "nb-SJ",
    "nd",
    "nds",
    "nds-NL",
    "ne",
    "ne-IN",
    "nl",
    "nl-AW",
    "nl-BE",
    "nl-BQ",
    "nl-CW",
    "nl-SR",
    "nl-SX",
    "nmg",
    "nn",
    "nnh",
    "nus",
    "nyn",
    "om",
    "om-KE",
    "or",
    "os",
    "os-RU",
    "pa",
    "pa-Arab",
    "pa-Guru",
    "pl",
    "prg",
    "ps",
    "ps-PK",
    "pt",
    "pt-AO",
    "pt-CH",
    "pt-CV",
    "pt-GQ",
    "pt-GW",
    "pt-LU",
    "pt-MO",
    "pt-MZ",
    "pt-PT",
    "pt-ST",
    "pt-TL",
    "qu",
    "qu-BO",
    "qu-EC",
    "rm",
    "rn",
    "ro",
    "ro-MD",
    "rof",
    "root",
    "ru",
    "ru-BY",
    "ru-KG",
    "ru-KZ",
    "ru-MD",
    "ru-UA",
    "rw",
    "rwk",
    "sah",
    "saq",
    "sbp",
    "sd",
    "se",
    "se-FI",
    "se-SE",
    "seh",
    "ses",
    "sg",
    "shi",
    "shi-Latn",
    "shi-Tfng",
    "si",
    "sk",
    "sl",
    "smn",
    "sn",
    "so",
    "so-DJ",
    "so-ET",
    "so-KE",
    "sq",
    "sq-MK",
    "sq-XK",
    "sr",
    "sr-Cyrl",
    "sr-Cyrl-BA",
    "sr-Cyrl-ME",
    "sr-Cyrl-XK",
    "sr-Latn",
    "sr-Latn-BA",
    "sr-Latn-ME",
    "sr-Latn-XK",
    "sv",
    "sv-AX",
    "sv-FI",
    "sw",
    "sw-CD",
    "sw-KE",
    "sw-UG",
    "ta",
    "ta-LK",
    "ta-MY",
    "ta-SG",
    "te",
    "teo",
    "teo-KE",
    "tg",
    "th",
    "ti",
    "ti-ER",
    "tk",
    "to",
    "tr",
    "tr-CY",
    "tt",
    "twq",
    "tzm",
    "ug",
    "uk",
    "ur",
    "ur-IN",
    "uz",
    "uz-Arab",
    "uz-Cyrl",
    "uz-Latn",
    "vai",
    "vai-Latn",
    "vai-Vaii",
    "vi",
    "vo",
    "vun",
    "wae",
    "wo",
    "xh",
    "xog",
    "yav",
    "yi",
    "yo",
    "yo-BJ",
    "yue",
    "yue-Hans",
    "yue-Hant",
    "zgh",
    "zh",
    "zh-Hans",
    "zh-Hans-HK",
    "zh-Hans-MO",
    "zh-Hans-SG",
    "zh-Hant",
    "zh-Hant-HK",
    "zh-Hant-MO",
    "zu",
];

/// Enumeration of all 542 CLDR locales (mirrors `num_format::Locale`).
/// Note: `is` and `or` are suffixed as `is_` and `or_` (matching `as_`) to avoid keyword collisions.
pub enum Locale {
    af,
    af_NA,
    agq,
    ak,
    am,
    ar,
    ar_AE,
    ar_BH,
    ar_DJ,
    ar_DZ,
    ar_EG,
    ar_EH,
    ar_ER,
    ar_IL,
    ar_IQ,
    ar_JO,
    ar_KM,
    ar_KW,
    ar_LB,
    ar_LY,
    ar_MA,
    ar_MR,
    ar_OM,
    ar_PS,
    ar_QA,
    ar_SA,
    ar_SD,
    ar_SO,
    ar_SS,
    ar_SY,
    ar_TD,
    ar_TN,
    ar_YE,
    as_,
    asa,
    ast,
    az,
    az_Cyrl,
    az_Latn,
    bas,
    be,
    bem,
    bez,
    bg,
    bm,
    bn,
    bn_IN,
    bo,
    bo_IN,
    br,
    brx,
    bs,
    bs_Cyrl,
    bs_Latn,
    ca,
    ca_AD,
    ca_ES_VALENCIA,
    ca_FR,
    ca_IT,
    ccp,
    ccp_IN,
    ce,
    ceb,
    cgg,
    chr,
    ckb,
    ckb_IR,
    cs,
    cu,
    cy,
    da,
    da_GL,
    dav,
    de,
    de_AT,
    de_BE,
    de_CH,
    de_IT,
    de_LI,
    de_LU,
    dje,
    dsb,
    dua,
    dyo,
    dz,
    ebu,
    ee,
    ee_TG,
    el,
    el_CY,
    en,
    en_001,
    en_150,
    en_AE,
    en_AG,
    en_AI,
    en_AS,
    en_AT,
    en_AU,
    en_BB,
    en_BE,
    en_BI,
    en_BM,
    en_BS,
    en_BW,
    en_BZ,
    en_CA,
    en_CC,
    en_CH,
    en_CK,
    en_CM,
    en_CX,
    en_CY,
    en_DE,
    en_DG,
    en_DK,
    en_DM,
    en_ER,
    en_FI,
    en_FJ,
    en_FK,
    en_FM,
    en_GB,
    en_GD,
    en_GG,
    en_GH,
    en_GI,
    en_GM,
    en_GU,
    en_GY,
    en_HK,
    en_IE,
    en_IL,
    en_IM,
    en_IN,
    en_IO,
    en_JE,
    en_JM,
    en_KE,
    en_KI,
    en_KN,
    en_KY,
    en_LC,
    en_LR,
    en_LS,
    en_MG,
    en_MH,
    en_MO,
    en_MP,
    en_MS,
    en_MT,
    en_MU,
    en_MW,
    en_MY,
    en_NA,
    en_NF,
    en_NG,
    en_NL,
    en_NR,
    en_NU,
    en_NZ,
    en_PG,
    en_PH,
    en_PK,
    en_PN,
    en_PR,
    en_PW,
    en_RW,
    en_SB,
    en_SC,
    en_SD,
    en_SE,
    en_SG,
    en_SH,
    en_SI,
    en_SL,
    en_SS,
    en_SX,
    en_SZ,
    en_TC,
    en_TK,
    en_TO,
    en_TT,
    en_TV,
    en_TZ,
    en_UG,
    en_UM,
    en_US_POSIX,
    en_VC,
    en_VG,
    en_VI,
    en_VU,
    en_WS,
    en_ZA,
    en_ZM,
    en_ZW,
    eo,
    es,
    es_419,
    es_AR,
    es_BO,
    es_BR,
    es_BZ,
    es_CL,
    es_CO,
    es_CR,
    es_CU,
    es_DO,
    es_EA,
    es_EC,
    es_GQ,
    es_GT,
    es_HN,
    es_IC,
    es_MX,
    es_NI,
    es_PA,
    es_PE,
    es_PH,
    es_PR,
    es_PY,
    es_SV,
    es_US,
    es_UY,
    es_VE,
    et,
    eu,
    ewo,
    fa,
    fa_AF,
    ff,
    ff_Latn,
    ff_Latn_BF,
    ff_Latn_CM,
    ff_Latn_GH,
    ff_Latn_GM,
    ff_Latn_GN,
    ff_Latn_GW,
    ff_Latn_LR,
    ff_Latn_MR,
    ff_Latn_NE,
    ff_Latn_NG,
    ff_Latn_SL,
    fi,
    fil,
    fo,
    fo_DK,
    fr,
    fr_BE,
    fr_BF,
    fr_BI,
    fr_BJ,
    fr_BL,
    fr_CA,
    fr_CD,
    fr_CF,
    fr_CG,
    fr_CH,
    fr_CI,
    fr_CM,
    fr_DJ,
    fr_DZ,
    fr_GA,
    fr_GF,
    fr_GN,
    fr_GP,
    fr_GQ,
    fr_HT,
    fr_KM,
    fr_LU,
    fr_MA,
    fr_MC,
    fr_MF,
    fr_MG,
    fr_ML,
    fr_MQ,
    fr_MR,
    fr_MU,
    fr_NC,
    fr_NE,
    fr_PF,
    fr_PM,
    fr_RE,
    fr_RW,
    fr_SC,
    fr_SN,
    fr_SY,
    fr_TD,
    fr_TG,
    fr_TN,
    fr_VU,
    fr_WF,
    fr_YT,
    fur,
    fy,
    ga,
    ga_GB,
    gd,
    gl,
    gsw,
    gsw_FR,
    gsw_LI,
    gu,
    guz,
    gv,
    ha,
    ha_GH,
    ha_NE,
    haw,
    he,
    hi,
    hr,
    hr_BA,
    hsb,
    hu,
    hy,
    ia,
    id,
    ig,
    ii,
    is_,
    it,
    it_CH,
    it_SM,
    it_VA,
    ja,
    jgo,
    jmc,
    jv,
    ka,
    kab,
    kam,
    kde,
    kea,
    khq,
    ki,
    kk,
    kkj,
    kl,
    kln,
    km,
    kn,
    ko,
    ko_KP,
    kok,
    ks,
    ksb,
    ksf,
    ksh,
    ku,
    kw,
    ky,
    lag,
    lb,
    lg,
    lkt,
    ln,
    ln_AO,
    ln_CF,
    ln_CG,
    lo,
    lrc,
    lrc_IQ,
    lt,
    lu,
    luo,
    luy,
    lv,
    mas,
    mas_TZ,
    mer,
    mfe,
    mg,
    mgh,
    mgo,
    mi,
    mk,
    ml,
    mn,
    mr,
    ms,
    ms_BN,
    ms_SG,
    mt,
    mua,
    my,
    mzn,
    naq,
    nb,
    nb_SJ,
    nd,
    nds,
    nds_NL,
    ne,
    ne_IN,
    nl,
    nl_AW,
    nl_BE,
    nl_BQ,
    nl_CW,
    nl_SR,
    nl_SX,
    nmg,
    nn,
    nnh,
    nus,
    nyn,
    om,
    om_KE,
    or_,
    os,
    os_RU,
    pa,
    pa_Arab,
    pa_Guru,
    pl,
    prg,
    ps,
    ps_PK,
    pt,
    pt_AO,
    pt_CH,
    pt_CV,
    pt_GQ,
    pt_GW,
    pt_LU,
    pt_MO,
    pt_MZ,
    pt_PT,
    pt_ST,
    pt_TL,
    qu,
    qu_BO,
    qu_EC,
    rm,
    rn,
    ro,
    ro_MD,
    rof,
    root,
    ru,
    ru_BY,
    ru_KG,
    ru_KZ,
    ru_MD,
    ru_UA,
    rw,
    rwk,
    sah,
    saq,
    sbp,
    sd,
    se,
    se_FI,
    se_SE,
    seh,
    ses,
    sg,
    shi,
    shi_Latn,
    shi_Tfng,
    si,
    sk,
    sl,
    smn,
    sn,
    so,
    so_DJ,
    so_ET,
    so_KE,
    sq,
    sq_MK,
    sq_XK,
    sr,
    sr_Cyrl,
    sr_Cyrl_BA,
    sr_Cyrl_ME,
    sr_Cyrl_XK,
    sr_Latn,
    sr_Latn_BA,
    sr_Latn_ME,
    sr_Latn_XK,
    sv,
    sv_AX,
    sv_FI,
    sw,
    sw_CD,
    sw_KE,
    sw_UG,
    ta,
    ta_LK,
    ta_MY,
    ta_SG,
    te,
    teo,
    teo_KE,
    tg,
    th,
    ti,
    ti_ER,
    tk,
    to,
    tr,
    tr_CY,
    tt,
    twq,
    tzm,
    ug,
    uk,
    ur,
    ur_IN,
    uz,
    uz_Arab,
    uz_Cyrl,
    uz_Latn,
    vai,
    vai_Latn,
    vai_Vaii,
    vi,
    vo,
    vun,
    wae,
    wo,
    xh,
    xog,
    yav,
    yi,
    yo,
    yo_BJ,
    yue,
    yue_Hans,
    yue_Hant,
    zgh,
    zh,
    zh_Hans,
    zh_Hans_HK,
    zh_Hans_MO,
    zh_Hans_SG,
    zh_Hant,
    zh_Hant_HK,
    zh_Hant_MO,
    zu,
}

/// Returns the canonical BCP-47 locale name for `loc`.
pub fn localeName(loc: Locale): []const u8 {
    match (loc) {
        Locale.af => { return "af"; }
        Locale.af_NA => { return "af-NA"; }
        Locale.agq => { return "agq"; }
        Locale.ak => { return "ak"; }
        Locale.am => { return "am"; }
        Locale.ar => { return "ar"; }
        Locale.ar_AE => { return "ar-AE"; }
        Locale.ar_BH => { return "ar-BH"; }
        Locale.ar_DJ => { return "ar-DJ"; }
        Locale.ar_DZ => { return "ar-DZ"; }
        Locale.ar_EG => { return "ar-EG"; }
        Locale.ar_EH => { return "ar-EH"; }
        Locale.ar_ER => { return "ar-ER"; }
        Locale.ar_IL => { return "ar-IL"; }
        Locale.ar_IQ => { return "ar-IQ"; }
        Locale.ar_JO => { return "ar-JO"; }
        Locale.ar_KM => { return "ar-KM"; }
        Locale.ar_KW => { return "ar-KW"; }
        Locale.ar_LB => { return "ar-LB"; }
        Locale.ar_LY => { return "ar-LY"; }
        Locale.ar_MA => { return "ar-MA"; }
        Locale.ar_MR => { return "ar-MR"; }
        Locale.ar_OM => { return "ar-OM"; }
        Locale.ar_PS => { return "ar-PS"; }
        Locale.ar_QA => { return "ar-QA"; }
        Locale.ar_SA => { return "ar-SA"; }
        Locale.ar_SD => { return "ar-SD"; }
        Locale.ar_SO => { return "ar-SO"; }
        Locale.ar_SS => { return "ar-SS"; }
        Locale.ar_SY => { return "ar-SY"; }
        Locale.ar_TD => { return "ar-TD"; }
        Locale.ar_TN => { return "ar-TN"; }
        Locale.ar_YE => { return "ar-YE"; }
        Locale.as_ => { return "as"; }
        Locale.asa => { return "asa"; }
        Locale.ast => { return "ast"; }
        Locale.az => { return "az"; }
        Locale.az_Cyrl => { return "az-Cyrl"; }
        Locale.az_Latn => { return "az-Latn"; }
        Locale.bas => { return "bas"; }
        Locale.be => { return "be"; }
        Locale.bem => { return "bem"; }
        Locale.bez => { return "bez"; }
        Locale.bg => { return "bg"; }
        Locale.bm => { return "bm"; }
        Locale.bn => { return "bn"; }
        Locale.bn_IN => { return "bn-IN"; }
        Locale.bo => { return "bo"; }
        Locale.bo_IN => { return "bo-IN"; }
        Locale.br => { return "br"; }
        Locale.brx => { return "brx"; }
        Locale.bs => { return "bs"; }
        Locale.bs_Cyrl => { return "bs-Cyrl"; }
        Locale.bs_Latn => { return "bs-Latn"; }
        Locale.ca => { return "ca"; }
        Locale.ca_AD => { return "ca-AD"; }
        Locale.ca_ES_VALENCIA => { return "ca-ES-VALENCIA"; }
        Locale.ca_FR => { return "ca-FR"; }
        Locale.ca_IT => { return "ca-IT"; }
        Locale.ccp => { return "ccp"; }
        Locale.ccp_IN => { return "ccp-IN"; }
        Locale.ce => { return "ce"; }
        Locale.ceb => { return "ceb"; }
        Locale.cgg => { return "cgg"; }
        Locale.chr => { return "chr"; }
        Locale.ckb => { return "ckb"; }
        Locale.ckb_IR => { return "ckb-IR"; }
        Locale.cs => { return "cs"; }
        Locale.cu => { return "cu"; }
        Locale.cy => { return "cy"; }
        Locale.da => { return "da"; }
        Locale.da_GL => { return "da-GL"; }
        Locale.dav => { return "dav"; }
        Locale.de => { return "de"; }
        Locale.de_AT => { return "de-AT"; }
        Locale.de_BE => { return "de-BE"; }
        Locale.de_CH => { return "de-CH"; }
        Locale.de_IT => { return "de-IT"; }
        Locale.de_LI => { return "de-LI"; }
        Locale.de_LU => { return "de-LU"; }
        Locale.dje => { return "dje"; }
        Locale.dsb => { return "dsb"; }
        Locale.dua => { return "dua"; }
        Locale.dyo => { return "dyo"; }
        Locale.dz => { return "dz"; }
        Locale.ebu => { return "ebu"; }
        Locale.ee => { return "ee"; }
        Locale.ee_TG => { return "ee-TG"; }
        Locale.el => { return "el"; }
        Locale.el_CY => { return "el-CY"; }
        Locale.en => { return "en"; }
        Locale.en_001 => { return "en-001"; }
        Locale.en_150 => { return "en-150"; }
        Locale.en_AE => { return "en-AE"; }
        Locale.en_AG => { return "en-AG"; }
        Locale.en_AI => { return "en-AI"; }
        Locale.en_AS => { return "en-AS"; }
        Locale.en_AT => { return "en-AT"; }
        Locale.en_AU => { return "en-AU"; }
        Locale.en_BB => { return "en-BB"; }
        Locale.en_BE => { return "en-BE"; }
        Locale.en_BI => { return "en-BI"; }
        Locale.en_BM => { return "en-BM"; }
        Locale.en_BS => { return "en-BS"; }
        Locale.en_BW => { return "en-BW"; }
        Locale.en_BZ => { return "en-BZ"; }
        Locale.en_CA => { return "en-CA"; }
        Locale.en_CC => { return "en-CC"; }
        Locale.en_CH => { return "en-CH"; }
        Locale.en_CK => { return "en-CK"; }
        Locale.en_CM => { return "en-CM"; }
        Locale.en_CX => { return "en-CX"; }
        Locale.en_CY => { return "en-CY"; }
        Locale.en_DE => { return "en-DE"; }
        Locale.en_DG => { return "en-DG"; }
        Locale.en_DK => { return "en-DK"; }
        Locale.en_DM => { return "en-DM"; }
        Locale.en_ER => { return "en-ER"; }
        Locale.en_FI => { return "en-FI"; }
        Locale.en_FJ => { return "en-FJ"; }
        Locale.en_FK => { return "en-FK"; }
        Locale.en_FM => { return "en-FM"; }
        Locale.en_GB => { return "en-GB"; }
        Locale.en_GD => { return "en-GD"; }
        Locale.en_GG => { return "en-GG"; }
        Locale.en_GH => { return "en-GH"; }
        Locale.en_GI => { return "en-GI"; }
        Locale.en_GM => { return "en-GM"; }
        Locale.en_GU => { return "en-GU"; }
        Locale.en_GY => { return "en-GY"; }
        Locale.en_HK => { return "en-HK"; }
        Locale.en_IE => { return "en-IE"; }
        Locale.en_IL => { return "en-IL"; }
        Locale.en_IM => { return "en-IM"; }
        Locale.en_IN => { return "en-IN"; }
        Locale.en_IO => { return "en-IO"; }
        Locale.en_JE => { return "en-JE"; }
        Locale.en_JM => { return "en-JM"; }
        Locale.en_KE => { return "en-KE"; }
        Locale.en_KI => { return "en-KI"; }
        Locale.en_KN => { return "en-KN"; }
        Locale.en_KY => { return "en-KY"; }
        Locale.en_LC => { return "en-LC"; }
        Locale.en_LR => { return "en-LR"; }
        Locale.en_LS => { return "en-LS"; }
        Locale.en_MG => { return "en-MG"; }
        Locale.en_MH => { return "en-MH"; }
        Locale.en_MO => { return "en-MO"; }
        Locale.en_MP => { return "en-MP"; }
        Locale.en_MS => { return "en-MS"; }
        Locale.en_MT => { return "en-MT"; }
        Locale.en_MU => { return "en-MU"; }
        Locale.en_MW => { return "en-MW"; }
        Locale.en_MY => { return "en-MY"; }
        Locale.en_NA => { return "en-NA"; }
        Locale.en_NF => { return "en-NF"; }
        Locale.en_NG => { return "en-NG"; }
        Locale.en_NL => { return "en-NL"; }
        Locale.en_NR => { return "en-NR"; }
        Locale.en_NU => { return "en-NU"; }
        Locale.en_NZ => { return "en-NZ"; }
        Locale.en_PG => { return "en-PG"; }
        Locale.en_PH => { return "en-PH"; }
        Locale.en_PK => { return "en-PK"; }
        Locale.en_PN => { return "en-PN"; }
        Locale.en_PR => { return "en-PR"; }
        Locale.en_PW => { return "en-PW"; }
        Locale.en_RW => { return "en-RW"; }
        Locale.en_SB => { return "en-SB"; }
        Locale.en_SC => { return "en-SC"; }
        Locale.en_SD => { return "en-SD"; }
        Locale.en_SE => { return "en-SE"; }
        Locale.en_SG => { return "en-SG"; }
        Locale.en_SH => { return "en-SH"; }
        Locale.en_SI => { return "en-SI"; }
        Locale.en_SL => { return "en-SL"; }
        Locale.en_SS => { return "en-SS"; }
        Locale.en_SX => { return "en-SX"; }
        Locale.en_SZ => { return "en-SZ"; }
        Locale.en_TC => { return "en-TC"; }
        Locale.en_TK => { return "en-TK"; }
        Locale.en_TO => { return "en-TO"; }
        Locale.en_TT => { return "en-TT"; }
        Locale.en_TV => { return "en-TV"; }
        Locale.en_TZ => { return "en-TZ"; }
        Locale.en_UG => { return "en-UG"; }
        Locale.en_UM => { return "en-UM"; }
        Locale.en_US_POSIX => { return "en-US-POSIX"; }
        Locale.en_VC => { return "en-VC"; }
        Locale.en_VG => { return "en-VG"; }
        Locale.en_VI => { return "en-VI"; }
        Locale.en_VU => { return "en-VU"; }
        Locale.en_WS => { return "en-WS"; }
        Locale.en_ZA => { return "en-ZA"; }
        Locale.en_ZM => { return "en-ZM"; }
        Locale.en_ZW => { return "en-ZW"; }
        Locale.eo => { return "eo"; }
        Locale.es => { return "es"; }
        Locale.es_419 => { return "es-419"; }
        Locale.es_AR => { return "es-AR"; }
        Locale.es_BO => { return "es-BO"; }
        Locale.es_BR => { return "es-BR"; }
        Locale.es_BZ => { return "es-BZ"; }
        Locale.es_CL => { return "es-CL"; }
        Locale.es_CO => { return "es-CO"; }
        Locale.es_CR => { return "es-CR"; }
        Locale.es_CU => { return "es-CU"; }
        Locale.es_DO => { return "es-DO"; }
        Locale.es_EA => { return "es-EA"; }
        Locale.es_EC => { return "es-EC"; }
        Locale.es_GQ => { return "es-GQ"; }
        Locale.es_GT => { return "es-GT"; }
        Locale.es_HN => { return "es-HN"; }
        Locale.es_IC => { return "es-IC"; }
        Locale.es_MX => { return "es-MX"; }
        Locale.es_NI => { return "es-NI"; }
        Locale.es_PA => { return "es-PA"; }
        Locale.es_PE => { return "es-PE"; }
        Locale.es_PH => { return "es-PH"; }
        Locale.es_PR => { return "es-PR"; }
        Locale.es_PY => { return "es-PY"; }
        Locale.es_SV => { return "es-SV"; }
        Locale.es_US => { return "es-US"; }
        Locale.es_UY => { return "es-UY"; }
        Locale.es_VE => { return "es-VE"; }
        Locale.et => { return "et"; }
        Locale.eu => { return "eu"; }
        Locale.ewo => { return "ewo"; }
        Locale.fa => { return "fa"; }
        Locale.fa_AF => { return "fa-AF"; }
        Locale.ff => { return "ff"; }
        Locale.ff_Latn => { return "ff-Latn"; }
        Locale.ff_Latn_BF => { return "ff-Latn-BF"; }
        Locale.ff_Latn_CM => { return "ff-Latn-CM"; }
        Locale.ff_Latn_GH => { return "ff-Latn-GH"; }
        Locale.ff_Latn_GM => { return "ff-Latn-GM"; }
        Locale.ff_Latn_GN => { return "ff-Latn-GN"; }
        Locale.ff_Latn_GW => { return "ff-Latn-GW"; }
        Locale.ff_Latn_LR => { return "ff-Latn-LR"; }
        Locale.ff_Latn_MR => { return "ff-Latn-MR"; }
        Locale.ff_Latn_NE => { return "ff-Latn-NE"; }
        Locale.ff_Latn_NG => { return "ff-Latn-NG"; }
        Locale.ff_Latn_SL => { return "ff-Latn-SL"; }
        Locale.fi => { return "fi"; }
        Locale.fil => { return "fil"; }
        Locale.fo => { return "fo"; }
        Locale.fo_DK => { return "fo-DK"; }
        Locale.fr => { return "fr"; }
        Locale.fr_BE => { return "fr-BE"; }
        Locale.fr_BF => { return "fr-BF"; }
        Locale.fr_BI => { return "fr-BI"; }
        Locale.fr_BJ => { return "fr-BJ"; }
        Locale.fr_BL => { return "fr-BL"; }
        Locale.fr_CA => { return "fr-CA"; }
        Locale.fr_CD => { return "fr-CD"; }
        Locale.fr_CF => { return "fr-CF"; }
        Locale.fr_CG => { return "fr-CG"; }
        Locale.fr_CH => { return "fr-CH"; }
        Locale.fr_CI => { return "fr-CI"; }
        Locale.fr_CM => { return "fr-CM"; }
        Locale.fr_DJ => { return "fr-DJ"; }
        Locale.fr_DZ => { return "fr-DZ"; }
        Locale.fr_GA => { return "fr-GA"; }
        Locale.fr_GF => { return "fr-GF"; }
        Locale.fr_GN => { return "fr-GN"; }
        Locale.fr_GP => { return "fr-GP"; }
        Locale.fr_GQ => { return "fr-GQ"; }
        Locale.fr_HT => { return "fr-HT"; }
        Locale.fr_KM => { return "fr-KM"; }
        Locale.fr_LU => { return "fr-LU"; }
        Locale.fr_MA => { return "fr-MA"; }
        Locale.fr_MC => { return "fr-MC"; }
        Locale.fr_MF => { return "fr-MF"; }
        Locale.fr_MG => { return "fr-MG"; }
        Locale.fr_ML => { return "fr-ML"; }
        Locale.fr_MQ => { return "fr-MQ"; }
        Locale.fr_MR => { return "fr-MR"; }
        Locale.fr_MU => { return "fr-MU"; }
        Locale.fr_NC => { return "fr-NC"; }
        Locale.fr_NE => { return "fr-NE"; }
        Locale.fr_PF => { return "fr-PF"; }
        Locale.fr_PM => { return "fr-PM"; }
        Locale.fr_RE => { return "fr-RE"; }
        Locale.fr_RW => { return "fr-RW"; }
        Locale.fr_SC => { return "fr-SC"; }
        Locale.fr_SN => { return "fr-SN"; }
        Locale.fr_SY => { return "fr-SY"; }
        Locale.fr_TD => { return "fr-TD"; }
        Locale.fr_TG => { return "fr-TG"; }
        Locale.fr_TN => { return "fr-TN"; }
        Locale.fr_VU => { return "fr-VU"; }
        Locale.fr_WF => { return "fr-WF"; }
        Locale.fr_YT => { return "fr-YT"; }
        Locale.fur => { return "fur"; }
        Locale.fy => { return "fy"; }
        Locale.ga => { return "ga"; }
        Locale.ga_GB => { return "ga-GB"; }
        Locale.gd => { return "gd"; }
        Locale.gl => { return "gl"; }
        Locale.gsw => { return "gsw"; }
        Locale.gsw_FR => { return "gsw-FR"; }
        Locale.gsw_LI => { return "gsw-LI"; }
        Locale.gu => { return "gu"; }
        Locale.guz => { return "guz"; }
        Locale.gv => { return "gv"; }
        Locale.ha => { return "ha"; }
        Locale.ha_GH => { return "ha-GH"; }
        Locale.ha_NE => { return "ha-NE"; }
        Locale.haw => { return "haw"; }
        Locale.he => { return "he"; }
        Locale.hi => { return "hi"; }
        Locale.hr => { return "hr"; }
        Locale.hr_BA => { return "hr-BA"; }
        Locale.hsb => { return "hsb"; }
        Locale.hu => { return "hu"; }
        Locale.hy => { return "hy"; }
        Locale.ia => { return "ia"; }
        Locale.id => { return "id"; }
        Locale.ig => { return "ig"; }
        Locale.ii => { return "ii"; }
        Locale.is_ => { return "is"; }
        Locale.it => { return "it"; }
        Locale.it_CH => { return "it-CH"; }
        Locale.it_SM => { return "it-SM"; }
        Locale.it_VA => { return "it-VA"; }
        Locale.ja => { return "ja"; }
        Locale.jgo => { return "jgo"; }
        Locale.jmc => { return "jmc"; }
        Locale.jv => { return "jv"; }
        Locale.ka => { return "ka"; }
        Locale.kab => { return "kab"; }
        Locale.kam => { return "kam"; }
        Locale.kde => { return "kde"; }
        Locale.kea => { return "kea"; }
        Locale.khq => { return "khq"; }
        Locale.ki => { return "ki"; }
        Locale.kk => { return "kk"; }
        Locale.kkj => { return "kkj"; }
        Locale.kl => { return "kl"; }
        Locale.kln => { return "kln"; }
        Locale.km => { return "km"; }
        Locale.kn => { return "kn"; }
        Locale.ko => { return "ko"; }
        Locale.ko_KP => { return "ko-KP"; }
        Locale.kok => { return "kok"; }
        Locale.ks => { return "ks"; }
        Locale.ksb => { return "ksb"; }
        Locale.ksf => { return "ksf"; }
        Locale.ksh => { return "ksh"; }
        Locale.ku => { return "ku"; }
        Locale.kw => { return "kw"; }
        Locale.ky => { return "ky"; }
        Locale.lag => { return "lag"; }
        Locale.lb => { return "lb"; }
        Locale.lg => { return "lg"; }
        Locale.lkt => { return "lkt"; }
        Locale.ln => { return "ln"; }
        Locale.ln_AO => { return "ln-AO"; }
        Locale.ln_CF => { return "ln-CF"; }
        Locale.ln_CG => { return "ln-CG"; }
        Locale.lo => { return "lo"; }
        Locale.lrc => { return "lrc"; }
        Locale.lrc_IQ => { return "lrc-IQ"; }
        Locale.lt => { return "lt"; }
        Locale.lu => { return "lu"; }
        Locale.luo => { return "luo"; }
        Locale.luy => { return "luy"; }
        Locale.lv => { return "lv"; }
        Locale.mas => { return "mas"; }
        Locale.mas_TZ => { return "mas-TZ"; }
        Locale.mer => { return "mer"; }
        Locale.mfe => { return "mfe"; }
        Locale.mg => { return "mg"; }
        Locale.mgh => { return "mgh"; }
        Locale.mgo => { return "mgo"; }
        Locale.mi => { return "mi"; }
        Locale.mk => { return "mk"; }
        Locale.ml => { return "ml"; }
        Locale.mn => { return "mn"; }
        Locale.mr => { return "mr"; }
        Locale.ms => { return "ms"; }
        Locale.ms_BN => { return "ms-BN"; }
        Locale.ms_SG => { return "ms-SG"; }
        Locale.mt => { return "mt"; }
        Locale.mua => { return "mua"; }
        Locale.my => { return "my"; }
        Locale.mzn => { return "mzn"; }
        Locale.naq => { return "naq"; }
        Locale.nb => { return "nb"; }
        Locale.nb_SJ => { return "nb-SJ"; }
        Locale.nd => { return "nd"; }
        Locale.nds => { return "nds"; }
        Locale.nds_NL => { return "nds-NL"; }
        Locale.ne => { return "ne"; }
        Locale.ne_IN => { return "ne-IN"; }
        Locale.nl => { return "nl"; }
        Locale.nl_AW => { return "nl-AW"; }
        Locale.nl_BE => { return "nl-BE"; }
        Locale.nl_BQ => { return "nl-BQ"; }
        Locale.nl_CW => { return "nl-CW"; }
        Locale.nl_SR => { return "nl-SR"; }
        Locale.nl_SX => { return "nl-SX"; }
        Locale.nmg => { return "nmg"; }
        Locale.nn => { return "nn"; }
        Locale.nnh => { return "nnh"; }
        Locale.nus => { return "nus"; }
        Locale.nyn => { return "nyn"; }
        Locale.om => { return "om"; }
        Locale.om_KE => { return "om-KE"; }
        Locale.or_ => { return "or"; }
        Locale.os => { return "os"; }
        Locale.os_RU => { return "os-RU"; }
        Locale.pa => { return "pa"; }
        Locale.pa_Arab => { return "pa-Arab"; }
        Locale.pa_Guru => { return "pa-Guru"; }
        Locale.pl => { return "pl"; }
        Locale.prg => { return "prg"; }
        Locale.ps => { return "ps"; }
        Locale.ps_PK => { return "ps-PK"; }
        Locale.pt => { return "pt"; }
        Locale.pt_AO => { return "pt-AO"; }
        Locale.pt_CH => { return "pt-CH"; }
        Locale.pt_CV => { return "pt-CV"; }
        Locale.pt_GQ => { return "pt-GQ"; }
        Locale.pt_GW => { return "pt-GW"; }
        Locale.pt_LU => { return "pt-LU"; }
        Locale.pt_MO => { return "pt-MO"; }
        Locale.pt_MZ => { return "pt-MZ"; }
        Locale.pt_PT => { return "pt-PT"; }
        Locale.pt_ST => { return "pt-ST"; }
        Locale.pt_TL => { return "pt-TL"; }
        Locale.qu => { return "qu"; }
        Locale.qu_BO => { return "qu-BO"; }
        Locale.qu_EC => { return "qu-EC"; }
        Locale.rm => { return "rm"; }
        Locale.rn => { return "rn"; }
        Locale.ro => { return "ro"; }
        Locale.ro_MD => { return "ro-MD"; }
        Locale.rof => { return "rof"; }
        Locale.root => { return "root"; }
        Locale.ru => { return "ru"; }
        Locale.ru_BY => { return "ru-BY"; }
        Locale.ru_KG => { return "ru-KG"; }
        Locale.ru_KZ => { return "ru-KZ"; }
        Locale.ru_MD => { return "ru-MD"; }
        Locale.ru_UA => { return "ru-UA"; }
        Locale.rw => { return "rw"; }
        Locale.rwk => { return "rwk"; }
        Locale.sah => { return "sah"; }
        Locale.saq => { return "saq"; }
        Locale.sbp => { return "sbp"; }
        Locale.sd => { return "sd"; }
        Locale.se => { return "se"; }
        Locale.se_FI => { return "se-FI"; }
        Locale.se_SE => { return "se-SE"; }
        Locale.seh => { return "seh"; }
        Locale.ses => { return "ses"; }
        Locale.sg => { return "sg"; }
        Locale.shi => { return "shi"; }
        Locale.shi_Latn => { return "shi-Latn"; }
        Locale.shi_Tfng => { return "shi-Tfng"; }
        Locale.si => { return "si"; }
        Locale.sk => { return "sk"; }
        Locale.sl => { return "sl"; }
        Locale.smn => { return "smn"; }
        Locale.sn => { return "sn"; }
        Locale.so => { return "so"; }
        Locale.so_DJ => { return "so-DJ"; }
        Locale.so_ET => { return "so-ET"; }
        Locale.so_KE => { return "so-KE"; }
        Locale.sq => { return "sq"; }
        Locale.sq_MK => { return "sq-MK"; }
        Locale.sq_XK => { return "sq-XK"; }
        Locale.sr => { return "sr"; }
        Locale.sr_Cyrl => { return "sr-Cyrl"; }
        Locale.sr_Cyrl_BA => { return "sr-Cyrl-BA"; }
        Locale.sr_Cyrl_ME => { return "sr-Cyrl-ME"; }
        Locale.sr_Cyrl_XK => { return "sr-Cyrl-XK"; }
        Locale.sr_Latn => { return "sr-Latn"; }
        Locale.sr_Latn_BA => { return "sr-Latn-BA"; }
        Locale.sr_Latn_ME => { return "sr-Latn-ME"; }
        Locale.sr_Latn_XK => { return "sr-Latn-XK"; }
        Locale.sv => { return "sv"; }
        Locale.sv_AX => { return "sv-AX"; }
        Locale.sv_FI => { return "sv-FI"; }
        Locale.sw => { return "sw"; }
        Locale.sw_CD => { return "sw-CD"; }
        Locale.sw_KE => { return "sw-KE"; }
        Locale.sw_UG => { return "sw-UG"; }
        Locale.ta => { return "ta"; }
        Locale.ta_LK => { return "ta-LK"; }
        Locale.ta_MY => { return "ta-MY"; }
        Locale.ta_SG => { return "ta-SG"; }
        Locale.te => { return "te"; }
        Locale.teo => { return "teo"; }
        Locale.teo_KE => { return "teo-KE"; }
        Locale.tg => { return "tg"; }
        Locale.th => { return "th"; }
        Locale.ti => { return "ti"; }
        Locale.ti_ER => { return "ti-ER"; }
        Locale.tk => { return "tk"; }
        Locale.to => { return "to"; }
        Locale.tr => { return "tr"; }
        Locale.tr_CY => { return "tr-CY"; }
        Locale.tt => { return "tt"; }
        Locale.twq => { return "twq"; }
        Locale.tzm => { return "tzm"; }
        Locale.ug => { return "ug"; }
        Locale.uk => { return "uk"; }
        Locale.ur => { return "ur"; }
        Locale.ur_IN => { return "ur-IN"; }
        Locale.uz => { return "uz"; }
        Locale.uz_Arab => { return "uz-Arab"; }
        Locale.uz_Cyrl => { return "uz-Cyrl"; }
        Locale.uz_Latn => { return "uz-Latn"; }
        Locale.vai => { return "vai"; }
        Locale.vai_Latn => { return "vai-Latn"; }
        Locale.vai_Vaii => { return "vai-Vaii"; }
        Locale.vi => { return "vi"; }
        Locale.vo => { return "vo"; }
        Locale.vun => { return "vun"; }
        Locale.wae => { return "wae"; }
        Locale.wo => { return "wo"; }
        Locale.xh => { return "xh"; }
        Locale.xog => { return "xog"; }
        Locale.yav => { return "yav"; }
        Locale.yi => { return "yi"; }
        Locale.yo => { return "yo"; }
        Locale.yo_BJ => { return "yo-BJ"; }
        Locale.yue => { return "yue"; }
        Locale.yue_Hans => { return "yue-Hans"; }
        Locale.yue_Hant => { return "yue-Hant"; }
        Locale.zgh => { return "zgh"; }
        Locale.zh => { return "zh"; }
        Locale.zh_Hans => { return "zh-Hans"; }
        Locale.zh_Hans_HK => { return "zh-Hans-HK"; }
        Locale.zh_Hans_MO => { return "zh-Hans-MO"; }
        Locale.zh_Hans_SG => { return "zh-Hans-SG"; }
        Locale.zh_Hant => { return "zh-Hant"; }
        Locale.zh_Hant_HK => { return "zh-Hant-HK"; }
        Locale.zh_Hant_MO => { return "zh-Hant-MO"; }
        Locale.zu => { return "zu"; }
    }
    return "en";
}

/// Returns the `Grouping` rule for `loc`.
pub fn localeGrouping(loc: Locale): Grouping {
    match (loc) {
        Locale.af => { return Grouping.Standard; }
        Locale.af_NA => { return Grouping.Standard; }
        Locale.agq => { return Grouping.Standard; }
        Locale.ak => { return Grouping.Standard; }
        Locale.am => { return Grouping.Standard; }
        Locale.ar => { return Grouping.Standard; }
        Locale.ar_AE => { return Grouping.Standard; }
        Locale.ar_BH => { return Grouping.Standard; }
        Locale.ar_DJ => { return Grouping.Standard; }
        Locale.ar_DZ => { return Grouping.Standard; }
        Locale.ar_EG => { return Grouping.Standard; }
        Locale.ar_EH => { return Grouping.Standard; }
        Locale.ar_ER => { return Grouping.Standard; }
        Locale.ar_IL => { return Grouping.Standard; }
        Locale.ar_IQ => { return Grouping.Standard; }
        Locale.ar_JO => { return Grouping.Standard; }
        Locale.ar_KM => { return Grouping.Standard; }
        Locale.ar_KW => { return Grouping.Standard; }
        Locale.ar_LB => { return Grouping.Standard; }
        Locale.ar_LY => { return Grouping.Standard; }
        Locale.ar_MA => { return Grouping.Standard; }
        Locale.ar_MR => { return Grouping.Standard; }
        Locale.ar_OM => { return Grouping.Standard; }
        Locale.ar_PS => { return Grouping.Standard; }
        Locale.ar_QA => { return Grouping.Standard; }
        Locale.ar_SA => { return Grouping.Standard; }
        Locale.ar_SD => { return Grouping.Standard; }
        Locale.ar_SO => { return Grouping.Standard; }
        Locale.ar_SS => { return Grouping.Standard; }
        Locale.ar_SY => { return Grouping.Standard; }
        Locale.ar_TD => { return Grouping.Standard; }
        Locale.ar_TN => { return Grouping.Standard; }
        Locale.ar_YE => { return Grouping.Standard; }
        Locale.as_ => { return Grouping.Indian; }
        Locale.asa => { return Grouping.Standard; }
        Locale.ast => { return Grouping.Standard; }
        Locale.az => { return Grouping.Standard; }
        Locale.az_Cyrl => { return Grouping.Standard; }
        Locale.az_Latn => { return Grouping.Standard; }
        Locale.bas => { return Grouping.Standard; }
        Locale.be => { return Grouping.Standard; }
        Locale.bem => { return Grouping.Standard; }
        Locale.bez => { return Grouping.Standard; }
        Locale.bg => { return Grouping.Standard; }
        Locale.bm => { return Grouping.Standard; }
        Locale.bn => { return Grouping.Indian; }
        Locale.bn_IN => { return Grouping.Indian; }
        Locale.bo => { return Grouping.Standard; }
        Locale.bo_IN => { return Grouping.Standard; }
        Locale.br => { return Grouping.Standard; }
        Locale.brx => { return Grouping.Indian; }
        Locale.bs => { return Grouping.Standard; }
        Locale.bs_Cyrl => { return Grouping.Standard; }
        Locale.bs_Latn => { return Grouping.Standard; }
        Locale.ca => { return Grouping.Standard; }
        Locale.ca_AD => { return Grouping.Standard; }
        Locale.ca_ES_VALENCIA => { return Grouping.Standard; }
        Locale.ca_FR => { return Grouping.Standard; }
        Locale.ca_IT => { return Grouping.Standard; }
        Locale.ccp => { return Grouping.Indian; }
        Locale.ccp_IN => { return Grouping.Indian; }
        Locale.ce => { return Grouping.Standard; }
        Locale.ceb => { return Grouping.Standard; }
        Locale.cgg => { return Grouping.Standard; }
        Locale.chr => { return Grouping.Standard; }
        Locale.ckb => { return Grouping.Standard; }
        Locale.ckb_IR => { return Grouping.Standard; }
        Locale.cs => { return Grouping.Standard; }
        Locale.cu => { return Grouping.Standard; }
        Locale.cy => { return Grouping.Standard; }
        Locale.da => { return Grouping.Standard; }
        Locale.da_GL => { return Grouping.Standard; }
        Locale.dav => { return Grouping.Standard; }
        Locale.de => { return Grouping.Standard; }
        Locale.de_AT => { return Grouping.Standard; }
        Locale.de_BE => { return Grouping.Standard; }
        Locale.de_CH => { return Grouping.Standard; }
        Locale.de_IT => { return Grouping.Standard; }
        Locale.de_LI => { return Grouping.Standard; }
        Locale.de_LU => { return Grouping.Standard; }
        Locale.dje => { return Grouping.Standard; }
        Locale.dsb => { return Grouping.Standard; }
        Locale.dua => { return Grouping.Standard; }
        Locale.dyo => { return Grouping.Standard; }
        Locale.dz => { return Grouping.Indian; }
        Locale.ebu => { return Grouping.Standard; }
        Locale.ee => { return Grouping.Standard; }
        Locale.ee_TG => { return Grouping.Standard; }
        Locale.el => { return Grouping.Standard; }
        Locale.el_CY => { return Grouping.Standard; }
        Locale.en => { return Grouping.Standard; }
        Locale.en_001 => { return Grouping.Standard; }
        Locale.en_150 => { return Grouping.Standard; }
        Locale.en_AE => { return Grouping.Standard; }
        Locale.en_AG => { return Grouping.Standard; }
        Locale.en_AI => { return Grouping.Standard; }
        Locale.en_AS => { return Grouping.Standard; }
        Locale.en_AT => { return Grouping.Standard; }
        Locale.en_AU => { return Grouping.Standard; }
        Locale.en_BB => { return Grouping.Standard; }
        Locale.en_BE => { return Grouping.Standard; }
        Locale.en_BI => { return Grouping.Standard; }
        Locale.en_BM => { return Grouping.Standard; }
        Locale.en_BS => { return Grouping.Standard; }
        Locale.en_BW => { return Grouping.Standard; }
        Locale.en_BZ => { return Grouping.Standard; }
        Locale.en_CA => { return Grouping.Standard; }
        Locale.en_CC => { return Grouping.Standard; }
        Locale.en_CH => { return Grouping.Standard; }
        Locale.en_CK => { return Grouping.Standard; }
        Locale.en_CM => { return Grouping.Standard; }
        Locale.en_CX => { return Grouping.Standard; }
        Locale.en_CY => { return Grouping.Standard; }
        Locale.en_DE => { return Grouping.Standard; }
        Locale.en_DG => { return Grouping.Standard; }
        Locale.en_DK => { return Grouping.Standard; }
        Locale.en_DM => { return Grouping.Standard; }
        Locale.en_ER => { return Grouping.Standard; }
        Locale.en_FI => { return Grouping.Standard; }
        Locale.en_FJ => { return Grouping.Standard; }
        Locale.en_FK => { return Grouping.Standard; }
        Locale.en_FM => { return Grouping.Standard; }
        Locale.en_GB => { return Grouping.Standard; }
        Locale.en_GD => { return Grouping.Standard; }
        Locale.en_GG => { return Grouping.Standard; }
        Locale.en_GH => { return Grouping.Standard; }
        Locale.en_GI => { return Grouping.Standard; }
        Locale.en_GM => { return Grouping.Standard; }
        Locale.en_GU => { return Grouping.Standard; }
        Locale.en_GY => { return Grouping.Standard; }
        Locale.en_HK => { return Grouping.Standard; }
        Locale.en_IE => { return Grouping.Standard; }
        Locale.en_IL => { return Grouping.Standard; }
        Locale.en_IM => { return Grouping.Standard; }
        Locale.en_IN => { return Grouping.Indian; }
        Locale.en_IO => { return Grouping.Standard; }
        Locale.en_JE => { return Grouping.Standard; }
        Locale.en_JM => { return Grouping.Standard; }
        Locale.en_KE => { return Grouping.Standard; }
        Locale.en_KI => { return Grouping.Standard; }
        Locale.en_KN => { return Grouping.Standard; }
        Locale.en_KY => { return Grouping.Standard; }
        Locale.en_LC => { return Grouping.Standard; }
        Locale.en_LR => { return Grouping.Standard; }
        Locale.en_LS => { return Grouping.Standard; }
        Locale.en_MG => { return Grouping.Standard; }
        Locale.en_MH => { return Grouping.Standard; }
        Locale.en_MO => { return Grouping.Standard; }
        Locale.en_MP => { return Grouping.Standard; }
        Locale.en_MS => { return Grouping.Standard; }
        Locale.en_MT => { return Grouping.Standard; }
        Locale.en_MU => { return Grouping.Standard; }
        Locale.en_MW => { return Grouping.Standard; }
        Locale.en_MY => { return Grouping.Standard; }
        Locale.en_NA => { return Grouping.Standard; }
        Locale.en_NF => { return Grouping.Standard; }
        Locale.en_NG => { return Grouping.Standard; }
        Locale.en_NL => { return Grouping.Standard; }
        Locale.en_NR => { return Grouping.Standard; }
        Locale.en_NU => { return Grouping.Standard; }
        Locale.en_NZ => { return Grouping.Standard; }
        Locale.en_PG => { return Grouping.Standard; }
        Locale.en_PH => { return Grouping.Standard; }
        Locale.en_PK => { return Grouping.Standard; }
        Locale.en_PN => { return Grouping.Standard; }
        Locale.en_PR => { return Grouping.Standard; }
        Locale.en_PW => { return Grouping.Standard; }
        Locale.en_RW => { return Grouping.Standard; }
        Locale.en_SB => { return Grouping.Standard; }
        Locale.en_SC => { return Grouping.Standard; }
        Locale.en_SD => { return Grouping.Standard; }
        Locale.en_SE => { return Grouping.Standard; }
        Locale.en_SG => { return Grouping.Standard; }
        Locale.en_SH => { return Grouping.Standard; }
        Locale.en_SI => { return Grouping.Standard; }
        Locale.en_SL => { return Grouping.Standard; }
        Locale.en_SS => { return Grouping.Standard; }
        Locale.en_SX => { return Grouping.Standard; }
        Locale.en_SZ => { return Grouping.Standard; }
        Locale.en_TC => { return Grouping.Standard; }
        Locale.en_TK => { return Grouping.Standard; }
        Locale.en_TO => { return Grouping.Standard; }
        Locale.en_TT => { return Grouping.Standard; }
        Locale.en_TV => { return Grouping.Standard; }
        Locale.en_TZ => { return Grouping.Standard; }
        Locale.en_UG => { return Grouping.Standard; }
        Locale.en_UM => { return Grouping.Standard; }
        Locale.en_US_POSIX => { return Grouping.Posix; }
        Locale.en_VC => { return Grouping.Standard; }
        Locale.en_VG => { return Grouping.Standard; }
        Locale.en_VI => { return Grouping.Standard; }
        Locale.en_VU => { return Grouping.Standard; }
        Locale.en_WS => { return Grouping.Standard; }
        Locale.en_ZA => { return Grouping.Standard; }
        Locale.en_ZM => { return Grouping.Standard; }
        Locale.en_ZW => { return Grouping.Standard; }
        Locale.eo => { return Grouping.Standard; }
        Locale.es => { return Grouping.Standard; }
        Locale.es_419 => { return Grouping.Standard; }
        Locale.es_AR => { return Grouping.Standard; }
        Locale.es_BO => { return Grouping.Standard; }
        Locale.es_BR => { return Grouping.Standard; }
        Locale.es_BZ => { return Grouping.Standard; }
        Locale.es_CL => { return Grouping.Standard; }
        Locale.es_CO => { return Grouping.Standard; }
        Locale.es_CR => { return Grouping.Standard; }
        Locale.es_CU => { return Grouping.Standard; }
        Locale.es_DO => { return Grouping.Standard; }
        Locale.es_EA => { return Grouping.Standard; }
        Locale.es_EC => { return Grouping.Standard; }
        Locale.es_GQ => { return Grouping.Standard; }
        Locale.es_GT => { return Grouping.Standard; }
        Locale.es_HN => { return Grouping.Standard; }
        Locale.es_IC => { return Grouping.Standard; }
        Locale.es_MX => { return Grouping.Standard; }
        Locale.es_NI => { return Grouping.Standard; }
        Locale.es_PA => { return Grouping.Standard; }
        Locale.es_PE => { return Grouping.Standard; }
        Locale.es_PH => { return Grouping.Standard; }
        Locale.es_PR => { return Grouping.Standard; }
        Locale.es_PY => { return Grouping.Standard; }
        Locale.es_SV => { return Grouping.Standard; }
        Locale.es_US => { return Grouping.Standard; }
        Locale.es_UY => { return Grouping.Standard; }
        Locale.es_VE => { return Grouping.Standard; }
        Locale.et => { return Grouping.Standard; }
        Locale.eu => { return Grouping.Standard; }
        Locale.ewo => { return Grouping.Standard; }
        Locale.fa => { return Grouping.Standard; }
        Locale.fa_AF => { return Grouping.Standard; }
        Locale.ff => { return Grouping.Standard; }
        Locale.ff_Latn => { return Grouping.Standard; }
        Locale.ff_Latn_BF => { return Grouping.Standard; }
        Locale.ff_Latn_CM => { return Grouping.Standard; }
        Locale.ff_Latn_GH => { return Grouping.Standard; }
        Locale.ff_Latn_GM => { return Grouping.Standard; }
        Locale.ff_Latn_GN => { return Grouping.Standard; }
        Locale.ff_Latn_GW => { return Grouping.Standard; }
        Locale.ff_Latn_LR => { return Grouping.Standard; }
        Locale.ff_Latn_MR => { return Grouping.Standard; }
        Locale.ff_Latn_NE => { return Grouping.Standard; }
        Locale.ff_Latn_NG => { return Grouping.Standard; }
        Locale.ff_Latn_SL => { return Grouping.Standard; }
        Locale.fi => { return Grouping.Standard; }
        Locale.fil => { return Grouping.Standard; }
        Locale.fo => { return Grouping.Standard; }
        Locale.fo_DK => { return Grouping.Standard; }
        Locale.fr => { return Grouping.Standard; }
        Locale.fr_BE => { return Grouping.Standard; }
        Locale.fr_BF => { return Grouping.Standard; }
        Locale.fr_BI => { return Grouping.Standard; }
        Locale.fr_BJ => { return Grouping.Standard; }
        Locale.fr_BL => { return Grouping.Standard; }
        Locale.fr_CA => { return Grouping.Standard; }
        Locale.fr_CD => { return Grouping.Standard; }
        Locale.fr_CF => { return Grouping.Standard; }
        Locale.fr_CG => { return Grouping.Standard; }
        Locale.fr_CH => { return Grouping.Standard; }
        Locale.fr_CI => { return Grouping.Standard; }
        Locale.fr_CM => { return Grouping.Standard; }
        Locale.fr_DJ => { return Grouping.Standard; }
        Locale.fr_DZ => { return Grouping.Standard; }
        Locale.fr_GA => { return Grouping.Standard; }
        Locale.fr_GF => { return Grouping.Standard; }
        Locale.fr_GN => { return Grouping.Standard; }
        Locale.fr_GP => { return Grouping.Standard; }
        Locale.fr_GQ => { return Grouping.Standard; }
        Locale.fr_HT => { return Grouping.Standard; }
        Locale.fr_KM => { return Grouping.Standard; }
        Locale.fr_LU => { return Grouping.Standard; }
        Locale.fr_MA => { return Grouping.Standard; }
        Locale.fr_MC => { return Grouping.Standard; }
        Locale.fr_MF => { return Grouping.Standard; }
        Locale.fr_MG => { return Grouping.Standard; }
        Locale.fr_ML => { return Grouping.Standard; }
        Locale.fr_MQ => { return Grouping.Standard; }
        Locale.fr_MR => { return Grouping.Standard; }
        Locale.fr_MU => { return Grouping.Standard; }
        Locale.fr_NC => { return Grouping.Standard; }
        Locale.fr_NE => { return Grouping.Standard; }
        Locale.fr_PF => { return Grouping.Standard; }
        Locale.fr_PM => { return Grouping.Standard; }
        Locale.fr_RE => { return Grouping.Standard; }
        Locale.fr_RW => { return Grouping.Standard; }
        Locale.fr_SC => { return Grouping.Standard; }
        Locale.fr_SN => { return Grouping.Standard; }
        Locale.fr_SY => { return Grouping.Standard; }
        Locale.fr_TD => { return Grouping.Standard; }
        Locale.fr_TG => { return Grouping.Standard; }
        Locale.fr_TN => { return Grouping.Standard; }
        Locale.fr_VU => { return Grouping.Standard; }
        Locale.fr_WF => { return Grouping.Standard; }
        Locale.fr_YT => { return Grouping.Standard; }
        Locale.fur => { return Grouping.Standard; }
        Locale.fy => { return Grouping.Standard; }
        Locale.ga => { return Grouping.Standard; }
        Locale.ga_GB => { return Grouping.Standard; }
        Locale.gd => { return Grouping.Standard; }
        Locale.gl => { return Grouping.Standard; }
        Locale.gsw => { return Grouping.Standard; }
        Locale.gsw_FR => { return Grouping.Standard; }
        Locale.gsw_LI => { return Grouping.Standard; }
        Locale.gu => { return Grouping.Indian; }
        Locale.guz => { return Grouping.Standard; }
        Locale.gv => { return Grouping.Standard; }
        Locale.ha => { return Grouping.Standard; }
        Locale.ha_GH => { return Grouping.Standard; }
        Locale.ha_NE => { return Grouping.Standard; }
        Locale.haw => { return Grouping.Standard; }
        Locale.he => { return Grouping.Standard; }
        Locale.hi => { return Grouping.Indian; }
        Locale.hr => { return Grouping.Standard; }
        Locale.hr_BA => { return Grouping.Standard; }
        Locale.hsb => { return Grouping.Standard; }
        Locale.hu => { return Grouping.Standard; }
        Locale.hy => { return Grouping.Standard; }
        Locale.ia => { return Grouping.Standard; }
        Locale.id => { return Grouping.Standard; }
        Locale.ig => { return Grouping.Standard; }
        Locale.ii => { return Grouping.Standard; }
        Locale.is_ => { return Grouping.Standard; }
        Locale.it => { return Grouping.Standard; }
        Locale.it_CH => { return Grouping.Standard; }
        Locale.it_SM => { return Grouping.Standard; }
        Locale.it_VA => { return Grouping.Standard; }
        Locale.ja => { return Grouping.Standard; }
        Locale.jgo => { return Grouping.Standard; }
        Locale.jmc => { return Grouping.Standard; }
        Locale.jv => { return Grouping.Standard; }
        Locale.ka => { return Grouping.Standard; }
        Locale.kab => { return Grouping.Standard; }
        Locale.kam => { return Grouping.Standard; }
        Locale.kde => { return Grouping.Standard; }
        Locale.kea => { return Grouping.Standard; }
        Locale.khq => { return Grouping.Standard; }
        Locale.ki => { return Grouping.Standard; }
        Locale.kk => { return Grouping.Standard; }
        Locale.kkj => { return Grouping.Standard; }
        Locale.kl => { return Grouping.Standard; }
        Locale.kln => { return Grouping.Standard; }
        Locale.km => { return Grouping.Standard; }
        Locale.kn => { return Grouping.Standard; }
        Locale.ko => { return Grouping.Standard; }
        Locale.ko_KP => { return Grouping.Standard; }
        Locale.kok => { return Grouping.Standard; }
        Locale.ks => { return Grouping.Indian; }
        Locale.ksb => { return Grouping.Standard; }
        Locale.ksf => { return Grouping.Standard; }
        Locale.ksh => { return Grouping.Standard; }
        Locale.ku => { return Grouping.Standard; }
        Locale.kw => { return Grouping.Standard; }
        Locale.ky => { return Grouping.Standard; }
        Locale.lag => { return Grouping.Standard; }
        Locale.lb => { return Grouping.Standard; }
        Locale.lg => { return Grouping.Standard; }
        Locale.lkt => { return Grouping.Standard; }
        Locale.ln => { return Grouping.Standard; }
        Locale.ln_AO => { return Grouping.Standard; }
        Locale.ln_CF => { return Grouping.Standard; }
        Locale.ln_CG => { return Grouping.Standard; }
        Locale.lo => { return Grouping.Standard; }
        Locale.lrc => { return Grouping.Standard; }
        Locale.lrc_IQ => { return Grouping.Standard; }
        Locale.lt => { return Grouping.Standard; }
        Locale.lu => { return Grouping.Standard; }
        Locale.luo => { return Grouping.Standard; }
        Locale.luy => { return Grouping.Standard; }
        Locale.lv => { return Grouping.Standard; }
        Locale.mas => { return Grouping.Standard; }
        Locale.mas_TZ => { return Grouping.Standard; }
        Locale.mer => { return Grouping.Standard; }
        Locale.mfe => { return Grouping.Standard; }
        Locale.mg => { return Grouping.Standard; }
        Locale.mgh => { return Grouping.Standard; }
        Locale.mgo => { return Grouping.Standard; }
        Locale.mi => { return Grouping.Standard; }
        Locale.mk => { return Grouping.Standard; }
        Locale.ml => { return Grouping.Indian; }
        Locale.mn => { return Grouping.Standard; }
        Locale.mr => { return Grouping.Indian; }
        Locale.ms => { return Grouping.Standard; }
        Locale.ms_BN => { return Grouping.Standard; }
        Locale.ms_SG => { return Grouping.Standard; }
        Locale.mt => { return Grouping.Standard; }
        Locale.mua => { return Grouping.Standard; }
        Locale.my => { return Grouping.Standard; }
        Locale.mzn => { return Grouping.Standard; }
        Locale.naq => { return Grouping.Standard; }
        Locale.nb => { return Grouping.Standard; }
        Locale.nb_SJ => { return Grouping.Standard; }
        Locale.nd => { return Grouping.Standard; }
        Locale.nds => { return Grouping.Standard; }
        Locale.nds_NL => { return Grouping.Standard; }
        Locale.ne => { return Grouping.Indian; }
        Locale.ne_IN => { return Grouping.Indian; }
        Locale.nl => { return Grouping.Standard; }
        Locale.nl_AW => { return Grouping.Standard; }
        Locale.nl_BE => { return Grouping.Standard; }
        Locale.nl_BQ => { return Grouping.Standard; }
        Locale.nl_CW => { return Grouping.Standard; }
        Locale.nl_SR => { return Grouping.Standard; }
        Locale.nl_SX => { return Grouping.Standard; }
        Locale.nmg => { return Grouping.Standard; }
        Locale.nn => { return Grouping.Standard; }
        Locale.nnh => { return Grouping.Standard; }
        Locale.nus => { return Grouping.Standard; }
        Locale.nyn => { return Grouping.Standard; }
        Locale.om => { return Grouping.Standard; }
        Locale.om_KE => { return Grouping.Standard; }
        Locale.or_ => { return Grouping.Indian; }
        Locale.os => { return Grouping.Standard; }
        Locale.os_RU => { return Grouping.Standard; }
        Locale.pa => { return Grouping.Indian; }
        Locale.pa_Arab => { return Grouping.Standard; }
        Locale.pa_Guru => { return Grouping.Indian; }
        Locale.pl => { return Grouping.Standard; }
        Locale.prg => { return Grouping.Standard; }
        Locale.ps => { return Grouping.Standard; }
        Locale.ps_PK => { return Grouping.Standard; }
        Locale.pt => { return Grouping.Standard; }
        Locale.pt_AO => { return Grouping.Standard; }
        Locale.pt_CH => { return Grouping.Standard; }
        Locale.pt_CV => { return Grouping.Standard; }
        Locale.pt_GQ => { return Grouping.Standard; }
        Locale.pt_GW => { return Grouping.Standard; }
        Locale.pt_LU => { return Grouping.Standard; }
        Locale.pt_MO => { return Grouping.Standard; }
        Locale.pt_MZ => { return Grouping.Standard; }
        Locale.pt_PT => { return Grouping.Standard; }
        Locale.pt_ST => { return Grouping.Standard; }
        Locale.pt_TL => { return Grouping.Standard; }
        Locale.qu => { return Grouping.Standard; }
        Locale.qu_BO => { return Grouping.Standard; }
        Locale.qu_EC => { return Grouping.Standard; }
        Locale.rm => { return Grouping.Standard; }
        Locale.rn => { return Grouping.Standard; }
        Locale.ro => { return Grouping.Standard; }
        Locale.ro_MD => { return Grouping.Standard; }
        Locale.rof => { return Grouping.Standard; }
        Locale.root => { return Grouping.Standard; }
        Locale.ru => { return Grouping.Standard; }
        Locale.ru_BY => { return Grouping.Standard; }
        Locale.ru_KG => { return Grouping.Standard; }
        Locale.ru_KZ => { return Grouping.Standard; }
        Locale.ru_MD => { return Grouping.Standard; }
        Locale.ru_UA => { return Grouping.Standard; }
        Locale.rw => { return Grouping.Standard; }
        Locale.rwk => { return Grouping.Standard; }
        Locale.sah => { return Grouping.Standard; }
        Locale.saq => { return Grouping.Standard; }
        Locale.sbp => { return Grouping.Standard; }
        Locale.sd => { return Grouping.Standard; }
        Locale.se => { return Grouping.Standard; }
        Locale.se_FI => { return Grouping.Standard; }
        Locale.se_SE => { return Grouping.Standard; }
        Locale.seh => { return Grouping.Standard; }
        Locale.ses => { return Grouping.Standard; }
        Locale.sg => { return Grouping.Standard; }
        Locale.shi => { return Grouping.Standard; }
        Locale.shi_Latn => { return Grouping.Standard; }
        Locale.shi_Tfng => { return Grouping.Standard; }
        Locale.si => { return Grouping.Standard; }
        Locale.sk => { return Grouping.Standard; }
        Locale.sl => { return Grouping.Standard; }
        Locale.smn => { return Grouping.Standard; }
        Locale.sn => { return Grouping.Standard; }
        Locale.so => { return Grouping.Standard; }
        Locale.so_DJ => { return Grouping.Standard; }
        Locale.so_ET => { return Grouping.Standard; }
        Locale.so_KE => { return Grouping.Standard; }
        Locale.sq => { return Grouping.Standard; }
        Locale.sq_MK => { return Grouping.Standard; }
        Locale.sq_XK => { return Grouping.Standard; }
        Locale.sr => { return Grouping.Standard; }
        Locale.sr_Cyrl => { return Grouping.Standard; }
        Locale.sr_Cyrl_BA => { return Grouping.Standard; }
        Locale.sr_Cyrl_ME => { return Grouping.Standard; }
        Locale.sr_Cyrl_XK => { return Grouping.Standard; }
        Locale.sr_Latn => { return Grouping.Standard; }
        Locale.sr_Latn_BA => { return Grouping.Standard; }
        Locale.sr_Latn_ME => { return Grouping.Standard; }
        Locale.sr_Latn_XK => { return Grouping.Standard; }
        Locale.sv => { return Grouping.Standard; }
        Locale.sv_AX => { return Grouping.Standard; }
        Locale.sv_FI => { return Grouping.Standard; }
        Locale.sw => { return Grouping.Standard; }
        Locale.sw_CD => { return Grouping.Standard; }
        Locale.sw_KE => { return Grouping.Standard; }
        Locale.sw_UG => { return Grouping.Standard; }
        Locale.ta => { return Grouping.Indian; }
        Locale.ta_LK => { return Grouping.Indian; }
        Locale.ta_MY => { return Grouping.Standard; }
        Locale.ta_SG => { return Grouping.Standard; }
        Locale.te => { return Grouping.Indian; }
        Locale.teo => { return Grouping.Standard; }
        Locale.teo_KE => { return Grouping.Standard; }
        Locale.tg => { return Grouping.Standard; }
        Locale.th => { return Grouping.Standard; }
        Locale.ti => { return Grouping.Standard; }
        Locale.ti_ER => { return Grouping.Standard; }
        Locale.tk => { return Grouping.Standard; }
        Locale.to => { return Grouping.Standard; }
        Locale.tr => { return Grouping.Standard; }
        Locale.tr_CY => { return Grouping.Standard; }
        Locale.tt => { return Grouping.Standard; }
        Locale.twq => { return Grouping.Standard; }
        Locale.tzm => { return Grouping.Standard; }
        Locale.ug => { return Grouping.Standard; }
        Locale.uk => { return Grouping.Standard; }
        Locale.ur => { return Grouping.Standard; }
        Locale.ur_IN => { return Grouping.Standard; }
        Locale.uz => { return Grouping.Standard; }
        Locale.uz_Arab => { return Grouping.Standard; }
        Locale.uz_Cyrl => { return Grouping.Standard; }
        Locale.uz_Latn => { return Grouping.Standard; }
        Locale.vai => { return Grouping.Standard; }
        Locale.vai_Latn => { return Grouping.Standard; }
        Locale.vai_Vaii => { return Grouping.Standard; }
        Locale.vi => { return Grouping.Standard; }
        Locale.vo => { return Grouping.Standard; }
        Locale.vun => { return Grouping.Standard; }
        Locale.wae => { return Grouping.Standard; }
        Locale.wo => { return Grouping.Standard; }
        Locale.xh => { return Grouping.Standard; }
        Locale.xog => { return Grouping.Standard; }
        Locale.yav => { return Grouping.Standard; }
        Locale.yi => { return Grouping.Standard; }
        Locale.yo => { return Grouping.Standard; }
        Locale.yo_BJ => { return Grouping.Standard; }
        Locale.yue => { return Grouping.Standard; }
        Locale.yue_Hans => { return Grouping.Standard; }
        Locale.yue_Hant => { return Grouping.Standard; }
        Locale.zgh => { return Grouping.Standard; }
        Locale.zh => { return Grouping.Standard; }
        Locale.zh_Hans => { return Grouping.Standard; }
        Locale.zh_Hans_HK => { return Grouping.Standard; }
        Locale.zh_Hans_MO => { return Grouping.Standard; }
        Locale.zh_Hans_SG => { return Grouping.Standard; }
        Locale.zh_Hant => { return Grouping.Standard; }
        Locale.zh_Hant_HK => { return Grouping.Standard; }
        Locale.zh_Hant_MO => { return Grouping.Standard; }
        Locale.zu => { return Grouping.Standard; }
    }
    return Grouping.Standard;
}
