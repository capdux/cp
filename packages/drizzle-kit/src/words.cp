// Migration tag word generator & prefix formatter.
// 1:1 port of drizzle-kit@0.31.11 src/utils/words.ts (383 adjectives x 920 heroes).
const std = @import("std");
import { Prefix, SqlBuilder, formatUtcTimestamp14, isAsciiDigit, isAsciiAlpha, isAsciiAlnum } from "./types.cp";

pub const ADJECTIVES: []const []const u8 = &.{
    "abandoned", "aberrant", "abnormal", "absent",
    "absurd", "acoustic", "adorable", "amazing",
    "ambiguous", "ambitious", "amused", "amusing",
    "ancient", "aromatic", "aspiring", "awesome",
    "bent", "big", "bitter", "bizarre",
    "black", "blue", "blushing", "bored",
    "boring", "bouncy", "brainy", "brave",
    "breezy", "brief", "bright", "broad",
    "broken", "brown", "bumpy", "burly",
    "busy", "calm", "careful", "careless",
    "certain", "charming", "cheerful", "chemical",
    "chief", "chilly", "chubby", "chunky",
    "clammy", "classy", "clean", "clear",
    "clever", "cloudy", "closed", "clumsy",
    "cold", "colorful", "colossal", "common",
    "complete", "complex", "concerned", "condemned",
    "confused", "conscious", "cooing", "cool",
    "crazy", "cuddly", "cultured", "curious",
    "curly", "curved", "curvy", "cute",
    "cynical", "daffy", "daily", "damp",
    "dapper", "dark", "dashing", "dazzling",
    "dear", "deep", "demonic", "dizzy",
    "dry", "dusty", "eager", "early",
    "easy", "elite", "eminent", "empty",
    "equal", "even", "exotic", "fair",
    "faithful", "familiar", "famous", "fancy",
    "fantastic", "far", "fast", "fat",
    "faulty", "fearless", "fine", "first",
    "fixed", "flaky", "flashy", "flat",
    "flawless", "flimsy", "flippant", "flowery",
    "fluffy", "foamy", "free", "freezing",
    "fresh", "friendly", "funny", "furry",
    "futuristic", "fuzzy", "giant", "gifted",
    "gigantic", "glamorous", "glorious", "glossy",
    "good", "goofy", "gorgeous", "graceful",
    "gray", "great", "greedy", "green",
    "grey", "groovy", "handy", "happy",
    "hard", "harsh", "heavy", "hesitant",
    "high", "hot", "huge", "icy",
    "illegal", "jazzy", "jittery", "keen",
    "kind", "known", "lame", "large",
    "last", "late", "lazy", "lean",
    "left", "legal", "lethal", "light",
    "little", "lively", "living", "lonely",
    "long", "loose", "loud", "lovely",
    "loving", "low", "lowly", "lucky",
    "lumpy", "lush", "luxuriant", "lying",
    "lyrical", "magenta", "magical", "majestic",
    "many", "massive", "married", "marvelous",
    "material", "mature", "mean", "medical",
    "melodic", "melted", "messy", "mighty",
    "military", "milky", "minor", "misty",
    "mixed", "moaning", "modern", "motionless",
    "mushy", "mute", "mysterious", "naive",
    "nappy", "narrow", "nasty", "natural",
    "neat", "nebulous", "needy", "nervous",
    "new", "next", "nice", "nifty",
    "noisy", "normal", "nostalgic", "nosy",
    "numerous", "odd", "old", "omniscient",
    "open", "opposite", "optimal", "orange",
    "ordinary", "organic", "outgoing", "outstanding",
    "oval", "overconfident", "overjoyed", "overrated",
    "pale", "panoramic", "parallel", "parched",
    "past", "peaceful", "perfect", "perpetual",
    "petite", "pink", "plain", "polite",
    "powerful", "premium", "pretty", "previous",
    "productive", "public", "purple", "puzzling",
    "quick", "quiet", "rainy", "rapid",
    "rare", "real", "red", "redundant",
    "reflective", "regular", "remarkable", "rich",
    "right", "robust", "romantic", "round",
    "sad", "safe", "salty", "same",
    "secret", "serious", "shallow", "sharp",
    "shiny", "shocking", "short", "silent",
    "silky", "silly", "simple", "skinny",
    "sleepy", "slim", "slimy", "slippery",
    "sloppy", "slow", "small", "smart",
    "smiling", "smooth", "soft", "solid",
    "sour", "sparkling", "special", "spicy",
    "spooky", "spotty", "square", "stale",
    "steady", "steep", "sticky", "stiff",
    "stormy", "strange", "striped", "strong",
    "sturdy", "sudden", "superb", "supreme",
    "sweet", "swift", "talented", "tan",
    "tearful", "tense", "thankful", "thick",
    "thin", "third", "tidy", "tiny",
    "tired", "tiresome", "tough", "tranquil",
    "tricky", "true", "typical", "uneven",
    "unique", "unknown", "unusual", "useful",
    "vengeful", "violet", "volatile", "wakeful",
    "wandering", "warm", "watery", "wealthy",
    "wet", "white", "whole", "wide",
    "wild", "windy", "wise", "wonderful",
    "wooden", "woozy", "workable", "worried",
    "worthless", "yellow", "yielding", "young",
    "youthful", "yummy", "zippy",
};

