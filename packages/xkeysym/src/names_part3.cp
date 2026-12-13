// packages/xkeysym/src/names_part3.cp — X11 Keysym <-> Name Lookup Tables (Part 3)

const std = @import("std");

pub fn keysymNamePart3(raw: u32): ([]const u8)? {
    switch (raw) {
        0x20ac => return "XK_EuroSign",
        0x1002070 => return "XK_zerosuperior",
        0x1002074 => return "XK_foursuperior",
        0x1002075 => return "XK_fivesuperior",
        0x1002076 => return "XK_sixsuperior",
        0x1002077 => return "XK_sevensuperior",
        0x1002078 => return "XK_eightsuperior",
        0x1002079 => return "XK_ninesuperior",
        0x1002080 => return "XK_zerosubscript",
        0x1002081 => return "XK_onesubscript",
        0x1002082 => return "XK_twosubscript",
        0x1002083 => return "XK_threesubscript",
        0x1002084 => return "XK_foursubscript",
        0x1002085 => return "XK_fivesubscript",
        0x1002086 => return "XK_sixsubscript",
        0x1002087 => return "XK_sevensubscript",
        0x1002088 => return "XK_eightsubscript",
        0x1002089 => return "XK_ninesubscript",
        0x1002202 => return "XK_partdifferential",
        0x1002205 => return "XK_emptyset",
        0x1002208 => return "XK_elementof",
        0x1002209 => return "XK_notelementof",
        0x100220b => return "XK_containsas",
        0x100221a => return "XK_squareroot",
        0x100221b => return "XK_cuberoot",
        0x100221c => return "XK_fourthroot",
        0x100222c => return "XK_dintegral",
        0x100222d => return "XK_tintegral",
        0x1002235 => return "XK_because",
        0x1002248 => return "XK_approxeq",
        0x1002247 => return "XK_notapproxeq",
        0x1002262 => return "XK_notidentical",
        0x1002263 => return "XK_stricteq",
        0xfff1 => return "XK_braille_dot_1",
        0xfff2 => return "XK_braille_dot_2",
        0xfff3 => return "XK_braille_dot_3",
        0xfff4 => return "XK_braille_dot_4",
        0xfff5 => return "XK_braille_dot_5",
        0xfff6 => return "XK_braille_dot_6",
        0xfff7 => return "XK_braille_dot_7",
        0xfff8 => return "XK_braille_dot_8",
        0xfff9 => return "XK_braille_dot_9",
        0xfffa => return "XK_braille_dot_10",
        0x1002800 => return "XK_braille_blank",
        0x1002801 => return "XK_braille_dots_1",
        0x1002802 => return "XK_braille_dots_2",
        0x1002803 => return "XK_braille_dots_12",
        0x1002804 => return "XK_braille_dots_3",
        0x1002805 => return "XK_braille_dots_13",
        0x1002806 => return "XK_braille_dots_23",
        0x1002807 => return "XK_braille_dots_123",
        0x1002808 => return "XK_braille_dots_4",
        0x1002809 => return "XK_braille_dots_14",
        0x100280a => return "XK_braille_dots_24",
        0x100280b => return "XK_braille_dots_124",
        0x100280c => return "XK_braille_dots_34",
        0x100280d => return "XK_braille_dots_134",
        0x100280e => return "XK_braille_dots_234",
        0x100280f => return "XK_braille_dots_1234",
        0x1002810 => return "XK_braille_dots_5",
        0x1002811 => return "XK_braille_dots_15",
        0x1002812 => return "XK_braille_dots_25",
        0x1002813 => return "XK_braille_dots_125",
        0x1002814 => return "XK_braille_dots_35",
        0x1002815 => return "XK_braille_dots_135",
        0x1002816 => return "XK_braille_dots_235",
        0x1002817 => return "XK_braille_dots_1235",
        0x1002818 => return "XK_braille_dots_45",
        0x1002819 => return "XK_braille_dots_145",
        0x100281a => return "XK_braille_dots_245",
        0x100281b => return "XK_braille_dots_1245",
        0x100281c => return "XK_braille_dots_345",
        0x100281d => return "XK_braille_dots_1345",
        0x100281e => return "XK_braille_dots_2345",
        0x100281f => return "XK_braille_dots_12345",
        0x1002820 => return "XK_braille_dots_6",
        0x1002821 => return "XK_braille_dots_16",
        0x1002822 => return "XK_braille_dots_26",
        0x1002823 => return "XK_braille_dots_126",
        0x1002824 => return "XK_braille_dots_36",
        0x1002825 => return "XK_braille_dots_136",
        0x1002826 => return "XK_braille_dots_236",
        0x1002827 => return "XK_braille_dots_1236",
        0x1002828 => return "XK_braille_dots_46",
        0x1002829 => return "XK_braille_dots_146",
        0x100282a => return "XK_braille_dots_246",
        0x100282b => return "XK_braille_dots_1246",
        0x100282c => return "XK_braille_dots_346",
        0x100282d => return "XK_braille_dots_1346",
        0x100282e => return "XK_braille_dots_2346",
        0x100282f => return "XK_braille_dots_12346",
        0x1002830 => return "XK_braille_dots_56",
        0x1002831 => return "XK_braille_dots_156",
        0x1002832 => return "XK_braille_dots_256",
        0x1002833 => return "XK_braille_dots_1256",
        0x1002834 => return "XK_braille_dots_356",
        0x1002835 => return "XK_braille_dots_1356",
        0x1002836 => return "XK_braille_dots_2356",
        0x1002837 => return "XK_braille_dots_12356",
        0x1002838 => return "XK_braille_dots_456",
        0x1002839 => return "XK_braille_dots_1456",
        0x100283a => return "XK_braille_dots_2456",
        0x100283b => return "XK_braille_dots_12456",
        0x100283c => return "XK_braille_dots_3456",
        0x100283d => return "XK_braille_dots_13456",
        0x100283e => return "XK_braille_dots_23456",
        0x100283f => return "XK_braille_dots_123456",
        0x1002840 => return "XK_braille_dots_7",
        0x1002841 => return "XK_braille_dots_17",
        0x1002842 => return "XK_braille_dots_27",
        0x1002843 => return "XK_braille_dots_127",
        0x1002844 => return "XK_braille_dots_37",
        0x1002845 => return "XK_braille_dots_137",
        0x1002846 => return "XK_braille_dots_237",
        0x1002847 => return "XK_braille_dots_1237",
        0x1002848 => return "XK_braille_dots_47",
        0x1002849 => return "XK_braille_dots_147",
        0x100284a => return "XK_braille_dots_247",
        0x100284b => return "XK_braille_dots_1247",
        0x100284c => return "XK_braille_dots_347",
        0x100284d => return "XK_braille_dots_1347",
        0x100284e => return "XK_braille_dots_2347",
        0x100284f => return "XK_braille_dots_12347",
        0x1002850 => return "XK_braille_dots_57",
        0x1002851 => return "XK_braille_dots_157",
        0x1002852 => return "XK_braille_dots_257",
        0x1002853 => return "XK_braille_dots_1257",
        0x1002854 => return "XK_braille_dots_357",
        0x1002855 => return "XK_braille_dots_1357",
        0x1002856 => return "XK_braille_dots_2357",
        0x1002857 => return "XK_braille_dots_12357",
        0x1002858 => return "XK_braille_dots_457",
        0x1002859 => return "XK_braille_dots_1457",
        0x100285a => return "XK_braille_dots_2457",
        0x100285b => return "XK_braille_dots_12457",
        0x100285c => return "XK_braille_dots_3457",
        0x100285d => return "XK_braille_dots_13457",
        0x100285e => return "XK_braille_dots_23457",
        0x100285f => return "XK_braille_dots_123457",
        0x1002860 => return "XK_braille_dots_67",
        0x1002861 => return "XK_braille_dots_167",
        0x1002862 => return "XK_braille_dots_267",
        0x1002863 => return "XK_braille_dots_1267",
        0x1002864 => return "XK_braille_dots_367",
        0x1002865 => return "XK_braille_dots_1367",
        0x1002866 => return "XK_braille_dots_2367",
        0x1002867 => return "XK_braille_dots_12367",
        0x1002868 => return "XK_braille_dots_467",
        0x1002869 => return "XK_braille_dots_1467",
        0x100286a => return "XK_braille_dots_2467",
        0x100286b => return "XK_braille_dots_12467",
        0x100286c => return "XK_braille_dots_3467",
        0x100286d => return "XK_braille_dots_13467",
        0x100286e => return "XK_braille_dots_23467",
        0x100286f => return "XK_braille_dots_123467",
        0x1002870 => return "XK_braille_dots_567",
        0x1002871 => return "XK_braille_dots_1567",
        0x1002872 => return "XK_braille_dots_2567",
        0x1002873 => return "XK_braille_dots_12567",
        0x1002874 => return "XK_braille_dots_3567",
        0x1002875 => return "XK_braille_dots_13567",
        0x1002876 => return "XK_braille_dots_23567",
        0x1002877 => return "XK_braille_dots_123567",
        0x1002878 => return "XK_braille_dots_4567",
        0x1002879 => return "XK_braille_dots_14567",
        0x100287a => return "XK_braille_dots_24567",
        0x100287b => return "XK_braille_dots_124567",
        0x100287c => return "XK_braille_dots_34567",
        0x100287d => return "XK_braille_dots_134567",
        0x100287e => return "XK_braille_dots_234567",
        0x100287f => return "XK_braille_dots_1234567",
        0x1002880 => return "XK_braille_dots_8",
        0x1002881 => return "XK_braille_dots_18",
        0x1002882 => return "XK_braille_dots_28",
        0x1002883 => return "XK_braille_dots_128",
        0x1002884 => return "XK_braille_dots_38",
        0x1002885 => return "XK_braille_dots_138",
        0x1002886 => return "XK_braille_dots_238",
        0x1002887 => return "XK_braille_dots_1238",
        0x1002888 => return "XK_braille_dots_48",
        0x1002889 => return "XK_braille_dots_148",
        0x100288a => return "XK_braille_dots_248",
        0x100288b => return "XK_braille_dots_1248",
        0x100288c => return "XK_braille_dots_348",
        0x100288d => return "XK_braille_dots_1348",
        0x100288e => return "XK_braille_dots_2348",
        0x100288f => return "XK_braille_dots_12348",
        0x1002890 => return "XK_braille_dots_58",
        0x1002891 => return "XK_braille_dots_158",
        0x1002892 => return "XK_braille_dots_258",
        0x1002893 => return "XK_braille_dots_1258",
        0x1002894 => return "XK_braille_dots_358",
        0x1002895 => return "XK_braille_dots_1358",
        0x1002896 => return "XK_braille_dots_2358",
        0x1002897 => return "XK_braille_dots_12358",
        0x1002898 => return "XK_braille_dots_458",
        0x1002899 => return "XK_braille_dots_1458",
        0x100289a => return "XK_braille_dots_2458",
        0x100289b => return "XK_braille_dots_12458",
        0x100289c => return "XK_braille_dots_3458",
        0x100289d => return "XK_braille_dots_13458",
        0x100289e => return "XK_braille_dots_23458",
        0x100289f => return "XK_braille_dots_123458",
        0x10028a0 => return "XK_braille_dots_68",
        0x10028a1 => return "XK_braille_dots_168",
        0x10028a2 => return "XK_braille_dots_268",
        0x10028a3 => return "XK_braille_dots_1268",
        0x10028a4 => return "XK_braille_dots_368",
        0x10028a5 => return "XK_braille_dots_1368",
        0x10028a6 => return "XK_braille_dots_2368",
        0x10028a7 => return "XK_braille_dots_12368",
        0x10028a8 => return "XK_braille_dots_468",
        0x10028a9 => return "XK_braille_dots_1468",
        0x10028aa => return "XK_braille_dots_2468",
        0x10028ab => return "XK_braille_dots_12468",
        0x10028ac => return "XK_braille_dots_3468",
        0x10028ad => return "XK_braille_dots_13468",
        0x10028ae => return "XK_braille_dots_23468",
        0x10028af => return "XK_braille_dots_123468",
        0x10028b0 => return "XK_braille_dots_568",
        0x10028b1 => return "XK_braille_dots_1568",
        0x10028b2 => return "XK_braille_dots_2568",
        0x10028b3 => return "XK_braille_dots_12568",
        0x10028b4 => return "XK_braille_dots_3568",
        0x10028b5 => return "XK_braille_dots_13568",
        0x10028b6 => return "XK_braille_dots_23568",
        0x10028b7 => return "XK_braille_dots_123568",
        0x10028b8 => return "XK_braille_dots_4568",
        0x10028b9 => return "XK_braille_dots_14568",
        0x10028ba => return "XK_braille_dots_24568",
        0x10028bb => return "XK_braille_dots_124568",
        0x10028bc => return "XK_braille_dots_34568",
        0x10028bd => return "XK_braille_dots_134568",
        0x10028be => return "XK_braille_dots_234568",
        0x10028bf => return "XK_braille_dots_1234568",
        0x10028c0 => return "XK_braille_dots_78",
        0x10028c1 => return "XK_braille_dots_178",
        0x10028c2 => return "XK_braille_dots_278",
        0x10028c3 => return "XK_braille_dots_1278",
        0x10028c4 => return "XK_braille_dots_378",
        0x10028c5 => return "XK_braille_dots_1378",
        0x10028c6 => return "XK_braille_dots_2378",
        0x10028c7 => return "XK_braille_dots_12378",
        0x10028c8 => return "XK_braille_dots_478",
        0x10028c9 => return "XK_braille_dots_1478",
        0x10028ca => return "XK_braille_dots_2478",
        0x10028cb => return "XK_braille_dots_12478",
        0x10028cc => return "XK_braille_dots_3478",
        0x10028cd => return "XK_braille_dots_13478",
        0x10028ce => return "XK_braille_dots_23478",
        0x10028cf => return "XK_braille_dots_123478",
        0x10028d0 => return "XK_braille_dots_578",
        0x10028d1 => return "XK_braille_dots_1578",
        0x10028d2 => return "XK_braille_dots_2578",
        0x10028d3 => return "XK_braille_dots_12578",
        0x10028d4 => return "XK_braille_dots_3578",
        0x10028d5 => return "XK_braille_dots_13578",
        0x10028d6 => return "XK_braille_dots_23578",
        0x10028d7 => return "XK_braille_dots_123578",
        0x10028d8 => return "XK_braille_dots_4578",
        0x10028d9 => return "XK_braille_dots_14578",
        0x10028da => return "XK_braille_dots_24578",
        0x10028db => return "XK_braille_dots_124578",
        0x10028dc => return "XK_braille_dots_34578",
        0x10028dd => return "XK_braille_dots_134578",
        0x10028de => return "XK_braille_dots_234578",
        0x10028df => return "XK_braille_dots_1234578",
        0x10028e0 => return "XK_braille_dots_678",
        0x10028e1 => return "XK_braille_dots_1678",
        0x10028e2 => return "XK_braille_dots_2678",
        0x10028e3 => return "XK_braille_dots_12678",
        0x10028e4 => return "XK_braille_dots_3678",
        0x10028e5 => return "XK_braille_dots_13678",
        0x10028e6 => return "XK_braille_dots_23678",
        0x10028e7 => return "XK_braille_dots_123678",
        0x10028e8 => return "XK_braille_dots_4678",
        0x10028e9 => return "XK_braille_dots_14678",
        0x10028ea => return "XK_braille_dots_24678",
        0x10028eb => return "XK_braille_dots_124678",
        0x10028ec => return "XK_braille_dots_34678",
        0x10028ed => return "XK_braille_dots_134678",
        0x10028ee => return "XK_braille_dots_234678",
        0x10028ef => return "XK_braille_dots_1234678",
        0x10028f0 => return "XK_braille_dots_5678",
        0x10028f1 => return "XK_braille_dots_15678",
        0x10028f2 => return "XK_braille_dots_25678",
        0x10028f3 => return "XK_braille_dots_125678",
        0x10028f4 => return "XK_braille_dots_35678",
        0x10028f5 => return "XK_braille_dots_135678",
        0x10028f6 => return "XK_braille_dots_235678",
        0x10028f7 => return "XK_braille_dots_1235678",
        0x10028f8 => return "XK_braille_dots_45678",
        0x10028f9 => return "XK_braille_dots_145678",
        0x10028fa => return "XK_braille_dots_245678",
        0x10028fb => return "XK_braille_dots_1245678",
        0x10028fc => return "XK_braille_dots_345678",
        0x10028fd => return "XK_braille_dots_1345678",
        0x10028fe => return "XK_braille_dots_2345678",
        0x10028ff => return "XK_braille_dots_12345678",
        0x1000d82 => return "XK_Sinh_ng",
        0x1000d83 => return "XK_Sinh_h2",
        0x1000d85 => return "XK_Sinh_a",
        0x1000d86 => return "XK_Sinh_aa",
        0x1000d87 => return "XK_Sinh_ae",
        0x1000d88 => return "XK_Sinh_aee",
        0x1000d89 => return "XK_Sinh_i",
        0x1000d8a => return "XK_Sinh_ii",
        0x1000d8b => return "XK_Sinh_u",
        0x1000d8c => return "XK_Sinh_uu",
        0x1000d8d => return "XK_Sinh_ri",
        0x1000d8e => return "XK_Sinh_rii",
        0x1000d8f => return "XK_Sinh_lu",
        0x1000d90 => return "XK_Sinh_luu",
        0x1000d91 => return "XK_Sinh_e",
        0x1000d92 => return "XK_Sinh_ee",
        0x1000d93 => return "XK_Sinh_ai",
        0x1000d94 => return "XK_Sinh_o",
        0x1000d95 => return "XK_Sinh_oo",
        0x1000d96 => return "XK_Sinh_au",
        0x1000d9a => return "XK_Sinh_ka",
        0x1000d9b => return "XK_Sinh_kha",
        0x1000d9c => return "XK_Sinh_ga",
        0x1000d9d => return "XK_Sinh_gha",
        0x1000d9e => return "XK_Sinh_ng2",
        0x1000d9f => return "XK_Sinh_nga",
        0x1000da0 => return "XK_Sinh_ca",
        0x1000da1 => return "XK_Sinh_cha",
        0x1000da2 => return "XK_Sinh_ja",
        0x1000da3 => return "XK_Sinh_jha",
        0x1000da4 => return "XK_Sinh_nya",
        0x1000da5 => return "XK_Sinh_jnya",
        0x1000da6 => return "XK_Sinh_nja",
        0x1000da7 => return "XK_Sinh_tta",
        0x1000da8 => return "XK_Sinh_ttha",
        0x1000da9 => return "XK_Sinh_dda",
        0x1000daa => return "XK_Sinh_ddha",
        0x1000dab => return "XK_Sinh_nna",
        0x1000dac => return "XK_Sinh_ndda",
        0x1000dad => return "XK_Sinh_tha",
        0x1000dae => return "XK_Sinh_thha",
        0x1000daf => return "XK_Sinh_dha",
        0x1000db0 => return "XK_Sinh_dhha",
        0x1000db1 => return "XK_Sinh_na",
        0x1000db3 => return "XK_Sinh_ndha",
        0x1000db4 => return "XK_Sinh_pa",
        0x1000db5 => return "XK_Sinh_pha",
        0x1000db6 => return "XK_Sinh_ba",
        0x1000db7 => return "XK_Sinh_bha",
        0x1000db8 => return "XK_Sinh_ma",
        0x1000db9 => return "XK_Sinh_mba",
        0x1000dba => return "XK_Sinh_ya",
        0x1000dbb => return "XK_Sinh_ra",
        0x1000dbd => return "XK_Sinh_la",
        0x1000dc0 => return "XK_Sinh_va",
        0x1000dc1 => return "XK_Sinh_sha",
        0x1000dc2 => return "XK_Sinh_ssha",
        0x1000dc3 => return "XK_Sinh_sa",
        0x1000dc4 => return "XK_Sinh_ha",
        0x1000dc5 => return "XK_Sinh_lla",
        0x1000dc6 => return "XK_Sinh_fa",
        0x1000dca => return "XK_Sinh_al",
        0x1000dcf => return "XK_Sinh_aa2",
        0x1000dd0 => return "XK_Sinh_ae2",
        0x1000dd1 => return "XK_Sinh_aee2",
        0x1000dd2 => return "XK_Sinh_i2",
        0x1000dd3 => return "XK_Sinh_ii2",
        0x1000dd4 => return "XK_Sinh_u2",
        0x1000dd6 => return "XK_Sinh_uu2",
        0x1000dd8 => return "XK_Sinh_ru2",
        0x1000dd9 => return "XK_Sinh_e2",
        0x1000dda => return "XK_Sinh_ee2",
        0x1000ddb => return "XK_Sinh_ai2",
        0x1000ddc => return "XK_Sinh_o2",
        0x1000ddd => return "XK_Sinh_oo2",
        0x1000dde => return "XK_Sinh_au2",
        0x1000ddf => return "XK_Sinh_lu2",
        0x1000df2 => return "XK_Sinh_ruu2",
        0x1000df3 => return "XK_Sinh_luu2",
        0x1000df4 => return "XK_Sinh_kunddaliya",
        0x1008ff01 => return "XF86XK_ModeLock",
        0x1008ff02 => return "XF86XK_MonBrightnessUp",
        0x1008ff03 => return "XF86XK_MonBrightnessDown",
        0x1008ff04 => return "XF86XK_KbdLightOnOff",
        0x1008ff05 => return "XF86XK_KbdBrightnessUp",
        0x1008ff06 => return "XF86XK_KbdBrightnessDown",
        0x1008ff07 => return "XF86XK_MonBrightnessCycle",
        0x1008ff10 => return "XF86XK_Standby",
        0x1008ff11 => return "XF86XK_AudioLowerVolume",
        0x1008ff12 => return "XF86XK_AudioMute",
        0x1008ff13 => return "XF86XK_AudioRaiseVolume",
        0x1008ff14 => return "XF86XK_AudioPlay",
        0x1008ff15 => return "XF86XK_AudioStop",
        0x1008ff16 => return "XF86XK_AudioPrev",
        0x1008ff17 => return "XF86XK_AudioNext",
        0x1008ff18 => return "XF86XK_HomePage",
        0x1008ff19 => return "XF86XK_Mail",
        0x1008ff1a => return "XF86XK_Start",
        0x1008ff1b => return "XF86XK_Search",
        0x1008ff1c => return "XF86XK_AudioRecord",
        0x1008ff1d => return "XF86XK_Calculator",
        0x1008ff1e => return "XF86XK_Memo",
        0x1008ff1f => return "XF86XK_ToDoList",
        0x1008ff20 => return "XF86XK_Calendar",
        0x1008ff21 => return "XF86XK_PowerDown",
        0x1008ff22 => return "XF86XK_ContrastAdjust",
        0x1008ff23 => return "XF86XK_RockerUp",
        0x1008ff24 => return "XF86XK_RockerDown",
        0x1008ff25 => return "XF86XK_RockerEnter",
        0x1008ff26 => return "XF86XK_Back",
        0x1008ff27 => return "XF86XK_Forward",
        0x1008ff28 => return "XF86XK_Stop",
        0x1008ff29 => return "XF86XK_Refresh",
        0x1008ff2a => return "XF86XK_PowerOff",
        0x1008ff2b => return "XF86XK_WakeUp",
        0x1008ff2c => return "XF86XK_Eject",
        0x1008ff2d => return "XF86XK_ScreenSaver",
        0x1008ff2e => return "XF86XK_WWW",
        0x1008ff2f => return "XF86XK_Sleep",
        0x1008ff30 => return "XF86XK_Favorites",
        0x1008ff31 => return "XF86XK_AudioPause",
        0x1008ff32 => return "XF86XK_AudioMedia",
        0x1008ff33 => return "XF86XK_MyComputer",
        0x1008ff34 => return "XF86XK_VendorHome",
        0x1008ff35 => return "XF86XK_LightBulb",
        0x1008ff36 => return "XF86XK_Shop",
        0x1008ff37 => return "XF86XK_History",
        0x1008ff38 => return "XF86XK_OpenURL",
        0x1008ff39 => return "XF86XK_AddFavorite",
        0x1008ff3a => return "XF86XK_HotLinks",
        0x1008ff3b => return "XF86XK_BrightnessAdjust",
        0x1008ff3c => return "XF86XK_Finance",
        0x1008ff3d => return "XF86XK_Community",
        0x1008ff3e => return "XF86XK_AudioRewind",
        0x1008ff3f => return "XF86XK_BackForward",
        0x1008ff40 => return "XF86XK_Launch0",
        0x1008ff41 => return "XF86XK_Launch1",
        0x1008ff42 => return "XF86XK_Launch2",
        0x1008ff43 => return "XF86XK_Launch3",
        0x1008ff44 => return "XF86XK_Launch4",
        0x1008ff45 => return "XF86XK_Launch5",
        0x1008ff46 => return "XF86XK_Launch6",
        0x1008ff47 => return "XF86XK_Launch7",
        0x1008ff48 => return "XF86XK_Launch8",
        0x1008ff49 => return "XF86XK_Launch9",
        0x1008ff4a => return "XF86XK_LaunchA",
        0x1008ff4b => return "XF86XK_LaunchB",
        0x1008ff4c => return "XF86XK_LaunchC",
        0x1008ff4d => return "XF86XK_LaunchD",
        0x1008ff4e => return "XF86XK_LaunchE",
        0x1008ff4f => return "XF86XK_LaunchF",
        0x1008ff50 => return "XF86XK_ApplicationLeft",
        0x1008ff51 => return "XF86XK_ApplicationRight",
        0x1008ff52 => return "XF86XK_Book",
        0x1008ff53 => return "XF86XK_CD",
        0x1008ff54 => return "XF86XK_Calculater",
        0x1008ff55 => return "XF86XK_Clear",
        0x1008ff56 => return "XF86XK_Close",
        0x1008ff57 => return "XF86XK_Copy",
        0x1008ff58 => return "XF86XK_Cut",
        0x1008ff59 => return "XF86XK_Display",
        0x1008ff5a => return "XF86XK_DOS",
        0x1008ff5b => return "XF86XK_Documents",
        0x1008ff5c => return "XF86XK_Excel",
        0x1008ff5d => return "XF86XK_Explorer",
        0x1008ff5e => return "XF86XK_Game",
        0x1008ff5f => return "XF86XK_Go",
        0x1008ff60 => return "XF86XK_iTouch",
        0x1008ff61 => return "XF86XK_LogOff",
        0x1008ff62 => return "XF86XK_Market",
        0x1008ff63 => return "XF86XK_Meeting",
        0x1008ff65 => return "XF86XK_MenuKB",
        0x1008ff66 => return "XF86XK_MenuPB",
        0x1008ff67 => return "XF86XK_MySites",
        0x1008ff68 => return "XF86XK_New",
        0x1008ff69 => return "XF86XK_News",
        0x1008ff6a => return "XF86XK_OfficeHome",
        0x1008ff6b => return "XF86XK_Open",
        0x1008ff6c => return "XF86XK_Option",
        0x1008ff6d => return "XF86XK_Paste",
        0x1008ff6e => return "XF86XK_Phone",
        0x1008ff70 => return "XF86XK_Q",
        0x1008ff72 => return "XF86XK_Reply",
        0x1008ff73 => return "XF86XK_Reload",
        0x1008ff74 => return "XF86XK_RotateWindows",
        0x1008ff75 => return "XF86XK_RotationPB",
        0x1008ff76 => return "XF86XK_RotationKB",
        0x1008ff77 => return "XF86XK_Save",
        0x1008ff78 => return "XF86XK_ScrollUp",
        0x1008ff79 => return "XF86XK_ScrollDown",
        0x1008ff7a => return "XF86XK_ScrollClick",
        0x1008ff7b => return "XF86XK_Send",
        0x1008ff7c => return "XF86XK_Spell",
        0x1008ff7d => return "XF86XK_SplitScreen",
        0x1008ff7e => return "XF86XK_Support",
        0x1008ff7f => return "XF86XK_TaskPane",
        0x1008ff80 => return "XF86XK_Terminal",
        0x1008ff81 => return "XF86XK_Tools",
        0x1008ff82 => return "XF86XK_Travel",
        0x1008ff84 => return "XF86XK_UserPB",
        0x1008ff85 => return "XF86XK_User1KB",
        0x1008ff86 => return "XF86XK_User2KB",
        0x1008ff87 => return "XF86XK_Video",
        0x1008ff88 => return "XF86XK_WheelButton",
        0x1008ff89 => return "XF86XK_Word",
        0x1008ff8a => return "XF86XK_Xfer",
        0x1008ff8b => return "XF86XK_ZoomIn",
        0x1008ff8c => return "XF86XK_ZoomOut",
        0x1008ff8d => return "XF86XK_Away",
        0x1008ff8e => return "XF86XK_Messenger",
        0x1008ff8f => return "XF86XK_WebCam",
        0x1008ff90 => return "XF86XK_MailForward",
        0x1008ff91 => return "XF86XK_Pictures",
        0x1008ff92 => return "XF86XK_Music",
        0x1008ff93 => return "XF86XK_Battery",
        0x1008ff94 => return "XF86XK_Bluetooth",
        0x1008ff95 => return "XF86XK_WLAN",
        0x1008ff96 => return "XF86XK_UWB",
        0x1008ff97 => return "XF86XK_AudioForward",
        0x1008ff98 => return "XF86XK_AudioRepeat",
        0x1008ff99 => return "XF86XK_AudioRandomPlay",
        0x1008ff9a => return "XF86XK_Subtitle",
        0x1008ff9b => return "XF86XK_AudioCycleTrack",
        0x1008ff9c => return "XF86XK_CycleAngle",
        0x1008ff9d => return "XF86XK_FrameBack",
        0x1008ff9e => return "XF86XK_FrameForward",
        0x1008ff9f => return "XF86XK_Time",
        0x1008ffa0 => return "XF86XK_Select",
        0x1008ffa1 => return "XF86XK_View",
        0x1008ffa2 => return "XF86XK_TopMenu",
        0x1008ffa3 => return "XF86XK_Red",
        0x1008ffa4 => return "XF86XK_Green",
        0x1008ffa5 => return "XF86XK_Yellow",
        0x1008ffa6 => return "XF86XK_Blue",
        0x1008ffa7 => return "XF86XK_Suspend",
        0x1008ffa8 => return "XF86XK_Hibernate",
        0x1008ffa9 => return "XF86XK_TouchpadToggle",
        0x1008ffb0 => return "XF86XK_TouchpadOn",
        0x1008ffb1 => return "XF86XK_TouchpadOff",
        0x1008ffb2 => return "XF86XK_AudioMicMute",
        0x1008ffb3 => return "XF86XK_Keyboard",
        0x1008ffb4 => return "XF86XK_WWAN",
        0x1008ffb5 => return "XF86XK_RFKill",
        0x1008ffb6 => return "XF86XK_AudioPreset",
        0x1008ffb7 => return "XF86XK_RotationLockToggle",
        0x1008ffb8 => return "XF86XK_FullScreen",
        0x1008fe01 => return "XF86XK_Switch_VT_1",
        0x1008fe02 => return "XF86XK_Switch_VT_2",
        0x1008fe03 => return "XF86XK_Switch_VT_3",
        0x1008fe04 => return "XF86XK_Switch_VT_4",
        0x1008fe05 => return "XF86XK_Switch_VT_5",
        0x1008fe06 => return "XF86XK_Switch_VT_6",
        0x1008fe07 => return "XF86XK_Switch_VT_7",
        0x1008fe08 => return "XF86XK_Switch_VT_8",
        0x1008fe09 => return "XF86XK_Switch_VT_9",
        0x1008fe0a => return "XF86XK_Switch_VT_10",
        0x1008fe0b => return "XF86XK_Switch_VT_11",
        0x1008fe0c => return "XF86XK_Switch_VT_12",
        0x1008fe20 => return "XF86XK_Ungrab",
        0x1008fe21 => return "XF86XK_ClearGrab",
        0x1008fe22 => return "XF86XK_Next_VMode",
        0x1008fe23 => return "XF86XK_Prev_VMode",
        0x1008fe24 => return "XF86XK_LogWindowTree",
        0x1008fe25 => return "XF86XK_LogGrabInfo",
        0x100810f4 => return "XF86XK_BrightnessAuto",
        0x100810f5 => return "XF86XK_DisplayOff",
        0x10081166 => return "XF86XK_Info",
        0x10081177 => return "XF86XK_AspectRatio",
        0x10081185 => return "XF86XK_DVD",
        0x10081188 => return "XF86XK_Audio",
        0x10081192 => return "XF86XK_ChannelUp",
        0x10081193 => return "XF86XK_ChannelDown",
        0x1008119b => return "XF86XK_Break",
        0x100811a0 => return "XF86XK_VideoPhone",
        0x100811a4 => return "XF86XK_ZoomReset",
        0x100811a6 => return "XF86XK_Editor",
        0x100811a8 => return "XF86XK_GraphicsEditor",
        0x100811a9 => return "XF86XK_Presentation",
        0x100811aa => return "XF86XK_Database",
        0x100811ac => return "XF86XK_Voicemail",
        0x100811ad => return "XF86XK_Addressbook",
        0x100811af => return "XF86XK_DisplayToggle",
        0x100811b0 => return "XF86XK_SpellCheck",
        0x100811b6 => return "XF86XK_ContextMenu",
        0x100811b7 => return "XF86XK_MediaRepeat",
        0x100811b8 => return "XF86XK_10ChannelsUp",
        0x100811b9 => return "XF86XK_10ChannelsDown",
        0x100811ba => return "XF86XK_Images",
        0x100811bc => return "XF86XK_NotificationCenter",
        0x100811bd => return "XF86XK_PickupPhone",
        0x100811be => return "XF86XK_HangupPhone",
        0x100811d0 => return "XF86XK_Fn",
        0x100811d1 => return "XF86XK_Fn_Esc",
        0x100811e5 => return "XF86XK_FnRightShift",
        0x10081200 => return "XF86XK_Numeric0",
        0x10081201 => return "XF86XK_Numeric1",
        0x10081202 => return "XF86XK_Numeric2",
        0x10081203 => return "XF86XK_Numeric3",
        0x10081204 => return "XF86XK_Numeric4",
        0x10081205 => return "XF86XK_Numeric5",
        0x10081206 => return "XF86XK_Numeric6",
        0x10081207 => return "XF86XK_Numeric7",
        0x10081208 => return "XF86XK_Numeric8",
        0x10081209 => return "XF86XK_Numeric9",
        0x1008120a => return "XF86XK_NumericStar",
        0x1008120b => return "XF86XK_NumericPound",
        0x1008120c => return "XF86XK_NumericA",
        0x1008120d => return "XF86XK_NumericB",
        0x1008120e => return "XF86XK_NumericC",
        0x1008120f => return "XF86XK_NumericD",
        0x10081210 => return "XF86XK_CameraFocus",
        0x10081211 => return "XF86XK_WPSButton",
        0x10081215 => return "XF86XK_CameraZoomIn",
        0x10081216 => return "XF86XK_CameraZoomOut",
        0x10081217 => return "XF86XK_CameraUp",
        0x10081218 => return "XF86XK_CameraDown",
        0x10081219 => return "XF86XK_CameraLeft",
        0x1008121a => return "XF86XK_CameraRight",
        0x1008121b => return "XF86XK_AttendantOn",
        0x1008121c => return "XF86XK_AttendantOff",
        0x1008121d => return "XF86XK_AttendantToggle",
        0x1008121e => return "XF86XK_LightsToggle",
        0x10081230 => return "XF86XK_ALSToggle",
        0x10081240 => return "XF86XK_Buttonconfig",
        0x10081241 => return "XF86XK_Taskmanager",
        0x10081242 => return "XF86XK_Journal",
        0x10081243 => return "XF86XK_ControlPanel",
        0x10081244 => return "XF86XK_AppSelect",
        0x10081245 => return "XF86XK_Screensaver",
        0x10081246 => return "XF86XK_VoiceCommand",
        0x10081247 => return "XF86XK_Assistant",
        0x10081249 => return "XF86XK_EmojiPicker",
        0x1008124a => return "XF86XK_Dictate",
        0x1008124b => return "XF86XK_CameraAccessEnable",
        0x1008124c => return "XF86XK_CameraAccessDisable",
        0x1008124d => return "XF86XK_CameraAccessToggle",
        0x10081250 => return "XF86XK_BrightnessMin",
        0x10081251 => return "XF86XK_BrightnessMax",
        0x10081260 => return "XF86XK_KbdInputAssistPrev",
        0x10081261 => return "XF86XK_KbdInputAssistNext",
        0x10081262 => return "XF86XK_KbdInputAssistPrevgroup",
        0x10081263 => return "XF86XK_KbdInputAssistNextgroup",
        0x10081264 => return "XF86XK_KbdInputAssistAccept",
        0x10081265 => return "XF86XK_KbdInputAssistCancel",
        0x10081266 => return "XF86XK_RightUp",
        0x10081267 => return "XF86XK_RightDown",
        0x10081268 => return "XF86XK_LeftUp",
        0x10081269 => return "XF86XK_LeftDown",
        0x1008126a => return "XF86XK_RootMenu",
        0x1008126b => return "XF86XK_MediaTopMenu",
        0x1008126c => return "XF86XK_Numeric11",
        0x1008126d => return "XF86XK_Numeric12",
        0x1008126e => return "XF86XK_AudioDesc",
        0x1008126f => return "XF86XK_3DMode",
        0x10081270 => return "XF86XK_NextFavorite",
        0x10081271 => return "XF86XK_StopRecord",
        0x10081272 => return "XF86XK_PauseRecord",
        0x10081273 => return "XF86XK_VOD",
        0x10081274 => return "XF86XK_Unmute",
        0x10081275 => return "XF86XK_FastReverse",
        0x10081276 => return "XF86XK_SlowReverse",
        0x10081277 => return "XF86XK_Data",
        0x10081278 => return "XF86XK_OnScreenKeyboard",
        0x10081279 => return "XF86XK_PrivacyScreenToggle",
        0x1008127a => return "XF86XK_SelectiveScreenshot",
        0x1008127b => return "XF86XK_NextElement",
        0x1008127c => return "XF86XK_PreviousElement",
        0x1008127d => return "XF86XK_AutopilotEngageToggle",
        0x1008127e => return "XF86XK_MarkWaypoint",
        0x1008127f => return "XF86XK_Sos",
        0x10081280 => return "XF86XK_NavChart",
        0x10081281 => return "XF86XK_FishingChart",
        0x10081282 => return "XF86XK_SingleRangeRadar",
        0x10081283 => return "XF86XK_DualRangeRadar",
        0x10081284 => return "XF86XK_RadarOverlay",
        0x10081285 => return "XF86XK_TraditionalSonar",
        0x10081286 => return "XF86XK_ClearvuSonar",
        0x10081287 => return "XF86XK_SidevuSonar",
        0x10081288 => return "XF86XK_NavInfo",
        0x10081290 => return "XF86XK_Macro1",
        0x10081291 => return "XF86XK_Macro2",
        0x10081292 => return "XF86XK_Macro3",
        0x10081293 => return "XF86XK_Macro4",
        0x10081294 => return "XF86XK_Macro5",
        0x10081295 => return "XF86XK_Macro6",
        0x10081296 => return "XF86XK_Macro7",
        0x10081297 => return "XF86XK_Macro8",
        0x10081298 => return "XF86XK_Macro9",
        0x10081299 => return "XF86XK_Macro10",
        0x1008129a => return "XF86XK_Macro11",
        0x1008129b => return "XF86XK_Macro12",
        0x1008129c => return "XF86XK_Macro13",
        0x1008129d => return "XF86XK_Macro14",
        0x1008129e => return "XF86XK_Macro15",
        0x1008129f => return "XF86XK_Macro16",
        0x100812a0 => return "XF86XK_Macro17",
        0x100812a1 => return "XF86XK_Macro18",
        0x100812a2 => return "XF86XK_Macro19",
        0x100812a3 => return "XF86XK_Macro20",
        0x100812a4 => return "XF86XK_Macro21",
        0x100812a5 => return "XF86XK_Macro22",
        0x100812a6 => return "XF86XK_Macro23",
        0x100812a7 => return "XF86XK_Macro24",
        0x100812a8 => return "XF86XK_Macro25",
        0x100812a9 => return "XF86XK_Macro26",
        0x100812aa => return "XF86XK_Macro27",
        0x100812ab => return "XF86XK_Macro28",
        0x100812ac => return "XF86XK_Macro29",
        0x100812ad => return "XF86XK_Macro30",
        0x100812b0 => return "XF86XK_MacroRecordStart",
        0x100812b1 => return "XF86XK_MacroRecordStop",
        0x100812b2 => return "XF86XK_MacroPresetCycle",
        0x100812b3 => return "XF86XK_MacroPreset1",
        0x100812b4 => return "XF86XK_MacroPreset2",
        0x100812b5 => return "XF86XK_MacroPreset3",
        0x100812b8 => return "XF86XK_KbdLcdMenu1",
        0x100812b9 => return "XF86XK_KbdLcdMenu2",
        0x100812ba => return "XF86XK_KbdLcdMenu3",
        0x100812bb => return "XF86XK_KbdLcdMenu4",
        0x100812bc => return "XF86XK_KbdLcdMenu5",
        0x1005ff00 => return "SunXK_FA_Grave",
        0x1005ff01 => return "SunXK_FA_Circum",
        0x1005ff02 => return "SunXK_FA_Tilde",
        0x1005ff03 => return "SunXK_FA_Acute",
        0x1005ff04 => return "SunXK_FA_Diaeresis",
        0x1005ff05 => return "SunXK_FA_Cedilla",
        0x1005ff10 => return "SunXK_F36",
        0x1005ff11 => return "SunXK_F37",
        0x1005ff60 => return "SunXK_Sys_Req",
        0x1005ff70 => return "SunXK_Props",
        0x1005ff71 => return "SunXK_Front",
        0x1005ff72 => return "SunXK_Copy",
        0x1005ff73 => return "SunXK_Open",
        0x1005ff74 => return "SunXK_Paste",
        0x1005ff75 => return "SunXK_Cut",
        0x1005ff76 => return "SunXK_PowerSwitch",
        0x1005ff77 => return "SunXK_AudioLowerVolume",
        0x1005ff78 => return "SunXK_AudioMute",
        0x1005ff79 => return "SunXK_AudioRaiseVolume",
        0x1005ff7a => return "SunXK_VideoDegauss",
        0x1005ff7b => return "SunXK_VideoLowerBrightness",
        0x1005ff7c => return "SunXK_VideoRaiseBrightness",
        0x1005ff7d => return "SunXK_PowerSwitchShift",
        0x1000feb0 => return "DXK_ring_accent",
        0x1000fe5e => return "DXK_circumflex_accent",
        0x1000fe2c => return "DXK_cedilla_accent",
        0x1000fe27 => return "DXK_acute_accent",
        0x1000fe60 => return "DXK_grave_accent",
        0x1000fe7e => return "DXK_tilde",
        0x1000fe22 => return "DXK_diaeresis",
        0x1000ff00 => return "DXK_Remove",
        0x1000ff6f => return "hpXK_ClearLine",
        0x1000ff70 => return "hpXK_InsertLine",
        0x1000ff71 => return "hpXK_DeleteLine",
        0x1000ff72 => return "hpXK_InsertChar",
        0x1000ff73 => return "hpXK_DeleteChar",
        0x1000ff74 => return "hpXK_BackTab",
        0x1000ff75 => return "hpXK_KP_BackTab",
        0x1000ff48 => return "hpXK_Modelock1",
        0x1000ff49 => return "hpXK_Modelock2",
        0x1000ff6c => return "hpXK_Reset",
        0x1000ff6d => return "hpXK_System",
        0x1000ff6e => return "hpXK_User",
        0x100000a8 => return "hpXK_mute_acute",
        0x100000a9 => return "hpXK_mute_grave",
        0x100000aa => return "hpXK_mute_asciicircum",
        0x100000ab => return "hpXK_mute_diaeresis",
        0x100000ac => return "hpXK_mute_asciitilde",
        0x100000af => return "hpXK_lira",
        0x100000be => return "hpXK_guilder",
        0x100000ee => return "hpXK_IO",
        0x100000f6 => return "hpXK_longminus",
        0x100000fc => return "hpXK_block",
        0x1004ff02 => return "osfXK_Copy",
        0x1004ff03 => return "osfXK_Cut",
        0x1004ff04 => return "osfXK_Paste",
        0x1004ff07 => return "osfXK_BackTab",
        0x1004ff08 => return "osfXK_BackSpace",
        0x1004ff0b => return "osfXK_Clear",
        0x1004ff1b => return "osfXK_Escape",
        0x1004ff31 => return "osfXK_AddMode",
        0x1004ff32 => return "osfXK_PrimaryPaste",
        0x1004ff33 => return "osfXK_QuickPaste",
        0x1004ff40 => return "osfXK_PageLeft",
        0x1004ff41 => return "osfXK_PageUp",
        0x1004ff42 => return "osfXK_PageDown",
        0x1004ff43 => return "osfXK_PageRight",
        0x1004ff44 => return "osfXK_Activate",
        0x1004ff45 => return "osfXK_MenuBar",
        0x1004ff51 => return "osfXK_Left",
        0x1004ff52 => return "osfXK_Up",
        0x1004ff53 => return "osfXK_Right",
        0x1004ff54 => return "osfXK_Down",
        0x1004ff57 => return "osfXK_EndLine",
        0x1004ff58 => return "osfXK_BeginLine",
        0x1004ff59 => return "osfXK_EndData",
        0x1004ff5a => return "osfXK_BeginData",
        0x1004ff5b => return "osfXK_PrevMenu",
        0x1004ff5c => return "osfXK_NextMenu",
        0x1004ff5d => return "osfXK_PrevField",
        0x1004ff5e => return "osfXK_NextField",
        0x1004ff60 => return "osfXK_Select",
        0x1004ff63 => return "osfXK_Insert",
        0x1004ff65 => return "osfXK_Undo",
        0x1004ff67 => return "osfXK_Menu",
        0x1004ff69 => return "osfXK_Cancel",
        0x1004ff6a => return "osfXK_Help",
        0x1004ff71 => return "osfXK_SelectAll",
        0x1004ff72 => return "osfXK_DeselectAll",
        0x1004ff73 => return "osfXK_Reselect",
        0x1004ff74 => return "osfXK_Extend",
        0x1004ff78 => return "osfXK_Restore",
        0x1004ffff => return "osfXK_Delete",
        0x1000ff76 => return "XK_Ext16bit_L",
        0x1000ff77 => return "XK_Ext16bit_R",
        else => return null,
    }
}

