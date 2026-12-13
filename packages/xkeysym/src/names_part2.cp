// packages/xkeysym/src/names_part2.cp — X11 Keysym <-> Name Lookup Tables (Part 2)

const std = @import("std");

pub fn keysymNamePart2(raw: u32): ([]const u8)? {
    switch (raw) {
        0x10004ba => return "XK_Cyrillic_SHHA",
        0x10004bb => return "XK_Cyrillic_shha",
        0x10004d8 => return "XK_Cyrillic_SCHWA",
        0x10004d9 => return "XK_Cyrillic_schwa",
        0x10004e2 => return "XK_Cyrillic_I_macron",
        0x10004e3 => return "XK_Cyrillic_i_macron",
        0x10004e8 => return "XK_Cyrillic_O_bar",
        0x10004e9 => return "XK_Cyrillic_o_bar",
        0x10004ee => return "XK_Cyrillic_U_macron",
        0x10004ef => return "XK_Cyrillic_u_macron",
        0x6a1 => return "XK_Serbian_dje",
        0x6a2 => return "XK_Macedonia_gje",
        0x6a3 => return "XK_Cyrillic_io",
        0x6a4 => return "XK_Ukrainian_ie",
        0x6a5 => return "XK_Macedonia_dse",
        0x6a6 => return "XK_Ukrainian_i",
        0x6a7 => return "XK_Ukrainian_yi",
        0x6a8 => return "XK_Cyrillic_je",
        0x6a9 => return "XK_Cyrillic_lje",
        0x6aa => return "XK_Cyrillic_nje",
        0x6ab => return "XK_Serbian_tshe",
        0x6ac => return "XK_Macedonia_kje",
        0x6ad => return "XK_Ukrainian_ghe_with_upturn",
        0x6ae => return "XK_Byelorussian_shortu",
        0x6af => return "XK_Cyrillic_dzhe",
        0x6b0 => return "XK_numerosign",
        0x6b1 => return "XK_Serbian_DJE",
        0x6b2 => return "XK_Macedonia_GJE",
        0x6b3 => return "XK_Cyrillic_IO",
        0x6b4 => return "XK_Ukrainian_IE",
        0x6b5 => return "XK_Macedonia_DSE",
        0x6b6 => return "XK_Ukrainian_I",
        0x6b7 => return "XK_Ukrainian_YI",
        0x6b8 => return "XK_Cyrillic_JE",
        0x6b9 => return "XK_Cyrillic_LJE",
        0x6ba => return "XK_Cyrillic_NJE",
        0x6bb => return "XK_Serbian_TSHE",
        0x6bc => return "XK_Macedonia_KJE",
        0x6bd => return "XK_Ukrainian_GHE_WITH_UPTURN",
        0x6be => return "XK_Byelorussian_SHORTU",
        0x6bf => return "XK_Cyrillic_DZHE",
        0x6c0 => return "XK_Cyrillic_yu",
        0x6c1 => return "XK_Cyrillic_a",
        0x6c2 => return "XK_Cyrillic_be",
        0x6c3 => return "XK_Cyrillic_tse",
        0x6c4 => return "XK_Cyrillic_de",
        0x6c5 => return "XK_Cyrillic_ie",
        0x6c6 => return "XK_Cyrillic_ef",
        0x6c7 => return "XK_Cyrillic_ghe",
        0x6c8 => return "XK_Cyrillic_ha",
        0x6c9 => return "XK_Cyrillic_i",
        0x6ca => return "XK_Cyrillic_shorti",
        0x6cb => return "XK_Cyrillic_ka",
        0x6cc => return "XK_Cyrillic_el",
        0x6cd => return "XK_Cyrillic_em",
        0x6ce => return "XK_Cyrillic_en",
        0x6cf => return "XK_Cyrillic_o",
        0x6d0 => return "XK_Cyrillic_pe",
        0x6d1 => return "XK_Cyrillic_ya",
        0x6d2 => return "XK_Cyrillic_er",
        0x6d3 => return "XK_Cyrillic_es",
        0x6d4 => return "XK_Cyrillic_te",
        0x6d5 => return "XK_Cyrillic_u",
        0x6d6 => return "XK_Cyrillic_zhe",
        0x6d7 => return "XK_Cyrillic_ve",
        0x6d8 => return "XK_Cyrillic_softsign",
        0x6d9 => return "XK_Cyrillic_yeru",
        0x6da => return "XK_Cyrillic_ze",
        0x6db => return "XK_Cyrillic_sha",
        0x6dc => return "XK_Cyrillic_e",
        0x6dd => return "XK_Cyrillic_shcha",
        0x6de => return "XK_Cyrillic_che",
        0x6df => return "XK_Cyrillic_hardsign",
        0x6e0 => return "XK_Cyrillic_YU",
        0x6e1 => return "XK_Cyrillic_A",
        0x6e2 => return "XK_Cyrillic_BE",
        0x6e3 => return "XK_Cyrillic_TSE",
        0x6e4 => return "XK_Cyrillic_DE",
        0x6e5 => return "XK_Cyrillic_IE",
        0x6e6 => return "XK_Cyrillic_EF",
        0x6e7 => return "XK_Cyrillic_GHE",
        0x6e8 => return "XK_Cyrillic_HA",
        0x6e9 => return "XK_Cyrillic_I",
        0x6ea => return "XK_Cyrillic_SHORTI",
        0x6eb => return "XK_Cyrillic_KA",
        0x6ec => return "XK_Cyrillic_EL",
        0x6ed => return "XK_Cyrillic_EM",
        0x6ee => return "XK_Cyrillic_EN",
        0x6ef => return "XK_Cyrillic_O",
        0x6f0 => return "XK_Cyrillic_PE",
        0x6f1 => return "XK_Cyrillic_YA",
        0x6f2 => return "XK_Cyrillic_ER",
        0x6f3 => return "XK_Cyrillic_ES",
        0x6f4 => return "XK_Cyrillic_TE",
        0x6f5 => return "XK_Cyrillic_U",
        0x6f6 => return "XK_Cyrillic_ZHE",
        0x6f7 => return "XK_Cyrillic_VE",
        0x6f8 => return "XK_Cyrillic_SOFTSIGN",
        0x6f9 => return "XK_Cyrillic_YERU",
        0x6fa => return "XK_Cyrillic_ZE",
        0x6fb => return "XK_Cyrillic_SHA",
        0x6fc => return "XK_Cyrillic_E",
        0x6fd => return "XK_Cyrillic_SHCHA",
        0x6fe => return "XK_Cyrillic_CHE",
        0x6ff => return "XK_Cyrillic_HARDSIGN",
        0x7a1 => return "XK_Greek_ALPHAaccent",
        0x7a2 => return "XK_Greek_EPSILONaccent",
        0x7a3 => return "XK_Greek_ETAaccent",
        0x7a4 => return "XK_Greek_IOTAaccent",
        0x7a5 => return "XK_Greek_IOTAdieresis",
        0x7a7 => return "XK_Greek_OMICRONaccent",
        0x7a8 => return "XK_Greek_UPSILONaccent",
        0x7a9 => return "XK_Greek_UPSILONdieresis",
        0x7ab => return "XK_Greek_OMEGAaccent",
        0x7ae => return "XK_Greek_accentdieresis",
        0x7af => return "XK_Greek_horizbar",
        0x7b1 => return "XK_Greek_alphaaccent",
        0x7b2 => return "XK_Greek_epsilonaccent",
        0x7b3 => return "XK_Greek_etaaccent",
        0x7b4 => return "XK_Greek_iotaaccent",
        0x7b5 => return "XK_Greek_iotadieresis",
        0x7b6 => return "XK_Greek_iotaaccentdieresis",
        0x7b7 => return "XK_Greek_omicronaccent",
        0x7b8 => return "XK_Greek_upsilonaccent",
        0x7b9 => return "XK_Greek_upsilondieresis",
        0x7ba => return "XK_Greek_upsilonaccentdieresis",
        0x7bb => return "XK_Greek_omegaaccent",
        0x7c1 => return "XK_Greek_ALPHA",
        0x7c2 => return "XK_Greek_BETA",
        0x7c3 => return "XK_Greek_GAMMA",
        0x7c4 => return "XK_Greek_DELTA",
        0x7c5 => return "XK_Greek_EPSILON",
        0x7c6 => return "XK_Greek_ZETA",
        0x7c7 => return "XK_Greek_ETA",
        0x7c8 => return "XK_Greek_THETA",
        0x7c9 => return "XK_Greek_IOTA",
        0x7ca => return "XK_Greek_KAPPA",
        0x7cb => return "XK_Greek_LAMDA",
        0x7cc => return "XK_Greek_MU",
        0x7cd => return "XK_Greek_NU",
        0x7ce => return "XK_Greek_XI",
        0x7cf => return "XK_Greek_OMICRON",
        0x7d0 => return "XK_Greek_PI",
        0x7d1 => return "XK_Greek_RHO",
        0x7d2 => return "XK_Greek_SIGMA",
        0x7d4 => return "XK_Greek_TAU",
        0x7d5 => return "XK_Greek_UPSILON",
        0x7d6 => return "XK_Greek_PHI",
        0x7d7 => return "XK_Greek_CHI",
        0x7d8 => return "XK_Greek_PSI",
        0x7d9 => return "XK_Greek_OMEGA",
        0x7e1 => return "XK_Greek_alpha",
        0x7e2 => return "XK_Greek_beta",
        0x7e3 => return "XK_Greek_gamma",
        0x7e4 => return "XK_Greek_delta",
        0x7e5 => return "XK_Greek_epsilon",
        0x7e6 => return "XK_Greek_zeta",
        0x7e7 => return "XK_Greek_eta",
        0x7e8 => return "XK_Greek_theta",
        0x7e9 => return "XK_Greek_iota",
        0x7ea => return "XK_Greek_kappa",
        0x7eb => return "XK_Greek_lamda",
        0x7ec => return "XK_Greek_mu",
        0x7ed => return "XK_Greek_nu",
        0x7ee => return "XK_Greek_xi",
        0x7ef => return "XK_Greek_omicron",
        0x7f0 => return "XK_Greek_pi",
        0x7f1 => return "XK_Greek_rho",
        0x7f2 => return "XK_Greek_sigma",
        0x7f3 => return "XK_Greek_finalsmallsigma",
        0x7f4 => return "XK_Greek_tau",
        0x7f5 => return "XK_Greek_upsilon",
        0x7f6 => return "XK_Greek_phi",
        0x7f7 => return "XK_Greek_chi",
        0x7f8 => return "XK_Greek_psi",
        0x7f9 => return "XK_Greek_omega",
        0x8a1 => return "XK_leftradical",
        0x8a2 => return "XK_topleftradical",
        0x8a3 => return "XK_horizconnector",
        0x8a4 => return "XK_topintegral",
        0x8a5 => return "XK_botintegral",
        0x8a6 => return "XK_vertconnector",
        0x8a7 => return "XK_topleftsqbracket",
        0x8a8 => return "XK_botleftsqbracket",
        0x8a9 => return "XK_toprightsqbracket",
        0x8aa => return "XK_botrightsqbracket",
        0x8ab => return "XK_topleftparens",
        0x8ac => return "XK_botleftparens",
        0x8ad => return "XK_toprightparens",
        0x8ae => return "XK_botrightparens",
        0x8af => return "XK_leftmiddlecurlybrace",
        0x8b0 => return "XK_rightmiddlecurlybrace",
        0x8b1 => return "XK_topleftsummation",
        0x8b2 => return "XK_botleftsummation",
        0x8b3 => return "XK_topvertsummationconnector",
        0x8b4 => return "XK_botvertsummationconnector",
        0x8b5 => return "XK_toprightsummation",
        0x8b6 => return "XK_botrightsummation",
        0x8b7 => return "XK_rightmiddlesummation",
        0x8bc => return "XK_lessthanequal",
        0x8bd => return "XK_notequal",
        0x8be => return "XK_greaterthanequal",
        0x8bf => return "XK_integral",
        0x8c0 => return "XK_therefore",
        0x8c1 => return "XK_variation",
        0x8c2 => return "XK_infinity",
        0x8c5 => return "XK_nabla",
        0x8c8 => return "XK_approximate",
        0x8c9 => return "XK_similarequal",
        0x8cd => return "XK_ifonlyif",
        0x8ce => return "XK_implies",
        0x8cf => return "XK_identical",
        0x8d6 => return "XK_radical",
        0x8da => return "XK_includedin",
        0x8db => return "XK_includes",
        0x8dc => return "XK_intersection",
        0x8dd => return "XK_union",
        0x8de => return "XK_logicaland",
        0x8df => return "XK_logicalor",
        0x8ef => return "XK_partialderivative",
        0x8f6 => return "XK_function",
        0x8fb => return "XK_leftarrow",
        0x8fc => return "XK_uparrow",
        0x8fd => return "XK_rightarrow",
        0x8fe => return "XK_downarrow",
        0x9df => return "XK_blank",
        0x9e0 => return "XK_soliddiamond",
        0x9e1 => return "XK_checkerboard",
        0x9e2 => return "XK_ht",
        0x9e3 => return "XK_ff",
        0x9e4 => return "XK_cr",
        0x9e5 => return "XK_lf",
        0x9e8 => return "XK_nl",
        0x9e9 => return "XK_vt",
        0x9ea => return "XK_lowrightcorner",
        0x9eb => return "XK_uprightcorner",
        0x9ec => return "XK_upleftcorner",
        0x9ed => return "XK_lowleftcorner",
        0x9ee => return "XK_crossinglines",
        0x9ef => return "XK_horizlinescan1",
        0x9f0 => return "XK_horizlinescan3",
        0x9f1 => return "XK_horizlinescan5",
        0x9f2 => return "XK_horizlinescan7",
        0x9f3 => return "XK_horizlinescan9",
        0x9f4 => return "XK_leftt",
        0x9f5 => return "XK_rightt",
        0x9f6 => return "XK_bott",
        0x9f7 => return "XK_topt",
        0x9f8 => return "XK_vertbar",
        0xaa1 => return "XK_emspace",
        0xaa2 => return "XK_enspace",
        0xaa3 => return "XK_em3space",
        0xaa4 => return "XK_em4space",
        0xaa5 => return "XK_digitspace",
        0xaa6 => return "XK_punctspace",
        0xaa7 => return "XK_thinspace",
        0xaa8 => return "XK_hairspace",
        0xaa9 => return "XK_emdash",
        0xaaa => return "XK_endash",
        0xaac => return "XK_signifblank",
        0xaae => return "XK_ellipsis",
        0xaaf => return "XK_doubbaselinedot",
        0xab0 => return "XK_onethird",
        0xab1 => return "XK_twothirds",
        0xab2 => return "XK_onefifth",
        0xab3 => return "XK_twofifths",
        0xab4 => return "XK_threefifths",
        0xab5 => return "XK_fourfifths",
        0xab6 => return "XK_onesixth",
        0xab7 => return "XK_fivesixths",
        0xab8 => return "XK_careof",
        0xabb => return "XK_figdash",
        0xabc => return "XK_leftanglebracket",
        0xabd => return "XK_decimalpoint",
        0xabe => return "XK_rightanglebracket",
        0xabf => return "XK_marker",
        0xac3 => return "XK_oneeighth",
        0xac4 => return "XK_threeeighths",
        0xac5 => return "XK_fiveeighths",
        0xac6 => return "XK_seveneighths",
        0xac9 => return "XK_trademark",
        0xaca => return "XK_signaturemark",
        0xacb => return "XK_trademarkincircle",
        0xacc => return "XK_leftopentriangle",
        0xacd => return "XK_rightopentriangle",
        0xace => return "XK_emopencircle",
        0xacf => return "XK_emopenrectangle",
        0xad0 => return "XK_leftsinglequotemark",
        0xad1 => return "XK_rightsinglequotemark",
        0xad2 => return "XK_leftdoublequotemark",
        0xad3 => return "XK_rightdoublequotemark",
        0xad4 => return "XK_prescription",
        0xad5 => return "XK_permille",
        0xad6 => return "XK_minutes",
        0xad7 => return "XK_seconds",
        0xad9 => return "XK_latincross",
        0xada => return "XK_hexagram",
        0xadb => return "XK_filledrectbullet",
        0xadc => return "XK_filledlefttribullet",
        0xadd => return "XK_filledrighttribullet",
        0xade => return "XK_emfilledcircle",
        0xadf => return "XK_emfilledrect",
        0xae0 => return "XK_enopencircbullet",
        0xae1 => return "XK_enopensquarebullet",
        0xae2 => return "XK_openrectbullet",
        0xae3 => return "XK_opentribulletup",
        0xae4 => return "XK_opentribulletdown",
        0xae5 => return "XK_openstar",
        0xae6 => return "XK_enfilledcircbullet",
        0xae7 => return "XK_enfilledsqbullet",
        0xae8 => return "XK_filledtribulletup",
        0xae9 => return "XK_filledtribulletdown",
        0xaea => return "XK_leftpointer",
        0xaeb => return "XK_rightpointer",
        0xaec => return "XK_club",
        0xaed => return "XK_diamond",
        0xaee => return "XK_heart",
        0xaf0 => return "XK_maltesecross",
        0xaf1 => return "XK_dagger",
        0xaf2 => return "XK_doubledagger",
        0xaf3 => return "XK_checkmark",
        0xaf4 => return "XK_ballotcross",
        0xaf5 => return "XK_musicalsharp",
        0xaf6 => return "XK_musicalflat",
        0xaf7 => return "XK_malesymbol",
        0xaf8 => return "XK_femalesymbol",
        0xaf9 => return "XK_telephone",
        0xafa => return "XK_telephonerecorder",
        0xafb => return "XK_phonographcopyright",
        0xafc => return "XK_caret",
        0xafd => return "XK_singlelowquotemark",
        0xafe => return "XK_doublelowquotemark",
        0xaff => return "XK_cursor",
        0xba3 => return "XK_leftcaret",
        0xba6 => return "XK_rightcaret",
        0xba8 => return "XK_downcaret",
        0xba9 => return "XK_upcaret",
        0xbc0 => return "XK_overbar",
        0xbc2 => return "XK_downtack",
        0xbc3 => return "XK_upshoe",
        0xbc4 => return "XK_downstile",
        0xbc6 => return "XK_underbar",
        0xbca => return "XK_jot",
        0xbcc => return "XK_quad",
        0xbce => return "XK_uptack",
        0xbcf => return "XK_circle",
        0xbd3 => return "XK_upstile",
        0xbd6 => return "XK_downshoe",
        0xbd8 => return "XK_rightshoe",
        0xbda => return "XK_leftshoe",
        0xbdc => return "XK_lefttack",
        0xbfc => return "XK_righttack",
        0xcdf => return "XK_hebrew_doublelowline",
        0xce0 => return "XK_hebrew_aleph",
        0xce1 => return "XK_hebrew_bet",
        0xce2 => return "XK_hebrew_gimel",
        0xce3 => return "XK_hebrew_dalet",
        0xce4 => return "XK_hebrew_he",
        0xce5 => return "XK_hebrew_waw",
        0xce6 => return "XK_hebrew_zain",
        0xce7 => return "XK_hebrew_chet",
        0xce8 => return "XK_hebrew_tet",
        0xce9 => return "XK_hebrew_yod",
        0xcea => return "XK_hebrew_finalkaph",
        0xceb => return "XK_hebrew_kaph",
        0xcec => return "XK_hebrew_lamed",
        0xced => return "XK_hebrew_finalmem",
        0xcee => return "XK_hebrew_mem",
        0xcef => return "XK_hebrew_finalnun",
        0xcf0 => return "XK_hebrew_nun",
        0xcf1 => return "XK_hebrew_samech",
        0xcf2 => return "XK_hebrew_ayin",
        0xcf3 => return "XK_hebrew_finalpe",
        0xcf4 => return "XK_hebrew_pe",
        0xcf5 => return "XK_hebrew_finalzade",
        0xcf6 => return "XK_hebrew_zade",
        0xcf7 => return "XK_hebrew_qoph",
        0xcf8 => return "XK_hebrew_resh",
        0xcf9 => return "XK_hebrew_shin",
        0xcfa => return "XK_hebrew_taw",
        0xda1 => return "XK_Thai_kokai",
        0xda2 => return "XK_Thai_khokhai",
        0xda3 => return "XK_Thai_khokhuat",
        0xda4 => return "XK_Thai_khokhwai",
        0xda5 => return "XK_Thai_khokhon",
        0xda6 => return "XK_Thai_khorakhang",
        0xda7 => return "XK_Thai_ngongu",
        0xda8 => return "XK_Thai_chochan",
        0xda9 => return "XK_Thai_choching",
        0xdaa => return "XK_Thai_chochang",
        0xdab => return "XK_Thai_soso",
        0xdac => return "XK_Thai_chochoe",
        0xdad => return "XK_Thai_yoying",
        0xdae => return "XK_Thai_dochada",
        0xdaf => return "XK_Thai_topatak",
        0xdb0 => return "XK_Thai_thothan",
        0xdb1 => return "XK_Thai_thonangmontho",
        0xdb2 => return "XK_Thai_thophuthao",
        0xdb3 => return "XK_Thai_nonen",
        0xdb4 => return "XK_Thai_dodek",
        0xdb5 => return "XK_Thai_totao",
        0xdb6 => return "XK_Thai_thothung",
        0xdb7 => return "XK_Thai_thothahan",
        0xdb8 => return "XK_Thai_thothong",
        0xdb9 => return "XK_Thai_nonu",
        0xdba => return "XK_Thai_bobaimai",
        0xdbb => return "XK_Thai_popla",
        0xdbc => return "XK_Thai_phophung",
        0xdbd => return "XK_Thai_fofa",
        0xdbe => return "XK_Thai_phophan",
        0xdbf => return "XK_Thai_fofan",
        0xdc0 => return "XK_Thai_phosamphao",
        0xdc1 => return "XK_Thai_moma",
        0xdc2 => return "XK_Thai_yoyak",
        0xdc3 => return "XK_Thai_rorua",
        0xdc4 => return "XK_Thai_ru",
        0xdc5 => return "XK_Thai_loling",
        0xdc6 => return "XK_Thai_lu",
        0xdc7 => return "XK_Thai_wowaen",
        0xdc8 => return "XK_Thai_sosala",
        0xdc9 => return "XK_Thai_sorusi",
        0xdca => return "XK_Thai_sosua",
        0xdcb => return "XK_Thai_hohip",
        0xdcc => return "XK_Thai_lochula",
        0xdcd => return "XK_Thai_oang",
        0xdce => return "XK_Thai_honokhuk",
        0xdcf => return "XK_Thai_paiyannoi",
        0xdd0 => return "XK_Thai_saraa",
        0xdd1 => return "XK_Thai_maihanakat",
        0xdd2 => return "XK_Thai_saraaa",
        0xdd3 => return "XK_Thai_saraam",
        0xdd4 => return "XK_Thai_sarai",
        0xdd5 => return "XK_Thai_saraii",
        0xdd6 => return "XK_Thai_saraue",
        0xdd7 => return "XK_Thai_sarauee",
        0xdd8 => return "XK_Thai_sarau",
        0xdd9 => return "XK_Thai_sarauu",
        0xdda => return "XK_Thai_phinthu",
        0xdde => return "XK_Thai_maihanakat_maitho",
        0xddf => return "XK_Thai_baht",
        0xde0 => return "XK_Thai_sarae",
        0xde1 => return "XK_Thai_saraae",
        0xde2 => return "XK_Thai_sarao",
        0xde3 => return "XK_Thai_saraaimaimuan",
        0xde4 => return "XK_Thai_saraaimaimalai",
        0xde5 => return "XK_Thai_lakkhangyao",
        0xde6 => return "XK_Thai_maiyamok",
        0xde7 => return "XK_Thai_maitaikhu",
        0xde8 => return "XK_Thai_maiek",
        0xde9 => return "XK_Thai_maitho",
        0xdea => return "XK_Thai_maitri",
        0xdeb => return "XK_Thai_maichattawa",
        0xdec => return "XK_Thai_thanthakhat",
        0xded => return "XK_Thai_nikhahit",
        0xdf0 => return "XK_Thai_leksun",
        0xdf1 => return "XK_Thai_leknung",
        0xdf2 => return "XK_Thai_leksong",
        0xdf3 => return "XK_Thai_leksam",
        0xdf4 => return "XK_Thai_leksi",
        0xdf5 => return "XK_Thai_lekha",
        0xdf6 => return "XK_Thai_lekhok",
        0xdf7 => return "XK_Thai_lekchet",
        0xdf8 => return "XK_Thai_lekpaet",
        0xdf9 => return "XK_Thai_lekkao",
        0xff31 => return "XK_Hangul",
        0xff32 => return "XK_Hangul_Start",
        0xff33 => return "XK_Hangul_End",
        0xff34 => return "XK_Hangul_Hanja",
        0xff35 => return "XK_Hangul_Jamo",
        0xff36 => return "XK_Hangul_Romaja",
        0xff38 => return "XK_Hangul_Jeonja",
        0xff39 => return "XK_Hangul_Banja",
        0xff3a => return "XK_Hangul_PreHanja",
        0xff3b => return "XK_Hangul_PostHanja",
        0xff3f => return "XK_Hangul_Special",
        0xea1 => return "XK_Hangul_Kiyeog",
        0xea2 => return "XK_Hangul_SsangKiyeog",
        0xea3 => return "XK_Hangul_KiyeogSios",
        0xea4 => return "XK_Hangul_Nieun",
        0xea5 => return "XK_Hangul_NieunJieuj",
        0xea6 => return "XK_Hangul_NieunHieuh",
        0xea7 => return "XK_Hangul_Dikeud",
        0xea8 => return "XK_Hangul_SsangDikeud",
        0xea9 => return "XK_Hangul_Rieul",
        0xeaa => return "XK_Hangul_RieulKiyeog",
        0xeab => return "XK_Hangul_RieulMieum",
        0xeac => return "XK_Hangul_RieulPieub",
        0xead => return "XK_Hangul_RieulSios",
        0xeae => return "XK_Hangul_RieulTieut",
        0xeaf => return "XK_Hangul_RieulPhieuf",
        0xeb0 => return "XK_Hangul_RieulHieuh",
        0xeb1 => return "XK_Hangul_Mieum",
        0xeb2 => return "XK_Hangul_Pieub",
        0xeb3 => return "XK_Hangul_SsangPieub",
        0xeb4 => return "XK_Hangul_PieubSios",
        0xeb5 => return "XK_Hangul_Sios",
        0xeb6 => return "XK_Hangul_SsangSios",
        0xeb7 => return "XK_Hangul_Ieung",
        0xeb8 => return "XK_Hangul_Jieuj",
        0xeb9 => return "XK_Hangul_SsangJieuj",
        0xeba => return "XK_Hangul_Cieuc",
        0xebb => return "XK_Hangul_Khieuq",
        0xebc => return "XK_Hangul_Tieut",
        0xebd => return "XK_Hangul_Phieuf",
        0xebe => return "XK_Hangul_Hieuh",
        0xebf => return "XK_Hangul_A",
        0xec0 => return "XK_Hangul_AE",
        0xec1 => return "XK_Hangul_YA",
        0xec2 => return "XK_Hangul_YAE",
        0xec3 => return "XK_Hangul_EO",
        0xec4 => return "XK_Hangul_E",
        0xec5 => return "XK_Hangul_YEO",
        0xec6 => return "XK_Hangul_YE",
        0xec7 => return "XK_Hangul_O",
        0xec8 => return "XK_Hangul_WA",
        0xec9 => return "XK_Hangul_WAE",
        0xeca => return "XK_Hangul_OE",
        0xecb => return "XK_Hangul_YO",
        0xecc => return "XK_Hangul_U",
        0xecd => return "XK_Hangul_WEO",
        0xece => return "XK_Hangul_WE",
        0xecf => return "XK_Hangul_WI",
        0xed0 => return "XK_Hangul_YU",
        0xed1 => return "XK_Hangul_EU",
        0xed2 => return "XK_Hangul_YI",
        0xed3 => return "XK_Hangul_I",
        0xed4 => return "XK_Hangul_J_Kiyeog",
        0xed5 => return "XK_Hangul_J_SsangKiyeog",
        0xed6 => return "XK_Hangul_J_KiyeogSios",
        0xed7 => return "XK_Hangul_J_Nieun",
        0xed8 => return "XK_Hangul_J_NieunJieuj",
        0xed9 => return "XK_Hangul_J_NieunHieuh",
        0xeda => return "XK_Hangul_J_Dikeud",
        0xedb => return "XK_Hangul_J_Rieul",
        0xedc => return "XK_Hangul_J_RieulKiyeog",
        0xedd => return "XK_Hangul_J_RieulMieum",
        0xede => return "XK_Hangul_J_RieulPieub",
        0xedf => return "XK_Hangul_J_RieulSios",
        0xee0 => return "XK_Hangul_J_RieulTieut",
        0xee1 => return "XK_Hangul_J_RieulPhieuf",
        0xee2 => return "XK_Hangul_J_RieulHieuh",
        0xee3 => return "XK_Hangul_J_Mieum",
        0xee4 => return "XK_Hangul_J_Pieub",
        0xee5 => return "XK_Hangul_J_PieubSios",
        0xee6 => return "XK_Hangul_J_Sios",
        0xee7 => return "XK_Hangul_J_SsangSios",
        0xee8 => return "XK_Hangul_J_Ieung",
        0xee9 => return "XK_Hangul_J_Jieuj",
        0xeea => return "XK_Hangul_J_Cieuc",
        0xeeb => return "XK_Hangul_J_Khieuq",
        0xeec => return "XK_Hangul_J_Tieut",
        0xeed => return "XK_Hangul_J_Phieuf",
        0xeee => return "XK_Hangul_J_Hieuh",
        0xeef => return "XK_Hangul_RieulYeorinHieuh",
        0xef0 => return "XK_Hangul_SunkyeongeumMieum",
        0xef1 => return "XK_Hangul_SunkyeongeumPieub",
        0xef2 => return "XK_Hangul_PanSios",
        0xef3 => return "XK_Hangul_KkogjiDalrinIeung",
        0xef4 => return "XK_Hangul_SunkyeongeumPhieuf",
        0xef5 => return "XK_Hangul_YeorinHieuh",
        0xef6 => return "XK_Hangul_AraeA",
        0xef7 => return "XK_Hangul_AraeAE",
        0xef8 => return "XK_Hangul_J_PanSios",
        0xef9 => return "XK_Hangul_J_KkogjiDalrinIeung",
        0xefa => return "XK_Hangul_J_YeorinHieuh",
        0xeff => return "XK_Korean_Won",
        0x1000587 => return "XK_Armenian_ligature_ew",
        0x1000589 => return "XK_Armenian_full_stop",
        0x100055d => return "XK_Armenian_separation_mark",
        0x100058a => return "XK_Armenian_hyphen",
        0x100055c => return "XK_Armenian_exclam",
        0x100055b => return "XK_Armenian_accent",
        0x100055e => return "XK_Armenian_question",
        0x1000531 => return "XK_Armenian_AYB",
        0x1000561 => return "XK_Armenian_ayb",
        0x1000532 => return "XK_Armenian_BEN",
        0x1000562 => return "XK_Armenian_ben",
        0x1000533 => return "XK_Armenian_GIM",
        0x1000563 => return "XK_Armenian_gim",
        0x1000534 => return "XK_Armenian_DA",
        0x1000564 => return "XK_Armenian_da",
        0x1000535 => return "XK_Armenian_YECH",
        0x1000565 => return "XK_Armenian_yech",
        0x1000536 => return "XK_Armenian_ZA",
        0x1000566 => return "XK_Armenian_za",
        0x1000537 => return "XK_Armenian_E",
        0x1000567 => return "XK_Armenian_e",
        0x1000538 => return "XK_Armenian_AT",
        0x1000568 => return "XK_Armenian_at",
        0x1000539 => return "XK_Armenian_TO",
        0x1000569 => return "XK_Armenian_to",
        0x100053a => return "XK_Armenian_ZHE",
        0x100056a => return "XK_Armenian_zhe",
        0x100053b => return "XK_Armenian_INI",
        0x100056b => return "XK_Armenian_ini",
        0x100053c => return "XK_Armenian_LYUN",
        0x100056c => return "XK_Armenian_lyun",
        0x100053d => return "XK_Armenian_KHE",
        0x100056d => return "XK_Armenian_khe",
        0x100053e => return "XK_Armenian_TSA",
        0x100056e => return "XK_Armenian_tsa",
        0x100053f => return "XK_Armenian_KEN",
        0x100056f => return "XK_Armenian_ken",
        0x1000540 => return "XK_Armenian_HO",
        0x1000570 => return "XK_Armenian_ho",
        0x1000541 => return "XK_Armenian_DZA",
        0x1000571 => return "XK_Armenian_dza",
        0x1000542 => return "XK_Armenian_GHAT",
        0x1000572 => return "XK_Armenian_ghat",
        0x1000543 => return "XK_Armenian_TCHE",
        0x1000573 => return "XK_Armenian_tche",
        0x1000544 => return "XK_Armenian_MEN",
        0x1000574 => return "XK_Armenian_men",
        0x1000545 => return "XK_Armenian_HI",
        0x1000575 => return "XK_Armenian_hi",
        0x1000546 => return "XK_Armenian_NU",
        0x1000576 => return "XK_Armenian_nu",
        0x1000547 => return "XK_Armenian_SHA",
        0x1000577 => return "XK_Armenian_sha",
        0x1000548 => return "XK_Armenian_VO",
        0x1000578 => return "XK_Armenian_vo",
        0x1000549 => return "XK_Armenian_CHA",
        0x1000579 => return "XK_Armenian_cha",
        0x100054a => return "XK_Armenian_PE",
        0x100057a => return "XK_Armenian_pe",
        0x100054b => return "XK_Armenian_JE",
        0x100057b => return "XK_Armenian_je",
        0x100054c => return "XK_Armenian_RA",
        0x100057c => return "XK_Armenian_ra",
        0x100054d => return "XK_Armenian_SE",
        0x100057d => return "XK_Armenian_se",
        0x100054e => return "XK_Armenian_VEV",
        0x100057e => return "XK_Armenian_vev",
        0x100054f => return "XK_Armenian_TYUN",
        0x100057f => return "XK_Armenian_tyun",
        0x1000550 => return "XK_Armenian_RE",
        0x1000580 => return "XK_Armenian_re",
        0x1000551 => return "XK_Armenian_TSO",
        0x1000581 => return "XK_Armenian_tso",
        0x1000552 => return "XK_Armenian_VYUN",
        0x1000582 => return "XK_Armenian_vyun",
        0x1000553 => return "XK_Armenian_PYUR",
        0x1000583 => return "XK_Armenian_pyur",
        0x1000554 => return "XK_Armenian_KE",
        0x1000584 => return "XK_Armenian_ke",
        0x1000555 => return "XK_Armenian_O",
        0x1000585 => return "XK_Armenian_o",
        0x1000556 => return "XK_Armenian_FE",
        0x1000586 => return "XK_Armenian_fe",
        0x100055a => return "XK_Armenian_apostrophe",
        0x10010d0 => return "XK_Georgian_an",
        0x10010d1 => return "XK_Georgian_ban",
        0x10010d2 => return "XK_Georgian_gan",
        0x10010d3 => return "XK_Georgian_don",
        0x10010d4 => return "XK_Georgian_en",
        0x10010d5 => return "XK_Georgian_vin",
        0x10010d6 => return "XK_Georgian_zen",
        0x10010d7 => return "XK_Georgian_tan",
        0x10010d8 => return "XK_Georgian_in",
        0x10010d9 => return "XK_Georgian_kan",
        0x10010da => return "XK_Georgian_las",
        0x10010db => return "XK_Georgian_man",
        0x10010dc => return "XK_Georgian_nar",
        0x10010dd => return "XK_Georgian_on",
        0x10010de => return "XK_Georgian_par",
        0x10010df => return "XK_Georgian_zhar",
        0x10010e0 => return "XK_Georgian_rae",
        0x10010e1 => return "XK_Georgian_san",
        0x10010e2 => return "XK_Georgian_tar",
        0x10010e3 => return "XK_Georgian_un",
        0x10010e4 => return "XK_Georgian_phar",
        0x10010e5 => return "XK_Georgian_khar",
        0x10010e6 => return "XK_Georgian_ghan",
        0x10010e7 => return "XK_Georgian_qar",
        0x10010e8 => return "XK_Georgian_shin",
        0x10010e9 => return "XK_Georgian_chin",
        0x10010ea => return "XK_Georgian_can",
        0x10010eb => return "XK_Georgian_jil",
        0x10010ec => return "XK_Georgian_cil",
        0x10010ed => return "XK_Georgian_char",
        0x10010ee => return "XK_Georgian_xan",
        0x10010ef => return "XK_Georgian_jhan",
        0x10010f0 => return "XK_Georgian_hae",
        0x10010f1 => return "XK_Georgian_he",
        0x10010f2 => return "XK_Georgian_hie",
        0x10010f3 => return "XK_Georgian_we",
        0x10010f4 => return "XK_Georgian_har",
        0x10010f5 => return "XK_Georgian_hoe",
        0x10010f6 => return "XK_Georgian_fi",
        0x1001e8a => return "XK_Xabovedot",
        0x100012c => return "XK_Ibreve",
        0x10001b5 => return "XK_Zstroke",
        0x10001e6 => return "XK_Gcaron",
        0x10001d1 => return "XK_Ocaron",
        0x100019f => return "XK_Obarred",
        0x1001e8b => return "XK_xabovedot",
        0x100012d => return "XK_ibreve",
        0x10001b6 => return "XK_zstroke",
        0x10001e7 => return "XK_gcaron",
        0x10001d2 => return "XK_ocaron",
        0x1000275 => return "XK_obarred",
        0x100018f => return "XK_SCHWA",
        0x1000259 => return "XK_schwa",
        0x10001b7 => return "XK_EZH",
        0x1000292 => return "XK_ezh",
        0x1001e36 => return "XK_Lbelowdot",
        0x1001e37 => return "XK_lbelowdot",
        0x1001ea0 => return "XK_Abelowdot",
        0x1001ea1 => return "XK_abelowdot",
        0x1001ea2 => return "XK_Ahook",
        0x1001ea3 => return "XK_ahook",
        0x1001ea4 => return "XK_Acircumflexacute",
        0x1001ea5 => return "XK_acircumflexacute",
        0x1001ea6 => return "XK_Acircumflexgrave",
        0x1001ea7 => return "XK_acircumflexgrave",
        0x1001ea8 => return "XK_Acircumflexhook",
        0x1001ea9 => return "XK_acircumflexhook",
        0x1001eaa => return "XK_Acircumflextilde",
        0x1001eab => return "XK_acircumflextilde",
        0x1001eac => return "XK_Acircumflexbelowdot",
        0x1001ead => return "XK_acircumflexbelowdot",
        0x1001eae => return "XK_Abreveacute",
        0x1001eaf => return "XK_abreveacute",
        0x1001eb0 => return "XK_Abrevegrave",
        0x1001eb1 => return "XK_abrevegrave",
        0x1001eb2 => return "XK_Abrevehook",
        0x1001eb3 => return "XK_abrevehook",
        0x1001eb4 => return "XK_Abrevetilde",
        0x1001eb5 => return "XK_abrevetilde",
        0x1001eb6 => return "XK_Abrevebelowdot",
        0x1001eb7 => return "XK_abrevebelowdot",
        0x1001eb8 => return "XK_Ebelowdot",
        0x1001eb9 => return "XK_ebelowdot",
        0x1001eba => return "XK_Ehook",
        0x1001ebb => return "XK_ehook",
        0x1001ebc => return "XK_Etilde",
        0x1001ebd => return "XK_etilde",
        0x1001ebe => return "XK_Ecircumflexacute",
        0x1001ebf => return "XK_ecircumflexacute",
        0x1001ec0 => return "XK_Ecircumflexgrave",
        0x1001ec1 => return "XK_ecircumflexgrave",
        0x1001ec2 => return "XK_Ecircumflexhook",
        0x1001ec3 => return "XK_ecircumflexhook",
        0x1001ec4 => return "XK_Ecircumflextilde",
        0x1001ec5 => return "XK_ecircumflextilde",
        0x1001ec6 => return "XK_Ecircumflexbelowdot",
        0x1001ec7 => return "XK_ecircumflexbelowdot",
        0x1001ec8 => return "XK_Ihook",
        0x1001ec9 => return "XK_ihook",
        0x1001eca => return "XK_Ibelowdot",
        0x1001ecb => return "XK_ibelowdot",
        0x1001ecc => return "XK_Obelowdot",
        0x1001ecd => return "XK_obelowdot",
        0x1001ece => return "XK_Ohook",
        0x1001ecf => return "XK_ohook",
        0x1001ed0 => return "XK_Ocircumflexacute",
        0x1001ed1 => return "XK_ocircumflexacute",
        0x1001ed2 => return "XK_Ocircumflexgrave",
        0x1001ed3 => return "XK_ocircumflexgrave",
        0x1001ed4 => return "XK_Ocircumflexhook",
        0x1001ed5 => return "XK_ocircumflexhook",
        0x1001ed6 => return "XK_Ocircumflextilde",
        0x1001ed7 => return "XK_ocircumflextilde",
        0x1001ed8 => return "XK_Ocircumflexbelowdot",
        0x1001ed9 => return "XK_ocircumflexbelowdot",
        0x1001eda => return "XK_Ohornacute",
        0x1001edb => return "XK_ohornacute",
        0x1001edc => return "XK_Ohorngrave",
        0x1001edd => return "XK_ohorngrave",
        0x1001ede => return "XK_Ohornhook",
        0x1001edf => return "XK_ohornhook",
        0x1001ee0 => return "XK_Ohorntilde",
        0x1001ee1 => return "XK_ohorntilde",
        0x1001ee2 => return "XK_Ohornbelowdot",
        0x1001ee3 => return "XK_ohornbelowdot",
        0x1001ee4 => return "XK_Ubelowdot",
        0x1001ee5 => return "XK_ubelowdot",
        0x1001ee6 => return "XK_Uhook",
        0x1001ee7 => return "XK_uhook",
        0x1001ee8 => return "XK_Uhornacute",
        0x1001ee9 => return "XK_uhornacute",
        0x1001eea => return "XK_Uhorngrave",
        0x1001eeb => return "XK_uhorngrave",
        0x1001eec => return "XK_Uhornhook",
        0x1001eed => return "XK_uhornhook",
        0x1001eee => return "XK_Uhorntilde",
        0x1001eef => return "XK_uhorntilde",
        0x1001ef0 => return "XK_Uhornbelowdot",
        0x1001ef1 => return "XK_uhornbelowdot",
        0x1001ef4 => return "XK_Ybelowdot",
        0x1001ef5 => return "XK_ybelowdot",
        0x1001ef6 => return "XK_Yhook",
        0x1001ef7 => return "XK_yhook",
        0x1001ef8 => return "XK_Ytilde",
        0x1001ef9 => return "XK_ytilde",
        0x10001a0 => return "XK_Ohorn",
        0x10001a1 => return "XK_ohorn",
        0x10001af => return "XK_Uhorn",
        0x10001b0 => return "XK_uhorn",
        0x1000303 => return "XK_combining_tilde",
        0x1000300 => return "XK_combining_grave",
        0x1000301 => return "XK_combining_acute",
        0x1000309 => return "XK_combining_hook",
        0x1000323 => return "XK_combining_belowdot",
        0x10020a0 => return "XK_EcuSign",
        0x10020a1 => return "XK_ColonSign",
        0x10020a2 => return "XK_CruzeiroSign",
        0x10020a3 => return "XK_FFrancSign",
        0x10020a4 => return "XK_LiraSign",
        0x10020a5 => return "XK_MillSign",
        0x10020a6 => return "XK_NairaSign",
        0x10020a7 => return "XK_PesetaSign",
        0x10020a8 => return "XK_RupeeSign",
        0x10020a9 => return "XK_WonSign",
        0x10020aa => return "XK_NewSheqelSign",
        0x10020ab => return "XK_DongSign",
        else => return null,
    }
}