pub const HEROES: []const []const u8 = &.{
    "aaron_stack", "abomination", "absorbing_man", "adam_destine",
    "adam_warlock", "agent_brand", "agent_zero", "albert_cleary",
    "alex_power", "alex_wilder", "alice", "amazoness",
    "amphibian", "angel", "anita_blake", "annihilus",
    "anthem", "apocalypse", "aqueduct", "arachne",
    "archangel", "arclight", "ares", "argent",
    "avengers", "azazel", "banshee", "baron_strucker",
    "baron_zemo", "barracuda", "bastion", "beast",
    "bedlam", "ben_grimm", "ben_parker", "ben_urich",
    "betty_brant", "betty_ross", "beyonder", "big_bertha",
    "bill_hollister", "bishop", "black_bird", "black_bolt",
    "black_cat", "black_crow", "black_knight", "black_panther",
    "black_queen", "black_tarantula", "black_tom", "black_widow",
    "blackheart", "blacklash", "blade", "blazing_skull",
    "blindfold", "blink", "blizzard", "blob",
    "blockbuster", "blonde_phantom", "bloodaxe", "bloodscream",
    "bloodstorm", "bloodstrike", "blue_blade", "blue_marvel",
    "blue_shield", "blur", "boom_boom", "boomer",
    "boomerang", "bromley", "brood", "brother_voodoo",
    "bruce_banner", "bucky", "bug", "bulldozer",
    "bullseye", "bushwacker", "butterfly", "cable",
    "callisto", "calypso", "cammi", "cannonball",
    "captain_america", "captain_britain", "captain_cross", "captain_flint",
    "captain_marvel", "captain_midlands", "captain_stacy", "captain_universe",
    "cardiac", "caretaker", "cargill", "carlie_cooper",
    "carmella_unuscione", "carnage", "cassandra_nova", "catseye",
    "celestials", "centennial", "cerebro", "cerise",
    "chamber", "chameleon", "champions", "changeling",
    "charles_xavier", "chat", "chimera", "christian_walker",
    "chronomancer", "clea", "clint_barton", "cloak",
    "cobalt_man", "colleen_wing", "colonel_america", "colossus",
    "corsair", "crusher_hogan", "crystal", "cyclops",
    "dagger", "daimon_hellstrom", "dakota_north", "daredevil",
    "dark_beast", "dark_phoenix", "darkhawk", "darkstar",
    "darwin", "dazzler", "deadpool", "deathbird",
    "deathstrike", "demogoblin", "devos", "dexter_bennett",
    "diamondback", "doctor_doom", "doctor_faustus", "doctor_octopus",
    "doctor_spectrum", "doctor_strange", "domino", "donald_blake",
    "doomsday", "doorman", "dorian_gray", "dormammu",
    "dracula", "dragon_lord", "dragon_man", "drax",
    "dreadnoughts", "dreaming_celestial", "dust", "earthquake",
    "echo", "eddie_brock", "edwin_jarvis", "ego",
    "electro", "elektra", "emma_frost", "enchantress",
    "ender_wiggin", "energizer", "epoch", "eternals",
    "eternity", "excalibur", "exiles", "exodus",
    "expediter", "ezekiel", "ezekiel_stane", "fabian_cortez",
    "falcon", "fallen_one", "famine", "fantastic_four",
    "fat_cobra", "felicia_hardy", "fenris", "firebird",
    "firebrand", "firedrake", "firelord", "firestar",
    "fixer", "flatman", "forge", "forgotten_one",
    "frank_castle", "franklin_richards", "franklin_storm", "freak",
    "frightful_four", "frog_thor", "gabe_jones", "galactus",
    "gambit", "gamma_corps", "gamora", "gargoyle",
    "garia", "gateway", "gauntlet", "genesis",
    "george_stacy", "gertrude_yorkes", "ghost_rider", "giant_girl",
    "giant_man", "gideon", "gladiator", "glorian",
    "goblin_queen", "golden_guardian", "goliath", "gorgon",
    "gorilla_man", "grandmaster", "gravity", "green_goblin",
    "gressill", "grey_gargoyle", "greymalkin", "grim_reaper",
    "groot", "guardian", "guardsmen", "gunslinger",
    "gwen_stacy", "hairball", "hammerhead", "hannibal_king",
    "hardball", "harpoon", "harrier", "harry_osborn",
    "havok", "hawkeye", "hedge_knight", "hellcat",
    "hellfire_club", "hellion", "hemingway", "hercules",
    "hex", "hiroim", "hitman", "hobgoblin",
    "hulk", "human_cannonball", "human_fly", "human_robot",
    "human_torch", "husk", "hydra", "iceman",
    "ikaris", "imperial_guard", "impossible_man", "inertia",
    "infant_terrible", "inhumans", "ink", "invaders",
    "invisible_woman", "iron_fist", "iron_lad", "iron_man",
    "iron_monger", "iron_patriot", "ironclad", "jack_flag",
    "jack_murdock", "jack_power", "jackal", "jackpot",
    "james_howlett", "jamie_braddock", "jane_foster", "jasper_sitwell",
    "jazinda", "jean_grey", "jetstream", "jigsaw",
    "jimmy_woo", "jocasta", "johnny_blaze", "johnny_storm",
    "joseph", "joshua_kane", "joystick", "jubilee",
    "juggernaut", "junta", "justice", "justin_hammer",
    "kabuki", "kang", "karen_page", "karma",
    "karnak", "kat_farrell", "kate_bishop", "katie_power",
    "ken_ellis", "khan", "kid_colt", "killer_shrike",
    "killmonger", "killraven", "king_bedlam", "king_cobra",
    "kingpin", "kinsey_walden", "kitty_pryde", "klaw",
    "komodo", "korath", "korg", "korvac",
    "kree", "krista_starr", "kronos", "kulan_gath",
    "kylun", "la_nuit", "lady_bullseye", "lady_deathstrike",
    "lady_mastermind", "lady_ursula", "lady_vermin", "lake",
    "landau", "layla_miller", "leader", "leech",
    "legion", "lenny_balinger", "leo", "leopardon",
    "leper_queen", "lester", "lethal_legion", "lifeguard",
    "lightspeed", "lila_cheney", "lilandra", "lilith",
    "lily_hollister", "lionheart", "living_lightning", "living_mummy",
    "living_tribunal", "liz_osborn", "lizard", "loa",
    "lockheed", "lockjaw", "logan", "loki",
    "loners", "longshot", "lord_hawal", "lord_tyger",
    "lorna_dane", "luckman", "lucky_pierre", "luke_cage",
    "luminals", "lyja", "ma_gnuci", "mac_gargan",
    "mach_iv", "machine_man", "mad_thinker", "madame_hydra",
    "madame_masque", "madame_web", "maddog", "madelyne_pryor",
    "madripoor", "madrox", "maelstrom", "maestro",
    "magdalene", "maggott", "magik", "maginty",
    "magma", "magneto", "magus", "major_mapleleaf",
    "makkari", "malcolm_colcord", "malice", "mandarin",
    "mandrill", "mandroid", "manta", "mantis",
    "marauders", "maria_hill", "mariko_yashida", "marrow",
    "marten_broadcloak", "martin_li", "marvel_apes", "marvel_boy",
    "marvel_zombies", "marvex", "masked_marvel", "masque",
    "master_chief", "master_mold", "mastermind", "mathemanic",
    "matthew_murdock", "mattie_franklin", "mauler", "maverick",
    "maximus", "may_parker", "medusa", "meggan",
    "meltdown", "menace", "mentallo", "mentor",
    "mephisto", "mephistopheles", "mercury", "mesmero",
    "metal_master", "meteorite", "micromacro", "microbe",
    "microchip", "micromax", "midnight", "miek",
    "mikhail_rasputin", "millenium_guard", "mimic", "mindworm",
    "miracleman", "miss_america", "mister_fear", "mister_sinister",
    "misty_knight", "mockingbird", "moira_mactaggert", "mojo",
    "mole_man", "molecule_man", "molly_hayes", "molten_man",
    "mongoose", "mongu", "monster_badoon", "moon_knight",
    "moondragon", "moonstone", "morbius", "mordo",
    "morg", "morgan_stark", "morlocks", "morlun",
    "morph", "mother_askani", "mulholland_black", "multiple_man",
    "mysterio", "mystique", "namor", "namora",
    "namorita", "naoko", "natasha_romanoff", "nebula",
    "nehzno", "nekra", "nemesis", "network",
    "newton_destine", "next_avengers", "nextwave", "nick_fury",
    "nico_minoru", "nicolaos", "night_nurse", "night_thrasher",
    "nightcrawler", "nighthawk", "nightmare", "nightshade",
    "nitro", "nocturne", "nomad", "norman_osborn",
    "norrin_radd", "northstar", "nova", "nuke",
    "obadiah_stane", "odin", "ogun", "old_lace",
    "omega_flight", "omega_red", "omega_sentinel", "onslaught",
    "oracle", "orphan", "otto_octavius", "outlaw_kid",
    "overlord", "owl", "ozymandias", "paibok",
    "paladin", "pandemic", "paper_doll", "patch",
    "patriot", "payback", "penance", "pepper_potts",
    "pestilence", "pet_avengers", "pete_wisdom", "peter_parker",
    "peter_quill", "phalanx", "phantom_reporter", "phil_sheldon",
    "photon", "piledriver", "pixie", "plazm",
    "polaris", "post", "power_man", "power_pack",
    "praxagora", "preak", "pretty_boy", "pride",
    "prima", "princess_powerful", "prism", "prodigy",
    "proemial_gods", "professor_monster", "proteus", "proudstar",
    "prowler", "psylocke", "psynapse", "puck",
    "puff_adder", "puma", "punisher", "puppet_master",
    "purifiers", "purple_man", "pyro", "quasar",
    "quasimodo", "queen_noir", "quentin_quire", "quicksilver",
    "rachel_grey", "radioactive_man", "rafael_vega", "rage",
    "raider", "randall", "randall_flagg", "random",
    "rattler", "ravenous", "rawhide_kid", "raza",
    "reaper", "reavers", "red_ghost", "red_hulk",
    "red_shift", "red_skull", "red_wolf", "redwing",
    "reptil", "retro_girl", "revanche", "rhino",
    "rhodey", "richard_fisk", "rick_jones", "ricochet",
    "rictor", "riptide", "risque", "robbie_robertson",
    "robin_chapel", "rocket_raccoon", "rocket_racer", "rockslide",
    "rogue", "roland_deschain", "romulus", "ronan",
    "roughhouse", "roulette", "roxanne_simpson", "rumiko_fujikawa",
    "runaways", "sabra", "sabretooth", "sage",
    "sally_floyd", "salo", "sandman", "santa_claus",
    "saracen", "sasquatch", "satana", "sauron",
    "scalphunter", "scarecrow", "scarlet_spider", "scarlet_witch",
    "scorpion", "scourge", "scrambler", "scream",
    "screwball", "sebastian_shaw", "secret_warriors", "selene",
    "senator_kelly", "sentinel", "sentinels", "sentry",
    "ser_duncan", "serpent_society", "sersi", "shadow_king",
    "shadowcat", "shaman", "shape", "shard",
    "sharon_carter", "sharon_ventura", "shatterstar", "shen",
    "sheva_callister", "shinko_yamashiro", "shinobi_shaw", "shiva",
    "shiver_man", "shocker", "shockwave", "shooting_star",
    "shotgun", "shriek", "silhouette", "silk_fever",
    "silver_centurion", "silver_fox", "silver_sable", "silver_samurai",
    "silver_surfer", "silverclaw", "silvermane", "sinister_six",
    "sir_ram", "siren", "sister_grimm", "skaar",
    "skin", "skreet", "skrulls", "skullbuster",
    "slapstick", "slayback", "sleeper", "sleepwalker",
    "slipstream", "slyde", "smasher", "smiling_tiger",
    "snowbird", "solo", "songbird", "spacker_dave",
    "spectrum", "speed", "speed_demon", "speedball",
    "spencer_smythe", "sphinx", "spiral", "spirit",
    "spitfire", "spot", "sprite", "spyke",
    "squadron_sinister", "squadron_supreme", "squirrel_girl", "star_brand",
    "starbolt", "stardust", "starfox", "starhawk",
    "starjammers", "stark_industries", "stature", "steel_serpent",
    "stellaris", "stepford_cuckoos", "stephen_strange", "steve_rogers",
    "stick", "stingray", "stone_men", "storm",
    "stranger", "strong_guy", "stryfe", "sue_storm",
    "sugar_man", "sumo", "sunfire", "sunset_bain",
    "sunspot", "supernaut", "supreme_intelligence", "surge",
    "susan_delgado", "swarm", "sway", "switch",
    "swordsman", "synch", "tag", "talisman",
    "talkback", "talon", "talos", "tana_nile",
    "tarantula", "tarot", "taskmaster", "tattoo",
    "ted_forrester", "tempest", "tenebrous", "terrax",
    "terror", "texas_twister", "thaddeus_ross", "thanos",
    "the_anarchist", "the_call", "the_captain", "the_enforcers",
    "the_executioner", "the_fallen", "the_fury", "the_hand",
    "the_hood", "the_hunter", "the_initiative", "the_leader",
    "the_liberteens", "the_order", "the_phantom", "the_professor",
    "the_renegades", "the_santerians", "the_spike", "the_stranger",
    "the_twelve", "the_watchers", "thena", "thing",
    "thor", "thor_girl", "thunderball", "thunderbird",
    "thunderbolt", "thunderbolt_ross", "thunderbolts", "thundra",
    "tiger_shark", "tigra", "timeslip", "tinkerer",
    "titania", "titanium_man", "toad", "toad_men",
    "tomas", "tombstone", "tomorrow_man", "tony_stark",
    "toro", "toxin", "trauma", "triathlon",
    "trish_tilby", "triton", "true_believers", "turbo",
    "tusk", "tyger_tiger", "typhoid_mary", "tyrannus",
    "ulik", "ultimates", "ultimatum", "ultimo",
    "ultragirl", "ultron", "umar", "unicorn",
    "union_jack", "unus", "valeria_richards", "valkyrie",
    "vampiro", "vance_astro", "vanisher", "vapor",
    "vargas", "vector", "veda", "vengeance",
    "venom", "venus", "vermin", "vertigo",
    "victor_mancha", "vin_gonzales", "vindicator", "violations",
    "viper", "virginia_dare", "vision", "vivisector",
    "vulcan", "vulture", "wallflower", "wallop",
    "wallow", "war_machine", "warbird", "warbound",
    "warhawk", "warlock", "warpath", "warstar",
    "wasp", "weapon_omega", "wendell_rand", "wendell_vaughn",
    "wendigo", "whiplash", "whirlwind", "whistler",
    "white_queen", "white_tiger", "whizzer", "wiccan",
    "wild_child", "wild_pack", "wildside", "william_stryker",
    "wilson_fisk", "wind_dancer", "winter_soldier", "wither",
    "wolf_cub", "wolfpack", "wolfsbane", "wolverine",
    "wonder_man", "wong", "wraith", "wrecker",
    "wrecking_crew", "xavin", "xorn", "yellow_claw",
    "yellowjacket", "young_avengers", "zaladane", "zaran",
    "zarda", "zarek", "zeigeist", "zemo",
    "zodiak", "zombie", "zuras", "zzzax",
};