pub fn keysymFromNamePart3(s: []const u8): (u32)? {
    if (std.mem.eql(u8, s, "XK_EuroSign")) { return 0x20ac; }
    if (std.mem.eql(u8, s, "XK_zerosuperior")) { return 0x1002070; }
    if (std.mem.eql(u8, s, "XK_foursuperior")) { return 0x1002074; }
    if (std.mem.eql(u8, s, "XK_fivesuperior")) { return 0x1002075; }
    if (std.mem.eql(u8, s, "XK_sixsuperior")) { return 0x1002076; }
    if (std.mem.eql(u8, s, "XK_sevensuperior")) { return 0x1002077; }
    if (std.mem.eql(u8, s, "XK_eightsuperior")) { return 0x1002078; }
    if (std.mem.eql(u8, s, "XK_ninesuperior")) { return 0x1002079; }
    if (std.mem.eql(u8, s, "XK_zerosubscript")) { return 0x1002080; }
    if (std.mem.eql(u8, s, "XK_onesubscript")) { return 0x1002081; }
    if (std.mem.eql(u8, s, "XK_twosubscript")) { return 0x1002082; }
    if (std.mem.eql(u8, s, "XK_threesubscript")) { return 0x1002083; }
    if (std.mem.eql(u8, s, "XK_foursubscript")) { return 0x1002084; }
    if (std.mem.eql(u8, s, "XK_fivesubscript")) { return 0x1002085; }
    if (std.mem.eql(u8, s, "XK_sixsubscript")) { return 0x1002086; }
    if (std.mem.eql(u8, s, "XK_sevensubscript")) { return 0x1002087; }
    if (std.mem.eql(u8, s, "XK_eightsubscript")) { return 0x1002088; }
    if (std.mem.eql(u8, s, "XK_ninesubscript")) { return 0x1002089; }
    if (std.mem.eql(u8, s, "XK_partdifferential")) { return 0x1002202; }
    if (std.mem.eql(u8, s, "XK_emptyset")) { return 0x1002205; }
    if (std.mem.eql(u8, s, "XK_elementof")) { return 0x1002208; }
    if (std.mem.eql(u8, s, "XK_notelementof")) { return 0x1002209; }
    if (std.mem.eql(u8, s, "XK_containsas")) { return 0x100220b; }
    if (std.mem.eql(u8, s, "XK_squareroot")) { return 0x100221a; }
    if (std.mem.eql(u8, s, "XK_cuberoot")) { return 0x100221b; }
    if (std.mem.eql(u8, s, "XK_fourthroot")) { return 0x100221c; }
    if (std.mem.eql(u8, s, "XK_dintegral")) { return 0x100222c; }
    if (std.mem.eql(u8, s, "XK_tintegral")) { return 0x100222d; }
    if (std.mem.eql(u8, s, "XK_because")) { return 0x1002235; }
    if (std.mem.eql(u8, s, "XK_approxeq")) { return 0x1002248; }
    if (std.mem.eql(u8, s, "XK_notapproxeq")) { return 0x1002247; }
    if (std.mem.eql(u8, s, "XK_notidentical")) { return 0x1002262; }
    if (std.mem.eql(u8, s, "XK_stricteq")) { return 0x1002263; }
    if (std.mem.eql(u8, s, "XK_braille_dot_1")) { return 0xfff1; }
    if (std.mem.eql(u8, s, "XK_braille_dot_2")) { return 0xfff2; }
    if (std.mem.eql(u8, s, "XK_braille_dot_3")) { return 0xfff3; }
    if (std.mem.eql(u8, s, "XK_braille_dot_4")) { return 0xfff4; }
    if (std.mem.eql(u8, s, "XK_braille_dot_5")) { return 0xfff5; }
    if (std.mem.eql(u8, s, "XK_braille_dot_6")) { return 0xfff6; }
    if (std.mem.eql(u8, s, "XK_braille_dot_7")) { return 0xfff7; }
    if (std.mem.eql(u8, s, "XK_braille_dot_8")) { return 0xfff8; }
    if (std.mem.eql(u8, s, "XK_braille_dot_9")) { return 0xfff9; }
    if (std.mem.eql(u8, s, "XK_braille_dot_10")) { return 0xfffa; }
    if (std.mem.eql(u8, s, "XK_braille_blank")) { return 0x1002800; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1")) { return 0x1002801; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2")) { return 0x1002802; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12")) { return 0x1002803; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3")) { return 0x1002804; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13")) { return 0x1002805; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23")) { return 0x1002806; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123")) { return 0x1002807; }
    if (std.mem.eql(u8, s, "XK_braille_dots_4")) { return 0x1002808; }
    if (std.mem.eql(u8, s, "XK_braille_dots_14")) { return 0x1002809; }
    if (std.mem.eql(u8, s, "XK_braille_dots_24")) { return 0x100280a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_124")) { return 0x100280b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_34")) { return 0x100280c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_134")) { return 0x100280d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_234")) { return 0x100280e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1234")) { return 0x100280f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_5")) { return 0x1002810; }
    if (std.mem.eql(u8, s, "XK_braille_dots_15")) { return 0x1002811; }
    if (std.mem.eql(u8, s, "XK_braille_dots_25")) { return 0x1002812; }
    if (std.mem.eql(u8, s, "XK_braille_dots_125")) { return 0x1002813; }
    if (std.mem.eql(u8, s, "XK_braille_dots_35")) { return 0x1002814; }
    if (std.mem.eql(u8, s, "XK_braille_dots_135")) { return 0x1002815; }
    if (std.mem.eql(u8, s, "XK_braille_dots_235")) { return 0x1002816; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1235")) { return 0x1002817; }
    if (std.mem.eql(u8, s, "XK_braille_dots_45")) { return 0x1002818; }
    if (std.mem.eql(u8, s, "XK_braille_dots_145")) { return 0x1002819; }
    if (std.mem.eql(u8, s, "XK_braille_dots_245")) { return 0x100281a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1245")) { return 0x100281b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_345")) { return 0x100281c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1345")) { return 0x100281d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2345")) { return 0x100281e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12345")) { return 0x100281f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_6")) { return 0x1002820; }
    if (std.mem.eql(u8, s, "XK_braille_dots_16")) { return 0x1002821; }
    if (std.mem.eql(u8, s, "XK_braille_dots_26")) { return 0x1002822; }
    if (std.mem.eql(u8, s, "XK_braille_dots_126")) { return 0x1002823; }
    if (std.mem.eql(u8, s, "XK_braille_dots_36")) { return 0x1002824; }
    if (std.mem.eql(u8, s, "XK_braille_dots_136")) { return 0x1002825; }
    if (std.mem.eql(u8, s, "XK_braille_dots_236")) { return 0x1002826; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1236")) { return 0x1002827; }
    if (std.mem.eql(u8, s, "XK_braille_dots_46")) { return 0x1002828; }
    if (std.mem.eql(u8, s, "XK_braille_dots_146")) { return 0x1002829; }
    if (std.mem.eql(u8, s, "XK_braille_dots_246")) { return 0x100282a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1246")) { return 0x100282b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_346")) { return 0x100282c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1346")) { return 0x100282d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2346")) { return 0x100282e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12346")) { return 0x100282f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_56")) { return 0x1002830; }
    if (std.mem.eql(u8, s, "XK_braille_dots_156")) { return 0x1002831; }
    if (std.mem.eql(u8, s, "XK_braille_dots_256")) { return 0x1002832; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1256")) { return 0x1002833; }
    if (std.mem.eql(u8, s, "XK_braille_dots_356")) { return 0x1002834; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1356")) { return 0x1002835; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2356")) { return 0x1002836; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12356")) { return 0x1002837; }
    if (std.mem.eql(u8, s, "XK_braille_dots_456")) { return 0x1002838; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1456")) { return 0x1002839; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2456")) { return 0x100283a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12456")) { return 0x100283b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3456")) { return 0x100283c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13456")) { return 0x100283d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23456")) { return 0x100283e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123456")) { return 0x100283f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_7")) { return 0x1002840; }
    if (std.mem.eql(u8, s, "XK_braille_dots_17")) { return 0x1002841; }
    if (std.mem.eql(u8, s, "XK_braille_dots_27")) { return 0x1002842; }
    if (std.mem.eql(u8, s, "XK_braille_dots_127")) { return 0x1002843; }
    if (std.mem.eql(u8, s, "XK_braille_dots_37")) { return 0x1002844; }
    if (std.mem.eql(u8, s, "XK_braille_dots_137")) { return 0x1002845; }
    if (std.mem.eql(u8, s, "XK_braille_dots_237")) { return 0x1002846; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1237")) { return 0x1002847; }
    if (std.mem.eql(u8, s, "XK_braille_dots_47")) { return 0x1002848; }
    if (std.mem.eql(u8, s, "XK_braille_dots_147")) { return 0x1002849; }
    if (std.mem.eql(u8, s, "XK_braille_dots_247")) { return 0x100284a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1247")) { return 0x100284b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_347")) { return 0x100284c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1347")) { return 0x100284d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2347")) { return 0x100284e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12347")) { return 0x100284f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_57")) { return 0x1002850; }
    if (std.mem.eql(u8, s, "XK_braille_dots_157")) { return 0x1002851; }
    if (std.mem.eql(u8, s, "XK_braille_dots_257")) { return 0x1002852; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1257")) { return 0x1002853; }
    if (std.mem.eql(u8, s, "XK_braille_dots_357")) { return 0x1002854; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1357")) { return 0x1002855; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2357")) { return 0x1002856; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12357")) { return 0x1002857; }
    if (std.mem.eql(u8, s, "XK_braille_dots_457")) { return 0x1002858; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1457")) { return 0x1002859; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2457")) { return 0x100285a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12457")) { return 0x100285b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3457")) { return 0x100285c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13457")) { return 0x100285d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23457")) { return 0x100285e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123457")) { return 0x100285f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_67")) { return 0x1002860; }
    if (std.mem.eql(u8, s, "XK_braille_dots_167")) { return 0x1002861; }
    if (std.mem.eql(u8, s, "XK_braille_dots_267")) { return 0x1002862; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1267")) { return 0x1002863; }
    if (std.mem.eql(u8, s, "XK_braille_dots_367")) { return 0x1002864; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1367")) { return 0x1002865; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2367")) { return 0x1002866; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12367")) { return 0x1002867; }
    if (std.mem.eql(u8, s, "XK_braille_dots_467")) { return 0x1002868; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1467")) { return 0x1002869; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2467")) { return 0x100286a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12467")) { return 0x100286b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3467")) { return 0x100286c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13467")) { return 0x100286d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23467")) { return 0x100286e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123467")) { return 0x100286f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_567")) { return 0x1002870; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1567")) { return 0x1002871; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2567")) { return 0x1002872; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12567")) { return 0x1002873; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3567")) { return 0x1002874; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13567")) { return 0x1002875; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23567")) { return 0x1002876; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123567")) { return 0x1002877; }
    if (std.mem.eql(u8, s, "XK_braille_dots_4567")) { return 0x1002878; }
    if (std.mem.eql(u8, s, "XK_braille_dots_14567")) { return 0x1002879; }
    if (std.mem.eql(u8, s, "XK_braille_dots_24567")) { return 0x100287a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_124567")) { return 0x100287b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_34567")) { return 0x100287c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_134567")) { return 0x100287d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_234567")) { return 0x100287e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1234567")) { return 0x100287f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_8")) { return 0x1002880; }
    if (std.mem.eql(u8, s, "XK_braille_dots_18")) { return 0x1002881; }
    if (std.mem.eql(u8, s, "XK_braille_dots_28")) { return 0x1002882; }
    if (std.mem.eql(u8, s, "XK_braille_dots_128")) { return 0x1002883; }
    if (std.mem.eql(u8, s, "XK_braille_dots_38")) { return 0x1002884; }
    if (std.mem.eql(u8, s, "XK_braille_dots_138")) { return 0x1002885; }
    if (std.mem.eql(u8, s, "XK_braille_dots_238")) { return 0x1002886; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1238")) { return 0x1002887; }
    if (std.mem.eql(u8, s, "XK_braille_dots_48")) { return 0x1002888; }
    if (std.mem.eql(u8, s, "XK_braille_dots_148")) { return 0x1002889; }
    if (std.mem.eql(u8, s, "XK_braille_dots_248")) { return 0x100288a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1248")) { return 0x100288b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_348")) { return 0x100288c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1348")) { return 0x100288d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2348")) { return 0x100288e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12348")) { return 0x100288f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_58")) { return 0x1002890; }
    if (std.mem.eql(u8, s, "XK_braille_dots_158")) { return 0x1002891; }
    if (std.mem.eql(u8, s, "XK_braille_dots_258")) { return 0x1002892; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1258")) { return 0x1002893; }
    if (std.mem.eql(u8, s, "XK_braille_dots_358")) { return 0x1002894; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1358")) { return 0x1002895; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2358")) { return 0x1002896; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12358")) { return 0x1002897; }
    if (std.mem.eql(u8, s, "XK_braille_dots_458")) { return 0x1002898; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1458")) { return 0x1002899; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2458")) { return 0x100289a; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12458")) { return 0x100289b; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3458")) { return 0x100289c; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13458")) { return 0x100289d; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23458")) { return 0x100289e; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123458")) { return 0x100289f; }
    if (std.mem.eql(u8, s, "XK_braille_dots_68")) { return 0x10028a0; }
    if (std.mem.eql(u8, s, "XK_braille_dots_168")) { return 0x10028a1; }
    if (std.mem.eql(u8, s, "XK_braille_dots_268")) { return 0x10028a2; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1268")) { return 0x10028a3; }
    if (std.mem.eql(u8, s, "XK_braille_dots_368")) { return 0x10028a4; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1368")) { return 0x10028a5; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2368")) { return 0x10028a6; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12368")) { return 0x10028a7; }
    if (std.mem.eql(u8, s, "XK_braille_dots_468")) { return 0x10028a8; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1468")) { return 0x10028a9; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2468")) { return 0x10028aa; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12468")) { return 0x10028ab; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3468")) { return 0x10028ac; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13468")) { return 0x10028ad; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23468")) { return 0x10028ae; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123468")) { return 0x10028af; }
    if (std.mem.eql(u8, s, "XK_braille_dots_568")) { return 0x10028b0; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1568")) { return 0x10028b1; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2568")) { return 0x10028b2; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12568")) { return 0x10028b3; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3568")) { return 0x10028b4; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13568")) { return 0x10028b5; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23568")) { return 0x10028b6; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123568")) { return 0x10028b7; }
    if (std.mem.eql(u8, s, "XK_braille_dots_4568")) { return 0x10028b8; }
    if (std.mem.eql(u8, s, "XK_braille_dots_14568")) { return 0x10028b9; }
    if (std.mem.eql(u8, s, "XK_braille_dots_24568")) { return 0x10028ba; }
    if (std.mem.eql(u8, s, "XK_braille_dots_124568")) { return 0x10028bb; }
    if (std.mem.eql(u8, s, "XK_braille_dots_34568")) { return 0x10028bc; }
    if (std.mem.eql(u8, s, "XK_braille_dots_134568")) { return 0x10028bd; }
    if (std.mem.eql(u8, s, "XK_braille_dots_234568")) { return 0x10028be; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1234568")) { return 0x10028bf; }
    if (std.mem.eql(u8, s, "XK_braille_dots_78")) { return 0x10028c0; }
    if (std.mem.eql(u8, s, "XK_braille_dots_178")) { return 0x10028c1; }
    if (std.mem.eql(u8, s, "XK_braille_dots_278")) { return 0x10028c2; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1278")) { return 0x10028c3; }
    if (std.mem.eql(u8, s, "XK_braille_dots_378")) { return 0x10028c4; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1378")) { return 0x10028c5; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2378")) { return 0x10028c6; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12378")) { return 0x10028c7; }
    if (std.mem.eql(u8, s, "XK_braille_dots_478")) { return 0x10028c8; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1478")) { return 0x10028c9; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2478")) { return 0x10028ca; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12478")) { return 0x10028cb; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3478")) { return 0x10028cc; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13478")) { return 0x10028cd; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23478")) { return 0x10028ce; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123478")) { return 0x10028cf; }
    if (std.mem.eql(u8, s, "XK_braille_dots_578")) { return 0x10028d0; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1578")) { return 0x10028d1; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2578")) { return 0x10028d2; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12578")) { return 0x10028d3; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3578")) { return 0x10028d4; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13578")) { return 0x10028d5; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23578")) { return 0x10028d6; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123578")) { return 0x10028d7; }
    if (std.mem.eql(u8, s, "XK_braille_dots_4578")) { return 0x10028d8; }
    if (std.mem.eql(u8, s, "XK_braille_dots_14578")) { return 0x10028d9; }
    if (std.mem.eql(u8, s, "XK_braille_dots_24578")) { return 0x10028da; }
    if (std.mem.eql(u8, s, "XK_braille_dots_124578")) { return 0x10028db; }
    if (std.mem.eql(u8, s, "XK_braille_dots_34578")) { return 0x10028dc; }
    if (std.mem.eql(u8, s, "XK_braille_dots_134578")) { return 0x10028dd; }
    if (std.mem.eql(u8, s, "XK_braille_dots_234578")) { return 0x10028de; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1234578")) { return 0x10028df; }
    if (std.mem.eql(u8, s, "XK_braille_dots_678")) { return 0x10028e0; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1678")) { return 0x10028e1; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2678")) { return 0x10028e2; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12678")) { return 0x10028e3; }
    if (std.mem.eql(u8, s, "XK_braille_dots_3678")) { return 0x10028e4; }
    if (std.mem.eql(u8, s, "XK_braille_dots_13678")) { return 0x10028e5; }
    if (std.mem.eql(u8, s, "XK_braille_dots_23678")) { return 0x10028e6; }
    if (std.mem.eql(u8, s, "XK_braille_dots_123678")) { return 0x10028e7; }
    if (std.mem.eql(u8, s, "XK_braille_dots_4678")) { return 0x10028e8; }
    if (std.mem.eql(u8, s, "XK_braille_dots_14678")) { return 0x10028e9; }
    if (std.mem.eql(u8, s, "XK_braille_dots_24678")) { return 0x10028ea; }
    if (std.mem.eql(u8, s, "XK_braille_dots_124678")) { return 0x10028eb; }
    if (std.mem.eql(u8, s, "XK_braille_dots_34678")) { return 0x10028ec; }
    if (std.mem.eql(u8, s, "XK_braille_dots_134678")) { return 0x10028ed; }
    if (std.mem.eql(u8, s, "XK_braille_dots_234678")) { return 0x10028ee; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1234678")) { return 0x10028ef; }
    if (std.mem.eql(u8, s, "XK_braille_dots_5678")) { return 0x10028f0; }
    if (std.mem.eql(u8, s, "XK_braille_dots_15678")) { return 0x10028f1; }
    if (std.mem.eql(u8, s, "XK_braille_dots_25678")) { return 0x10028f2; }
    if (std.mem.eql(u8, s, "XK_braille_dots_125678")) { return 0x10028f3; }
    if (std.mem.eql(u8, s, "XK_braille_dots_35678")) { return 0x10028f4; }
    if (std.mem.eql(u8, s, "XK_braille_dots_135678")) { return 0x10028f5; }
    if (std.mem.eql(u8, s, "XK_braille_dots_235678")) { return 0x10028f6; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1235678")) { return 0x10028f7; }
    if (std.mem.eql(u8, s, "XK_braille_dots_45678")) { return 0x10028f8; }
    if (std.mem.eql(u8, s, "XK_braille_dots_145678")) { return 0x10028f9; }
    if (std.mem.eql(u8, s, "XK_braille_dots_245678")) { return 0x10028fa; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1245678")) { return 0x10028fb; }
    if (std.mem.eql(u8, s, "XK_braille_dots_345678")) { return 0x10028fc; }
    if (std.mem.eql(u8, s, "XK_braille_dots_1345678")) { return 0x10028fd; }
    if (std.mem.eql(u8, s, "XK_braille_dots_2345678")) { return 0x10028fe; }
    if (std.mem.eql(u8, s, "XK_braille_dots_12345678")) { return 0x10028ff; }
    if (std.mem.eql(u8, s, "XK_Sinh_ng")) { return 0x1000d82; }
    if (std.mem.eql(u8, s, "XK_Sinh_h2")) { return 0x1000d83; }
    if (std.mem.eql(u8, s, "XK_Sinh_a")) { return 0x1000d85; }
    if (std.mem.eql(u8, s, "XK_Sinh_aa")) { return 0x1000d86; }
    if (std.mem.eql(u8, s, "XK_Sinh_ae")) { return 0x1000d87; }
    if (std.mem.eql(u8, s, "XK_Sinh_aee")) { return 0x1000d88; }
    if (std.mem.eql(u8, s, "XK_Sinh_i")) { return 0x1000d89; }
    if (std.mem.eql(u8, s, "XK_Sinh_ii")) { return 0x1000d8a; }
    if (std.mem.eql(u8, s, "XK_Sinh_u")) { return 0x1000d8b; }
    if (std.mem.eql(u8, s, "XK_Sinh_uu")) { return 0x1000d8c; }
    if (std.mem.eql(u8, s, "XK_Sinh_ri")) { return 0x1000d8d; }
    if (std.mem.eql(u8, s, "XK_Sinh_rii")) { return 0x1000d8e; }
    if (std.mem.eql(u8, s, "XK_Sinh_lu")) { return 0x1000d8f; }
    if (std.mem.eql(u8, s, "XK_Sinh_luu")) { return 0x1000d90; }
    if (std.mem.eql(u8, s, "XK_Sinh_e")) { return 0x1000d91; }
    if (std.mem.eql(u8, s, "XK_Sinh_ee")) { return 0x1000d92; }
    if (std.mem.eql(u8, s, "XK_Sinh_ai")) { return 0x1000d93; }
    if (std.mem.eql(u8, s, "XK_Sinh_o")) { return 0x1000d94; }
    if (std.mem.eql(u8, s, "XK_Sinh_oo")) { return 0x1000d95; }
    if (std.mem.eql(u8, s, "XK_Sinh_au")) { return 0x1000d96; }
    if (std.mem.eql(u8, s, "XK_Sinh_ka")) { return 0x1000d9a; }
    if (std.mem.eql(u8, s, "XK_Sinh_kha")) { return 0x1000d9b; }
    if (std.mem.eql(u8, s, "XK_Sinh_ga")) { return 0x1000d9c; }
    if (std.mem.eql(u8, s, "XK_Sinh_gha")) { return 0x1000d9d; }
    if (std.mem.eql(u8, s, "XK_Sinh_ng2")) { return 0x1000d9e; }
    if (std.mem.eql(u8, s, "XK_Sinh_nga")) { return 0x1000d9f; }
    if (std.mem.eql(u8, s, "XK_Sinh_ca")) { return 0x1000da0; }
    if (std.mem.eql(u8, s, "XK_Sinh_cha")) { return 0x1000da1; }
    if (std.mem.eql(u8, s, "XK_Sinh_ja")) { return 0x1000da2; }
    if (std.mem.eql(u8, s, "XK_Sinh_jha")) { return 0x1000da3; }
    if (std.mem.eql(u8, s, "XK_Sinh_nya")) { return 0x1000da4; }
    if (std.mem.eql(u8, s, "XK_Sinh_jnya")) { return 0x1000da5; }
    if (std.mem.eql(u8, s, "XK_Sinh_nja")) { return 0x1000da6; }
    if (std.mem.eql(u8, s, "XK_Sinh_tta")) { return 0x1000da7; }
    if (std.mem.eql(u8, s, "XK_Sinh_ttha")) { return 0x1000da8; }
    if (std.mem.eql(u8, s, "XK_Sinh_dda")) { return 0x1000da9; }
    if (std.mem.eql(u8, s, "XK_Sinh_ddha")) { return 0x1000daa; }
    if (std.mem.eql(u8, s, "XK_Sinh_nna")) { return 0x1000dab; }
    if (std.mem.eql(u8, s, "XK_Sinh_ndda")) { return 0x1000dac; }
    if (std.mem.eql(u8, s, "XK_Sinh_tha")) { return 0x1000dad; }
    if (std.mem.eql(u8, s, "XK_Sinh_thha")) { return 0x1000dae; }
    if (std.mem.eql(u8, s, "XK_Sinh_dha")) { return 0x1000daf; }
    if (std.mem.eql(u8, s, "XK_Sinh_dhha")) { return 0x1000db0; }
    if (std.mem.eql(u8, s, "XK_Sinh_na")) { return 0x1000db1; }
    if (std.mem.eql(u8, s, "XK_Sinh_ndha")) { return 0x1000db3; }
    if (std.mem.eql(u8, s, "XK_Sinh_pa")) { return 0x1000db4; }
    if (std.mem.eql(u8, s, "XK_Sinh_pha")) { return 0x1000db5; }
    if (std.mem.eql(u8, s, "XK_Sinh_ba")) { return 0x1000db6; }
    if (std.mem.eql(u8, s, "XK_Sinh_bha")) { return 0x1000db7; }
    if (std.mem.eql(u8, s, "XK_Sinh_ma")) { return 0x1000db8; }
    if (std.mem.eql(u8, s, "XK_Sinh_mba")) { return 0x1000db9; }
    if (std.mem.eql(u8, s, "XK_Sinh_ya")) { return 0x1000dba; }
    if (std.mem.eql(u8, s, "XK_Sinh_ra")) { return 0x1000dbb; }
    if (std.mem.eql(u8, s, "XK_Sinh_la")) { return 0x1000dbd; }
    if (std.mem.eql(u8, s, "XK_Sinh_va")) { return 0x1000dc0; }
    if (std.mem.eql(u8, s, "XK_Sinh_sha")) { return 0x1000dc1; }
    if (std.mem.eql(u8, s, "XK_Sinh_ssha")) { return 0x1000dc2; }
    if (std.mem.eql(u8, s, "XK_Sinh_sa")) { return 0x1000dc3; }
    if (std.mem.eql(u8, s, "XK_Sinh_ha")) { return 0x1000dc4; }
    if (std.mem.eql(u8, s, "XK_Sinh_lla")) { return 0x1000dc5; }
    if (std.mem.eql(u8, s, "XK_Sinh_fa")) { return 0x1000dc6; }
    if (std.mem.eql(u8, s, "XK_Sinh_al")) { return 0x1000dca; }
    if (std.mem.eql(u8, s, "XK_Sinh_aa2")) { return 0x1000dcf; }
    if (std.mem.eql(u8, s, "XK_Sinh_ae2")) { return 0x1000dd0; }
    if (std.mem.eql(u8, s, "XK_Sinh_aee2")) { return 0x1000dd1; }
    if (std.mem.eql(u8, s, "XK_Sinh_i2")) { return 0x1000dd2; }
    if (std.mem.eql(u8, s, "XK_Sinh_ii2")) { return 0x1000dd3; }
    if (std.mem.eql(u8, s, "XK_Sinh_u2")) { return 0x1000dd4; }
    if (std.mem.eql(u8, s, "XK_Sinh_uu2")) { return 0x1000dd6; }
    if (std.mem.eql(u8, s, "XK_Sinh_ru2")) { return 0x1000dd8; }
    if (std.mem.eql(u8, s, "XK_Sinh_e2")) { return 0x1000dd9; }
    if (std.mem.eql(u8, s, "XK_Sinh_ee2")) { return 0x1000dda; }
    if (std.mem.eql(u8, s, "XK_Sinh_ai2")) { return 0x1000ddb; }
    if (std.mem.eql(u8, s, "XK_Sinh_o2")) { return 0x1000ddc; }
    if (std.mem.eql(u8, s, "XK_Sinh_oo2")) { return 0x1000ddd; }
    if (std.mem.eql(u8, s, "XK_Sinh_au2")) { return 0x1000dde; }
    if (std.mem.eql(u8, s, "XK_Sinh_lu2")) { return 0x1000ddf; }
    if (std.mem.eql(u8, s, "XK_Sinh_ruu2")) { return 0x1000df2; }
    if (std.mem.eql(u8, s, "XK_Sinh_luu2")) { return 0x1000df3; }
    if (std.mem.eql(u8, s, "XK_Sinh_kunddaliya")) { return 0x1000df4; }
    if (std.mem.eql(u8, s, "XF86XK_ModeLock")) { return 0x1008ff01; }
    if (std.mem.eql(u8, s, "XF86XK_MonBrightnessUp")) { return 0x1008ff02; }
    if (std.mem.eql(u8, s, "XF86XK_MonBrightnessDown")) { return 0x1008ff03; }
    if (std.mem.eql(u8, s, "XF86XK_KbdLightOnOff")) { return 0x1008ff04; }
    if (std.mem.eql(u8, s, "XF86XK_KbdBrightnessUp")) { return 0x1008ff05; }
    if (std.mem.eql(u8, s, "XF86XK_KbdBrightnessDown")) { return 0x1008ff06; }
    if (std.mem.eql(u8, s, "XF86XK_MonBrightnessCycle")) { return 0x1008ff07; }
    if (std.mem.eql(u8, s, "XF86XK_Standby")) { return 0x1008ff10; }
    if (std.mem.eql(u8, s, "XF86XK_AudioLowerVolume")) { return 0x1008ff11; }
    if (std.mem.eql(u8, s, "XF86XK_AudioMute")) { return 0x1008ff12; }
    if (std.mem.eql(u8, s, "XF86XK_AudioRaiseVolume")) { return 0x1008ff13; }
    if (std.mem.eql(u8, s, "XF86XK_AudioPlay")) { return 0x1008ff14; }
    if (std.mem.eql(u8, s, "XF86XK_AudioStop")) { return 0x1008ff15; }
    if (std.mem.eql(u8, s, "XF86XK_AudioPrev")) { return 0x1008ff16; }
    if (std.mem.eql(u8, s, "XF86XK_AudioNext")) { return 0x1008ff17; }
    if (std.mem.eql(u8, s, "XF86XK_HomePage")) { return 0x1008ff18; }
    if (std.mem.eql(u8, s, "XF86XK_Mail")) { return 0x1008ff19; }
    if (std.mem.eql(u8, s, "XF86XK_Start")) { return 0x1008ff1a; }
    if (std.mem.eql(u8, s, "XF86XK_Search")) { return 0x1008ff1b; }
    if (std.mem.eql(u8, s, "XF86XK_AudioRecord")) { return 0x1008ff1c; }
    if (std.mem.eql(u8, s, "XF86XK_Calculator")) { return 0x1008ff1d; }
    if (std.mem.eql(u8, s, "XF86XK_Memo")) { return 0x1008ff1e; }
    if (std.mem.eql(u8, s, "XF86XK_ToDoList")) { return 0x1008ff1f; }
    if (std.mem.eql(u8, s, "XF86XK_Calendar")) { return 0x1008ff20; }
    if (std.mem.eql(u8, s, "XF86XK_PowerDown")) { return 0x1008ff21; }
    if (std.mem.eql(u8, s, "XF86XK_ContrastAdjust")) { return 0x1008ff22; }
    if (std.mem.eql(u8, s, "XF86XK_RockerUp")) { return 0x1008ff23; }
    if (std.mem.eql(u8, s, "XF86XK_RockerDown")) { return 0x1008ff24; }
    if (std.mem.eql(u8, s, "XF86XK_RockerEnter")) { return 0x1008ff25; }
    if (std.mem.eql(u8, s, "XF86XK_Back")) { return 0x1008ff26; }
    if (std.mem.eql(u8, s, "XF86XK_Forward")) { return 0x1008ff27; }
    if (std.mem.eql(u8, s, "XF86XK_Stop")) { return 0x1008ff28; }
    if (std.mem.eql(u8, s, "XF86XK_Refresh")) { return 0x1008ff29; }
    if (std.mem.eql(u8, s, "XF86XK_PowerOff")) { return 0x1008ff2a; }
    if (std.mem.eql(u8, s, "XF86XK_WakeUp")) { return 0x1008ff2b; }
    if (std.mem.eql(u8, s, "XF86XK_Eject")) { return 0x1008ff2c; }
    if (std.mem.eql(u8, s, "XF86XK_ScreenSaver")) { return 0x1008ff2d; }
    if (std.mem.eql(u8, s, "XF86XK_WWW")) { return 0x1008ff2e; }
    if (std.mem.eql(u8, s, "XF86XK_Sleep")) { return 0x1008ff2f; }
    if (std.mem.eql(u8, s, "XF86XK_Favorites")) { return 0x1008ff30; }
    if (std.mem.eql(u8, s, "XF86XK_AudioPause")) { return 0x1008ff31; }
    if (std.mem.eql(u8, s, "XF86XK_AudioMedia")) { return 0x1008ff32; }
    if (std.mem.eql(u8, s, "XF86XK_MyComputer")) { return 0x1008ff33; }
    if (std.mem.eql(u8, s, "XF86XK_VendorHome")) { return 0x1008ff34; }
    if (std.mem.eql(u8, s, "XF86XK_LightBulb")) { return 0x1008ff35; }
    if (std.mem.eql(u8, s, "XF86XK_Shop")) { return 0x1008ff36; }
    if (std.mem.eql(u8, s, "XF86XK_History")) { return 0x1008ff37; }
    if (std.mem.eql(u8, s, "XF86XK_OpenURL")) { return 0x1008ff38; }
    if (std.mem.eql(u8, s, "XF86XK_AddFavorite")) { return 0x1008ff39; }
    if (std.mem.eql(u8, s, "XF86XK_HotLinks")) { return 0x1008ff3a; }
    if (std.mem.eql(u8, s, "XF86XK_BrightnessAdjust")) { return 0x1008ff3b; }
    if (std.mem.eql(u8, s, "XF86XK_Finance")) { return 0x1008ff3c; }
    if (std.mem.eql(u8, s, "XF86XK_Community")) { return 0x1008ff3d; }
    if (std.mem.eql(u8, s, "XF86XK_AudioRewind")) { return 0x1008ff3e; }
    if (std.mem.eql(u8, s, "XF86XK_BackForward")) { return 0x1008ff3f; }
    if (std.mem.eql(u8, s, "XF86XK_Launch0")) { return 0x1008ff40; }
    if (std.mem.eql(u8, s, "XF86XK_Launch1")) { return 0x1008ff41; }
    if (std.mem.eql(u8, s, "XF86XK_Launch2")) { return 0x1008ff42; }
    if (std.mem.eql(u8, s, "XF86XK_Launch3")) { return 0x1008ff43; }
    if (std.mem.eql(u8, s, "XF86XK_Launch4")) { return 0x1008ff44; }
    if (std.mem.eql(u8, s, "XF86XK_Launch5")) { return 0x1008ff45; }
    if (std.mem.eql(u8, s, "XF86XK_Launch6")) { return 0x1008ff46; }
    if (std.mem.eql(u8, s, "XF86XK_Launch7")) { return 0x1008ff47; }
    if (std.mem.eql(u8, s, "XF86XK_Launch8")) { return 0x1008ff48; }
    if (std.mem.eql(u8, s, "XF86XK_Launch9")) { return 0x1008ff49; }
    if (std.mem.eql(u8, s, "XF86XK_LaunchA")) { return 0x1008ff4a; }
    if (std.mem.eql(u8, s, "XF86XK_LaunchB")) { return 0x1008ff4b; }
    if (std.mem.eql(u8, s, "XF86XK_LaunchC")) { return 0x1008ff4c; }
    if (std.mem.eql(u8, s, "XF86XK_LaunchD")) { return 0x1008ff4d; }
    if (std.mem.eql(u8, s, "XF86XK_LaunchE")) { return 0x1008ff4e; }
    if (std.mem.eql(u8, s, "XF86XK_LaunchF")) { return 0x1008ff4f; }
    if (std.mem.eql(u8, s, "XF86XK_ApplicationLeft")) { return 0x1008ff50; }
    if (std.mem.eql(u8, s, "XF86XK_ApplicationRight")) { return 0x1008ff51; }
    if (std.mem.eql(u8, s, "XF86XK_Book")) { return 0x1008ff52; }
    if (std.mem.eql(u8, s, "XF86XK_CD")) { return 0x1008ff53; }
    if (std.mem.eql(u8, s, "XF86XK_Calculater")) { return 0x1008ff54; }
    if (std.mem.eql(u8, s, "XF86XK_Clear")) { return 0x1008ff55; }
    if (std.mem.eql(u8, s, "XF86XK_Close")) { return 0x1008ff56; }
    if (std.mem.eql(u8, s, "XF86XK_Copy")) { return 0x1008ff57; }
    if (std.mem.eql(u8, s, "XF86XK_Cut")) { return 0x1008ff58; }
    if (std.mem.eql(u8, s, "XF86XK_Display")) { return 0x1008ff59; }
    if (std.mem.eql(u8, s, "XF86XK_DOS")) { return 0x1008ff5a; }
    if (std.mem.eql(u8, s, "XF86XK_Documents")) { return 0x1008ff5b; }
    if (std.mem.eql(u8, s, "XF86XK_Excel")) { return 0x1008ff5c; }
    if (std.mem.eql(u8, s, "XF86XK_Explorer")) { return 0x1008ff5d; }
    if (std.mem.eql(u8, s, "XF86XK_Game")) { return 0x1008ff5e; }
    if (std.mem.eql(u8, s, "XF86XK_Go")) { return 0x1008ff5f; }
    if (std.mem.eql(u8, s, "XF86XK_iTouch")) { return 0x1008ff60; }
    if (std.mem.eql(u8, s, "XF86XK_LogOff")) { return 0x1008ff61; }
    if (std.mem.eql(u8, s, "XF86XK_Market")) { return 0x1008ff62; }
    if (std.mem.eql(u8, s, "XF86XK_Meeting")) { return 0x1008ff63; }
    if (std.mem.eql(u8, s, "XF86XK_MenuKB")) { return 0x1008ff65; }
    if (std.mem.eql(u8, s, "XF86XK_MenuPB")) { return 0x1008ff66; }
    if (std.mem.eql(u8, s, "XF86XK_MySites")) { return 0x1008ff67; }
    if (std.mem.eql(u8, s, "XF86XK_New")) { return 0x1008ff68; }
    if (std.mem.eql(u8, s, "XF86XK_News")) { return 0x1008ff69; }
    if (std.mem.eql(u8, s, "XF86XK_OfficeHome")) { return 0x1008ff6a; }
    if (std.mem.eql(u8, s, "XF86XK_Open")) { return 0x1008ff6b; }
    if (std.mem.eql(u8, s, "XF86XK_Option")) { return 0x1008ff6c; }
    if (std.mem.eql(u8, s, "XF86XK_Paste")) { return 0x1008ff6d; }
    if (std.mem.eql(u8, s, "XF86XK_Phone")) { return 0x1008ff6e; }
    if (std.mem.eql(u8, s, "XF86XK_Q")) { return 0x1008ff70; }
    if (std.mem.eql(u8, s, "XF86XK_Reply")) { return 0x1008ff72; }
    if (std.mem.eql(u8, s, "XF86XK_Reload")) { return 0x1008ff73; }
    if (std.mem.eql(u8, s, "XF86XK_RotateWindows")) { return 0x1008ff74; }
    if (std.mem.eql(u8, s, "XF86XK_RotationPB")) { return 0x1008ff75; }
    if (std.mem.eql(u8, s, "XF86XK_RotationKB")) { return 0x1008ff76; }
    if (std.mem.eql(u8, s, "XF86XK_Save")) { return 0x1008ff77; }
    if (std.mem.eql(u8, s, "XF86XK_ScrollUp")) { return 0x1008ff78; }
    if (std.mem.eql(u8, s, "XF86XK_ScrollDown")) { return 0x1008ff79; }
    if (std.mem.eql(u8, s, "XF86XK_ScrollClick")) { return 0x1008ff7a; }
    if (std.mem.eql(u8, s, "XF86XK_Send")) { return 0x1008ff7b; }
    if (std.mem.eql(u8, s, "XF86XK_Spell")) { return 0x1008ff7c; }
    if (std.mem.eql(u8, s, "XF86XK_SplitScreen")) { return 0x1008ff7d; }
    if (std.mem.eql(u8, s, "XF86XK_Support")) { return 0x1008ff7e; }
    if (std.mem.eql(u8, s, "XF86XK_TaskPane")) { return 0x1008ff7f; }
    if (std.mem.eql(u8, s, "XF86XK_Terminal")) { return 0x1008ff80; }
    if (std.mem.eql(u8, s, "XF86XK_Tools")) { return 0x1008ff81; }
    if (std.mem.eql(u8, s, "XF86XK_Travel")) { return 0x1008ff82; }
    if (std.mem.eql(u8, s, "XF86XK_UserPB")) { return 0x1008ff84; }
    if (std.mem.eql(u8, s, "XF86XK_User1KB")) { return 0x1008ff85; }
    if (std.mem.eql(u8, s, "XF86XK_User2KB")) { return 0x1008ff86; }
    if (std.mem.eql(u8, s, "XF86XK_Video")) { return 0x1008ff87; }
    if (std.mem.eql(u8, s, "XF86XK_WheelButton")) { return 0x1008ff88; }
    if (std.mem.eql(u8, s, "XF86XK_Word")) { return 0x1008ff89; }
    if (std.mem.eql(u8, s, "XF86XK_Xfer")) { return 0x1008ff8a; }
    if (std.mem.eql(u8, s, "XF86XK_ZoomIn")) { return 0x1008ff8b; }
    if (std.mem.eql(u8, s, "XF86XK_ZoomOut")) { return 0x1008ff8c; }
    if (std.mem.eql(u8, s, "XF86XK_Away")) { return 0x1008ff8d; }
    if (std.mem.eql(u8, s, "XF86XK_Messenger")) { return 0x1008ff8e; }
    if (std.mem.eql(u8, s, "XF86XK_WebCam")) { return 0x1008ff8f; }
    if (std.mem.eql(u8, s, "XF86XK_MailForward")) { return 0x1008ff90; }
    if (std.mem.eql(u8, s, "XF86XK_Pictures")) { return 0x1008ff91; }
    if (std.mem.eql(u8, s, "XF86XK_Music")) { return 0x1008ff92; }
    if (std.mem.eql(u8, s, "XF86XK_Battery")) { return 0x1008ff93; }
    if (std.mem.eql(u8, s, "XF86XK_Bluetooth")) { return 0x1008ff94; }
    if (std.mem.eql(u8, s, "XF86XK_WLAN")) { return 0x1008ff95; }
    if (std.mem.eql(u8, s, "XF86XK_UWB")) { return 0x1008ff96; }
    if (std.mem.eql(u8, s, "XF86XK_AudioForward")) { return 0x1008ff97; }
    if (std.mem.eql(u8, s, "XF86XK_AudioRepeat")) { return 0x1008ff98; }
    if (std.mem.eql(u8, s, "XF86XK_AudioRandomPlay")) { return 0x1008ff99; }
    if (std.mem.eql(u8, s, "XF86XK_Subtitle")) { return 0x1008ff9a; }
    if (std.mem.eql(u8, s, "XF86XK_AudioCycleTrack")) { return 0x1008ff9b; }
    if (std.mem.eql(u8, s, "XF86XK_CycleAngle")) { return 0x1008ff9c; }
    if (std.mem.eql(u8, s, "XF86XK_FrameBack")) { return 0x1008ff9d; }
    if (std.mem.eql(u8, s, "XF86XK_FrameForward")) { return 0x1008ff9e; }
    if (std.mem.eql(u8, s, "XF86XK_Time")) { return 0x1008ff9f; }
    if (std.mem.eql(u8, s, "XF86XK_Select")) { return 0x1008ffa0; }
    if (std.mem.eql(u8, s, "XF86XK_View")) { return 0x1008ffa1; }
    if (std.mem.eql(u8, s, "XF86XK_TopMenu")) { return 0x1008ffa2; }
    if (std.mem.eql(u8, s, "XF86XK_Red")) { return 0x1008ffa3; }
    if (std.mem.eql(u8, s, "XF86XK_Green")) { return 0x1008ffa4; }
    if (std.mem.eql(u8, s, "XF86XK_Yellow")) { return 0x1008ffa5; }
    if (std.mem.eql(u8, s, "XF86XK_Blue")) { return 0x1008ffa6; }
    if (std.mem.eql(u8, s, "XF86XK_Suspend")) { return 0x1008ffa7; }
    if (std.mem.eql(u8, s, "XF86XK_Hibernate")) { return 0x1008ffa8; }
    if (std.mem.eql(u8, s, "XF86XK_TouchpadToggle")) { return 0x1008ffa9; }
    if (std.mem.eql(u8, s, "XF86XK_TouchpadOn")) { return 0x1008ffb0; }
    if (std.mem.eql(u8, s, "XF86XK_TouchpadOff")) { return 0x1008ffb1; }
    if (std.mem.eql(u8, s, "XF86XK_AudioMicMute")) { return 0x1008ffb2; }
    if (std.mem.eql(u8, s, "XF86XK_Keyboard")) { return 0x1008ffb3; }
    if (std.mem.eql(u8, s, "XF86XK_WWAN")) { return 0x1008ffb4; }
    if (std.mem.eql(u8, s, "XF86XK_RFKill")) { return 0x1008ffb5; }
    if (std.mem.eql(u8, s, "XF86XK_AudioPreset")) { return 0x1008ffb6; }
    if (std.mem.eql(u8, s, "XF86XK_RotationLockToggle")) { return 0x1008ffb7; }
    if (std.mem.eql(u8, s, "XF86XK_FullScreen")) { return 0x1008ffb8; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_1")) { return 0x1008fe01; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_2")) { return 0x1008fe02; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_3")) { return 0x1008fe03; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_4")) { return 0x1008fe04; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_5")) { return 0x1008fe05; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_6")) { return 0x1008fe06; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_7")) { return 0x1008fe07; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_8")) { return 0x1008fe08; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_9")) { return 0x1008fe09; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_10")) { return 0x1008fe0a; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_11")) { return 0x1008fe0b; }
    if (std.mem.eql(u8, s, "XF86XK_Switch_VT_12")) { return 0x1008fe0c; }
    if (std.mem.eql(u8, s, "XF86XK_Ungrab")) { return 0x1008fe20; }
    if (std.mem.eql(u8, s, "XF86XK_ClearGrab")) { return 0x1008fe21; }
    if (std.mem.eql(u8, s, "XF86XK_Next_VMode")) { return 0x1008fe22; }
    if (std.mem.eql(u8, s, "XF86XK_Prev_VMode")) { return 0x1008fe23; }
    if (std.mem.eql(u8, s, "XF86XK_LogWindowTree")) { return 0x1008fe24; }
    if (std.mem.eql(u8, s, "XF86XK_LogGrabInfo")) { return 0x1008fe25; }
    if (std.mem.eql(u8, s, "XF86XK_BrightnessAuto")) { return 0x100810f4; }
    if (std.mem.eql(u8, s, "XF86XK_DisplayOff")) { return 0x100810f5; }
    if (std.mem.eql(u8, s, "XF86XK_Info")) { return 0x10081166; }
    if (std.mem.eql(u8, s, "XF86XK_AspectRatio")) { return 0x10081177; }
    if (std.mem.eql(u8, s, "XF86XK_DVD")) { return 0x10081185; }
    if (std.mem.eql(u8, s, "XF86XK_Audio")) { return 0x10081188; }
    if (std.mem.eql(u8, s, "XF86XK_ChannelUp")) { return 0x10081192; }
    if (std.mem.eql(u8, s, "XF86XK_ChannelDown")) { return 0x10081193; }
    if (std.mem.eql(u8, s, "XF86XK_Break")) { return 0x1008119b; }
    if (std.mem.eql(u8, s, "XF86XK_VideoPhone")) { return 0x100811a0; }
    if (std.mem.eql(u8, s, "XF86XK_ZoomReset")) { return 0x100811a4; }
    if (std.mem.eql(u8, s, "XF86XK_Editor")) { return 0x100811a6; }
    if (std.mem.eql(u8, s, "XF86XK_GraphicsEditor")) { return 0x100811a8; }
    if (std.mem.eql(u8, s, "XF86XK_Presentation")) { return 0x100811a9; }
    if (std.mem.eql(u8, s, "XF86XK_Database")) { return 0x100811aa; }
    if (std.mem.eql(u8, s, "XF86XK_Voicemail")) { return 0x100811ac; }
    if (std.mem.eql(u8, s, "XF86XK_Addressbook")) { return 0x100811ad; }
    if (std.mem.eql(u8, s, "XF86XK_DisplayToggle")) { return 0x100811af; }
    if (std.mem.eql(u8, s, "XF86XK_SpellCheck")) { return 0x100811b0; }
    if (std.mem.eql(u8, s, "XF86XK_ContextMenu")) { return 0x100811b6; }
    if (std.mem.eql(u8, s, "XF86XK_MediaRepeat")) { return 0x100811b7; }
    if (std.mem.eql(u8, s, "XF86XK_10ChannelsUp")) { return 0x100811b8; }
    if (std.mem.eql(u8, s, "XF86XK_10ChannelsDown")) { return 0x100811b9; }
    if (std.mem.eql(u8, s, "XF86XK_Images")) { return 0x100811ba; }
    if (std.mem.eql(u8, s, "XF86XK_NotificationCenter")) { return 0x100811bc; }
    if (std.mem.eql(u8, s, "XF86XK_PickupPhone")) { return 0x100811bd; }
    if (std.mem.eql(u8, s, "XF86XK_HangupPhone")) { return 0x100811be; }
    if (std.mem.eql(u8, s, "XF86XK_Fn")) { return 0x100811d0; }
    if (std.mem.eql(u8, s, "XF86XK_Fn_Esc")) { return 0x100811d1; }
    if (std.mem.eql(u8, s, "XF86XK_FnRightShift")) { return 0x100811e5; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric0")) { return 0x10081200; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric1")) { return 0x10081201; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric2")) { return 0x10081202; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric3")) { return 0x10081203; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric4")) { return 0x10081204; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric5")) { return 0x10081205; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric6")) { return 0x10081206; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric7")) { return 0x10081207; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric8")) { return 0x10081208; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric9")) { return 0x10081209; }
    if (std.mem.eql(u8, s, "XF86XK_NumericStar")) { return 0x1008120a; }
    if (std.mem.eql(u8, s, "XF86XK_NumericPound")) { return 0x1008120b; }
    if (std.mem.eql(u8, s, "XF86XK_NumericA")) { return 0x1008120c; }
    if (std.mem.eql(u8, s, "XF86XK_NumericB")) { return 0x1008120d; }
    if (std.mem.eql(u8, s, "XF86XK_NumericC")) { return 0x1008120e; }
    if (std.mem.eql(u8, s, "XF86XK_NumericD")) { return 0x1008120f; }
    if (std.mem.eql(u8, s, "XF86XK_CameraFocus")) { return 0x10081210; }
    if (std.mem.eql(u8, s, "XF86XK_WPSButton")) { return 0x10081211; }
    if (std.mem.eql(u8, s, "XF86XK_CameraZoomIn")) { return 0x10081215; }
    if (std.mem.eql(u8, s, "XF86XK_CameraZoomOut")) { return 0x10081216; }
    if (std.mem.eql(u8, s, "XF86XK_CameraUp")) { return 0x10081217; }
    if (std.mem.eql(u8, s, "XF86XK_CameraDown")) { return 0x10081218; }
    if (std.mem.eql(u8, s, "XF86XK_CameraLeft")) { return 0x10081219; }
    if (std.mem.eql(u8, s, "XF86XK_CameraRight")) { return 0x1008121a; }
    if (std.mem.eql(u8, s, "XF86XK_AttendantOn")) { return 0x1008121b; }
    if (std.mem.eql(u8, s, "XF86XK_AttendantOff")) { return 0x1008121c; }
    if (std.mem.eql(u8, s, "XF86XK_AttendantToggle")) { return 0x1008121d; }
    if (std.mem.eql(u8, s, "XF86XK_LightsToggle")) { return 0x1008121e; }
    if (std.mem.eql(u8, s, "XF86XK_ALSToggle")) { return 0x10081230; }
    if (std.mem.eql(u8, s, "XF86XK_Buttonconfig")) { return 0x10081240; }
    if (std.mem.eql(u8, s, "XF86XK_Taskmanager")) { return 0x10081241; }
    if (std.mem.eql(u8, s, "XF86XK_Journal")) { return 0x10081242; }
    if (std.mem.eql(u8, s, "XF86XK_ControlPanel")) { return 0x10081243; }
    if (std.mem.eql(u8, s, "XF86XK_AppSelect")) { return 0x10081244; }
    if (std.mem.eql(u8, s, "XF86XK_Screensaver")) { return 0x10081245; }
    if (std.mem.eql(u8, s, "XF86XK_VoiceCommand")) { return 0x10081246; }
    if (std.mem.eql(u8, s, "XF86XK_Assistant")) { return 0x10081247; }
    if (std.mem.eql(u8, s, "XF86XK_EmojiPicker")) { return 0x10081249; }
    if (std.mem.eql(u8, s, "XF86XK_Dictate")) { return 0x1008124a; }
    if (std.mem.eql(u8, s, "XF86XK_CameraAccessEnable")) { return 0x1008124b; }
    if (std.mem.eql(u8, s, "XF86XK_CameraAccessDisable")) { return 0x1008124c; }
    if (std.mem.eql(u8, s, "XF86XK_CameraAccessToggle")) { return 0x1008124d; }
    if (std.mem.eql(u8, s, "XF86XK_BrightnessMin")) { return 0x10081250; }
    if (std.mem.eql(u8, s, "XF86XK_BrightnessMax")) { return 0x10081251; }
    if (std.mem.eql(u8, s, "XF86XK_KbdInputAssistPrev")) { return 0x10081260; }
    if (std.mem.eql(u8, s, "XF86XK_KbdInputAssistNext")) { return 0x10081261; }
    if (std.mem.eql(u8, s, "XF86XK_KbdInputAssistPrevgroup")) { return 0x10081262; }
    if (std.mem.eql(u8, s, "XF86XK_KbdInputAssistNextgroup")) { return 0x10081263; }
    if (std.mem.eql(u8, s, "XF86XK_KbdInputAssistAccept")) { return 0x10081264; }
    if (std.mem.eql(u8, s, "XF86XK_KbdInputAssistCancel")) { return 0x10081265; }
    if (std.mem.eql(u8, s, "XF86XK_RightUp")) { return 0x10081266; }
    if (std.mem.eql(u8, s, "XF86XK_RightDown")) { return 0x10081267; }
    if (std.mem.eql(u8, s, "XF86XK_LeftUp")) { return 0x10081268; }
    if (std.mem.eql(u8, s, "XF86XK_LeftDown")) { return 0x10081269; }
    if (std.mem.eql(u8, s, "XF86XK_RootMenu")) { return 0x1008126a; }
    if (std.mem.eql(u8, s, "XF86XK_MediaTopMenu")) { return 0x1008126b; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric11")) { return 0x1008126c; }
    if (std.mem.eql(u8, s, "XF86XK_Numeric12")) { return 0x1008126d; }
    if (std.mem.eql(u8, s, "XF86XK_AudioDesc")) { return 0x1008126e; }
    if (std.mem.eql(u8, s, "XF86XK_3DMode")) { return 0x1008126f; }
    if (std.mem.eql(u8, s, "XF86XK_NextFavorite")) { return 0x10081270; }
    if (std.mem.eql(u8, s, "XF86XK_StopRecord")) { return 0x10081271; }
    if (std.mem.eql(u8, s, "XF86XK_PauseRecord")) { return 0x10081272; }
    if (std.mem.eql(u8, s, "XF86XK_VOD")) { return 0x10081273; }
    if (std.mem.eql(u8, s, "XF86XK_Unmute")) { return 0x10081274; }
    if (std.mem.eql(u8, s, "XF86XK_FastReverse")) { return 0x10081275; }
    if (std.mem.eql(u8, s, "XF86XK_SlowReverse")) { return 0x10081276; }
    if (std.mem.eql(u8, s, "XF86XK_Data")) { return 0x10081277; }
    if (std.mem.eql(u8, s, "XF86XK_OnScreenKeyboard")) { return 0x10081278; }
    if (std.mem.eql(u8, s, "XF86XK_PrivacyScreenToggle")) { return 0x10081279; }
    if (std.mem.eql(u8, s, "XF86XK_SelectiveScreenshot")) { return 0x1008127a; }
    if (std.mem.eql(u8, s, "XF86XK_NextElement")) { return 0x1008127b; }
    if (std.mem.eql(u8, s, "XF86XK_PreviousElement")) { return 0x1008127c; }
    if (std.mem.eql(u8, s, "XF86XK_AutopilotEngageToggle")) { return 0x1008127d; }
    if (std.mem.eql(u8, s, "XF86XK_MarkWaypoint")) { return 0x1008127e; }
    if (std.mem.eql(u8, s, "XF86XK_Sos")) { return 0x1008127f; }
    if (std.mem.eql(u8, s, "XF86XK_NavChart")) { return 0x10081280; }
    if (std.mem.eql(u8, s, "XF86XK_FishingChart")) { return 0x10081281; }
    if (std.mem.eql(u8, s, "XF86XK_SingleRangeRadar")) { return 0x10081282; }
    if (std.mem.eql(u8, s, "XF86XK_DualRangeRadar")) { return 0x10081283; }
    if (std.mem.eql(u8, s, "XF86XK_RadarOverlay")) { return 0x10081284; }
    if (std.mem.eql(u8, s, "XF86XK_TraditionalSonar")) { return 0x10081285; }
    if (std.mem.eql(u8, s, "XF86XK_ClearvuSonar")) { return 0x10081286; }
    if (std.mem.eql(u8, s, "XF86XK_SidevuSonar")) { return 0x10081287; }
    if (std.mem.eql(u8, s, "XF86XK_NavInfo")) { return 0x10081288; }
    if (std.mem.eql(u8, s, "XF86XK_Macro1")) { return 0x10081290; }
    if (std.mem.eql(u8, s, "XF86XK_Macro2")) { return 0x10081291; }
    if (std.mem.eql(u8, s, "XF86XK_Macro3")) { return 0x10081292; }
    if (std.mem.eql(u8, s, "XF86XK_Macro4")) { return 0x10081293; }
    if (std.mem.eql(u8, s, "XF86XK_Macro5")) { return 0x10081294; }
    if (std.mem.eql(u8, s, "XF86XK_Macro6")) { return 0x10081295; }
    if (std.mem.eql(u8, s, "XF86XK_Macro7")) { return 0x10081296; }
    if (std.mem.eql(u8, s, "XF86XK_Macro8")) { return 0x10081297; }
    if (std.mem.eql(u8, s, "XF86XK_Macro9")) { return 0x10081298; }
    if (std.mem.eql(u8, s, "XF86XK_Macro10")) { return 0x10081299; }
    if (std.mem.eql(u8, s, "XF86XK_Macro11")) { return 0x1008129a; }
    if (std.mem.eql(u8, s, "XF86XK_Macro12")) { return 0x1008129b; }
    if (std.mem.eql(u8, s, "XF86XK_Macro13")) { return 0x1008129c; }
    if (std.mem.eql(u8, s, "XF86XK_Macro14")) { return 0x1008129d; }
    if (std.mem.eql(u8, s, "XF86XK_Macro15")) { return 0x1008129e; }
    if (std.mem.eql(u8, s, "XF86XK_Macro16")) { return 0x1008129f; }
    if (std.mem.eql(u8, s, "XF86XK_Macro17")) { return 0x100812a0; }
    if (std.mem.eql(u8, s, "XF86XK_Macro18")) { return 0x100812a1; }
    if (std.mem.eql(u8, s, "XF86XK_Macro19")) { return 0x100812a2; }
    if (std.mem.eql(u8, s, "XF86XK_Macro20")) { return 0x100812a3; }
    if (std.mem.eql(u8, s, "XF86XK_Macro21")) { return 0x100812a4; }
    if (std.mem.eql(u8, s, "XF86XK_Macro22")) { return 0x100812a5; }
    if (std.mem.eql(u8, s, "XF86XK_Macro23")) { return 0x100812a6; }
    if (std.mem.eql(u8, s, "XF86XK_Macro24")) { return 0x100812a7; }
    if (std.mem.eql(u8, s, "XF86XK_Macro25")) { return 0x100812a8; }
    if (std.mem.eql(u8, s, "XF86XK_Macro26")) { return 0x100812a9; }
    if (std.mem.eql(u8, s, "XF86XK_Macro27")) { return 0x100812aa; }
    if (std.mem.eql(u8, s, "XF86XK_Macro28")) { return 0x100812ab; }
    if (std.mem.eql(u8, s, "XF86XK_Macro29")) { return 0x100812ac; }
    if (std.mem.eql(u8, s, "XF86XK_Macro30")) { return 0x100812ad; }
    if (std.mem.eql(u8, s, "XF86XK_MacroRecordStart")) { return 0x100812b0; }
    if (std.mem.eql(u8, s, "XF86XK_MacroRecordStop")) { return 0x100812b1; }
    if (std.mem.eql(u8, s, "XF86XK_MacroPresetCycle")) { return 0x100812b2; }
    if (std.mem.eql(u8, s, "XF86XK_MacroPreset1")) { return 0x100812b3; }
    if (std.mem.eql(u8, s, "XF86XK_MacroPreset2")) { return 0x100812b4; }
    if (std.mem.eql(u8, s, "XF86XK_MacroPreset3")) { return 0x100812b5; }
    if (std.mem.eql(u8, s, "XF86XK_KbdLcdMenu1")) { return 0x100812b8; }
    if (std.mem.eql(u8, s, "XF86XK_KbdLcdMenu2")) { return 0x100812b9; }
    if (std.mem.eql(u8, s, "XF86XK_KbdLcdMenu3")) { return 0x100812ba; }
    if (std.mem.eql(u8, s, "XF86XK_KbdLcdMenu4")) { return 0x100812bb; }
    if (std.mem.eql(u8, s, "XF86XK_KbdLcdMenu5")) { return 0x100812bc; }
    if (std.mem.eql(u8, s, "SunXK_FA_Grave")) { return 0x1005ff00; }
    if (std.mem.eql(u8, s, "SunXK_FA_Circum")) { return 0x1005ff01; }
    if (std.mem.eql(u8, s, "SunXK_FA_Tilde")) { return 0x1005ff02; }
    if (std.mem.eql(u8, s, "SunXK_FA_Acute")) { return 0x1005ff03; }
    if (std.mem.eql(u8, s, "SunXK_FA_Diaeresis")) { return 0x1005ff04; }
    if (std.mem.eql(u8, s, "SunXK_FA_Cedilla")) { return 0x1005ff05; }
    if (std.mem.eql(u8, s, "SunXK_F36")) { return 0x1005ff10; }
    if (std.mem.eql(u8, s, "SunXK_F37")) { return 0x1005ff11; }
    if (std.mem.eql(u8, s, "SunXK_Sys_Req")) { return 0x1005ff60; }
    if (std.mem.eql(u8, s, "SunXK_Props")) { return 0x1005ff70; }
    if (std.mem.eql(u8, s, "SunXK_Front")) { return 0x1005ff71; }
    if (std.mem.eql(u8, s, "SunXK_Copy")) { return 0x1005ff72; }
    if (std.mem.eql(u8, s, "SunXK_Open")) { return 0x1005ff73; }
    if (std.mem.eql(u8, s, "SunXK_Paste")) { return 0x1005ff74; }
    if (std.mem.eql(u8, s, "SunXK_Cut")) { return 0x1005ff75; }
    if (std.mem.eql(u8, s, "SunXK_PowerSwitch")) { return 0x1005ff76; }
    if (std.mem.eql(u8, s, "SunXK_AudioLowerVolume")) { return 0x1005ff77; }
    if (std.mem.eql(u8, s, "SunXK_AudioMute")) { return 0x1005ff78; }
    if (std.mem.eql(u8, s, "SunXK_AudioRaiseVolume")) { return 0x1005ff79; }
    if (std.mem.eql(u8, s, "SunXK_VideoDegauss")) { return 0x1005ff7a; }
    if (std.mem.eql(u8, s, "SunXK_VideoLowerBrightness")) { return 0x1005ff7b; }
    if (std.mem.eql(u8, s, "SunXK_VideoRaiseBrightness")) { return 0x1005ff7c; }
    if (std.mem.eql(u8, s, "SunXK_PowerSwitchShift")) { return 0x1005ff7d; }
    if (std.mem.eql(u8, s, "DXK_ring_accent")) { return 0x1000feb0; }
    if (std.mem.eql(u8, s, "DXK_circumflex_accent")) { return 0x1000fe5e; }
    if (std.mem.eql(u8, s, "DXK_cedilla_accent")) { return 0x1000fe2c; }
    if (std.mem.eql(u8, s, "DXK_acute_accent")) { return 0x1000fe27; }
    if (std.mem.eql(u8, s, "DXK_grave_accent")) { return 0x1000fe60; }
    if (std.mem.eql(u8, s, "DXK_tilde")) { return 0x1000fe7e; }
    if (std.mem.eql(u8, s, "DXK_diaeresis")) { return 0x1000fe22; }
    if (std.mem.eql(u8, s, "DXK_Remove")) { return 0x1000ff00; }
    if (std.mem.eql(u8, s, "hpXK_ClearLine")) { return 0x1000ff6f; }
    if (std.mem.eql(u8, s, "hpXK_InsertLine")) { return 0x1000ff70; }
    if (std.mem.eql(u8, s, "hpXK_DeleteLine")) { return 0x1000ff71; }
    if (std.mem.eql(u8, s, "hpXK_InsertChar")) { return 0x1000ff72; }
    if (std.mem.eql(u8, s, "hpXK_DeleteChar")) { return 0x1000ff73; }
    if (std.mem.eql(u8, s, "hpXK_BackTab")) { return 0x1000ff74; }
    if (std.mem.eql(u8, s, "hpXK_KP_BackTab")) { return 0x1000ff75; }
    if (std.mem.eql(u8, s, "hpXK_Modelock1")) { return 0x1000ff48; }
    if (std.mem.eql(u8, s, "hpXK_Modelock2")) { return 0x1000ff49; }
    if (std.mem.eql(u8, s, "hpXK_Reset")) { return 0x1000ff6c; }
    if (std.mem.eql(u8, s, "hpXK_System")) { return 0x1000ff6d; }
    if (std.mem.eql(u8, s, "hpXK_User")) { return 0x1000ff6e; }
    if (std.mem.eql(u8, s, "hpXK_mute_acute")) { return 0x100000a8; }
    if (std.mem.eql(u8, s, "hpXK_mute_grave")) { return 0x100000a9; }
    if (std.mem.eql(u8, s, "hpXK_mute_asciicircum")) { return 0x100000aa; }
    if (std.mem.eql(u8, s, "hpXK_mute_diaeresis")) { return 0x100000ab; }
    if (std.mem.eql(u8, s, "hpXK_mute_asciitilde")) { return 0x100000ac; }
    if (std.mem.eql(u8, s, "hpXK_lira")) { return 0x100000af; }
    if (std.mem.eql(u8, s, "hpXK_guilder")) { return 0x100000be; }
    if (std.mem.eql(u8, s, "hpXK_IO")) { return 0x100000ee; }
    if (std.mem.eql(u8, s, "hpXK_longminus")) { return 0x100000f6; }
    if (std.mem.eql(u8, s, "hpXK_block")) { return 0x100000fc; }
    if (std.mem.eql(u8, s, "osfXK_Copy")) { return 0x1004ff02; }
    if (std.mem.eql(u8, s, "osfXK_Cut")) { return 0x1004ff03; }
    if (std.mem.eql(u8, s, "osfXK_Paste")) { return 0x1004ff04; }
    if (std.mem.eql(u8, s, "osfXK_BackTab")) { return 0x1004ff07; }
    if (std.mem.eql(u8, s, "osfXK_BackSpace")) { return 0x1004ff08; }
    if (std.mem.eql(u8, s, "osfXK_Clear")) { return 0x1004ff0b; }
    if (std.mem.eql(u8, s, "osfXK_Escape")) { return 0x1004ff1b; }
    if (std.mem.eql(u8, s, "osfXK_AddMode")) { return 0x1004ff31; }
    if (std.mem.eql(u8, s, "osfXK_PrimaryPaste")) { return 0x1004ff32; }
    if (std.mem.eql(u8, s, "osfXK_QuickPaste")) { return 0x1004ff33; }
    if (std.mem.eql(u8, s, "osfXK_PageLeft")) { return 0x1004ff40; }
    if (std.mem.eql(u8, s, "osfXK_PageUp")) { return 0x1004ff41; }
    if (std.mem.eql(u8, s, "osfXK_PageDown")) { return 0x1004ff42; }
    if (std.mem.eql(u8, s, "osfXK_PageRight")) { return 0x1004ff43; }
    if (std.mem.eql(u8, s, "osfXK_Activate")) { return 0x1004ff44; }
    if (std.mem.eql(u8, s, "osfXK_MenuBar")) { return 0x1004ff45; }
    if (std.mem.eql(u8, s, "osfXK_Left")) { return 0x1004ff51; }
    if (std.mem.eql(u8, s, "osfXK_Up")) { return 0x1004ff52; }
    if (std.mem.eql(u8, s, "osfXK_Right")) { return 0x1004ff53; }
    if (std.mem.eql(u8, s, "osfXK_Down")) { return 0x1004ff54; }
    if (std.mem.eql(u8, s, "osfXK_EndLine")) { return 0x1004ff57; }
    if (std.mem.eql(u8, s, "osfXK_BeginLine")) { return 0x1004ff58; }
    if (std.mem.eql(u8, s, "osfXK_EndData")) { return 0x1004ff59; }
    if (std.mem.eql(u8, s, "osfXK_BeginData")) { return 0x1004ff5a; }
    if (std.mem.eql(u8, s, "osfXK_PrevMenu")) { return 0x1004ff5b; }
    if (std.mem.eql(u8, s, "osfXK_NextMenu")) { return 0x1004ff5c; }
    if (std.mem.eql(u8, s, "osfXK_PrevField")) { return 0x1004ff5d; }
    if (std.mem.eql(u8, s, "osfXK_NextField")) { return 0x1004ff5e; }
    if (std.mem.eql(u8, s, "osfXK_Select")) { return 0x1004ff60; }
    if (std.mem.eql(u8, s, "osfXK_Insert")) { return 0x1004ff63; }
    if (std.mem.eql(u8, s, "osfXK_Undo")) { return 0x1004ff65; }
    if (std.mem.eql(u8, s, "osfXK_Menu")) { return 0x1004ff67; }
    if (std.mem.eql(u8, s, "osfXK_Cancel")) { return 0x1004ff69; }
    if (std.mem.eql(u8, s, "osfXK_Help")) { return 0x1004ff6a; }
    if (std.mem.eql(u8, s, "osfXK_SelectAll")) { return 0x1004ff71; }
    if (std.mem.eql(u8, s, "osfXK_DeselectAll")) { return 0x1004ff72; }
    if (std.mem.eql(u8, s, "osfXK_Reselect")) { return 0x1004ff73; }
    if (std.mem.eql(u8, s, "osfXK_Extend")) { return 0x1004ff74; }
    if (std.mem.eql(u8, s, "osfXK_Restore")) { return 0x1004ff78; }
    if (std.mem.eql(u8, s, "osfXK_Delete")) { return 0x1004ffff; }
    if (std.mem.eql(u8, s, "XK_Ext16bit_L")) { return 0x1000ff76; }
    if (std.mem.eql(u8, s, "XK_Ext16bit_R")) { return 0x1000ff77; }
    return null;
}