pub fn keysymFromNamePart2(s: []const u8): (u32)? {
    if (std.mem.eql(u8, s, "XK_Cyrillic_SHHA")) { return 0x10004ba; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_shha")) { return 0x10004bb; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_SCHWA")) { return 0x10004d8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_schwa")) { return 0x10004d9; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_I_macron")) { return 0x10004e2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_i_macron")) { return 0x10004e3; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_O_bar")) { return 0x10004e8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_o_bar")) { return 0x10004e9; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_U_macron")) { return 0x10004ee; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_u_macron")) { return 0x10004ef; }
    if (std.mem.eql(u8, s, "XK_Serbian_dje")) { return 0x6a1; }
    if (std.mem.eql(u8, s, "XK_Macedonia_gje")) { return 0x6a2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_io")) { return 0x6a3; }
    if (std.mem.eql(u8, s, "XK_Ukrainian_ie")) { return 0x6a4; }
    if (std.mem.eql(u8, s, "XK_Macedonia_dse")) { return 0x6a5; }
    if (std.mem.eql(u8, s, "XK_Ukrainian_i")) { return 0x6a6; }
    if (std.mem.eql(u8, s, "XK_Ukrainian_yi")) { return 0x6a7; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_je")) { return 0x6a8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_lje")) { return 0x6a9; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_nje")) { return 0x6aa; }
    if (std.mem.eql(u8, s, "XK_Serbian_tshe")) { return 0x6ab; }
    if (std.mem.eql(u8, s, "XK_Macedonia_kje")) { return 0x6ac; }
    if (std.mem.eql(u8, s, "XK_Ukrainian_ghe_with_upturn")) { return 0x6ad; }
    if (std.mem.eql(u8, s, "XK_Byelorussian_shortu")) { return 0x6ae; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_dzhe")) { return 0x6af; }
    if (std.mem.eql(u8, s, "XK_numerosign")) { return 0x6b0; }
    if (std.mem.eql(u8, s, "XK_Serbian_DJE")) { return 0x6b1; }
    if (std.mem.eql(u8, s, "XK_Macedonia_GJE")) { return 0x6b2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_IO")) { return 0x6b3; }
    if (std.mem.eql(u8, s, "XK_Ukrainian_IE")) { return 0x6b4; }
    if (std.mem.eql(u8, s, "XK_Macedonia_DSE")) { return 0x6b5; }
    if (std.mem.eql(u8, s, "XK_Ukrainian_I")) { return 0x6b6; }
    if (std.mem.eql(u8, s, "XK_Ukrainian_YI")) { return 0x6b7; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_JE")) { return 0x6b8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_LJE")) { return 0x6b9; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_NJE")) { return 0x6ba; }
    if (std.mem.eql(u8, s, "XK_Serbian_TSHE")) { return 0x6bb; }
    if (std.mem.eql(u8, s, "XK_Macedonia_KJE")) { return 0x6bc; }
    if (std.mem.eql(u8, s, "XK_Ukrainian_GHE_WITH_UPTURN")) { return 0x6bd; }
    if (std.mem.eql(u8, s, "XK_Byelorussian_SHORTU")) { return 0x6be; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_DZHE")) { return 0x6bf; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_yu")) { return 0x6c0; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_a")) { return 0x6c1; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_be")) { return 0x6c2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_tse")) { return 0x6c3; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_de")) { return 0x6c4; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ie")) { return 0x6c5; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ef")) { return 0x6c6; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ghe")) { return 0x6c7; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ha")) { return 0x6c8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_i")) { return 0x6c9; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_shorti")) { return 0x6ca; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ka")) { return 0x6cb; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_el")) { return 0x6cc; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_em")) { return 0x6cd; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_en")) { return 0x6ce; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_o")) { return 0x6cf; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_pe")) { return 0x6d0; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ya")) { return 0x6d1; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_er")) { return 0x6d2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_es")) { return 0x6d3; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_te")) { return 0x6d4; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_u")) { return 0x6d5; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_zhe")) { return 0x6d6; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ve")) { return 0x6d7; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_softsign")) { return 0x6d8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_yeru")) { return 0x6d9; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ze")) { return 0x6da; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_sha")) { return 0x6db; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_e")) { return 0x6dc; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_shcha")) { return 0x6dd; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_che")) { return 0x6de; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_hardsign")) { return 0x6df; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_YU")) { return 0x6e0; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_A")) { return 0x6e1; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_BE")) { return 0x6e2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_TSE")) { return 0x6e3; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_DE")) { return 0x6e4; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_IE")) { return 0x6e5; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_EF")) { return 0x6e6; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_GHE")) { return 0x6e7; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_HA")) { return 0x6e8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_I")) { return 0x6e9; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_SHORTI")) { return 0x6ea; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_KA")) { return 0x6eb; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_EL")) { return 0x6ec; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_EM")) { return 0x6ed; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_EN")) { return 0x6ee; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_O")) { return 0x6ef; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_PE")) { return 0x6f0; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_YA")) { return 0x6f1; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ER")) { return 0x6f2; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ES")) { return 0x6f3; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_TE")) { return 0x6f4; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_U")) { return 0x6f5; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ZHE")) { return 0x6f6; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_VE")) { return 0x6f7; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_SOFTSIGN")) { return 0x6f8; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_YERU")) { return 0x6f9; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_ZE")) { return 0x6fa; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_SHA")) { return 0x6fb; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_E")) { return 0x6fc; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_SHCHA")) { return 0x6fd; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_CHE")) { return 0x6fe; }
    if (std.mem.eql(u8, s, "XK_Cyrillic_HARDSIGN")) { return 0x6ff; }
    if (std.mem.eql(u8, s, "XK_Greek_ALPHAaccent")) { return 0x7a1; }
    if (std.mem.eql(u8, s, "XK_Greek_EPSILONaccent")) { return 0x7a2; }
    if (std.mem.eql(u8, s, "XK_Greek_ETAaccent")) { return 0x7a3; }
    if (std.mem.eql(u8, s, "XK_Greek_IOTAaccent")) { return 0x7a4; }
    if (std.mem.eql(u8, s, "XK_Greek_IOTAdieresis")) { return 0x7a5; }
    if (std.mem.eql(u8, s, "XK_Greek_OMICRONaccent")) { return 0x7a7; }
    if (std.mem.eql(u8, s, "XK_Greek_UPSILONaccent")) { return 0x7a8; }
    if (std.mem.eql(u8, s, "XK_Greek_UPSILONdieresis")) { return 0x7a9; }
    if (std.mem.eql(u8, s, "XK_Greek_OMEGAaccent")) { return 0x7ab; }
    if (std.mem.eql(u8, s, "XK_Greek_accentdieresis")) { return 0x7ae; }
    if (std.mem.eql(u8, s, "XK_Greek_horizbar")) { return 0x7af; }
    if (std.mem.eql(u8, s, "XK_Greek_alphaaccent")) { return 0x7b1; }
    if (std.mem.eql(u8, s, "XK_Greek_epsilonaccent")) { return 0x7b2; }
    if (std.mem.eql(u8, s, "XK_Greek_etaaccent")) { return 0x7b3; }
    if (std.mem.eql(u8, s, "XK_Greek_iotaaccent")) { return 0x7b4; }
    if (std.mem.eql(u8, s, "XK_Greek_iotadieresis")) { return 0x7b5; }
    if (std.mem.eql(u8, s, "XK_Greek_iotaaccentdieresis")) { return 0x7b6; }
    if (std.mem.eql(u8, s, "XK_Greek_omicronaccent")) { return 0x7b7; }
    if (std.mem.eql(u8, s, "XK_Greek_upsilonaccent")) { return 0x7b8; }
    if (std.mem.eql(u8, s, "XK_Greek_upsilondieresis")) { return 0x7b9; }
    if (std.mem.eql(u8, s, "XK_Greek_upsilonaccentdieresis")) { return 0x7ba; }
    if (std.mem.eql(u8, s, "XK_Greek_omegaaccent")) { return 0x7bb; }
    if (std.mem.eql(u8, s, "XK_Greek_ALPHA")) { return 0x7c1; }
    if (std.mem.eql(u8, s, "XK_Greek_BETA")) { return 0x7c2; }
    if (std.mem.eql(u8, s, "XK_Greek_GAMMA")) { return 0x7c3; }
    if (std.mem.eql(u8, s, "XK_Greek_DELTA")) { return 0x7c4; }
    if (std.mem.eql(u8, s, "XK_Greek_EPSILON")) { return 0x7c5; }
    if (std.mem.eql(u8, s, "XK_Greek_ZETA")) { return 0x7c6; }
    if (std.mem.eql(u8, s, "XK_Greek_ETA")) { return 0x7c7; }
    if (std.mem.eql(u8, s, "XK_Greek_THETA")) { return 0x7c8; }
    if (std.mem.eql(u8, s, "XK_Greek_IOTA")) { return 0x7c9; }
    if (std.mem.eql(u8, s, "XK_Greek_KAPPA")) { return 0x7ca; }
    if (std.mem.eql(u8, s, "XK_Greek_LAMDA")) { return 0x7cb; }
    if (std.mem.eql(u8, s, "XK_Greek_MU")) { return 0x7cc; }
    if (std.mem.eql(u8, s, "XK_Greek_NU")) { return 0x7cd; }
    if (std.mem.eql(u8, s, "XK_Greek_XI")) { return 0x7ce; }
    if (std.mem.eql(u8, s, "XK_Greek_OMICRON")) { return 0x7cf; }
    if (std.mem.eql(u8, s, "XK_Greek_PI")) { return 0x7d0; }
    if (std.mem.eql(u8, s, "XK_Greek_RHO")) { return 0x7d1; }
    if (std.mem.eql(u8, s, "XK_Greek_SIGMA")) { return 0x7d2; }
    if (std.mem.eql(u8, s, "XK_Greek_TAU")) { return 0x7d4; }
    if (std.mem.eql(u8, s, "XK_Greek_UPSILON")) { return 0x7d5; }
    if (std.mem.eql(u8, s, "XK_Greek_PHI")) { return 0x7d6; }
    if (std.mem.eql(u8, s, "XK_Greek_CHI")) { return 0x7d7; }
    if (std.mem.eql(u8, s, "XK_Greek_PSI")) { return 0x7d8; }
    if (std.mem.eql(u8, s, "XK_Greek_OMEGA")) { return 0x7d9; }
    if (std.mem.eql(u8, s, "XK_Greek_alpha")) { return 0x7e1; }
    if (std.mem.eql(u8, s, "XK_Greek_beta")) { return 0x7e2; }
    if (std.mem.eql(u8, s, "XK_Greek_gamma")) { return 0x7e3; }
    if (std.mem.eql(u8, s, "XK_Greek_delta")) { return 0x7e4; }
    if (std.mem.eql(u8, s, "XK_Greek_epsilon")) { return 0x7e5; }
    if (std.mem.eql(u8, s, "XK_Greek_zeta")) { return 0x7e6; }
    if (std.mem.eql(u8, s, "XK_Greek_eta")) { return 0x7e7; }
    if (std.mem.eql(u8, s, "XK_Greek_theta")) { return 0x7e8; }
    if (std.mem.eql(u8, s, "XK_Greek_iota")) { return 0x7e9; }
    if (std.mem.eql(u8, s, "XK_Greek_kappa")) { return 0x7ea; }
    if (std.mem.eql(u8, s, "XK_Greek_lamda")) { return 0x7eb; }
    if (std.mem.eql(u8, s, "XK_Greek_mu")) { return 0x7ec; }
    if (std.mem.eql(u8, s, "XK_Greek_nu")) { return 0x7ed; }
    if (std.mem.eql(u8, s, "XK_Greek_xi")) { return 0x7ee; }
    if (std.mem.eql(u8, s, "XK_Greek_omicron")) { return 0x7ef; }
    if (std.mem.eql(u8, s, "XK_Greek_pi")) { return 0x7f0; }
    if (std.mem.eql(u8, s, "XK_Greek_rho")) { return 0x7f1; }
    if (std.mem.eql(u8, s, "XK_Greek_sigma")) { return 0x7f2; }
    if (std.mem.eql(u8, s, "XK_Greek_finalsmallsigma")) { return 0x7f3; }
    if (std.mem.eql(u8, s, "XK_Greek_tau")) { return 0x7f4; }
    if (std.mem.eql(u8, s, "XK_Greek_upsilon")) { return 0x7f5; }
    if (std.mem.eql(u8, s, "XK_Greek_phi")) { return 0x7f6; }
    if (std.mem.eql(u8, s, "XK_Greek_chi")) { return 0x7f7; }
    if (std.mem.eql(u8, s, "XK_Greek_psi")) { return 0x7f8; }
    if (std.mem.eql(u8, s, "XK_Greek_omega")) { return 0x7f9; }
    if (std.mem.eql(u8, s, "XK_leftradical")) { return 0x8a1; }
    if (std.mem.eql(u8, s, "XK_topleftradical")) { return 0x8a2; }
    if (std.mem.eql(u8, s, "XK_horizconnector")) { return 0x8a3; }
    if (std.mem.eql(u8, s, "XK_topintegral")) { return 0x8a4; }
    if (std.mem.eql(u8, s, "XK_botintegral")) { return 0x8a5; }
    if (std.mem.eql(u8, s, "XK_vertconnector")) { return 0x8a6; }
    if (std.mem.eql(u8, s, "XK_topleftsqbracket")) { return 0x8a7; }
    if (std.mem.eql(u8, s, "XK_botleftsqbracket")) { return 0x8a8; }
    if (std.mem.eql(u8, s, "XK_toprightsqbracket")) { return 0x8a9; }
    if (std.mem.eql(u8, s, "XK_botrightsqbracket")) { return 0x8aa; }
    if (std.mem.eql(u8, s, "XK_topleftparens")) { return 0x8ab; }
    if (std.mem.eql(u8, s, "XK_botleftparens")) { return 0x8ac; }
    if (std.mem.eql(u8, s, "XK_toprightparens")) { return 0x8ad; }
    if (std.mem.eql(u8, s, "XK_botrightparens")) { return 0x8ae; }
    if (std.mem.eql(u8, s, "XK_leftmiddlecurlybrace")) { return 0x8af; }
    if (std.mem.eql(u8, s, "XK_rightmiddlecurlybrace")) { return 0x8b0; }
    if (std.mem.eql(u8, s, "XK_topleftsummation")) { return 0x8b1; }
    if (std.mem.eql(u8, s, "XK_botleftsummation")) { return 0x8b2; }
    if (std.mem.eql(u8, s, "XK_topvertsummationconnector")) { return 0x8b3; }
    if (std.mem.eql(u8, s, "XK_botvertsummationconnector")) { return 0x8b4; }
    if (std.mem.eql(u8, s, "XK_toprightsummation")) { return 0x8b5; }
    if (std.mem.eql(u8, s, "XK_botrightsummation")) { return 0x8b6; }
    if (std.mem.eql(u8, s, "XK_rightmiddlesummation")) { return 0x8b7; }
    if (std.mem.eql(u8, s, "XK_lessthanequal")) { return 0x8bc; }
    if (std.mem.eql(u8, s, "XK_notequal")) { return 0x8bd; }
    if (std.mem.eql(u8, s, "XK_greaterthanequal")) { return 0x8be; }
    if (std.mem.eql(u8, s, "XK_integral")) { return 0x8bf; }
    if (std.mem.eql(u8, s, "XK_therefore")) { return 0x8c0; }
    if (std.mem.eql(u8, s, "XK_variation")) { return 0x8c1; }
    if (std.mem.eql(u8, s, "XK_infinity")) { return 0x8c2; }
    if (std.mem.eql(u8, s, "XK_nabla")) { return 0x8c5; }
    if (std.mem.eql(u8, s, "XK_approximate")) { return 0x8c8; }
    if (std.mem.eql(u8, s, "XK_similarequal")) { return 0x8c9; }
    if (std.mem.eql(u8, s, "XK_ifonlyif")) { return 0x8cd; }
    if (std.mem.eql(u8, s, "XK_implies")) { return 0x8ce; }
    if (std.mem.eql(u8, s, "XK_identical")) { return 0x8cf; }
    if (std.mem.eql(u8, s, "XK_radical")) { return 0x8d6; }
    if (std.mem.eql(u8, s, "XK_includedin")) { return 0x8da; }
    if (std.mem.eql(u8, s, "XK_includes")) { return 0x8db; }
    if (std.mem.eql(u8, s, "XK_intersection")) { return 0x8dc; }
    if (std.mem.eql(u8, s, "XK_union")) { return 0x8dd; }
    if (std.mem.eql(u8, s, "XK_logicaland")) { return 0x8de; }
    if (std.mem.eql(u8, s, "XK_logicalor")) { return 0x8df; }
    if (std.mem.eql(u8, s, "XK_partialderivative")) { return 0x8ef; }
    if (std.mem.eql(u8, s, "XK_function")) { return 0x8f6; }
    if (std.mem.eql(u8, s, "XK_leftarrow")) { return 0x8fb; }
    if (std.mem.eql(u8, s, "XK_uparrow")) { return 0x8fc; }
    if (std.mem.eql(u8, s, "XK_rightarrow")) { return 0x8fd; }
    if (std.mem.eql(u8, s, "XK_downarrow")) { return 0x8fe; }
    if (std.mem.eql(u8, s, "XK_blank")) { return 0x9df; }
    if (std.mem.eql(u8, s, "XK_soliddiamond")) { return 0x9e0; }
    if (std.mem.eql(u8, s, "XK_checkerboard")) { return 0x9e1; }
    if (std.mem.eql(u8, s, "XK_ht")) { return 0x9e2; }
    if (std.mem.eql(u8, s, "XK_ff")) { return 0x9e3; }
    if (std.mem.eql(u8, s, "XK_cr")) { return 0x9e4; }
    if (std.mem.eql(u8, s, "XK_lf")) { return 0x9e5; }
    if (std.mem.eql(u8, s, "XK_nl")) { return 0x9e8; }
    if (std.mem.eql(u8, s, "XK_vt")) { return 0x9e9; }
    if (std.mem.eql(u8, s, "XK_lowrightcorner")) { return 0x9ea; }
    if (std.mem.eql(u8, s, "XK_uprightcorner")) { return 0x9eb; }
    if (std.mem.eql(u8, s, "XK_upleftcorner")) { return 0x9ec; }
    if (std.mem.eql(u8, s, "XK_lowleftcorner")) { return 0x9ed; }
    if (std.mem.eql(u8, s, "XK_crossinglines")) { return 0x9ee; }
    if (std.mem.eql(u8, s, "XK_horizlinescan1")) { return 0x9ef; }
    if (std.mem.eql(u8, s, "XK_horizlinescan3")) { return 0x9f0; }
    if (std.mem.eql(u8, s, "XK_horizlinescan5")) { return 0x9f1; }
    if (std.mem.eql(u8, s, "XK_horizlinescan7")) { return 0x9f2; }
    if (std.mem.eql(u8, s, "XK_horizlinescan9")) { return 0x9f3; }
    if (std.mem.eql(u8, s, "XK_leftt")) { return 0x9f4; }
    if (std.mem.eql(u8, s, "XK_rightt")) { return 0x9f5; }
    if (std.mem.eql(u8, s, "XK_bott")) { return 0x9f6; }
    if (std.mem.eql(u8, s, "XK_topt")) { return 0x9f7; }
    if (std.mem.eql(u8, s, "XK_vertbar")) { return 0x9f8; }
    if (std.mem.eql(u8, s, "XK_emspace")) { return 0xaa1; }
    if (std.mem.eql(u8, s, "XK_enspace")) { return 0xaa2; }
    if (std.mem.eql(u8, s, "XK_em3space")) { return 0xaa3; }
    if (std.mem.eql(u8, s, "XK_em4space")) { return 0xaa4; }
    if (std.mem.eql(u8, s, "XK_digitspace")) { return 0xaa5; }
    if (std.mem.eql(u8, s, "XK_punctspace")) { return 0xaa6; }
    if (std.mem.eql(u8, s, "XK_thinspace")) { return 0xaa7; }
    if (std.mem.eql(u8, s, "XK_hairspace")) { return 0xaa8; }
    if (std.mem.eql(u8, s, "XK_emdash")) { return 0xaa9; }
    if (std.mem.eql(u8, s, "XK_endash")) { return 0xaaa; }
    if (std.mem.eql(u8, s, "XK_signifblank")) { return 0xaac; }
    if (std.mem.eql(u8, s, "XK_ellipsis")) { return 0xaae; }
    if (std.mem.eql(u8, s, "XK_doubbaselinedot")) { return 0xaaf; }
    if (std.mem.eql(u8, s, "XK_onethird")) { return 0xab0; }
    if (std.mem.eql(u8, s, "XK_twothirds")) { return 0xab1; }
    if (std.mem.eql(u8, s, "XK_onefifth")) { return 0xab2; }
    if (std.mem.eql(u8, s, "XK_twofifths")) { return 0xab3; }
    if (std.mem.eql(u8, s, "XK_threefifths")) { return 0xab4; }
    if (std.mem.eql(u8, s, "XK_fourfifths")) { return 0xab5; }
    if (std.mem.eql(u8, s, "XK_onesixth")) { return 0xab6; }
    if (std.mem.eql(u8, s, "XK_fivesixths")) { return 0xab7; }
    if (std.mem.eql(u8, s, "XK_careof")) { return 0xab8; }
    if (std.mem.eql(u8, s, "XK_figdash")) { return 0xabb; }
    if (std.mem.eql(u8, s, "XK_leftanglebracket")) { return 0xabc; }
    if (std.mem.eql(u8, s, "XK_decimalpoint")) { return 0xabd; }
    if (std.mem.eql(u8, s, "XK_rightanglebracket")) { return 0xabe; }
    if (std.mem.eql(u8, s, "XK_marker")) { return 0xabf; }
    if (std.mem.eql(u8, s, "XK_oneeighth")) { return 0xac3; }
    if (std.mem.eql(u8, s, "XK_threeeighths")) { return 0xac4; }
    if (std.mem.eql(u8, s, "XK_fiveeighths")) { return 0xac5; }
    if (std.mem.eql(u8, s, "XK_seveneighths")) { return 0xac6; }
    if (std.mem.eql(u8, s, "XK_trademark")) { return 0xac9; }
    if (std.mem.eql(u8, s, "XK_signaturemark")) { return 0xaca; }
    if (std.mem.eql(u8, s, "XK_trademarkincircle")) { return 0xacb; }
    if (std.mem.eql(u8, s, "XK_leftopentriangle")) { return 0xacc; }
    if (std.mem.eql(u8, s, "XK_rightopentriangle")) { return 0xacd; }
    if (std.mem.eql(u8, s, "XK_emopencircle")) { return 0xace; }
    if (std.mem.eql(u8, s, "XK_emopenrectangle")) { return 0xacf; }
    if (std.mem.eql(u8, s, "XK_leftsinglequotemark")) { return 0xad0; }
    if (std.mem.eql(u8, s, "XK_rightsinglequotemark")) { return 0xad1; }
    if (std.mem.eql(u8, s, "XK_leftdoublequotemark")) { return 0xad2; }
    if (std.mem.eql(u8, s, "XK_rightdoublequotemark")) { return 0xad3; }
    if (std.mem.eql(u8, s, "XK_prescription")) { return 0xad4; }
    if (std.mem.eql(u8, s, "XK_permille")) { return 0xad5; }
    if (std.mem.eql(u8, s, "XK_minutes")) { return 0xad6; }
    if (std.mem.eql(u8, s, "XK_seconds")) { return 0xad7; }
    if (std.mem.eql(u8, s, "XK_latincross")) { return 0xad9; }
    if (std.mem.eql(u8, s, "XK_hexagram")) { return 0xada; }
    if (std.mem.eql(u8, s, "XK_filledrectbullet")) { return 0xadb; }
    if (std.mem.eql(u8, s, "XK_filledlefttribullet")) { return 0xadc; }
    if (std.mem.eql(u8, s, "XK_filledrighttribullet")) { return 0xadd; }
    if (std.mem.eql(u8, s, "XK_emfilledcircle")) { return 0xade; }
    if (std.mem.eql(u8, s, "XK_emfilledrect")) { return 0xadf; }
    if (std.mem.eql(u8, s, "XK_enopencircbullet")) { return 0xae0; }
    if (std.mem.eql(u8, s, "XK_enopensquarebullet")) { return 0xae1; }
    if (std.mem.eql(u8, s, "XK_openrectbullet")) { return 0xae2; }
    if (std.mem.eql(u8, s, "XK_opentribulletup")) { return 0xae3; }
    if (std.mem.eql(u8, s, "XK_opentribulletdown")) { return 0xae4; }
    if (std.mem.eql(u8, s, "XK_openstar")) { return 0xae5; }
    if (std.mem.eql(u8, s, "XK_enfilledcircbullet")) { return 0xae6; }
    if (std.mem.eql(u8, s, "XK_enfilledsqbullet")) { return 0xae7; }
    if (std.mem.eql(u8, s, "XK_filledtribulletup")) { return 0xae8; }
    if (std.mem.eql(u8, s, "XK_filledtribulletdown")) { return 0xae9; }
    if (std.mem.eql(u8, s, "XK_leftpointer")) { return 0xaea; }
    if (std.mem.eql(u8, s, "XK_rightpointer")) { return 0xaeb; }
    if (std.mem.eql(u8, s, "XK_club")) { return 0xaec; }
    if (std.mem.eql(u8, s, "XK_diamond")) { return 0xaed; }
    if (std.mem.eql(u8, s, "XK_heart")) { return 0xaee; }
    if (std.mem.eql(u8, s, "XK_maltesecross")) { return 0xaf0; }
    if (std.mem.eql(u8, s, "XK_dagger")) { return 0xaf1; }
    if (std.mem.eql(u8, s, "XK_doubledagger")) { return 0xaf2; }
    if (std.mem.eql(u8, s, "XK_checkmark")) { return 0xaf3; }
    if (std.mem.eql(u8, s, "XK_ballotcross")) { return 0xaf4; }
    if (std.mem.eql(u8, s, "XK_musicalsharp")) { return 0xaf5; }
    if (std.mem.eql(u8, s, "XK_musicalflat")) { return 0xaf6; }
    if (std.mem.eql(u8, s, "XK_malesymbol")) { return 0xaf7; }
    if (std.mem.eql(u8, s, "XK_femalesymbol")) { return 0xaf8; }
    if (std.mem.eql(u8, s, "XK_telephone")) { return 0xaf9; }
    if (std.mem.eql(u8, s, "XK_telephonerecorder")) { return 0xafa; }
    if (std.mem.eql(u8, s, "XK_phonographcopyright")) { return 0xafb; }
    if (std.mem.eql(u8, s, "XK_caret")) { return 0xafc; }
    if (std.mem.eql(u8, s, "XK_singlelowquotemark")) { return 0xafd; }
    if (std.mem.eql(u8, s, "XK_doublelowquotemark")) { return 0xafe; }
    if (std.mem.eql(u8, s, "XK_cursor")) { return 0xaff; }
    if (std.mem.eql(u8, s, "XK_leftcaret")) { return 0xba3; }
    if (std.mem.eql(u8, s, "XK_rightcaret")) { return 0xba6; }
    if (std.mem.eql(u8, s, "XK_downcaret")) { return 0xba8; }
    if (std.mem.eql(u8, s, "XK_upcaret")) { return 0xba9; }
    if (std.mem.eql(u8, s, "XK_overbar")) { return 0xbc0; }
    if (std.mem.eql(u8, s, "XK_downtack")) { return 0xbc2; }
    if (std.mem.eql(u8, s, "XK_upshoe")) { return 0xbc3; }
    if (std.mem.eql(u8, s, "XK_downstile")) { return 0xbc4; }
    if (std.mem.eql(u8, s, "XK_underbar")) { return 0xbc6; }
    if (std.mem.eql(u8, s, "XK_jot")) { return 0xbca; }
    if (std.mem.eql(u8, s, "XK_quad")) { return 0xbcc; }
    if (std.mem.eql(u8, s, "XK_uptack")) { return 0xbce; }
    if (std.mem.eql(u8, s, "XK_circle")) { return 0xbcf; }
    if (std.mem.eql(u8, s, "XK_upstile")) { return 0xbd3; }
    if (std.mem.eql(u8, s, "XK_downshoe")) { return 0xbd6; }
    if (std.mem.eql(u8, s, "XK_rightshoe")) { return 0xbd8; }
    if (std.mem.eql(u8, s, "XK_leftshoe")) { return 0xbda; }
    if (std.mem.eql(u8, s, "XK_lefttack")) { return 0xbdc; }
    if (std.mem.eql(u8, s, "XK_righttack")) { return 0xbfc; }
    if (std.mem.eql(u8, s, "XK_hebrew_doublelowline")) { return 0xcdf; }
    if (std.mem.eql(u8, s, "XK_hebrew_aleph")) { return 0xce0; }
    if (std.mem.eql(u8, s, "XK_hebrew_bet")) { return 0xce1; }
    if (std.mem.eql(u8, s, "XK_hebrew_gimel")) { return 0xce2; }
    if (std.mem.eql(u8, s, "XK_hebrew_dalet")) { return 0xce3; }
    if (std.mem.eql(u8, s, "XK_hebrew_he")) { return 0xce4; }
    if (std.mem.eql(u8, s, "XK_hebrew_waw")) { return 0xce5; }
    if (std.mem.eql(u8, s, "XK_hebrew_zain")) { return 0xce6; }
    if (std.mem.eql(u8, s, "XK_hebrew_chet")) { return 0xce7; }
    if (std.mem.eql(u8, s, "XK_hebrew_tet")) { return 0xce8; }
    if (std.mem.eql(u8, s, "XK_hebrew_yod")) { return 0xce9; }
    if (std.mem.eql(u8, s, "XK_hebrew_finalkaph")) { return 0xcea; }
    if (std.mem.eql(u8, s, "XK_hebrew_kaph")) { return 0xceb; }
    if (std.mem.eql(u8, s, "XK_hebrew_lamed")) { return 0xcec; }
    if (std.mem.eql(u8, s, "XK_hebrew_finalmem")) { return 0xced; }
    if (std.mem.eql(u8, s, "XK_hebrew_mem")) { return 0xcee; }
    if (std.mem.eql(u8, s, "XK_hebrew_finalnun")) { return 0xcef; }
    if (std.mem.eql(u8, s, "XK_hebrew_nun")) { return 0xcf0; }
    if (std.mem.eql(u8, s, "XK_hebrew_samech")) { return 0xcf1; }
    if (std.mem.eql(u8, s, "XK_hebrew_ayin")) { return 0xcf2; }
    if (std.mem.eql(u8, s, "XK_hebrew_finalpe")) { return 0xcf3; }
    if (std.mem.eql(u8, s, "XK_hebrew_pe")) { return 0xcf4; }
    if (std.mem.eql(u8, s, "XK_hebrew_finalzade")) { return 0xcf5; }
    if (std.mem.eql(u8, s, "XK_hebrew_zade")) { return 0xcf6; }
    if (std.mem.eql(u8, s, "XK_hebrew_qoph")) { return 0xcf7; }
    if (std.mem.eql(u8, s, "XK_hebrew_resh")) { return 0xcf8; }
    if (std.mem.eql(u8, s, "XK_hebrew_shin")) { return 0xcf9; }
    if (std.mem.eql(u8, s, "XK_hebrew_taw")) { return 0xcfa; }
    if (std.mem.eql(u8, s, "XK_Thai_kokai")) { return 0xda1; }
    if (std.mem.eql(u8, s, "XK_Thai_khokhai")) { return 0xda2; }
    if (std.mem.eql(u8, s, "XK_Thai_khokhuat")) { return 0xda3; }
    if (std.mem.eql(u8, s, "XK_Thai_khokhwai")) { return 0xda4; }
    if (std.mem.eql(u8, s, "XK_Thai_khokhon")) { return 0xda5; }
    if (std.mem.eql(u8, s, "XK_Thai_khorakhang")) { return 0xda6; }
    if (std.mem.eql(u8, s, "XK_Thai_ngongu")) { return 0xda7; }
    if (std.mem.eql(u8, s, "XK_Thai_chochan")) { return 0xda8; }
    if (std.mem.eql(u8, s, "XK_Thai_choching")) { return 0xda9; }
    if (std.mem.eql(u8, s, "XK_Thai_chochang")) { return 0xdaa; }
    if (std.mem.eql(u8, s, "XK_Thai_soso")) { return 0xdab; }
    if (std.mem.eql(u8, s, "XK_Thai_chochoe")) { return 0xdac; }
    if (std.mem.eql(u8, s, "XK_Thai_yoying")) { return 0xdad; }
    if (std.mem.eql(u8, s, "XK_Thai_dochada")) { return 0xdae; }
    if (std.mem.eql(u8, s, "XK_Thai_topatak")) { return 0xdaf; }
    if (std.mem.eql(u8, s, "XK_Thai_thothan")) { return 0xdb0; }
    if (std.mem.eql(u8, s, "XK_Thai_thonangmontho")) { return 0xdb1; }
    if (std.mem.eql(u8, s, "XK_Thai_thophuthao")) { return 0xdb2; }
    if (std.mem.eql(u8, s, "XK_Thai_nonen")) { return 0xdb3; }
    if (std.mem.eql(u8, s, "XK_Thai_dodek")) { return 0xdb4; }
    if (std.mem.eql(u8, s, "XK_Thai_totao")) { return 0xdb5; }
    if (std.mem.eql(u8, s, "XK_Thai_thothung")) { return 0xdb6; }
    if (std.mem.eql(u8, s, "XK_Thai_thothahan")) { return 0xdb7; }
    if (std.mem.eql(u8, s, "XK_Thai_thothong")) { return 0xdb8; }
    if (std.mem.eql(u8, s, "XK_Thai_nonu")) { return 0xdb9; }
    if (std.mem.eql(u8, s, "XK_Thai_bobaimai")) { return 0xdba; }
    if (std.mem.eql(u8, s, "XK_Thai_popla")) { return 0xdbb; }
    if (std.mem.eql(u8, s, "XK_Thai_phophung")) { return 0xdbc; }
    if (std.mem.eql(u8, s, "XK_Thai_fofa")) { return 0xdbd; }
    if (std.mem.eql(u8, s, "XK_Thai_phophan")) { return 0xdbe; }
    if (std.mem.eql(u8, s, "XK_Thai_fofan")) { return 0xdbf; }
    if (std.mem.eql(u8, s, "XK_Thai_phosamphao")) { return 0xdc0; }
    if (std.mem.eql(u8, s, "XK_Thai_moma")) { return 0xdc1; }
    if (std.mem.eql(u8, s, "XK_Thai_yoyak")) { return 0xdc2; }
    if (std.mem.eql(u8, s, "XK_Thai_rorua")) { return 0xdc3; }
    if (std.mem.eql(u8, s, "XK_Thai_ru")) { return 0xdc4; }
    if (std.mem.eql(u8, s, "XK_Thai_loling")) { return 0xdc5; }
    if (std.mem.eql(u8, s, "XK_Thai_lu")) { return 0xdc6; }
    if (std.mem.eql(u8, s, "XK_Thai_wowaen")) { return 0xdc7; }
    if (std.mem.eql(u8, s, "XK_Thai_sosala")) { return 0xdc8; }
    if (std.mem.eql(u8, s, "XK_Thai_sorusi")) { return 0xdc9; }
    if (std.mem.eql(u8, s, "XK_Thai_sosua")) { return 0xdca; }
    if (std.mem.eql(u8, s, "XK_Thai_hohip")) { return 0xdcb; }
    if (std.mem.eql(u8, s, "XK_Thai_lochula")) { return 0xdcc; }
    if (std.mem.eql(u8, s, "XK_Thai_oang")) { return 0xdcd; }
    if (std.mem.eql(u8, s, "XK_Thai_honokhuk")) { return 0xdce; }
    if (std.mem.eql(u8, s, "XK_Thai_paiyannoi")) { return 0xdcf; }
    if (std.mem.eql(u8, s, "XK_Thai_saraa")) { return 0xdd0; }
    if (std.mem.eql(u8, s, "XK_Thai_maihanakat")) { return 0xdd1; }
    if (std.mem.eql(u8, s, "XK_Thai_saraaa")) { return 0xdd2; }
    if (std.mem.eql(u8, s, "XK_Thai_saraam")) { return 0xdd3; }
    if (std.mem.eql(u8, s, "XK_Thai_sarai")) { return 0xdd4; }
    if (std.mem.eql(u8, s, "XK_Thai_saraii")) { return 0xdd5; }
    if (std.mem.eql(u8, s, "XK_Thai_saraue")) { return 0xdd6; }
    if (std.mem.eql(u8, s, "XK_Thai_sarauee")) { return 0xdd7; }
    if (std.mem.eql(u8, s, "XK_Thai_sarau")) { return 0xdd8; }
    if (std.mem.eql(u8, s, "XK_Thai_sarauu")) { return 0xdd9; }
    if (std.mem.eql(u8, s, "XK_Thai_phinthu")) { return 0xdda; }
    if (std.mem.eql(u8, s, "XK_Thai_maihanakat_maitho")) { return 0xdde; }
    if (std.mem.eql(u8, s, "XK_Thai_baht")) { return 0xddf; }
    if (std.mem.eql(u8, s, "XK_Thai_sarae")) { return 0xde0; }
    if (std.mem.eql(u8, s, "XK_Thai_saraae")) { return 0xde1; }
    if (std.mem.eql(u8, s, "XK_Thai_sarao")) { return 0xde2; }
    if (std.mem.eql(u8, s, "XK_Thai_saraaimaimuan")) { return 0xde3; }
    if (std.mem.eql(u8, s, "XK_Thai_saraaimaimalai")) { return 0xde4; }
    if (std.mem.eql(u8, s, "XK_Thai_lakkhangyao")) { return 0xde5; }
    if (std.mem.eql(u8, s, "XK_Thai_maiyamok")) { return 0xde6; }
    if (std.mem.eql(u8, s, "XK_Thai_maitaikhu")) { return 0xde7; }
    if (std.mem.eql(u8, s, "XK_Thai_maiek")) { return 0xde8; }
    if (std.mem.eql(u8, s, "XK_Thai_maitho")) { return 0xde9; }
    if (std.mem.eql(u8, s, "XK_Thai_maitri")) { return 0xdea; }
    if (std.mem.eql(u8, s, "XK_Thai_maichattawa")) { return 0xdeb; }
    if (std.mem.eql(u8, s, "XK_Thai_thanthakhat")) { return 0xdec; }
    if (std.mem.eql(u8, s, "XK_Thai_nikhahit")) { return 0xded; }
    if (std.mem.eql(u8, s, "XK_Thai_leksun")) { return 0xdf0; }
    if (std.mem.eql(u8, s, "XK_Thai_leknung")) { return 0xdf1; }
    if (std.mem.eql(u8, s, "XK_Thai_leksong")) { return 0xdf2; }
    if (std.mem.eql(u8, s, "XK_Thai_leksam")) { return 0xdf3; }
    if (std.mem.eql(u8, s, "XK_Thai_leksi")) { return 0xdf4; }
    if (std.mem.eql(u8, s, "XK_Thai_lekha")) { return 0xdf5; }
    if (std.mem.eql(u8, s, "XK_Thai_lekhok")) { return 0xdf6; }
    if (std.mem.eql(u8, s, "XK_Thai_lekchet")) { return 0xdf7; }
    if (std.mem.eql(u8, s, "XK_Thai_lekpaet")) { return 0xdf8; }
    if (std.mem.eql(u8, s, "XK_Thai_lekkao")) { return 0xdf9; }
    if (std.mem.eql(u8, s, "XK_Hangul")) { return 0xff31; }
    if (std.mem.eql(u8, s, "XK_Hangul_Start")) { return 0xff32; }
    if (std.mem.eql(u8, s, "XK_Hangul_End")) { return 0xff33; }
    if (std.mem.eql(u8, s, "XK_Hangul_Hanja")) { return 0xff34; }
    if (std.mem.eql(u8, s, "XK_Hangul_Jamo")) { return 0xff35; }
    if (std.mem.eql(u8, s, "XK_Hangul_Romaja")) { return 0xff36; }
    if (std.mem.eql(u8, s, "XK_Hangul_Jeonja")) { return 0xff38; }
    if (std.mem.eql(u8, s, "XK_Hangul_Banja")) { return 0xff39; }
    if (std.mem.eql(u8, s, "XK_Hangul_PreHanja")) { return 0xff3a; }
    if (std.mem.eql(u8, s, "XK_Hangul_PostHanja")) { return 0xff3b; }
    if (std.mem.eql(u8, s, "XK_Hangul_Special")) { return 0xff3f; }
    if (std.mem.eql(u8, s, "XK_Hangul_Kiyeog")) { return 0xea1; }
    if (std.mem.eql(u8, s, "XK_Hangul_SsangKiyeog")) { return 0xea2; }
    if (std.mem.eql(u8, s, "XK_Hangul_KiyeogSios")) { return 0xea3; }
    if (std.mem.eql(u8, s, "XK_Hangul_Nieun")) { return 0xea4; }
    if (std.mem.eql(u8, s, "XK_Hangul_NieunJieuj")) { return 0xea5; }
    if (std.mem.eql(u8, s, "XK_Hangul_NieunHieuh")) { return 0xea6; }
    if (std.mem.eql(u8, s, "XK_Hangul_Dikeud")) { return 0xea7; }
    if (std.mem.eql(u8, s, "XK_Hangul_SsangDikeud")) { return 0xea8; }
    if (std.mem.eql(u8, s, "XK_Hangul_Rieul")) { return 0xea9; }
    if (std.mem.eql(u8, s, "XK_Hangul_RieulKiyeog")) { return 0xeaa; }
    if (std.mem.eql(u8, s, "XK_Hangul_RieulMieum")) { return 0xeab; }
    if (std.mem.eql(u8, s, "XK_Hangul_RieulPieub")) { return 0xeac; }
    if (std.mem.eql(u8, s, "XK_Hangul_RieulSios")) { return 0xead; }
    if (std.mem.eql(u8, s, "XK_Hangul_RieulTieut")) { return 0xeae; }
    if (std.mem.eql(u8, s, "XK_Hangul_RieulPhieuf")) { return 0xeaf; }
    if (std.mem.eql(u8, s, "XK_Hangul_RieulHieuh")) { return 0xeb0; }
    if (std.mem.eql(u8, s, "XK_Hangul_Mieum")) { return 0xeb1; }
    if (std.mem.eql(u8, s, "XK_Hangul_Pieub")) { return 0xeb2; }
    if (std.mem.eql(u8, s, "XK_Hangul_SsangPieub")) { return 0xeb3; }
    if (std.mem.eql(u8, s, "XK_Hangul_PieubSios")) { return 0xeb4; }
    if (std.mem.eql(u8, s, "XK_Hangul_Sios")) { return 0xeb5; }
    if (std.mem.eql(u8, s, "XK_Hangul_SsangSios")) { return 0xeb6; }
    if (std.mem.eql(u8, s, "XK_Hangul_Ieung")) { return 0xeb7; }
    if (std.mem.eql(u8, s, "XK_Hangul_Jieuj")) { return 0xeb8; }
    if (std.mem.eql(u8, s, "XK_Hangul_SsangJieuj")) { return 0xeb9; }
    if (std.mem.eql(u8, s, "XK_Hangul_Cieuc")) { return 0xeba; }
    if (std.mem.eql(u8, s, "XK_Hangul_Khieuq")) { return 0xebb; }
    if (std.mem.eql(u8, s, "XK_Hangul_Tieut")) { return 0xebc; }
    if (std.mem.eql(u8, s, "XK_Hangul_Phieuf")) { return 0xebd; }
    if (std.mem.eql(u8, s, "XK_Hangul_Hieuh")) { return 0xebe; }
    if (std.mem.eql(u8, s, "XK_Hangul_A")) { return 0xebf; }
    if (std.mem.eql(u8, s, "XK_Hangul_AE")) { return 0xec0; }
    if (std.mem.eql(u8, s, "XK_Hangul_YA")) { return 0xec1; }
    if (std.mem.eql(u8, s, "XK_Hangul_YAE")) { return 0xec2; }
    if (std.mem.eql(u8, s, "XK_Hangul_EO")) { return 0xec3; }
    if (std.mem.eql(u8, s, "XK_Hangul_E")) { return 0xec4; }
    if (std.mem.eql(u8, s, "XK_Hangul_YEO")) { return 0xec5; }
    if (std.mem.eql(u8, s, "XK_Hangul_YE")) { return 0xec6; }
    if (std.mem.eql(u8, s, "XK_Hangul_O")) { return 0xec7; }
    if (std.mem.eql(u8, s, "XK_Hangul_WA")) { return 0xec8; }
    if (std.mem.eql(u8, s, "XK_Hangul_WAE")) { return 0xec9; }
    if (std.mem.eql(u8, s, "XK_Hangul_OE")) { return 0xeca; }
    if (std.mem.eql(u8, s, "XK_Hangul_YO")) { return 0xecb; }
    if (std.mem.eql(u8, s, "XK_Hangul_U")) { return 0xecc; }
    if (std.mem.eql(u8, s, "XK_Hangul_WEO")) { return 0xecd; }
    if (std.mem.eql(u8, s, "XK_Hangul_WE")) { return 0xece; }
    if (std.mem.eql(u8, s, "XK_Hangul_WI")) { return 0xecf; }
    if (std.mem.eql(u8, s, "XK_Hangul_YU")) { return 0xed0; }
    if (std.mem.eql(u8, s, "XK_Hangul_EU")) { return 0xed1; }
    if (std.mem.eql(u8, s, "XK_Hangul_YI")) { return 0xed2; }
    if (std.mem.eql(u8, s, "XK_Hangul_I")) { return 0xed3; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Kiyeog")) { return 0xed4; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_SsangKiyeog")) { return 0xed5; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_KiyeogSios")) { return 0xed6; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Nieun")) { return 0xed7; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_NieunJieuj")) { return 0xed8; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_NieunHieuh")) { return 0xed9; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Dikeud")) { return 0xeda; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Rieul")) { return 0xedb; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_RieulKiyeog")) { return 0xedc; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_RieulMieum")) { return 0xedd; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_RieulPieub")) { return 0xede; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_RieulSios")) { return 0xedf; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_RieulTieut")) { return 0xee0; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_RieulPhieuf")) { return 0xee1; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_RieulHieuh")) { return 0xee2; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Mieum")) { return 0xee3; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Pieub")) { return 0xee4; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_PieubSios")) { return 0xee5; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Sios")) { return 0xee6; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_SsangSios")) { return 0xee7; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Ieung")) { return 0xee8; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Jieuj")) { return 0xee9; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Cieuc")) { return 0xeea; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Khieuq")) { return 0xeeb; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Tieut")) { return 0xeec; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Phieuf")) { return 0xeed; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_Hieuh")) { return 0xeee; }
    if (std.mem.eql(u8, s, "XK_Hangul_RieulYeorinHieuh")) { return 0xeef; }
    if (std.mem.eql(u8, s, "XK_Hangul_SunkyeongeumMieum")) { return 0xef0; }
    if (std.mem.eql(u8, s, "XK_Hangul_SunkyeongeumPieub")) { return 0xef1; }
    if (std.mem.eql(u8, s, "XK_Hangul_PanSios")) { return 0xef2; }
    if (std.mem.eql(u8, s, "XK_Hangul_KkogjiDalrinIeung")) { return 0xef3; }
    if (std.mem.eql(u8, s, "XK_Hangul_SunkyeongeumPhieuf")) { return 0xef4; }
    if (std.mem.eql(u8, s, "XK_Hangul_YeorinHieuh")) { return 0xef5; }
    if (std.mem.eql(u8, s, "XK_Hangul_AraeA")) { return 0xef6; }
    if (std.mem.eql(u8, s, "XK_Hangul_AraeAE")) { return 0xef7; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_PanSios")) { return 0xef8; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_KkogjiDalrinIeung")) { return 0xef9; }
    if (std.mem.eql(u8, s, "XK_Hangul_J_YeorinHieuh")) { return 0xefa; }
    if (std.mem.eql(u8, s, "XK_Korean_Won")) { return 0xeff; }
    if (std.mem.eql(u8, s, "XK_Armenian_ligature_ew")) { return 0x1000587; }
    if (std.mem.eql(u8, s, "XK_Armenian_full_stop")) { return 0x1000589; }
    if (std.mem.eql(u8, s, "XK_Armenian_separation_mark")) { return 0x100055d; }
    if (std.mem.eql(u8, s, "XK_Armenian_hyphen")) { return 0x100058a; }
    if (std.mem.eql(u8, s, "XK_Armenian_exclam")) { return 0x100055c; }
    if (std.mem.eql(u8, s, "XK_Armenian_accent")) { return 0x100055b; }
    if (std.mem.eql(u8, s, "XK_Armenian_question")) { return 0x100055e; }
    if (std.mem.eql(u8, s, "XK_Armenian_AYB")) { return 0x1000531; }
    if (std.mem.eql(u8, s, "XK_Armenian_ayb")) { return 0x1000561; }
    if (std.mem.eql(u8, s, "XK_Armenian_BEN")) { return 0x1000532; }
    if (std.mem.eql(u8, s, "XK_Armenian_ben")) { return 0x1000562; }
    if (std.mem.eql(u8, s, "XK_Armenian_GIM")) { return 0x1000533; }
    if (std.mem.eql(u8, s, "XK_Armenian_gim")) { return 0x1000563; }
    if (std.mem.eql(u8, s, "XK_Armenian_DA")) { return 0x1000534; }
    if (std.mem.eql(u8, s, "XK_Armenian_da")) { return 0x1000564; }
    if (std.mem.eql(u8, s, "XK_Armenian_YECH")) { return 0x1000535; }
    if (std.mem.eql(u8, s, "XK_Armenian_yech")) { return 0x1000565; }
    if (std.mem.eql(u8, s, "XK_Armenian_ZA")) { return 0x1000536; }
    if (std.mem.eql(u8, s, "XK_Armenian_za")) { return 0x1000566; }
    if (std.mem.eql(u8, s, "XK_Armenian_E")) { return 0x1000537; }
    if (std.mem.eql(u8, s, "XK_Armenian_e")) { return 0x1000567; }
    if (std.mem.eql(u8, s, "XK_Armenian_AT")) { return 0x1000538; }
    if (std.mem.eql(u8, s, "XK_Armenian_at")) { return 0x1000568; }
    if (std.mem.eql(u8, s, "XK_Armenian_TO")) { return 0x1000539; }
    if (std.mem.eql(u8, s, "XK_Armenian_to")) { return 0x1000569; }
    if (std.mem.eql(u8, s, "XK_Armenian_ZHE")) { return 0x100053a; }
    if (std.mem.eql(u8, s, "XK_Armenian_zhe")) { return 0x100056a; }
    if (std.mem.eql(u8, s, "XK_Armenian_INI")) { return 0x100053b; }
    if (std.mem.eql(u8, s, "XK_Armenian_ini")) { return 0x100056b; }
    if (std.mem.eql(u8, s, "XK_Armenian_LYUN")) { return 0x100053c; }
    if (std.mem.eql(u8, s, "XK_Armenian_lyun")) { return 0x100056c; }
    if (std.mem.eql(u8, s, "XK_Armenian_KHE")) { return 0x100053d; }
    if (std.mem.eql(u8, s, "XK_Armenian_khe")) { return 0x100056d; }
    if (std.mem.eql(u8, s, "XK_Armenian_TSA")) { return 0x100053e; }
    if (std.mem.eql(u8, s, "XK_Armenian_tsa")) { return 0x100056e; }
    if (std.mem.eql(u8, s, "XK_Armenian_KEN")) { return 0x100053f; }
    if (std.mem.eql(u8, s, "XK_Armenian_ken")) { return 0x100056f; }
    if (std.mem.eql(u8, s, "XK_Armenian_HO")) { return 0x1000540; }
    if (std.mem.eql(u8, s, "XK_Armenian_ho")) { return 0x1000570; }
    if (std.mem.eql(u8, s, "XK_Armenian_DZA")) { return 0x1000541; }
    if (std.mem.eql(u8, s, "XK_Armenian_dza")) { return 0x1000571; }
    if (std.mem.eql(u8, s, "XK_Armenian_GHAT")) { return 0x1000542; }
    if (std.mem.eql(u8, s, "XK_Armenian_ghat")) { return 0x1000572; }
    if (std.mem.eql(u8, s, "XK_Armenian_TCHE")) { return 0x1000543; }
    if (std.mem.eql(u8, s, "XK_Armenian_tche")) { return 0x1000573; }
    if (std.mem.eql(u8, s, "XK_Armenian_MEN")) { return 0x1000544; }
    if (std.mem.eql(u8, s, "XK_Armenian_men")) { return 0x1000574; }
    if (std.mem.eql(u8, s, "XK_Armenian_HI")) { return 0x1000545; }
    if (std.mem.eql(u8, s, "XK_Armenian_hi")) { return 0x1000575; }
    if (std.mem.eql(u8, s, "XK_Armenian_NU")) { return 0x1000546; }
    if (std.mem.eql(u8, s, "XK_Armenian_nu")) { return 0x1000576; }
    if (std.mem.eql(u8, s, "XK_Armenian_SHA")) { return 0x1000547; }
    if (std.mem.eql(u8, s, "XK_Armenian_sha")) { return 0x1000577; }
    if (std.mem.eql(u8, s, "XK_Armenian_VO")) { return 0x1000548; }
    if (std.mem.eql(u8, s, "XK_Armenian_vo")) { return 0x1000578; }
    if (std.mem.eql(u8, s, "XK_Armenian_CHA")) { return 0x1000549; }
    if (std.mem.eql(u8, s, "XK_Armenian_cha")) { return 0x1000579; }
    if (std.mem.eql(u8, s, "XK_Armenian_PE")) { return 0x100054a; }
    if (std.mem.eql(u8, s, "XK_Armenian_pe")) { return 0x100057a; }
    if (std.mem.eql(u8, s, "XK_Armenian_JE")) { return 0x100054b; }
    if (std.mem.eql(u8, s, "XK_Armenian_je")) { return 0x100057b; }
    if (std.mem.eql(u8, s, "XK_Armenian_RA")) { return 0x100054c; }
    if (std.mem.eql(u8, s, "XK_Armenian_ra")) { return 0x100057c; }
    if (std.mem.eql(u8, s, "XK_Armenian_SE")) { return 0x100054d; }
    if (std.mem.eql(u8, s, "XK_Armenian_se")) { return 0x100057d; }
    if (std.mem.eql(u8, s, "XK_Armenian_VEV")) { return 0x100054e; }
    if (std.mem.eql(u8, s, "XK_Armenian_vev")) { return 0x100057e; }
    if (std.mem.eql(u8, s, "XK_Armenian_TYUN")) { return 0x100054f; }
    if (std.mem.eql(u8, s, "XK_Armenian_tyun")) { return 0x100057f; }
    if (std.mem.eql(u8, s, "XK_Armenian_RE")) { return 0x1000550; }
    if (std.mem.eql(u8, s, "XK_Armenian_re")) { return 0x1000580; }
    if (std.mem.eql(u8, s, "XK_Armenian_TSO")) { return 0x1000551; }
    if (std.mem.eql(u8, s, "XK_Armenian_tso")) { return 0x1000581; }
    if (std.mem.eql(u8, s, "XK_Armenian_VYUN")) { return 0x1000552; }
    if (std.mem.eql(u8, s, "XK_Armenian_vyun")) { return 0x1000582; }
    if (std.mem.eql(u8, s, "XK_Armenian_PYUR")) { return 0x1000553; }
    if (std.mem.eql(u8, s, "XK_Armenian_pyur")) { return 0x1000583; }
    if (std.mem.eql(u8, s, "XK_Armenian_KE")) { return 0x1000554; }
    if (std.mem.eql(u8, s, "XK_Armenian_ke")) { return 0x1000584; }
    if (std.mem.eql(u8, s, "XK_Armenian_O")) { return 0x1000555; }
    if (std.mem.eql(u8, s, "XK_Armenian_o")) { return 0x1000585; }
    if (std.mem.eql(u8, s, "XK_Armenian_FE")) { return 0x1000556; }
    if (std.mem.eql(u8, s, "XK_Armenian_fe")) { return 0x1000586; }
    if (std.mem.eql(u8, s, "XK_Armenian_apostrophe")) { return 0x100055a; }
    if (std.mem.eql(u8, s, "XK_Georgian_an")) { return 0x10010d0; }
    if (std.mem.eql(u8, s, "XK_Georgian_ban")) { return 0x10010d1; }
    if (std.mem.eql(u8, s, "XK_Georgian_gan")) { return 0x10010d2; }
    if (std.mem.eql(u8, s, "XK_Georgian_don")) { return 0x10010d3; }
    if (std.mem.eql(u8, s, "XK_Georgian_en")) { return 0x10010d4; }
    if (std.mem.eql(u8, s, "XK_Georgian_vin")) { return 0x10010d5; }
    if (std.mem.eql(u8, s, "XK_Georgian_zen")) { return 0x10010d6; }
    if (std.mem.eql(u8, s, "XK_Georgian_tan")) { return 0x10010d7; }
    if (std.mem.eql(u8, s, "XK_Georgian_in")) { return 0x10010d8; }
    if (std.mem.eql(u8, s, "XK_Georgian_kan")) { return 0x10010d9; }
    if (std.mem.eql(u8, s, "XK_Georgian_las")) { return 0x10010da; }
    if (std.mem.eql(u8, s, "XK_Georgian_man")) { return 0x10010db; }
    if (std.mem.eql(u8, s, "XK_Georgian_nar")) { return 0x10010dc; }
    if (std.mem.eql(u8, s, "XK_Georgian_on")) { return 0x10010dd; }
    if (std.mem.eql(u8, s, "XK_Georgian_par")) { return 0x10010de; }
    if (std.mem.eql(u8, s, "XK_Georgian_zhar")) { return 0x10010df; }
    if (std.mem.eql(u8, s, "XK_Georgian_rae")) { return 0x10010e0; }
    if (std.mem.eql(u8, s, "XK_Georgian_san")) { return 0x10010e1; }
    if (std.mem.eql(u8, s, "XK_Georgian_tar")) { return 0x10010e2; }
    if (std.mem.eql(u8, s, "XK_Georgian_un")) { return 0x10010e3; }
    if (std.mem.eql(u8, s, "XK_Georgian_phar")) { return 0x10010e4; }
    if (std.mem.eql(u8, s, "XK_Georgian_khar")) { return 0x10010e5; }
    if (std.mem.eql(u8, s, "XK_Georgian_ghan")) { return 0x10010e6; }
    if (std.mem.eql(u8, s, "XK_Georgian_qar")) { return 0x10010e7; }
    if (std.mem.eql(u8, s, "XK_Georgian_shin")) { return 0x10010e8; }
    if (std.mem.eql(u8, s, "XK_Georgian_chin")) { return 0x10010e9; }
    if (std.mem.eql(u8, s, "XK_Georgian_can")) { return 0x10010ea; }
    if (std.mem.eql(u8, s, "XK_Georgian_jil")) { return 0x10010eb; }
    if (std.mem.eql(u8, s, "XK_Georgian_cil")) { return 0x10010ec; }
    if (std.mem.eql(u8, s, "XK_Georgian_char")) { return 0x10010ed; }
    if (std.mem.eql(u8, s, "XK_Georgian_xan")) { return 0x10010ee; }
    if (std.mem.eql(u8, s, "XK_Georgian_jhan")) { return 0x10010ef; }
    if (std.mem.eql(u8, s, "XK_Georgian_hae")) { return 0x10010f0; }
    if (std.mem.eql(u8, s, "XK_Georgian_he")) { return 0x10010f1; }
    if (std.mem.eql(u8, s, "XK_Georgian_hie")) { return 0x10010f2; }
    if (std.mem.eql(u8, s, "XK_Georgian_we")) { return 0x10010f3; }
    if (std.mem.eql(u8, s, "XK_Georgian_har")) { return 0x10010f4; }
    if (std.mem.eql(u8, s, "XK_Georgian_hoe")) { return 0x10010f5; }
    if (std.mem.eql(u8, s, "XK_Georgian_fi")) { return 0x10010f6; }
    if (std.mem.eql(u8, s, "XK_Xabovedot")) { return 0x1001e8a; }
    if (std.mem.eql(u8, s, "XK_Ibreve")) { return 0x100012c; }
    if (std.mem.eql(u8, s, "XK_Zstroke")) { return 0x10001b5; }
    if (std.mem.eql(u8, s, "XK_Gcaron")) { return 0x10001e6; }
    if (std.mem.eql(u8, s, "XK_Ocaron")) { return 0x10001d1; }
    if (std.mem.eql(u8, s, "XK_Obarred")) { return 0x100019f; }
    if (std.mem.eql(u8, s, "XK_xabovedot")) { return 0x1001e8b; }
    if (std.mem.eql(u8, s, "XK_ibreve")) { return 0x100012d; }
    if (std.mem.eql(u8, s, "XK_zstroke")) { return 0x10001b6; }
    if (std.mem.eql(u8, s, "XK_gcaron")) { return 0x10001e7; }
    if (std.mem.eql(u8, s, "XK_ocaron")) { return 0x10001d2; }
    if (std.mem.eql(u8, s, "XK_obarred")) { return 0x1000275; }
    if (std.mem.eql(u8, s, "XK_SCHWA")) { return 0x100018f; }
    if (std.mem.eql(u8, s, "XK_schwa")) { return 0x1000259; }
    if (std.mem.eql(u8, s, "XK_EZH")) { return 0x10001b7; }
    if (std.mem.eql(u8, s, "XK_ezh")) { return 0x1000292; }
    if (std.mem.eql(u8, s, "XK_Lbelowdot")) { return 0x1001e36; }
    if (std.mem.eql(u8, s, "XK_lbelowdot")) { return 0x1001e37; }
    if (std.mem.eql(u8, s, "XK_Abelowdot")) { return 0x1001ea0; }
    if (std.mem.eql(u8, s, "XK_abelowdot")) { return 0x1001ea1; }
    if (std.mem.eql(u8, s, "XK_Ahook")) { return 0x1001ea2; }
    if (std.mem.eql(u8, s, "XK_ahook")) { return 0x1001ea3; }
    if (std.mem.eql(u8, s, "XK_Acircumflexacute")) { return 0x1001ea4; }
    if (std.mem.eql(u8, s, "XK_acircumflexacute")) { return 0x1001ea5; }
    if (std.mem.eql(u8, s, "XK_Acircumflexgrave")) { return 0x1001ea6; }
    if (std.mem.eql(u8, s, "XK_acircumflexgrave")) { return 0x1001ea7; }
    if (std.mem.eql(u8, s, "XK_Acircumflexhook")) { return 0x1001ea8; }
    if (std.mem.eql(u8, s, "XK_acircumflexhook")) { return 0x1001ea9; }
    if (std.mem.eql(u8, s, "XK_Acircumflextilde")) { return 0x1001eaa; }
    if (std.mem.eql(u8, s, "XK_acircumflextilde")) { return 0x1001eab; }
    if (std.mem.eql(u8, s, "XK_Acircumflexbelowdot")) { return 0x1001eac; }
    if (std.mem.eql(u8, s, "XK_acircumflexbelowdot")) { return 0x1001ead; }
    if (std.mem.eql(u8, s, "XK_Abreveacute")) { return 0x1001eae; }
    if (std.mem.eql(u8, s, "XK_abreveacute")) { return 0x1001eaf; }
    if (std.mem.eql(u8, s, "XK_Abrevegrave")) { return 0x1001eb0; }
    if (std.mem.eql(u8, s, "XK_abrevegrave")) { return 0x1001eb1; }
    if (std.mem.eql(u8, s, "XK_Abrevehook")) { return 0x1001eb2; }
    if (std.mem.eql(u8, s, "XK_abrevehook")) { return 0x1001eb3; }
    if (std.mem.eql(u8, s, "XK_Abrevetilde")) { return 0x1001eb4; }
    if (std.mem.eql(u8, s, "XK_abrevetilde")) { return 0x1001eb5; }
    if (std.mem.eql(u8, s, "XK_Abrevebelowdot")) { return 0x1001eb6; }
    if (std.mem.eql(u8, s, "XK_abrevebelowdot")) { return 0x1001eb7; }
    if (std.mem.eql(u8, s, "XK_Ebelowdot")) { return 0x1001eb8; }
    if (std.mem.eql(u8, s, "XK_ebelowdot")) { return 0x1001eb9; }
    if (std.mem.eql(u8, s, "XK_Ehook")) { return 0x1001eba; }
    if (std.mem.eql(u8, s, "XK_ehook")) { return 0x1001ebb; }
    if (std.mem.eql(u8, s, "XK_Etilde")) { return 0x1001ebc; }
    if (std.mem.eql(u8, s, "XK_etilde")) { return 0x1001ebd; }
    if (std.mem.eql(u8, s, "XK_Ecircumflexacute")) { return 0x1001ebe; }
    if (std.mem.eql(u8, s, "XK_ecircumflexacute")) { return 0x1001ebf; }
    if (std.mem.eql(u8, s, "XK_Ecircumflexgrave")) { return 0x1001ec0; }
    if (std.mem.eql(u8, s, "XK_ecircumflexgrave")) { return 0x1001ec1; }
    if (std.mem.eql(u8, s, "XK_Ecircumflexhook")) { return 0x1001ec2; }
    if (std.mem.eql(u8, s, "XK_ecircumflexhook")) { return 0x1001ec3; }
    if (std.mem.eql(u8, s, "XK_Ecircumflextilde")) { return 0x1001ec4; }
    if (std.mem.eql(u8, s, "XK_ecircumflextilde")) { return 0x1001ec5; }
    if (std.mem.eql(u8, s, "XK_Ecircumflexbelowdot")) { return 0x1001ec6; }
    if (std.mem.eql(u8, s, "XK_ecircumflexbelowdot")) { return 0x1001ec7; }
    if (std.mem.eql(u8, s, "XK_Ihook")) { return 0x1001ec8; }
    if (std.mem.eql(u8, s, "XK_ihook")) { return 0x1001ec9; }
    if (std.mem.eql(u8, s, "XK_Ibelowdot")) { return 0x1001eca; }
    if (std.mem.eql(u8, s, "XK_ibelowdot")) { return 0x1001ecb; }
    if (std.mem.eql(u8, s, "XK_Obelowdot")) { return 0x1001ecc; }
    if (std.mem.eql(u8, s, "XK_obelowdot")) { return 0x1001ecd; }
    if (std.mem.eql(u8, s, "XK_Ohook")) { return 0x1001ece; }
    if (std.mem.eql(u8, s, "XK_ohook")) { return 0x1001ecf; }
    if (std.mem.eql(u8, s, "XK_Ocircumflexacute")) { return 0x1001ed0; }
    if (std.mem.eql(u8, s, "XK_ocircumflexacute")) { return 0x1001ed1; }
    if (std.mem.eql(u8, s, "XK_Ocircumflexgrave")) { return 0x1001ed2; }
    if (std.mem.eql(u8, s, "XK_ocircumflexgrave")) { return 0x1001ed3; }
    if (std.mem.eql(u8, s, "XK_Ocircumflexhook")) { return 0x1001ed4; }
    if (std.mem.eql(u8, s, "XK_ocircumflexhook")) { return 0x1001ed5; }
    if (std.mem.eql(u8, s, "XK_Ocircumflextilde")) { return 0x1001ed6; }
    if (std.mem.eql(u8, s, "XK_ocircumflextilde")) { return 0x1001ed7; }
    if (std.mem.eql(u8, s, "XK_Ocircumflexbelowdot")) { return 0x1001ed8; }
    if (std.mem.eql(u8, s, "XK_ocircumflexbelowdot")) { return 0x1001ed9; }
    if (std.mem.eql(u8, s, "XK_Ohornacute")) { return 0x1001eda; }
    if (std.mem.eql(u8, s, "XK_ohornacute")) { return 0x1001edb; }
    if (std.mem.eql(u8, s, "XK_Ohorngrave")) { return 0x1001edc; }
    if (std.mem.eql(u8, s, "XK_ohorngrave")) { return 0x1001edd; }
    if (std.mem.eql(u8, s, "XK_Ohornhook")) { return 0x1001ede; }
    if (std.mem.eql(u8, s, "XK_ohornhook")) { return 0x1001edf; }
    if (std.mem.eql(u8, s, "XK_Ohorntilde")) { return 0x1001ee0; }
    if (std.mem.eql(u8, s, "XK_ohorntilde")) { return 0x1001ee1; }
    if (std.mem.eql(u8, s, "XK_Ohornbelowdot")) { return 0x1001ee2; }
    if (std.mem.eql(u8, s, "XK_ohornbelowdot")) { return 0x1001ee3; }
    if (std.mem.eql(u8, s, "XK_Ubelowdot")) { return 0x1001ee4; }
    if (std.mem.eql(u8, s, "XK_ubelowdot")) { return 0x1001ee5; }
    if (std.mem.eql(u8, s, "XK_Uhook")) { return 0x1001ee6; }
    if (std.mem.eql(u8, s, "XK_uhook")) { return 0x1001ee7; }
    if (std.mem.eql(u8, s, "XK_Uhornacute")) { return 0x1001ee8; }
    if (std.mem.eql(u8, s, "XK_uhornacute")) { return 0x1001ee9; }
    if (std.mem.eql(u8, s, "XK_Uhorngrave")) { return 0x1001eea; }
    if (std.mem.eql(u8, s, "XK_uhorngrave")) { return 0x1001eeb; }
    if (std.mem.eql(u8, s, "XK_Uhornhook")) { return 0x1001eec; }
    if (std.mem.eql(u8, s, "XK_uhornhook")) { return 0x1001eed; }
    if (std.mem.eql(u8, s, "XK_Uhorntilde")) { return 0x1001eee; }
    if (std.mem.eql(u8, s, "XK_uhorntilde")) { return 0x1001eef; }
    if (std.mem.eql(u8, s, "XK_Uhornbelowdot")) { return 0x1001ef0; }
    if (std.mem.eql(u8, s, "XK_uhornbelowdot")) { return 0x1001ef1; }
    if (std.mem.eql(u8, s, "XK_Ybelowdot")) { return 0x1001ef4; }
    if (std.mem.eql(u8, s, "XK_ybelowdot")) { return 0x1001ef5; }
    if (std.mem.eql(u8, s, "XK_Yhook")) { return 0x1001ef6; }
    if (std.mem.eql(u8, s, "XK_yhook")) { return 0x1001ef7; }
    if (std.mem.eql(u8, s, "XK_Ytilde")) { return 0x1001ef8; }
    if (std.mem.eql(u8, s, "XK_ytilde")) { return 0x1001ef9; }
    if (std.mem.eql(u8, s, "XK_Ohorn")) { return 0x10001a0; }
    if (std.mem.eql(u8, s, "XK_ohorn")) { return 0x10001a1; }
    if (std.mem.eql(u8, s, "XK_Uhorn")) { return 0x10001af; }
    if (std.mem.eql(u8, s, "XK_uhorn")) { return 0x10001b0; }
    if (std.mem.eql(u8, s, "XK_combining_tilde")) { return 0x1000303; }
    if (std.mem.eql(u8, s, "XK_combining_grave")) { return 0x1000300; }
    if (std.mem.eql(u8, s, "XK_combining_acute")) { return 0x1000301; }
    if (std.mem.eql(u8, s, "XK_combining_hook")) { return 0x1000309; }
    if (std.mem.eql(u8, s, "XK_combining_belowdot")) { return 0x1000323; }
    if (std.mem.eql(u8, s, "XK_EcuSign")) { return 0x10020a0; }
    if (std.mem.eql(u8, s, "XK_ColonSign")) { return 0x10020a1; }
    if (std.mem.eql(u8, s, "XK_CruzeiroSign")) { return 0x10020a2; }
    if (std.mem.eql(u8, s, "XK_FFrancSign")) { return 0x10020a3; }
    if (std.mem.eql(u8, s, "XK_LiraSign")) { return 0x10020a4; }
    if (std.mem.eql(u8, s, "XK_MillSign")) { return 0x10020a5; }
    if (std.mem.eql(u8, s, "XK_NairaSign")) { return 0x10020a6; }
    if (std.mem.eql(u8, s, "XK_PesetaSign")) { return 0x10020a7; }
    if (std.mem.eql(u8, s, "XK_RupeeSign")) { return 0x10020a8; }
    if (std.mem.eql(u8, s, "XK_WonSign")) { return 0x10020a9; }
    if (std.mem.eql(u8, s, "XK_NewSheqelSign")) { return 0x10020aa; }
    if (std.mem.eql(u8, s, "XK_DongSign")) { return 0x10020ab; }
    return null;
}