/// Deterministic xorshift64* PRNG for reproducible migration tag generation.
pub struct WordRng {
    pub state: u64 = 0x9e3779b97f4a7c15,

    pub static fn init(seed: u64): WordRng {
        const s = if (seed == 0) 0x9e3779b97f4a7c15 else seed;
        return WordRng{ .state = s };
    }

    pub fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        _.state = x;
        return x *% 2685821657736338717;
    }

    pub fn nextIndex(*_, bound: usize): usize {
        if (bound == 0) return 0;
        return @intCast(_.nextU64() % @as(u64, @intCast(bound)));
    }

    pub fn randomAdjective(*_): []const u8 {
        return ADJECTIVES[_.nextIndex(ADJECTIVES.len)];
    }

    pub fn randomHero(*_): []const u8 {
        return HEROES[_.nextIndex(HEROES.len)];
    }
}

pub struct PreparedMigrationTag {
    pub prefix: []u8,
    pub suffix: []u8,
    pub tag: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.prefix); }
        unsafe { allocator.free(_.suffix); }
        unsafe { allocator.free(_.tag); }
    }
}

pub struct ParsedMigrationTag {
    pub prefix: []const u8 = "",
    pub suffix: []const u8 = "",
    pub index: usize? = null,
    pub valid: bool = false,
}

