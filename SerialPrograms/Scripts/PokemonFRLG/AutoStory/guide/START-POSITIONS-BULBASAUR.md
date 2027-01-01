# Start positions (Bulbasaur)

The step numbers are those of a game that began with Bulbasaur. Another starter: [Charmander](START-POSITIONS.md) or [Squirtle](START-POSITIONS-SQUIRTLE.md).

Where the player must stand (and face) for every **Start at segment** and **Start at step** the program can begin from: the start of each segment and every step it can go on from after a save (the log says it: `Saved. To go on from this save later: start at segment X, step N.`).

- Save the game **standing on the red tile, facing the way the player faces in the picture**, then set *Start at segment* and *Start at step* to the values in the table and press Start. When the program then says that it last saved somewhere else, set both again and press Start once more.
- The coordinates are the map's tile coordinates of the game data (x to the right, y down, from the top left corner of the map); the picture is the easier way to find the tile.
- Steps after healing are only save points with **Save after healing** on (the default).
- Segment starts marked *No save here* are not places the program stops at: the game cannot always be saved there by hand (a scene goes on), so start from the last save before it instead.
- The pictures are a plan of the map, drawn from the game data (not the game's own graphics): light = floor, gray = blocked, green = grass or cave floor with wild Pokémon, blue = water, brown bar = ledge, orange = door or stairs, dark = outside the map. Blue dots are the people that are always there (people that come and go with the story are not drawn); the red arrow is the player and the way it faces.

## Segments

- [C0_01_BEDROOM_TO_LAB](#c0_01_bedroom_to_lab) — Bedroom -> Oak stops you -> lab
- [C0_02_CHOOSE_STARTER](#c0_02_choose_starter) — Choose the starter
- [C0_03_RIVAL_BATTLE](#c0_03_rival_battle) — First rival battle
- [C0_04_TO_VIRIDIAN_MART](#c0_04_to_viridian_mart) — Route 1 -> Viridian City -> Poke Mart (Oak's Parcel)
- [C0_05_PARCEL_TO_OAK](#c0_05_parcel_to_oak) — Parcel to Oak -> Pokedex
- [C1_01_VIRIDIAN_PC](#c1_01_viridian_pc) — Mom heals the team, then to the Viridian City Pokemon Center
- [C1_02_GRIND_ROUTE2](#c1_02_grind_route2) — Old man's catching tutorial, train on Route 2 (south)
- [C1_03_VIRIDIAN_FOREST](#c1_03_viridian_forest) — Through Viridian Forest to Pewter City
- [C1_04_GRIND_BROCK](#c1_04_grind_brock) — Train on Route 2 (north) for Brock
- [C1_05_BROCK](#c1_05_brock) — Defeat Brock (Boulder Badge)
- [C2_01_RUNNING_SHOES_ROUTE3](#c2_01_running_shoes_route3) — Running Shoes, Route 3 to the Pokemon Center at Mt. Moon
- [C2_02_MT_MOON](#c2_02_mt_moon) — Mt. Moon: take a fossil, on to Cerulean City
- [C2_03_GRIND_RIVAL](#c2_03_grind_rival) — Train on Route 4 for the rival
- [C2_04_RIVAL_NUGGET_BRIDGE](#c2_04_rival_nugget_bridge) — Rival in Cerulean, Nugget Bridge and the Rocket
- [C2_05_BILL](#c2_05_bill) — Help Bill (S.S. Ticket)
- [C2_06_GRIND_MISTY](#c2_06_grind_misty) — Train on Route 24 for Misty (Squirtle: also catch a Cut user)
- [C2_07_MISTY](#c2_07_misty) — Defeat Misty (Cascade Badge)
- [C3_01_TO_VERMILION](#c3_01_to_vermilion) — Rocket behind the house, Route 5, Underground Path, Route 6 to Vermilion City
- [C3_02_SS_ANNE](#c3_02_ss_anne) — S.S. Anne: rival and the captain (HM01 Cut)
- [C3_03_CUT_AND_GRIND](#c3_03_cut_and_grind) — Teach Cut, train on Route 11 for Lt. Surge
- [C3_04_SURGE](#c3_04_surge) — Lt. Surge: trainers, trash can puzzle, Thunder Badge
- [C4_01_ROUTE9](#c4_01_route9) — Back to Cerulean, Route 9 (Cut) to the Pokemon Center at Rock Tunnel
- [C4_02_ROCK_TUNNEL](#c4_02_rock_tunnel) — Catch Voltorb on Route 10, Rock Tunnel (without Flash) to Lavender Town
- [C4_03_TO_CELADON](#c4_03_to_celadon) — Route 8, Underground Path, Route 7 to Celadon City
- [C4_04_TEA_AND_GRIND](#c4_04_tea_and_grind) — Get the Tea (for the Saffron gate guards), train on Route 7
- [C4_05_ERIKA](#c4_05_erika) — Defeat Erika (Rainbow Badge)
- [C5_01_HIDEOUT_LIFT_KEY](#c5_01_hideout_lift_key) — Game Corner: Rocket at the poster, into the hideout, get the Lift Key
- [C5_02_HIDEOUT_GIOVANNI](#c5_02_hideout_giovanni) — Elevator to B4F, defeat Giovanni (Silph Scope)
- [C5_03_TO_LAVENDER](#c5_03_to_lavender) — Back to Lavender Town
- [C5_04_POKEMON_TOWER](#c5_04_pokemon_tower) — Pokemon Tower: Marowak ghost, Rockets, Mr. Fuji (Poke Flute)
- [C6_01_SNORLAX_TO_FUCHSIA](#c6_01_snorlax_to_fuchsia) — Wake Snorlax (Poke Flute), Routes 12-15 to Fuchsia City
- [C6_02_SAFARI_ZONE](#c6_02_safari_zone) — Safari Zone: HM03 Surf and the Gold Teeth, the Warden gives HM04 Strength
- [C6_02B_ROUTE13_TRAINERS](#c6_02b_route13_trainers) — Prize money for the Elite Four: two trainers on Route 13, again and again (the VS SEEKER)
- [C6_03_GRIND_KOGA](#c6_03_grind_koga) — Train on Route 15 for Koga
- [C6_04_KOGA](#c6_04_koga) — Defeat Koga (Soul Badge)
- [C7_01_TO_SAFFRON](#c7_01_to_saffron) — To Saffron City (the gate guard gets the Tea)
- [C7_02_SILPH_CARD_KEY](#c7_02_silph_card_key) — Silph Co.: get the Card Key on 5F
- [C7_03_SILPH_GIOVANNI](#c7_03_silph_giovanni) — Silph Co.: rival on 7F, Lapras, Giovanni on 11F
- [C7_04_HMS_AND_GRIND](#c7_04_hms_and_grind) — Teach Surf and Strength to Lapras, train for Sabrina
- [C7_05_SABRINA](#c7_05_sabrina) — Defeat Sabrina (Marsh Badge)
- [C7_06_EARLY_BIRDS](#c7_06_early_birds) — Zapdos and Articuno before the Elite Four (with that option)
- [C8_01_TO_CINNABAR](#c8_01_to_cinnabar) — Via Pallet Town, surf Route 21 to Cinnabar Island
- [C8_02_MANSION](#c8_02_mansion) — Pokemon Mansion: switches, the Secret Key
- [C8_03_GRIND_BLAINE](#c8_03_grind_blaine) — Train in the Pokemon Mansion for Blaine (Charmander: Route 21)
- [C8_04_BLAINE](#c8_04_blaine) — Quiz and Blaine (Volcano Badge); decline Bill's invitation
- [C8_05_GRIND_GIOVANNI](#c8_05_grind_giovanni) — Train in the Pokemon Mansion for Giovanni (Charmander: Route 21)
- [C9_01_TO_VIRIDIAN](#c9_01_to_viridian) — Back to Viridian City
- [C9_02_GIOVANNI](#c9_02_giovanni) — Giovanni in the Viridian Gym (Earth Badge)
- [C9_03_ROUTE22_ROUTE23](#c9_03_route22_route23) — Rival on Route 22, the badge guards on Route 23
- [C9_04_VICTORY_ROAD](#c9_04_victory_road) — Victory Road: boulders onto the switches, to Indigo Plateau
- [C10_01_GRIND_LEAGUE](#c10_01_grind_league) — Train in Victory Road for the Elite Four
- [C10_02_ITEMS](#c10_02_items) — Buy Full Restores, Revives and Ultra Balls
- [C10_03_ELITE_FOUR](#c10_03_elite_four) — Elite Four: Lorelei, Bruno, Agatha, Lance
- [C10_04_CHAMPION](#c10_04_champion) — Champion: the rival, Hall of Fame
- [C11_01_MASTER_BALL](#c11_01_master_ball) — After the Hall of Fame: the Master Ball from the Silph Co. president
- [C11_02_ZAPDOS](#c11_02_zapdos) — Zapdos in the Power Plant (Ultra Balls; the Master Ball is kept for the roaming legendary)
- [C11_03_ARTICUNO](#c11_03_articuno) — Articuno in the Seafoam Islands: two boulders stop the current on B4F (Ultra Balls)
- [C12_01_ONE_ISLAND](#c12_01_one_island) — With Bill to One Island: Celio, the Tri-Pass
- [C12_02_ROCK_SMASH](#c12_02_rock_smash) — Kindle Road to the Ember Spa: HM06 Rock Smash for Lapras
- [C12_03_TWO_ISLAND](#c12_03_two_island) — Two Island: Lostelle is missing
- [C12_04_THREE_ISLAND](#c12_04_three_island) — Three Island: the bikers, Ultra Balls
- [C12_05_LOSTELLE](#c12_05_lostelle) — Bond Bridge, Berry Forest: Lostelle; the Meteorite
- [C12_06_MOLTRES](#c12_06_moltres) — Mt. Ember: Moltres at the summit (weakened, Ultra Balls)
- [C12_07_BACK_TO_KANTO](#c12_07_back_to_kanto) — Back to Kanto with Bill
- [C13_01_ELITE_FOUR](#c13_01_elite_four) — HM02 from the Route 16 house, FLY for ZAPDOS, then the Elite Four again (prize money for Poke Balls)
- [C13_01_CHAMPION](#c13_01_champion) — Champion again, Hall of Fame
- [C13_01_OAK](#c13_01_oak) — Oak's POKeDEX rating (not 60 species yet)
- [C13_01_MOLTRES](#c13_01_moltres) — Moltres, if it was left on Mt. Ember (Great Balls from the prize money)
- [C13_02_ELITE_FOUR](#c13_02_elite_four) — Elite Four again: Lorelei, Bruno, Agatha, Lance (more prize money)
- [C13_02_CHAMPION](#c13_02_champion) — Champion again, Hall of Fame
- [C13_02_OAK](#c13_02_oak) — Oak's POKeDEX rating (not 60 species yet)
- [C13_03_ELITE_FOUR](#c13_03_elite_four) — Elite Four again: Lorelei, Bruno, Agatha, Lance (prize money once more)
- [C13_03_CHAMPION](#c13_03_champion) — Champion again, Hall of Fame
- [C13_03_OAK](#c13_03_oak) — Oak's POKeDEX rating (not 60 species yet)
- [C14_01_VIRIDIAN_FOREST](#c14_01_viridian_forest) — POKeDEX: Poke Balls in Viridian City, Viridian Forest
- [C14_02_ROUTE3_MT_MOON](#c14_02_route3_mt_moon) — POKeDEX: more Poke Balls in Pewter City, Route 3, a Magikarp, Mt. Moon
- [C14_03_POKEMON_TOWER](#c14_03_pokemon_tower) — POKeDEX: Pokemon Tower
- [C14_04_POWER_PLANT](#c14_04_power_plant) — POKeDEX: Power Plant
- [C14_05_SAFARI_ZONE](#c14_05_safari_zone) — POKeDEX: two Safari Games (center, east)
- [C14_06_SEAFOAM](#c14_06_seafoam) — POKeDEX: Seafoam Islands
- [C14_07_MANSION](#c14_07_mansion) — POKeDEX: Pokemon Mansion
- [C14_08_ROUTE11_DIGLETT](#c14_08_route11_diglett) — POKeDEX: Poke Balls in Vermilion City, Route 11, Diglett's Cave
- [C14_09_VICTORY_ROAD](#c14_09_victory_road) — POKeDEX: Victory Road
- [C14_10_KINDLE_ROAD](#c14_10_kindle_road) — POKeDEX: Poke Balls, the ferry to One Island, Kindle Road
- [C14_11_BOND_BRIDGE](#c14_11_bond_bridge) — POKeDEX: Three Island, Bond Bridge (Berry Forest if still short)
- [C15_01_ENOUGH](#c15_01_enough) — 60 species? To the Indigo Plateau
- [C15_02_ELITE_FOUR](#c15_02_elite_four) — Elite Four again: Lorelei, Bruno, Agatha, Lance (for the National POKeDEX)
- [C15_02_CHAMPION](#c15_02_champion) — Champion again, Hall of Fame
- [C15_03_NATIONAL_DEX](#c15_03_national_dex) — Oak: 60 species, the National POKeDEX
- [C15_04_EXP_SHARE](#c15_04_exp_share) — The EXP. SHARE from Oak's aide on Route 15 (50 species caught)
- [C16_01_CELIO_RUBY](#c16_01_celio_ruby) — One Island: Celio asks for the Ruby (a gem of the Sevii Islands)
- [C16_02_RUBY_PATH](#c16_02_ruby_path) — Mt. Ember: the Rockets' password, the Ruby Path, the Ruby
- [C16_03_RAINBOW_PASS](#c16_03_rainbow_pass) — Celio: the Ruby in the machine, the Rainbow Pass; the Sapphire next
- [C17_01_ICEFALL_CAVE](#c17_01_icefall_cave) — Four Island, Icefall Cave: thin ice, HM07 Waterfall
- [C17_02_LORELEI](#c17_02_lorelei) — Icefall Cave: up the waterfall, Lorelei and the poachers
- [C17_03_DOTTED_HOLE](#c17_03_dotted_hole) — Six Island: Ruin Valley, the Dotted Hole, the Sapphire (Gideon takes it)
- [C17_04_ROCKET_WAREHOUSE](#c17_04_rocket_warehouse) — Five Island: the Rocket Warehouse, Gideon, the Sapphire back
- [C17_05_NETWORK_MACHINE](#c17_05_network_machine) — One Island: the Sapphire for Celio; the roaming legendary is out
- [C18_01_SUICUNE](#c18_01_suicune) — The roaming Suicune: Route 10, the MASTER BALL
- [C19_01_MEWTWO](#c19_01_mewtwo) — Mewtwo in Cerulean Cave (weakened, Ultra Balls)
- [C20_01_START](#c20_01_start) — POKeDEX collection: out of the Cerulean City Pokemon Center
- [C20_01B_MONEY](#c20_01b_money) — POKeDEX collection: prize money (the VS SEEKER, Lady Gillian on Five Island), POKe BALLs
- [C20_02_CERULEAN](#c20_02_cerulean) — POKeDEX collection: Route 24, Route 4, Cerulean Cave
- [C20_03_MT_MOON](#c20_03_mt_moon) — POKeDEX collection: Mt. Moon, Route 3
- [C20_04_VIRIDIAN](#c20_04_viridian) — POKeDEX collection: Viridian Forest, Route 22, Route 23
- [C20_05_VICTORY_ROAD](#c20_05_victory_road) — POKeDEX collection: Victory Road
- [C20_06_ROUTE10](#c20_06_route10) — POKeDEX collection: Power Plant, Rock Tunnel
- [C20_07_LAVENDER](#c20_07_lavender) — POKeDEX collection: Pokemon Tower, Route 8, Route 12
- [C20_08_CELADON](#c20_08_celadon) — POKeDEX collection: Route 16
- [C20_09_FUCHSIA](#c20_09_fuchsia) — POKeDEX collection: Safari Zone, Routes 14, 15, 18, Seafoam Islands
- [C20_10_CINNABAR](#c20_10_cinnabar) — POKeDEX collection: Pokemon Mansion, Route 21
- [C20_11_VERMILION_SEVII](#c20_11_vermilion_sevii) — POKeDEX collection: Route 11, Diglett's Cave, Route 6, the Sevii Islands
- [C20_12_GOOD_ROD](#c20_12_good_rod) — POKeDEX collection: the GOOD ROD (Fuchsia City)
- [C20_13_SUPER_ROD](#c20_13_super_rod) — POKeDEX collection: the SUPER ROD (Route 12)
- [C20_14_FISH_VIRIDIAN](#c20_14_fish_viridian) — POKeDEX collection: fishing in Viridian City
- [C20_15_FISH_VERMILION](#c20_15_fish_vermilion) — POKeDEX collection: fishing in Vermilion City
- [C20_16_FISH_FUCHSIA](#c20_16_fish_fuchsia) — POKeDEX collection: fishing in Fuchsia City
- [C20_16B_SAFARI_FISH](#c20_16b_safari_fish) — POKeDEX collection: Super Rod fishing in the Safari Zone (DRATINI)
- [C20_17_FIVE_ISLAND_WATER](#c20_17_five_island_water) — POKeDEX collection: fishing and surfing on Five Island
- [C20_18_CAVE_ROCKS](#c20_18_cave_rocks) — POKeDEX collection: Rock Smash in Cerulean Cave
- [C20_19_DOJO](#c20_19_dojo) — POKeDEX collection: HITMONLEE from the Fighting Dojo in Saffron City
- [C20_20_SNORLAX](#c20_20_snorlax) — POKeDEX collection: SNORLAX on Route 16
- [C20_21_KABUTO](#c20_21_kabuto) — POKeDEX collection: KABUTO from the DOME FOSSIL (Cinnabar Lab)
- [C20_21_OMANYTE](#c20_21_omanyte) — POKeDEX collection: OMANYTE from the HELIX FOSSIL (Cinnabar Lab)
- [C20_22_AERODACTYL](#c20_22_aerodactyl) — POKeDEX collection: AERODACTYL from the OLD AMBER (Pewter Museum, Cinnabar Lab)
- [C20_23_THREE_ISLE_PORT](#c20_23_three_isle_port) — POKeDEX collection: Three Isle Port (behind the Dunsparce Tunnel)
- [C20_24_PC_BOXES](#c20_24_pc_boxes) — POKeDEX collection: the PC's boxes are read (Viridian City)
- [C20_25_STONES](#c20_25_stones) — POKeDEX collection: evolution stones (the Celadon Department Store, the PC in Viridian City)
- [C20_26_TRADE_FARFETCHD](#c20_26_trade_farfetchd) — POKeDEX collection: the game's trades: Farfetch'd for a Spearow (Vermilion City)
- [C20_27_TRADE_JYNX](#c20_27_trade_jynx) — POKeDEX collection: the game's trades: Jynx for a Poliwhirl (Cerulean City)
- [C20_28_TRADE_MR_MIME](#c20_28_trade_mr_mime) — POKeDEX collection: the game's trades: Mr. Mime for an Abra (the house on Route 2)
- [C20_29_TRADE_LICKITUNG](#c20_29_trade_lickitung) — POKeDEX collection: the game's trades: Lickitung for a Golduck (the gate of Route 18)
- [C20_30_MOON_STONE_MANSION](#c20_30_moon_stone_mansion) — POKeDEX collection: a Moon Stone of the Pokemon Mansion, then evolving with it
- [C20_32_MOON_STONE_MT_MOON_1F](#c20_32_moon_stone_mt_moon_1f) — POKeDEX collection: a Moon Stone of Mt. Moon 1F, then evolving with it
- [C20_33_MOON_STONE_MT_MOON_B2F](#c20_33_moon_stone_mt_moon_b2f) — POKeDEX collection: a Moon Stone of Mt. Moon B2F (by Surf), then evolving with it
- [C20_34_SUN_STONE_RUIN_VALLEY](#c20_34_sun_stone_ruin_valley) — POKeDEX collection: the Sun Stone of Ruin Valley (Six Island), then evolving with it
- [C20_EXP_01_ELITE_FOUR](#c20_exp_01_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_02_ELITE_FOUR](#c20_exp_02_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_03_ELITE_FOUR](#c20_exp_03_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_04_ELITE_FOUR](#c20_exp_04_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_05_ELITE_FOUR](#c20_exp_05_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_06_ELITE_FOUR](#c20_exp_06_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_07_ELITE_FOUR](#c20_exp_07_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_08_ELITE_FOUR](#c20_exp_08_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_09_ELITE_FOUR](#c20_exp_09_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_10_ELITE_FOUR](#c20_exp_10_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_35_LEVEL_01](#c20_35_level_01) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_36_LEVEL_02](#c20_36_level_02) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_37_LEVEL_03](#c20_37_level_03) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_38_LEVEL_04](#c20_38_level_04) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_39_LEVEL_05](#c20_39_level_05) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_40_LEVEL_06](#c20_40_level_06) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_41_LEVEL_07](#c20_41_level_07) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_42_LEVEL_08](#c20_42_level_08) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_43_LEVEL_09](#c20_43_level_09) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_44_LEVEL_10](#c20_44_level_10) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_45_LEVEL_11](#c20_45_level_11) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_46_LEVEL_12](#c20_46_level_12) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_47_LEVEL_13](#c20_47_level_13) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_48_LEVEL_14](#c20_48_level_14) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_49_LEVEL_15](#c20_49_level_15) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_50_LEVEL_16](#c20_50_level_16) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_51_LEVEL_17](#c20_51_level_17) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_52_LEVEL_18](#c20_52_level_18) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_53_LEVEL_19](#c20_53_level_19) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_EXP_11_ELITE_FOUR](#c20_exp_11_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_12_ELITE_FOUR](#c20_exp_12_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_13_ELITE_FOUR](#c20_exp_13_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_14_ELITE_FOUR](#c20_exp_14_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_15_ELITE_FOUR](#c20_exp_15_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_16_ELITE_FOUR](#c20_exp_16_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_17_ELITE_FOUR](#c20_exp_17_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_18_ELITE_FOUR](#c20_exp_18_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_19_ELITE_FOUR](#c20_exp_19_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_20_ELITE_FOUR](#c20_exp_20_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_21_ELITE_FOUR](#c20_exp_21_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_22_ELITE_FOUR](#c20_exp_22_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_54_FRIEND_01](#c20_54_friend_01) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_55_FRIEND_02](#c20_55_friend_02) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_56_FRIEND_03](#c20_56_friend_03) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_57_FRIEND_04](#c20_57_friend_04) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_58_FRIEND_05](#c20_58_friend_05) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_59_FRIEND_06](#c20_59_friend_06) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_60_FRIEND_07](#c20_60_friend_07) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_61_FRIEND_08](#c20_61_friend_08) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_62_TOGEPI_EGG](#c20_62_togepi_egg) — POKeDEX collection: the TOGEPI egg of Five Island (hatched on the Indigo Plateau's plaza)
- [C20_63_FRIEND_09](#c20_63_friend_09) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_64_FRIEND_10](#c20_64_friend_10) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_65_FRIEND_11](#c20_65_friend_11) — POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)
- [C20_66_DAYCARE_01_PICHU](#c20_66_daycare_01_pichu) — POKeDEX collection: PICHU bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_67_DAYCARE_02_CLEFFA](#c20_67_daycare_02_cleffa) — POKeDEX collection: CLEFFA bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_68_DAYCARE_03_IGGLYBUFF](#c20_68_daycare_03_igglybuff) — POKeDEX collection: IGGLYBUFF bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_69_DAYCARE_04_TOGEPI](#c20_69_daycare_04_togepi) — POKeDEX collection: TOGEPI bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_70_DAYCARE_05_SMOOCHUM](#c20_70_daycare_05_smoochum) — POKeDEX collection: SMOOCHUM bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_71_DAYCARE_06_ELEKID](#c20_71_daycare_06_elekid) — POKeDEX collection: ELEKID bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_72_DAYCARE_07_TYROGUE](#c20_72_daycare_07_tyrogue) — POKeDEX collection: TYROGUE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_73_DAYCARE_08_TYROGUE](#c20_73_daycare_08_tyrogue) — POKeDEX collection: TYROGUE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_74_DAYCARE_09_TYROGUE](#c20_74_daycare_09_tyrogue) — POKeDEX collection: TYROGUE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_75_DAYCARE_10_KABUTO](#c20_75_daycare_10_kabuto) — POKeDEX collection: KABUTO bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_75_DAYCARE_10_OMANYTE](#c20_75_daycare_10_omanyte) — POKeDEX collection: OMANYTE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_76_DAYCARE_11_EEVEE](#c20_76_daycare_11_eevee) — POKeDEX collection: EEVEE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_77_DAYCARE_12_EEVEE](#c20_77_daycare_12_eevee) — POKeDEX collection: EEVEE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_78_DAYCARE_13_EEVEE](#c20_78_daycare_13_eevee) — POKeDEX collection: EEVEE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_79_DAYCARE_14_WYNAUT](#c20_79_daycare_14_wynaut) — POKeDEX collection: WYNAUT bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_79B_VITAMINS](#c20_79b_vitamins) — POKeDEX collection: vitamins for a HITMONTOP (Lady Gillian's prize money, the Celadon Department Store)
- [C20_79C_DAYCARE_15_TYROGUE](#c20_79c_daycare_15_tyrogue) — POKeDEX collection: TYROGUE (for the HITMONTOP) bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)
- [C20_75_LEVEL_20](#c20_75_level_20) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_76_LEVEL_21](#c20_76_level_21) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_77_LEVEL_22](#c20_77_level_22) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_78_LEVEL_23](#c20_78_level_23) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_79_LEVEL_24](#c20_79_level_24) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_80_LEVEL_25](#c20_80_level_25) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_81_LEVEL_26](#c20_81_level_26) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_82_LEVEL_27](#c20_82_level_27) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_83_LEVEL_28](#c20_83_level_28) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_84_LEVEL_29](#c20_84_level_29) — POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)
- [C20_EXP_23_ELITE_FOUR](#c20_exp_23_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_24_ELITE_FOUR](#c20_exp_24_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_25_ELITE_FOUR](#c20_exp_25_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_26_ELITE_FOUR](#c20_exp_26_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_27_ELITE_FOUR](#c20_exp_27_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_EXP_28_ELITE_FOUR](#c20_exp_28_elite_four) — POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)
- [C20_85_STONES_2](#c20_85_stones_2) — POKeDEX collection: evolution stones (the Celadon Department Store, the PC in Viridian City)
- [C20_86_HO_OH](#c20_86_ho_oh) — POKeDEX collection: Ho-Oh on the summit of Navel Rock (the Mystic Ticket; Gillian's prize money, Ultra Balls)
- [C20_87_LUGIA](#c20_87_lugia) — POKeDEX collection: Lugia at the base of Navel Rock (the Mystic Ticket; Gillian's prize money, Ultra Balls)
- [C20_88_DEOXYS](#c20_88_deoxys) — POKeDEX collection: Deoxys on Birth Island (the Aurora Ticket; the triangle; Gillian's prize money, Ultra Balls)
- [C20_89_UNOWN](#c20_89_unown) — POKeDEX collection: Unown in the Monean Chamber (the Tanoby Key's seven boulders)
- [C20_90_PORYGON](#c20_90_porygon) — POKeDEX collection: PORYGON for 9999 COINS (the Game Corner's slot machines)

## C0_01_BEDROOM_TO_LAB

*Bedroom -> Oak stops you -> lab*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town Players House 2F | (6, 6) | up | Start of the story (the new game saves here) | WALK: BedroomToOakTrigger |

**Step 1:** Pallet Town Players House 2F (6, 6), facing up

![C0_01_BEDROOM_TO_LAB step 1](images/PalletTown_PlayersHouse_2F_6_6_up.png)

## C0_02_CHOOSE_STARTER

*Choose the starter*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town Professor Oaks Lab | (6, 4) | up | Start of the segment. *No save here*: the segment before goes on into this one | WALK: StarterBall |

**Step 1:** Pallet Town Professor Oaks Lab (6, 4), facing up

![C0_02_CHOOSE_STARTER step 1](images/PalletTown_ProfessorOaksLab_6_4_up.png)

## C0_03_RIVAL_BATTLE

*First rival battle*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town Professor Oaks Lab | (7, 4) | right | Start of the segment (the segment before saves here) | WALK: ToRivalTrigger |

**Step 1:** Pallet Town Professor Oaks Lab (7, 4), facing right

![C0_03_RIVAL_BATTLE step 1](images/PalletTown_ProfessorOaksLab_7_4_right.png)

## C0_04_TO_VIRIDIAN_MART

*Route 1 -> Viridian City -> Poke Mart (Oak's Parcel)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town Professor Oaks Lab | (7, 8) | down | Start of the segment (the segment before saves here) | WALK: LabToViridianMart |

**Step 1:** Pallet Town Professor Oaks Lab (7, 8), facing down

![C0_04_TO_VIRIDIAN_MART step 1](images/PalletTown_ProfessorOaksLab_7_8_down.png)

## C0_05_PARCEL_TO_OAK

*Parcel to Oak -> Pokedex*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City Mart | (4, 3) | left | Start of the segment (the segment before saves here) | WALK: ToOak |

**Step 1:** Viridian City Mart (4, 3), facing left

![C0_05_PARCEL_TO_OAK step 1](images/ViridianCity_Mart_4_3_left.png)

## C1_01_VIRIDIAN_PC

*Mom heals the team, then to the Viridian City Pokemon Center*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town Professor Oaks Lab | (6, 4) | up | Start of the segment (the segment before saves here) | WALK: MomHeal |

**Step 1:** Pallet Town Professor Oaks Lab (6, 4), facing up

![C1_01_VIRIDIAN_PC step 1](images/PalletTown_ProfessorOaksLab_6_4_up.png)

## C1_02_GRIND_ROUTE2

*Old man's catching tutorial, train on Route 2 (south)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToOldManTutorial |
| **7** | Viridian City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | GRIND: GrindRoute2South |
| **8** | Viridian City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 7, 8:** Viridian City Pokemon Center 1F (7, 4), facing up

![C1_02_GRIND_ROUTE2 step 1, 7, 8](images/ViridianCity_PokemonCenter_1F_7_4_up.png)

## C1_03_VIRIDIAN_FOREST

*Through Viridian Forest to Pewter City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ViridianToPewterPC_ToTrainer |

**Step 1:** Viridian City Pokemon Center 1F (7, 4), facing up

![C1_03_VIRIDIAN_FOREST step 1](images/ViridianCity_PokemonCenter_1F_7_4_up.png)

## C1_04_GRIND_BROCK

*Train on Route 2 (north) for Brock*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pewter City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | GRIND: GrindForBrock |
| **2** | Pewter City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 2:** Pewter City Pokemon Center 1F (7, 4), facing up

![C1_04_GRIND_BROCK step 1, 2](images/PewterCity_PokemonCenter_1F_7_4_up.png)

## C1_05_BROCK

*Defeat Brock (Boulder Badge)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pewter City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Brock |
| **8** | Pewter City Gym | (6, 6) | up | After a save | WALK: BrockToPewterPC |

**Step 1:** Pewter City Pokemon Center 1F (7, 4), facing up

![C1_05_BROCK step 1](images/PewterCity_PokemonCenter_1F_7_4_up.png)

**Step 8:** Pewter City Gym (6, 6), facing up

![C1_05_BROCK step 8](images/PewterCity_Gym_6_6_up.png)

## C2_01_RUNNING_SHOES_ROUTE3

*Running Shoes, Route 3 to the Pokemon Center at Mt. Moon*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pewter City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: BuyPotions |

**Step 1:** Pewter City Pokemon Center 1F (7, 4), facing up

![C2_01_RUNNING_SHOES_ROUTE3 step 1](images/PewterCity_PokemonCenter_1F_7_4_up.png)

## C2_02_MT_MOON

*Mt. Moon: take a fossil, on to Cerulean City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 4 Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: RareCandyMtMoon |
| **20** | Cerulean City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_UNLESS_FOSSIL: HELIX FOSSIL? |

**Step 1:** Route 4 Pokemon Center 1F (7, 4), facing up

![C2_02_MT_MOON step 1](images/Route4_PokemonCenter_1F_7_4_up.png)

**Step 20:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C2_02_MT_MOON step 20](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C2_03_GRIND_RIVAL

*Train on Route 4 for the rival*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | GRIND: GrindRoute4 |
| **2** | Cerulean City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 2:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C2_03_GRIND_RIVAL step 1, 2](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C2_04_RIVAL_NUGGET_BRIDGE

*Rival in Cerulean, Nugget Bridge and the Rocket*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: BuySuperPotions |

**Step 1:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C2_04_RIVAL_NUGGET_BRIDGE step 1](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C2_05_BILL

*Help Bill (S.S. Ticket)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: BillClefairy_ToTrainer |

**Step 1:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C2_05_BILL step 1](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C2_06_GRIND_MISTY

*Train on Route 24 for Misty (Squirtle: also catch a Cut user)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: BuyPokeBalls |
| **9** | Cerulean City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | GRIND: GrindRoute24 |
| **10** | Cerulean City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 9, 10:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C2_06_GRIND_MISTY step 1, 9, 10](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C2_07_MISTY

*Defeat Misty (Cascade Badge)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Misty |
| **8** | Cerulean City Gym | (9, 6) | left | After a save | WALK: MistyToCeruleanPC |

**Step 1:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C2_07_MISTY step 1](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

**Step 8:** Cerulean City Gym (9, 6), facing left

![C2_07_MISTY step 8](images/CeruleanCity_Gym_9_6_left.png)

## C3_01_TO_VERMILION

*Rocket behind the house, Route 5, Underground Path, Route 6 to Vermilion City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: RareCandyCerulean |

**Step 1:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C3_01_TO_VERMILION step 1](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C3_02_SS_ANNE

*S.S. Anne: rival and the captain (HM01 Cut)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: BuySuperPotionsForSSAnne |

**Step 1:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C3_02_SS_ANNE step 1](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

## C3_03_CUT_AND_GRIND

*Teach Cut, train on Route 11 for Lt. Surge*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | TEACH_HM: Teach CUT |
| **2** | Vermilion City Pokemon Center 1F | (7, 4) | up | Training: the party fainted or healed here (this step again) | GRIND: GrindRoute11 |
| **3** | Vermilion City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 2, 3:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C3_03_CUT_AND_GRIND step 1, 2, 3](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

## C3_04_SURGE

*Lt. Surge: trainers, trash can puzzle, Thunder Badge*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Sailor Dwayne |
| **24** | Vermilion City Gym | (4, 2) | right | After a save | WALK: VsSeekerWoman |

**Step 1:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C3_04_SURGE step 1](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 24:** Vermilion City Gym (4, 2), facing right

![C3_04_SURGE step 24](images/VermilionCity_Gym_4_2_right.png)

## C4_01_ROUTE9

*Back to Cerulean, Route 9 (Cut) to the Pokemon Center at Rock Tunnel*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: BuySuperPotionsForRockTunnel |

**Step 1:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C4_01_ROUTE9 step 1](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

## C4_02_ROCK_TUNNEL

*Catch Voltorb on Route 10, Rock Tunnel (without Flash) to Lavender Town*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 10 Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: CatchVoltorb_ToGrass |
| **8** | Route 10 Pokemon Center 1F | (7, 4) | up | After a save | WALK: PokeManiac Cooper_ToTrainer |

**Step 1, 8:** Route 10 Pokemon Center 1F (7, 4), facing up

![C4_02_ROCK_TUNNEL step 1, 8](images/Route10_PokemonCenter_1F_7_4_up.png)

## C4_03_TO_CELADON

*Route 8, Underground Path, Route 7 to Celadon City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Lavender Town Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: LavenderToCeladonPC_ToTrainer |

**Step 1:** Lavender Town Pokemon Center 1F (7, 4), facing up

![C4_03_TO_CELADON step 1](images/LavenderTown_PokemonCenter_1F_7_4_up.png)

## C4_04_TEA_AND_GRIND

*Get the Tea (for the Saffron gate guards), train on Route 7*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Celadon City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: TeaWoman |
| **45** | Celadon City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | GRIND: GrindRoute7_Voltorb |
| **46** | Celadon City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindRoute7_Eevee |
| **47** | Celadon City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindRoute7 |
| **48** | Celadon City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 45, 46, 47, 48:** Celadon City Pokemon Center 1F (7, 4), facing up

![C4_04_TEA_AND_GRIND step 1, 45, 46, 47, 48](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

## C4_05_ERIKA

*Defeat Erika (Rainbow Badge)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Celadon City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToErikasTrainers_ToTrainer |
| **22** | Celadon City Pokemon Center 1F | (7, 4) | up | After a save | WALK: Erika |
| **35** | Celadon City Gym | (6, 5) | up | After a save | WALK: ErikaToCeladonPC |

**Step 1, 22:** Celadon City Pokemon Center 1F (7, 4), facing up

![C4_05_ERIKA step 1, 22](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

**Step 35:** Celadon City Gym (6, 5), facing up

![C4_05_ERIKA step 35](images/CeladonCity_Gym_6_5_up.png)

## C5_01_HIDEOUT_LIFT_KEY

*Game Corner: Rocket at the poster, into the hideout, get the Lift Key*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Celadon City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: GameCornerRocket |

**Step 1:** Celadon City Pokemon Center 1F (7, 4), facing up

![C5_01_HIDEOUT_LIFT_KEY step 1](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

## C5_02_HIDEOUT_GIOVANNI

*Elevator to B4F, defeat Giovanni (Silph Scope)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Celadon City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToHideoutElevator |

**Step 1:** Celadon City Pokemon Center 1F (7, 4), facing up

![C5_02_HIDEOUT_GIOVANNI step 1](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

## C5_03_TO_LAVENDER

*Back to Lavender Town*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Celadon City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: BuyEscapeRopes |

**Step 1:** Celadon City Pokemon Center 1F (7, 4), facing up

![C5_03_TO_LAVENDER step 1](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

## C5_04_POKEMON_TOWER

*Pokemon Tower: Marowak ghost, Rockets, Mr. Fuji (Poke Flute)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Lavender Town Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToTowerRival |
| **41** | Lavender Town Pokemon Center 1F | (7, 4) | up | After a save | SKIP_UNLESS_SHORT: TM27 for Venusaur? |

**Step 1, 41:** Lavender Town Pokemon Center 1F (7, 4), facing up

![C5_04_POKEMON_TOWER step 1, 41](images/LavenderTown_PokemonCenter_1F_7_4_up.png)

## C6_01_SNORLAX_TO_FUCHSIA

*Wake Snorlax (Poke Flute), Routes 12-15 to Fuchsia City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Lavender Town Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Snorlax |
| **10** | Route 12 | (14, 69) | down | After a save | WALK: RareCandyRoute12 |

**Step 1:** Lavender Town Pokemon Center 1F (7, 4), facing up

![C6_01_SNORLAX_TO_FUCHSIA step 1](images/LavenderTown_PokemonCenter_1F_7_4_up.png)

**Step 10:** Route 12 (14, 69), facing down

![C6_01_SNORLAX_TO_FUCHSIA step 10](images/Route12_14_69_down.png)

## C6_02_SAFARI_ZONE

*Safari Zone: HM03 Surf and the Gold Teeth, the Warden gives HM04 Strength*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToSafariDesk |

**Step 1:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C6_02_SAFARI_ZONE step 1](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C6_02B_ROUTE13_TRAINERS

*Prize money for the Elite Four: two trainers on Route 13, again and again (the VS SEEKER)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | SKIP_UNLESS_EARN: Earn money for the Elite Four? |
| **20** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_UNLESS_EARN: Earn money for the Elite Four? |

**Step 1, 20:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C6_02B_ROUTE13_TRAINERS step 1, 20](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C6_03_GRIND_KOGA

*Train on Route 15 for Koga*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | GRIND: GrindRoute15_Voltorb |
| **2** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindRoute15_Eevee |
| **3** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindRoute15 |
| **4** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |
| **5** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | WALK: BuySuperPotionsForKoga |

**Step 1, 2, 3, 4, 5:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C6_03_GRIND_KOGA step 1, 2, 3, 4, 5](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C6_04_KOGA

*Defeat Koga (Soul Badge)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Koga_ToTrainer |
| **10** | Fuchsia City Gym | (7, 12) | down | After a save | WALK: KogaToFuchsiaPC |

**Step 1:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C6_04_KOGA step 1](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 10:** Fuchsia City Gym (7, 12), facing down

![C6_04_KOGA step 10](images/FuchsiaCity_Gym_7_12_down.png)

## C7_01_TO_SAFFRON

*To Saffron City (the gate guard gets the Tea)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToSaffronGate |

**Step 1:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C7_01_TO_SAFFRON step 1](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C7_02_SILPH_CARD_KEY

*Silph Co.: get the Card Key on 5F*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Saffron City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: CardKey |

**Step 1:** Saffron City Pokemon Center 1F (7, 4), facing up

![C7_02_SILPH_CARD_KEY step 1](images/SaffronCity_PokemonCenter_1F_7_4_up.png)

## C7_03_SILPH_GIOVANNI

*Silph Co.: rival on 7F, Lapras, Giovanni on 11F*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Saffron City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToSilphRival_ToTrainer |
| **25** | Saffron City Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToSilphGiovanni_ToTrainer |

**Step 1, 25:** Saffron City Pokemon Center 1F (7, 4), facing up

![C7_03_SILPH_GIOVANNI step 1, 25](images/SaffronCity_PokemonCenter_1F_7_4_up.png)

## C7_04_HMS_AND_GRIND

*Teach Surf and Strength to Lapras, train for Sabrina*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Saffron City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | TEACH_HM: Teach SURF |
| **9** | Celadon City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | GRIND: GrindRoute7Sabrina_Lapras |
| **10** | Celadon City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindRoute7Sabrina |
| **11** | Celadon City Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1:** Saffron City Pokemon Center 1F (7, 4), facing up

![C7_04_HMS_AND_GRIND step 1](images/SaffronCity_PokemonCenter_1F_7_4_up.png)

**Step 9, 10, 11:** Celadon City Pokemon Center 1F (7, 4), facing up

![C7_04_HMS_AND_GRIND step 9, 10, 11](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

## C7_05_SABRINA

*Defeat Sabrina (Marsh Badge)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Celadon City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Sabrina |
| **15** | Saffron City Gym | (14, 12) | up | After a save | WALK: SabrinaToSaffronPC |

**Step 1:** Celadon City Pokemon Center 1F (7, 4), facing up

![C7_05_SABRINA step 1](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

**Step 15:** Saffron City Gym (14, 12), facing up

![C7_05_SABRINA step 15](images/SaffronCity_Gym_14_12_up.png)

## C7_06_EARLY_BIRDS

*Zapdos and Articuno before the Elite Four (with that option)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Saffron City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | SKIP_UNLESS_BIRD: Zapdos now? |
| **10** | Saffron City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_UNLESS_BIRD: Enough balls for it? |
| **20** | Route 10 Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: TM25Thunder |
| **29** | Power Plant | (5, 12) | right | After a save | WALK: Zapdos |
| **33** | Power Plant | (5, 12) | up | After a save | HEAL_ITEMS: Heal with items after Zapdos |
| **42** | Route 10 Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: Route10ToSaffronPC_ToTrainer |
| **53** | Saffron City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_UNLESS_BIRD: In its party slot? |
| **56** | Saffron City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_UNLESS_BIRD: Articuno now? |
| **67** | Saffron City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_UNLESS_BIRD: Enough balls for it? |
| **102** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: ToSeafoamB3F |
| **139** | Seafoam Islands B4F | (9, 3) | left | After a save | WALK: Articuno |
| **143** | Seafoam Islands B4F | (9, 3) | up | After a save | HEAL_ITEMS: Heal with items after Articuno |
| **159** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: FuchsiaToSaffronPC |

**Step 1, 10, 53, 56, 67:** Saffron City Pokemon Center 1F (7, 4), facing up

![C7_06_EARLY_BIRDS step 1, 10, 53, 56, 67](images/SaffronCity_PokemonCenter_1F_7_4_up.png)

**Step 20, 42:** Route 10 Pokemon Center 1F (7, 4), facing up

![C7_06_EARLY_BIRDS step 20, 42](images/Route10_PokemonCenter_1F_7_4_up.png)

**Step 29:** Power Plant (5, 12), facing right

![C7_06_EARLY_BIRDS step 29](images/PowerPlant_5_12_right.png)

**Step 33:** Power Plant (5, 12), facing up

![C7_06_EARLY_BIRDS step 33](images/PowerPlant_5_12_up.png)

**Step 102, 159:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C7_06_EARLY_BIRDS step 102, 159](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 139:** Seafoam Islands B4F (9, 3), facing left

![C7_06_EARLY_BIRDS step 139](images/SeafoamIslands_B4F_9_3_left.png)

**Step 143:** Seafoam Islands B4F (9, 3), facing up

![C7_06_EARLY_BIRDS step 143](images/SeafoamIslands_B4F_9_3_up.png)

## C8_01_TO_CINNABAR

*Via Pallet Town, surf Route 21 to Cinnabar Island*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Saffron City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: SaffronToCinnabarPC |

**Step 1:** Saffron City Pokemon Center 1F (7, 4), facing up

![C8_01_TO_CINNABAR step 1](images/SaffronCity_PokemonCenter_1F_7_4_up.png)

## C8_02_MANSION

*Pokemon Mansion: switches, the Secret Key*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToMansion |

**Step 1:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C8_02_MANSION step 1](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

## C8_03_GRIND_BLAINE

*Train in the Pokemon Mansion for Blaine (Charmander: Route 21)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | GRIND: GrindMansion_Voltorb |
| **2** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindMansion_Eevee |
| **3** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindMansion_Lapras |
| **4** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindMansion |
| **5** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 2, 3, 4, 5:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C8_03_GRIND_BLAINE step 1, 2, 3, 4, 5](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

## C8_04_BLAINE

*Quiz and Blaine (Volcano Badge); decline Bill's invitation*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Quiz1 |
| **26** | Cinnabar Island Gym | (5, 5) | up | After a save | WALK: LeaveCinnabarGym |

**Step 1:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C8_04_BLAINE step 1](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

**Step 26:** Cinnabar Island Gym (5, 5), facing up

![C8_04_BLAINE step 26](images/CinnabarIsland_Gym_5_5_up.png)

## C8_05_GRIND_GIOVANNI

*Train in the Pokemon Mansion for Giovanni (Charmander: Route 21)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | GRIND: GrindMansion2_Voltorb |
| **2** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindMansion2_Eevee |
| **3** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindMansion2_Lapras |
| **4** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | GRIND: GrindMansion2 |
| **5** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 2, 3, 4, 5:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C8_05_GRIND_GIOVANNI step 1, 2, 3, 4, 5](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

## C9_01_TO_VIRIDIAN

*Back to Viridian City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: CinnabarToViridianPC |

**Step 1:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C9_01_TO_VIRIDIAN step 1](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

## C9_02_GIOVANNI

*Giovanni in the Viridian Gym (Earth Badge)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Black Belt Takashi |
| **13** | Viridian City Gym | (2, 3) | up | After a save | WALK: GiovanniToViridianPC |
| **18** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_UNLESS_SHORT: TM26 for Venusaur? |

**Step 1, 18:** Viridian City Pokemon Center 1F (7, 4), facing up

![C9_02_GIOVANNI step 1, 18](images/ViridianCity_PokemonCenter_1F_7_4_up.png)

**Step 13:** Viridian City Gym (2, 3), facing up

![C9_02_GIOVANNI step 13](images/ViridianCity_Gym_2_3_up.png)

## C9_03_ROUTE22_ROUTE23

*Rival on Route 22, the badge guards on Route 23*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToRoute22Rival |
| **11** | Viridian City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BoulderBadgeGuard |

**Step 1, 11:** Viridian City Pokemon Center 1F (7, 4), facing up

![C9_03_ROUTE22_ROUTE23 step 1, 11](images/ViridianCity_PokemonCenter_1F_7_4_up.png)

## C9_04_VICTORY_ROAD

*Victory Road: boulders onto the switches, to Indigo Plateau*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 23 | (5, 35) | up | Start of the segment (the segment before saves here) | WALK: ToVictoryRoad |
| **180** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After a save | WALK: Pick up item: Max Elixir (Route 23) |

**Step 1:** Route 23 (5, 35), facing up

![C9_04_VICTORY_ROAD step 1](images/Route23_5_35_up.png)

**Step 180:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C9_04_VICTORY_ROAD step 180](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C10_01_GRIND_LEAGUE

*Train in Victory Road for the Elite Four*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Start of the segment (the segment before saves here) | GRIND: GrindVictoryRoad_Voltorb |
| **2** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | GRIND: GrindVictoryRoad_Eevee |
| **3** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | GRIND: GrindVictoryRoad_Lapras |
| **4** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | GRIND: GrindVictoryRoad |
| **5** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | SAVE: Save |

**Step 1, 2, 3, 4, 5:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C10_01_GRIND_LEAGUE step 1, 2, 3, 4, 5](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C10_02_ITEMS

*Buy Full Restores, Revives and Ultra Balls*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Start of the segment (the segment before saves here) | WALK: BuyFullRestore |
| **10** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After a save | TEACH_HM: Teach EARTHQUAKE |

**Step 1, 10:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C10_02_ITEMS step 1, 10](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C10_03_ELITE_FOUR

*Elite Four: Lorelei, Bruno, Agatha, Lance*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Start of the segment (the segment before saves here) | TEAM: Team play |
| **2** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After putting the party back in order | WALK: ToLorelei |
| **10** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **18** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **26** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |

**Step 1, 2:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C10_03_ELITE_FOUR step 1, 2](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 10:** Pokemon League Loreleis Room (6, 6), facing up

![C10_03_ELITE_FOUR step 10](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 18:** Pokemon League Brunos Room (6, 6), facing up

![C10_03_ELITE_FOUR step 18](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 26:** Pokemon League Agathas Room (6, 6), facing up

![C10_03_ELITE_FOUR step 26](images/PokemonLeague_AgathasRoom_6_6_up.png)

## C10_04_CHAMPION

*Champion: the rival, Hall of Fame*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Lances Room | (6, 9) | up | Start of the segment (the segment before saves here) | TEAM: Team play |
| **2** | Pokemon League Lances Room | (6, 9) | up | After putting the party back in order | WALK: ToChampion |

**Step 1, 2:** Pokemon League Lances Room (6, 9), facing up

![C10_04_CHAMPION step 1, 2](images/PokemonLeague_LancesRoom_6_9_up.png)

## C11_01_MASTER_BALL

*After the Hall of Fame: the Master Ball from the Silph Co. president*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Champions Room | (6, 19) | up | Start of the segment. *No save here*: the segment before goes on into this one | CUTSCENE: Oak checks the Pokedex |

**Step 1:** Pokemon League Champions Room (6, 19), facing up

![C11_01_MASTER_BALL step 1](images/PokemonLeague_ChampionsRoom_6_19_up.png)

## C11_02_ZAPDOS

*Zapdos in the Power Plant (Ultra Balls; the Master Ball is kept for the roaming legendary)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Saffron City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: SaffronToFuchsiaPC |
| **35** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyMaxRepels |
| **84** | Route 10 Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_OWNED: Zapdos in the table? |
| **96** | Power Plant | (5, 10) | down | After a save | HEAL_ITEMS: Heal with items after Zapdos |

**Step 1:** Saffron City Pokemon Center 1F (7, 4), facing up

![C11_02_ZAPDOS step 1](images/SaffronCity_PokemonCenter_1F_7_4_up.png)

**Step 35:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C11_02_ZAPDOS step 35](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 84:** Route 10 Pokemon Center 1F (7, 4), facing up

![C11_02_ZAPDOS step 84](images/Route10_PokemonCenter_1F_7_4_up.png)

**Step 96:** Power Plant (5, 10), facing down

![C11_02_ZAPDOS step 96](images/PowerPlant_5_10_down.png)

## C11_03_ARTICUNO

*Articuno in the Seafoam Islands: two boulders stop the current on B4F (Ultra Balls)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 10 Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Route10ToFuchsiaPC_ToTrainer |
| **43** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_OWNED: Articuno in the table? |
| **81** | Seafoam Islands B4F | (9, 3) | left | After a save | WALK: Articuno |
| **85** | Seafoam Islands B4F | (9, 3) | up | After a save | HEAL_ITEMS: Heal with items after Articuno |

**Step 1:** Route 10 Pokemon Center 1F (7, 4), facing up

![C11_03_ARTICUNO step 1](images/Route10_PokemonCenter_1F_7_4_up.png)

**Step 43:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C11_03_ARTICUNO step 43](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 81:** Seafoam Islands B4F (9, 3), facing left

![C11_03_ARTICUNO step 81](images/SeafoamIslands_B4F_9_3_left.png)

**Step 85:** Seafoam Islands B4F (9, 3), facing up

![C11_03_ARTICUNO step 85](images/SeafoamIslands_B4F_9_3_up.png)

## C12_01_ONE_ISLAND

*With Bill to One Island: Celio, the Tri-Pass*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToCinnabar_Walk |

**Step 1:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C12_01_ONE_ISLAND step 1](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C12_02_ROCK_SMASH

*Kindle Road to the Ember Spa: HM06 Rock Smash for Lapras*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | One Island Pokemon Center 1F | (5, 4) | up | Start of the segment (the segment before saves here) | WALK: RockSmashMan |

**Step 1:** One Island Pokemon Center 1F (5, 4), facing up

![C12_02_ROCK_SMASH step 1](images/OneIsland_PokemonCenter_1F_5_4_up.png)

## C12_03_TWO_ISLAND

*Two Island: Lostelle is missing*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | One Island Pokemon Center 1F | (5, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToTwoIsland |

**Step 1:** One Island Pokemon Center 1F (5, 4), facing up

![C12_03_TWO_ISLAND step 1](images/OneIsland_PokemonCenter_1F_5_4_up.png)

## C12_04_THREE_ISLAND

*Three Island: the bikers, Ultra Balls*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Two Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToThreeIsland |
| **15** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: BattleBikers |
| **21** | Three Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyMaxRepels |

**Step 1:** Two Island Pokemon Center 1F (7, 4), facing up

![C12_04_THREE_ISLAND step 1](images/TwoIsland_PokemonCenter_1F_7_4_up.png)

**Step 15, 21:** Three Island Pokemon Center 1F (7, 4), facing up

![C12_04_THREE_ISLAND step 15, 21](images/ThreeIsland_PokemonCenter_1F_7_4_up.png)

## C12_05_LOSTELLE

*Bond Bridge, Berry Forest: Lostelle; the Meteorite*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Three Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: Lostelle_ToRepel |

**Step 1:** Three Island Pokemon Center 1F (7, 4), facing up

![C12_05_LOSTELLE step 1](images/ThreeIsland_PokemonCenter_1F_7_4_up.png)

## C12_06_MOLTRES

*Mt. Ember: Moltres at the summit (weakened, Ultra Balls)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Two Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToOneIsland |
| **62** | Mt Ember Summit | (9, 7) | up | After a save | WALK: Moltres |
| **66** | Mt Ember Summit | (9, 7) | up | After a save | RESET: Reload after Moltres |

**Step 1:** Two Island Pokemon Center 1F (7, 4), facing up

![C12_06_MOLTRES step 1](images/TwoIsland_PokemonCenter_1F_7_4_up.png)

**Step 62, 66:** Mt Ember Summit (9, 7), facing up

![C12_06_MOLTRES step 62, 66](images/MtEmber_Summit_9_7_up.png)

## C12_07_BACK_TO_KANTO

*Back to Kanto with Bill*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | One Island Pokemon Center 1F | (5, 4) | up | Start of the segment (the segment before saves here) | WALK: BillLeaves |

**Step 1:** One Island Pokemon Center 1F (5, 4), facing up

![C12_07_BACK_TO_KANTO step 1](images/OneIsland_PokemonCenter_1F_5_4_up.png)

## C13_01_ELITE_FOUR

*HM02 from the Route 16 house, FLY for ZAPDOS, then the Elite Four again (prize money for Poke Balls)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | SKIP_IF_FLY: Knows FLY? |
| **52** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: ToIndigoPlateau_Out |
| **57** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **62** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **63** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **71** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **79** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **87** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |

**Step 1, 52:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C13_01_ELITE_FOUR step 1, 52](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

**Step 57:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C13_01_ELITE_FOUR step 57](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 62, 63:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C13_01_ELITE_FOUR step 62, 63](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 71:** Pokemon League Loreleis Room (6, 6), facing up

![C13_01_ELITE_FOUR step 71](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 79:** Pokemon League Brunos Room (6, 6), facing up

![C13_01_ELITE_FOUR step 79](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 87:** Pokemon League Agathas Room (6, 6), facing up

![C13_01_ELITE_FOUR step 87](images/PokemonLeague_AgathasRoom_6_6_up.png)

## C13_01_CHAMPION

*Champion again, Hall of Fame*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Lances Room | (6, 9) | up | Start of the segment (the segment before saves here) | TEAM: Team play |
| **2** | Pokemon League Lances Room | (6, 9) | up | After putting the party back in order | WALK: ToChampion |

**Step 1, 2:** Pokemon League Lances Room (6, 9), facing up

![C13_01_CHAMPION step 1, 2](images/PokemonLeague_LancesRoom_6_9_up.png)

## C13_01_OAK

*Oak's POKeDEX rating (not 60 species yet)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Champions Room | (6, 19) | up | Start of the segment. *No save here*: the segment before goes on into this one | CUTSCENE: Oak: not 60 species yet |

**Step 1:** Pokemon League Champions Room (6, 19), facing up

![C13_01_OAK step 1](images/PokemonLeague_ChampionsRoom_6_19_up.png)

## C13_01_MOLTRES

*Moltres, if it was left on Mt. Ember (Great Balls from the prize money)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town | (6, 8) | down | Start of the segment (the segment before saves here) | SKIP_UNLESS_LEFT: Moltres left? |
| **6** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyMaxRepels |
| **21** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToOneIsland |
| **35** | One Island Pokemon Center 1F | (5, 4) | up | After a save | WALK: ToMtEmber |
| **88** | Mt Ember Summit | (9, 7) | up | After a save | WALK: Moltres |
| **92** | Mt Ember Summit | (9, 7) | up | After a save | RESET: Reload after Moltres |
| **115** | One Island Pokemon Center 1F | (5, 4) | up | After a save | WALK: MoltresFerryHome |

**Step 1:** Pallet Town (6, 8), facing down

![C13_01_MOLTRES step 1](images/PalletTown_6_8_down.png)

**Step 6:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C13_01_MOLTRES step 6](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 21:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C13_01_MOLTRES step 21](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 35, 115:** One Island Pokemon Center 1F (5, 4), facing up

![C13_01_MOLTRES step 35, 115](images/OneIsland_PokemonCenter_1F_5_4_up.png)

**Step 88, 92:** Mt Ember Summit (9, 7), facing up

![C13_01_MOLTRES step 88, 92](images/MtEmber_Summit_9_7_up.png)

## C13_02_ELITE_FOUR

*Elite Four again: Lorelei, Bruno, Agatha, Lance (more prize money)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town | (6, 8) | down | Start of the segment (the segment before saves here) | FLY: ToIndigoPlateau_Fly |
| **5** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **10** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **11** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **19** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **27** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **35** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |

**Step 1:** Pallet Town (6, 8), facing down

![C13_02_ELITE_FOUR step 1](images/PalletTown_6_8_down.png)

**Step 5:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C13_02_ELITE_FOUR step 5](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 10, 11:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C13_02_ELITE_FOUR step 10, 11](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 19:** Pokemon League Loreleis Room (6, 6), facing up

![C13_02_ELITE_FOUR step 19](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 27:** Pokemon League Brunos Room (6, 6), facing up

![C13_02_ELITE_FOUR step 27](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 35:** Pokemon League Agathas Room (6, 6), facing up

![C13_02_ELITE_FOUR step 35](images/PokemonLeague_AgathasRoom_6_6_up.png)

## C13_02_CHAMPION

*Champion again, Hall of Fame*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Lances Room | (6, 9) | up | Start of the segment (the segment before saves here) | TEAM: Team play |
| **2** | Pokemon League Lances Room | (6, 9) | up | After putting the party back in order | WALK: ToChampion |

**Step 1, 2:** Pokemon League Lances Room (6, 9), facing up

![C13_02_CHAMPION step 1, 2](images/PokemonLeague_LancesRoom_6_9_up.png)

## C13_02_OAK

*Oak's POKeDEX rating (not 60 species yet)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Champions Room | (6, 19) | up | Start of the segment. *No save here*: the segment before goes on into this one | CUTSCENE: Oak: not 60 species yet |

**Step 1:** Pokemon League Champions Room (6, 19), facing up

![C13_02_OAK step 1](images/PokemonLeague_ChampionsRoom_6_19_up.png)

## C13_03_ELITE_FOUR

*Elite Four again: Lorelei, Bruno, Agatha, Lance (prize money once more)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town | (6, 8) | down | Start of the segment (the segment before saves here) | FLY: ToIndigoPlateau_Fly |
| **5** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **10** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **11** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **19** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **27** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **35** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |

**Step 1:** Pallet Town (6, 8), facing down

![C13_03_ELITE_FOUR step 1](images/PalletTown_6_8_down.png)

**Step 5:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C13_03_ELITE_FOUR step 5](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 10, 11:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C13_03_ELITE_FOUR step 10, 11](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 19:** Pokemon League Loreleis Room (6, 6), facing up

![C13_03_ELITE_FOUR step 19](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 27:** Pokemon League Brunos Room (6, 6), facing up

![C13_03_ELITE_FOUR step 27](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 35:** Pokemon League Agathas Room (6, 6), facing up

![C13_03_ELITE_FOUR step 35](images/PokemonLeague_AgathasRoom_6_6_up.png)

## C13_03_CHAMPION

*Champion again, Hall of Fame*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Lances Room | (6, 9) | up | Start of the segment (the segment before saves here) | TEAM: Team play |
| **2** | Pokemon League Lances Room | (6, 9) | up | After putting the party back in order | WALK: ToChampion |

**Step 1, 2:** Pokemon League Lances Room (6, 9), facing up

![C13_03_CHAMPION step 1, 2](images/PokemonLeague_LancesRoom_6_9_up.png)

## C13_03_OAK

*Oak's POKeDEX rating (not 60 species yet)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Champions Room | (6, 19) | up | Start of the segment. *No save here*: the segment before goes on into this one | CUTSCENE: Oak: not 60 species yet |

**Step 1:** Pokemon League Champions Room (6, 19), facing up

![C13_03_OAK step 1](images/PokemonLeague_ChampionsRoom_6_19_up.png)

## C14_01_VIRIDIAN_FOREST

*POKeDEX: Poke Balls in Viridian City, Viridian Forest*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town | (6, 8) | down | Start of the segment (the segment before saves here) | FLY: ToViridianPC_Fly |
| **5** | Viridian City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyPokeBalls |

**Step 1:** Pallet Town (6, 8), facing down

![C14_01_VIRIDIAN_FOREST step 1](images/PalletTown_6_8_down.png)

**Step 5:** Viridian City Pokemon Center 1F (7, 4), facing up

![C14_01_VIRIDIAN_FOREST step 5](images/ViridianCity_PokemonCenter_1F_7_4_up.png)

## C14_02_ROUTE3_MT_MOON

*POKeDEX: more Poke Balls in Pewter City, Route 3, a Magikarp, Mt. Moon*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pewter City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: BuyEscapeRopes |
| **15** | Route 4 Pokemon Center 1F | (7, 4) | up | After a save | WALK: MagikarpSalesman |

**Step 1:** Pewter City Pokemon Center 1F (7, 4), facing up

![C14_02_ROUTE3_MT_MOON step 1](images/PewterCity_PokemonCenter_1F_7_4_up.png)

**Step 15:** Route 4 Pokemon Center 1F (7, 4), facing up

![C14_02_ROUTE3_MT_MOON step 15](images/Route4_PokemonCenter_1F_7_4_up.png)

## C14_03_POKEMON_TOWER

*POKeDEX: Pokemon Tower*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 4 Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToLavenderPC_Out |
| **6** | Lavender Town Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: DexPokemonTower_ToGrass |

**Step 1:** Route 4 Pokemon Center 1F (7, 4), facing up

![C14_03_POKEMON_TOWER step 1](images/Route4_PokemonCenter_1F_7_4_up.png)

**Step 6:** Lavender Town Pokemon Center 1F (7, 4), facing up

![C14_03_POKEMON_TOWER step 6](images/LavenderTown_PokemonCenter_1F_7_4_up.png)

## C14_04_POWER_PLANT

*POKeDEX: Power Plant*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Lavender Town Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToRoute10PC_Out |
| **6** | Route 10 Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: DexPowerPlant_ToGrass |

**Step 1:** Lavender Town Pokemon Center 1F (7, 4), facing up

![C14_04_POWER_PLANT step 1](images/LavenderTown_PokemonCenter_1F_7_4_up.png)

**Step 6:** Route 10 Pokemon Center 1F (7, 4), facing up

![C14_04_POWER_PLANT step 6](images/Route10_PokemonCenter_1F_7_4_up.png)

## C14_05_SAFARI_ZONE

*POKeDEX: two Safari Games (center, east)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 10 Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToFuchsiaPC_Out |
| **7** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | WALK: DexSafariCenter_Desk |
| **26** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | WALK: DexSafariEast_Desk |

**Step 1:** Route 10 Pokemon Center 1F (7, 4), facing up

![C14_05_SAFARI_ZONE step 1](images/Route10_PokemonCenter_1F_7_4_up.png)

**Step 7, 26:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C14_05_SAFARI_ZONE step 7, 26](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C14_06_SEAFOAM

*POKeDEX: Seafoam Islands*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: DexSeafoam_ToGrass |

**Step 1:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C14_06_SEAFOAM step 1](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C14_07_MANSION

*POKeDEX: Pokemon Mansion*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToCinnabarPC_Out |
| **6** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: DexMansion_ToGrass |

**Step 1:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C14_07_MANSION step 1](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 6:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C14_07_MANSION step 6](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

## C14_08_ROUTE11_DIGLETT

*POKeDEX: Poke Balls in Vermilion City, Route 11, Diglett's Cave*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToVermilionPC_Out |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyPokeBalls |

**Step 1:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C14_08_ROUTE11_DIGLETT step 1](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

**Step 6:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C14_08_ROUTE11_DIGLETT step 6](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

## C14_09_VICTORY_ROAD

*POKeDEX: Victory Road*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToIndigoPC_Out |
| **6** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: DexVictoryRoad_ToGrass |

**Step 1:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C14_09_VICTORY_ROAD step 1](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 6:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C14_09_VICTORY_ROAD step 6](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C14_10_KINDLE_ROAD

*POKeDEX: Poke Balls, the ferry to One Island, Kindle Road*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Start of the segment (the segment before saves here) | WALK: ToVermilionPC_Out |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyPokeBalls |

**Step 1:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C14_10_KINDLE_ROAD step 1](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 6:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C14_10_KINDLE_ROAD step 6](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

## C14_11_BOND_BRIDGE

*POKeDEX: Three Island, Bond Bridge (Berry Forest if still short)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | One Island Pokemon Center 1F | (5, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToThreeIsland |
| **13** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_DEX: Enough species? |
| **21** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_DEX: Enough species? |
| **42** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |

**Step 1:** One Island Pokemon Center 1F (5, 4), facing up

![C14_11_BOND_BRIDGE step 1](images/OneIsland_PokemonCenter_1F_5_4_up.png)

**Step 13, 21, 42:** Three Island Pokemon Center 1F (7, 4), facing up

![C14_11_BOND_BRIDGE step 13, 21, 42](images/ThreeIsland_PokemonCenter_1F_7_4_up.png)

## C15_01_ENOUGH

*60 species? To the Indigo Plateau*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | SKIP_IF_DEX: 60 species caught |

**Step 1:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C15_01_ENOUGH step 1](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

## C15_02_ELITE_FOUR

*Elite Four again: Lorelei, Bruno, Agatha, Lance (for the National POKeDEX)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Start of the segment (the segment before saves here) | HEAL: Heal at IndigoPlateau_PokemonCenter_1F |
| **2** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **7** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **8** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **16** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **24** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **32** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |

**Step 1, 2:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C15_02_ELITE_FOUR step 1, 2](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 7, 8:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C15_02_ELITE_FOUR step 7, 8](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 16:** Pokemon League Loreleis Room (6, 6), facing up

![C15_02_ELITE_FOUR step 16](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 24:** Pokemon League Brunos Room (6, 6), facing up

![C15_02_ELITE_FOUR step 24](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 32:** Pokemon League Agathas Room (6, 6), facing up

![C15_02_ELITE_FOUR step 32](images/PokemonLeague_AgathasRoom_6_6_up.png)

## C15_02_CHAMPION

*Champion again, Hall of Fame*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Lances Room | (6, 9) | up | Start of the segment (the segment before saves here) | TEAM: Team play |
| **2** | Pokemon League Lances Room | (6, 9) | up | After putting the party back in order | WALK: ToChampion |

**Step 1, 2:** Pokemon League Lances Room (6, 9), facing up

![C15_02_CHAMPION step 1, 2](images/PokemonLeague_LancesRoom_6_9_up.png)

## C15_03_NATIONAL_DEX

*Oak: 60 species, the National POKeDEX*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pokemon League Champions Room | (6, 19) | up | Start of the segment. *No save here*: the segment before goes on into this one | CUTSCENE: Oak: the National POKeDEX |

**Step 1:** Pokemon League Champions Room (6, 19), facing up

![C15_03_NATIONAL_DEX step 1](images/PokemonLeague_ChampionsRoom_6_19_up.png)

## C15_04_EXP_SHARE

*The EXP. SHARE from Oak's aide on Route 15 (50 species caught)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pallet Town Professor Oaks Lab | (6, 4) | up | Start of the segment (the segment before saves here) | WALK: LabToFuchsiaPC_Out |
| **7** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | WALK: BuyMaxRepels |

**Step 1:** Pallet Town Professor Oaks Lab (6, 4), facing up

![C15_04_EXP_SHARE step 1](images/PalletTown_ProfessorOaksLab_6_4_up.png)

**Step 7:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C15_04_EXP_SHARE step 7](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C16_01_CELIO_RUBY

*One Island: Celio asks for the Ruby (a gem of the Sevii Islands)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: LabToVermilionPC_Out |
| **7** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToOneIsland |
| **20** | One Island Pokemon Center 1F | (5, 4) | up | After healing (with "Save after healing" on) | WALK: CelioRuby |

**Step 1:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C16_01_CELIO_RUBY step 1](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 7:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C16_01_CELIO_RUBY step 7](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 20:** One Island Pokemon Center 1F (5, 4), facing up

![C16_01_CELIO_RUBY step 20](images/OneIsland_PokemonCenter_1F_5_4_up.png)

## C16_02_RUBY_PATH

*Mt. Ember: the Rockets' password, the Ruby Path, the Ruby*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | One Island Pokemon Center 1F | (5, 4) | up | Start of the segment (the segment before saves here) | WALK: RocketPassword |
| **23** | Mt Ember Exterior | (42, 41) | up | After a save | WALK: ToRubyPathB2F_ToRepel |

**Step 1:** One Island Pokemon Center 1F (5, 4), facing up

![C16_02_RUBY_PATH step 1](images/OneIsland_PokemonCenter_1F_5_4_up.png)

**Step 23:** Mt Ember Exterior (42, 41), facing up

![C16_02_RUBY_PATH step 23](images/MtEmber_Exterior_42_41_up.png)

## C16_03_RAINBOW_PASS

*Celio: the Ruby in the machine, the Rainbow Pass; the Sapphire next*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | One Island Pokemon Center 1F | (5, 4) | up | Start of the segment (the segment before saves here) | WALK: CelioGiveRuby |

**Step 1:** One Island Pokemon Center 1F (5, 4), facing up

![C16_03_RAINBOW_PASS step 1](images/OneIsland_PokemonCenter_1F_5_4_up.png)

## C17_01_ICEFALL_CAVE

*Four Island, Icefall Cave: thin ice, HM07 Waterfall*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | One Island Pokemon Center 1F | (5, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToFourIsland |
| **18** | Four Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToThinIce |

**Step 1:** One Island Pokemon Center 1F (5, 4), facing up

![C17_01_ICEFALL_CAVE step 1](images/OneIsland_PokemonCenter_1F_5_4_up.png)

**Step 18:** Four Island Pokemon Center 1F (7, 4), facing up

![C17_01_ICEFALL_CAVE step 18](images/FourIsland_PokemonCenter_1F_7_4_up.png)

## C17_02_LORELEI

*Icefall Cave: up the waterfall, Lorelei and the poachers*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Four Island Icefall Cave 1F | (13, 16) | left | Start of the segment (the segment before saves here) | WALK: LoreleiScene |

**Step 1:** Four Island Icefall Cave 1F (13, 16), facing left

![C17_02_LORELEI step 1](images/FourIsland_IcefallCave_1F_13_16_left.png)

## C17_03_DOTTED_HOLE

*Six Island: Ruin Valley, the Dotted Hole, the Sapphire (Gideon takes it)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Four Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToSixIsland |
| **16** | Six Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToDottedHoleDoor |

**Step 1:** Four Island Pokemon Center 1F (7, 4), facing up

![C17_03_DOTTED_HOLE step 1](images/FourIsland_PokemonCenter_1F_7_4_up.png)

**Step 16:** Six Island Pokemon Center 1F (7, 4), facing up

![C17_03_DOTTED_HOLE step 16](images/SixIsland_PokemonCenter_1F_7_4_up.png)

## C17_04_ROCKET_WAREHOUSE

*Five Island: the Rocket Warehouse, Gideon, the Sapphire back*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Six Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToFiveIsland |
| **15** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: WarehouseDoor_ToTrainer |

**Step 1:** Six Island Pokemon Center 1F (7, 4), facing up

![C17_04_ROCKET_WAREHOUSE step 1](images/SixIsland_PokemonCenter_1F_7_4_up.png)

**Step 15:** Five Island Pokemon Center 1F (7, 4), facing up

![C17_04_ROCKET_WAREHOUSE step 15](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

## C17_05_NETWORK_MACHINE

*One Island: the Sapphire for Celio; the roaming legendary is out*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Five Island Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToOneIsland |
| **12** | One Island Pokemon Center 1F | (5, 4) | up | After healing (with "Save after healing" on) | WALK: CelioSapphire |

**Step 1:** Five Island Pokemon Center 1F (7, 4), facing up

![C17_05_NETWORK_MACHINE step 1](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

**Step 12:** One Island Pokemon Center 1F (5, 4), facing up

![C17_05_NETWORK_MACHINE step 12](images/OneIsland_PokemonCenter_1F_5_4_up.png)

## C18_01_SUICUNE

*The roaming Suicune: Route 10, the MASTER BALL*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | One Island Pokemon Center 1F | (5, 4) | up | Start of the segment (the segment before saves here) | WALK: FerryToVermilion |
| **12** | Route 10 Pokemon Center 1F | (7, 4) | up | After a save | WALK: RoamingLegendary_ToGrass |

**Step 1:** One Island Pokemon Center 1F (5, 4), facing up

![C18_01_SUICUNE step 1](images/OneIsland_PokemonCenter_1F_5_4_up.png)

**Step 12:** Route 10 Pokemon Center 1F (7, 4), facing up

![C18_01_SUICUNE step 12](images/Route10_PokemonCenter_1F_7_4_up.png)

## C19_01_MEWTWO

*Mewtwo in Cerulean Cave (weakened, Ultra Balls)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 10 Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: ToFuchsiaPC_Out |
| **6** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyMaxRepels |
| **21** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToMewtwo_ToRepel |
| **42** | Cerulean Cave B1F | (7, 13) | up | After a save | WALK: Mewtwo |
| **46** | Cerulean Cave B1F | (7, 13) | up | After a save | HEAL_ITEMS: Heal with items after Mewtwo |

**Step 1:** Route 10 Pokemon Center 1F (7, 4), facing up

![C19_01_MEWTWO step 1](images/Route10_PokemonCenter_1F_7_4_up.png)

**Step 6:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C19_01_MEWTWO step 6](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 21:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C19_01_MEWTWO step 21](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

**Step 42, 46:** Cerulean Cave B1F (7, 13), facing up

![C19_01_MEWTWO step 42, 46](images/CeruleanCave_B1F_7_13_up.png)

## C20_01_START

*POKeDEX collection: out of the Cerulean City Pokemon Center*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City Pokemon Center 1F | (7, 4) | up | Start of the segment (the segment before saves here) | WALK: C20_01_Out |

**Step 1:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C20_01_START step 1](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C20_01B_MONEY

*POKeDEX collection: prize money (the VS SEEKER, Lady Gillian on Five Island), POKe BALLs*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City | (22, 20) | down | Start of the segment. *No save here*: the segment before goes on into this one | FLY: C20_01B_MONEY_Fly_Fly |
| **5** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: VsSeekerWoman |
| **25** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian_ToShore |
| **45** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: GillianAgain_ToShore |
| **65** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **85** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_01B_MONEY_Out |

**Step 1:** Cerulean City (22, 20), facing down

![C20_01B_MONEY step 1](images/CeruleanCity_22_20_down.png)

**Step 5, 85:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_01B_MONEY step 5, 85](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 25, 45, 65:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_01B_MONEY step 25, 45, 65](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

## C20_02_CERULEAN

*POKeDEX collection: Route 24, Route 4, Cerulean Cave*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Cerulean City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectRoute24? |
| **14** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute24_Visit2? |
| **22** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute4? |
| **30** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute4_Visit2? |
| **38** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectCeruleanCaveB1F? |
| **66** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectCeruleanCaveB1F_Visit2? |
| **93** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectCeruleanCaveB1F_Visit3? |
| **118** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectCeruleanCave1F? |
| **131** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectCeruleanCave1F_Visit2? |
| **144** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_02_CERULEAN_Out |

**Step 1:** Vermilion City (15, 7), facing down

![C20_02_CERULEAN step 1](images/VermilionCity_15_7_down.png)

**Step 6, 14, 22, 30, 38, 66, 93, 118, 131, 144:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C20_02_CERULEAN step 6, 14, 22, 30, 38, 66, 93, 118, 131, 144](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C20_03_MT_MOON

*POKeDEX collection: Mt. Moon, Route 3*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City | (22, 20) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Route 4 Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectMtMoon? |
| **20** | Route 4 Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectMtMoon_Visit2? |
| **34** | Route 4 Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute3? |
| **42** | Route 4 Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute3_Visit2? |
| **50** | Route 4 Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_03_MT_MOON_Out |

**Step 1:** Cerulean City (22, 20), facing down

![C20_03_MT_MOON step 1](images/CeruleanCity_22_20_down.png)

**Step 6, 20, 34, 42, 50:** Route 4 Pokemon Center 1F (7, 4), facing up

![C20_03_MT_MOON step 6, 20, 34, 42, 50](images/Route4_PokemonCenter_1F_7_4_up.png)

## C20_04_VIRIDIAN

*POKeDEX collection: Viridian Forest, Route 22, Route 23*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 4 | (12, 6) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Viridian City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectViridianForest? |
| **17** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectViridianForest_Visit2? |
| **28** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute22? |
| **36** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute22_Visit2? |
| **44** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute23? |
| **64** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute23_Visit2? |
| **84** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_04_VIRIDIAN_Out |

**Step 1:** Route 4 (12, 6), facing down

![C20_04_VIRIDIAN step 1](images/Route4_12_6_down.png)

**Step 6, 17, 28, 36, 44, 64, 84:** Viridian City Pokemon Center 1F (7, 4), facing up

![C20_04_VIRIDIAN step 6, 17, 28, 36, 44, 64, 84](images/ViridianCity_PokemonCenter_1F_7_4_up.png)

## C20_05_VICTORY_ROAD

*POKeDEX collection: Victory Road*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectVictoryRoad? |
| **16** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After a save | SKIP_IF_COLLECTED: CollectVictoryRoad_Visit2? |
| **26** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After a save | WALK: C20_05_VICTORY_ROAD_Out |

**Step 1:** Viridian City (26, 27), facing down

![C20_05_VICTORY_ROAD step 1](images/ViridianCity_26_27_down.png)

**Step 6, 16, 26:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_05_VICTORY_ROAD step 6, 16, 26](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_06_ROUTE10

*POKeDEX collection: Power Plant, Rock Tunnel*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Route 10 Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectPowerPlant? |
| **20** | Route 10 Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectPowerPlant_Visit2? |
| **34** | Route 10 Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRockTunnel? |
| **50** | Route 10 Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRockTunnel_Visit2? |
| **66** | Route 10 Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_06_ROUTE10_Out |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_06_ROUTE10 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 6, 20, 34, 50, 66:** Route 10 Pokemon Center 1F (7, 4), facing up

![C20_06_ROUTE10 step 6, 20, 34, 50, 66](images/Route10_PokemonCenter_1F_7_4_up.png)

## C20_07_LAVENDER

*POKeDEX collection: Pokemon Tower, Route 8, Route 12*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 10 | (13, 21) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Lavender Town Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectPokemonTower? |
| **28** | Lavender Town Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectPokemonTower_Visit2? |
| **50** | Lavender Town Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute8? |
| **61** | Lavender Town Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute8_Visit2? |
| **72** | Lavender Town Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute12? |
| **104** | Lavender Town Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute12_Visit2? |
| **136** | Lavender Town Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_07_LAVENDER_Out |

**Step 1:** Route 10 (13, 21), facing down

![C20_07_LAVENDER step 1](images/Route10_13_21_down.png)

**Step 6, 28, 50, 61, 72, 104, 136:** Lavender Town Pokemon Center 1F (7, 4), facing up

![C20_07_LAVENDER step 6, 28, 50, 61, 72, 104, 136](images/LavenderTown_PokemonCenter_1F_7_4_up.png)

## C20_08_CELADON

*POKeDEX collection: Route 16*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Lavender Town | (6, 6) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Celadon City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectRoute16? |
| **17** | Celadon City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute16_Visit2? |
| **28** | Celadon City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_08_CELADON_Out |

**Step 1:** Lavender Town (6, 6), facing down

![C20_08_CELADON step 1](images/LavenderTown_6_6_down.png)

**Step 6, 17, 28:** Celadon City Pokemon Center 1F (7, 4), facing up

![C20_08_CELADON step 6, 17, 28](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

## C20_09_FUCHSIA

*POKeDEX collection: Safari Zone, Routes 14, 15, 18, Seafoam Islands*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Celadon City | (48, 12) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectSafariCenter? |
| **26** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSafariEast? |
| **47** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSafariNorth? |
| **74** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSafariWest? |
| **98** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSafariCenter2? |
| **118** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSafariEast2? |
| **139** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSafariNorth2? |
| **166** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSafariWest2? |
| **190** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute14? |
| **204** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute14_Visit2? |
| **218** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute15? |
| **229** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute15_Visit2? |
| **240** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute18? |
| **248** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute18_Visit2? |
| **256** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSeafoam? |
| **276** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSeafoam_Visit2? |
| **296** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_09_FUCHSIA_Out |

**Step 1:** Celadon City (48, 12), facing down

![C20_09_FUCHSIA step 1](images/CeladonCity_48_12_down.png)

**Step 6, 26, 47, 74, 98, 118, 139, 166, 190, 204, 218, 229, 240, 248, 256, 276, 296:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C20_09_FUCHSIA step 6, 26, 47, 74, 98, 118, 139, 166, 190, 204, 218, 229, 240, 248, 256, 276, 296](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C20_10_CINNABAR

*POKeDEX collection: Pokemon Mansion, Route 21*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City | (25, 32) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectMansion? |
| **16** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectMansion_Visit2? |
| **26** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute21? |
| **50** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute21_Visit2? |
| **74** | Cinnabar Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_10_CINNABAR_Out |

**Step 1:** Fuchsia City (25, 32), facing down

![C20_10_CINNABAR step 1](images/FuchsiaCity_25_32_down.png)

**Step 6, 16, 26, 50, 74:** Cinnabar Island Pokemon Center 1F (7, 4), facing up

![C20_10_CINNABAR step 6, 16, 26, 50, 74](images/CinnabarIsland_PokemonCenter_1F_7_4_up.png)

## C20_11_VERMILION_SEVII

*POKeDEX collection: Route 11, Diglett's Cave, Route 6, the Sevii Islands*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island | (14, 12) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectRoute11? |
| **14** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute11_Visit2? |
| **22** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectDiglettsCave? |
| **34** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectDiglettsCave_Visit2? |
| **46** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute6? |
| **54** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRoute6_Visit2? |
| **62** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: The Sevii Islands? |
| **75** | One Island Pokemon Center 1F | (5, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectKindleRoad? |
| **89** | One Island Pokemon Center 1F | (5, 4) | up | After a save | SKIP_IF_COLLECTED: CollectKindleRoad_Visit2? |
| **103** | One Island Pokemon Center 1F | (5, 4) | up | After a save | SKIP_IF_COLLECTED: CollectTreasureBeach? |
| **117** | One Island Pokemon Center 1F | (5, 4) | up | After a save | SKIP_IF_COLLECTED: CollectTreasureBeach_Visit2? |
| **131** | One Island Pokemon Center 1F | (5, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRubyPath? |
| **166** | One Island Pokemon Center 1F | (5, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRubyPath_Visit2? |
| **201** | One Island Pokemon Center 1F | (5, 4) | up | After a save | WALK: OneIsland_ToHarbor |
| **214** | Two Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectCapeBrink? |
| **222** | Two Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectCapeBrink_Visit2? |
| **230** | Two Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: TwoIsland_ToHarbor |
| **243** | Three Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectBondBridge? |
| **251** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectBondBridge_Visit2? |
| **259** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectBerryForest? |
| **278** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectBerryForest_Visit2? |
| **297** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: ThreeIsland_ToHarbor |
| **310** | Four Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectIcefallCave? |
| **334** | Four Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectIcefallCave_Visit2? |
| **358** | Four Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FourIsland_ToHarbor |
| **372** | Five Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectFiveIsleMeadow? |
| **380** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectFiveIsleMeadow_Visit2? |
| **388** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectLostCave? |
| **426** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectLostCave_Visit2? |
| **464** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FiveIsland_ToHarbor |
| **479** | Six Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectRuinValley? |
| **499** | Six Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectRuinValley_Visit2? |
| **519** | Six Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectPatternBush? |
| **535** | Six Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectPatternBush_Visit2? |
| **551** | Six Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectWaterPath? |
| **559** | Six Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectWaterPath_Visit2? |
| **567** | Six Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: SixIsland_ToHarbor |
| **582** | Seven Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: CollectCanyonEntrance? |
| **590** | Seven Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectCanyonEntrance_Visit2? |
| **598** | Seven Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSevaultCanyon? |
| **606** | Seven Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectSevaultCanyon_Visit2? |
| **614** | Seven Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: SevenIsland_ToHarbor |
| **628** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_11_VERMILION_SEVII_Out |

**Step 1:** Cinnabar Island (14, 12), facing down

![C20_11_VERMILION_SEVII step 1](images/CinnabarIsland_14_12_down.png)

**Step 6, 14, 22, 34, 46, 54, 62, 628:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_11_VERMILION_SEVII step 6, 14, 22, 34, 46, 54, 62, 628](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 75, 89, 103, 117, 131, 166, 201:** One Island Pokemon Center 1F (5, 4), facing up

![C20_11_VERMILION_SEVII step 75, 89, 103, 117, 131, 166, 201](images/OneIsland_PokemonCenter_1F_5_4_up.png)

**Step 214, 222, 230:** Two Island Pokemon Center 1F (7, 4), facing up

![C20_11_VERMILION_SEVII step 214, 222, 230](images/TwoIsland_PokemonCenter_1F_7_4_up.png)

**Step 243, 251, 259, 278, 297:** Three Island Pokemon Center 1F (7, 4), facing up

![C20_11_VERMILION_SEVII step 243, 251, 259, 278, 297](images/ThreeIsland_PokemonCenter_1F_7_4_up.png)

**Step 310, 334, 358:** Four Island Pokemon Center 1F (7, 4), facing up

![C20_11_VERMILION_SEVII step 310, 334, 358](images/FourIsland_PokemonCenter_1F_7_4_up.png)

**Step 372, 380, 388, 426, 464:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_11_VERMILION_SEVII step 372, 380, 388, 426, 464](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

**Step 479, 499, 519, 535, 551, 559, 567:** Six Island Pokemon Center 1F (7, 4), facing up

![C20_11_VERMILION_SEVII step 479, 499, 519, 535, 551, 559, 567](images/SixIsland_PokemonCenter_1F_7_4_up.png)

**Step 582, 590, 598, 606, 614:** Seven Island Pokemon Center 1F (7, 4), facing up

![C20_11_VERMILION_SEVII step 582, 590, 598, 606, 614](images/SevenIsland_PokemonCenter_1F_7_4_up.png)

## C20_12_GOOD_ROD

*POKeDEX collection: the GOOD ROD (Fuchsia City)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to fish for with the GOOD ROD? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_12_GOOD_ROD step 1](images/VermilionCity_15_7_down.png)

## C20_13_SUPER_ROD

*POKeDEX collection: the SUPER ROD (Route 12)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City | (39, 28) | up | Start of the segment (the segment before saves here) | SKIP_IF_COLLECTED: Anything to fish for with the SUPER ROD? |

**Step 1:** Fuchsia City (39, 28), facing up

![C20_13_SUPER_ROD step 1](images/FuchsiaCity_39_28_up.png)

## C20_14_FISH_VIRIDIAN

*POKeDEX collection: fishing in Viridian City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 12 | (12, 87) | down | Start of the segment (the segment before saves here) | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Viridian City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: FishViridian? |
| **14** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishViridian_Visit2? |
| **22** | Viridian City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_14_FISH_VIRIDIAN_Out |

**Step 1:** Route 12 (12, 87), facing down

![C20_14_FISH_VIRIDIAN step 1](images/Route12_12_87_down.png)

**Step 6, 14, 22:** Viridian City Pokemon Center 1F (7, 4), facing up

![C20_14_FISH_VIRIDIAN step 6, 14, 22](images/ViridianCity_PokemonCenter_1F_7_4_up.png)

## C20_15_FISH_VERMILION

*POKeDEX collection: fishing in Vermilion City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: FishVermilionGoodRod? |
| **14** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishVermilionGoodRod_Visit2? |
| **22** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishVermilion? |
| **30** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishVermilion_Visit2? |
| **38** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_15_FISH_VERMILION_Out |

**Step 1:** Viridian City (26, 27), facing down

![C20_15_FISH_VERMILION step 1](images/ViridianCity_26_27_down.png)

**Step 6, 14, 22, 30, 38:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_15_FISH_VERMILION step 6, 14, 22, 30, 38](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

## C20_16_FISH_FUCHSIA

*POKeDEX collection: fishing in Fuchsia City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: FishFuchsia? |
| **18** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishFuchsia_Visit2? |
| **30** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_16_FISH_FUCHSIA_Out |

**Step 1:** Vermilion City (15, 7), facing down

![C20_16_FISH_FUCHSIA step 1](images/VermilionCity_15_7_down.png)

**Step 6, 18, 30:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C20_16_FISH_FUCHSIA step 6, 18, 30](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C20_16B_SAFARI_FISH

*POKeDEX collection: Super Rod fishing in the Safari Zone (DRATINI)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City | (25, 32) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: FishSafariCenter? |
| **26** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishSafariCenter_Visit2? |
| **46** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishSafariCenter_Visit3? |
| **66** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_16B_SAFARI_FISH_Out |

**Step 1:** Fuchsia City (25, 32), facing down

![C20_16B_SAFARI_FISH step 1](images/FuchsiaCity_25_32_down.png)

**Step 6, 26, 46, 66:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C20_16B_SAFARI_FISH step 6, 26, 46, 66](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

## C20_17_FIVE_ISLAND_WATER

*POKeDEX collection: fishing and surfing on Five Island*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City | (25, 32) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: Five Island's water? |
| **25** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishFiveIsleMeadow? |
| **33** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishFiveIsleMeadow_Visit2? |
| **41** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishFiveIsland? |
| **49** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: FishFiveIsland_Visit2? |
| **57** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: SurfFiveIsland? |
| **72** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: SurfFiveIsland_Visit2? |
| **87** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **100** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_17_FIVE_ISLAND_WATER_Out |

**Step 1:** Fuchsia City (25, 32), facing down

![C20_17_FIVE_ISLAND_WATER step 1](images/FuchsiaCity_25_32_down.png)

**Step 6, 100:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_17_FIVE_ISLAND_WATER step 6, 100](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 25, 33, 41, 49, 57, 72, 87:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_17_FIVE_ISLAND_WATER step 25, 33, 41, 49, 57, 72, 87](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

## C20_18_CAVE_ROCKS

*POKeDEX collection: Rock Smash in Cerulean Cave*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Cerulean City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: SmashCeruleanCave? |
| **52** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: SmashCeruleanCave_Visit2? |
| **98** | Cerulean City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_18_CAVE_ROCKS_Out |

**Step 1:** Vermilion City (15, 7), facing down

![C20_18_CAVE_ROCKS step 1](images/VermilionCity_15_7_down.png)

**Step 6, 52, 98:** Cerulean City Pokemon Center 1F (7, 4), facing up

![C20_18_CAVE_ROCKS step 6, 52, 98](images/CeruleanCity_PokemonCenter_1F_7_4_up.png)

## C20_19_DOJO

*POKeDEX collection: HITMONLEE from the Fighting Dojo in Saffron City*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City | (22, 20) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_OWNED: HITMONLEE in the table? |
| **7** | Saffron City Pokemon Center 1F | (7, 4) | up | After a save | WALK: BlackBeltHideki |

**Step 1:** Cerulean City (22, 20), facing down

![C20_19_DOJO step 1](images/CeruleanCity_22_20_down.png)

**Step 7:** Saffron City Pokemon Center 1F (7, 4), facing up

![C20_19_DOJO step 7](images/SaffronCity_PokemonCenter_1F_7_4_up.png)

## C20_20_SNORLAX

*POKeDEX collection: SNORLAX on Route 16*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Saffron City | (40, 13) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: SNORLAX in the table? |
| **7** | Celadon City Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToSnorlax |
| **10** | Route 16 | (32, 13) | left | After a save | WALK: Snorlax |

**Step 1:** Saffron City (40, 13), facing down

![C20_20_SNORLAX step 1](images/SaffronCity_40_13_down.png)

**Step 7:** Celadon City Pokemon Center 1F (7, 4), facing up

![C20_20_SNORLAX step 7](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

**Step 10:** Route 16 (32, 13), facing left

![C20_20_SNORLAX step 10](images/Route16_32_13_left.png)

## C20_21_KABUTO

*POKeDEX collection: KABUTO from the DOME FOSSIL (Cinnabar Lab)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Route 16 | (32, 13) | left | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: KABUTO in the table? |

**Step 1:** Route 16 (32, 13), facing left

![C20_21_KABUTO step 1](images/Route16_32_13_left.png)

## C20_21_OMANYTE

*POKeDEX collection: OMANYTE from the HELIX FOSSIL (Cinnabar Lab)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island | (8, 10) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: OMANYTE in the table? |

**Step 1:** Cinnabar Island (8, 10), facing down

![C20_21_OMANYTE step 1](images/CinnabarIsland_8_10_down.png)

## C20_22_AERODACTYL

*POKeDEX collection: AERODACTYL from the OLD AMBER (Pewter Museum, Cinnabar Lab)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island | (8, 10) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: AERODACTYL in the table? |
| **11** | Pewter City | (25, 5) | down | After a save | FLY: C20_22_AERODACTYL_FlyToCinnabar_Fly |

**Step 1:** Cinnabar Island (8, 10), facing down

![C20_22_AERODACTYL step 1](images/CinnabarIsland_8_10_down.png)

**Step 11:** Pewter City (25, 5), facing down

![C20_22_AERODACTYL step 11](images/PewterCity_25_5_down.png)

## C20_23_THREE_ISLE_PORT

*POKeDEX collection: Three Isle Port (behind the Dunsparce Tunnel)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cinnabar Island | (8, 10) | down | Start of the segment (the segment before saves here) | SKIP_IF_COLLECTED: Anything to catch here? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | SKIP_IF_COLLECTED: Three Isle Port? |
| **24** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectThreeIslePort? |
| **36** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | SKIP_IF_COLLECTED: CollectThreeIslePort_Visit2? |
| **48** | Three Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **61** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_23_THREE_ISLE_PORT_Out |

**Step 1:** Cinnabar Island (8, 10), facing down

![C20_23_THREE_ISLE_PORT step 1](images/CinnabarIsland_8_10_down.png)

**Step 6, 61:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_23_THREE_ISLE_PORT step 6, 61](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 24, 36, 48:** Three Island Pokemon Center 1F (7, 4), facing up

![C20_23_THREE_ISLE_PORT step 24, 36, 48](images/ThreeIsland_PokemonCenter_1F_7_4_up.png)

## C20_24_PC_BOXES

*POKeDEX collection: the PC's boxes are read (Viridian City)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment. *No save here*: the segment before goes on into this one | SKIP_IF_BOXES: The PC's boxes read? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_24_PC_BOXES step 1](images/VermilionCity_15_7_down.png)

## C20_25_STONES

*POKeDEX collection: evolution stones (the Celadon Department Store, the PC in Viridian City)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_STONES: Anything to evolve with a stone? |
| **7** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: ToTheSeagallop |
| **24** | Five Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: GillianStones_ToShore |
| **43** | Five Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: FerryToVermilion |
| **56** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_25_STONES_OutVermilion |

**Step 1:** Viridian City (26, 27), facing down

![C20_25_STONES step 1](images/ViridianCity_26_27_down.png)

**Step 7, 56:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_25_STONES step 7, 56](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 24, 43:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_25_STONES step 24, 43](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

## C20_26_TRADE_FARFETCHD

*POKeDEX collection: the game's trades: Farfetch'd for a Spearow (Vermilion City)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: FARFETCH-D in the table? |

**Step 1:** Viridian City (26, 27), facing down

![C20_26_TRADE_FARFETCHD step 1](images/ViridianCity_26_27_down.png)

## C20_27_TRADE_JYNX

*POKeDEX collection: the game's trades: Jynx for a Poliwhirl (Cerulean City)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: JYNX in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_27_TRADE_JYNX step 1](images/VermilionCity_15_7_down.png)

## C20_28_TRADE_MR_MIME

*POKeDEX collection: the game's trades: Mr. Mime for an Abra (the house on Route 2)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Cerulean City | (22, 20) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: MR-MIME in the table? |

**Step 1:** Cerulean City (22, 20), facing down

![C20_28_TRADE_MR_MIME step 1](images/CeruleanCity_22_20_down.png)

## C20_29_TRADE_LICKITUNG

*POKeDEX collection: the game's trades: Lickitung for a Golduck (the gate of Route 18)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Pewter City | (17, 26) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: LICKITUNG in the table? |

**Step 1:** Pewter City (17, 26), facing down

![C20_29_TRADE_LICKITUNG step 1](images/PewterCity_17_26_down.png)

## C20_30_MOON_STONE_MANSION

*POKeDEX collection: a Moon Stone of the Pokemon Mansion, then evolving with it*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Fuchsia City | (25, 32) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_STONES: A stone to fetch? |

**Step 1:** Fuchsia City (25, 32), facing down

![C20_30_MOON_STONE_MANSION step 1](images/FuchsiaCity_25_32_down.png)

## C20_32_MOON_STONE_MT_MOON_1F

*POKeDEX collection: a Moon Stone of Mt. Moon 1F, then evolving with it*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_STONES: A stone to fetch? |

**Step 1:** Viridian City (26, 27), facing down

![C20_32_MOON_STONE_MT_MOON_1F step 1](images/ViridianCity_26_27_down.png)

## C20_33_MOON_STONE_MT_MOON_B2F

*POKeDEX collection: a Moon Stone of Mt. Moon B2F (by Surf), then evolving with it*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_STONES: A stone to fetch? |

**Step 1:** Viridian City (26, 27), facing down

![C20_33_MOON_STONE_MT_MOON_B2F step 1](images/ViridianCity_26_27_down.png)

## C20_34_SUN_STONE_RUIN_VALLEY

*POKeDEX collection: the Sun Stone of Ruin Valley (Six Island), then evolving with it*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_STONES: A stone to fetch? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: ToTheSeagallop |
| **24** | Six Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: ToSunStoneBoulders |
| **53** | Six Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: FerryToVermilion |

**Step 1:** Viridian City (26, 27), facing down

![C20_34_SUN_STONE_RUIN_VALLEY step 1](images/ViridianCity_26_27_down.png)

**Step 6:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_34_SUN_STONE_RUIN_VALLEY step 6](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 24, 53:** Six Island Pokemon Center 1F (7, 4), facing up

![C20_34_SUN_STONE_RUIN_VALLEY step 24, 53](images/SixIsland_PokemonCenter_1F_7_4_up.png)

## C20_EXP_01_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_01_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_01_ELITE_FOUR_BackToThePC |

**Step 1:** Viridian City (26, 27), facing down

![C20_EXP_01_ELITE_FOUR step 1](images/ViridianCity_26_27_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_01_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_01_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_01_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_01_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_01_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_01_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_01_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_02_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_02_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_02_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_02_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_02_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_02_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_02_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_02_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_02_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_02_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_02_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_03_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_03_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_03_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_03_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_03_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_03_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_03_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_03_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_03_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_03_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_03_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_04_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_04_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_04_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_04_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_04_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_04_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_04_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_04_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_04_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_04_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_04_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_05_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_05_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_05_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_05_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_05_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_05_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_05_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_05_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_05_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_05_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_05_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_06_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_06_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_06_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_06_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_06_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_06_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_06_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_06_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_06_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_06_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_06_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_07_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_07_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_07_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_07_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_07_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_07_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_07_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_07_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_07_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_07_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_07_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_08_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_08_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_08_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_08_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_08_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_08_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_08_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_08_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_08_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_08_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_08_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_09_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_09_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_09_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_09_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_09_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_09_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_09_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_09_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_09_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_09_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_09_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_10_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_10_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_10_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_10_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_10_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_10_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_10_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_10_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_10_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_10_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_10_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_35_LEVEL_01

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_35_LEVEL_01_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_35_LEVEL_01_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_35_LEVEL_01 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_35_LEVEL_01 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_36_LEVEL_02

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_36_LEVEL_02_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_36_LEVEL_02_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_36_LEVEL_02 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_36_LEVEL_02 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_37_LEVEL_03

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_37_LEVEL_03_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_37_LEVEL_03_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_37_LEVEL_03 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_37_LEVEL_03 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_38_LEVEL_04

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_38_LEVEL_04_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_38_LEVEL_04_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_38_LEVEL_04 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_38_LEVEL_04 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_39_LEVEL_05

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_39_LEVEL_05_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_39_LEVEL_05_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_39_LEVEL_05 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_39_LEVEL_05 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_40_LEVEL_06

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_40_LEVEL_06_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_40_LEVEL_06_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_40_LEVEL_06 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_40_LEVEL_06 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_41_LEVEL_07

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_41_LEVEL_07_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_41_LEVEL_07_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_41_LEVEL_07 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_41_LEVEL_07 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_42_LEVEL_08

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_42_LEVEL_08_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_42_LEVEL_08_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_42_LEVEL_08 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_42_LEVEL_08 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_43_LEVEL_09

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_43_LEVEL_09_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_43_LEVEL_09_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_43_LEVEL_09 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_43_LEVEL_09 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_44_LEVEL_10

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_44_LEVEL_10_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_44_LEVEL_10_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_44_LEVEL_10 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_44_LEVEL_10 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_45_LEVEL_11

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_45_LEVEL_11_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_45_LEVEL_11_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_45_LEVEL_11 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_45_LEVEL_11 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_46_LEVEL_12

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_46_LEVEL_12_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_46_LEVEL_12_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_46_LEVEL_12 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_46_LEVEL_12 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_47_LEVEL_13

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_47_LEVEL_13_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_47_LEVEL_13_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_47_LEVEL_13 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_47_LEVEL_13 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_48_LEVEL_14

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_48_LEVEL_14_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_48_LEVEL_14_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_48_LEVEL_14 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_48_LEVEL_14 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_49_LEVEL_15

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_49_LEVEL_15_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_49_LEVEL_15_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_49_LEVEL_15 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_49_LEVEL_15 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_50_LEVEL_16

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_50_LEVEL_16_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_50_LEVEL_16_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_50_LEVEL_16 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_50_LEVEL_16 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_51_LEVEL_17

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_51_LEVEL_17_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_51_LEVEL_17_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_51_LEVEL_17 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_51_LEVEL_17 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_52_LEVEL_18

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_52_LEVEL_18_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_52_LEVEL_18_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_52_LEVEL_18 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_52_LEVEL_18 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_53_LEVEL_19

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_53_LEVEL_19_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_53_LEVEL_19_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_53_LEVEL_19 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_53_LEVEL_19 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_EXP_11_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_11_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_11_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_11_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_11_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_11_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_11_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_11_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_11_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_11_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_11_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_12_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_12_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_12_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_12_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_12_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_12_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_12_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_12_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_12_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_12_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_12_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_13_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_13_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_13_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_13_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_13_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_13_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_13_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_13_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_13_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_13_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_13_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_14_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_14_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_14_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_14_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_14_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_14_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_14_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_14_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_14_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_14_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_14_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_15_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_15_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_15_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_15_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_15_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_15_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_15_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_15_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_15_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_15_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_15_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_16_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_16_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_16_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_16_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_16_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_16_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_16_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_16_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_16_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_16_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_16_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_17_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_17_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_17_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_17_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_17_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_17_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_17_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_17_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_17_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_17_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_17_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_18_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_18_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_18_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_18_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_18_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_18_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_18_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_18_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_18_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_18_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_18_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_19_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_19_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_19_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_19_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_19_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_19_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_19_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_19_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_19_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_19_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_19_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_20_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_20_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_20_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_20_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_20_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_20_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_20_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_20_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_20_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_20_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_20_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_21_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_21_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_21_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_21_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_21_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_21_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_21_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_21_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_21_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_21_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_21_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_22_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_22_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_22_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_22_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_22_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_22_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_22_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_22_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_22_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_22_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_22_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_54_FRIEND_01

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_54_FRIEND_01_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_54_FRIEND_01_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_54_FRIEND_01_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_54_FRIEND_01_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_54_FRIEND_01 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_54_FRIEND_01 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_54_FRIEND_01 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_55_FRIEND_02

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_55_FRIEND_02_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_55_FRIEND_02_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_55_FRIEND_02_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_55_FRIEND_02_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_55_FRIEND_02 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_55_FRIEND_02 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_55_FRIEND_02 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_56_FRIEND_03

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_56_FRIEND_03_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_56_FRIEND_03_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_56_FRIEND_03_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_56_FRIEND_03_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_56_FRIEND_03 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_56_FRIEND_03 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_56_FRIEND_03 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_57_FRIEND_04

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_57_FRIEND_04_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_57_FRIEND_04_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_57_FRIEND_04_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_57_FRIEND_04_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_57_FRIEND_04 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_57_FRIEND_04 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_57_FRIEND_04 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_58_FRIEND_05

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_58_FRIEND_05_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_58_FRIEND_05_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_58_FRIEND_05_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_58_FRIEND_05_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_58_FRIEND_05 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_58_FRIEND_05 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_58_FRIEND_05 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_59_FRIEND_06

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_59_FRIEND_06_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_59_FRIEND_06_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_59_FRIEND_06_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_59_FRIEND_06_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_59_FRIEND_06 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_59_FRIEND_06 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_59_FRIEND_06 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_60_FRIEND_07

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_60_FRIEND_07_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_60_FRIEND_07_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_60_FRIEND_07_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_60_FRIEND_07_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_60_FRIEND_07 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_60_FRIEND_07 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_60_FRIEND_07 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_61_FRIEND_08

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_61_FRIEND_08_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_61_FRIEND_08_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_61_FRIEND_08_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_61_FRIEND_08_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_61_FRIEND_08 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_61_FRIEND_08 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_61_FRIEND_08 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_62_TOGEPI_EGG

*POKeDEX collection: the TOGEPI egg of Five Island (hatched on the Indigo Plateau's plaza)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: TOGEPI in the table? |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_62_TOGEPI_EGG step 1](images/IndigoPlateau_Exterior_11_7_down.png)

## C20_63_FRIEND_09

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_63_FRIEND_09_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_63_FRIEND_09_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_63_FRIEND_09_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_63_FRIEND_09_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_63_FRIEND_09 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_63_FRIEND_09 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_63_FRIEND_09 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_64_FRIEND_10

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_64_FRIEND_10_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_64_FRIEND_10_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_64_FRIEND_10_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_64_FRIEND_10_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_64_FRIEND_10 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_64_FRIEND_10 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_64_FRIEND_10 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_65_FRIEND_11

*POKeDEX collection: evolving by friendship (a Pokemon of the PC walked with, then trained a level)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by friendship? |
| **8** | Indigo Plateau Exterior | (7, 9) | left | Pacing up and down (eggs, friendship): saved on the way (this step again) | PACE: C20_65_FRIEND_11_Pace |
| **9** | Indigo Plateau Exterior | (7, 9) | left | Pacing done | WALK: C20_65_FRIEND_11_Raise_FirstToNurse |
| **12** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_65_FRIEND_11_Raise |
| **13** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_65_FRIEND_11_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_65_FRIEND_11 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Exterior (7, 9), facing left

![C20_65_FRIEND_11 step 8, 9](images/IndigoPlateau_Exterior_7_9_left.png)

**Step 12, 13:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_65_FRIEND_11 step 12, 13](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_66_DAYCARE_01_PICHU

*POKeDEX collection: PICHU bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: PICHU in the table? |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_66_DAYCARE_01_PICHU step 1](images/IndigoPlateau_Exterior_11_7_down.png)

## C20_67_DAYCARE_02_CLEFFA

*POKeDEX collection: CLEFFA bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: CLEFFA in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_67_DAYCARE_02_CLEFFA step 1](images/VermilionCity_15_7_down.png)

## C20_68_DAYCARE_03_IGGLYBUFF

*POKeDEX collection: IGGLYBUFF bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: IGGLYBUFF in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_68_DAYCARE_03_IGGLYBUFF step 1](images/VermilionCity_15_7_down.png)

## C20_69_DAYCARE_04_TOGEPI

*POKeDEX collection: TOGEPI bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: TOGEPI in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_69_DAYCARE_04_TOGEPI step 1](images/VermilionCity_15_7_down.png)

## C20_70_DAYCARE_05_SMOOCHUM

*POKeDEX collection: SMOOCHUM bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: SMOOCHUM in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_70_DAYCARE_05_SMOOCHUM step 1](images/VermilionCity_15_7_down.png)

## C20_71_DAYCARE_06_ELEKID

*POKeDEX collection: ELEKID bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: ELEKID in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_71_DAYCARE_06_ELEKID step 1](images/VermilionCity_15_7_down.png)

## C20_72_DAYCARE_07_TYROGUE

*POKeDEX collection: TYROGUE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: TYROGUE in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_72_DAYCARE_07_TYROGUE step 1](images/VermilionCity_15_7_down.png)

## C20_73_DAYCARE_08_TYROGUE

*POKeDEX collection: TYROGUE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: TYROGUE in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_73_DAYCARE_08_TYROGUE step 1](images/VermilionCity_15_7_down.png)

## C20_74_DAYCARE_09_TYROGUE

*POKeDEX collection: TYROGUE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: TYROGUE in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_74_DAYCARE_09_TYROGUE step 1](images/VermilionCity_15_7_down.png)

## C20_75_DAYCARE_10_KABUTO

*POKeDEX collection: KABUTO bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: KABUTO in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_75_DAYCARE_10_KABUTO step 1](images/VermilionCity_15_7_down.png)

## C20_75_DAYCARE_10_OMANYTE

*POKeDEX collection: OMANYTE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: OMANYTE in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_75_DAYCARE_10_OMANYTE step 1](images/VermilionCity_15_7_down.png)

## C20_76_DAYCARE_11_EEVEE

*POKeDEX collection: EEVEE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: EEVEE in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_76_DAYCARE_11_EEVEE step 1](images/VermilionCity_15_7_down.png)

## C20_77_DAYCARE_12_EEVEE

*POKeDEX collection: EEVEE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: EEVEE in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_77_DAYCARE_12_EEVEE step 1](images/VermilionCity_15_7_down.png)

## C20_78_DAYCARE_13_EEVEE

*POKeDEX collection: EEVEE bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: EEVEE in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_78_DAYCARE_13_EEVEE step 1](images/VermilionCity_15_7_down.png)

## C20_79_DAYCARE_14_WYNAUT

*POKeDEX collection: WYNAUT bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: WYNAUT in the table? |
| **7** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: C20_79_DAYCARE_14_WYNAUT_LaxIncense_ToTheSeagallop |
| **24** | Five Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: C20_79_DAYCARE_14_WYNAUT_LaxIncense_ToShore |
| **63** | Five Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: C20_79_DAYCARE_14_WYNAUT_LaxIncense_FerryToVermilion |

**Step 1:** Vermilion City (15, 7), facing down

![C20_79_DAYCARE_14_WYNAUT step 1](images/VermilionCity_15_7_down.png)

**Step 7:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_79_DAYCARE_14_WYNAUT step 7](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 24, 63:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_79_DAYCARE_14_WYNAUT step 24, 63](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

## C20_79B_VITAMINS

*POKeDEX collection: vitamins for a HITMONTOP (Lady Gillian's prize money, the Celadon Department Store)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: Hitmontop in the table? |
| **8** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: VsSeekerWoman |
| **28** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian_ToShore |
| **48** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: GillianAgain_ToShore |
| **68** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian2_ToShore |
| **88** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: GillianAgain2_ToShore |
| **108** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |

**Step 1:** Vermilion City (15, 7), facing down

![C20_79B_VITAMINS step 1](images/VermilionCity_15_7_down.png)

**Step 8:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_79B_VITAMINS step 8](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 28, 48, 68, 88, 108:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_79B_VITAMINS step 28, 48, 68, 88, 108](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

## C20_79C_DAYCARE_15_TYROGUE

*POKeDEX collection: TYROGUE (for the HITMONTOP) bred at the Four Island Day Care (a DITTO and a parent, the egg hatched on the line outside)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: HITMONTOP in the table? |

**Step 1:** Vermilion City (15, 7), facing down

![C20_79C_DAYCARE_15_TYROGUE step 1](images/VermilionCity_15_7_down.png)

## C20_75_LEVEL_20

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_75_LEVEL_20_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_75_LEVEL_20_BackToThePC |

**Step 1:** Vermilion City (15, 7), facing down

![C20_75_LEVEL_20 step 1](images/VermilionCity_15_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_75_LEVEL_20 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_76_LEVEL_21

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_76_LEVEL_21_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_76_LEVEL_21_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_76_LEVEL_21 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_76_LEVEL_21 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_77_LEVEL_22

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_77_LEVEL_22_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_77_LEVEL_22_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_77_LEVEL_22 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_77_LEVEL_22 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_78_LEVEL_23

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_78_LEVEL_23_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_78_LEVEL_23_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_78_LEVEL_23 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_78_LEVEL_23 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_79_LEVEL_24

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_79_LEVEL_24_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_79_LEVEL_24_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_79_LEVEL_24 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_79_LEVEL_24 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_80_LEVEL_25

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_80_LEVEL_25_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_80_LEVEL_25_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_80_LEVEL_25 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_80_LEVEL_25 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_81_LEVEL_26

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_81_LEVEL_26_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_81_LEVEL_26_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_81_LEVEL_26 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_81_LEVEL_26 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_82_LEVEL_27

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_82_LEVEL_27_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_82_LEVEL_27_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_82_LEVEL_27 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_82_LEVEL_27 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_83_LEVEL_28

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_83_LEVEL_28_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_83_LEVEL_28_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_83_LEVEL_28 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_83_LEVEL_28 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_84_LEVEL_29

*POKeDEX collection: evolving by level (a Pokemon of the PC trained at Victory Road)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | RAISE: C20_84_LEVEL_29_Raise |
| **9** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | Training done: at the nurse | WALK: C20_84_LEVEL_29_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_84_LEVEL_29 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 9:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_84_LEVEL_29 step 8, 9](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

## C20_EXP_23_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_23_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_23_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_23_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_23_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_23_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_23_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_23_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_23_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_23_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_23_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_24_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_24_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_24_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_24_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_24_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_24_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_24_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_24_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_24_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_24_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_24_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_25_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_25_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_25_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_25_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_25_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_25_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_25_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_25_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_25_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_25_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_25_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_26_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_26_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_26_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_26_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_26_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_26_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_26_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_26_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_26_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_26_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_26_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_27_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_27_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_27_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_27_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_27_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_27_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_27_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_27_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_27_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_27_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_27_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_EXP_28_ELITE_FOUR

*POKeDEX collection: the Elite Four again for experience (a Pokemon of the PC rides along with the EXP. SHARE)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_LEVELS: Anything to evolve by a level with a lot of experience to go? |
| **8** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyRevives |
| **13** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After a save | TEAM: Team play |
| **14** | Indigo Plateau Pokemon Center 1F | (0, 9) | up | After putting the party back in order | WALK: ToLorelei |
| **22** | Pokemon League Loreleis Room | (6, 6) | up | After a save | WALK: ToBruno |
| **30** | Pokemon League Brunos Room | (6, 6) | up | After a save | WALK: ToAgatha |
| **38** | Pokemon League Agathas Room | (6, 6) | up | After a save | WALK: ToLance |
| **46** | Pokemon League Lances Room | (6, 9) | up | After a save | WALK: ToChampion |
| **52** | Pallet Town | (6, 8) | down | After a save | FLY: C20_EXP_28_ELITE_FOUR_FlyBack_Fly |
| **56** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: C20_EXP_28_ELITE_FOUR_BackToThePC |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_EXP_28_ELITE_FOUR step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 8, 56:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_EXP_28_ELITE_FOUR step 8, 56](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 13, 14:** Indigo Plateau Pokemon Center 1F (0, 9), facing up

![C20_EXP_28_ELITE_FOUR step 13, 14](images/IndigoPlateau_PokemonCenter_1F_0_9_up.png)

**Step 22:** Pokemon League Loreleis Room (6, 6), facing up

![C20_EXP_28_ELITE_FOUR step 22](images/PokemonLeague_LoreleisRoom_6_6_up.png)

**Step 30:** Pokemon League Brunos Room (6, 6), facing up

![C20_EXP_28_ELITE_FOUR step 30](images/PokemonLeague_BrunosRoom_6_6_up.png)

**Step 38:** Pokemon League Agathas Room (6, 6), facing up

![C20_EXP_28_ELITE_FOUR step 38](images/PokemonLeague_AgathasRoom_6_6_up.png)

**Step 46:** Pokemon League Lances Room (6, 9), facing up

![C20_EXP_28_ELITE_FOUR step 46](images/PokemonLeague_LancesRoom_6_9_up.png)

**Step 52:** Pallet Town (6, 8), facing down

![C20_EXP_28_ELITE_FOUR step 52](images/PalletTown_6_8_down.png)

## C20_85_STONES_2

*POKeDEX collection: evolution stones (the Celadon Department Store, the PC in Viridian City)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Indigo Plateau Exterior | (11, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_NO_STONES: Anything to evolve with a stone? |
| **7** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: ToTheSeagallop |
| **24** | Five Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: GillianStones_ToShore |
| **43** | Five Island Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: FerryToVermilion |
| **56** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: C20_85_STONES_2_OutVermilion |

**Step 1:** Indigo Plateau Exterior (11, 7), facing down

![C20_85_STONES_2 step 1](images/IndigoPlateau_Exterior_11_7_down.png)

**Step 7, 56:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_85_STONES_2 step 7, 56](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 24, 43:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_85_STONES_2 step 24, 43](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

## C20_86_HO_OH

*POKeDEX collection: Ho-Oh on the summit of Navel Rock (the Mystic Ticket; Gillian's prize money, Ultra Balls)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Viridian City | (26, 27) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: Ho-Oh in the table? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: VsSeekerWoman |
| **26** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian_ToShore |
| **46** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: GillianAgain_ToShore |
| **66** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **76** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyMaxPotionsForTheLegend |
| **83** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyUltraBalls |
| **96** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToTheSeagallop |
| **114** | Navel Rock Summit | (9, 13) | up | After a save | WALK: Ho-Oh_Trigger |
| **117** | Navel Rock Summit | (9, 12) | up | After a save | HEAL_ITEMS: Heal with items after Ho-Oh |
| **137** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: C20_86_HO_OH_Out |

**Step 1:** Viridian City (26, 27), facing down

![C20_86_HO_OH step 1](images/ViridianCity_26_27_down.png)

**Step 6, 96, 137:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_86_HO_OH step 6, 96, 137](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 26, 46, 66:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_86_HO_OH step 26, 46, 66](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

**Step 76:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_86_HO_OH step 76](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 83:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C20_86_HO_OH step 83](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 114:** Navel Rock Summit (9, 13), facing up

![C20_86_HO_OH step 114](images/NavelRock_Summit_9_13_up.png)

**Step 117:** Navel Rock Summit (9, 12), facing up

![C20_86_HO_OH step 117](images/NavelRock_Summit_9_12_up.png)

## C20_87_LUGIA

*POKeDEX collection: Lugia at the base of Navel Rock (the Mystic Ticket; Gillian's prize money, Ultra Balls)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: Lugia in the table? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: VsSeekerWoman |
| **26** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian_ToShore |
| **46** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: GillianAgain_ToShore |
| **66** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **76** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyMaxPotionsForTheLegend |
| **83** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyUltraBalls |
| **96** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToTheSeagallop |
| **121** | Navel Rock Base | (10, 16) | up | After a save | WALK: Lugia |
| **125** | Navel Rock Base | (10, 16) | up | After a save | HEAL_ITEMS: Heal with items after Lugia |
| **152** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: C20_87_LUGIA_Out |

**Step 1:** Vermilion City (15, 7), facing down

![C20_87_LUGIA step 1](images/VermilionCity_15_7_down.png)

**Step 6, 96, 152:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_87_LUGIA step 6, 96, 152](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 26, 46, 66:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_87_LUGIA step 26, 46, 66](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

**Step 76:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_87_LUGIA step 76](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 83:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C20_87_LUGIA step 83](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 121, 125:** Navel Rock Base (10, 16), facing up

![C20_87_LUGIA step 121, 125](images/NavelRock_Base_10_16_up.png)

## C20_88_DEOXYS

*POKeDEX collection: Deoxys on Birth Island (the Aurora Ticket; the triangle; Gillian's prize money, Ultra Balls)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: Deoxys in the table? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: VsSeekerWoman |
| **26** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian_ToShore |
| **46** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: GillianAgain_ToShore |
| **66** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **76** | Indigo Plateau Pokemon Center 1F | (13, 12) | up | After healing (with "Save after healing" on) | WALK: BuyMaxPotionsForTheLegend |
| **83** | Fuchsia City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: BuyUltraBalls |
| **96** | Vermilion City Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToTheSeagallop |
| **106** | Birth Island Exterior | (15, 13) | up | After a save | PRESS: StonePress1 |
| **129** | Birth Island Exterior | (15, 11) | up | After a save | HEAL_ITEMS: Heal with items after Deoxys |
| **141** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: C20_88_DEOXYS_Out |

**Step 1:** Vermilion City (15, 7), facing down

![C20_88_DEOXYS step 1](images/VermilionCity_15_7_down.png)

**Step 6, 96, 141:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_88_DEOXYS step 6, 96, 141](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 26, 46, 66:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_88_DEOXYS step 26, 46, 66](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

**Step 76:** Indigo Plateau Pokemon Center 1F (13, 12), facing up

![C20_88_DEOXYS step 76](images/IndigoPlateau_PokemonCenter_1F_13_12_up.png)

**Step 83:** Fuchsia City Pokemon Center 1F (7, 4), facing up

![C20_88_DEOXYS step 83](images/FuchsiaCity_PokemonCenter_1F_7_4_up.png)

**Step 106:** Birth Island Exterior (15, 13), facing up

![C20_88_DEOXYS step 106](images/BirthIsland_Exterior_15_13_up.png)

**Step 129:** Birth Island Exterior (15, 11), facing up

![C20_88_DEOXYS step 129](images/BirthIsland_Exterior_15_11_up.png)

## C20_89_UNOWN

*POKeDEX collection: Unown in the Monean Chamber (the Tanoby Key's seven boulders)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: Unown in the table? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: ToTheSeagallop |
| **25** | Seven Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToTanobyKey |
| **137** | Seven Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToHarbor |
| **150** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: C20_89_UNOWN_Out |

**Step 1:** Vermilion City (15, 7), facing down

![C20_89_UNOWN step 1](images/VermilionCity_15_7_down.png)

**Step 6, 150:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_89_UNOWN step 6, 150](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 25, 137:** Seven Island Pokemon Center 1F (7, 4), facing up

![C20_89_UNOWN step 25, 137](images/SevenIsland_PokemonCenter_1F_7_4_up.png)

## C20_90_PORYGON

*POKeDEX collection: PORYGON for 9999 COINS (the Game Corner's slot machines)*

| Start at step | Place | Tile (x, y) | Facing | Why | Next step |
|---|---|---|---|---|---|
| **1** | Vermilion City | (15, 7) | down | Start of the segment (the segment before saves here) | SKIP_IF_OWNED: Porygon in the table? |
| **6** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: VsSeekerWoman |
| **26** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian_ToShore |
| **46** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: GillianAgain_ToShore |
| **66** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **76** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: VsSeekerWoman |
| **96** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian_ToShore |
| **116** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: GillianAgain_ToShore |
| **136** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **146** | Vermilion City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: VsSeekerWoman |
| **166** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: Gillian_ToShore |
| **186** | Five Island Pokemon Center 1F | (7, 4) | up | After a save | WALK: FerryToVermilion |
| **201** | Celadon City Game Corner | (6, 4) | up | After a save | WALK: ToTheCoinsClerkLook1 |
| **226** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToTheCoinsClerk |
| **233** | Celadon City Pokemon Center 1F | (7, 4) | up | After a save | WALK: ToThePrizeClerk |
| **243** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **253** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **263** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **273** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **283** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **293** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **303** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **313** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **323** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **333** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **343** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **353** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **363** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **373** | Celadon City Game Corner | (7, 6) | left | After a save | WALK: BackToThePrizeClerk |
| **381** | Celadon City Pokemon Center 1F | (7, 4) | up | After healing (with "Save after healing" on) | WALK: C20_90_PORYGON_Out |

**Step 1:** Vermilion City (15, 7), facing down

![C20_90_PORYGON step 1](images/VermilionCity_15_7_down.png)

**Step 6, 76, 146:** Vermilion City Pokemon Center 1F (7, 4), facing up

![C20_90_PORYGON step 6, 76, 146](images/VermilionCity_PokemonCenter_1F_7_4_up.png)

**Step 26, 46, 66, 96, 116, 136, 166, 186:** Five Island Pokemon Center 1F (7, 4), facing up

![C20_90_PORYGON step 26, 46, 66, 96, 116, 136, 166, 186](images/FiveIsland_PokemonCenter_1F_7_4_up.png)

**Step 201:** Celadon City Game Corner (6, 4), facing up

![C20_90_PORYGON step 201](images/CeladonCity_GameCorner_6_4_up.png)

**Step 226, 243, 253, 263, 273, 283, 293, 303, 313, 323, 333, 343, 353, 363, 373:** Celadon City Game Corner (7, 6), facing left

![C20_90_PORYGON step 226, 243, 253, 263, 273, 283, 293, 303, 313, 323, 333, 343, 353, 363, 373](images/CeladonCity_GameCorner_7_6_left.png)

**Step 233, 381:** Celadon City Pokemon Center 1F (7, 4), facing up

![C20_90_PORYGON step 233, 381](images/CeladonCity_PokemonCenter_1F_7_4_up.png)