/// Returns total number of unique adjective_hero combinations.
pub fn totalTagCombinations(): usize {
    return ADJECTIVES.len * HEROES.len;
}

/// Picks a deterministic adjective by index (modulo ADJECTIVES.len).
pub fn adjectiveAt(index: usize): []const u8 {
    return ADJECTIVES[index % ADJECTIVES.len];
}

/// Picks a deterministic hero noun by index (modulo HEROES.len).
pub fn heroAt(index: usize): []const u8 {
    return HEROES[index % HEROES.len];
}

/// Generates a deterministic `adjective_hero` tag from a 64-bit seed.
pub fn generateWordTag(allocator: std.mem.Allocator, seed: u64): ![]u8 {
    let rng = WordRng.init(seed);
    const adj = rng.randomAdjective();
    const hero = rng.randomHero();
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, adj);
    try sb.appendByte(allocator, '_');
    try sb.append(allocator, hero);
    return try sb.toOwnedSlice(allocator);
}

/// Generates a `adjective_hero` tag using a mutable `WordRng`.
pub fn generateRandomTag(allocator: std.mem.Allocator, rng: *WordRng): ![]u8 {
    const adj = rng.randomAdjective();
    const hero = rng.randomHero();
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    try sb.append(allocator, adj);
    try sb.appendByte(allocator, '_');
    try sb.append(allocator, hero);
    return try sb.toOwnedSlice(allocator);
}

/// Formats a 4-digit zero-padded migration index prefix (e.g. `0000`, `0042`, `10000`).
pub fn formatIndexPrefix(allocator: std.mem.Allocator, idx: usize): ![]u8 {
    return try std.fmt.allocPrint(allocator, "{d:0>4}", .{idx});
}

/// Formats a migration prefix according to `Prefix` mode and UTC epoch seconds.
pub fn formatMigrationPrefix(
    allocator: std.mem.Allocator,
    idx: usize,
    prefix_mode: Prefix,
    epoch_secs: i64,
): ![]u8 {
    return switch (prefix_mode) {
        .index => try formatIndexPrefix(allocator, idx),
        .timestamp, .supabase => blk: {
            const ts = formatUtcTimestamp14(epoch_secs);
            break :blk try unsafe { allocator.dupe(u8, &ts) };
        },
        .unix => blk: {
            const s_val: i64 = if (epoch_secs < 0) 0 else epoch_secs;
            break :blk try std.fmt.allocPrint(allocator, "{d}", .{s_val});
        },
        .none => try unsafe { allocator.dupe(u8, "") },
    };
}

/// Sanitizes a custom migration name into safe filename characters (`[a-z0-9_]`).
pub fn sanitizeMigrationName(allocator: std.mem.Allocator, name: []const u8): ![]u8 {
    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    for (c of name) {
        if (isAsciiAlnum(c) or c == '_' or c == '-') {
            try sb.appendByte(allocator, c);
        } else if (c == ' ' or c == '/' or c == '.') {
            if (sb.len() > 0 and sb.items()[sb.len() - 1] != '_') {
                try sb.appendByte(allocator, '_');
            }
        }
    }
    return try sb.toOwnedSlice(allocator);
}

/// Prepares migration metadata `{ prefix, suffix, tag }` mirroring `src/utils/words.ts`.
pub fn prepareMigrationMetadata(
    allocator: std.mem.Allocator,
    idx: usize,
    prefix_mode: Prefix,
    custom_name: ([]const u8)?,
    epoch_secs: i64,
    seed: u64,
): !PreparedMigrationTag {
    const prefix = try formatMigrationPrefix(allocator, idx, prefix_mode, epoch_secs);
    errdefer { unsafe { allocator.free(prefix); } }

    const suffix = if (cn := custom_name)
        (if (cn.len > 0) try sanitizeMigrationName(allocator, cn) else try generateWordTag(allocator, seed))
    else
        try generateWordTag(allocator, seed);
    errdefer { unsafe { allocator.free(suffix); } }

    let sb = SqlBuilder.init();
    errdefer sb.deinit(allocator);
    if (prefix.len > 0) {
        try sb.append(allocator, prefix);
        try sb.appendByte(allocator, '_');
    }
    try sb.append(allocator, suffix);
    const tag = try sb.toOwnedSlice(allocator);

    return PreparedMigrationTag{
        .prefix = prefix,
        .suffix = suffix,
        .tag = tag,
    };
}

/// Parses a migration tag like `0001_abandoned_deadpool` into prefix, suffix, and numeric index.
pub fn parseMigrationTag(tag: []const u8): ParsedMigrationTag {
    if (tag.len == 0) return ParsedMigrationTag{};
    if (sep := std.mem.indexOfScalar(u8, tag, '_')) {
        const pfx = tag[0..sep];
        const sfx = tag[sep + 1 ..];
        if (sfx.len == 0) return ParsedMigrationTag{};
        let all_digits = pfx.len > 0;
        for (c of pfx) {
            if (!isAsciiDigit(c)) {
                all_digits = false;
                break;
            }
        }
        const parsed_idx: usize? = if (all_digits)
            (std.fmt.parseInt(usize, pfx, 10) catch null)
        else
            null;
        return ParsedMigrationTag{
            .prefix = pfx,
            .suffix = sfx,
            .index = parsed_idx,
            .valid = true,
        };
    }
    return ParsedMigrationTag{
        .prefix = "",
        .suffix = tag,
        .index = null,
        .valid = validateMigrationTag(tag),
    };
}

/// Validates that a migration tag contains only safe characters and is non-empty.
pub fn validateMigrationTag(tag: []const u8): bool {
    if (tag.len == 0 or tag.len > 200) return false;
    for (c of tag) {
        if (!(isAsciiAlnum(c) or c == '_' or c == '-')) {
            return false;
        }
    }
    return true;
}

/// Checks whether a word exists in the upstream `ADJECTIVES` dictionary.
pub fn isKnownAdjective(word: []const u8): bool {
    for (a of ADJECTIVES) {
        if (std.mem.eql(u8, a, word)) return true;
    }
    return false;
}

/// Checks whether a word exists in the upstream `HEROES` dictionary.
pub fn isKnownHero(word: []const u8): bool {
    for (h of HEROES) {
        if (std.mem.eql(u8, h, word)) return true;
    }
    return false;
}

